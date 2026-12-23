"""How much of the noise in a film an eye sees, and where. No truth and no graphics card.

Films of the same thing with different random numbers differ by noise only. So what such films
have in common is taken for the truth, and eye.py says how visible the rest is, to an eye that
follows what it looks at (follow.py).

    realtime_on_cpu <scene> <pose> --fov 11 --frames 100 --noise 60 --film out/now ...
    noise.py out/now out/calm                   one line for each folder: the noise of one film
    noise.py --map out/map.png out/now out/calm the same, and pictures of where it is, side by side

The number is that of `seen` in films.py, but for noise alone: a fault that all films share is
not in it. A part of a picture (--fov) counts as what it is on a screen filled by 60 degrees.
"""
import argparse
import math
from pathlib import Path

import numpy as np
from PIL import Image

import eye
from follow import FOV, follow, tall

SCREEN_HEIGHT = 1080
EDGE = 12       # pixels at the edge of the picture that do not count: the filter has fewer neighbours there than on a screen


def read_pfm(file):
    kind, size, scale, numbers = Path(file).read_bytes().split(b"\n", 3)
    width, height = map(int, size.split())
    return np.frombuffer(numbers, "<f4").reshape(height, width, 3)[::-1]       # PFM begins at the bottom


def read(folder):
    """All films in a folder: brightness on the screen [film, frame, row, column], the poses, the distances and the angle of view."""
    lines = [line.split() for line in (Path(folder) / "film.txt").read_text().splitlines()]
    fov, exposure = float(lines[0][1]), float(lines[1][1])
    frames, poses = [int(line[0]) for line in lines[2:]], [tuple(map(float, line[1:])) for line in lines[2:]]
    names = sorted({f.stem.rsplit("_", 1)[0] for f in Path(folder).glob("*_????.pfm")})
    shown = lambda light: 255 * np.where(light <= 0.0031308, 12.92 * light, 1.055 * light.clip(1e-9) ** (1 / 2.4) - 0.055)
    picture = lambda name, frame: eye.light_of(shown((read_pfm(Path(folder) / f"{name}_{frame:04d}.pfm") * 2 ** exposure).clip(0, 1)))
    films = np.stack([[picture(name, frame) for frame in frames] for name in names])
    return films, poses, read_pfm(Path(folder) / "distance.pfm")[..., 0], fov


# book-begin: apart
def apart(films):
    """K films into K - 1, of which each is as noisy as one film, and all are independent of each other:
    the first against the second, the mean of both against the third, and so on."""
    for i in range(1, len(films)):
        yield (films[:i].mean(0) - films[i]) * math.sqrt(i / (i + 1))
# book-end: apart


def seen(films, poses, distances, fov=FOV):
    """How visible the noise of one film is: a map for each independent way to tell, and the pixels that count."""
    height, width = distances.shape
    followed, in_view = follow(films, poses, distances, fov)
    in_view[:EDGE] = in_view[-EDGE:] = in_view[:, :EDGE] = in_view[:, -EDGE:] = False
    mean = np.mean(followed, 0)
    # As many screen pixels as one of ours is wide, if 60 degrees fill the screen.
    larger = SCREEN_HEIGHT * tall(fov) / tall(FOV) / height
    return [eye.wrong_changes(mean + noise, mean, in_view, pixels_per_degree=eye.PIXELS_PER_DEGREE / larger) for noise in apart(np.stack(followed))], in_view


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("folders", nargs="+")
    parser.add_argument("--map", help="a picture of where it is seen; white: 60 times what an eye just sees")
    args = parser.parse_args()
    maps = []
    for folder in args.folders:
        where, in_view = seen(*read(folder))
        numbers = [eye.one_number(w, in_view) for w in where]
        spread = f" +- {np.std(numbers, ddof=1) / math.sqrt(len(numbers)):.2f}" if len(numbers) > 1 else ""
        print(f"{folder}: seen {math.sqrt(np.mean(np.square(numbers))):.2f}{spread}, {len(where) + 1} films, {100 * in_view.mean():.0f} % of the picture", flush=True)
        maps.append(np.sqrt(np.mean(np.square(where), 0)))
    if args.map:
        Image.fromarray((np.concatenate(maps, 1) / 60 * 255).clip(0, 255).astype(np.uint8)).save(args.map)


if __name__ == "__main__":
    main()
