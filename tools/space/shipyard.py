"""Builds the shipyard Morrow: a dock of seven arches, open to one side, and in it a cruiser of 1080 metres that is half done. Its bow has its paint, further back the plates are still in primer, then some
are missing, and its stern is nothing but ribs, through which one can fly. Behind the dock: two smaller ships, stores, a foundry, and where people live.

    python3 tools/space/shipyard.py assets/models/space

Writes shipyard.gltf and shipyard.bin: `shipyard`, the open end of the cruiser towards +Z, the open side of the dock towards +X; and what flies there, towards its own -Z: `tug`, and `panel`, the piece
of hull that it carries. Needs numpy.
"""
import math
import sys

import numpy as np

from girders import *           # noqa: F401,F403
from whole import must_be_whole

seed(41)
X, Y, Z = np.eye(3)
V = lambda *p: np.array(p, float)
materials.update({
    "primer": tinted((0.60, 0.62, 0.34), 1.0), "red lead": tinted((0.60, 0.20, 0.10), 1.0), "crane": tinted((1.0, 0.60, 0.05), 0.95),
    "navy": tinted((0.16, 0.24, 0.36)), "rib": tinted((0.50, 0.42, 0.24), 0.95),
    "molten": shine([1, 0.30, 0.05], 30), "light door": shine([1, 0.80, 0.52], 9)})
FONT["W"], FONT["O"], FONT["M"] = "10001 10001 10001 10101 10101 11011 10001", "01110 10001 10001 10001 10001 10001 01110", "10001 11011 10101 10101 10001 10001 10001"


def sheet(material, a, b, c, d, thick):
    """A plate with two sides and an edge: seen from outside a, b, c, d run counter-clockwise."""
    n = unit(np.cross(b - a, d - a))
    e = [p - n * thick for p in (a, b, c, d)]
    quad(material, a, b, c, d)
    quad("dark" if thick > 1 else material, e[3], e[2], e[1], e[0])
    top = (a, b, c, d)
    for k in range(4):
        q = (k + 1) % 4
        quad(material, e[k], e[q], top[q], top[k])


# ---- A ship that is being built --------------------------------------------------------------------------------------------
LONG, WIDE, HIGH = 1080.0, 92.0, 60.0
rise = lambda x: np.clip(x, 0, 1) ** 2 * (3 - 2 * np.clip(x, 0, 1))


def outline(s):
    """Its section so many metres behind the bow: corners in x and y, counter-clockwise for whoever looks at its stern from behind."""
    w = WIDE * (0.26 + 0.74 * rise(s / 470) ** 0.8) * (1 + 0.10 * rise((s - 760) / 140))
    h = HIGH * (0.24 + 0.76 * rise(s / 400) ** 0.9) * (1 + 0.05 * rise((s - 760) / 140))
    edge = [((w, -0.42 * h), 2), ((w, 0.42 * h), 2), ((0.68 * w, h), 4), ((-0.68 * w, h), 2), ((-w, 0.42 * h), 2), ((-w, -0.42 * h), 2), ((-0.68 * w, -h), 4), ((0.68 * w, -h), 2)]
    out = []
    for k, (p, many) in enumerate(edge):
        q = edge[(k + 1) % len(edge)][0]
        out += [np.array(p) + (np.array(q) - np.array(p)) * i / many for i in range(many)]
    return np.array(out)


