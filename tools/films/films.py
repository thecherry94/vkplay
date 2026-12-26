"""Judges the real-time renderer by what no single picture shows: motion.

Short films of our scenes with a moving camera are compared with the
correct picture of every frame, made by the reference path tracer.

    films.py truth                                  once: 60 pictures per clip, 13 minutes on an RTX 3080;
                                                    goes on where it was stopped
    films.py film new -- renderer=2 upscaler=2 quality=1
    films.py judge new old                          numbers
    films.py map new --clip gallery                 where it swims and where that is seen, as a picture
    films.py judge new --scene lane                 the night lane instead of the dyer's court
    films.py film new --scene lane --copies 64 -- renderer=2 ...    in the middle of 64 lanes; truth and judge take it, too
    films.py film new --seeds 3 -- renderer=2 ...   three films that differ in their random numbers alone,
    films.py noise new --seeds 3                    and how much of that difference an eye sees; needs no truth

Needs a release build, numpy and Pillow. Everything goes to build/films. One
program runs on the GPU at a time.

Five numbers, smaller is better. Four in steps of 255:
  error    of single pixels
  coarse   the same after averaging 4x4 pixels: wrong light, not wrong grain
  flicker  how much a pixel changes from frame to frame beyond what is right
  swim     the same after averaging 8x8 pixels: patches crawling over a wall
and one in units of what an eye can just see (eye.py):
  seen     all wrong changes within the second, slow ones and fast ones, small ones and
           large ones, each as strongly as an eye notices it that follows what it looks at
"""
import argparse
import os
import re
import subprocess
import sys
from pathlib import Path

import numpy as np
from PIL import Image

import eye
import noise
from follow import follow, forward

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "build" / "films"
MODELS = ROOT / "assets/models"
# The court's sun is that of `show court`; its numbers stand there and nowhere else.
COURT_SUN = re.findall(r"sun_(?:azimuth|elevation|size)=[\d.]+", (ROOT / "scripts/show.sh").read_text())
assert len(COURT_SUN) == 3, "scripts/show.sh has no sun for the court, or more than one"
# Name: model, further options, settings.
SCENES = {
    "court": (MODELS / "showcase/showcase.gltf", [], COURT_SUN),
    "lane": (MODELS / "night_alley/night_alley.gltf", ["--environment", str(MODELS / "night_alley/night_sky.hdr")], ["sun_strength=0"]),
}
SCENES["town"] = SCENES["lane"]                     # more clips of the same, for its copies
# Made by `scripts/show.sh land`, or by hand: make_land fresh assets/made/land. Its afternoon is that of `show land`; the exposure stands still.
SCENES["land"] = (ROOT / "assets/made/land/land.gltf", [], ["time_of_day=15.5", "day_of_year=170", "day_speed=0", "clouds=0.3", "haze=0.2", "wind=1"])
# The town at eleven in the morning, without people.
SCENES["street"] = (MODELS / "town/town.gltf", [], ["time_of_day=11", "day_of_year=170", "day_speed=0", "clouds=0"])
# Several quarters of the town in that land (`scripts/show.sh world` makes it), in the afternoon and when its lamps begin to count.
SCENES["world"] = (ROOT / "assets/made/world/world.txt", [], ["time_of_day=15.5", "day_of_year=170", "day_speed=0", "clouds=0.3", "haze=0.2", "wind=1"])
SCENES["dusk"] = (SCENES["world"][0], [], ["time_of_day=18.5", *SCENES["world"][2][1:]])
# The same street when daylight is just strong enough to outshine its lamps (kOutshines in base/light_list.h).
SCENES["evening"] = (SCENES["street"][0], [], ["time_of_day=19.1", *SCENES["street"][2][1:]])
RUNNING = ("court", "land", "street", "world", "dusk", "evening")               # there water runs, or wind blows: a truth holds the clock where the film has it in this frame
SIZE = "1280x720"
FRAMES = range(55, 55 + eye.FRAMES_PER_SECOND)      # one second; the history is full by then

