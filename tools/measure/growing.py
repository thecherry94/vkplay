"""Does one see that grass comes and goes around the camera (src/base/growing.h)?

    scripts/dev.sh gpu python3 tools/measure/growing.py film <land.gltf> [--program build/linux-release] [--at <x,y,z,yaw,pitch>] [--speeds 1.4,5] [--set name=value ...]
    scripts/dev.sh gpu python3 tools/measure/growing.py cost land|world [--speeds 1.4,5,30] [--begin <seconds>] [--size 2560x1440] [--more --model <an older land>]
    scripts/dev.sh shell python3 tools/measure/growing.py judge [--part 480,780] [--map <file.png>]

The strictest test there is: the camera rests, no wind blows, the clouds stand still, and only the squares travel on as if somebody walked or drove away (`grow_drift`). Whatever
differs from the same film with resting squares is a change of squares, and nothing else moves that might hide it. On a real way everything in the picture streams past, and far
less of it is seen. The squares must not travel more than ten metres, though: whoever walks is always in the middle of the fine ones, and here they would leave the camera behind.

`cost` goes along the scene's own way at each speed and says what the frames cost in which squares change, since the median knows nothing of them: ten times a second one is dearer.

`judge` needs no card. `seen` is the measure of tools/films/eye.py, 1 is just visible; for the field alone (--part: from this row of the picture to that one), and for the strip of
20 rows that is worst. `jump`: by how much the mean light of a strip changes at most from one frame to the next, as a share of it; an eye notices about 0.01.
"""
import argparse
import json
import math
import pathlib
import statistics
import subprocess
import sys

import numpy as np
from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "films"))
import eye  # noqa: E402

OUT = ROOT / "build" / "growing"
SHOW = ["renderer=2", "upscaler=3", "quality=3", "time_of_day=15.5", "day_of_year=170", "day_speed=0", "clouds=0.3", "local_tone=0.4", "haze=0.2", "cloud_shadows=1", "exposure=1",
        "auto_exposure=1", "wind=0", "time=100"]
FRAMES, BEFORE, STRIP = 60, 60, 20


def film(o):
    exe = next(p for p in (pathlib.Path(o.program) / "vkplay", pathlib.Path(o.program) / "vkplay.exe") if p.exists())
    for speed in [0.0, *(float(s) for s in o.speeds.split(","))]:
        folder = OUT / (f"{o.name}_{speed:g}")
        folder.mkdir(parents=True, exist_ok=True)
        for old in folder.glob("f_*.ppm"):
            old.unlink()
        settings = [part for s in [*SHOW, f"grow_drift={speed:g}", *o.set] for part in ("--set", s)]
        run = subprocess.run([str(exe), "--model", o.land, "--size", "1920x1080", "--camera", o.at, *settings, "--frames", str(BEFORE + FRAMES), "--record", str(FRAMES),
                              "--screenshot", str(folder / "f.ppm")], stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=300)
        print(folder.name, "code", run.returncode, *[line for line in run.stdout.splitlines() if "grown around" in line], flush=True)
        if run.returncode:
            sys.exit(run.stdout[-2000:] + run.stderr[-2000:])


def read(folder, rows):
    pictures = sorted(folder.glob("f_*.ppm"))[-FRAMES:]
    if len(pictures) < FRAMES:
        sys.exit(f"{folder}: no film of {FRAMES} pictures")
    return np.stack([eye.light_of(np.asarray(Image.open(p))[rows[0]:rows[1], 240:1680]) for p in pictures]).astype(np.float32)


def compare(moving, resting):
    """How visible, on the whole and in the worst strip; the largest jump of a strip's light; and the map."""
    where = eye.wrong_changes(moving, resting)
    strips = range(0, where.shape[0] - STRIP + 1, STRIP)
    light = np.stack([(moving - resting)[:, i:i + STRIP].mean((1, 2)) / resting[:, i:i + STRIP].mean() for i in strips])
    return eye.one_number(where), max(eye.one_number(where[i:i + STRIP]) for i in strips), float(np.abs(np.diff(light, axis=1)).max()), where


