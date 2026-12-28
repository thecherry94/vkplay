"""Finds what a look at single pictures of a film does not show: a picture that is unlike both of its neighbours while these are alike (something flashes up or jumps back), and a cut, where all at once
everything is different. Philipp saw both in the fast lane and Claude, who looks at films picture by picture, did not.

    python3 tools/films/jumps.py <folder with name_0001.png ...>        made by `--record`

Prints the numbers of such pictures. What passes close to the camera is a large change, too, but it is not alone: the pictures before and after it change as well. Needs numpy and Pillow.
"""
import pathlib
import sys

import numpy as np
from PIL import Image

files = sorted(pathlib.Path(sys.argv[1]).glob("*_[0-9][0-9][0-9][0-9].png"))
first = int(files[0].stem[-4:])
seen = [np.asarray(Image.open(f).convert("L").resize((240, 135), Image.BOX), np.float32) for f in files]
step = np.array([np.abs(b - a).mean() for a, b in zip(seen, seen[1:])])         # from picture i to i + 1
odd, cuts = [], []
for i in range(1, len(seen) - 1):
    beside, least = np.abs(seen[i - 1] - seen[i + 1]).mean(), min(step[i - 1], step[i])
    if least > 1.5 and least > 1.25 * beside:
        odd.append(first + i)
    if 2 <= i < len(step) - 2 and step[i] > 12 and step[i] > 8 * max(step[i - 2], step[i - 1], step[i + 1], step[i + 2], 0.5):
        cuts.append(first + i + 1)
print(f"{len(seen)} pictures, {len(odd)} unlike both neighbours: {odd[:20]}; {len(cuts)} cuts: {cuts[:20]}")
sys.exit(1 if odd or cuts else 0)
