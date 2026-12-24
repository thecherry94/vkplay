"""How long a person waits before the first picture, for several versions that take turns.

    python tools/measure/opening.py before=out/before now=build/linux-release
    python tools/measure/opening.py now=build/linux-release --scene lane lanes court --start second shaders first --rounds 3

Each version is NAME=FOLDER[:setting,...], as in passes.py. Three kinds of start:

    second    everything is in its cache, as on every day but the first
    shaders   the driver has never seen our shaders: after an update of it, or after a change of ours
    first     our textures have to be made as well: the first start ever, or the first of a new model

"until ready" is the sum of the line "loading in ms", "first picture" all that a person waits. Printed are the
median and, for these two, the quickest and the slowest. Files stay in the memory of the computer from one
run to the next; from a disk that is not, the first start of a day takes longer.
Needs the graphics card, for one to fifteen seconds a run. On Linux: scripts/dev.sh gpu python3 -B tools/measure/opening.py ...
"""
import argparse
import os
import re
import statistics
import subprocess
import sys
import tempfile
from pathlib import Path

from passes import LANE, NIGHT, ROOT, SHOW, TOWN, VIEWS, WALKER, Version

PERSON = ROOT / "assets/downloaded/night_alley_person/night_alley_person.gltf"
WALKS = ["--model", PERSON, "--environment", LANE / "night_sky.hdr"] if PERSON.exists() else WALKER
SCENES = {
    "lane": ([*WALKS, "--camera", "0.1,1.15,4.9,0,-4"], [*NIGHT, "rain=1"]),       # as scripts/show.sh shows it
    "lanes": ([*WALKS, "--camera", "0.1,1.15,4.9,0,-4"], [*NIGHT, "rain=1", "copies=64"]),
    "town": (["--model", TOWN / "town.gltf", "--environment", TOWN / "town_sky.hdr", "--camera", "0.15,1.55,-8.4,0,2"], [*NIGHT, "rain=1", "particles=1", "wind=1"]),
    "court": VIEWS["court"][:2],
}
TEXTURES = ROOT / "build/texture-cache"
READY, PICTURE = "until ready", "first picture"


def start(version, scene, kind, out):
    """One start: milliseconds by step."""
    arguments, settings = SCENES[scene]
    settings = [*SHOW, "quality=1", *settings, *version.settings]
    command = [version.program, *arguments, "--size", "1920x1080", "--frames", "3", *(word for s in settings for word in ("--set", s)),
               "--screenshot", out / f"{scene}_{version.name}.png"]
    with tempfile.TemporaryDirectory(dir=out) as empty:
        environment = dict(os.environ)
        if kind != "second":        # where the drivers of NVIDIA and Mesa keep what they have compiled
            environment |= {"__GL_SHADER_DISK_CACHE_PATH": empty, "MESA_SHADER_CACHE_DIR": empty}
        aside = TEXTURES.with_name("texture-cache.aside")
        if kind == "first" and TEXTURES.exists():
            TEXTURES.rename(aside)
        try:
            done = subprocess.run([str(c) for c in command], cwd=empty, env=environment, stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=120)
        finally:
            if aside.exists():      # what this start has made is as good as what was there
                for file in aside.iterdir():
                    TEXTURES.mkdir(exist_ok=True)
                    file.replace(TEXTURES / file.name)
                aside.rmdir()
    if done.returncode:
        sys.exit(f"exit code {done.returncode}: {' '.join(map(str, command))}\n{done.stdout[-2000:]}{done.stderr[-2000:]}")
    steps = {name.strip(): float(ms) for name, ms in re.findall(r"([a-z][a-z ]*?) ([0-9.]+)(?:,|$)", re.search(r"loading in ms: (.*)", done.stdout)[1])}
    steps[READY] = sum(steps.values())
    steps[PICTURE] = float(re.search(r"first picture came (\d+) ms", done.stdout)[1])
    return steps


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("versions", nargs="+", type=Version, metavar="NAME=FOLDER[:setting,...]")
    parser.add_argument("--scene", nargs="+", choices=list(SCENES), default=["lane", "lanes"])
    parser.add_argument("--start", nargs="+", choices=["second", "shaders", "first"], default=["second"])
    parser.add_argument("--rounds", type=int, default=5)
    parser.add_argument("--out", type=Path, default=ROOT / "build/measure/opening")
    asked = parser.parse_args()
    asked.out.mkdir(parents=True, exist_ok=True)
    for scene in asked.scene:
        for kind in asked.start:
            runs = {v.name: [] for v in asked.versions}
            for number in range(asked.rounds):
                for version in asked.versions if number % 2 == 0 else asked.versions[::-1]:
                    runs[version.name].append(start(version, scene, kind, asked.out.resolve()))
            print(f"\n{scene}, {kind} start, {asked.rounds} rounds, ms" + "".join(f"{name:>26}" for name in runs))
            for step in dict.fromkeys(step for r in runs.values() for one in r for step in one):
                row = ""
                for r in runs.values():
                    values = [one.get(step, 0) for one in r]
                    spread = f" ({min(values):.0f} to {max(values):.0f})" if step in (READY, PICTURE) else ""
                    row += f"{f'{statistics.median(values):.0f}{spread}':>26}"
                print(f"  {step:34}{row}", flush=True)


if __name__ == "__main__":
    main()
