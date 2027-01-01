"""The skin of a ship of 150 m on a square of 60 m, in the three channels of tools/draw/plate_sheet.py: courses of plates that run along the ship, a deck (3 m) wide, each plate 5 to 9 m long, as a yard lays them; now and then a broad one,
a hatch, and a few plates welded on top later. Seams are 5 cm, so that they are still to be seen from 300 m."""
import numpy as np
from PIL import Image
SIDE, METRES = 2048, 60.0
rng = np.random.default_rng(4)
px = SIDE / METRES
tone, high, gloss = np.full((SIDE, SIDE), 0.8), np.ones((SIDE, SIDE)), np.full((SIDE, SIDE), 0.5)
put = lambda a, u0, u1, v0, v1: a[int(round(v0 * px)):int(round(v1 * px)), int(round(u0 * px)):int(round(u1 * px))]
def seam(u0, u1, v0, v1, dark=0.42):
    put(tone, u0, u1, v0, v1)[:] *= dark; put(high, u0, u1, v0, v1)[:] = 0.2
w = 0.052
u, before = 0.0, []
while u < METRES - 0.01:
    wide = 6.0 if rng.random() < 0.16 and u < METRES - 6 else 3.0
    v, joints = -rng.uniform(0, 6), []
    while v < METRES:
        l = rng.uniform(5.0, 9.0)
        while any(abs(v + l - q) < 1.0 for q in before):                          # joints of neighbours never meet
            l += 0.7
        a, b = max(v, 0), min(v + l, METRES)
        if b > a:
            t = 1 + rng.normal(0, 0.020) - (0.07 if rng.random() < 0.05 else 0)
            put(tone, u, u + wide, a, b)[:] *= t
            put(gloss, u, u + wide, a, b)[:] += rng.normal(0, 0.03)
            if rng.random() < 0.10 and b - a > 3:                                 # a hatch for people
                x, y = u + rng.uniform(0.5, wide - 1.6), a + rng.uniform(0.8, b - a - 2)
                for q in ((x, x + 0.9, y, y + w), (x, x + 0.9, y + 1.2, y + 1.2 + w), (x, x + w, y, y + 1.2), (x + 0.9, x + 0.9 + w, y, y + 1.2 + w)):
                    seam(*q, dark=0.6)
            if b < METRES:
                seam(u, u + wide, b - w / 2, b + w / 2)
                joints.append(b)
        v += l
    seam(u, u + w, 0, METRES)
    before, u = joints, u + wide
for _ in range(7):                                                                 # plates that were welded on later
    a, b, x, y = rng.uniform(1.6, 3.4), rng.uniform(2.0, 5.0), rng.uniform(1, 55), rng.uniform(1, 54)
    k = 1 + rng.choice([-0.10, 0.07])
    put(tone, x, x + a, y, y + b)[:] = 0.8 * k; put(high, x, x + a, y, y + b)[:] = 1; put(gloss, x, x + a, y, y + b)[:] = 0.56
    for q in ((x, x + a, y, y + w), (x, x + a, y + b, y + b + w), (x, x + w, y, y + b), (x + a, x + a + w, y, y + b + w)):
        seam(*q, dark=0.6)
sheet = np.stack((np.clip(tone, 0, 1), np.clip(high, 0, 1), np.clip(gloss, 0, 1)), 2)
Image.fromarray((255 * sheet + 0.5).astype(np.uint8)).save("out/draw/caracara/plates.png")