# Name: start pose, movement per frame, exposure, scene.
CLIPS = {
    "ewer": ((-0.9, 0.75, 3.3, -20, -18), ("move", 0.02, 0, 0), 1.4, "court"),           # past the pool
    "court": ((4.2, 1.65, 3.75, 50, -3), ("orbit", 0.25, 5.0), 1.5, "court"),            # leaf shadows, cloth
    "vat": ((0.0, 1.35, -1.2, 22, -10), ("move", 0.008, 0, 0.004), 1.4, "court"),        # copper over coals
    "gallery": ((-4.3, 1.6, -3.7, -125, -4), ("turn", 0.4), 1.5, "court"),               # walls lit by small lamps
    "puddle": ((0.1, 1.15, 4.9, 0, -4), ("move", 0, 0, -0.012), 1.3, "lane"),            # neon in wet ground, thin wheels
    "shop": ((-1.0, 1.5, -2.9, -42, 1), ("turn", 0.3), 1.3, "lane"),                     # many lamps, glazed tiles
    "back": ((-0.45, 1.75, -13.2, -167, 7), ("move", 0, 0, 0.012), 1.4, "town"),         # the lane the other way: walls lit by many small lamps
    "track": ((-1.6, 6.79, 40.0, -9, 1), ("move", 0, 0, -0.0225), 1.0, "land"),          # a walk through the meadow, towards the lime
    "crown": ((17.5, -1.78, -27.0, 128, 46), ("turn", 0.15), 1.0, "land"),               # up into it, against the sun
    "valley": ((8.0, -11.7, -112.0, 12, -4), ("move", 0.0225, 0, 0), 1.0, "land"),       # woods and hills, sideways
    "laths": ((-71.88, -39.97, -684.13, -34.7, -6), ("move", -0.0079, 0, -0.0211), 1.0, "land"),    # on the track past the fence of the farm, 3 m away
    "shutters": ((-73.58, -40.10, -708.56, -4.7, 6), ("move", 0.0211, 0, -0.0079), 1.0, "land"),    # through its yard, past the front of the house
    "wires": ((-39.85, -39.21, -778.24, -75.6, 7), ("move", 0.0218, 0, -0.0056), 1.0, "land"),              # along the road: thin lines before the sky, and fences on both sides
    "slate": ((-100.0, -40.15, -737.6, 52, 11), ("move", -0.0223, 0, 0.0031), 1.0, "land"),            # through the churchyard: slate against the light
    "roofs": ((-70.50, -39.91, -679.84, -3.7, 3), ("move", -0.0079, 0, -0.0211), 1.0, "land"),      # towards it: laths and rows of tiles from 20 to 50 m
    "front": ((38.0, 1.6, -52.0, -97, 8), ("move", 0, 0, -0.02), 1.0, "street"),         # past house fronts, 4 m away: used walls (base/ages.h)
    "arcade": ((38.5, 1.6, -59.4, -81, 1), ("move", 0.0, 0, -0.012), 1.0, "street"),     # its mouth: daylight outside, lamps inside
    "lamps": ((32.2, 1.6, -10.1, 189, 1), ("move", 0.012, 0, 0), 1.0, "street"),         # a shop full of them, seen from the square
    "home": ((38.0, 1.6, -52.0, -8, 3), ("move", 0, 0, -0.02), 1.0, "evening"),          # along the long street a little after seven
    "late": ((38.5, 1.6, -59.4, -81, 1), ("move", 0.0, 0, -0.012), 1.0, "evening"),      # and past the arcade
    "hill": ((-57.0, 46.5, 1013.0, -6, -1), ("move", 0, 0, -0.0225), 1.0, "world"),       # the town a kilometre away, by day
    "arrival": ((39.8, 1.6, 150.0, 0, 2), ("move", 0, 0, -0.0225), 1.0, "dusk"),          # up to it at half past six, 110 m before the first houses
    "behind": ((15.0, 1.6, 12.0, 28, 2), ("move", 0, 0, -0.012), 4.0, "town"),           # behind the houses, where no lamp reaches
}


COPIES = 1      # --copies: the scene so many times beside each other, seen from the same place


def folder(clip, name):
    return OUT / (f"{clip}_{name}" if COPIES == 1 else f"{clip}{COPIES}_{name}")


def pose(clip, frame):
    """The camera of a frame, as src/base/camera_path.cpp works it out."""
    (x, y, z, yaw, pitch), (rule, *by), *_ = CLIPS[clip]
    at = np.array([x, y, z], float)
    if rule == "move":
        return (*(at + np.array(by) * frame), yaw, pitch)
    if rule == "turn":
        return (*at, yaw + by[0] * frame, pitch)
    angle, distance = by
    centre = at + forward(yaw, pitch) * distance
    yaw += angle * frame
    return (*(centre - forward(yaw, pitch) * distance), yaw, pitch)


