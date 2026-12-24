"""What grows when a world grows: one of our scenes 1, 4, 16 and 64 times.

    python tools/measure/copies.py                      the table: loading, memory by kind, time per pass
    python tools/measure/copies.py 1 64 --runs 3        only these, each three times, in turns
    python tools/measure/copies.py 1 64 --only paths    only some of the lines
    python tools/measure/copies.py --set light_regions=0 --name flat     with other settings, kept under a name
    python tools/measure/copies.py --rain --model night_alley_walker     as scripts/show.sh shows it, instead of still and dry
    python tools/measure/copies.py --name before --report                a table made earlier

1920x1080 with Ray Reconstruction, the camera in the middle of a lane that has
the others around it. Every start goes through tools/run/card.py: one program
at a time, 120 seconds at most. The memory of the card is watched while a scene
is loaded; a size that would need more than --most GB is not tried, judging by the one before.
Results go to build/copies.
"""
import argparse
import json
import pathlib
import re
import statistics
import subprocess
import sys
import threading

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "run"))
import card  # noqa: E402

OUT = ROOT / "build" / "copies"
LIMIT = 120
LANE = "0.1,1.15,4.9,0,-4"
STILL = ["exposure=1.3"]
SHOWN = ["exposure=1.5", "bloom=0.05", "fog=0.04", "fog_height=6", "steam=1", "rain=1"]


def used():
    """GB of the card's memory that are taken, by everybody."""
    try:
        said = subprocess.run(["nvidia-smi", "--query-gpu=memory.used", "--format=csv,noheader,nounits"], capture_output=True, text=True, timeout=10)
        return float(said.stdout.split()[0]) / 1024
    except (OSError, IndexError, ValueError, subprocess.TimeoutExpired):
        return 0.0


class Watch(threading.Thread):
    """The most that was taken while something ran."""

    def __init__(self):
        super().__init__(daemon=True)
        self.before, self.most, self.done = used(), 0.0, threading.Event()
        self.start()

    def run(self):
        while not self.done.wait(0.2):
            self.most = max(self.most, used())


def run_once(exe, copies, run, asked, file):
    models = ROOT / "assets/models"
    command = [exe, "--model", models / f"night_alley/{asked.model}.gltf", "--environment", models / "night_alley/night_sky.hdr", "--camera", asked.camera,
               "--size", "1920x1080", "--frames", asked.frames, "--benchmark", file.with_suffix(".bench")]
    for setting in ["sun_strength=0", "renderer=2", "upscaler=3", "quality=1", *(SHOWN if asked.rain else STILL), *asked.set, *([f"copies={copies}"] if copies > 1 else [])]:
        command += ["--set", setting]
    log, watch = file.with_suffix(".log"), Watch()
    with card.Lock(), open(log, "w") as out:
        code = card.run([str(part) for part in command], LIMIT, out)
    watch.done.set()
    said = log.read_text(errors="replace")
    if code != 0:
        print(said[-2500:])
        sys.exit(f"exit code {code}: {' '.join(str(part) for part in command)}")
    line = lambda begins: next((l.split(begins, 1)[1] for l in said.splitlines() if begins in l), "")
    numbers = lambda text: {name.strip(): float(value) for name, value in re.findall(r"([a-z][a-z ]*?) ([0-9.]+)(?:,|$)", text)}
    bench = json.loads(file.with_suffix(".bench").read_text())
    file.write_text(json.dumps({
        "loading, ms": numbers(line("loading in ms:")),
        "memory, MiB": numbers(line("on the card in MiB:")),
        "frame, ms": {**{p["name"]: p["median_ms"] for p in bench["passes"]}, "processor alone": bench["processor_ms_per_frame"],
                      "processor and card": bench["wall_ms_per_frame"]},
        "most memory, GB": watch.most, "memory of others, GB": watch.before,
        "warnings": [l for l in said.splitlines() if "[warn" in l],
        "regions": line("glowing triangles to choose from") or line("[info]  in "),
    }, indent=1))
    print(f"{copies} copies, run {run}: at most {watch.most:.2f} GB on the card, {watch.before:.2f} of it by others", flush=True)
    return watch.most, watch.before


def table(folder, sizes, only):
    """One column per size; the middle of all runs."""
    runs = {n: [json.loads(f.read_text()) for f in sorted(folder.glob(f"{n}_*.json"))] for n in sizes}
    runs = {n: r for n, r in runs.items() if r}
    if not runs:
        sys.exit(f"nothing measured in {folder}")
    print(f"{'copies':38}" + "".join(f"{n:>10}" for n in runs))
    for part in ("loading, ms", "memory, MiB", "frame, ms"):
        names = list(dict.fromkeys(name for r in runs.values() for one in r for name in one[part]))
        rows = {name: [statistics.median(one[part].get(name, 0.0) for one in r) for r in runs.values()] for name in names}
        if part != "frame, ms":
            rows["all of these"] = [sum(column) for column in zip(*rows.values())]
        for name, row in rows.items():
            if only and not any(word in name for word in only):
                continue
            digits = 0 if part == "loading, ms" else 1 if part == "memory, MiB" else 3
            print(f"{part + ': ' + name:38}" + "".join(f"{value:10.{digits}f}" for value in row))
    print(f"{'most memory on the card, GB':38}" + "".join(f"{statistics.median(one['most memory, GB'] - one['memory of others, GB'] for one in r):10.2f}" for r in runs.values()))
    for n, r in runs.items():
        for warning in r[0]["warnings"]:
            print(f"{n}: {warning}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("sizes", nargs="*", type=int, default=[1, 4, 16, 64])
    parser.add_argument("--runs", type=int, default=1)
    parser.add_argument("--frames", type=int, default=200)
    parser.add_argument("--name", default="now")
    parser.add_argument("--exe", type=pathlib.Path, default=ROOT / "build/linux-release/vkplay")
    parser.add_argument("--model", default="night_alley")
    parser.add_argument("--camera", default=LANE)
    parser.add_argument("--rain", action="store_true")
    parser.add_argument("--set", action="append", default=[])
    parser.add_argument("--only", action="append", default=[], help="lines that contain this (repeatable)")
    parser.add_argument("--most", type=float, default=8.0, help="GB on the card, others included")
    parser.add_argument("--report", action="store_true")
    asked = parser.parse_args()
    folder = OUT / asked.name
    folder.mkdir(parents=True, exist_ok=True)
    if not asked.report:
        for file in folder.glob("*_*.*"):
            file.unlink()
        for run in range(asked.runs):
            last = None
            for copies in asked.sizes:
                # What a copy adds is known after two sizes. The guess leaves room: everything beyond the others' share grows with the copies.
                if last and last[2] * (copies / last[0]) ** 0.5 + last[1] > asked.most:
                    print(f"{copies} copies might need more than {asked.most} GB, not tried")
                    break
                most, before = run_once(asked.exe, copies, run, asked, folder / f"{copies}_{run}.json")
                last = (copies, before, most - before)
    table(folder, asked.sizes, asked.only)


if __name__ == "__main__":
    main()
