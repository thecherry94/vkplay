"""What wet surfaces and splashes cost, and how calm they are. On the graphics card.

    python tools/measure/wet.py                     validation, time and stills
    python tools/measure/wet.py time splash_time    only steps whose names begin so
    python tools/measure/wet.py dry --against <checkout>    dry pictures and times beside another version's
    python tools/measure/wet.py film truth          films and their truth: an hour or more
    python tools/measure/wet.py --list              all steps
    python tools/measure/wet.py --report            all numbers so far

Needs a release build of this checkout (and of the other). Every start of vkplay
goes through tools/run/card.py: one program at a time, stopped after 90 seconds,
and the driver's log is read afterwards. Steps can be repeated; what they make
goes to build/wet. The first validation run that fails ends everything.

The films are compared with the reference, picture by picture, because drops
that sparkle do so in every film alike: two films of different noise would not
show it. That part needs numpy and Pillow.
"""
import argparse
import json
import pathlib
import statistics
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "run"))
import card  # noqa: E402

OUT = ROOT / "build" / "wet"
LIMIT = 90                                                  # seconds for one start of vkplay
RR = ["renderer=2", "upscaler=3", "quality=1"]              # Ray Reconstruction
OWN = ["renderer=2", "upscaler=1", "scale=0.667"]           # our denoiser and our upscaler
SHOW = ["exposure=1.5", "bloom=0.05", "fog=0.04", "fog_height=6", "steam=1"]
STILL_AIR = ["rings=0", "streaks=0", "splashes=0", "drips=0", "pane_drops=0"]     # what falls has no truth to be compared with
LANE, LOW = "0.1,1.15,4.9,0,-4", "0.05,0.6,3.35,8,-22"      # down the lane; close over its large puddle
COURT = "4.2,1.65,3.75,50,-3"
PASSES = ("gbuffer", "guides", "paths", "denoise", "compose", "upscale", "rings", "rain", "frame")


def vkplay(tree, scene, camera, size, settings, *more):
    """Runs it on one of our scenes. Stops this program if it fails."""
    models = tree / "assets" / "models"
    exe = next((e for e in (tree / "build/release/vkplay.exe", tree / "build/linux-release/vkplay") if e.exists()), None)
    if exe is None:
        sys.exit(f"no release build in {tree}")
    if scene == "court":
        command = [exe, "--model", models / "showcase/showcase.gltf"]
        settings = ["sun_azimuth=62", "sun_elevation=40", "sun_size=0.53", *settings]
    else:
        command = [exe, "--model", models / f"night_alley/{scene}.gltf", "--environment", models / "night_alley/night_sky.hdr"]
        settings = ["sun_strength=0", *settings]
    command += ["--camera", camera, "--size", size, *more]
    for setting in settings:
        command += ["--set", setting]
    log = OUT / "log.txt"
    with card.Lock(), open(log, "w") as out:
        code = card.run([str(part) for part in command], LIMIT, out)
    if code != 0:
        print(log.read_text(errors="replace")[-2500:])
        sys.exit(f"exit code {code}: {' '.join(str(part) for part in command)}")


# ---- Steps ---------------------------------------------------------------------

def validate(settings):
    def step():
        vkplay(ROOT, "night_alley_walker", LANE, "641x359", [*settings, "time=5"], "--validate", "--frames", 6, "--screenshot", OUT / "validate.png")
        print("no validation errors:", " ".join(settings))
    return step


def dry(name, scene, camera, settings, frames):
    """A dry picture must be the other version's, bit for bit."""
    def step():
        files = []
        for who, tree in (("here", ROOT), ("there", against())):
            files.append(OUT / f"dry_{name}_{who}.png")
            vkplay(tree, scene, camera, "1280x720", settings, "--frames", frames, "--screenshot", files[-1])
        print(f"{name}:", "the same" if files[0].read_bytes() == files[1].read_bytes() else f"NOT THE SAME, see {files[0]} and {files[1]}")
    return step


def time(name, scene, camera, settings, tree=lambda: ROOT):
    def step():
        for run in range(3):
            vkplay(tree(), scene, camera, "1920x1080", settings, "--frames", 200, "--benchmark", OUT / f"{name}_{run}.json")
        print(times(name))
    return step


def times(name):
    files = [OUT / f"{name}_{run}.json" for run in range(3)]
    if not all(f.exists() for f in files):
        return None
    runs = [{p["name"]: p["median_ms"] for p in json.loads(f.read_text())["passes"]} for f in files]
    return f"{name:26}" + " | ".join(f"{p} {statistics.median(r[p] for r in runs):.3f}" for p in PASSES if all(p in r for r in runs))


