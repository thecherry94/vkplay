"""The skin of a station on a square of 160 m, for drawings: courses of large plates with straight seams, each plate one piece with few things on it. plates.png of the ships, made larger, looked like a jigsaw on a wall of 400 m.

  python3 docs/superpowers/research/stations/drawn/kestrel2/large_plates.py out/draw/kestrel/plates_large.png
red: how light, 0.8 is as its paint says; green: height, 1 at the skin, 0 is 12 cm below; blue: how rough, 0.5 as its paint says."""
import sys
import numpy as np
from PIL import Image
N, M = 4096, 160.0
rng = np.random.default_rng(12)
tone, high, rough = np.full((N, N), 0.8, np.float32), np.ones((N, N), np.float32), np.full((N, N), 0.5, np.float32)
px = lambda m: int(round(m / M * N))


def put(a, y0, y1, x0, x1, v, how="set"):
    ys, xs = np.arange(px(y0), max(px(y1), px(y0) + 1)) % N, np.arange(px(x0), max(px(x1), px(x0) + 1)) % N
    if how == "set":
        a[np.ix_(ys, xs)] = v
    else:
        a[np.ix_(ys, xs)] *= v


def seam(y0, y1, x0, x1, wide, dark=0.30, deep=0.0):
    """Along the longer side."""
    if x1 - x0 > y1 - y0:
        c = (y0 + y1) / 2
        y0, y1 = c - wide / 2, c + wide / 2
    else:
        c = (x0 + x1) / 2
        x0, x1 = c - wide / 2, c + wide / 2
    put(tone, y0, y1, x0, x1, dark), put(high, y0, y1, x0, x1, deep)


def slats(y, x, h, w, n):
    """A vent: a dark field with n bars."""
    put(tone, y, y + h, x, x + w, 0.10), put(high, y, y + h, x, x + w, 0.0)
    for k in range(n):
        put(tone, y + h * (k + 0.15) / n, y + h * (k + 0.55) / n, x + 0.1, x + w - 0.1, 0.55), put(high, y + h * (k + 0.15) / n, y + h * (k + 0.55) / n, x + 0.1, x + w - 0.1, 0.8)


def lid(y, x, h, w):
    for a, b, c, d in ((y, y + 0.09, x, x + w), (y + h - 0.09, y + h, x, x + w), (y, y + h, x, x + 0.09), (y, y + h, x + w - 0.09, x + w)):
        put(tone, a, b, c, d, 0.28), put(high, a, b, c, d, 0.3)
    put(tone, y + h * 0.45, y + h * 0.45 + 0.12, x + w * 0.35, x + w * 0.65, 0.2)


rows = []
y = 0.0
for h in (20, 12, 24, 8, 20, 16, 24, 8, 20, 8):                                  # 160 m of courses
    rows.append((y, h))
    y += h
assert y == M
for y, h in rows:
    x = first = rng.uniform(0, 30)
    while x < first + M - 1:
        l = min(float(rng.choice([16, 24, 24, 32, 40])), first + M - x)
        if first + M - x - l < 10:
            l = first + M - x
        t = 0.8 * (1 + rng.normal(0, 0.035)) * (0.74 if rng.random() < 0.09 else 1)
        put(tone, y, y + h, x, x + l, t), put(rough, y, y + h, x, x + l, 0.5 + rng.normal(0, 0.045))
        kind = rng.random()
        if kind < 0.40 and l >= 20:                                              # two or three pieces, by thin seams
            for k in range(1, (n := int(rng.integers(2, 4)))):
                seam(y, y + h, x + l * k / n - 1, x + l * k / n + 1, 0.10, 0.45, 0.45)
        elif kind < 0.55 and h >= 16:
            seam(y + h * 0.5 - 1, y + h * 0.5 + 1, x, x + l, 0.10, 0.45, 0.45)
        if rng.random() < 0.30 and h >= 12:
            lid(y + h * rng.uniform(0.2, 0.6), x + l * rng.uniform(0.15, 0.75), 2.1, 1.3)
        if rng.random() < 0.16 and h >= 12:
            slats(y + h * 0.3, x + l * rng.uniform(0.2, 0.6), 2.4, 5.0, 6)
        if rng.random() < 0.3:                                                   # screws along one edge
            for q in np.arange(x + 1, x + l - 0.5, 1.6):
                put(tone, y + 0.7, y + 0.82, q, q + 0.12, 0.5)
        seam(y, y + h, x - 1, x + 1, 0.26)
        x += l
    seam(y - 1, y + 1, 0, M, 0.30)
g = np.random.default_rng(3)
soft = np.array(Image.fromarray((g.random((48, 48)) * 255).astype(np.uint8)).resize((N, N), Image.BICUBIC), np.float32) / 255
tone *= 0.96 + 0.07 * soft
rough += 0.10 * (soft - 0.5)
Image.fromarray((255 * np.clip(np.stack((tone, high, rough), 2), 0, 1) + 0.5).astype(np.uint8)).save(sys.argv[1])