# book-begin: half-done
def cruiser(place, ahead, up, size, done, bare, step=24.0):
    """place: where its middle is. Up to `done` metres behind the bow all plates are on it, behind `bare` there are only ribs; in between each plate is there by chance, and the fewer the farther back."""
    ahead, up = unit(ahead), unit(up)
    side = np.cross(up, -ahead)                                                     # to the right for whoever stands behind it and looks at its stern: x of the outline
    at = lambda x, y, s: place + size * (side * x + up * y - ahead * (s - LONG / 2))
    many = int(LONG / step)
    rings = [outline(step * i) for i in range(many + 1)]
    n = len(rings[0])
    corner = lambda i, k: at(*rings[i][k % n], step * i)
    there = np.zeros((many, n), bool)
    for i in range(many):
        s = step * (i + 0.5)
        chance = 1 - rise((s - done) / (bare - done)) if bare > done else float(s < done)
        for k in range(n):
            there[i, k] = rng.random() < chance + (0.18 if i and there[i - 1, k] and 0 < chance < 1 else 0)
    fresh = lambda s: rise((s - done + 330) / 330)                                  # 0: painted long ago, 1: nothing but primer
    for i in range(many):
        s = step * (i + 0.5)
        for k in range(n):
            if not there[i, k]:
                continue
            a, b, c, d = corner(i, k), corner(i, k + 1), corner(i + 1, k + 1), corner(i + 1, k)       # b - a around it, d - a towards the stern
            if np.dot(np.cross(b - a, d - a), (a + c) / 2 - at(0, 0, s)) < 0:
                a, b, c, d = b, a, d, c
            if rng.random() < fresh(s):
                m = rng.choice(["primer", "red lead", "steel"], p=[0.66, 0.20, 0.14])
            else:
                m = "navy" if 6 * 24 < s < 8 * 24 else "paint" if 8 * 24 < s < 8.9 * 24 else rng.choice(["hull", "hull lit", "dark", "steel"], p=[0.60, 0.24, 0.08, 0.08])
            half = 2 if size > 0.6 else 1                                            # each plate is four, with a joint between them and at heights of their own
            out = unit(np.cross(b - a, d - a))
            for u in range(half):
                for v in range(half):
                    e = lambda x, y: a + (b - a) * x + (d - a) * y + (a + c - b - d) * x * y
                    g = 0.012
                    lift = out * rng.uniform(0, 1.1) * size
                    x0, x1, y0, y1 = u / half + g, (u + 1) / half - g, v / half + g, (v + 1) / half - g
                    sheet(m, e(x0, y0) + lift, e(x1, y0) + lift, e(x1, y1) + lift, e(x0, y1) + lift, 1.6 * size)
    thick = 1.25 * size
    for i in range(many + 1):                                                       # its ribs, and what holds them together lengthwise; both end raggedly
        s = step * i
        if not (s > done - 60 or i % 3 == 0):
            continue
        ends = n if s < LONG - 60 else 0.8 * n
        for k in range(n):
            if k < ends:
                beam(corner(i, k), corner(i, k + 1), thick * (1.25 if i % 4 == 0 else 1), "rib")
    last = {k: many - int(rng.integers(0, 5)) for k in range(n)}
    for k in range(n):
        first = max(0, int(done / step) - 2)
        for i in range(first, last[k]):
            beam(corner(i, k), corner(i + 1, k), thick * (0.9 if k % 2 else 1.15), "rib")
    ball_ = at(0, 0, 0)
    nose = rings[0]
    tip = at(0, 0, -20)
    for k in range(n):                                                              # the bow, closed
        a, b = at(*nose[k], 0), at(*nose[(k + 1) % n], 0)
        if np.dot(np.cross(b - a, tip - a), (a + b) / 2 - ball_) < 0:
            a, b = b, a
        m = unit(np.cross(b - a, tip - a))
        put("hull", np.array([a, b, tip]), np.tile(m, (3, 1)), np.tile(np.append(unit(b - a), 1.0), (3, 1)), np.array([a, b, tip])[:, :2] / METRES, [0, 1, 2])
    return at, side, up, -ahead
# book-end: half-done


DONE, BARE = 470.0, 850.0
at, right, up, back = cruiser(V(0, 0, 20), -Z, Y, 1.0, DONE, BARE)
own = lambda s: s - LONG / 2 + 20                                                   # metres behind the bow, as z
box("rib", V(0, -HIGH + 5, own(790)), X, Y, Z, (9, 4, 290), 1)                     # the keel
for s in np.arange(520, 1070, 48):
    box("steel", V(0, -HIGH + 10, own(s)), X, Y, Z, (26, 1.4, 3.0), 0.3)

