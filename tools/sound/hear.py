"""What look.py, compare.py and mix.py share: any audio or video file as numbers (by ffmpeg), and what can be measured of a sound. No program of its own. Only numpy.

Levels are mean squares in dB of full scale: a sine that just fits is at -3. Strengths of fading are given as k of exp(-k t), as tools/make_sounds.cpp writes them.
"""
import json
import math
import os
import pathlib
import subprocess

import numpy as np

LONGEST = 600.0                     # seconds of a file that are read
LARGEST = 4 << 30                   # bytes a file may have
KINDS = {".wav", ".flac", ".ogg", ".oga", ".opus", ".mp3", ".m4a", ".aac", ".aif", ".aiff", ".wma", ".caf", ".au", ".ac3", ".mka", ".mp4", ".m4v", ".mov", ".mkv", ".webm", ".avi", ".flv", ".wmv", ".3gp", ".mpg", ".mpeg", ".ts", ".ogv"}
# No playlists and no lists of files: those could make ffmpeg open other files than the one that was named.
FORMATS = "wav,w64,flac,ogg,mp3,mov,mp4,m4a,3gp,3g2,mj2,aac,aiff,asf,caf,au,ac3,eac3,matroska,webm,avi,flv,mpeg,mpegts"
SAFE = ["-protocol_whitelist", "file,pipe", "-format_whitelist", FORMATS]
OCTAVES = np.array([31.5, 63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000])


class Unreadable(Exception):
    """Says in one sentence why a file is no sound for us."""


def run(command, seconds):
    try:
        return subprocess.run(command, stdin=subprocess.DEVNULL, capture_output=True, timeout=seconds, check=False)
    except FileNotFoundError:
        raise Unreadable(f"{command[0]} is not installed") from None
    except subprocess.TimeoutExpired:
        raise Unreadable(f"{command[0]} did not finish within {seconds} s") from None


def said(answer):
    lines = [l for l in answer.stderr.decode(errors="replace").splitlines() if l.strip()]
    return "".join(c for c in lines[-1][-160:] if c.isprintable()) if lines else "no reason given"