def render(exe, clip, camera, settings, picture, more=()):
    picture.parent.mkdir(parents=True, exist_ok=True)
    exposure, scene = CLIPS[clip][2:]
    model, options, light = SCENES[scene]
    command = [str(exe), "--model", str(model), *options, "--size", SIZE,
               "--camera", ",".join(f"{v:.6f}" for v in camera), "--screenshot", str(picture), *more]
    for setting in [*light, f"exposure={exposure}", *([f"copies={COPIES}"] if COPIES > 1 else []), *settings]:
        command += ["--set", setting]
    done = subprocess.run(command, cwd=Path(exe).parent, capture_output=True, text=True)
    if done.returncode:
        sys.exit(f"{clip}: exit code {done.returncode}\n{done.stdout[-1500:]}{done.stderr[-500:]}")
    # A truth in which the sum has started again on the way is noise, and looks like a picture all the same.
    wanted = [int(s.split("=")[1]) for s in settings if s.startswith("samples=")]
    if "renderer=1" in settings and wanted:
        added = re.search(r"path tracer: (\d+) samples per pixel", done.stdout + done.stderr)
        if not added or int(added[1]) < 0.9 * wanted[-1]:         # the first frames do not count: things are still being made
            picture.unlink(missing_ok=True)
            sys.exit(f"{clip}: this is no truth: {added[1] if added else 'nobody knows how many'} of {wanted[-1]} samples are in the picture. Something changes from frame to frame although the clock stands")


def frames(clip, name):
    files = [folder(clip, name) / f"f_{i:04d}.png" for i in FRAMES]
    if not all(f.exists() for f in files):
        sys.exit(f"no film {folder(clip, name).name}; make it first")
    return [np.asarray(Image.open(f).convert("RGB")).astype(np.float32) for f in files]


