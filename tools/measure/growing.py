"""Does one see that grass comes and goes around the camera (src/base/growing.h)?

    scripts/dev.sh gpu python3 tools/measure/growing.py film <land.gltf> [--program build/linux-release] [--at <x,y,z,yaw,pitch>] [--speeds 1.4,5] [--set name=value ...]
    scripts/dev.sh shell python3 tools/measure/growing.py judge [--part 480,780] [--map <file.png>]

The strictest test there is: the camera rests, no wind blows, the clouds stand still, and only the squares travel on as if somebody walked or drove away (`grow_drift`). Whatever
differs from the same film with resting squares is a change of squares, and nothing else moves that might hide it. On a real way everything in the picture streams past, and far
less of it is seen. The squares must not travel more than ten metres, though: whoever walks is always in the middle of the fine ones, and here they would leave the camera behind.

`judge` needs no card. `seen` is the measure of tools/films/eye.py, 1 is just visible; for the field alone (--part: from this row of the picture to that one), and for the strip of
20 rows that is worst. `jump`: by how much the mean light of a strip changes at most from one frame to the next, as a share of it; an eye notices about 0.01.
"""
import argparse
import pathlib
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


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("what", choices=("film", "judge"))
    p.add_argument("land", nargs="?")
    p.add_argument("--program", default=str(ROOT / "build" / "linux-release"))
    p.add_argument("--at", default="8,-11.7,-112,12,-4")
    p.add_argument("--speeds", default="1.4,5")
    p.add_argument("--name", default="field")
    p.add_argument("--part", default="540,1080")
    p.add_argument("--map")
    p.add_argument("--set", action="append", default=[])
    o = p.parse_args()
    if any(abs(float(v)) * (BEFORE + FRAMES) / 60 > 10 for v in o.speeds.split(",")):
        p.error("the squares would leave the camera behind: not more than 5 metres a second")
    if o.what == "film" and not o.land:
        p.error("which land?")
    (film if o.what == "film" else judge)(o)


if __name__ == "__main__":
    main()
