"""Water that drips and runs, on the graphics card: is it sound, and what does it cost?

    python tools/measure/water.py                     from harmless to demanding: small pictures with validation
    python tools/measure/water.py time                each part on and off in turns, at 1920x1080 with Ray Reconstruction
    python tools/measure/water.py --list              all steps
    python tools/measure/water.py --report            all times so far

As tools/measure/wet.py, from which it takes nearly everything: every start goes
through tools/run/card.py. What it makes goes to build/water. The limit is 0.1 ms
for each part.
"""
import argparse
import json
import pathlib
import statistics
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import wet  # noqa: E402
from wet import LANE, OWN, ROOT, RR, SHOW  # noqa: E402

wet.OUT = ROOT / "build" / "water"
PLACES = {
    "lane": LANE,
    "window": "1.75,1.5,-6.3,-85,-2",       # 65 cm before the mender's window: it fills the picture
    "shop": "1.4,1.5,-6.0,-82,-2",          # one metre before it, the frame around it in view
    "across": "0.4,1.5,-6.0,-80,-2",        # two metres before it, where drops begin to fade
    "bar": "0.9,1.45,0.6,40,2",             # a curtain of drops from the edge of its canopy
}
MEASURED = [("window", "pane_drops"), ("shop", "pane_drops"), ("across", "pane_drops"), ("lane", "pane_drops"), ("lane", "drips"), ("bar", "drips")]
RUNS, PASSES = 5, ("pane drops", "rain", "rain light", "frame")


def validate(place, way):
    def step():
        wet.vkplay(ROOT, "night_alley_walker", PLACES[place], "641x359", [*way, *SHOW, "time=5", "rain=1"], "--validate", "--frames", 6, "--screenshot", wet.OUT / "validate.png")
        print("no validation errors:", place, " ".join(way))
    return step


def in_turns(place, part):
    """In turns, because a card does not always run at the same speed."""
    def step():
        for run in range(RUNS):
            for on in (1, 0):
                wet.vkplay(ROOT, "night_alley_walker", PLACES[place], "1920x1080", [*RR, *SHOW, "rain=1", "time=9", "time=-1@1", f"{part}={on}"],
                           "--frames", 300, "--benchmark", wet.OUT / f"{place}_{part}_{on}_{run}.json")
    return step


def times(place, part):
    lines = []
    for on in (1, 0):
        files = [wet.OUT / f"{place}_{part}_{on}_{run}.json" for run in range(RUNS)]
        if not all(f.exists() for f in files):
            return []
        runs = [{p["name"]: p["median_ms"] for p in json.loads(f.read_text())["passes"]} for f in files]
        lines.append(f"{place:8}{part}={on}  " + " | ".join(f"{p} {statistics.median(r.get(p, 0) for r in runs):.3f}" for p in PASSES))
    return lines


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("steps", nargs="*", default=["validate"], help="beginnings of names")
    parser.add_argument("--list", action="store_true", help="name all steps")
    parser.add_argument("--report", action="store_true", help="only the times so far")
    asked = parser.parse_args()
    wet.OUT.mkdir(parents=True, exist_ok=True)
    steps = {f"validate_{place}_{name}": validate(place, way) for name, way in (("raster", ["renderer=0"]), ("own", OWN), ("rr", RR)) for place in PLACES}
    steps |= {f"time_{place}_{part}": in_turns(place, part) for place, part in MEASURED}
    if asked.list:
        print("\n".join(steps))
        return
    if not asked.report:
        chosen = [name for name in steps if any(name.startswith(wanted) for wanted in asked.steps)]
        if not chosen:
            sys.exit("no step begins with " + " or ".join(asked.steps))
        for name in chosen:
            steps[name]()
    print(f"time in ms, median of {RUNS} runs")
    for place, part in MEASURED:
        for line in times(place, part):
            print("  " + line)


if __name__ == "__main__":
    main()