# Its decks, on both sides of a way through the middle that is 80 metres wide: down there everything is brought in.
for i, s in enumerate(np.arange(500, 1000, 48)):
    for sx in (-1, 1):
        for level, y in enumerate((-30, -10, 10, 30)):
            if rng.random() < 0.92 - 0.75 * (s - 500) / 500:
                box(rng.choice(["steel", "primer", "dark"]), V(sx * 66, y, own(s + 24)), X, Y, Z, (20 if abs(y) < 25 else 15, 0.7, 23.2), 0.1)
                if rng.random() < 0.55:
                    small_things(V(sx * 66, y + 0.7, own(s + 24)), Y, X, Z, 13, 18, 5, (2, 9))
                if rng.random() < 0.7:
                    box("light white", V(sx * 45.5, y + 1.3, own(s + 24)), X, Y, Z, (0.3, 0.35, 9))
        beam(V(sx * 46, -46, own(s)), V(sx * 46, 46, own(s)), 1.0, "rib")
# The wall at which the finished part begins, with a door as large as a house for tugs, and a hall behind it.
wall = own(DONE + 6)
for x, y, hx, hy in ((-62, 0, 26, 56), (62, 0, 26, 56), (0, 43, 36, 14), (0, -43, 36, 14)):
    box("primer", V(x, y, wall), X, Y, Z, (hx, hy, 2.2), 0.4)
for sx in (-1, 1):
    box("light door", V(sx * 36.6, 0, wall + 2.6), X, Y, Z, (0.8, 27, 0.5))
    box("crane", V(sx * 39.5, 0, wall + 2.6), X, Y, Z, (2.0, 30, 0.8), 0.2)
box("crane", V(0, 31.5, wall + 2.6), X, Y, Z, (41, 1.8, 0.8), 0.2)
box("dark", V(0, 0, wall - 96), X, Y, Z, (80, 32, 1), 0.2)                            # its far wall: a gate for what comes in, stacks of it, lamps
edge = 0.985 * outline(DONE - 96)                                                   # and all around it, to the hull: nobody gets into the bow
for k in range(len(edge)):
    p, q, m = V(*edge[k], wall - 97), V(*edge[(k + 1) % len(edge)], wall - 97), V(0, 0, wall - 97)
    for t, n in (((m, p, q), Z), ((m, q, p), -Z)):
        put("dark", np.array(t), np.tile(n, (3, 1)), np.tile([1.0, 0, 0, 1], (3, 1)), np.array(t)[:, :2] / METRES, [0, 1, 2])
for x in (-39, -13, 13, 39):
    box("steel", V(x, -3, wall - 94.5), X, Y, Z, (11.5, 25, 0.8), 0.3)
    box("crane", V(x, 24.5, wall - 94), X, Y, Z, (12.4, 1.4, 1.2), 0.2)
    box("light door", V(x, 28.5, wall - 94), X, Y, Z, (9, 0.6, 0.6))
for sx in (-1, 1):
    for z in (-28, -52, -76):
        box(rng.choice(["primer", "red lead", "steel"]), V(sx * 62, -22, wall + z), X, Y, Z, (13, 9, 9), 0.3)
        small_things(V(sx * 62, -13, wall + z), Y, X, Z, 9, 7, 5, (2, 9))
box("dark", V(0, -33, wall - 48), X, Y, Z, (80, 1, 46), 0.2)
box("dark", V(0, 33, wall - 48), X, Y, Z, (80, 1, 46), 0.2)
for k in range(5):
    for sx in (-1, 1):
        box("light door", V(sx * 14, 31.6, wall - 12 - 18 * k), X, Y, Z, (6, 0.3, 1.0))

# What stands on the finished half: a tower, guns, domes, and what nobody can name.
deck = lambda s: outline(s)[:, 1].max()
for s, half, high, m in ((440, (30, 46), 12, "hull"), (446, (23, 34), 27, "hull lit"), (452, (17, 24), 41, "hull lit"), (456, (24, 9), 50, "hull"), (458, (9, 10), 58, "hull lit")):
    box(m, V(0, deck(s) + high / 2, own(s)), X, Y, Z, (half[0], high / 2, half[1]), 2.0)
