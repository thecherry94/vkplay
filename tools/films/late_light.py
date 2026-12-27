"""Light that changes, in finished films: how late it is, and whether it flickers.

    python3 late_light.py late <film.pfm> <still.pfm> <before.pfm> <frames> [--at-most FRAMES] [--at-least FRAMES]
    python3 late_light.py flicker <frames in a period> <first.pfm> <second.pfm> ... [--at-most PER_CENT]

late: `film` is a picture out of a run in which a lamp moves; `still` the same moment held for as long as it takes to be calm; `before` likewise the moment so many frames ago. If
the film shows a share of what has gone since then, it is as late as that share of the frames.
flicker: a lamp swells and fades as a sine does, once in each period. So must every place that it lights, sooner or later. Whatever a film has besides is flicker: its root mean square
as a share of the light. Changes of the whole picture at once are left out, since Ray Reconstruction makes those by itself.
All of it in blocks of 8 x 8 pixels: smaller things are noise.
"""
import sys

import numpy as np


def blocks(file):
    with open(file, "rb") as f:
        _, size, _, numbers = f.read().split(b"\n", 3)
    width, height = map(int, size.split())
    light = np.minimum(np.frombuffer(numbers, "<f4"), 20).reshape(height, width, 3) @ [0.2126, 0.7152, 0.0722]
    rows, columns = height // 8, width // 8
    return light[:rows * 8, :columns * 8].reshape(rows, 8, columns, 8).mean((1, 3))


def late(film, still, before, frames):
    change = before - still
    counts = np.abs(change) > 0.1 * np.maximum(still, before)         # only where the light has changed noticeably
    return frames * float(((film - still) * change)[counts].sum() / (change[counts] ** 2).sum())


def flicker(film, period):
    film = np.stack([f.ravel() for f in film])
    film = film / np.median(film / np.maximum(film.mean(0), 1e-9), 1)[:, None]
    mean = film.mean(0)
    swells = film.std(0) > 0.03 * mean                                 # where the lamp counts at all
    film, mean = film[:, swells], mean[swells]
    turn = 2 * np.pi * np.arange(len(film)) / period
    smooth = np.stack([np.ones_like(turn), np.sin(turn), np.cos(turn)], 1)
    rest = film - smooth @ np.linalg.lstsq(smooth, film, rcond=None)[0]
    return 100 * float(np.sqrt(np.mean((rest / mean) ** 2)))


if __name__ == "__main__":
    limits, words = {}, []
    given = iter(sys.argv[1:])
    for word in given:
        if word.startswith("--"):
            limits[word] = float(next(given))
        else:
            words.append(word)
    if len(words) == 5 and words[0] == "late":
        found = late(*(blocks(f) for f in words[1:4]), float(words[4]))
        what = f"the light is {found:.1f} frames late"
    elif len(words) > 8 and words[0] == "flicker":
        found = flicker([blocks(f) for f in words[2:]], float(words[1]))
        what = f"{found:.2f} % of the light flickers"
    else:
        sys.exit(__doc__)
    ok = limits.get("--at-least", -1e9) <= found <= limits.get("--at-most", 1e9)
    print(f"{what}: {'ok' if ok else 'WRONG'}")
    sys.exit(0 if ok else 1)