def blocks(picture, n):
    h, w = picture.shape[0] // n * n, picture.shape[1] // n * n
    return picture[:h, :w].reshape(h // n, n, w // n, n, -1).mean((1, 3))


def metres(file):
    """What preview_model made of them with view=3, turned back."""
    kind, size, scale, numbers = file.read_bytes().split(b"\n", 3)
    width, height = map(int, size.split())
    nearness = np.frombuffer(numbers, "<f4").reshape(height, width, 3)[::-1, :, 0]     # PFM begins at the bottom
    return (1 / np.maximum(nearness, 1e-4) - 1) / 0.35


def distances(exe, clip):
    """How far away everything is in the middle frame, in metres. Made once, on the processor."""
    file = OUT / f"{clip}_truth" / "distance.pfm"          # of the scene alone: from inside, others hardly show
    if not file.exists():
        camera, model = pose(clip, FRAMES[len(FRAMES) // 2]), SCENES[CLIPS[clip][3]][0]
        width, height = SIZE.split("x")
        picture = file.with_name("distance.png")
        file.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run([str(exe.with_name("preview_model" + exe.suffix)), str(model), str(picture), ",".join(f"{v:.6f}" for v in camera),
                        "view=3", "aux=1", "samples=1", f"width={width}", f"height={height}"], check=True, capture_output=True)
        file.with_name("distance.png.light.pfm").rename(file)
        for left_over in file.parent.glob("distance.png*"):
            left_over.unlink()
    return metres(file)


def seen_where(exe, clip, film, truth):
    """The wrong changes that an eye sees which follows whatever it looks at; and which pixels stay in view."""
    light = [np.stack([eye.light_of(p) for p in pictures]) for pictures in (film, truth)]
    light, in_view = follow(light, [pose(clip, i) for i in FRAMES], distances(exe, clip))
    return eye.wrong_changes(*light, in_view), in_view


def noise_seen(exe, clip, name, seeds):
    """`seen`, of the noise alone: as in noise.py, films of other random numbers are held against each other."""
    films = [np.stack([eye.light_of(p) for p in frames(clip, f"{name}_seed{seed}")]) for seed in range(1, seeds + 1)]
    followed, in_view = follow(films, [pose(clip, i) for i in FRAMES], distances(exe, clip))
    followed = np.stack(followed)
    mean = followed.mean(0)
    return [eye.one_number(eye.wrong_changes(mean + one, mean, in_view), in_view) for one in noise.apart(followed)]


def changes(film, truth):
    return [(film[i] - film[i - 1]) - (truth[i] - truth[i - 1]) for i in range(1, len(film))]


def size_of(differences):
    return float(np.mean([np.sqrt(np.mean(d ** 2)) for d in differences]))


def judge(exe, clip, name):
    film, truth = frames(clip, name), frames(clip, "truth")
    shrunk = lambda n: ([blocks(p, n) for p in film], [blocks(p, n) for p in truth])
    return (size_of(np.subtract(film, truth)), size_of(np.subtract(*shrunk(4))), size_of(changes(film, truth)), size_of(changes(*shrunk(8))),
            eye.one_number(*seen_where(exe, clip, film, truth)))


def swim_and_seen(exe, clip, name):
    """Two maps side by side: white is a swim of 14 steps, and 60 times what an eye just sees."""
    film, truth = frames(clip, name), frames(clip, "truth")
    swim = np.sqrt(np.mean(np.square(changes([blocks(p, 8) for p in film], [blocks(p, 8) for p in truth])), axis=(0, 3)))
    seen, _ = seen_where(exe, clip, film, truth)
    grey = np.concatenate([np.kron(swim / 14, np.ones((8, 8))), seen / 60], 1)
    return (grey.clip(0, 1) * 255).astype(np.uint8)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("what", choices=["truth", "film", "judge", "noise", "map"])
    parser.add_argument("names", nargs="*", help="of films")
    parser.add_argument("--clip", action="append", choices=list(CLIPS), help="only this one (repeatable)")
    parser.add_argument("--scene", choices=list(SCENES), default="court", help="all clips of this one, unless --clip names some")
    parser.add_argument("--samples", type=int, default=1000, help="paths per pixel of the truth")
    parser.add_argument("--copies", type=int, default=1, help="the scene so many times beside each other")
    parser.add_argument("--seeds", type=int, default=0, help="so many films instead of one, for `noise`")
    parser.add_argument("--again", action="store_true", help="make every picture of the truth anew: after any change to a scene, a material or the path tracer")
    parser.add_argument("--exe", type=Path, default=ROOT / ("build/release/vkplay.exe" if os.name == "nt" else "build/linux-release/vkplay"))
    own, settings = sys.argv[1:], []
    if "--" in own:
        settings = own[own.index("--") + 1:]
        own = own[:own.index("--")]
    args = parser.parse_args(own)
    global COPIES
    COPIES = args.copies
    args.exe = args.exe.resolve()       # it runs in its own folder
    clips = args.clip or [name for name, clip in CLIPS.items() if clip[3] == args.scene]
    os.environ.setdefault("DISABLE_VULKAN_OBS_CAPTURE", "1")

    if args.what == "truth":
        for clip in clips:
            if args.again:
                (OUT / f"{clip}_truth" / "distance.pfm").unlink(missing_ok=True)
            for i in FRAMES:
                picture = folder(clip, "truth") / f"f_{i:04d}.png"
                if args.again or not picture.exists():
                    # Among the lamps of many copies, the right ones are rarely found without regions.
                    render(args.exe, clip, pose(clip, i), ["renderer=1", "bounces=3", "fast=1", f"samples={args.samples}", "samples_per_frame=8",
                                                           *(["light_regions=1"] if COPIES > 1 else []),
                                                           *([f"time={i / eye.FRAMES_PER_SECOND:.6f}"] if CLIPS[clip][3] in RUNNING else [])], picture)
            print(clip, "done", flush=True)
    elif args.what == "film":
        for clip in clips:
            rule, *by = CLIPS[clip][1]
            for seed in range(1, args.seeds + 1) if args.seeds else [None]:
                name, more = (args.names[0], []) if seed is None else (f"{args.names[0]}_seed{seed}", [f"seed={seed}"])
                render(args.exe, clip, pose(clip, 0), [*settings, *more], folder(clip, name) / "f.png",
                       ["--path", f"{rule}:" + ",".join(f"{v:g}" for v in by), "--frames", str(FRAMES.stop), "--record", str(len(FRAMES))])
    elif args.what == "judge":
        print(f"{'':28} error  coarse  flicker  swim   seen")
        for name in args.names:
            rows = [judge(args.exe, clip, name) for clip in clips]
            for clip, row in [*zip(clips, rows), ("all", np.mean(rows, 0))]:
                print(f"{name:18} {clip:8} {row[0]:6.2f}  {row[1]:6.2f}  {row[2]:7.2f}  {row[3]:4.2f}  {row[4]:5.2f}", flush=True)
    elif args.what == "noise":
        for name in args.names:
            for clip in clips:
                seen = noise_seen(args.exe, clip, name, args.seeds)
                spread = f" +- {np.std(seen, ddof=1) / len(seen) ** 0.5:.2f}" if len(seen) > 1 else ""
                print(f"{name:18} {clip:8} noise seen {np.sqrt(np.mean(np.square(seen))):5.2f}{spread}", flush=True)
    else:
        for clip in clips:
            maps = [swim_and_seen(args.exe, clip, name) for name in args.names]
            Image.fromarray(np.concatenate(maps, 0)).save(OUT / f"swim_{clip}.png")
            print(OUT / f"swim_{clip}.png")


if __name__ == "__main__":
    main()
