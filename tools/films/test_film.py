"""Does realtime_on_cpu --film write what noise.py needs to follow a wall? No graphics card.

    test_film.py <realtime_on_cpu> <preview_model> <model.gltf> <folder to work in>

A film without noise is made while the camera walks past some things and rises. Another program
(preview_model, which shares no code with the first but the reading of files) says how far away
everything is from where the film's notes put its middle picture. And the pictures must hold
stiller for an eye that follows them than for one at rest. Then the same with mistakes made on
purpose: each must be noticed.
"""
import subprocess
import sys
from pathlib import Path

import numpy as np

import eye
import noise
from films import metres
from follow import follow

LIGHT = ["sky=0", "sun_size=0", "lights=0", "rt_bounces=1", "rt_mirrors=0", "denoise=0"]     # nothing left to chance
MISTAKES = {292: "distances of the first picture, not of the middle one", 293: "distances straight ahead, not from the camera",
            294: "the camera's movement is not noted"}


def right(film, preview, model, folder, mistake):
    folder = Path(folder) / str(mistake)
    options = [word for setting in [*LIGHT, f"break={mistake}"] for word in ("--set", setting)]
    subprocess.run([film, model, "0,1.5,4,0,-8", *options, "--size", "192x96", "--frames", "24", "--noise", "20", "--path", "move:0.03,0.02,0", "--film", str(folder)],
                   check=True, capture_output=True)
    films, poses, distances, fov = noise.read(folder)
    height, width = distances.shape
    subprocess.run([preview, model, str(folder / "far.png"), ",".join(f"{v:.6f}" for v in poses[len(poses) // 2]), "view=3", "aux=1", "samples=64",
                    f"width={width}", f"height={height}"], check=True, capture_output=True)
    known = metres(folder / "far.png.light.pfm")
    off = np.median(np.abs(distances / known - 1)[known < 100])         # most of them: what lies at an edge, the other program mixes

    (followed,), in_view = follow([films[0]], poses, distances, fov)
    changes = lambda film, where: eye.one_number(eye.wrong_changes(film, np.broadcast_to(film[len(film) // 2], film.shape), where), where)
    share = changes(followed, in_view) / changes(films[0], np.ones((height, width), bool))
    print(f"    distances off by {100 * off:.2f} %, changes for an eye that follows: {share:.2f} of those for one at rest")
    return len(films) == 2 and np.array_equal(*films) and off < 0.0015 and share < 0.6


def main():
    wrong = []
    print("as it is", flush=True)
    if not right(*sys.argv[1:], 0):
        wrong.append("the film")
    for number, what in MISTAKES.items():
        print(f"mistake {number}, {what}", flush=True)
        if right(*sys.argv[1:], number):
            wrong.append(f"mistake {number}, not noticed")
    if wrong:
        sys.exit("WRONG: " + ", ".join(wrong))
    print("all as it should be")


if __name__ == "__main__":
    main()
