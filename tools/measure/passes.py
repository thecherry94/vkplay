"""Where the time of a frame goes, pass by pass, for several versions that take turns.

    python tools/measure/passes.py before=out/before now=build/linux-release
    python tools/measure/passes.py large=build/linux-release:fast_groups=0 small=build/linux-release --view walk court --quality 1 3

Each version is NAME=FOLDER[:setting,...]: a release build, and settings for it if wanted. The
first is what the others are compared with. A round starts every version once, and only runs of the
same round are compared: a card that gets warm gets slower, by up to 4 % within a round of five. So every
second round goes backwards; an even number of rounds is best. Printed is the median over
all rounds, and for the whole frame how far the rounds lie apart. "all but upscale" leaves out
NVIDIA's network, which no version changes, and which is half of all the noise. "by the clock" is the
time from one frame to the next: all frames, also the slow ones, divided by their number.
A build that opens a second faster lets the card rest a second less, and then seems 1 % slower
in every pass (book, "Opening quickly"): compare builds that open equally fast.
--mean prints the means of a run instead of its medians: for work that is not done in every frame, such as trees that are bent now and then.
What `show` costs on a large screen:
    python tools/measure/passes.py before=out/before now=build/linux-release --view land world --quality 3 --screen 2560x1440 --lines 540 --mean
--write keeps the medians of one version, one view and one quality in a file; the book draws its map of a frame from one:
    python tools/measure/passes.py now=build/linux-release --view shown --quality 3 --write tools/book/frame_lane.json
Needs the graphics card, for about 20 seconds a run. On Linux: scripts/dev.sh gpu python3 -B tools/measure/passes.py ...
"""
import argparse
import json
import statistics
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
LANE = ROOT / "assets/models/night_alley"
SHOW = ["renderer=2", "upscaler=3", "exposure=1.5"]
NIGHT = ["sun_strength=0", "bloom=0.05", "fog=0.04", "fog_height=6", "steam=1"]
WALKER = ["--model", LANE / "night_alley_walker.gltf", "--environment", LANE / "night_sky.hdr"]
TOWN = ROOT / "assets/models/town"
IN_TOWN = ["--model", TOWN / "town.gltf", "--environment", TOWN / "town_sky.hdr"]
TOWN_NIGHT = [*NIGHT, "rain=1", "particles=1", "wind=1"]
COURT = ["--model", ROOT / "assets/models/showcase/showcase.gltf"]
LAND = ["--model", ROOT / "assets/made/land/land.gltf"]
WORLD = ["--model", ROOT / "assets/made/world/world.txt"]
AFTERNOON = ["time_of_day=15.5", "day_of_year=170", "day_speed=0", "clouds=0.3", "haze=0.2", "cloud_shadows=1", "wind=1", "exposure=1", "auto_exposure=1"]
# As scripts/show.sh shows them: arguments, settings, and how many frames.
VIEWS = {
    "walk": ([*WALKER, "--flight", LANE / "flight.txt"], [*NIGHT, "rain=1"], 1800),     # the whole walk through the lane, 30 s
    "lane": ([*WALKER, "--camera", "0.1,1.15,4.9,0,-4"], [*NIGHT, "rain=1"], 600),
    "shown": ([*WALKER, "--camera", "0.1,1.15,4.9,0,-4"], [*NIGHT, "rain=1", "particles=1", "wind=1"], 1800),     # all that `show` has; in 30 s somebody walks through
    "dry": ([*WALKER, "--camera", "0.1,1.15,4.9,0,-4"], NIGHT, 600),
    "town": ([*IN_TOWN, "--flight", TOWN / "flight.txt"], TOWN_NIGHT, 2700),   # over the square, down the long street, back over the roofs, 45 s
    # With everybody in it: a walk down the long street, 20 s, and a street where nobody is.
    "people": ([*IN_TOWN, "--flight", TOWN / "walk.txt"], [*TOWN_NIGHT, "people=1"], 1200),
    "empty": ([*IN_TOWN, "--camera", "10,1.7,-95,85,2"], [*TOWN_NIGHT, "people=1"], 600),
    "square": ([*IN_TOWN, "--flight", TOWN / "square.txt"], TOWN_NIGHT, 1380),
    "court": ([*COURT, "--camera", "4.2,1.65,3.75,50,-3", "--path", "orbit:0.2,4"], ["sun_azimuth=62", "sun_elevation=60", "sun_size=0.53"], 600),
    # Made by `make_land fresh assets/made/land`, as show does: the meadow, and the middle of the hamlet with a smoking chimney in sight.
    "land": ([*LAND, "--camera", "-1.6,6.79,40,-9,1"], AFTERNOON, 600),
    "hamlet": ([*LAND, "--camera", "-86.79,-40.43,-732.04,8,5"], AFTERNOON, 600),
    # Under the lime tree; down at the grass at one's feet; and the long walk through the larger world, which `show world` makes (assets/made/world).
    "lime": ([*LAND, "--camera", "5.98,2.35,5.24,18.8,1.1"], AFTERNOON, 600),
    "grass": ([*LAND, "--camera", "-2.2,8.3,51,16,-48"], AFTERNOON, 600),
    "world": ([*WORLD, "--flight", ROOT / "assets/made/world/walk.txt"], [*AFTERNOON, "bloom=0.05", "steam=1", "particles=1", "people=1"], 1800),
    "fire": ([*COURT, "--camera", "0.5,1.2,-0.45,19,-11"], ["sun_azimuth=62", "sun_elevation=60", "sun_size=0.53", "bloom=0.05"], 600),
}


