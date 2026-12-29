"""Cuts, layers, pitches, stretches, filters and fades pieces of sounds into one WAV, as a small text says: one line for each layer.

    python3 tools/sound/mix.py <recipe.txt> <out.wav>

"The punch of a, the tail of b an octave lower, and a little air":

    # file              what is done with it
    a.wav               from=0 to=0.18 out=0.05
    "my file.mp4"       from=0.1 at=0.03 pitch=-12 in=0.02 loud=-4 low=3000>400
    b.wav               high=2500 loud=-14 fade=6
    all                 length=1.6 out=0.3 peak=-0.4

A layer, in the order in which it is done:
    from= to=           the piece of the file, in seconds
    reverse=1           backwards
    pitch=-12           semitones; as with a tape it also gets longer (an octave lower: twice as long), unless keep=1
    stretch=1.5         that many times as long at the same pitch (0.25 to 4)
    high= low=          lets pass what is above, below so many Hz; 3000>400 glides from one to the other over the piece. 12 dB an octave
    drive=2             presses it through tanh, 1 a little, 5 a lot: louder, rougher
    in= out=            seconds over which it comes and goes
    fade=6              dies away like exp(-6 t)
    times=4 every=0.25  again and again, so many seconds apart
    at=                 where in the result it begins
    loud=               dB; 0 is as in the file
`all` (once, optional) is done to the sum: length= (cut or filled with silence), high=, low=, drive=, in=, out=, fade=, loop=0.25 (its last so many seconds are blended into its beginning, which makes a loop) and peak= (dB, -0.4 without it).
Files are looked for beside the recipe, then where one stands. The result is like those in assets/sounds: 16 bits, one channel, 32000 a second.
"""
import math
import pathlib
import shlex
import sys
import wave

import numpy as np

import hear

RATE = 32000
LIMITS = {"from": (0, 36000), "to": (0, 36000), "pitch": (-48, 48), "keep": (0, 1), "stretch": (0.25, 4), "reverse": (0, 1), "high": (5, 20000), "low": (5, 20000), "drive": (0.01, 50), "in": (0, 600), "out": (0, 600),
          "fade": (0, 1000), "times": (1, 200), "every": (0.001, 60), "at": (0, 600), "loud": (-80, 40), "length": (0.01, 600), "loop": (0.005, 10), "peak": (-60, 0)}
OF_ALL = {"length", "high", "low", "drive", "in", "out", "fade", "loop", "peak"}


class Wrong(Exception):
    pass


def recipe(text):
    """[(file, {name: value or (from, to)})] and what is done to all."""
    layers, whole = [], {}
    for n, line in enumerate(text.splitlines(), 1):
        try:
            words = shlex.split(line, comments=True)
        except ValueError as why:
            raise Wrong(f"line {n}: {why}") from None
        if not words:
            continue
        does = {}
        for w in words[1:]:
            name, sign, value = w.partition("=")
            if not sign or name not in (OF_ALL if words[0] == "all" else LIMITS.keys() - {"length", "loop", "peak"}):
                raise Wrong(f"line {n}: '{w}' means nothing here")
            try:
                values = [float(v) for v in value.split(">")]
            except ValueError:
                raise Wrong(f"line {n}: '{w}' is no number") from None
            lo, hi = LIMITS[name]
            if len(values) > (2 if name in ("high", "low") else 1) or not all(lo <= v <= hi for v in values):
                raise Wrong(f"line {n}: '{w}' must be from {lo} to {hi}")
            does[name] = tuple(values) if name in ("high", "low") else values[0]
        if words[0] == "all":
            whole.update(does)
        else:
            layers.append((words[0], does))
    if not layers:
        raise Wrong("the recipe has no layers")
    return layers, whole


