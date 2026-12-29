"""Are the facts right? Films whose truth is known, because they are calculated here, go through look.py and compare.py.

    python3 tools/video/test_video_tools.py [folder to keep the files in]

Needs ffmpeg with libx264 and aac. About a minute on two cores. Exit code 1 if anything is wrong.
"""
import concurrent.futures
import json
import pathlib
import subprocess
import sys
import tempfile
import threading
import wave

import numpy as np
from PIL import Image

HERE, RATE, W, H = pathlib.Path(__file__).resolve().parent, 60, 640, 360
said = threading.local()                                        # two parts run at the same time; each keeps its lines together


def expect(ok, what):
    said.failures += not ok
    said.lines.append(("ok    " if ok else "FAIL  ") + what)


def close(what, is_, should, within):
    expect(is_ is not None and abs(is_ - should) <= within, f"{what}: {is_} (should be {should:g}, within {within:g})")


def pattern(seed, w=1600, h=1000):
    """Spots of all sizes, as a landscape has them."""
    chance, out = np.random.default_rng(seed), np.zeros((h, w), np.float32)
    for size, strong in ((4, 18), (12, 30), (40, 35)):
        small = Image.fromarray(chance.normal(0, 1, (h // size + 2, w // size + 2)).astype(np.float32))
        out += strong * np.asarray(small.resize((w, h), Image.BICUBIC))
    return np.clip(out + 100, 0, 255)


FIELD, OTHER = pattern(1), pattern(2)
Y, X = np.mgrid[0:H, 0:W].astype(np.float32)


def seen(field, dx=0.0, dy=0.0, zoom=1.0, turn=0.0):
    """The field after everything in the picture has moved by dx, dy, has grown around the middle and turned clockwise (degrees)."""
    x, y = X - W / 2 + 0.5, Y - H / 2 + 0.5
    c, s = np.cos(np.radians(turn)) / zoom, np.sin(np.radians(turn)) / zoom
    u, v = c * x + s * y + 800 - dx, -s * x + c * y + 500 - dy
    i, j = np.floor(u).astype(int), np.floor(v).astype(int)
    a, b = u - i, v - j
    return (field[j, i] * (1 - a) + field[j, i + 1] * a) * (1 - b) + (field[j + 1, i] * (1 - a) + field[j + 1, i + 1] * a) * b


def ball(p, x, y, r=34):
    """A ball with a pattern of its own in front of the picture p."""
    cover = np.clip(r - np.hypot(X - x, Y - y), 0, 1)
    look = 170 + 60 * np.sin((X - x) / 5) * np.cos((Y - y) / 7)
    return p * (1 - cover) + look * cover


def film(path, frames, sound=None, *more, rate=RATE):
    """Frames (arrays of brightness, or of colours) as an mp4."""
    first = next(frames := iter(frames))
    h, w = first.shape[:2]
    command = ["ffmpeg", "-nostdin", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "gray" if first.ndim == 2 else "rgb24", "-s", f"{w}x{h}", "-r", str(rate), "-i", "pipe:0", *(["-i", str(sound)] if sound else []),
               "-c:v", "libx264", "-preset", "veryfast", "-crf", "16", "-threads", "2", *(["-c:a", "aac"] if sound else []), *(more or ["-pix_fmt", "yuv420p"]), str(path)]
    p = subprocess.Popen(command, stdin=subprocess.PIPE)
    for f in (first, *frames):
        p.stdin.write(np.clip(f, 0, 255).astype(np.uint8).tobytes())
    p.stdin.close()
    assert p.wait(60) == 0, f"ffmpeg could not write {path}"
    return path


def tool(name, *words):
    return subprocess.run([sys.executable, str(HERE / name), *map(str, words)], capture_output=True, text=True, timeout=300)


def facts(path, out, *more, folder=None):
    r = tool("look.py", path, "--out", out, *more)
    expect(r.returncode == 0 and "Traceback" not in r.stderr, f"{path.name} is looked at {r.stderr.strip()[-300:]}")
    said.lines.append("      " + r.stdout.strip().split("facts.txt: ")[-1][:500])
    return json.loads((out / (folder or path.stem) / "facts.json").read_text())


def thing_of(f):
    return max(f["things"], key=lambda t: t["to"] - t["from"], default={"peak_speed": None, "jumps": [], "events": [], "changes": [], "unevenness_percent": None})


def quiet(f, *but):
    """Nothing is reported that is not there."""
    for name in ("cuts", "odd_frames", "torn", "flicker", "flashes", "leaps"):
        if name not in but:
            expect(not f[name], f"no {name.replace('_', ' ')} {f[name][:2] if f[name] else ''}")
    if "repeated" not in but:
        expect(f["repeated"]["count"] == 0, f"no repeated frames ({f['repeated']['count']})")


def things(at, out):
    ground = 0.5 * seen(FIELD)
    way = lambda i: 80 + 3.7 * i                                # noqa: E731
    f = facts(film(at / "even.mp4", (ball(ground, way(i), 180) for i in range(120))), out)
    quiet(f)
    t = thing_of(f)
    close("speed of an even thing, w/s", t["peak_speed"], 3.7 * 60 / W, 0.02)
    expect(t["unevenness_percent"] is not None and t["unevenness_percent"] < 6 and not t["jumps"], f"it moves evenly ({t['unevenness_percent']} %)")
    expect(f["whole_picture"]["peak_speed"] < 0.01, "the picture itself rests")
    expect(f["rate"] == 60 and f["frames"] == 120 and f["new_pictures_per_second"] == 60, "60 frames a second, all of them new")

    f = facts(film(at / "jump.mp4", (ball(ground, way(i) + 90 * (i >= 60), 180) for i in range(120))), out)
    quiet(f, "leaps")
    found = [j["frame"] for j in f["leaps"] + thing_of(f)["jumps"]]
    expect(found == [60], f"it jumps at frame 60: {found}")
    expect("at 1.000 s" in f["words"] and "jumps" in f["words"], "and the first paragraph says so")

    f = facts(film(at / "repeats.mp4", (ball(ground, way(i - (i in (40, 70, 71))) - 3.7 * (i == 71), 180) for i in range(120))), out)
    quiet(f, "repeated")
    expect(f["repeated"]["frames"] == [40, 70, 71], f"frames 40, 70 and 71 are repeated: {f['repeated']['frames']}")
    f = facts(film(at / "half.mp4", (ball(ground, way(i // 2 * 2), 180) for i in range(80))), out)
    expect(f["repeated"]["every"] == 2, "every second frame is a repeated one"), close("so there are really so many a second", f["new_pictures_per_second"], 30, 1)
    f = facts(film(at / "comb.mp4", (ball(ground, way(i if i < 60 else i // 2 * 2 + 0.3 * (i % 2)), 180) for i in range(120))), out)
    expect(len(f["combs"]) == 1 and abs(f["combs"][0]["from"] - 1) < 0.12 and f["combs"][0]["to"] > 1.85, f"from 1 s on it moves mostly in every second frame: {f['combs']}")


def pan(speed):
    x = 0
    for v in speed:
        x += v
        yield seen(FIELD, -x)


def pan_speeds():
    """From rest to 5 pixels a frame and back: softly, and at once."""
    t = np.arange(120) / RATE
    ease = lambda q: np.clip(q, 0, 1) ** 2 * (3 - 2 * np.clip(q, 0, 1))     # noqa: E731
    return 5 * ease((t - 0.3) / 0.5) * (1 - ease((t - 1.2) / 0.5)), 5.0 * ((t >= 0.5) & (t < 1.5))


def movements(at, out):
    soft, abrupt = pan_speeds()
    f = facts(film(at / "soft.mp4", pan(soft)), out)
    quiet(f)
    e = f["whole_picture"]["events"]
    expect(len(e) == 1, "one movement from rest to rest")
    close("its speed, w/s", e[0]["speed"], 5 * 60 / W, 0.02), close("it rises in ms", e[0]["rises_in_ms"], 304, 50), close("and falls in ms", e[0]["falls_in_ms"], 304, 50)
    close("it went so far to the left", f["whole_picture"]["way_right"], -5 * 0.9 * 60 / W, 0.03)
    soft = e[0]
    f = facts(film(at / "abrupt.mp4", pan(abrupt)), out)
    quiet(f)
    e = f["whole_picture"]["events"]
    expect(len(e) == 1 and e[0]["rises_in_ms"] <= 70 and e[0]["falls_in_ms"] <= 70, f"the abrupt one rises and falls at once ({e[0]['rises_in_ms']}, {e[0]['falls_in_ms']} ms)")
    expect(e[0]["jerk_against_speed"] > 8 * soft["jerk_against_speed"], f"and is much harder ({e[0]['jerk_against_speed']} against {soft['jerk_against_speed']})")
    c = f["whole_picture"]["changes"]
    expect([q["kind"] for q in c] == ["starts", "stops"] and abs(c[0]["time"] - 0.5) < 0.035 and abs(c[1]["time"] - 1.5) < 0.035, f"it starts at 0.5 s and stops at 1.5 s: {[(q['kind'], q['time']) for q in c]}")

    n = 90
    f = facts(film(at / "zoom.mp4", (seen(FIELD, 0, 0, 1.3 ** (i / (n - 1)), 25 * i / (n - 1)) for i in range(n))), out)
    quiet(f)
    close("it grew by", f["whole_picture"]["zoom"], 1.3, 0.015), close("it turned by degrees", f["whole_picture"]["turn_degrees"], 25, 0.7), close("it went right by", f["whole_picture"]["way_right"], 0, 0.01)
    expect(f["whole_picture"]["unevenness_percent"] < 5, f"evenly ({f['whole_picture']['unevenness_percent']} %)")

    hud = np.zeros((H, W), bool)                                # more than half of the picture rests on top of what moves, as a cockpit does
    hud[200:], hud[:, :60], hud[:, 580:] = True, True, True
    f = facts(film(at / "cockpit.mp4", (np.where(hud, 0.6 * seen(OTHER), seen(FIELD, 3 * i, 1.0 * i)) for i in range(60))), out)
    close("behind a cockpit the world moves with w/s", f["whole_picture"]["peak_speed"], np.hypot(3, 1) * 60 / W, 0.02)

    def torn():
        for i in range(60):
            p = seen(FIELD, 6 * i)
            if i in (25, 40):
                p[150:] = seen(FIELD, 6 * (i - 1))[150:]
            yield p
    f = facts(film(at / "torn.mp4", torn()), out)
    quiet(f, "torn")
    expect([q["frame"] for q in f["torn"]] == [25, 40] and abs(f["torn"][0]["height"] - 150 / H) < 0.06, f"frames 25 and 40 are torn at 0.42 of the height: {f['torn']}")


def lights(at, out):
    ground = seen(FIELD)
    f = facts(film(at / "flicker.mp4", (ground * (1 + 0.1 * np.sin(2 * np.pi * 10 * i / RATE)) for i in range(90))), out)
    quiet(f, "flicker")
    expect(len(f["flicker"]) == 1 and f["flicker"][0]["where"] == "the whole picture", "the whole picture flickers")
    close("with Hz", (f["flicker"] or [{"hertz": 0}])[0]["hertz"], 10, 0.4), close("and % from dark to bright", (f["flicker"] or [{"percent": 0}])[0]["percent"], 20, 4)

    def lamp():
        for i in range(90):
            p = ground.copy()
            p[20:90, 500:600] *= 1 + 0.3 * np.sign(np.sin(2 * np.pi * 7 * (i + 0.5) / RATE))
            yield p
    f = facts(film(at / "lamp.mp4", lamp()), out)
    best = (f["flicker"] or [{"hertz": 0, "where": ""}])[0]
    close("a lamp flickers with Hz", best["hertz"], 7, 0.4), expect(best["where"] == "top right", f"at the top right: {best['where']}")
    quiet(f, "flicker", "flashes")

    def panel():
        for i in range(90):
            p = ground.copy()
            if i >= 40 and sum(i >= k for k in (40, 43, 51, 55, 70)) % 2:
                p[200:330, 420:600] = 30
            yield p
    f = facts(film(at / "panel.mp4", panel()), out)
    expect(len(f["blinks"]) == 1 and f["blinks"][0]["changes"] == 5 and f["blinks"][0]["where"] == "bottom right", f"a panel blinks unevenly, 5 changes: {f['blinks']}")

    f = facts(film(at / "cut.mp4", (seen(FIELD if i < 50 else OTHER, 2 * i) for i in range(80))), out)
    quiet(f, "cuts")
    expect([c["frame"] for c in f["cuts"]] == [50], f"a cut at frame 50: {f['cuts']}"), expect(not f["whole_picture"]["jumps"], "that is no jump")
    f = facts(film(at / "odd.mp4", (seen(FIELD, 2 * i + 40 * (i == 50)) for i in range(80))), out)
    quiet(f, "odd_frames")
    expect([c["frame"] for c in f["odd_frames"]] == [50], f"frame 50 is out of line: {f['odd_frames']}")


def sounds(at, out):
    x = np.zeros(2 * 48000)
    click = np.exp(-np.arange(9600) / 1500) * np.random.default_rng(3).normal(0, 0.25, 9600)
    a = int((60 / RATE + 0.080) * 48000)
    x[a:a + 9600] += click
    with wave.open(str(at / "click.wav"), "wb") as w:
        w.setnchannels(1), w.setsampwidth(2), w.setframerate(48000)
        w.writeframes(np.round(np.clip(x, -1, 1) * 32767).astype("<i2").tobytes())
    ground = 0.6 * seen(FIELD)
    glow = np.exp(-((X - 200) ** 2 + (Y - 120) ** 2) / 90 ** 2)
    f = facts(film(at / "flash.mp4", (ground + (230 * np.exp(-(i - 60) / 8) if i >= 60 else 0) * glow for i in range(120)), at / "click.wav"), out)
    quiet(f, "flashes")
    expect([q["frame"] for q in f["flashes"]] == [60] and f["flashes"][0]["falls_back"], f"one flash at frame 60: {f['flashes']}")
    pairs = (f["sound"] or {}).get("pairs", [])
    expect(len(pairs) == 1, "one sound belongs to it"), close("it is late by ms", pairs[0]["sound_later_by_ms"] if pairs else None, 80, 12)
    f = facts(at / "flash.mp4", out, "--from", 0.5, "--to", 1.7, folder="flash from 0.5 to 1.7")
    pairs = (f["sound"] or {}).get("pairs", [])
    close("the same in a part of it", pairs[0]["sound_later_by_ms"] if pairs else None, 80, 14), close("and its time counts from the beginning of the file", f["flashes"][0]["time"] if f["flashes"] else None, 1.0, 0.02)


def odd_files(at, out):
    few = [np.stack([seen(FIELD, 4 * i)] * 3, axis=2)[:301, :333] for i in range(20)]
    f = facts(film(at / "odd sizes.mkv", iter(few), None, "-pix_fmt", "yuv444p"), out)
    expect((f["width"], f["height"]) == (333, 301) and f["sound"] is None, "odd sizes, no sound")
    facts(film(at / "one.mp4", iter(few[:1]), None, "-vf", "crop=332:300", "-pix_fmt", "yuv420p"), out)
    pics = at / "frames"
    pics.mkdir()
    for i, p in enumerate(few):
        Image.fromarray(np.clip(p, 0, 255).astype(np.uint8)).save(pics / f"f_{i + 7}.png")
    f = facts(pics, out, "--fps", 30)
    expect(f["frames"] == 20 and f["rate"] == 30, "a folder of pictures, 30 a second"), close("moves as it should", f["whole_picture"]["peak_speed"], 4 * 30 / 333, 0.02)

    film(at / "uneven.mp4", (seen(FIELD, 4 * i) for i in range(60)), None, "-vf", "setpts='(N+3*gte(N,30))/60/TB'", "-fps_mode", "vfr", "-video_track_timescale", "6000", "-pix_fmt", "yuv420p")
    f = facts(at / "uneven.mp4", out)
    expect(f["frame_times"]["late_count"] == 1 and f["frame_times"]["late"][0]["frame"] == 30, f"frame 30 comes late: {f['frame_times']}")
    subprocess.run(["ffmpeg", "-nostdin", "-v", "error", "-y", "-display_rotation", "90", "-i", str(at / "uneven.mp4"), "-c", "copy", str(at / "turned.mp4")], check=True)
    f = facts(at / "turned.mp4", out)
    expect((f["width"], f["height"]) == (H, W), "a film stored on its side is upright")
    film(at / "hdr.mp4", (seen(FIELD, 4 * i) for i in range(12)), None, "-pix_fmt", "yuv420p10le", "-color_primaries", "bt2020", "-color_trc", "smpte2084", "-colorspace", "bt2020nc", "-x264-params", "colorprim=bt2020:transfer=smpte2084:colormatrix=bt2020nc")
    f = facts(at / "hdr.mp4", out)
    expect(f.get("colours") == "HDR (PQ)" and f["frames"] == 12, "an HDR film")

    (at / "junk.mp4").write_bytes(bytes(range(256)) * 40), (at / "empty.mp4").write_bytes(b""), (at / "list.mp4").write_text(f"#EXTM3U\n#EXTINF:1,\nfile://{at}/even.mp4\n")
    half = (at / "even.mp4").read_bytes()
    (at / "half.mkv").write_bytes(half[:len(half) // 2])
    for name in ("junk.mp4", "empty.mp4", "list.mp4", "half.mkv", "not there.mp4", "click.wav"):
        r = tool("look.py", at / name, "--out", out)
        expect(r.returncode == 1 and "Traceback" not in r.stderr and len(r.stderr.strip().splitlines()) == 1, f"refused with a sentence: {r.stderr.strip()[-150:]}")


def close_looks(at, out):
    ease = pan_speeds()
    for name, speed in zip(("softer", "harder"), ease):
        film(at / f"{name}.mp4", pan(speed))
    r = tool("look.py", at / "jump.mp4", "--at", 1.0, "--out", out)
    expect(r.returncode == 0 and (out / "jump/at_1.00.png").is_file() and (out / "jump/facts.json").is_file(), f"a close look {r.stderr[-300:]}")
    for name in ("sheet.png", "strips.png", "motion.png", "facts.txt"):
        expect((out / "jump" / name).is_file(), f"there is {name}")
    r = tool("compare.py", at / "softer.mp4", at / "harder.mp4", "--out", out, "--shift", 0)
    expect(r.returncode == 0 and "rise" in r.stdout and all((out / "softer and harder" / n).is_file() for n in ("sheet.png", "strips.png", "motion.png", "compare.txt")), f"two films side by side: {r.stdout.strip()[-300:]} {r.stderr[-300:]}")
    film(at / "later.mp4", (ball(0.5 * seen(FIELD), 80 + 3.7 * max(0, i - 24) + 90 * (i >= 84), 180) for i in range(130)))
    r = tool("compare.py", at / "jump.mp4", at / "later.mp4", "--out", out)
    expect(r.returncode == 0 and "0.40 s" in r.stdout, f"the second begins 0.40 s later: {r.stdout.strip()[-300:]} {r.stderr[-300:]}")


def main():
    def one(parts, at):
        said.failures, said.lines = 0, []
        for part in parts:
            try:
                part(at, at / "out")
            except Exception as why:                            # the other parts are still worth knowing
                expect(False, f"{part.__name__} broke off: {type(why).__name__}, {why}")
        print("\n".join(said.lines), flush=True)
        return said.failures

    def all_of(at):
        with concurrent.futures.ThreadPoolExecutor(2) as two:
            return sum(two.map(one, [(things, close_looks, sounds), (movements, lights, odd_files)], (at, at)))
    if len(sys.argv) > 1:
        at = pathlib.Path(sys.argv[1])
        at.mkdir(parents=True)
        failures = all_of(at)
    else:
        with tempfile.TemporaryDirectory() as folder:
            failures = all_of(pathlib.Path(folder))
    print(f"{failures} wrong" if failures else "all facts are right")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
