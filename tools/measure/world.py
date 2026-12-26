"""How a large world does while somebody walks, drives or flies through it: time and memory, and which frame was the slowest.

    python tools/measure/world.py now=build/linux-release
    python tools/measure/world.py before=out/before now=build/linux-release --way walk drive flight --rounds 2
    python tools/measure/world.py all=build/linux-release less=build/linux-release:some_setting=1 --way flight

Each version is NAME=FOLDER[:setting,...], as in passes.py. The world is made by scripts/show.sh world (or show.ps1), once. The ways lie
beside it: walk.txt out of the town into the meadow, 2 metres a second; drive.txt by car, 108 km/h; flight.txt low over everything, 360 km/h.
Printed for each way are the median, the time that 95 of 100 frames stay below, and the slowest frame with its number, for the graphics card and by
the clock. The clock also sees a frame in which the processor waits for something. A single slow frame that is another one in each round is the
computer or the heat of the card; one that comes back is ours. "MiB" is all of the card's memory that the program has taken, in the last frame and at most.
Needs the graphics card. On Linux: scripts/dev.sh gpu python3 -B tools/measure/world.py ...
"""
import argparse
import json
import statistics
import subprocess
import sys
from pathlib import Path

from passes import ROOT, Version

WORLD = ROOT / "assets/made/world"
SETTINGS = ["renderer=2", "upscaler=3", "quality=3", "local_tone=0.5", "time_of_day=15.5", "day_of_year=170", "day_speed=0", "clouds=0.3", "haze=0.2", "cloud_shadows=1",
            "wind=1", "exposure=1", "auto_exposure=1", "bloom=0.05", "steam=1", "particles=1", "people=1"]
FRAMES = {"walk": 7200, "drive": 4200, "flight": 3000}      # two minutes, and all of the others; 60 a second


def run(version, way, frames, out):
    file = out / f"world_{way}_{version.name}.json"
    file.unlink(missing_ok=True)
    command = [version.program, "--model", WORLD / "world.txt", "--flight", WORLD / f"{way}.txt", "--size", "1920x1080", "--frames", frames, "--benchmark", file,
               *(word for s in [*SETTINGS, *version.settings] for word in ("--set", s))]
    done = subprocess.run([str(c) for c in command], cwd=out, stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=600)
    if done.returncode or not file.exists():
        sys.exit(f"exit code {done.returncode}: {' '.join(map(str, command))}\n{done.stdout[-2000:]}{done.stderr[-2000:]}")
    told = json.loads(file.read_text(encoding="utf-8"))
    frame = next(p for p in told["passes"] if p["name"] == "frame")
    return {"card": (frame["median_ms"], frame["p95_ms"], frame["max_ms"], frame["max_at"]),
            "clock": (told["clock_median_ms"], told["clock_p95_ms"], told["clock_max_ms"], told["clock_max_at"]),
            "memory": (told["memory_mib"], told["most_memory_mib"]),
            "textures": [line.split("textures ", 1)[1] for line in (done.stdout + done.stderr).splitlines() if "textures on the way" in line or "textures before" in line]}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("versions", nargs="+", type=Version, metavar="NAME=FOLDER[:setting,...]")
    parser.add_argument("--way", nargs="+", choices=list(FRAMES), default=list(FRAMES))
    parser.add_argument("--rounds", type=int, default=1)
    parser.add_argument("--frames", type=int, help="instead of all of a way")
    parser.add_argument("--out", type=Path, default=ROOT / "build/measure/world")
    asked = parser.parse_args()
    if not (WORLD / "world.txt").exists():
        sys.exit(f"there is no world in {WORLD}: scripts/show.sh world makes it")
    asked.out = asked.out.resolve()          # the program runs in there
    asked.out.mkdir(parents=True, exist_ok=True)
    for way in asked.way:
        rounds = [{v.name: run(v, way, asked.frames or FRAMES[way], asked.out) for v in (asked.versions if r % 2 == 0 else asked.versions[::-1])} for r in range(asked.rounds)]
        print(f"\n{way}, {asked.frames or FRAMES[way]} frames, {asked.rounds} rounds" + " " * 6 + "median      95 %   slowest frames (their numbers)            MiB, most")
        for v in asked.versions:
            for what in ("card", "clock"):
                ones = [r[v.name][what] for r in rounds]
                slow = ", ".join(f"{o[2]:.1f} ({o[3]})" for o in ones)
                memory = f"{rounds[-1][v.name]['memory'][0]:8.0f} {max(r[v.name]['memory'][1] for r in rounds):8.0f}" if what == "card" else ""
                print(f"  {v.name:14}{what:8}{statistics.median(o[0] for o in ones):12.2f}{statistics.median(o[1] for o in ones):10.2f}   {slow:42}{memory}", flush=True)
            for line in rounds[-1][v.name]["textures"]:         # with stream=1
                print(f"  {'':14}textures {line}", flush=True)


if __name__ == "__main__":
    main()
