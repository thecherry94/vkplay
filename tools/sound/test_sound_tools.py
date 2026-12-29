"""Are the facts right? Sounds whose truth is known, because they are calculated here, go through look.py, compare.py and mix.py.

    python3 tools/sound/test_sound_tools.py [folder to keep the files in]

Needs ffmpeg with its encoders for mp3, aac and mpeg4; what it lacks is said and left out. Half a minute. Exit code 1 if anything is wrong.
"""
import json
import math
import pathlib
import subprocess
import sys
import tempfile
import wave

import numpy as np

import hear
import mix

HERE, RATE = pathlib.Path(__file__).resolve().parent, 48000
failures = 0


def expect(ok, what):
    global failures
    failures += not ok
    print(("ok    " if ok else "FAIL  ") + what)


def close(what, is_, should, within):
    expect(is_ is not None and abs(is_ - should) <= within, f"{what}: {is_} (should be {should:g}, within {within:g})")


def save(path, x, rate=RATE):
    x = np.asarray(x)
    with wave.open(str(path), "wb") as f:
        f.setnchannels(1 if x.ndim == 1 else x.shape[1]), f.setsampwidth(2), f.setframerate(rate)
        f.writeframes(np.round(np.clip(x, -1, 1) * 32767).astype("<i2").tobytes())


def tool(name, *words):
    return subprocess.run([sys.executable, str(HERE / name), *map(str, words)], capture_output=True, text=True, timeout=300)


def seconds(n):
    return np.arange(int(n * RATE)) / RATE


def facts(path, **more):
    x, rate, about = hear.read(path, **more)
    return hear.measure(x, rate, about, path.stem)


def ffmpeg(*words):
    return subprocess.run(["ffmpeg", "-nostdin", "-v", "error", "-y", *map(str, words)], capture_output=True, stdin=subprocess.DEVNULL, timeout=60).returncode == 0