class Version:
    def __init__(self, text):
        self.name, _, rest = text.partition("=")
        folder, _, settings = rest.partition(":")
        self.program = Path(folder).resolve() / ("vkplay.exe" if sys.platform == "win32" else "vkplay")
        self.settings = settings.split(",") if settings else []
        if not self.program.exists():
            sys.exit(f"{self.program} is missing: NAME=FOLDER[:setting,...], the folder of a release build")


def measure(version, view, quality, frames, out, kind="median", screen="1920x1080", lines=0):
    """One run: the median of each pass in milliseconds, or its mean."""
    arguments, settings, usual = VIEWS[view]
    settings = [*SHOW, f"quality={quality}", *([f"render_lines={lines}"] if lines else []), *settings, *version.settings]
    file = out / f"{view}_{quality}_{version.name}.json"
    file.unlink(missing_ok=True)
    command = [version.program, *arguments, "--size", screen, "--frames", frames or usual,
               *(word for s in settings for word in ("--set", s)), "--benchmark", file]
    done = subprocess.run([str(c) for c in command], cwd=out, stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=120)
    if done.returncode or not file.exists():
        sys.exit(f"exit code {done.returncode}: {' '.join(map(str, command))}\n{done.stdout[-2000:]}{done.stderr[-2000:]}")
    passes = {}
    told = json.loads(file.read_text(encoding="utf-8"))
    for p in told["passes"]:
        passes[p["name"]] = passes.get(p["name"], 0) + (statistics.mean(p["each_ms"]) if kind == "mean" else p["median_ms"])
    passes["all but upscale"] = passes["frame"] - passes.get("upscale", 0)
    passes["by the clock"] = told["wall_ms_per_frame"]
    version.card = told["gpu"]
    return passes


def one_round(versions, number, *what):
    order = list(range(len(versions)))
    done = {i: measure(versions[i], *what) for i in (order if number % 2 == 0 else order[::-1])}
    return [done[i] for i in order]


def report(view, quality, versions, rounds):
    """rounds: for each round a list of passes, one for each version."""
    names = list(dict.fromkeys(name for one in rounds for passes in one for name in passes))
    print(f"\n{view}, quality {quality}, {len(rounds)} rounds, ms" + " " * 12 + "".join(f"{v.name:>10}" for v in versions) + "  difference within a round")
    for name in names:
        row = [statistics.median(one[i].get(name, 0) for one in rounds) for i in range(len(versions))]
        apart = [statistics.median(one[i].get(name, 0) - one[0].get(name, 0) for one in rounds) for i in range(1, len(versions))]
        line = f"  {name:36}" + "".join(f"{x:10.3f}" for x in row) + "  " + "".join(f"{x:+9.3f}" for x in apart)
        if name in ("frame", "all but upscale", "by the clock"):
            for i in range(1, len(versions)):
                all_rounds = [one[i][name] - one[0][name] for one in rounds]
                line += f"  ({versions[i].name}: {min(all_rounds):+.3f} to {max(all_rounds):+.3f})"
        print(line, flush=True)


def write(file, view, quality, frames, version, rounds):
    names = list(dict.fromkeys(name for one in rounds for name in one[0]))
    table = {"view": view, "quality": quality, "size": "1920x1080", "frames": frames or VIEWS[view][2], "rounds": len(rounds), "gpu": version.card,
             "ms": {name: round(statistics.median(one[0].get(name, 0) for one in rounds), 3) for name in names}}
    file.write_text(json.dumps(table, indent=1) + "\n", encoding="utf-8", newline="\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("versions", nargs="+", type=Version, metavar="NAME=FOLDER[:setting,...]")
    parser.add_argument("--view", nargs="+", choices=list(VIEWS), default=["walk"])
    parser.add_argument("--quality", nargs="+", type=int, default=[1, 3])
    parser.add_argument("--rounds", type=int, default=4)
    parser.add_argument("--screen", default="1920x1080", help="the size of the picture")
    parser.add_argument("--lines", type=int, default=0, help="so many are rendered, whatever the screen and --quality; `show` has 540")
    parser.add_argument("--mean", action="store_true", help="means, not medians")
    parser.add_argument("--frames", type=int, default=0, help="other than usual for the view")
    parser.add_argument("--out", type=Path, default=ROOT / "build/measure/passes")
    parser.add_argument("--write", type=Path, metavar="FILE")
    asked = parser.parse_args()
    if asked.write and (asked.screen != "1920x1080" or asked.lines):
        parser.error("the book's files are for 1920x1080 and --quality")
    if asked.write and len(asked.versions) * len(asked.view) * len(asked.quality) != 1:
        parser.error("--write is for one version, one --view and one --quality")
    asked.out.mkdir(parents=True, exist_ok=True)
    for view in asked.view:
        for quality in asked.quality:
            rounds = [one_round(asked.versions, i, view, quality, asked.frames, asked.out.resolve(), "mean" if asked.mean else "median", asked.screen, asked.lines) for i in range(asked.rounds)]
            report(view, quality, asked.versions, rounds)
            if asked.write:
                write(asked.write, view, quality, asked.frames, asked.versions[0], rounds)


if __name__ == "__main__":
    main()
