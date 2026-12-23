"""Judges the real-time renderer by what no single picture shows: motion.

Short films of our scenes with a moving camera are compared with the
correct picture of every frame, made by the reference path tracer.

    films.py truth                                  once: 5 pictures per clip, minutes each
    films.py film new -- renderer=2 upscaler=2 quality=1
    films.py judge new old                          numbers
    films.py map new --clip gallery                 where it swims, as a picture
    films.py judge new --scene lane                 the night lane instead of the dyer's court

Needs a release build, numpy and Pillow. Everything goes to build/films. One
program runs on the GPU at a time.

Four numbers, in steps of 255, smaller is better:
  error    of single pixels
  coarse   the same after averaging 4x4 pixels: wrong light, not wrong grain
  flicker  how much a pixel changes from frame to frame beyond what is right
  swim     the same after averaging 8x8 pixels: patches crawling over a wall
"""
import argparse
import math
import os
import subprocess
import sys
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "build" / "films"
MODELS = ROOT / "assets/models"
# Name: model, further options, settings.
SCENES = {
    "court": (MODELS / "showcase/showcase.gltf", [], ["sun_azimuth=62", "sun_elevation=40", "sun_size=0.53"]),
    "lane": (MODELS / "night_alley/night_alley.gltf", ["--environment", str(MODELS / "night_alley/night_sky.hdr")], ["sun_strength=0"]),
}
SIZE = "1280x720"
FRAMES = range(55, 60)      # of 60: the history is full by then

# Name: start pose, movement per frame, exposure, scene.
CLIPS = {
    "ewer": ((-0.9, 0.75, 3.3, -20, -18), ("move", 0.02, 0, 0), 1.4, "court"),           # past the pool
    "court": ((4.2, 1.65, 3.75, 50, -3), ("orbit", 0.25, 5.0), 1.5, "court"),            # leaf shadows, cloth
    "vat": ((0.0, 1.35, -1.2, 22, -10), ("move", 0.008, 0, 0.004), 1.4, "court"),        # copper over coals
    "gallery": ((-4.3, 1.6, -3.7, -125, -4), ("turn", 0.4), 1.5, "court"),               # walls lit by small lamps
    "puddle": ((0.1, 1.15, 4.9, 0, -4), ("move", 0, 0, -0.012), 1.3, "lane"),            # neon in wet ground, thin wheels
    "shop": ((-1.0, 1.5, -2.9, -42, 1), ("turn", 0.3), 1.3, "lane"),                     # many lamps, glazed tiles
}


def forward(yaw, pitch):
    y, p = math.radians(yaw), math.radians(pitch)
    return np.array([-math.sin(y) * math.cos(p), math.sin(p), -math.cos(y) * math.cos(p)])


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
    for setting in [*light, f"exposure={exposure}", *settings]:
        command += ["--set", setting]
    done = subprocess.run(command, cwd=Path(exe).parent, capture_output=True, text=True)
    if done.returncode:
        sys.exit(f"{clip}: exit code {done.returncode}\n{done.stdout[-1500:]}{done.stderr[-500:]}")


def frames(clip, name):
    files = [OUT / f"{clip}_{name}" / f"f_{i:04d}.png" for i in FRAMES]
    if not all(f.exists() for f in files):
        sys.exit(f"no film {clip}_{name}; make it first")
    return [np.asarray(Image.open(f).convert("RGB")).astype(np.float32) for f in files]


def blocks(picture, n):
    h, w = picture.shape[0] // n * n, picture.shape[1] // n * n
    return picture[:h, :w].reshape(h // n, n, w // n, n, 3).mean((1, 3))


def changes(film, truth):
    return [(film[i] - film[i - 1]) - (truth[i] - truth[i - 1]) for i in range(1, len(film))]


def size_of(differences):
    return float(np.mean([np.sqrt(np.mean(d ** 2)) for d in differences]))


def judge(clip, name):
    film, truth = frames(clip, name), frames(clip, "truth")
    shrunk = lambda n: ([blocks(p, n) for p in film], [blocks(p, n) for p in truth])
    return (size_of(np.subtract(film, truth)), size_of(np.subtract(*shrunk(4))), size_of(changes(film, truth)), size_of(changes(*shrunk(8))))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("what", choices=["truth", "film", "judge", "map"])
    parser.add_argument("names", nargs="*", help="of films")
    parser.add_argument("--clip", action="append", choices=list(CLIPS), help="only this one (repeatable)")
    parser.add_argument("--scene", choices=list(SCENES), default="court", help="all clips of this one, unless --clip names some")
    parser.add_argument("--samples", type=int, default=3000, help="paths per pixel of the truth")
    parser.add_argument("--exe", type=Path, default=ROOT / ("build/release/vkplay.exe" if os.name == "nt" else "build/linux-release/vkplay"))
    own, settings = sys.argv[1:], []
    if "--" in own:
        settings = own[own.index("--") + 1:]
        own = own[:own.index("--")]
    args = parser.parse_args(own)
    clips = args.clip or [name for name, clip in CLIPS.items() if clip[3] == args.scene]
    os.environ.setdefault("DISABLE_VULKAN_OBS_CAPTURE", "1")

    if args.what == "truth":
        for clip in clips:
            for i in FRAMES:
                render(args.exe, clip, pose(clip, i), ["renderer=1", "bounces=3", "fast=1", f"samples={args.samples}", "samples_per_frame=8"],
                       OUT / f"{clip}_truth" / f"f_{i:04d}.png")
            print(clip, "done", flush=True)
    elif args.what == "film":
        for clip in clips:
            rule, *by = CLIPS[clip][1]
            render(args.exe, clip, pose(clip, 0), settings, OUT / f"{clip}_{args.names[0]}" / "f.png",
                   ["--path", f"{rule}:" + ",".join(f"{v:g}" for v in by), "--frames", str(FRAMES.stop), "--record", str(len(FRAMES))])
    elif args.what == "judge":
        print(f"{'':28} error  coarse  flicker  swim")
        for name in args.names:
            rows = [judge(clip, name) for clip in clips]
            for clip, row in [*zip(clips, rows), ("all", np.mean(rows, 0))]:
                print(f"{name:18} {clip:8} {row[0]:6.2f}  {row[1]:6.2f}  {row[2]:7.2f}  {row[3]:4.2f}")
    else:
        for clip in clips:
            truth = [blocks(p, 8) for p in frames(clip, "truth")]
            maps = []
            for name in args.names:
                swim = np.sqrt(np.mean(np.square(changes([blocks(p, 8) for p in frames(clip, name)], truth)), axis=(0, 3)))
                maps.append(np.kron(np.clip(swim * 18, 0, 255).astype(np.uint8), np.ones((8, 8), np.uint8)))
            Image.fromarray(np.concatenate(maps, 0)).save(OUT / f"swim_{clip}.png")
            print(OUT / f"swim_{clip}.png")


if __name__ == "__main__":
    main()