def measured(at):
    noise = np.random.default_rng(5)
    t = seconds(1.5)
    save(at / "sine.wav", 0.5 * np.sin(2 * np.pi * 440 * t))
    f = facts(at / "sine.wav")
    expect(len(f["tones"]) == 1 and not f["tones"][0]["glides"], "a sine is one tone that does not glide")
    close("its height", f["tones"][0]["hertz"], 440, 1)
    close("its peak in dB", f["peak_db"], -6.02, 0.1), close("its level", f["mean_db"], -9.03, 0.1), close("its tone's level", f["tones"][0]["loudest_db"], -9.03, 0.3)
    expect(f["tonal_share"] > 0.95 and f["swings"] is None and len(f["onsets"]) == 1 and f["fades"]["k"] is None, "it is all tone, does not swing or fade, and begins once")
    close("the centre of its energy", f["centre"][5]["hertz"], 440, 15)

    t = seconds(1.0)                                            # exactly the glide() of make_sounds.cpp
    phase = np.cumsum(200 * 10 ** t) / RATE
    save(at / "glide.wav", 0.5 * np.sin(2 * np.pi * phase))
    f = facts(at / "glide.wav")
    q = f["tones"][0]
    expect(q["glides"], "a glide glides")
    close("where it begins", q["hertz_at_begin"], 200, 15), close("where it ends", q["hertz_at_end"], 2000, 120)
    close("half way", float(np.interp(0.5, [w[0] for w in q["way"]], [w[1] for w in q["way"]])), 632, 50)
    expect(f["centre"][-1]["hertz"] > 5 * f["centre"][0]["hertz"], "and the sound gets brighter")

    clicks, x = [0.1, 0.35, 0.47, 0.9], np.zeros(int(1.2 * RATE))
    for c in clicks:
        n = int(0.02 * RATE)
        x[int(c * RATE):int(c * RATE) + n] = 0.8 * noise.uniform(-1, 1, n) * np.exp(-np.arange(n) / RATE * 300)
    save(at / "clicks.wav", x)
    f = facts(at / "clicks.wav")
    expect(len(f["onsets"]) == 4 and all(abs(o["at"] - c) < 0.003 for o, c in zip(f["onsets"], clicks)), f"four clicks are found within 3 ms: {[o['at'] for o in f['onsets']]}")
    expect(all(o["rises_in_ms"] < 3 for o in f["onsets"]), "and they are hard")
    close("silence before them", f["silence_at_begin"], 0.1, 0.01)

    t = seconds(1.6)
    x = np.where(t < 0.1, t / 0.1, np.exp(-6 * (t - 0.1))) * noise.normal(0, 0.2, len(t))
    save(at / "burst.wav", x)
    f = facts(at / "burst.wav")
    expect(not f["tones"], "noise has no tones")
    close("k of its fading", f["fades"]["k"], 6, 0.4)
    close("time to -20 dB", f["fades"]["to_20_db"], math.log(10) / 6, 0.05), close("time to -40 dB", f["fades"]["to_40_db"], math.log(100) / 6, 0.07)
    close("its rise in ms", f["onsets"][0]["rises_in_ms"], 70, 25)
    expect(all(abs(b["k"] - 6) < 1.2 for b in f["band_facts"] if b["hertz"] >= 500 and b["k"]), "every octave above 500 Hz fades as fast")
    share = [b["share"] for b in f["band_facts"] if 1000 <= b["hertz"] <= 8000]
    expect(all(1.6 < b / a < 2.5 for a, b in zip(share, share[1:])), f"white noise has twice as much in each higher octave: {share}")

    t = seconds(2)
    save(at / "swings.wav", 0.4 * (1 + 0.5 * np.sin(2 * np.pi * 6 * t)) * np.sin(2 * np.pi * 700 * t))
    f = facts(at / "swings.wav")
    close("swings a second", (f["swings"] or {}).get("hertz"), 6, 0.1), close("and their depth", (f["swings"] or {}).get("depth"), 0.5, 0.06)
    expect(f["loop"]["fits"], "whole swings and waves fit as a loop")
    expect(not facts(at / "burst.wav")["loop"]["fits"], "a burst does not")

    bell = sum(np.sin(2 * np.pi * h * t) * np.exp(-3 * t) for h in (310, 547, 863)) * 0.2
    save(at / "bell.wav", bell)
    f = facts(at / "bell.wav")
    expect(sorted(round(q["hertz"]) for q in f["tones"]) == [310, 547, 863] and all(abs(q["k"] - 3) < 0.2 for q in f["tones"]), "a bell: three tones, each with its fading")

    one = noise.normal(0, 0.1, len(t))
    save(at / "wide.wav", np.stack([one, noise.normal(0, 0.1, len(t))], axis=1)), save(at / "same.wav", np.stack([one, one], axis=1)), save(at / "against.wav", np.stack([one, -one], axis=1))
    said = [facts(at / f"{n}.wav")["stereo"]["words"] for n in ("wide", "same", "against")]
    expect(said[0] == "wide" and said[1].startswith("the same") and said[2].startswith("one side against"), f"stereo: {said}")
    save(at / "clipped.wav", np.clip(2 * np.sin(2 * np.pi * 300 * t), -0.99, 0.99))
    expect(facts(at / "clipped.wav")["cut_off_tops"] > 100 and facts(at / "sine.wav")["cut_off_tops"] == 0, "cut off tops are noticed, whole ones are not")
    meter = subprocess.run(["ffmpeg", "-nostdin", "-hide_banner", "-i", str(at / "swings.wav"), "-af", "ebur128", "-f", "null", "-"], capture_output=True, text=True, timeout=60).stderr
    theirs = [l.split()[1] for l in meter.splitlines() if l.strip().startswith("I:")]
    if theirs:
        close("LUFS as ffmpeg measures it", facts(at / "swings.wav")["lufs"], float(theirs[-1]), 0.4)