def resample(x, step):
    """Reads x at every `step`-th place: 2 is an octave higher and half as long. What would not fit below half the new rate is taken out."""
    if abs(step - 1) < 1e-9 or len(x) < 2:
        return x.copy()
    wide = 24 * max(1.0, step)
    places = np.arange(int(len(x) / step)) * step
    offsets = np.arange(-math.ceil(wide), math.ceil(wide) + 1)
    padded = np.concatenate([np.zeros(len(offsets)), x, np.zeros(len(offsets))])
    out = np.empty(len(places))
    for k in range(0, len(places), 20000):
        p = places[k:k + 20000]
        near = np.floor(p).astype(int)
        d = (near[:, None] + offsets) - p[:, None]
        weight = np.sinc(d / max(1.0, step)) * np.where(np.abs(d) < wide, 0.5 + 0.5 * np.cos(np.pi * d / wide), 0)
        out[k:k + 20000] = (padded[near[:, None] + offsets + len(offsets)] * weight).sum(axis=1) / weight.sum(axis=1)
    return out


def stretch(x, longer, rate):
    """Longer at the same pitch: pieces of 50 ms are laid over each other, each moved a little to where its wave goes on best (WSOLA)."""
    n = int(0.05 * rate) // 2 * 2
    hop, seek = n // 2, int(0.012 * rate)
    if abs(longer - 1) < 1e-6 or len(x) < 2 * n:
        return x.copy()
    count = math.ceil(len(x) * longer / hop) + 1
    before = math.ceil(hop / min(1, longer)) + seek
    padded = np.concatenate([np.zeros(before), x, np.zeros(2 * n + 2 * seek)])
    window = 0.5 - 0.5 * np.cos(2 * np.pi * np.arange(n) / n)
    out, last = np.zeros((count + 2) * hop), None
    for i in range(count):
        at = min(int((i - 1) * hop / longer) + before, len(padded) - n - seek - 1)
        if last is not None:
            goes_on = padded[last + hop:last + hop + n]
            if len(goes_on) == n and at >= seek:
                near = padded[at - seek:at + seek + n]
                size = 1 << math.ceil(math.log2(len(near) + n))
                like = np.fft.irfft(np.fft.rfft(near, size) * np.conj(np.fft.rfft(goes_on, size)), size)[:2 * seek + 1]
                power = np.concatenate([[0], np.cumsum(near ** 2)])
                at += int((like / np.sqrt(power[n:n + 2 * seek + 1] - power[:2 * seek + 1] + 1e-9)).argmax()) - seek
        out[i * hop:i * hop + n] += window * padded[at:at + n]
        last = at
    return out[hop:hop + int(len(x) * longer)]


def filtered(x, hertz, high, rate):
    """Butterworth, second order, as an analogue one: nothing is heard before it happens. For a glide each piece of 16 ms has its own."""
    ends = (hertz[0], hertz[-1])
    n = len(x) if ends[0] == ends[1] else 2 * int(0.008 * rate)
    size = 1 << math.ceil(math.log2(n + int(rate * min(1.0, 3 / min(ends)))))
    w = np.fft.rfftfreq(size, 1 / rate)

    def shape(f):
        s = 1j * w / f
        return (s * s if high else 1) / (1 + math.sqrt(2) * s + s * s)

    if n == len(x):
        return np.fft.irfft(np.fft.rfft(x, size) * shape(ends[0]), size)[:n]
    hop, out = n // 2, np.zeros(len(x) + size + n)
    window = 0.5 - 0.5 * np.cos(2 * np.pi * np.arange(n) / n)
    padded = np.concatenate([np.zeros(hop), x, np.zeros(n)])
    for i in range(0, len(x) + hop, hop):
        f = ends[0] * (ends[1] / ends[0]) ** min(1.0, i / len(x))
        out[i:i + size] += np.fft.irfft(np.fft.rfft(padded[i:i + n] * window, size) * shape(f), size)
    return out[hop:hop + len(x)]