def read(path, begin=0.0, end=None, wanted=None):
    """The first sound track as (samples, 1 or 2) numbers around -1..1, how many of them a second (`wanted`, or as in the file), and what the file says of itself."""
    path = pathlib.Path(path)
    if not path.is_file():
        raise Unreadable("there is no such file")
    size = path.stat().st_size
    if size == 0 or size > LARGEST:
        raise Unreadable("the file is empty" if size == 0 else f"the file is larger than {LARGEST >> 30} GB")
    if not (math.isfinite(begin) and begin >= 0 and (end is None or end > begin)):
        raise Unreadable("--from and --to must be seconds, the second later than the first")
    name = "file:" + os.path.abspath(path)
    probe = run(["ffprobe", "-v", "error", *SAFE, "-show_entries", "stream=codec_type,codec_name,sample_rate,channels:format=duration", "-of", "json", name], 60)
    if probe.returncode:
        raise Unreadable(f"ffmpeg cannot read it ({said(probe)})")
    found = json.loads(probe.stdout or b"{}")
    streams = found.get("streams", [])
    tracks = [s for s in streams if s.get("codec_type") == "audio"]
    if not tracks:
        raise Unreadable("there is no sound in it")
    rate, channels = int(tracks[0].get("sample_rate") or 0), int(tracks[0].get("channels") or 1)
    ours = wanted or (rate if 8000 <= rate <= 48000 else 48000)             # nobody hears more than 48000 a second can hold
    wide = min(max(channels, 1), 2)
    lasts = min(LONGEST, (end - begin) if end is not None else LONGEST)
    answer = run(["ffmpeg", "-nostdin", "-v", "error", "-threads", "1", *SAFE, "-ss", f"{begin:.6f}", "-t", f"{lasts:.6f}", "-i", name, "-map", "0:a:0", "-vn", "-sn", "-dn", "-ac", str(wide), "-ar", str(ours), "-f", "f32le", "pipe:1"], 300)
    x = np.frombuffer(answer.stdout[:len(answer.stdout) // (4 * wide) * 4 * wide], np.float32).reshape(-1, wide)
    if len(x) < 32:
        raise Unreadable(f"no sound came out of it ({said(answer)})" if answer.returncode else "there is no sound in that stretch of it")
    x = np.clip(np.nan_to_num(x, nan=0.0, posinf=0.0, neginf=0.0), -8, 8)
    try:
        whole = float(found.get("format", {}).get("duration"))
    except (TypeError, ValueError):
        whole = None
    about = {"codec": str(tracks[0].get("codec_name")), "rate": rate, "channels": channels, "video": any(s.get("codec_type") == "video" for s in streams), "whole_length": whole, "tracks": len(tracks)}
    if whole and end is None and whole - begin > LONGEST + 1:
        about["note"] = f"only {LONGEST:.0f} s of it were read"
    if len(x) < 0.05 * ours:
        about["note"] = f"it is only {1000 * len(x) / ours:.1f} ms long; silence was added up to 50 ms"
        x = np.concatenate([x, np.zeros((int(0.05 * ours) - len(x), wide), np.float32)])
    if answer.returncode:
        about["note"] = f"it is damaged and was read as far as it goes ({said(answer)})"
    return x, ours, about


def one(x):
    """Both sides as one, unless they would put each other out."""
    if x.shape[1] == 1:
        return x[:, 0]
    middle = x.mean(axis=1)
    sides = (x ** 2).mean(axis=0)
    return middle if (middle ** 2).mean() > 0.15 * sides.max() else x[:, sides.argmax()]


def db(power):
    return 10 * np.log10(np.maximum(power, 1e-12))


def strength(x, rate, seconds):
    """Root of the mean square in a window that slides along, for each sample."""
    n = max(1, int(seconds * rate)) | 1
    total = np.concatenate([[0.0], np.cumsum(x.astype(np.float64) ** 2)])
    i = np.arange(len(x))
    a, b = np.maximum(i - n // 2, 0), np.minimum(i + n // 2 + 1, len(x))
    return np.sqrt(np.maximum(total[b] - total[a], 0) / (b - a))


def power(x, rate, at, lo, hi, longest=0.085, steps=4):
    """Mean square between the frequencies lo[i] and hi[i] around each time `at`: (times, bands). High bands get shorter windows, as an ear does it: the shortest that can still tell the band from its neighbours.
    A band that is too narrow for the longest window is widened to what that can tell apart; so tones are as loud as they are, wherever they lie."""
    at, lo, hi = np.asarray(at, float), np.asarray(lo, float), np.asarray(hi, float)
    lengths = longest * 0.5 ** np.arange(steps)
    which = np.array([max([i for i in range(steps) if lengths[i] * (h - l) >= 2], default=0) for l, h in zip(lo, hi)])
    out = np.zeros((len(at), len(lo)))
    for i in np.unique(which):
        rows = np.flatnonzero((which == i) & (lo < rate / 2))
        if not len(rows):
            continue
        n = max(16, int(lengths[i] * rate))
        size = 1 << math.ceil(math.log2(2 * n))
        window = np.hanning(n + 2)[1:-1].astype(np.float32)
        middle, half = np.sqrt(lo[rows] * hi[rows]), rate / n
        places = np.stack([np.minimum(lo[rows], middle - half), np.maximum(hi[rows], middle + half)]).clip(0, rate / 2) * size / rate + 0.5
        whole = np.minimum(places.astype(int), size // 2)
        part = places - whole
        padded = np.concatenate([np.zeros(n, np.float32), x.astype(np.float32), np.zeros(n + 1, np.float32)])
        starts = (np.round(at * rate).astype(int) + n - n // 2).clip(0, len(padded) - n)
        many = max(1, 3_000_000 // size)
        for k in range(0, len(at), many):
            s = np.abs(np.fft.rfft(padded[starts[k:k + many, None] + np.arange(n)] * window, size)) ** 2 * (2 / (size * float((window ** 2).sum())))
            below = np.concatenate([np.zeros((len(s), 1)), np.cumsum(s, axis=1)], axis=1)
            a, b = (below[:, whole[j]] + part[j] * s[:, whole[j]] for j in (0, 1))
            out[k:k + many, rows] = np.maximum(b - a, 0)
    return out


def ear(hz):
    """How much of a power the ear takes in at this height (the A curve): a rumble of 30 Hz needs 40 dB more than a tone of 1000 Hz to seem as loud."""
    q = np.maximum(np.asarray(hz, float), 1) ** 2
    return (1.2589 * 12194 ** 2 * q ** 2 / ((q + 20.6 ** 2) * np.sqrt((q + 107.7 ** 2) * (q + 737.9 ** 2)) * (q + 12194 ** 2))) ** 2


def loudness(x, rate):
    """How loud people find it, in LUFS (ITU-R BS.1770): deep tones count less, pauses do not count."""
    n = max(64, min(int(0.4 * rate), len(x)))
    window = np.hanning(n + 2)[1:-1]
    z = np.exp(-2j * np.pi * np.fft.rfftfreq(n, 1 / rate) / 48000)
    shelf = (1.53512485958697 - 2.69169618940638 * z + 1.19839281085285 * z ** 2) / (1 - 1.69065929318241 * z + 0.73248077421585 * z ** 2)
    weight = np.abs(shelf * (1 - 2 * z + z ** 2) / (1 - 1.99004745483398 * z + 0.99007225036621 * z ** 2)) ** 2
    blocks = np.array([sum((np.abs(np.fft.rfft(x[s:s + n, c] * window)) ** 2 * weight).sum() for c in range(x.shape[1])) for s in range(0, max(1, len(x) - n + 1), max(1, n // 4))]) * 2 / (n * (window ** 2).sum())
    heard = -0.691 + db(blocks)
    kept = blocks[heard > -70]
    if not len(kept):
        return -70.0
    kept = blocks[heard > max(-70, -0.691 + db(kept.mean()) - 10)]
    return float(-0.691 + db(kept.mean()))


def split(x, rate, gap=0.4):
    """Where the sounds in a longer recording are: pairs of seconds. Between two of them it is at least `gap` seconds as quiet as the quietest parts."""
    level = db(strength(one(x), rate, 0.02) ** 2)[::max(1, rate // 200)]
    step = max(1, rate // 200) / rate
    most = level.max()
    if most < -75:
        return []
    floor = np.percentile(level, 5)                             # the hiss of a recording; a sound that never pauses has none
    quiet = max(most - 50, -75, min(floor + 8, most - 25))
    loud = np.flatnonzero(level > quiet)
    cuts = np.flatnonzero(np.diff(loud) * step > gap)
    begins, ends = loud[np.concatenate([[0], cuts + 1])] * step, loud[np.concatenate([cuts, [len(loud) - 1]])] * step
    length = len(x) / rate
    return [(max(0.0, float(b) - 0.03), min(length, float(e) + 0.06)) for b, e in zip(begins, ends)]


def onsets(x, rate, env):
    """Where something begins: within 20 ms one of three broad bands gets much louder. The first one is where the sound itself begins, however softly."""
    length = len(x) / rate
    at = np.arange(0, length, max(0.0025, length / 60000))
    lag = max(1, round(0.01 / (at[1] - at[0]))) if len(at) > 1 else 1
    score = np.zeros(len(at))
    total = db(power(x, rate, at, [25], [rate / 2], 0.01, 1)[:, 0])
    for lo, hi, window, enough in ((25, 250, 0.02, 13), (250, 2500, 0.01, 9), (2500, rate / 2, 0.01, 8)):   # few waves make a restless level, so low tones must rise more
        level = np.maximum(db(power(x, rate, at, [lo], [hi], window, 1)[:, 0]), total.max() - 45)
        after = np.concatenate([level[lag:], np.full(min(lag, len(level)), level[-1])])[:len(level)]
        before = np.concatenate([np.full(min(lag, len(level)), level[0]), level[:-lag]])[:len(level)]
        past = max(1, round(6 * lag))                           # and above all of the 60 ms before: whatever only comes back after a dip has not begun
        most = np.lib.stride_tricks.sliding_window_view(np.concatenate([np.full(past, level.min()), level]), past)[:len(level)].max(axis=1)
        score = np.maximum(score, np.where((after > total.max() - 25) & (after > most + 0.5 * enough), (after - before) / enough, 0))
    found, near = [], max(1, round(0.04 / (at[1] - at[0]))) if len(at) > 1 else 1
    score[at > length - 0.025] = 0                              # a sound that is cut off clicks there, but nothing begins
    for i in np.flatnonzero(score >= 1):
        if score[i] == score[max(0, i - near):i + near + 1].max() and (not found or at[i] - found[-1] > 0.03):
            found.append(at[i])
    starts = []
    for t in found:                                             # to the millisecond: where it has risen by a fifth
        a, b = max(0, int((t - 0.02) * rate)), min(len(x), int((t + 0.025) * rate))
        e = env[a:b]
        top = int(e.argmax())
        least = e[:top + 1].min()
        below = np.flatnonzero(e[:top + 1] <= least + 0.2 * (e[top] - least))
        starts.append((a + (int(below[-1]) if len(below) else 0)) / rate)
    begin = float(np.argmax(env > env.max() * 0.01)) / rate
    if not starts or starts[0] - begin > 0.05:
        starts.insert(0, begin)
    return sorted(set(starts))


def fades(level, step, start):
    """k of exp(-k t) from the loudest moment down to 40 dB below, or None if it does not fade."""
    end = np.flatnonzero(level[start:] < level[start] - 40)
    part = level[start:start + (int(end[0]) if len(end) else len(level) - start)]
    if len(part) < 4:
        return None
    t = np.arange(len(part)) * step
    line = np.polyfit(t, part, 1)
    falls = -line[0] * t[-1]
    return round(float(-line[0] / 8.686), 2) if falls > 6 and (part - np.polyval(line, t)).std() < 0.3 * falls else None


def peaks_of(x, rate, window, deepest):
    """Tones in each of many windows: lists of (hertz, mean square). A tone stands far above the middle of what surrounds it; of noise only one place in 20000 does."""
    n = int(window * rate)
    size = 1 << math.ceil(math.log2(4 * n))
    w = np.hanning(n + 2)[1:-1]
    fine = size / n                                             # places per width that this window can tell apart
    around = np.round(np.concatenate([np.arange(-14, -2), np.arange(3, 15)]) * fine).astype(int)
    padded = np.concatenate([np.zeros(n), x, np.zeros(n)])
    at = np.arange(window / 4, max(len(x) / rate - window / 4, window / 4 + 1e-6), window / 4)
    least, most = max(3, int(2 * fine), int(22 * size / rate)), min(size // 2 - 2, int(16000 * size / rate))
    out = []
    for t in at:
        s = int(t * rate) + n - n // 2
        p = np.abs(np.fft.rfft(padded[s:s + n] * w, size)) ** 2 * (2 / w.sum() ** 2)
        c = np.flatnonzero((p[least:most] > p[least - 1:most - 1]) & (p[least:most] >= p[least + 1:most + 1]) & (p[least:most] > deepest)) + least
        c = c[np.argsort(p[c])[::-1][:60]]
        beside = np.abs(c[:, None] + around)
        beside = np.where(beside > size // 2, size - beside, beside)
        if len(c):                                              # on a slope the higher side counts
            c = c[(p[c] > 14 * np.median(p[beside], axis=1)) & (p[c] > 6 * np.maximum(np.median(p[beside[:, :12]], axis=1), np.median(p[beside[:, 12:]], axis=1)))]
            shadow = (np.abs(c[:, None] - c) < 6 * fine) & (p[c][:, None] < p[c] / 400)     # beside a loud tone the window itself makes faint ones
            c = c[~shadow.any(axis=1)]
        a, b, d = (np.log(p[c + k] + 1e-30) for k in (-1, 0, 1))
        c = c + 0.5 * (a - d) / np.minimum(a - 2 * b + d, -1e-9)
        out.append([(float(f), float(q)) for f, q in zip(c * rate / size, np.exp(b))])
    return at, out


def tones(x, rate, loudest):
    """Tones that last, each with its way: [{points: (time, hertz, mean square)}]. Looked for with long windows, which tell neighbours apart, and with short ones, which can follow what glides fast."""
    length = len(x) / rate
    found = []
    for window in sorted({min(w, length / 3) for w in (0.16, 0.07, 0.03)}, reverse=True):
        if window * rate < 128:
            continue
        at, frames = peaks_of(x, rate, window, loudest * 1e-5)
        going, done = [], []
        for t, peaks in zip(at, frames):
            free = list(peaks)
            for way in sorted(going, key=lambda g: -g[-1][2]):
                last = way[-1]
                steps = (t - last[0]) / (window / 4)
                rises = (math.log(last[1] / way[-4][1]) / max(1e-9, last[0] - way[-4][0]) * (t - last[0])) if len(way) > 3 else 0
                hoped = last[1] * math.exp(rises)
                reach = max(0.6 / window, (0.03 if len(way) > 3 else 0.09) * hoped) * steps ** 0.5
                near = [p for p in free if abs(p[0] - hoped) < reach and 1 / 60 < p[1] / last[2] < 60]
                if near:
                    best = min(near, key=lambda p: abs(p[0] - hoped) / reach - 0.1 * math.log(p[1]))
                    way.append((float(t), *best)), free.remove(best)
            done += [g for g in going if t - g[-1][0] > 0.6 * window]
            going = [g for g in going if t - g[-1][0] <= 0.6 * window] + [[(float(t), *p)] for p in free]
        for way in done + going:
            lasts = way[-1][0] - way[0][0]
            turns = np.diff(np.log([p[1] for p in way]), 2)
            if len(way) >= 6 and lasts >= min(1.6 * window, 0.35 * length) and np.median(np.abs(turns) * way[0][1] * window if len(turns) else 0) < 0.35:
                found.append({"window": window, "energy": sum(p[2] for p in way) * window / 4 * (1 + window), "points": way})
    kept = []
    for f in sorted(found, key=lambda f: -f["energy"]):         # the same tone is often found with several windows: the one that caught most of it stays
        t, hz = np.array([p[0] for p in f["points"]]), np.array([p[1] for p in f["points"]])
        for k in kept:
            kt, khz = [p[0] for p in k["points"]], [p[1] for p in k["points"]]
            other = np.interp(t, kt, khz)
            close = np.abs(other - hz) < np.maximum(1.5 / min(f["window"], k["window"]), 0.04 * hz + 0.012 * np.abs(np.gradient(hz, t)))
            if (close & (t > kt[0] - f["window"]) & (t < kt[-1] + f["window"])).mean() > 0.5:
                break
        else:
            kept.append(f)
        if len(kept) == 14:
            break
    if kept:
        most = max(f["energy"] for f in kept)
        kept = [f for f in kept if f["energy"] > 3e-4 * most]
    return kept


def swings(env, rate):
    """Does the loudness swing evenly? (times a second, depth 0..1) or None. Beats, tremolo, wings, rotors."""
    step = max(1, int(0.005 * rate))
    e = env[::step]
    on = np.flatnonzero(e > e.max() * 0.03)
    e = np.log(np.maximum(e[on[0]:on[-1] + 1], e.max() * 0.01))
    seconds = len(e) * step / rate
    if seconds < 0.4:
        return None
    t = np.linspace(-1, 1, len(e))
    e = e - np.polyval(np.polyfit(t, e, 3), t)
    w = np.hanning(len(e))
    size = 1 << math.ceil(math.log2(8 * len(e)))
    s, hz = 2 * np.abs(np.fft.rfft(e * w, size)) / w.sum(), np.fft.rfftfreq(size, step / rate)
    ok = (hz > max(1.5, 2.5 / seconds)) & (hz < 45)
    if not ok.any():
        return None
    best = np.flatnonzero(ok)[s[ok].argmax()]
    a = min(float(s[best]), 2.0)
    if a < 0.08 or a < 4 * np.median(s[ok]) or best in (np.flatnonzero(ok)[0], np.flatnonzero(ok)[-1]):
        return None
    return {"hertz": round(float(hz[best]), 2), "depth": round(4 * a / (4 + a * a), 2)}


def meets(x, rate):
    """Could it be a loop: does the end go on where the beginning starts? (yes or no, why)"""
    length = len(x) / rate
    most = strength(x, rate, 0.05).max()
    ends = []
    for n in (int(0.02 * rate), int(0.06 * rate)):              # a deep tone needs the longer look, one that swings the shorter one
        n = min(n, len(x) // 4)
        ends.append([max(1e-9, float(np.sqrt((p.astype(float) ** 2).mean()))) for p in (x[:n], x[-n:])])
    ends = min(ends, key=lambda e: abs(math.log(e[0] / e[1])))
    if min(ends) < 0.06 * most:
        return False, "it is quiet at " + ("both ends" if max(ends) < 0.06 * most else "the beginning" if ends[0] < ends[1] else "the end")
    if abs(20 * math.log10(ends[0] / ends[1])) > 4:
        return False, "beginning and end are not equally loud"
    a, b = db(power(x, rate, [min(0.05, length / 4), length - min(0.05, length / 4)], OCTAVES[1:] / 2 ** 0.5, OCTAVES[1:] * 2 ** 0.5, min(0.1, length / 2), 1))
    heard = np.maximum(a, b) > max(a.max(), b.max()) - 30
    d = (a - b)[heard]
    apart = float(np.abs(d - np.median(d)).mean())              # of the colour alone; how loud the ends are was asked above
    if apart > 4.5:
        return False, f"beginning and end sound different ({apart:.0f} dB per octave)"
    jump, usual = abs(float(x[0]) - float(x[-1])), float(np.percentile(np.abs(np.diff(x)), 99.5))
    return (True, "level, colour and wave go on across the seam") if jump <= 1.5 * usual + 1e-4 else (False, "level and colour would fit, but the wave jumps at the seam")


def tidy(v, digits=2):
    return None if v is None else round(float(v), digits)


def measure(x, rate, about, name, begin=0.0):
    """All facts about one sound as a dictionary (facts.json); `words` in it is the summary."""
    m, length = one(x), len(x) / rate
    peak = float(np.abs(x).max())
    f = {"name": name, "begins_in_file": tidy(begin, 3), "length": tidy(length, 3), **about, "analysed_at": rate, "peak_db": tidy(20 * math.log10(max(peak, 1e-6)), 1), "mean_db": tidy(db((m.astype(float) ** 2).mean()), 1), "lufs": tidy(loudness(x, rate), 1)}
    offset = float(m.mean())
    flat = np.abs(x) >= 0.998 * peak                            # the same highest value several times in a row: cut off, not reached
    x, m = x - x.mean(axis=0), m - offset                       # a constant part is not heard, but would count as energy
    if abs(offset) > 0.003:
        f["offset"] = tidy(offset, 4)
    if np.abs(m).max() < 2e-4:
        return {**f, "silent": True, "words": "nothing but silence"}
    env, slow = strength(m, rate, 0.003), strength(m, rate, 0.01)
    step = min(max(0.0025, length / 8000), length / 8)
    at = np.arange(step / 2, length, step)
    level = db(np.interp(at, np.arange(len(m)) / rate, slow) ** 2)
    top = int(np.argmax(level >= level.max() - 0.3))            # of a sound that stays the same the first moment, not any
    f["silent"] = False
    heard = np.flatnonzero(level > min(max(level[top] - 60, -80), level[top] - 1))
    f["silence_at_begin"], f["silence_at_end"] = tidy(max(0, at[heard[0]] - step), 3), tidy(max(0, length - at[heard[-1]] - step), 3)
    runs = int((flat[2:] & flat[1:-1] & flat[:-2] & ~np.concatenate([np.zeros((1, x.shape[1]), bool), flat[:-3]])).sum()) if len(x) > 4 else 0
    f["cut_off_tops"] = runs if peak > 0.5 and runs > 2 else 0

    if x.shape[1] == 2:
        l, r = x[:, 0].astype(float), x[:, 1].astype(float)
        pl, pr, both = (l * l).mean(), (r * r).mean(), (l * r).mean()
        side, middle = ((l - r) ** 2).mean() / 4, ((l + r) ** 2).mean() / 4
        f["stereo"] = {"alike": tidy(both / math.sqrt(max(pl * pr, 1e-20))), "side_against_middle_db": tidy(max(-60, min(60, db(side) - db(middle))), 1), "left_louder_by_db": tidy(max(-60, min(60, db(pl) - db(pr))), 1)}
        f["stereo"]["words"] = "the same on both sides" if side < 1e-4 * middle else "one side against the other: cancels in one channel" if both < -0.5 * math.sqrt(pl * pr) else "narrow" if side < 0.03 * middle else "wide" if side > 0.3 * middle else "some width"

    starts = onsets(m, rate, env)
    f["onsets"] = []
    for i, s in enumerate(starts[:200]):
        a, b = int(s * rate), min(len(m), int((starts[i + 1] if i + 1 < len(starts) else length) * rate))
        if i:
            b = min(b, a + int(0.25 * rate))
        part = slow[a:max(b, a + 2)]
        high = float(part.max())
        up = int(np.argmax(env[a:max(b, a + 2)] >= 0.7 * high))
        after = np.flatnonzero(slow[a + int(part.argmax()):] < 0.1 * high)
        f["onsets"].append({"at": tidy(s, 4), "rises_in_ms": tidy(1000 * up / rate, 1), "level_db": tidy(db(high ** 2), 1), "falls_20_db_in": tidy(after[0] / rate, 3) if len(after) else None})
    first = f["onsets"][0]
    if env[:max(1, rate // 1000)].max() > 0.5 * slow.max():
        first["at_once"] = True                                 # it was cut there, or is a loop
    apart = np.diff(starts)
    if len(apart) >= 3 and apart.std() < 0.06 * apart.mean():
        f["even_beats_every"] = tidy(apart.mean(), 3)

    f["loudest"] = {"at": tidy(at[top], 3), "db": tidy(level[top], 1)}
    f["fades"] = {"k": fades(level, step, top), "only_its_end": bool(at[top] > 0.6 * length)}
    for d in (20, 40, 60):
        still = np.flatnonzero(level > level[top] - d)[-1]
        f["fades"][f"to_{d}_db"] = tidy(at[still] - at[top] + step, 3) if still < len(level) - 2 and level[top] - d > -95 else None

    lo, hi = OCTAVES / 2 ** 0.5, OCTAVES * 2 ** 0.5
    fine = min(max(0.005, length / 4000), length / 4)
    when = np.arange(fine / 2, length, fine)
    b = power(m, rate, when, lo, hi)
    most = db(b.max())
    columns = min(12, len(when))
    parts = np.array_split(np.arange(len(when)), columns)
    f["bands"] = {"hertz": OCTAVES.tolist(), "times": [tidy(when[p].mean(), 3) for p in parts], "db": [[tidy(max(-99, db(b[p, j].mean())), 0) for p in parts] for j in range(len(OCTAVES))]}
    f["band_facts"] = []
    share = b.sum(axis=0) / max(b.sum(), 1e-20)
    for j, hz in enumerate(OCTAVES):
        l = db(b[:, j])
        i = int(l.argmax())
        if lo[j] < rate / 2 and l[i] > most - 60:
            f["band_facts"].append({"hertz": float(hz), "loudest_db": tidy(l[i], 1), "at": tidy(when[i], 3), "k": fades(l, fine, i), "share": tidy(share[j], 4)})
    loud = max(f["onsets"], key=lambda o: o["level_db"] - 0.05 * o["rises_in_ms"])
    f["strongest_onset"] = loud["at"]
    early = np.array([-0.005, 0.0025, 0.01, 0.02, 0.035, 0.055, 0.08, 0.11, 0.15])
    a = db(power(m, rate, loud["at"] + early, lo, hi, 0.02))
    f["attack_bands"] = {"ms_after_onset": (early * 1000).tolist(), "db": [[tidy(max(-99, v), 0) for v in a[:, j]] for j in range(len(OCTAVES))]}

    total = b.sum(axis=1)
    total_heard = (b * ear(OCTAVES)).sum(axis=1)
    f["centre"] = []
    edges = np.geomspace(18, min(20000, rate / 2), 121)
    seen = power(m, rate, when[::max(1, len(when) // 800)], edges[:-1], edges[1:])
    seen_at = when[::max(1, len(when) // 800)]
    ln = np.log(np.sqrt(edges[:-1] * edges[1:]))
    for p in np.array_split(np.arange(len(seen)), min(12, len(seen))):
        s = seen[p].sum(axis=0)
        if s.sum() < 3e-5 * seen.sum(axis=1).max() * len(p):     # below that it is often only the hiss of the recording
            continue
        c, e = (s * ln).sum() / s.sum(), s * ear(np.exp(ln))
        f["centre"].append({"at": tidy(seen_at[p].mean(), 3), "hertz": tidy(math.exp(c), 0), "heard_hertz": tidy(math.exp((e * ln).sum() / e.sum()), 0), "octaves_wide": tidy(2 * math.sqrt((s * (ln - c) ** 2).sum() / s.sum()) / math.log(2), 1)})

    begin_at = 0.0
    if length > 60:                                             # tones are looked for in the loudest minute: the search is slow
        p = np.convolve(total, np.ones(int(60 / fine)), "valid")
        begin_at = float(p.argmax() * fine)
        f["tones_looked_for_in"] = [tidy(begin_at, 1), tidy(begin_at + 60, 1)]
    piece = m[int(begin_at * rate):int((begin_at + 60) * rate)].astype(float)
    ways = tones(piece, rate, float(slow.max()) ** 2)
    f["tones"], tonal, tonal_heard = [], np.zeros(len(when)), np.zeros(len(when))
    for w in ways:
        t, hz, p = (np.array([q[i] for q in w["points"]]) for i in range(3))
        t = t + begin_at
        tonal += np.interp(when, t, p, 0, 0)
        tonal_heard += np.interp(when, t, p * ear(hz), 0, 0)
        ends = [float(np.exp(np.polyval(np.polyfit(t[k] - e, np.log(hz[k]), 1), 0))) if len(t) > 7 else float(hz[k][0]) for k, e in ((slice(0, 4), t[0] - w["window"] / 4), (slice(-4, None), t[-1] + w["window"] / 4))]
        some = np.linspace(0, len(t) - 1, min(9, len(t))).astype(int)
        lv = db(p)
        ends = [min(max(e, 0.87 * hz[i]), 1.15 * hz[i]) for e, i in zip(ends, (0, -1))]
        shifts, wanders = abs(math.log2(ends[1] / ends[0])), float(np.log2(hz.max() / hz.min()))
        there = np.flatnonzero(np.abs(np.log2(hz / ends[1])) > 0.12 * shifts + 0.02)
        arrives = t[min(len(t) - 1, there[-1] + 1)] - t[0] if len(there) else 0.0
        f["tones"].append({"arrives_after": tidy(arrives, 3), "from": tidy(max(0, t[0] - w["window"] / 4), 3), "to": tidy(min(length, t[-1] + w["window"] / 4), 3), "hertz_at_begin": tidy(ends[0], 1), "hertz_at_end": tidy(ends[1], 1), "hertz": tidy(np.exp(np.average(np.log(hz), weights=p)), 1),
                           "glides": shifts > 0.08 or wanders > 0.25, "lowest": tidy(hz.min(), 1), "highest": tidy(hz.max(), 1), "loudest_db": tidy(lv.max(), 1), "k": fades(lv, float(np.diff(t).mean()), int(lv.argmax())), "way": [[tidy(t[i], 3), tidy(hz[i], 1), tidy(lv[i], 1)] for i in some]})
    f["tones"].sort(key=lambda q: -(q["loudest_db"] + 10 * math.log10(max(0.01, q["to"] - q["from"]))))
    f["tonal"] = [{"at": tidy(when[p].mean(), 3), "share": tidy(min(1, tonal[p].sum() / max(total[p].sum(), 1e-20)))} for p in np.array_split(np.arange(len(when)), min(6, len(when))) if total[p].max() > 1e-6 * total.max()]
    looked = (when >= begin_at) & (when <= begin_at + 60)
    f["tonal_share"] = tidy(min(1, tonal[looked].sum() / max(total[looked].sum(), 1e-20)))
    f["tonal_share_heard"] = tidy(min(1, tonal_heard[looked].sum() / max(total_heard[looked].sum(), 1e-20)))
    steady = [q["hertz"] for q in f["tones"] if not q["glides"]]
    if len(steady) > 2:
        base = min(steady)
        of = [h / base for h in steady]
        fits = [r for r in of if abs(r - round(r)) < 0.025 * max(1, r ** 0.5)]
        f["tones_are"] = f"multiples of {base:.0f} Hz" if len(fits) == len(of) else "not multiples of one tone (as in metal, bells, glass)" if len(fits) <= len(of) / 2 else f"mostly multiples of {base:.0f} Hz"

    f["wobbles"] = []                                           # a tone whose height or loudness wobbles fast has a pair of side tones, as far away on both sides as it wobbles times a second
    still = [(q["hertz"], q["loudest_db"]) for q in f["tones"] if not q["glides"]]
    for hz, loud_db in still:
        pairs = [(max(l, m), h - hz) for h, l in still for g, m in still if 8 < h - hz < 0.5 * hz and abs(h - 2 * hz + g) < 2 and abs(l - m) < 6 and max(l, m) < loud_db + 6]
        if pairs:
            f["wobbles"].append({"tone": hz, "times_a_second": tidy(min(p[1] for p in pairs), 1), "side_tones_db": tidy(max(pairs)[0] - loud_db, 0)})
    f["swings"] = swings(slow, rate)
    if length >= 1.5:
        thirds = [swings(slow[int(i * len(slow) / 3):int((i + 1) * len(slow) / 3)], rate) if length < 60 and slow[int(i * len(slow) / 3):int((i + 1) * len(slow) / 3)].max() > 0 else None for i in range(3)]
        if any(thirds):
            f["swings_in_each_third"] = thirds
    yes, why = meets(m, rate)
    f["loop"] = {"fits": yes, "why": why}
    f["words"] = in_words(f)
    return f


def moves(q):
    a, b = q["hertz_at_begin"], q["hertz_at_end"]
    if not q["glides"]:
        return f"tone at {q['hertz']:.0f} Hz"
    if q["highest"] > 1.2 * max(a, b) or q["lowest"] < min(a, b) / 1.2:
        return f"a tone wanders between {q['lowest']:.0f} and {q['highest']:.0f} Hz"
    return f"a tone glides from {a:.0f} to {b:.0f} Hz in {q['arrives_after']:.2g} s"


def in_words(f):
    k, out = f["fades"]["k"], []
    late = f["fades"]["only_its_end"]
    first = f["onsets"][0]
    rise = first["rises_in_ms"]
    out.append("begins at once" if first.get("at_once") else f"hard beginning ({rise:.0f} ms)" if rise < 15 else f"rises in {rise:.0f} ms" if rise < 400 else f"swells for {rise / 1000:.1f} s")
    if len(f["onsets"]) > 1:
        out.append(f"{len(f['onsets'])}{' or more' if len(f['onsets']) == 200 else ''} beginnings" + (f", evenly every {f['even_beats_every']:.3g} s" if "even_beats_every" in f else ""))
    out.append("could run as a loop" if f["loop"]["fits"] else f"loudest shortly before its end ({f['loudest']['at']:.2f} s)" if late and k else f"fades like exp(-{k:.3g} t)" if k else "does not fade evenly" if f["fades"]["to_20_db"] is not None else "does not fade")
    s, e = f["tonal_share_heard"], f["tonal_share"]
    out.append(("noise without tones" if s < 0.03 else "mostly noise, some tone" if s < 0.3 else "tone and noise" if s < 0.75 else "nearly pure tone") if e < 0.4 or s > 0.3 else "noise to the ear, but most of the energy is a deep tone")
    clear = [q for q in f["tones"] if q["loudest_db"] > f["tones"][0]["loudest_db"] - 15 and q["to"] - q["from"] > min(0.3, 0.15 * f["length"])]
    out += list(dict.fromkeys(moves(q) for q in clear[:4]))[:3]
    c = f["centre"]
    a, b = (c[0]["heard_hertz"], c[-1]["heard_hertz"]) if c else (1, 1)
    if max(a, b) > 1.6 * min(a, b):
        out.append(("gets darker" if a > b else "gets brighter") + f" (what one hears lies around {a:.0f} Hz, at the end {b:.0f} Hz)")
    if f["swings"]:
        out.append(f"swings {f['swings']['hertz']:.3g} times a second, depth {f['swings']['depth']:.2f}")
    if f["cut_off_tops"]:
        out.append("clipped")
    return ", ".join(out)


def table(head, rows, values, least):
    """Levels as text; what is more than 60 dB below the loudest is a point."""
    lines = ["   Hz    " + "".join(f"{h:>7}" for h in head)]
    for r, v in zip(rows, values):
        lines.append(f"{r:>7.0f}  " + "".join(f"{'.' if q is None or q < least else f'{q:.0f}':>7}" for q in v))
    return lines


def text(f):
    """facts.txt: the same for somebody who reads."""
    out = [f"{f['name']}: {f['words']}", ""]
    out.append(f"{f['length']:.3f} s, {f['codec']}, {f['rate']} a second, {f['channels']} channel(s)" + (", from a video" if f["video"] else "") + (f", begins at {f['begins_in_file']:.3f} s of the file" if f["begins_in_file"] else "") + (f"; {f['note']}" if f.get("note") else ""))
    out.append(f"peak {f['peak_db']:.1f} dB, mean {f['mean_db']:.1f} dB, loudness {f['lufs']:.1f} LUFS" + (f"; constant offset {f['offset']}" if "offset" in f else "") + (f"; CLIPPED: {f['cut_off_tops']} tops cut off" if f.get("cut_off_tops") else ""))
    if f["silent"]:
        return "\n".join(out) + "\n"
    out.append(f"silence: {f['silence_at_begin']:.3f} s at the beginning, {f['silence_at_end']:.3f} s at the end; loop: {'yes' if f['loop']['fits'] else 'no'}, {f['loop']['why']}")
    if "stereo" in f:
        out.append(f"stereo: {f['stereo']['words']} (likeness {f['stereo']['alike']}, sides against middle {f['stereo']['side_against_middle_db']} dB, left louder by {f['stereo']['left_louder_by_db']} dB)")
    d = f["fades"]
    out += ["", f"loudest at {f['loudest']['at']:.3f} s with {f['loudest']['db']:.1f} dB; from there " + ", ".join(f"-{n} dB after {d[f'to_{n}_db']:.3f} s" if d[f"to_{n}_db"] is not None else f"-{n} dB not reached" for n in (20, 40, 60)) + ((f"; its end falls like exp(-{d['k']} t)" if d["only_its_end"] else f"; like exp(-{d['k']} t)") if d["k"] else "")]
    out.append("beginnings (s: rises in ms, level in dB, falls 20 dB in s):")
    out += [f"  {o['at']:8.3f}: {o['rises_in_ms']:7.1f} ms {o['level_db']:7.1f} dB   {o['falls_20_db_in'] if o['falls_20_db_in'] is not None else '-'}" for o in f["onsets"][:24]]
    if len(f["onsets"]) > 24:
        out.append(f"  and {len(f['onsets']) - 24} more, see facts.json")
    if f["swings"]:
        out.append(f"loudness swings {f['swings']['hertz']} times a second, depth {f['swings']['depth']}")
    if "swings_in_each_third" in f:
        out.append("  in each third: " + ", ".join(f"{s['hertz']} Hz ({s['depth']})" if s else "none" for s in f["swings_in_each_third"]))
    out += ["", f"tones: {100 * f['tonal_share']:.0f} % of the energy, {100 * f['tonal_share_heard']:.0f} % of what one hears" + (f", {f['tones_are']}" if "tones_are" in f else "") + "; over time " + " ".join(f"{100 * q['share']:.0f}%" for q in f["tonal"])]
    for q in f["tones"]:
        out.append(f"  {q['from']:.3f} to {q['to']:.3f} s: {moves(q)}, {q['loudest_db']:.0f} dB" + (f", exp(-{q['k']} t)" if q["k"] else "") + ("   way: " + " ".join(f"{t:.2f}s={hz:.0f}" for t, hz, _ in q["way"]) if q["glides"] else ""))
    out += [f"  the tone at {q['tone']:.0f} Hz has side tones {q['times_a_second']:.0f} Hz away ({q['side_tones_db']:.0f} dB): it wobbles as often a second" for q in f["wobbles"]]
    out += ["", "centre (Hz: of the energy / of what one hears, and how many octaves wide it is): " + "  ".join(f"{c['at']:.2f}s {c['hertz']:.0f}/{c['heard_hertz']:.0f} ({c['octaves_wide']})" for c in f["centre"])]
    least = max(max(r) for r in f["bands"]["db"]) - 60
    out += ["", "octaves over time (dB; the time in s above):"] + table([f"{t:.2f}" for t in f["bands"]["times"]], f["bands"]["hertz"], f["bands"]["db"], least)
    out += ["", f"the beginning at {f['strongest_onset']:.3f} s (dB; ms after it above):"] + table([f"{t:.0f}" for t in f["attack_bands"]["ms_after_onset"]], f["bands"]["hertz"], f["attack_bands"]["db"], least)
    out += ["", "each octave by itself:"] + [f"  {q['hertz']:6.0f} Hz: loudest {q['loudest_db']:.0f} dB at {q['at']:.3f} s, {100 * q['share']:.1f} % of the energy" + (f", exp(-{q['k']} t)" if q["k"] else ", does not fade") for q in f["band_facts"]]
    return "\n".join(out) + "\n"