box("light warm", V(0, deck(456) + 50.5, own(446.5)), X, Y, Z, (21, 1.0, 0.4))
tube("steel", V(0, deck(458) + 58, own(464)), V(0, deck(458) + 92, own(464)), 1.6, 0.4, n=8)
box("light red", V(0, deck(458) + 93, own(464)), X, Y, Z, (0.9, 0.9, 0.9))
for s, up_ in ((210, 1), (290, 1), (375, 1), (250, -1), (340, -1), (430, -1)):
    y = up_ * deck(s)
    tube("dark", V(0, y - up_ * 1, own(s)), V(0, y + up_ * 5, own(s)), 15, 14, n=20)
    box("hull", V(0, y + up_ * 9, own(s) + 3), X, Y, Z, (11, 4.5, 13), 2.2)
    for x in (-5, 5):
        tube("steel", V(x, y + up_ * 9.5, own(s) - 8), V(x, y + up_ * 11, own(s) - 42), 1.7, 1.2, n=10)
for _ in range(26):
    s = rng.uniform(60, 420)
    up_ = 1 if rng.random() < 0.65 else -1
    small_things(V(rng.uniform(-0.4, 0.4) * outline(s)[:, 0].max(), up_ * (deck(s) - 0.4), own(s)), up_ * Y, X, Z, 12, 16, 5, (1.5, 7))

# ---- The dock: arches that hold the ship from three sides, and what runs along them ---------------------------------------------------
ARCHES = np.arange(-480, 481, 160.0)
bow_ = [V(150, 222, 0), V(-190, 222, 0), V(-285, 125, 0), V(-285, -125, 0), V(-190, -222, 0), V(150, -222, 0)]
for i, z in enumerate(ARCHES):
    p = [q + z * Z for q in bow_]
    for a, b in zip(p, p[1:]):
        lattice(a, b, 8.5, max(5, int(np.linalg.norm(b - a) / 20)), 1.15, up=Z)
    for k, q in enumerate(p):
        box("hull lit" if k in (2, 3) else "hull", q, X, Y, Z, (13, 13, 14), 3)
        if k in (0, 5):
            s = 1 if k == 0 else -1
            box("crane", q + 14 * X, X, Y, Z, (3, 10, 10), 1)
            box("light red", q + 18 * X, X, Y, Z, (1.2, 1.2, 1.2))
    for y in (1, -1):                                                               # floodlights along its arms, towards the ship
        for x in (-150, -60, 30, 110):
            q = V(x, y * 210, z)
            box("dark", q, X, Y, Z, (7, 2.2, 3.4), 0.5)
            box("light white", q - 2.5 * y * Y, X, Y, Z, (6, 0.35, 2.4))
    for y in (-60, 0, 60):
        box("dark", V(-273, y, z), X, Y, Z, (2.2, 7, 3.4), 0.5)
        box("light white", V(-270.4, y, z), X, Y, Z, (0.35, 6, 2.4))
for q, wide in ((bow_[0], 6), (bow_[1], 7), (bow_[2], 10), (bow_[3], 10), (bow_[4], 7), (bow_[5], 6)):
    lattice(q - 520 * Z, q + 520 * Z, wide, 46, 1.1, up=Y)
for y in (222, -222):                                                               # rails under the arms, with a crane on them here and there
    s = 1 if y > 0 else -1
    for x in (-120, 80):
        box("steel", V(x, y - s * 15, 0), X, Y, Z, (1.6, 1.8, 505), 0.2)

arms = []                                                                           # where a robot's hand is: yard_shown.h repeats these


def robot(foot, elbow, hand):
    """Hangs from the dock and works at the ship."""
    box("crane", foot, X, Y, Z, (8, 6, 8), 1.4)
    tube("crane", foot, foot + unit(elbow - foot) * 12, 5, 4, n=14)
    lattice(foot, elbow, 2.6, 9, 0.7, up=Z)
    ball("dark", elbow, 5.2, 12)
    lattice(elbow, hand + unit(elbow - hand) * 7, 1.9, 8, 0.55, up=Z)
    tube("crane", hand + unit(elbow - hand) * 9, hand + unit(elbow - hand) * 3, 2.6, 1.2, n=12)
    tube("steel", hand + unit(elbow - hand) * 3, hand + unit(elbow - hand) * 1, 0.6, 0.3, n=8)
    box("light white", hand + unit(elbow - hand) * 9 + 3.4 * Z, X, Y, Z, (0.8, 0.8, 0.5))
    arms.append(hand)


