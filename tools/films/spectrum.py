"""Of which size and speed is the noise in a film, and which of it do our two numbers count?

    films.py film now --clip gallery --seeds 2 -- renderer=2 upscaler=2 quality=1
    spectrum.py now --clip gallery              three tables: the noise, and the shares that make up `swim` and `seen`

Two films with different random numbers differ by noise alone (noise.py). That difference is taken
apart into waves, over the picture and over the second, as eye.py does, and sorted by how many
pixels one wave is long and how many times a second it comes and goes. No graphics card.

The table of the noise stands in tools/book/make_diagrams.py, for the diagram "film-noise".
"""
import argparse
import math

import numpy as np

import eye
import films
import noise
from follow import follow

SIZES = (2, 3, 4, 6, 8, 12, 16, 24, 32, 48, 64, 96, 128, 1e9)       # pixels a wave is long, from one to the next
SPEEDS = (0, 1, 2, 3, 5, 10, 20, 30)                                # times a second


def swim_hears(across, down, hertz):
    """How much of a wave is left in `swim`: means of 8 x 8 pixels, and their change from one frame to the next. Waves per pixel."""
    return np.abs(np.sinc(8 * across) * np.sinc(8 * down)) * 2 * math.sin(math.pi * hertz / eye.FRAMES_PER_SECOND)


def tables(pair, poses, distances):
    """[speed, size]: the mean square of the noise, and what swim and an eye make of it. Each adds up to 1."""
    followed, in_view = follow(pair, poses, distances)
    followed = np.stack(followed)
    mean, one = followed.mean(0), next(noise.apart(followed))
    frames, height, width = one.shape
    down, across = np.fft.fftfreq(height)[:, None], np.fft.rfftfreq(width)[None]
    waves = np.hypot(down, across)                                  # per pixel
    cycles = waves * eye.PIXELS_PER_DEGREE
    soft = np.exp(-2 * (np.pi * cycles * eye.SURROUNDINGS_DEGREES) ** 2)
    around = np.fft.irfft2(np.fft.rfft2(mean.mean(0)) * soft, s=(height, width)).clip(eye.BLACK / 2)
    light = float(np.exp(np.log(around[in_view]).mean()))
    contrast = eye.wave_heights(one * in_view / around)
    counted = np.full(across.shape, 2.0)
    counted[0, 0] = counted[0, -1] = 1                              # rfft2 leaves out the mirrored half
    size = (np.searchsorted(SIZES, 1 / np.maximum(waves, 1e-9), "right") - 1).clip(0, len(SIZES) - 2).ravel()

    found = np.zeros((3, len(SPEEDS) - 1, len(SIZES) - 1))
    for wave in range(1, frames):
        hertz = wave / 2 * eye.FRAMES_PER_SECOND / frames
        speed = min(np.searchsorted(SPEEDS, hertz, "left") - 1, len(SPEEDS) - 2)
        square = np.abs(np.fft.rfft2(contrast[wave])) ** 2 * counted
        for table, hears in zip(found, (1, swim_hears(across, down, hertz), eye.sensitivity(np.maximum(cycles, eye.BROADEST), hertz, light))):
            table[speed] += np.bincount(size, (square * hears ** 2).ravel(), len(SIZES) - 1)
    return found / found.sum((1, 2), keepdims=True), light


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("name", help="of films made with --seeds 2")
    parser.add_argument("--clip", choices=list(films.CLIPS), default="gallery")
    args = parser.parse_args()
    pair = [np.stack([eye.light_of(p) for p in films.frames(args.clip, f"{args.name}_seed{seed}")]) for seed in (1, 2)]
    distance = films.metres(films.OUT / f"{args.clip}_truth" / "distance.pfm")
    found, light = tables(pair, [films.pose(args.clip, i) for i in films.FRAMES], distance)
    print(f"light around: {light:.1f} cd/m2; per cent of the squares\n{'pixels a wave is long, from':34}" + "".join(f"{s:6.0f}" for s in SIZES[:-1]))
    for words, table in zip(("the noise", "in swim", "seen"), found):
        for low, high, row in zip(SPEEDS, SPEEDS[1:], table):
            print(f"{words:10} {low:3} to {high:2} times a second  " + "".join(f"{100 * share:6.2f}" for share in row) + f"  {100 * row.sum():6.2f}")


if __name__ == "__main__":
    main()