def still(name, scene, camera, settings):
    def step():
        file = OUT / f"still_{name}.png"
        vkplay(ROOT, scene, camera, "1920x1080", [*RR, "exposure=1.5", "bloom=0.05", "rain=1", *settings], "--frames", 60, "--screenshot", file)
        print(file)
    return step


# Where a film begins, and how far the camera moves (metres along x, y, z) or turns (degrees) in each frame.
CLIPS = {
    "lane": ((0.1, 1.15, 4.9, 0, -4), (0, 0, -0.012), 0),
    "street": ((0.1, 1.15, 4.9, 0, -20), (0, 0, -0.012), 0),    # between the puddles
    "shop": ((-1.0, 1.5, -2.9, -42, 1), (0, 0, 0), 0.3),
    "crates": ((0.1, 1.15, 4.9, -34, -10), (0, 0, 0), 0.2),     # drops on smooth things
}
FRAMES = range(55, 60)                                          # of 60: the denoiser's memory is full by then


def film(clip, denoiser, wet):
    def step():
        start, (x, y, z), turn = CLIPS[clip]
        folder = OUT / f"film_{clip}_{denoiser}_{wet}"
        folder.mkdir(parents=True, exist_ok=True)
        vkplay(ROOT, "night_alley", ",".join(map(str, start)), "1280x720", [*(RR if denoiser == "rr" else OWN), "exposure=1.4", "rain=1", *STILL_AIR, f"wet={wet}"],
               "--path", f"turn:{turn}" if turn else f"move:{x},{y},{z}", "--frames", FRAMES.stop, "--record", len(FRAMES), "--screenshot", folder / "f.png")
        print(folder)
    return step


def truth(clip, wet, frame):
    def step():
        (x, y, z, yaw, pitch), (dx, dy, dz), turn = CLIPS[clip]
        folder = OUT / f"film_{clip}_truth_{wet}"
        folder.mkdir(parents=True, exist_ok=True)
        camera = f"{x + dx * frame:.6f},{y + dy * frame:.6f},{z + dz * frame:.6f},{yaw + turn * frame:.6f},{pitch}"
        vkplay(ROOT, "night_alley", camera, "1280x720", ["renderer=1", "bounces=3", "fast=1", "samples=2000", "samples_per_frame=8", "exposure=1.4", "rain=1", *STILL_AIR, f"wet={wet}"],
               "--screenshot", folder / f"f_{frame:04d}.png")
        print(folder, frame)
    return step


def splash_film():
    folder = OUT / "splash_film"
    folder.mkdir(parents=True, exist_ok=True)
    vkplay(ROOT, "night_alley_walker", LOW, "1280x720", [*RR, *SHOW, "rain=1"], "--path", "move:0,0,-0.004", "--frames", 150, "--record", 90, "--screenshot", folder / "f.png")
    print(f"90 pictures, 60 for a second: {folder}")


def all_steps():
    steps = {}
    for rain in (0, 1):
        for wet in (0, 1):
            for name, way in (("raster", ["renderer=0"]), ("reference", ["renderer=1", "samples=6"]), ("fast", ["renderer=1", "samples=6", "fast=1"]), ("own", OWN), ("rr", RR)):
                steps[f"validate_{name}_rain{rain}_wet{wet}"] = validate([*way, f"rain={rain}", f"wet={wet}"])
    for name, way in (("raster", ["renderer=0"]), ("own", OWN), ("rr", RR)):
        steps[f"validate_{name}_splashes0"] = validate([*way, "rain=1", "splashes=0"])
    steps["validate_only_splashes"] = validate([*RR, "rain=1", "streaks=0", "rings=0"])
    for denoiser, way in (("rr", RR), ("own", OWN)):
        for wet in (0, 1):
            steps[f"time_{denoiser}_wet{wet}"] = time(f"time_{denoiser}_wet{wet}", "night_alley_walker", LANE, [*way, *SHOW, "rain=1", f"wet={wet}"])
        for place, camera in (("lane", LANE), ("low", LOW)):
            for on in (0, 1):
                name = f"splash_time_{place}_{denoiser}_{on}"
                steps[name] = time(name, "night_alley_walker", camera, [*way, *SHOW, "rain=1", f"splashes={on}"])
    for name, scene, camera, settings in (("lane", "night_alley_walker", LANE, ["time=5"]), ("crates", "night_alley", "0.1,1.15,4.9,-31,-8", ["time=3"]),
                                          ("bicycle", "night_alley", "0.1,1.15,4.9,33,-14", ["time=3"]), ("puddle", "night_alley", LOW, ["time=3"])):
        steps[f"still_{name}"] = still(name, scene, camera, settings)
    steps["splash_film"] = splash_film
    for name, scene, camera, settings, frames in (("court_raster", "court", COURT, ["renderer=0"], 4), ("court_realtime", "court", COURT, ["renderer=2"], 20),
                                                  ("court_reference", "court", COURT, ["renderer=1", "samples=16"], 16), ("court_rr", "court", COURT, RR, 20),
                                                  ("lane_realtime", "night_alley", LANE, ["renderer=2"], 20), ("lane_walker", "night_alley_walker", LANE, OWN, 20)):
        steps[f"dry_{name}"] = dry(name, scene, camera, settings, frames)
    for who, tree in (("here", lambda: ROOT), ("there", against)):
        steps[f"dry_time_court_{who}"] = time(f"dry_time_court_{who}", "court", COURT, ["renderer=0"], tree)
        steps[f"dry_time_lane_{who}"] = time(f"dry_time_lane_{who}", "night_alley", LANE, RR, tree)
    for clip in CLIPS:
        for wet in (0, 1):
            for denoiser in ("rr", "own"):
                steps[f"film_{clip}_{denoiser}_{wet}"] = film(clip, denoiser, wet)
            for frame in FRAMES:
                steps[f"truth_{clip}_{wet}_{frame}"] = truth(clip, wet, frame)
    return steps