for s, x, y in ((560, -20, 1), (610, 34, 1), (690, -44, 1), (770, 12, 1), (850, 48, 1), (590, 26, -1), (660, -30, -1), (740, 40, -1), (820, -12, -1), (520, 50, -1)):
    foot = V(-120 if x < 0 else 80, y * 200, own(s) + rng.uniform(-26, 26))
    hand = V(x, y * (HIGH + 4.5), own(s))
    elbow = (foot + hand) / 2 + V((-1 if x < 0 else 1) * 34, y * 12, rng.uniform(-14, 14))
    robot(foot, elbow, hand)
for s, y in ((600, 20), (700, -18), (800, 14)):                                     # and from the back
    hand = V(-WIDE - 5, y, own(s))
    robot(V(-262, y * 2, own(s) + 20), V(-180, y + 38, own(s) + 4), hand)
for s, y in ((180, 0), (330, 12), (440, -14)):                                      # bridges to the finished part: people, power
    x = outline(s)[:, 0].max()
    for k in (-1, 1):
        tube("steel", V(-276, y + 5 * k, own(s) + 6), V(-x + 1, y + 5 * k, own(s) + 6), 1.5, n=8, caps=False)
    box("hull lit", V((-276 - x) / 2, y, own(s)), X, Y, Z, ((276 - x) / 2, 4.6, 4.6), 0.8)
    box("crane", V(-x - 5, y, own(s)), X, Y, Z, (4, 7.5, 7.5), 1.2)

for s0, s1, y in ((500, 640, 1), (640, 780, 1), (520, 700, -1)):                    # scaffolds that follow the edge of what is done
    for k in range(int((s1 - s0) / 20)):
        z = own(s0 + 20 * k)
        q = V(WIDE + 9, y * 12, z)
        box("crane", q, X, Y, Z, (4, 0.4, 9.6), 0.05)
        for t in (-1, 1):
            beam(q + V(3.6 * t, -11, -9), q + V(3.6 * t, 11, -9), 0.35, "crane")
        beam(q + V(3.6, 4, -9.6), q + V(3.6, 4, 9.6), 0.22, "crane")
        if k % 2:
            box("light white", q + V(3.6, 10.5, -9), X, Y, Z, (0.5, 0.5, 0.5))

# The name, on the upper edge, for whoever comes from outside.
sign = V(163, 226, -80)
box("dark", sign - 3 * X, X, Y, Z, (1.4, 18, 66), 0.4)
text_on("MORROW", sign, -Z, Y, X, 3.5, "sign")
for z in (-40, 40):
    beam(sign + V(-4, -10, z), V(150, 222, -80 + z), 1.2)

# Two engines, each as large as a block of houses, wait below for the day on which the stern is done.
for z in (330, 440):
    m = V(30, -152, z)
    tube("dark", m - 48 * X, m - 4 * X, 26, 30, n=28)
    tube("steel", m - 4 * X, m + 20 * X, 30, 24, n=28, caps=False)
    for k in range(5):
        tube(("steel", "crane", "red lead")[k % 3], m + V(-44 + 9 * k, 0, 0), m + V(-41 + 9 * k, 0, 0), 31.5, n=28)
    tube("steel", m + 20 * X, m + 62 * X, 23, 38, n=32, caps=False)
    tube("dark", m + 20 * X, m + 62 * X, 22, 37, n=32, caps=False, inside=True)
    tube("dark", m + 20 * X, m + 21 * X, 22, n=24)
    small_things(m - 26 * X + 27 * Y, Y, X, Z, 16, 10, 12, (2, 7))
    for x in (-34, 6):
        for k in (-1, 1):
            beam(m + V(x, -26, 14 * k), V(m[0] + x, -214, z + 22 * k), 1.8, "crane")