def shaped(x, does):
    """What can be done to a layer and to all of them."""
    for name in ("high", "low"):
        if name in does and len(x):
            x = filtered(x, does[name], name == "high", RATE)
    if "drive" in does:
        most = max(1e-9, np.abs(x).max(initial=0))
        x = np.tanh(x / most * does["drive"]) / math.tanh(does["drive"]) * most
    t, x = np.arange(len(x)) / RATE, x.copy()
    if does.get("in"):
        x *= np.sin(np.minimum(1, t / does["in"]) * np.pi / 2) ** 2
    if does.get("out"):
        x *= np.sin(np.minimum(1, t[::-1] / does["out"]) * np.pi / 2) ** 2
    if does.get("fade"):
        x *= np.exp(-does["fade"] * t)
    return x


def layer(path, does):
    x, rate, _ = hear.read(path, does.get("from", 0.0), does.get("to"))
    x = hear.one(x).astype(float)
    if does.get("reverse"):
        x = x[::-1]
    up = 2 ** (does.get("pitch", 0) / 12)
    longer = does.get("stretch", 1) * (up if does.get("keep") else 1)
    if len(x) / rate / up * longer > 620:
        raise Wrong(f"{path.name} would get longer than 10 minutes")
    if longer < 1:                                              # the shorter one is worked on
        x = stretch(x, longer, rate)
    x = resample(x, up * rate / RATE)
    if longer > 1:
        x = stretch(x, longer, RATE)
    x = shaped(x, does) * 10 ** (does.get("loud", 0) / 20)
    times, every = int(does.get("times", 1)), does.get("every", len(x) / RATE)
    if times > 1:
        out = np.zeros(int((times - 1) * every * RATE) + len(x) + 1)
        if len(out) > 620 * RATE:
            raise Wrong(f"{path.name} would get longer than 10 minutes")
        for i in range(times):
            a = int(i * every * RATE)
            out[a:a + len(x)] += x
        x = out
    return x


def mix(text, beside):
    layers, whole = recipe(text)
    out = np.zeros(1)
    for name, does in layers:
        path = beside / name if (beside / name).is_file() else pathlib.Path(name)
        try:
            x = layer(path, does)
        except hear.Unreadable as why:
            raise Wrong(f"{name}: {why}") from None
        a = int(does.get("at", 0) * RATE)
        if a + len(x) > len(out):
            out = np.concatenate([out, np.zeros(a + len(x) - len(out))])
        out[a:a + len(x)] += x
    if "length" in whole:
        n = int(whole["length"] * RATE)
        out = np.concatenate([out[:n], np.zeros(max(0, n - len(out)))])
    out = shaped(out, whole)
    if "loop" in whole:
        over = min(int(whole["loop"] * RATE), len(out) // 2)
        x = np.sqrt(np.arange(over) / over)
        out[:over] = out[:over] * x + out[-over:] * np.sqrt(1 - x ** 2)
        out = out[:-over]
    most = np.abs(out).max()
    if most < 1e-7:
        raise Wrong("nothing but silence came out")
    return out / most * 10 ** (whole.get("peak", -0.4) / 20)


def write(path, x):
    path.parent.mkdir(parents=True, exist_ok=True)
    with wave.open(str(path), "wb") as f:
        f.setnchannels(1), f.setsampwidth(2), f.setframerate(RATE)
        f.writeframes(np.round(np.clip(x, -1, 1) * 32767).astype("<i2").tobytes())


def main():
    if len(sys.argv) != 3 or sys.argv[1] in ("-h", "--help"):
        print(__doc__)
        return 2
    text, out = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
    try:
        said = text.read_text(encoding="utf-8")
        if out.suffix.lower() != ".wav":
            raise Wrong("the result must be a .wav")
        if out.exists() and any(p.exists() and p.samefile(out) for name, _ in recipe(said)[0] for p in (text.parent / name, pathlib.Path(name))):
            raise Wrong("the result would overwrite one of its own layers")
        x = mix(said, text.parent)
        write(out, x)
    except (Wrong, OSError, UnicodeDecodeError) as why:
        print(f"{text}: {why}", file=sys.stderr)
        return 1
    print(f"{out}: {len(x) / RATE:.3f} s, one channel, {RATE} a second, 16 bits")
    return 0


if __name__ == "__main__":
    sys.exit(main())
