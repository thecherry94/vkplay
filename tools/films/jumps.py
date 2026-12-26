"""How much a film jumps: for light that swells and fades smoothly, whatever is not smooth.

    python3 jumps.py <first.pfm> <second.pfm> ... [--at-most PER_CENT] [--at-least PER_CENT]

For three frames in a row the one in the middle should be halfway between the others. How far it is off, in blocks of 8 x 8 pixels, as a share of their light; the root
mean square over all blocks and frames. Blocks without light and those that hold a lamp count for nothing.
"""
import sys

import numpy as np


def blocks(file):
    with open(file, "rb") as f:
        _, size, _, numbers = f.read().split(b"\n", 3)
    width, height = map(int, size.split())
    light = np.frombuffer(numbers, "<f4").reshape(height, width, 3) @ [0.2126, 0.7152, 0.0722]
    rows, columns = height // 8, width // 8
    return light[:rows * 8, :columns * 8].reshape(rows, 8, columns, 8).mean((1, 3))


def jumps(film):
    film = np.stack(film)
    mean = film.mean(0)
    counts = (mean > 0.02 * np.median(mean[mean > 0])) & (mean < 8 * np.median(mean[mean > 0]))
    off = film[1:-1] - (film[2:] + film[:-2]) / 2
    return float(np.sqrt(np.mean((off[:, counts] / mean[counts]) ** 2)))


if __name__ == "__main__":
    files, limits = [], {}
    words = iter(sys.argv[1:])
    for word in words:
        if word.startswith("--"):
            limits[word] = float(next(words))
        else:
            files.append(word)
    if len(files) < 3:
        sys.exit(__doc__)
    found = 100 * jumps([blocks(f) for f in sorted(files)])
    ok = found <= limits.get("--at-most", 1e9) and found >= limits.get("--at-least", 0)
    print(f"{len(files)} frames: each block is {found:.3f} % off the middle of its neighbours in time: {'ok' if ok else 'WRONG'}")
    sys.exit(0 if ok else 1)
