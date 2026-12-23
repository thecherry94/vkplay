"""Thin glass on the graphics card: is it sound, and what does it cost?

    python tools/measure/glass.py                     from harmless to demanding: small pictures with validation
    python tools/measure/glass.py still               pictures to look at
    python tools/measure/glass.py time dry --against <checkout without glass>
                                                      the lane with panes beside the lane without, and
                                                      scenes without any, which must stay as they are
    python tools/measure/glass.py ask_time            the same with every ray looking for panes, as before there were boxes
    python tools/measure/glass.py --list              all steps
    python tools/measure/glass.py --report            all times so far

As tools/measure/wet.py, from which it takes nearly everything: every start goes
through tools/run/card.py, one at a time and at most 90 seconds long. What it makes
goes to build/glass. The first step that fails ends everything. The limit for the cost is
0.4 ms at 1920x1080 with Ray Reconstruction (docs/superpowers/specs/2026-12-23-glass-design.md).
"""
import argparse
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import wet  # noqa: E402
from wet import COURT, LANE, OWN, ROOT, RR  # noqa: E402

wet.OUT = ROOT / "build" / "glass"
ROOM, ROOM_POSE = "../reference/glass", "0.3,1.25,2.7,6,-14"        # beside the lane's folder; under its night sky
PLACES = {
    "lane": LANE,
    "shop": "-1.0,1.5,-2.9,-42,1",
    "workshop": "0.55,1.55,-5.2,-70,-3",
    "vending": "0.35,1.45,-0.9,-60,-5",
    "window": "0.1,1.55,5.6,47,2",
}
WAYS = {
    "raster": ["renderer=0"],                                       # panes are plates here
    "own": OWN,
    "reference": ["renderer=1", "samples=6"],
    "fast": ["renderer=1", "samples=6", "fast=1"],
    "rr": RR,
}


def validate(scene, camera, size, settings):
    def step():
        wet.vkplay(ROOT, scene, camera, size, [*settings, "exposure=1.3"], "--validate", "--frames", 6, "--screenshot", wet.OUT / "validate.png")
        print("no validation errors:", scene, size, " ".join(settings))
    return step


def still(name, camera, way):
    def step():
        file = wet.OUT / f"still_{name}.png"
        wet.vkplay(ROOT, "night_alley", camera, "1920x1080", [*way, "exposure=1.3", "bloom=0.05", "time=3"], "--frames", 60, "--screenshot", file)
        print(file)
    return step


def all_steps():
    steps = {}
    for name, way in WAYS.items():
        # Ray Reconstruction wants more than a few pixels.
        steps[f"validate_small_{name}"] = validate(ROOM, ROOM_POSE, "320x180" if name == "rr" else "64x64", way)
    for name, way in WAYS.items():
        steps[f"validate_sun_{name}"] = validate(ROOM, ROOM_POSE, "641x359", [*way, "sun_strength=3"])
        steps[f"validate_lane_{name}"] = validate("night_alley_walker", PLACES["shop"], "641x359", [*way, "time=5"])
        steps[f"validate_rain_{name}"] = validate("night_alley_walker", LANE, "641x359", [*way, "time=5", "rain=1", "fog=0.04", "steam=1", "bloom=0.05"])
    for name, camera in PLACES.items():
        for how in ("own", "rr"):
            steps[f"still_{name}_{how}"] = still(f"{name}_{how}", camera, WAYS[how])
    for place in ("lane", "shop"):
        for how in ("rr", "own"):
            for who, tree in (("here", lambda: ROOT), ("there", wet.against)):
                name = f"time_{place}_{how}_{who}"
                steps[name] = wet.time(name, "night_alley_walker", PLACES[place], WAYS[how], tree)
            # Every ray looks for panes, also where there are none: what the boxes around them save.
            steps[f"ask_time_{place}_{how}"] = wet.time(f"ask_time_{place}_{how}", "night_alley_walker", PLACES[place], [*WAYS[how], "pane_boxes=0"])
    for name, camera, settings, frames in (("court_raster", COURT, ["renderer=0"], 4), ("court_realtime", COURT, ["renderer=2"], 20),
                                           ("court_reference", COURT, ["renderer=1", "samples=16"], 16), ("court_rr", COURT, RR, 20)):
        steps[f"dry_{name}"] = wet.dry(name, "court", camera, settings, frames)
    for who, tree in (("here", lambda: ROOT), ("there", wet.against)):
        steps[f"dry_time_court_{who}"] = wet.time(f"dry_time_court_{who}", "court", COURT, RR, tree)
    return steps


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("steps", nargs="*", default=["validate"], help="beginnings of names")
    parser.add_argument("--against", type=pathlib.Path, help="a checkout without glass, with a release build, for the steps time_* and dry_*")
    parser.add_argument("--list", action="store_true", help="name all steps")
    parser.add_argument("--report", action="store_true", help="only the times so far")
    asked = parser.parse_args()
    wet.OTHER = asked.against.resolve() if asked.against else None
    wet.OUT.mkdir(parents=True, exist_ok=True)
    steps = all_steps()
    if asked.list:
        print("\n".join(steps))
        return
    if not asked.report:
        chosen = [name for name in steps if any(name.startswith(wanted) for wanted in asked.steps)]
        if not chosen:
            sys.exit("no step begins with " + " or ".join(asked.steps))
        for name in chosen:
            steps[name]()
    print("time in ms, median of three runs; here: with panes, there: without, ask: with panes and without boxes")
    for line in filter(None, (wet.times(name) for name in steps if "time" in name)):
        print("  " + line)


if __name__ == "__main__":
    main()