# ---- Judging films ---------------------------------------------------------------

def judge(clip, denoiser, wet):
    """In steps of 255: error, flicker of single pixels, swim of 8x8 of them, and by how much the
    0.1 % that change most do so beyond what is right: there sparkling shows first."""
    import numpy as np
    from PIL import Image

    films = []
    for name in (denoiser, "truth"):
        files = [OUT / f"film_{clip}_{name}_{wet}" / f"f_{i:04d}.png" for i in FRAMES]
        if not all(f.exists() for f in files):
            return None
        films.append([np.asarray(Image.open(f).convert("RGB")).astype(np.float32) for f in files])

    def blocks(p):
        h, w = p.shape[0] // 8 * 8, p.shape[1] // 8 * 8
        return p[:h, :w].reshape(h // 8, 8, w // 8, 8, 3).mean((1, 3))

    size = lambda ds: float(np.mean([np.sqrt(np.mean(d**2)) for d in ds]))
    changes = lambda a, b: [(a[i] - a[i - 1]) - (b[i] - b[i - 1]) for i in range(1, len(a))]
    seen, right = films
    worst = float(np.mean([np.percentile(np.abs(d).max(2), 99.9) for d in changes(seen, right)]))
    return size([a - b for a, b in zip(seen, right)]), size(changes(seen, right)), size(changes([blocks(p) for p in seen], [blocks(p) for p in right])), worst


def report(steps):
    print("time in ms, median of three runs")
    for line in filter(None, (times(name) for name in steps if "time" in name)):
        print("  " + line)
    if not any(OUT.glob("film_*_truth_*")):
        return
    print("films against the reference, in steps of 255\n  clip     denoiser wet   error  flicker   swim  worst 0.1 %")
    for clip in CLIPS:
        for denoiser in ("rr", "own"):
            for wet in (0, 1):
                numbers = judge(clip, denoiser, wet)
                if numbers:
                    print(f"  {clip:9}{denoiser:9}{wet}  " + "".join(f"{n:8.2f}" for n in numbers))


OTHER = None


def against():
    if OTHER is None:
        sys.exit("this step compares two versions: --against <checkout with a release build>")
    return OTHER


def main():
    global OTHER
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("steps", nargs="*", default=["validate", "time", "splash", "still"], help="beginnings of names")
    parser.add_argument("--against", type=pathlib.Path, help="another checkout with a release build, for the steps dry_*")
    parser.add_argument("--list", action="store_true", help="name all steps")
    parser.add_argument("--report", action="store_true", help="only the numbers so far")
    asked = parser.parse_args()
    OTHER = asked.against.resolve() if asked.against else None
    OUT.mkdir(parents=True, exist_ok=True)
    steps = all_steps()
    if asked.list:
        print("\n".join(steps))
        return
    chosen = [name for name in steps if any(name.startswith(wanted) for wanted in asked.steps)]
    if not asked.report:
        if not chosen:
            sys.exit("no step begins with " + " or ".join(asked.steps))
        for name in chosen:
            steps[name]()
    report(steps)


if __name__ == "__main__":
    main()