def files(at):
    t = seconds(0.6)
    a, b = 0.5 * np.sin(2 * np.pi * 440 * t) * np.exp(-4 * t), 0.5 * np.sin(2 * np.pi * 1500 * t) * np.exp(-4 * t)
    x = np.concatenate([np.zeros(RATE // 2), a, np.zeros(RATE), b, np.zeros(RATE // 2)])
    save(at / "two sounds.wav", x)
    made = {"wav": True, "mp3": ffmpeg("-i", at / "two sounds.wav", at / "two sounds.mp3"),
            "mp4": ffmpeg("-f", "lavfi", "-i", "color=c=blue:s=64x64:r=10", "-i", at / "two sounds.wav", "-shortest", "-c:v", "mpeg4", "-c:a", "aac", at / "two sounds.mp4")}
    for kind, there in made.items():
        if not there:
            print(f"      left out: this ffmpeg makes no {kind}")
            continue
        out = at / f"out {kind}"
        r = tool("look.py", at / f"two sounds.{kind}", "--out", out)
        folder = out / "two sounds"
        expect(r.returncode == 0 and (folder / "overview.png").is_file(), f"{kind}: looked at {r.stderr[-200:]}")
        sounds = json.loads((folder / "facts.json").read_text())["sounds"]
        expect(len(sounds) == 2 and abs(sounds[0]["from"] - 0.5) < 0.1 and abs(sounds[1]["from"] - 2.1) < 0.1, f"{kind}: two sounds, at {[s['from'] for s in sounds]}")
        for number, hertz in ((1, 440), (2, 1500)):
            f = json.loads((folder / f"{number:02}" / "facts.json").read_text())
            close(f"{kind}: tone of sound {number}", f["tones"][0]["hertz"] if f["tones"] else None, hertz, 3)
            close(f"{kind}: when it begins in the file", f["begins_in_file"] + f["onsets"][0]["at"], 0.5 if number == 1 else 2.1, 0.06)
            expect(f["video"] == (kind == "mp4") and (folder / f"{number:02}" / "picture.png").stat().st_size > 20000, f"{kind}: and a picture")

    odd = at / "odd"
    odd.mkdir()
    (odd / "empty.wav").write_bytes(b""), (odd / "text.mp3").write_text("this is no sound\n" * 50), (odd / "half.wav").write_bytes((at / "sine.wav").read_bytes()[:3001])
    (odd / "list.m3u8").write_text(f"#EXTM3U\n#EXTINF:1,\n{at / 'sine.wav'}\n"), (odd / "list.wav").write_text(f"ffconcat version 1.0\nfile '{at / 'sine.wav'}'\n")
    save(odd / "silent.wav", np.zeros(RATE)), save(odd / "short.wav", 0.5 * np.ones(40)), save(odd / "slow.wav", 0.5 * np.sin(np.arange(4000)), 4000)
    save(odd / "-i $(x) 'q'.wav", 0.5 * np.sin(2 * np.pi * 440 * t)), save(odd / "constant.wav", np.full(RATE, 0.5)), save(odd / "faint.wav", np.where(np.arange(RATE) == 20000, 3e-4, 0))
    r = tool("look.py", odd, odd / "list.m3u8", odd / "nobody.wav", "--out", at / "odd out")
    expect("Traceback" not in r.stderr and "a mistake in this tool" not in r.stderr, f"odd files crash nothing {r.stderr[-300:] if 'mistake' in r.stderr or 'Traceback' in r.stderr else ''}")
    refused = {pathlib.Path(l.split(": ")[0]).name for l in r.stderr.splitlines()}
    expect(r.returncode == 1 and refused == {"empty.wav", "text.mp3", "list.wav", "list.m3u8", "nobody.wav"}, f"what is no sound is refused with a sentence, lists of other files too: {sorted(refused)}")
    looked = {p.parent.name for p in (at / "odd out").glob("*/facts.txt")}
    expect(looked == {"half", "silent", "short", "slow", "-i $(x) 'q'", "constant", "faint"}, f"the others are looked at: {sorted(looked)}")


def mixed(at):
    (at / "recipe.txt").write_text("# the sine an octave lower, and later the burst\nsine.wav from=0 to=0.5 pitch=-12 out=0.05\nburst.wav at=1.5 loud=-6 high=500 low=8000>1000\nall length=2.5 peak=-3\n")
    r = tool("mix.py", at / "recipe.txt", at / "mixed.wav")
    expect(r.returncode == 0, f"a recipe is mixed {r.stderr}")
    with wave.open(str(at / "mixed.wav")) as f, wave.open(str(HERE.parents[1] / "assets/sounds/laser.wav")) as ours:
        expect(f.getparams()[:3] == ours.getparams()[:3] and f.getnframes() == 80000, "in the format of assets/sounds, as long as was said")
    f = facts(at / "mixed.wav")
    close("an octave lower", f["tones"][0]["hertz"], 220, 1), close("twice as long", f["tones"][0]["to"], 1.0, 0.06), close("its peak", f["peak_db"], -3, 0.1)
    high = next(b for b in f["band_facts"] if b["hertz"] == 2000)
    close("the second layer is loudest where it should be", high["at"], 1.6, 0.08)
    sine = np.sin(2 * np.pi * 440 * np.arange(32000) / 32000)
    for longer in (0.5, 1.7):
        x = mix.stretch(sine, longer, 32000)
        f = hear.measure(x[:, None].astype(np.float32), 32000, {}, "")
        expect(abs(len(x) - 32000 * longer) < 2 and abs(f["tones"][0]["hertz"] - 440) < 2 and f["swings"] is None, f"stretched {longer} times it keeps its pitch, evenly")
    noise = np.random.default_rng(1).normal(0, 0.1, 64000)
    p = hear.db(hear.power(mix.filtered(noise, (1000.0,), False, 32000), 32000, np.arange(0.1, 1.9, 0.02), [350, 2800], [710, 5600]).mean(axis=0))
    close("a filter takes 12 dB an octave (two octaves up, in a band 3 octaves wider)", p[1] - p[0], -13.5, 2.5)
    wrong = {"nothing.wav\n": "no such file", "sine.wav bend=3\n": "means nothing", "sine.wav pitch=900\n": "must be", "\n": "no layers", "sine.wav from=9\n": "no sound"}
    for text, why in wrong.items():
        (at / "wrong.txt").write_text(text)
        r = tool("mix.py", at / "wrong.txt", at / "wrong.wav")
        expect(r.returncode == 1 and why in r.stderr and "Traceback" not in r.stderr and not (at / "wrong.wav").exists(), f"refused: {r.stderr.strip()[-90:]}")
    (at / "wrong.txt").write_text("sine.wav\n")
    before = (at / "sine.wav").read_bytes()
    expect(tool("mix.py", at / "wrong.txt", at / "sine.wav").returncode == 1 and (at / "sine.wav").read_bytes() == before, "a source is never overwritten")

    r = tool("compare.py", at / "burst.wav", at / "burst.wav", "--out", at / "out")
    expect(r.returncode == 0 and "0.0 dB apart" in r.stdout and (at / "out/burst and burst/compare.png").is_file(), "a sound is like itself")
    (at / "recipe.txt").write_text("burst.wav low=1000 fade=6 loud=-20\n")
    tool("mix.py", at / "recipe.txt", at / "duller.wav")
    r = tool("compare.py", at / "burst.wav", at / "duller.wav", "--out", at / "out")
    expect(r.returncode == 0 and float(r.stdout.split(" dB apart")[0].split()[-1]) > 5 and "falls 20 dB in 0." in r.stdout and "dB around 8000 Hz" in r.stdout, f"a duller, shorter one is not: {r.stdout.split('compare.png: ')[-1].strip()}")


def main():
    if len(sys.argv) > 1:
        at = pathlib.Path(sys.argv[1])
        at.mkdir(parents=True)
        measured(at), files(at), mixed(at)
    else:
        with tempfile.TemporaryDirectory() as folder:
            at = pathlib.Path(folder)
            measured(at), files(at), mixed(at)
    print(f"{failures} wrong" if failures else "all facts are right")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