def judge(o):
    rows = [int(n) for n in o.part.split(",")]
    resting = read(OUT / f"{o.name}_0", rows)
    for folder in sorted(OUT.glob(f"{o.name}_*"), key=lambda f: float(f.name.rsplit("_", 1)[1])):
        speed = float(folder.name.rsplit("_", 1)[1])
        if speed == 0:
            continue
        seen, worst, jump, where = compare(read(folder, rows), resting)
        print(f"{speed:5g} m/s: seen {seen:.2f}, in the worst strip {worst:.2f}, jump {jump:.4f}")
        if o.map:
            file = pathlib.Path(o.map)
            Image.fromarray(np.uint8(np.clip(where / 20, 0, 1) * 255)).save(file.with_stem(f"{file.stem}_{speed:g}"))


def way(scene, speed, begin, file):
    """The way of the scene from there on, at another speed."""
    source = ROOT / "assets" / "made" / scene / ("drive.txt" if scene == "world" and speed > 10 else "walk.txt")
    keys = [[float(n) for n in line.split()] for line in source.read_text().splitlines() if line.strip() and line[0] != "#"]
    metres = sum(math.dist((a[1], a[3]), (b[1], b[3])) for a, b in zip(keys, keys[1:]))
    scale = metres / (keys[-1][0] - keys[0][0]) / speed
    first = next((i for i, k in enumerate(keys) if k[0] >= begin), 0)
    file.write_text("".join(f"{(k[0] - keys[first][0]) * scale:.4f} " + " ".join(f"{n:g}" for n in k[1:]) + "\n" for k in keys[first:]))


def cost(o):
    OUT.mkdir(parents=True, exist_ok=True)
    print(f"{o.land}, {o.size}: ms of the card for a frame. Changes: frames in which the top level is built anew")
    for speed in (float(s) for s in o.speeds.split(",")):
        flight, result = OUT / "way.txt", OUT / f"cost_{o.name}_{o.land}_{speed:g}.json"
        way(o.land, speed, o.begin, flight)
        result.unlink(missing_ok=True)
        run = subprocess.run([str(ROOT / "scripts/show.sh"), o.land, "--size", o.size, "--flight", str(flight), "--frames", "600", "--benchmark", str(result), *o.more], cwd=ROOT,
                             stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=400)
        if run.returncode:
            sys.exit(run.stdout[-2000:] + run.stderr[-2000:])
        found = json.loads(result.read_text())
        each = {p["name"]: p["each_ms"] for p in found["passes"]}
        frame, moving = each["frame"], each["moving"]
        usual = statistics.median(moving)
        changed = [i for i, ms in enumerate(moving) if ms > usual + 0.25]
        rest = sorted(set(range(len(frame))) - set(changed))
        at = lambda values, share: sorted(values)[min(int(share * len(values)), len(values) - 1)]
        clock = found["clock_each_ms"]
        print(f"{speed:5g} m/s: median {statistics.median(frame):.2f}, 99 of 100 below {at(frame, 0.99):.2f}, slowest {max(frame):.2f}" +
              (f" | {len(changed)} of {len(frame)} change: median {statistics.median(frame[i] for i in changed):.2f}, slowest {max(frame[i] for i in changed):.2f}" if changed else " | none change") +
              f"; the others {statistics.median(frame[i] for i in rest):.2f}, slowest {max(frame[i] for i in rest):.2f} | by the clock median {statistics.median(clock):.2f}, 99 of 100 below "
              f"{at(clock, 0.99):.2f}, slowest {max(clock):.2f}", *[f"\n      {line[line.find('grown'):]}" for line in run.stdout.splitlines() if "grown around" in line], flush=True)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("what", choices=("film", "judge", "cost"))
    p.add_argument("land", nargs="?")
    p.add_argument("--program", default=str(ROOT / "build" / "linux-release"))
    p.add_argument("--at", default="8,-11.7,-112,12,-4")
    p.add_argument("--speeds", default="1.4,5")
    p.add_argument("--name", default="field")
    p.add_argument("--part", default="540,1080")
    p.add_argument("--map")
    p.add_argument("--begin", type=float, default=0)
    p.add_argument("--size", default="2560x1440")
    p.add_argument("--more", nargs=argparse.REMAINDER, default=[])
    p.add_argument("--set", action="append", default=[])
    o = p.parse_args()
    if o.what == "cost":
        o.speeds = o.speeds if o.speeds != p.get_default("speeds") else "1.4,5,30"
        return cost(o)
    if any(abs(float(v)) * (BEFORE + FRAMES) / 60 > 10 for v in o.speeds.split(",")):
        p.error("the squares would leave the camera behind: not more than 5 metres a second")
    if o.what == "film" and not o.land:
        p.error("which land?")
    (film if o.what == "film" else judge)(o)


if __name__ == "__main__":
    main()