# ---- Behind it: the backbone, homes, stores, a foundry, two smaller ships ----------------------------------------------------------------
BACK = -345.0
for z0, z1, r, m in ((-500, -330, 34, "hull"), (-318, -170, 40, "hull"), (-158, 60, 34, "hull"), (72, 250, 40, "hull"), (262, 420, 34, "hull")):
    tube("dark", V(BACK, 0, z0), V(BACK, 0, z1), r, n=28)
    for k in range(int((z1 - z0) / 18)):                                            # plates on the drum: each a piece of a ring, with a height of its own
        for j in range(12):
            if rng.random() < 0.12:
                continue
            a0, a1, h = 2 * math.pi * j / 12 + 0.02, 2 * math.pi * (j + 1) / 12 - 0.02, rng.uniform(0.6, 3.4)
            c = [V(BACK + (r + h) * math.cos(a), (r + h) * math.sin(a), z) for a, z in ((a0, z0 + 18 * k + 1), (a1, z0 + 18 * k + 1), (a1, z0 + 18 * k + 17), (a0, z0 + 18 * k + 17))]
            sheet("hull lit" if rng.random() < 0.34 else rng.choice(["hull", "hull", "steel", "dark"]), *c, h)
for z in (-324, -164, 66, 256):
    tube("steel", V(BACK, 0, z - 8), V(BACK, 0, z + 8), 27, n=24)
for z in ARCHES:                                                                    # how the arches hold on to it
    for y in (-1, 1):
        lattice(V(-285, 125 * y, z), V(BACK, 34 * y, z), 6, 6, 1.0, up=Z)

for i in range(6):                                                                  # homes, above it, with a view of the ships
    z, h = -300 + 46 * i, (52, 74, 88, 70, 80, 46)[i]
    q = V(BACK + (6 if i % 2 else -10), 38, z)
    box("hull lit", q + h / 2 * Y, X, Y, Z, (17, h / 2, 17), 2.4)
    box("hull", q + (h + 3) * Y, X, Y, Z, (12, 3, 12), 1.0)
    small_things(q + (h + 6) * Y, Y, X, Z, 9, 9, 6, (2, 10))
    if i < 5:
        tube("hull lit", q + V(0, 24, 16), V(BACK, 62, z + 32), 4, n=12)
garden(V(BACK - 34, 0, -245), -X, Z, Y, 60)

for k in range(5):                                                                  # stores: racks full of plates and beams
    z = 120 + 62 * k
    m = V(BACK - 70, 0, z)
    for y in (-46, 46):
        lattice(m + V(-46, y, -24), m + V(38, y, -24), 2.6, 7, 0.6, up=Y)
        lattice(m + V(-46, y, 24), m + V(38, y, 24), 2.6, 7, 0.6, up=Y)
    for x in (-40, -8, 24):
        beam(m + V(x, -46, -24), m + V(x, 46, -24), 0.9), beam(m + V(x, -46, 24), m + V(x, 46, 24), 0.9)
    y = -42.0
    while y < 40:
        t = rng.uniform(1.0, 2.2)
        if rng.random() < 0.80:
            box(rng.choice(["primer", "primer", "steel", "red lead", "hull"]), m + V(rng.uniform(-6, 3), y, 0), X, Y, Z, (rng.uniform(26, 36), t / 2, rng.uniform(17, 22)), 0.05)
        y += t + rng.choice([0.5, 0.8, 5.0], p=[0.6, 0.3, 0.1])
    box("light white", m + V(38, 50, 0), X, Y, Z, (1.2, 0.5, 6))
containers(V(BACK - 20, 44, 180), Z, Y, X, (9, 3, 4), 0.9)
containers(V(BACK - 14, 44, 330), Z, Y, X, (8, 4, 4), 0.9)

kiln = V(BACK - 40, -20, -430)                                                      # the foundry, to which the ore from Pellworm goes
tube("red lead", kiln - 60 * Z, kiln + 60 * Z, 46, n=32)
for z in np.arange(-54, 60, 18):
    tube("dark", kiln + (z - 2.4) * Z, kiln + (z + 2.4) * Z, 48.5, n=32)
for z in np.arange(-45, 50, 18):
    for a in range(9):
        o = V(math.cos(0.7 * a + 2.0), math.sin(0.7 * a + 2.0), 0)
        box("molten", kiln + o * 46.3 + z * Z, np.cross(Z, o), o, Z, (7, 0.5, 2.2))
