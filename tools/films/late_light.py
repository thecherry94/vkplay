"""How many frames late the light of something that moves is.

    python3 late_light.py <film.pfm> <still.pfm> <before.pfm> <frames> [--at-most FRAMES] [--at-least FRAMES]

film: a picture out of a run in which it moves. still: the same moment held for as long as it takes to be calm. before: likewise the moment so many frames ago. If the
film shows a share of what has gone since then, it is as late as that share of the frames. In blocks of 8 x 8 pixels, and only where the light has changed by more than a
twentieth.
"""
import sys

import numpy as np

from jumps import blocks


def late(film, still, before, frames):
    change = before - still
    counts = np.abs(change) > 0.05 * np.maximum(still, before).mean()
    return frames * float(((film - still) * change)[counts].sum() / (change[counts] ** 2).sum())


if __name__ == "__main__":
    if len(sys.argv) < 5:
        sys.exit(__doc__)
    limits = dict(zip(sys.argv[5::2], map(float, sys.argv[6::2])))
    found = late(*(blocks(f) for f in sys.argv[1:4]), float(sys.argv[4]))
    ok = limits.get("--at-least", -1e9) <= found <= limits.get("--at-most", 1e9)
    print(f"the light is {found:.1f} frames late: {'ok' if ok else 'WRONG'}")
    sys.exit(0 if ok else 1)