for i in range(3):
    q = kiln + V(-22 + 22 * i, 44, -34 + 30 * i)
    tube("steel", q, q + 46 * Y, 5, 4, n=16, caps=False)
    tube("dark", q + 44 * Y, q + 47 * Y, 4.8, n=16)
box("hull", kiln + V(0, 0, 76), X, Y, Z, (30, 26, 17), 3)
small_things(kiln + V(-29, 0, 76), -X, Y, Z, 20, 12, 10, (2, 8))
lattice(kiln - V(0, 40, 0), kiln - V(0, 190, 0), 7, 9, 1.0, up=Z)                    # and what cools it
for k in range(4):
    for s in (-1, 1):
        box("radiator", kiln - V(0, 74 + 34 * k, 0) + 52 * s * Z, Z, X, Y, (40, 0.7, 15), 0.1)

for k, (z, done, bare) in enumerate(((-60, 760, 1200), (30, 120, 560))):            # two corvettes: one nearly done, one hardly begun
    m = V(BACK - 175, 0, z)
    cruiser(m, -X, Y, 0.22, done, bare, 40.0)
    for x in (-95, -35, 25, 85):
        for y in (-1, 1):
            lattice(m + V(x, 40 * y, -30), m + V(x, 40 * y, 30), 2.2, 6, 0.5, up=Y)
            beam(m + V(x, 40 * y, 0), m + V(x, 15 * y, 0), 0.9, "crane")
            box("light white", m + V(x, 37 * y, 14), X, Y, Z, (2.4, 0.3, 1.0))
        beam(m + V(x, -40, -30), m + V(x, 40, -30), 1.0)
    lattice(m + V(-110, 40, -30), m + V(150, 40, -30), 3.0, 18, 0.7, up=Y)
    lattice(m + V(-110, -40, -30), m + V(150, -40, -30), 3.0, 18, 0.7, up=Y)

yard = taken()

# A tug: all engine, a cabin on top, four hands in front.
box("crane", (0, 0, 1.5), X, Y, Z, (3.0, 2.2, 5.0), 0.8)
box("hull lit", (0, 3.0, -0.6), X, Y, Z, (1.6, 1.2, 2.0), 0.5)
box("light warm", (0, 3.3, -2.7), X, Y, Z, (1.2, 0.45, 0.1))
box("dark", (0, 0, 6.6), X, Y, Z, (4.6, 1.8, 1.8), 0.4)
for x in (-1, 1):
    bell((3.9 * x, 0, 7.6), Z, 2.8, 1.5, 1.9, "light blue", n=14, deep=0.35)
    for y in (-1, 1):
        beam((2.4 * x, 1.4 * y, -3), (5.4 * x, 3.6 * y, -6), 0.4, "crane")
        beam((5.4 * x, 3.6 * y, -6), (4.6 * x, 3.2 * y, -8.6), 0.32)
        ball("dark", (5.4 * x, 3.6 * y, -6), 0.56, 12)
        box("dark", (4.6 * x, 3.2 * y, -8.7), X, Y, Z, (0.8, 0.8, 0.3), 0.05)
tug = taken()

# What it carries: a piece of the hull, with the ends of ribs behind it. Its middle is where the tug's hands are.
box("primer", (0, 0, -1.4), X, Y, Z, (12, 7.5, 0.55), 0.1)
for x in (-9, -3, 3, 9):
    box("rib", (x, 0, -0.5), X, Y, Z, (0.35, 7.2, 0.6), 0.05)
for y in (-5, 5):
    box("rib", (0, y, -0.4), X, Y, Z, (11.6, 0.3, 0.45), 0.05)
box("red lead", (6, 2.6, -2.1), X, Y, Z, (3.2, 2.4, 0.3), 0.05)

panel = taken()
must_be_whole("tug", tug), must_be_whole("panel", panel)
if "--hands" in sys.argv:
    print(",\n".join("{%.0f, %.1f, %.0f}" % tuple(p) for p in arms))
write(sys.argv[1], "shipyard", {"shipyard": yard, "tug": tug, "panel": panel}, [f"station/textures/{n}" for n in ("plate_color.jpg", "plate_normal.png", "plate_orm.jpg", "hull_color.jpg", "hull_normal.png", "hull_orm.jpg", "hull_light.png")], "yard ", small=True)
