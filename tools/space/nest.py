"""Builds Shrike, the raiders' nest: an asteroid of two kilometres with caves in it. A throat, a shaft through which the sun falls in, a back door, a squeeze for the brave and a chimney from below lead to a hall in its
middle, and two tunnels lead around that: nobody is ever in a dead end, neither who flees nor who hunts. In the hall hangs what they live in: a stolen freighter, decks, huts out of containers, and what they have taken.
Around the throat stand thorns, with ships on them: that is what a shrike does.

    python3 tools/space/nest.py assets/models/space

Writes nest.gltf and nest.bin, the throat open towards +Z, with these in it: `nest`; `nest_lit`, all that burns as long as their reactor runs, and `nest_dark`, the same without light; and what stands in it, but
may go: `reactor`, `reactor_dead`, `turret` and `dish`. A last one, `spacer`, is somebody in a suit. And ../../game/places/nest.den, a text: where all of that is, as far as the game wants to know (src/game/sim/den.h).
Another nest is another such file: neither the rules nor the picture know any place of this one. Needs numpy.
"""
import math
import os
import sys

os.environ.setdefault("OPENBLAS_NUM_THREADS", "1")       # else numpy keeps all cores busy with products of three numbers
import numpy as np

from girders import *           # noqa: F401,F403
from whole import must_be_whole
from stone import PICTURES, STONES, layers, normals_of, put_rock, skin

seed(1313)
X, Y, Z = np.eye(3)
V = lambda *p: np.array(p, float)
materials.update(STONES)
materials.update({"blood": tinted((0.42, 0.05, 0.04), 1.0), "light pink": shine([1, 0.16, 0.72], 14), "light green": shine([0.18, 1, 0.35], 16), "light neon": shine([1, 0.10, 0.32], 22), "dead lamp": {"pbrMetallicRoughness": {"baseColorFactor": [0.10, 0.095, 0.09, 1], "metallicFactor": 0, "roughnessFactor": 0.35}},
    "suit": {"pbrMetallicRoughness": {"baseColorFactor": [0.72, 0.36, 0.10, 1], "metallicFactor": 0, "roughnessFactor": 0.75}}, "visor": {"pbrMetallicRoughness": {"baseColorFactor": [0.9, 0.55, 0.15, 1], "metallicFactor": 1, "roughnessFactor": 0.12}},
    "cloth red": {"pbrMetallicRoughness": {"baseColorFactor": [0.52, 0.06, 0.05, 1], "metallicFactor": 0, "roughnessFactor": 0.95}}, "cloth white": {"pbrMetallicRoughness": {"baseColorFactor": [0.66, 0.64, 0.58, 1], "metallicFactor": 0, "roughnessFactor": 0.95}},
    "cloth blue": {"pbrMetallicRoughness": {"baseColorFactor": [0.07, 0.14, 0.34, 1], "metallicFactor": 0, "roughnessFactor": 0.95}},
    "light ember": shine([1, 0.24, 0.05], 26), "bone": tinted((0.70, 0.66, 0.56), 1.0),
    "crystal": {"emissiveFactor": [0.05, 0.55, 0.62], "extensions": {"KHR_materials_emissive_strength": {"emissiveStrength": 1.1}}, "pbrMetallicRoughness": {"baseColorFactor": [0.10, 0.42, 0.46, 1], "metallicFactor": 0, "roughnessFactor": 0.12}}})
SUN = unit(V(0.514, 0.266, 0.813))                          # where it stands, seen from here: system.txt says where the rock is and how it is turned

# ---- The rock, as a formula: below 0 it is solid ---------------------------------------------------------------------------
SIZE = V(1000, 680, 815)                                    # half of what the rock measures, about
HALL, ROOM = V(-20, -20, -20), V(345, 220, 285)             # the hall in the middle, and half its size
# Each cave is a line of balls: x, y, z and how wide. The balls between them follow.
CAVES = {
    "throat": [(88, -100, 1130, 112), (75, -88, 875, 86), (31, -78, 700, 72), (-31, -56, 512, 66), (12, -38, 338, 74), (0, -20, 160, 96)],
    "sun": [(*(SUN * 80), 80), (*(SUN * 375), 60), (*(SUN * 700), 64), (*(SUN * 1130), 94)],
    "back": [(-1220, 75, -300, 90), (-950, 88, -288, 66), (-700, 125, -312, 56), (-525, 50, -212, 54), (-300, -20, -90, 84)],
    "squeeze": [(412, 950, -400, 62), (350, 700, -325, 40), (281, 488, -212, 34), (162, 325, -188, 36), (70, 130, -100, 64)],
    "chimney": [(375, -950, 325, 100), (338, -650, 262, 68), (375, -462, 112, 54), (420, -300, 0, 58), (300, -150, 20, 56), (150, -80, 10, 76)],      # up from below
    "gallery": [(-31, -56, 512, 50), (-190, 40, 480, 46), (-360, 110, 330, 48), (-500, 120, 90, 52), (-560, 95, -120, 50), (-600, 85, -250, 52)],     # from the throat to the back door, around the hall
    "loft": [(*(SUN * 420), 48), (330, 260, 180, 42), (400, 330, 0, 42), (340, 420, -130, 42), (281, 488, -212, 40)]}                 # from the shaft to the squeeze
CRATERS = [(unit(rng.normal(size=3)), a) for a in [400, 320, 270, 240, 210, 180, 160] + list(rng.uniform(55, 135, 26))]


def smooth_max(a, b, k):
    h = np.maximum(k - np.abs(a - b), 0) / k
    return np.maximum(a, b) + h * h * k * 0.25


def along(name, steps=14):
    """A cave as many balls, on a curve through its corners."""
    c = np.array(CAVES[name], float)
    c = np.vstack([2 * c[0] - c[1], c, 2 * c[-1] - c[-2]])
    out = []
    for i in range(1, len(c) - 2):
        for t in np.arange(steps) / steps:
            a, b, d, e = c[i - 1], c[i], c[i + 1], c[i + 2]
            out.append(0.5 * (2 * b + (d - a) * t + (2 * a - 5 * b + 4 * d - e) * t * t + (3 * b - a - 3 * d + e) * t ** 3))
    return np.array(out + [c[-2]])


WAYS = {name: along(name) for name in CAVES}


def empty(p):
    """How far it is to the wall of the nearest cave, without its roughness; below 0 in the rock."""
    r = (p - HALL) / ROOM
    away = -(np.sqrt((r * r).sum(1)) - 1) * ROOM.min() * 0.92
    for way in WAYS.values():
        best = np.full(len(p), -1e9)
        for a, b in zip(way, way[1:]):                       # a piece of a cone between two balls, for whatever is close to it
            most = max(a[3], b[3]) + 60
            some = np.flatnonzero(((p > np.minimum(a, b)[:3] - most) & (p < np.maximum(a, b)[:3] + most)).all(1))
            if len(some) == 0:
                continue
            d, off = b[:3] - a[:3], p[some] - a[:3]
            t = np.clip((off * d).sum(1) / (d * d).sum(), 0, 1)
            off = off - t[:, None] * d
            best[some] = np.maximum(best[some], a[3] + (b[3] - a[3]) * t - np.sqrt((off * off).sum(1)))
        away = smooth_max(away, best, 34)
    return away


# book-begin: nest-rock
def solid(p):
    size = SIZE
    r = np.linalg.norm(p / size, axis=1)
    rock = (r - 1) * np.linalg.norm(p, axis=1) / np.maximum(r, 1e-3)                # roughly metres
    near = np.flatnonzero(np.abs(rock) < 230)               # noise is dear, and nobody sees it far from the surface: the large one first, the small ones where it has brought us
    rock[near] -= 115 * layers(p[near] / 520, 2, 3)
    near = np.flatnonzero(np.abs(rock) < 75)
    q = p[near]
    rock[near] += -30 * layers(q / 130, 2, 13) + 20 * np.abs(layers(q / 85, 2, 23)) - 5 * layers(q / 26, 2, 33)
    for way, wide in CRATERS:
        c = way / np.linalg.norm(way / size) * 1.02 + way * wide * 0.55
        some = np.flatnonzero((np.abs(p - c) < 1.4 * wide).all(1))
        rock[some] = smooth_max(rock[some], wide * 1.08 - np.sqrt(((p[some] - c) ** 2).sum(1)), 0.18 * wide)
    caves = np.full(len(p), -1e3)
    some = np.flatnonzero(rock < 60)                        # outside there are none
    caves[some] = empty(p[some])
    near = np.flatnonzero(np.abs(caves) < 40)
    q = p[near]
    ridges = np.abs(layers(q / 48, 2, 43))                  # walls of caves are scooped out, with edges between the scoops
    caves[near] += 9 - 24 * ridges + 4 * layers(q / 17, 2, 53)
    return smooth_max(rock, caves, 10)
# book-end: nest-rock


p, t = skin(solid, V(-1190, -880, -990), V(1190, 880, 990), 11.5)
n = normals_of(p, t)
middle = p[t].mean(1)
inner = empty(middle) > -20 + 16 * layers(middle / 31, 2, 71)                                           # the wall of a cave
put_rock({"rock": ~inner, "fresh rock": inner}, p, t, n)
print(f"the rock: {len(t)} triangles, {inner.sum()} of them in the caves")


def wall(at, way, most=900):
    """From somewhere in a cave to its wall: the place, and how far it is."""
    at, way = np.asarray(at, float), unit(way)
    s = np.arange(0, most, 2.0)
    hit = np.flatnonzero(solid(at + s[:, None] * way) < 0)
    d = s[hit[0]] if len(hit) else most
    return at + way * d, d


def upright(n):
    """Two directions along a wall whose normal is n."""
    side = unit(np.cross(n, Y if abs(n[1]) < 0.9 else X))
    return side, np.cross(n, side)


def slope(at, e=3.0):
    """Which way is out of the rock there."""
    d = solid(np.array([at + e * a for a in (X, -X, Y, -Y, Z, -Z)]))
    return unit(V(d[0] - d[1], d[2] - d[3], d[4] - d[5]))


def way_of(name):
    """Along a cave: places, how wide it is there, and where it goes."""
    w = WAYS[name]
    return w[:, :3], w[:, 3], np.gradient(w[:, :3], axis=0)


# ---- Crystals, where nobody has dug: in the squeeze, the back way and the blind cave ------------------------------------------------
def crystals(at, n, size):
    side, other = upright(n)
    for _ in range(rng.integers(4, 9)):
        a, lean = rng.uniform(0, 2 * math.pi), rng.uniform(0, 0.75)
        d = unit(n + lean * (math.cos(a) * side + math.sin(a) * other))
        foot = at + (math.cos(a) * side + math.sin(a) * other) * rng.uniform(0, 0.5) * size - 1.5 * n
        long_, wide = size * rng.uniform(0.5, 1.6) * (1 - 0.4 * lean), size * rng.uniform(0.09, 0.19)
        tube("crystal", foot, foot + d * long_, wide, 0.86 * wide, n=6, caps=False, turned=a)
        tube("crystal", foot + d * long_, foot + d * (long_ + 1.7 * wide), 0.86 * wide, 0.02, n=6, caps=False, turned=a)


for name, many, size in (("squeeze", 22, 6.5), ("back", 22, 8), ("chimney", 40, 12), ("gallery", 26, 7), ("loft", 16, 7), ("sun", 7, 7)):
    q, r, d = way_of(name)
    for _ in range(many):
        i = int(rng.integers(4, len(q) - 8))
        side, other = upright(unit(d[i]))
        a = rng.uniform(0, 2 * math.pi)
        at, far = wall(q[i], math.cos(a) * side + math.sin(a) * other, 130)
        if far >= 130 or np.linalg.norm(at / SIZE) > 0.93:       # out of a mouth
            continue
        crystals(at, slope(at), size * rng.uniform(0.6, 1.3))

# ---- The throat: thorns with ships on them, lamps, a word of welcome -----------------------------------------------------------
q, r, d = way_of("throat")
FONT["P"], FONT["O"], FONT["U"], FONT[" "] = "11110 10001 10001 11110 10000 10000 10000", "01110 10001 10001 10001 10001 10001 01110", "10001 10001 10001 10001 10001 10001 01110", "00000 00000 00000 00000 00000 00000 00000"
for k in range(11):                                         # around its edge
    a = 2 * math.pi * (k + 0.3) / 11
    foot, far = wall(V(76, -88, 770), V(math.cos(a), math.sin(a), 0.10), 190)
    if far > 170:                                           # no edge on this side: from farther in
        foot, _ = wall(V(74, -86, 730), V(math.cos(a), math.sin(a), 0.05), 190)
    n = unit(V(math.cos(a), math.sin(a), 0) * -0.25 + Z)
    long_ = rng.uniform(70, 125)
    tip = foot + n * long_ + V(math.cos(a), math.sin(a), 0) * rng.uniform(6, 26)      # like an open flower: between them there has to be a way
    bend = foot + n * 0.5 * long_ + V(math.cos(a), math.sin(a), 0) * 9
    tube("rust", foot - n * 16, bend, 5.0, 3.6, n=9, caps=False)
    tube("rust", bend, tip, 3.6, 0.25, n=9, caps=False)
    for s in (0.25, 0.55, 0.8):
        p0 = foot + (bend - foot) * s
        tube("dark", p0 - n * 0.8, p0 + n * 0.8, 5.3, n=10)
    if k % 2 == 0 or k in (3, 7):                           # what one gets who flies too close
        at, f = bend + (tip - bend) * 0.45, unit(rng.normal(size=3))
        u = unit(np.cross(f, rng.normal(size=3)))
        boat(at - u * 0.4, f, u, rng.uniform(1.0, 1.7), ("cargo blue", "cargo red", "cargo green", "bone")[k % 4])
        beam(at + 6 * f, at + 11 * f + 4 * u, 0.3), beam(at - 5 * f, at - 10 * f - 3 * u, 0.25)
    box("light ember", tip + n * 1.0, X, Y, Z, (0.8, 0.8, 0.8))
gate = V(77, 28, 818)
box("dark", gate, X, Y, Z, (46, 10, 1.2), 0.3)
text_on("KEEP OUT", gate + 1.3 * Z, X, Y, Z, 1.7, "blood")
for x in (-36, -12, 12, 36):
    box("light sodium", gate + V(x, 13, 4), X, Y, Z, (3, 0.5, 0.6))
    beam(gate + V(x, 9, 0), gate + V(x, 13, 4), 0.3)
for x in (-30, 30):
    beam(gate + V(x, 0, -1), wall(gate + V(x, 0, -4), V(0.1 * x / 30, 1, -0.3), 200)[0], 0.9, "rust")
lamps = []                                                  # that burn, a little before the wall
for name, first, last, every in (("throat", 18, 62, 3), ("back", 24, 52, 5), ("gallery", 12, 62, 7)):          # lamps on the walls, some of them dead
    q, r, d = way_of(name)
    for i in range(first, min(last, len(q)), every):
        side, other = upright(unit(d[i]))
        for a in ((0.6, 3.7) if name == "throat" else (1.4,)):
            at, _ = wall(q[i], math.cos(a) * side + math.sin(a) * other, 130)
            n = slope(at)
            u, w = upright(n)
            box("dark", at + n * 1.2, u, w, n, (2.4, 1.2, 1.4), 0.2)
            if rng.random() < 0.85:
                if name == "throat":
                    lamp = at + n * 6.5
                    for _ in range(12):                     # in a crease that would be the opposite wall
                        lamp = lamp + (1.5 * slope(lamp) if solid(lamp[None])[0] < 5 else 0)
                    lamps.append(lamp)
                box("light sodium" if name == "throat" else "light ember", at + n * 2.8, u, w, n, (1.9, 0.7, 0.3))
            if i + every < len(q):                          # and the cable between them
                next_, _ = wall(q[i + every], math.cos(a) * side + math.sin(a) * other, 130)
                beam(at + n * 0.8, (at + next_) / 2 + n * 2.5, 0.28, "dark"), beam((at + next_) / 2 + n * 2.5, next_ + n * 0.8, 0.28, "dark")

# ---- The hall: a stolen freighter, held by girders, and what they have built around it -------------------------------------------------
HULK, AHEAD = V(-70, -34, -70), unit(V(1, 0.05, -0.42))
freighter(HULK, AHEAD, Y)
ACROSS = np.cross(AHEAD, Y)
sign = HULK + AHEAD * 60 + ACROSS * 9.4
FONT["H"], FONT["I"] = "10001 10001 10001 11111 10001 10001 10001", "01110 00100 00100 00100 00100 00100 01110"
text_on("SHRIKE", sign, AHEAD, Y, ACROSS, 0.62, "blood")
text_on("SHRIKE", HULK + AHEAD * 60 - ACROSS * 9.4, -AHEAD, Y, -ACROSS, 0.62, "blood")
for at, way in ((HULK - 60 * AHEAD, V(-0.3, 1, 0.1)), (HULK - 60 * AHEAD, V(-0.4, -1, -0.2)), (HULK + 46 * AHEAD, V(0.2, 1, -0.4)), (HULK + 46 * AHEAD, V(0.3, -1, -0.3)), (HULK - 66 * AHEAD, V(-1, 0.1, -0.2)), (HULK + 70 * AHEAD, V(0.6, 0.1, -1))):
    end, far = wall(at, way, 400)
    start = at + unit(way) * 11
    lattice(start, end + unit(way) * 8, 3.2, max(4, int(far / 14)), 0.6, up=X)
    n = -unit(way)
    u, w = upright(n)
    box("rust", end + n * 2, u, w, n, (9, 9, 5), 1.4)

parked = []                                                 # where ships stand: nest_shown.h repeats it
DECKS = [(V(84, -62, 36), 0.4, "l"), (V(26, 48, -148), 2.2, "l"), (V(-178, 38, 50), -0.9, "l"), (V(-26, -120, 76), 1.3, "l"), (V(126, 30, -80), 0.0, "h")]
for at, turn, kind in DECKS:
    f, wide = V(math.sin(turn), 0, math.cos(turn)), 15 if kind == "l" else 21
    s = np.cross(f, Y)
    box("dark", at, s, Y, f, (wide, 1.0, wide * 1.15), 0.4)
    box("machine", at - 1.6 * Y, s, Y, f, (wide * 0.9, 0.7, 1.4), 0.1), box("machine", at - 1.6 * Y, s, Y, f, (1.4, 0.7, wide), 0.1)
    for x in (-1, 1):
        for z in (-1, 1):
            box("light ember", at + s * x * (wide - 1) + f * z * (wide * 1.15 - 1) + 1.3 * Y, X, Y, Z, (0.7, 0.35, 0.7))
        tube("rust", at + s * x * (wide + 2) - f * 9, at + s * x * (wide + 2) + f * 9, 1.6, n=10)
    beam(at - 2 * Y, HULK + AHEAD * np.clip((at - HULK) @ AHEAD, -45, 45) + Y * np.sign(at[1] - HULK[1]) * 4, 1.2, "rust")
    small_things(at + 1 * Y - s * (wide - 3), Y, f, s, 9, 1.5, 4, (1, 3))
    parked.append((at + (3.0 if kind == "l" else 4.2) * Y, turn, kind))
for at, up, many in ((V(-10, 6, -70), Y, 9), (V(-120, -14, -60), Y, 8), (V(30, -66, -96), -Y, 7), (V(-90, -78, -40), -Y, 7)):       # huts: containers with windows cut into them
    for _ in range(many):
        c = at + V(rng.uniform(-24, 24), 0, rng.uniform(-16, 16)) + up * rng.uniform(0, 14)
        a = rng.choice([0.0, 0.4, math.pi / 2])
        f, s = V(math.cos(a), 0, math.sin(a)), V(-math.sin(a), 0, math.cos(a))
        box(rng.choice(["cargo red", "cargo blue", "cargo yellow", "rust", "hull", "steel"]), c, f, Y, s, (6, 2.4, 2.4), 0.15)
        for x in np.arange(-4.5, 5, 2.2):
            if rng.random() < 0.55:
                for z in (-1, 1):
                    box("light warm" if rng.random() < 0.7 else "light ember", c + f * x + s * z * 2.42, f, Y, s, (0.55, 0.45, 0.06))
        if rng.random() < 0.5:
            beam(c + 2.4 * Y, c + 2.4 * Y + rng.uniform(4, 13) * Y, 0.16)
        beam(c, HULK + AHEAD * np.clip((c - HULK) @ AHEAD, -50, 50), 0.5, "rust")

# Where their reactor may hang, off some large ship, too bright for this place: a thing of its own, since it may burst, and it is not always in the same place. This is what holds it, there or not.
HEARTS = [V(-232, -76, -138), V(-556, 104, -60), V(384, -440, 86)]
for heart in HEARTS:
    for a in range(3):
        way = V(math.cos(2.1 * a + 2.4), 0.25 - 0.3 * a, math.sin(2.1 * a + 2.4))
        end, _ = wall(heart, way, 400)
        beam(heart + unit(way) * 21, end, 1.5, "rust")
    for y in (-31, 31):
        tube("rust", heart + (y - 1.5) * Y, heart + (y + 1.5) * Y, 13, n=20)
        end, _ = wall(heart + y * Y, V(-0.3, y / 31, -0.2), 400)
        lattice(heart + (y * 1.06) * Y, end, 3.5, max(2, int(np.linalg.norm(end - heart - y * Y) / 12)), 0.5, up=X)
for k in range(4):                                          # what goes from the first one to the ship
    foot = HEARTS[0] + (13 * AHEAD - (k * 3 - 5) * ACROSS) + 31 * Y
    beam(foot, HULK - AHEAD * 60 + (k * 2 - 3) * ACROSS + 9 * Y, 0.55, "dark")

STORES = V(150, -112, -118)                                 # what they have taken
box("dark", STORES - 9 * Y, X, Y, Z, (30, 1.2, 24), 0.4)
containers(STORES - 7.6 * Y + V(-4, 0, -6), X, Y, Z, (3, 2, 5), 0.9)
for _ in range(16):
    c = STORES + V(rng.uniform(-26, 26), rng.uniform(-6, 12), rng.uniform(12, 22))
    box(rng.choice(["bone", "steel", "cargo green", "paint"]), c, unit(rng.normal(size=3)), Y, Z, tuple(rng.uniform(0.8, 2.4, 3)), 0.15)
beam(STORES - 9 * Y, HULK + 40 * AHEAD, 1.3, "rust")
end, _ = wall(STORES, V(0.4, -1, -0.3), 300)
lattice(STORES - 10 * Y, end, 2.4, 6, 0.5, up=X)
for x in (-28, 28):
    box("light sodium", STORES + V(x, 6, 22), X, Y, Z, (0.6, 2.2, 0.6))
    beam(STORES + V(x, -8, 22), STORES + V(x, 6, 22), 0.4)


# ---- Who lives here --------------------------------------------------------------------------------------------------------
FONT.update({"A": "01110 10001 10001 11111 10001 10001 10001", "B": "11110 10001 10001 11110 10001 10001 11110", "C": "01111 10000 10000 10000 10000 10000 01111", "D": "11110 10001 10001 10001 10001 10001 11110",
             "F": "11111 10000 10000 11110 10000 10000 10000", "G": "01111 10000 10000 10011 10001 10001 01110", "N": "10001 11001 10101 10011 10001 10001 10001", "W": "10001 10001 10001 10101 10101 11011 10001",
             "Y": "10001 10001 01010 00100 00100 00100 00100", "M": "10001 11011 10101 10101 10001 10001 10001", "V": "10001 10001 10001 10001 10001 01010 00100", "!": "00100 00100 00100 00100 00100 00000 00100"})


def spacer(at, up, ahead, sits=False, waves=False):
    """Somebody in a suit, 2 metres."""
    up, ahead = unit(up), unit(ahead)
    ahead = unit(ahead - up * (ahead @ up))
    side = np.cross(ahead, up)
    p = lambda x, y, z: at + side * x + up * y + ahead * z
    ball("suit", p(0, 1.72, 0.02), 0.23, 8), ball("visor", p(0, 1.73, 0.09), 0.19, 8)
    box("suit", p(0, 1.15, 0), side, up, ahead, (0.27, 0.34, 0.17), 0.08)
    box("cloth white", p(0, 1.22, -0.27), side, up, ahead, (0.24, 0.32, 0.12), 0.05)
    for x in (-1, 1):
        if sits:
            tube("suit", p(0.14 * x, 0.82, 0.05), p(0.17 * x, 0.80, 0.52), 0.11, 0.09, n=6), tube("suit", p(0.17 * x, 0.80, 0.52), p(0.17 * x, 0.35, 0.55), 0.09, 0.10, n=6)
        else:
            tube("suit", p(0.14 * x, 0.85, 0), p(0.18 * x, 0.05, 0.03 * x), 0.12, 0.10, n=6)
        hand = p(0.55 * x, 2.05, 0.1) if waves and x > 0 else p(0.40 * x, 0.88, 0.30)
        elbow = p(0.52 * x, 1.45, 0.05) if waves and x > 0 else p(0.40 * x, 1.12, 0.02)
        tube("suit", p(0.30 * x, 1.40, 0), elbow, 0.09, 0.08, n=6), tube("suit", elbow, hand, 0.08, 0.09, n=6)
    box("light white", p(0.13, 1.93, 0.12), side, up, ahead, (0.06, 0.04, 0.05))


def hangs(a, b, deep, steps=10):
    """A rope between two places, as if there were weight. Where it is, in steps."""
    t = np.linspace(0, 1, steps + 1)[:, None]
    q = np.asarray(a) * (1 - t) + np.asarray(b) * t - Y * deep * 4 * t * (1 - t)
    for u, w in zip(q, q[1:]):
        beam(u, w, 0.07, "dark")
    return q


on_hulk = lambda along, across, high: HULK + AHEAD * along + ACROSS * across + Y * high
# Their bar: a glass front on the back of the freighter's bow, with a sign that can be read from the shaft, and stools for whoever finds a way to sit on them.
bar = on_hulk(48, 0, 21)
box("dark", bar + 8.4 * Y, AHEAD, Y, ACROSS, (12, 2.6, 6.6), 0.4), box("rust", bar, AHEAD, Y, ACROSS, (11, 4.4, 7), 0.5), box("dark", bar + 4.8 * Y, AHEAD, Y, ACROSS, (12.2, 0.5, 8.4), 0.2)
for side in (-1, 1):
    out = ACROSS * side
    box("light warm", bar - 0.6 * Y + out * 7.02, AHEAD, Y, ACROSS, (9.4, 2.3, 0.05))
    for x in np.arange(-9.4, 9.5, 3.13):
        box("dark", bar - 0.6 * Y + out * 7.15 + AHEAD * x, AHEAD, Y, ACROSS, (0.18, 2.4, 0.14))
    box("steel", bar - 4.6 * Y + out * 10, AHEAD, Y, ACROSS, (11, 0.25, 3), 0.1)
    text_on("THORN BAR", bar + 8.6 * Y + out * 7.4, np.cross(Y, out), Y, out, 0.42, "light neon")
    beam(bar + 5 * Y + out * 7.2 - AHEAD * 9, bar + 11 * Y + out * 7.2 - AHEAD * 9, 0.14), beam(bar + 5 * Y + out * 7.2 + AHEAD * 9, bar + 11 * Y + out * 7.2 + AHEAD * 9, 0.14)
    for x in (-7, -4.6, -2.2, 0.4, 3, 6):
        stool = bar - 4.35 * Y + out * 9.2 + AHEAD * x
        tube("steel", stool, stool + 0.8 * Y, 0.08, n=6), tube("cargo red", stool + 0.8 * Y, stool + 0.92 * Y, 0.32, n=10)
        if rng.random() < 0.7:
            spacer(stool + 0.10 * Y, Y, -out if rng.random() < 0.75 else out, sits=True)
    spacer(bar - 4.35 * Y + out * 11.6 + AHEAD * (5 - 11 * (side > 0)), Y, -out + 0.4 * AHEAD, waves=True)

# Coloured bulbs from the bar to wherever there was something to tie them to.
for to, deep in ((DECKS[1][0] + V(0, 12, 0), 12), (DECKS[4][0] + V(-18, 9, 10), 9), (V(-10, 34, -70), 7), (DECKS[2][0] + V(12, 10, 0), 22), (DECKS[0][0] + V(0, 14, 0), 16)):
    q = hangs(bar + 5.5 * Y, to, deep, 26)
    for k, at in enumerate(q[1:-1]):
        ball(("light sodium", "light green", "light neon", "light blue")[k % 4], at - 0.35 * Y, 0.42, 6)
# Washing, between the huts.
for a, b in ((V(-32, 22, -64), V(8, 26, -84)), (V(-140, 2, -46), V(-104, 6, -72)), (V(-34, 10, -78), V(12, 14, -58)), (V(-110, 14, -44), V(-60, 24, -52))):
    q = hangs(a, b, 1.6, 14)
    for at, after in zip(q[1:-1], q[2:]):
        if rng.random() < 0.85:
            along, wide, long_ = unit(after - at), rng.uniform(0.6, 1.3), rng.uniform(1.0, 2.4)
            sway = unit(-Y + rng.uniform(-0.25, 0.25) * np.cross(along, Y))
            box(rng.choice(["cloth red", "cloth white", "cloth blue", "bone"]), at + sway * long_ / 2, along, -sway, np.cross(along, sway), (wide / 2, long_ / 2, 0.03))
# Something green has to be there: shelves in a glass box under pink light.
green = on_hulk(-14, 0, 24)
box("dark", green - 4.5 * Y, AHEAD, Y, ACROSS, (15, 0.6, 6), 0.2)
for x in np.linspace(-14, 14, 8):
    for a, b in (((-5.4, -4), (-5.4, 3)), ((-5.4, 3), (0, 5.6)), ((0, 5.6), (5.4, 3)), ((5.4, 3), (5.4, -4))):
        beam(green + AHEAD * x + ACROSS * a[0] + Y * a[1], green + AHEAD * x + ACROSS * b[0] + Y * b[1], 0.2, "hull")
for z in (-3.4, 0, 3.4):
    for y in (-3.6, -0.6):
        box("soil", green + ACROSS * z + Y * y, AHEAD, Y, ACROSS, (13, 0.25, 0.9), 0.1), box("light pink", green + ACROSS * z + Y * (y + 2.4), AHEAD, Y, ACROSS, (13, 0.07, 0.12))
        for x in np.arange(-12.4, 12.6, 1.25):
            ball(rng.choice(["leaf", "leaf light"]), green + AHEAD * (x + rng.uniform(-0.3, 0.3)) + ACROSS * z + Y * (y + 0.8), rng.uniform(0.45, 0.85), 6)
trophies = []
# Trophies on the wall of the hall, across from the bar: ships that did not see the sign, mounted by the nose as others mount deer, each with its own light.
for k, (way, paint) in enumerate(((V(1, 0.16, 0.62), "cargo blue"), (V(1, 0.24, 0.36), "cargo yellow"), (V(1, 0.10, 0.12), "cargo green"))):
    at, _ = wall(V(40, 20, 20), way, 500)
    n = -unit(way)
    w = unit(Y - n * (Y @ n))
    u = np.cross(w, n)
    board = at + n * 9
    box("rust", board, u, w, n, (17, 17, 1.6), 3.0), box("dark", board + n * 1.7, u, w, n, (15, 15, 0.4), 2.6), beam(at - n * 4, board, 2.4, "rust")
    boat(board + n * 11 + w * 1.5, n, w, 2.6, paint)
    text_on(("NO 1", "NO 2", "NO 3")[k], board + n * 2.3 - w * 11.4, u, w, n, 0.42, "bone")
    for x in (-1, 1):
        lamp = board + n * 21 + w * 19 + u * 9 * x
        beam(board + w * 16 + u * 9 * x, lamp, 0.35, "dark"), box("light warm", lamp, u, w, n, (1.6, 0.5, 0.9))
    trophies.append(board + n * 24 + w * 15)
# A ship that is being taken apart: ribs, half its skin, and those who do it.
prey = V(-10, 74, 66)
f, u = unit(V(0.8, 0.1, 0.5)), Y
sd = np.cross(f, u)
for x in np.arange(-24, 25, 4.0):
    wide = 7.5 * math.sqrt(max(0.1, 1 - (x / 30) ** 2))
    ring = [prey + f * x + wide * (math.cos(a) * sd + 0.7 * math.sin(a) * u) for a in np.linspace(0, 2 * math.pi, 11)]
    for a, b in zip(ring, ring[1:]):
        beam(a, b, 0.3, "steel")
    for k in range(10):
        if x < 22 and rng.random() < (0.75 if x < -6 else 0.18):
            nx = 7.5 * math.sqrt(max(0.1, 1 - ((x + 4) / 30) ** 2)) / wide
            c = prey + f * x
            quad("cargo green" if k % 3 else "hull", ring[k], ring[k + 1], c + f * 4 + (ring[k + 1] - c) * nx, c + f * 4 + (ring[k] - c) * nx)
beam(prey - f * 24, prey + f * 24, 0.8, "rust")
for x, sgn in ((-20, 1), (18, -1)):
    end, _ = wall(prey + f * x, V(0.1 * sgn, 1, 0.15), 400)
    beam(prey + f * x + 5 * u, end, 0.35, "dark")
for x in (-12, 2, 13):
    spacer(prey + f * x + 5.6 * u, u, f if x < 0 else -f)
# Tanks, and a warning that somebody has shot at.
tanks = on_hulk(-58, 24, 6)
for k in range(4):
    c = tanks + AHEAD * 7.5 * k
    tube("cargo yellow" if k % 2 else "hull", c - 9 * Y, c + 9 * Y, 3.2, n=18), ball("steel", c + 9 * Y, 3.2, 12, 0.5), ball("steel", c - 9 * Y, 3.2, 12, 0.5)
    tube("cargo red", c - 1.2 * Y, c + 1.2 * Y, 3.35, n=18)
beam(tanks + 11 * AHEAD, on_hulk(-47, 8, 4), 1.0, "rust")
box("dark", tanks + 11 * AHEAD + 14.5 * Y, AHEAD, Y, ACROSS, (15, 2.6, 0.3), 0.1)
text_on("NO SMOKING", tanks + 11 * AHEAD + 14.5 * Y + 0.35 * ACROSS, AHEAD, Y, ACROSS, 0.42, "light sodium")
# What else has to be said.
board = STORES + V(0, 20, 25)
box("dark", board, X, Y, Z, (25, 7, 0.4), 0.2)
text_on("NO REFUNDS", board + 3.2 * Y + 0.45 * Z, X, Y, Z, 0.72, "light sodium"), text_on("DAYS WITHOUT FIRE 0", board - 3.6 * Y + 0.45 * Z, X, Y, Z, 0.38, "light neon")
for x in (-22, 22):
    beam(board + V(x, -7, -0.4), STORES + V(x, -8, 22), 0.35)
# Ways from hut to hut that one can climb along, and those who do.
for a, b in ((V(-10, 10, -72), DECKS[1][0]), (V(-112, -8, -58), DECKS[2][0]), (V(28, -68, -92), DECKS[0][0]), (V(-86, -80, -36), DECKS[3][0]), (bar - 4 * Y + 12 * ACROSS, V(-10, 12, -60)), (STORES - 7 * Y, V(34, -70, -98)), (DECKS[4][0], STORES + V(0, 0, 20))):
    axis = unit(b - a)
    across = unit(np.cross(axis, Y)) * 0.8
    beam(a - across, b - across, 0.12), beam(a + across, b + across, 0.12)
    for t in np.arange(2, np.linalg.norm(b - a), 2.0):
        beam(a + axis * t - across, a + axis * t + across, 0.07)
    for _ in range(2):
        t = rng.uniform(0.15, 0.85) * np.linalg.norm(b - a)
        spacer(a + axis * t + 0.15 * Y, unit(Y + 0.2 * axis), axis if rng.random() < 0.5 else -axis)
for at, turn, kind in DECKS:                                # two who wait for something to do, and a tool box
    f = V(math.sin(turn), 0, math.cos(turn))
    s = np.cross(f, Y)
    spacer(at + 1.0 * Y + s * 11 + f * 6, Y, -s), spacer(at + 1.0 * Y + s * 11.5 + f * 9, Y, -f - 0.4 * s, waves=rng.random() < 0.4)
    box("cargo red", at + 1.5 * Y + s * 12 + f * 2, s, Y, f, (0.5, 0.5, 1.1), 0.1)
# Tallies beside the throat's last bend: somebody counts something.
at, _ = wall(V(10, -44, 380), V(1, 0.25, 0), 200)
n = slope(at)
u, w = upright(n)
box("dark", at + n * 1.5, u, w, n, (17, 6, 0.8), 0.3)
for k in range(23):
    c = at + n * 2.4 + u * ((k % 12) * 2.6 - 14.5) - w * (6 * (k // 12) - 3)
    beam(c - w * 1.7 + (u * -4.6 if k % 5 == 4 else 0 * u), c + w * 1.7 + (0 * u), 0.2, "bone")

# ---- What defends it: turrets on the walls, where they look at the ways in. The foot belongs to the rock, the head is a thing of its own ----------------------------------------
turrets = []
for at, way in ((V(77, -90, 790), V(-1, 0.45, 0.1)), (V(77, -90, 790), V(1, 0.1, 0.1)), (V(12, -66, 610), V(0.6, 1, 0)), (V(-10, -45, 420), V(-1, -0.7, 0)),
                (V(0, 0, 80), V(-0.75, 0.75, 0.55)), (V(0, 0, 0), V(0.6, 1, -0.55)), (V(0, -20, 40), V(0.7, -1, 0.5)), (V(-120, -20, -40), V(-0.9, 0.55, -0.5)), (V(-560, 70, -238), V(0.1, 1, 0.2)),
                (V(77, -90, 790), V(0.2, -1, 0.1)), (SUN * 420, V(0.3, -1, 0.3)), (V(-190, 40, 480), V(-0.2, 1, -0.3)), (V(-500, 120, 90), V(-1, -0.3, 0)), (V(400, -330, 20), V(1, 0.3, 0.2)), (V(-140, -30, 60), V(-0.8, -0.8, 0.6))):
    foot, _ = wall(at, way, 500)
    n = unit(slope(foot, 8.0) - 0.6 * unit(way))
    u, w = upright(n)
    tube("dark", foot - 6 * n, foot + 1.6 * n, 5.4, 4.6, n=14), tube("rust", foot + 1.6 * n, foot + 4.2 * n, 2.6, 1.9, n=12), tube("steel", foot + 4.2 * n, foot + 5.0 * n, 2.6, n=14)
    for a in range(4):
        c = foot + 4.2 * (math.cos(a * math.pi / 2) * u + math.sin(a * math.pi / 2) * w)
        beam(c + 1.4 * n, foot + 3.9 * n, 0.35)
    turrets.append((foot + 7.4 * n, n))

# Where the dish may stand by which they call for help: outside, where anybody can see and hit it. A slab with a hut and a red light; the dish itself is a thing of its own.
dishes = []
for way in (V(0.45, 0.62, 0.66), V(-0.55, 0.42, 0.72), V(0.86, -0.12, 0.48), V(-0.2, 0.95, 0.1), V(-0.9, 0.3, 0.32)):
    foot, _ = wall(unit(way) * 1500, -unit(way), 1500)
    n = unit(slope(foot, 25.0) + 0.5 * unit(way))
    u, w = upright(n)
    tube("dark", foot - 20 * n, foot + 3 * n, 26, 23, n=10), tube("rust", foot + 3 * n, foot + 4 * n, 11, n=12)
    box("cargo yellow", foot + 5.4 * n + 17 * u, u, w, n, (2.4, 5, 2.4), 0.2), box("light warm", foot + 5.8 * n + 14.55 * u, w, n, u, (3.2, 0.6, 0.05))
    beam(foot + 7.8 * n + 17 * u, foot + 15 * n + 17 * u, 0.2), box("light red", foot + 15.3 * n + 17 * u, u, w, n, (0.5, 0.5, 0.5))
    spacer(foot + 3 * n - 15 * u + 9 * w, n, w)
    dishes.append((foot + 4 * n, n))


# ---- The files --------------------------------------------------------------------------------------------------------------------
def head():
    """Of a turret: it looks along -Z, two barrels, and one red eye."""
    ball("dark", V(0, 0, 0), 2.45, 16)                       # shows in front, between the barrels, and below, where the foot holds it
    box("hull", V(0, 0.45, 0.75), X, Y, Z, (2.5, 2.15, 2.6), 0.7), box("paint", V(0, 2.65, 1.0), X, Y, Z, (1.4, 0.2, 1.6), 0.1)
    for x in (-1, 1):
        box("steel", V(2.7 * x, 0, 0.2), X, Y, Z, (0.5, 1.1, 1.8), 0.2)
        tube("dark", V(1.5 * x, -0.2, -1.4), V(1.5 * x, -0.2, -6.4), 0.42, 0.34, n=10), tube("steel", V(1.5 * x, -0.2, -5.6), V(1.5 * x, -0.2, -6.9), 0.55, 0.5, n=10)
        for z in (-2.2, -3.1, -4.0):
            tube("steel", V(1.5 * x, -0.2, z), V(1.5 * x, -0.2, z - 0.35), 0.62, n=10)
    box("light ember", V(0, 1.55, -1.87), X, Y, Z, (0.45, 0.22, 0.12))


def dish():
    """It stands along +Y and listens, half up, towards -Z."""
    for a in range(3):
        b = 2 * math.pi * a / 3 + 0.5
        tube("machine", V(4.9 * math.cos(b), -0.7, 4.9 * math.sin(b)), 11.5 * Y, 0.45, n=6)         # a little into the slab
    tube("steel", V(0, 0, 0), 12 * Y, 0.9, n=10), ball("dark", 12.2 * Y, 1.9, 10)
    look = unit(V(0, 0.75, -1))
    hub, (u, w) = 12.6 * Y + 1.6 * look, upright(look)
    with own_dice():
        tube("steel", 12.2 * Y, hub + 0.1 * look, 1.2, 0.85, n=10)                                 # the neck on which it sits
    rings = [(r, 0.034 * r * r) for r in (0.8, 3, 5.4, 7.8, 10, 12)]
    for (r0, h0), (r1, h1) in zip(rings, rings[1:]):
        tube("hull", hub + h0 * look, hub + h1 * look, r0, r1, n=28, caps=False, inside=True), tube("dark", hub + (h0 - 0.35) * look, hub + (h1 - 0.35) * look, r0, r1, n=28, caps=False)
    rim, feed = hub + 4.9 * look, hub + 9.5 * look
    for a in range(28):
        b, c = 2 * math.pi * a / 28, 2 * math.pi * (a + 1) / 28
        beam(rim + 12 * (math.cos(b) * u + math.sin(b) * w), rim + 12 * (math.cos(c) * u + math.sin(c) * w), 0.24, "machine")
    for a in range(3):
        b = 2 * math.pi * a / 3
        beam(hub + 2.8 * look + 9 * (math.cos(b) * u + math.sin(b) * w), feed, 0.18)
    tube("steel", feed - 0.8 * look, feed + 0.9 * look, 1.0, 0.6, n=12), box("light red", feed + 1.2 * look, u, w, look, (0.35, 0.35, 0.35))


def core(dead):
    """The reactor: a column that glows in a cage of ribs. Dead: what is left of the cage."""
    if not dead:
        tube("light blue", -24 * Y, 24 * Y, 6.2, n=20)
    else:
        tube("dark", -24 * Y, -9 * Y, 6.2, 5.0, n=14), tube("dark", 24 * Y, 15 * Y, 6.2, 4.2, n=14), ball("molten", -9 * Y, 4.4, 9, 0.5), ball("molten", 15 * Y, 3.4, 9, 0.5)
    for s in (-1, 1):
        tube("steel", 23 * s * Y, 29.5 * s * Y, 15.5, 11, n=24), tube("dark", 21.5 * s * Y, 23.5 * s * Y, 17.0, n=24)
    for k in range(10):
        a = 2 * math.pi * k / 10
        o, l = V(math.cos(a), 0, math.sin(a)), V(-math.sin(a), 0, math.cos(a))
        if not dead:
            box("hull" if k % 2 else "dark", 13.6 * o, l, Y, o, (2.1, 22, 1.5), 0.5)
            box("machine", 15.3 * o + (6 * (k % 3) - 6) * Y, l, Y, o, (1.3, 2.4, 0.5), 0.2)
        elif k % 10 not in (2, 3, 4):
            for s in (-1, 1):
                foot, long_ = 13.6 * o + 22 * s * Y, rng.uniform(8, 17)
                lean = unit(-s * Y + rng.uniform(-0.1, 0.5) * o + rng.uniform(-0.3, 0.3) * l)
                box("dark", foot + lean * long_ / 2, l, lean, np.cross(l, lean), (2.0, long_ / 2, 1.3), 0.4)
    for y in (-13, 0, 13):
        if not dead:
            tube("steel", (y - 1.1) * Y, (y + 1.1) * Y, 16.4, n=24, caps=False), tube("steel", (y + 1.1) * Y, (y - 1.1) * Y, 15.2, n=24, caps=False, inside=True)
            flange("steel", (y + 1.1) * Y, Y, 16.4, 15.2, n=24), flange("steel", (y - 1.1) * Y, -Y, 16.4, 15.2, n=24)


whole = taken()
FED = {"light sodium", "light warm", "light white", "light pink", "light green", "light neon", "light blue", "sign"}          # by the reactor. What burns red has a battery
lit = {m: whole.pop(m) for m in sorted(FED & set(whole))}
materials.update({f"dead {m}": materials["dead lamp"] for m in lit})                                      # as many kinds as there: one takes the place of the other
things = {"nest": whole, "nest_lit": lit, "nest_dark": {f"dead {m}": all_ for m, all_ in lit.items()}}
for name, build in (("reactor", lambda: core(False)), ("reactor_dead", lambda: core(True)), ("turret", head), ("dish", dish), ("spacer", lambda: spacer(-1.0 * Y, Y, -Z))):
    build()
    things[name] = taken()
    if name == "dish":                                      # twice as large as it is written above: 50 metres across, or nobody finds it on two kilometres of rock
        for m in things[name].values():
            m["p"] = [q * 2.0 for q in m["p"]]
    if name != "reactor_dead":                              # whose halves hold on to the rock
        must_be_whole(name, things[name])

# book-begin: nest-den
MOUTHS = (("throat", 5), ("sun", 34), ("back", 7), ("chimney", 8))                      # caves by which they fly out, and at which place along them
den = ["# Where everything is in the raiders' nest, for src/game/sim/den.h. Written by tools/space/nest.py: change it there. Metres, in the nest's own space."]
numbers = lambda *v: " ".join(f"{x:.6g}" for x in np.concatenate([np.atleast_1d(np.round(x, 3)) for x in v]))
for name, i in MOUTHS:
    q, r, d = way_of(name)
    while np.linalg.norm(q[i] / SIZE) > 0.86:                # not before the hole, but a little way in
        i += 1 if name != "sun" else -1
    out = d[i] if name == "sun" else -d[i]
    den.append(f"mouth {numbers(q[i], unit(out))}")
den += [f"stores {numbers(STORES + V(0, 14, 34))}", f"sun {numbers(SUN)}"] + [f"core {numbers(heart)}" for heart in HEARTS]
den += [f"turret {numbers(at, n)}" for at, n in turrets] + [f"dish {numbers(at, n)}" for at, n in dishes]
den += [f"park {numbers(at, turn)} {'heavy' if kind == 'h' else 'light'}" for at, turn, kind in parked]
den += [f"lamp {numbers(at)}" for at in lamps]
for name, some in (("chimney", (12, 30, 48)), ("squeeze", (16,)), ("back", (30,)), ("gallery", (34, 52)), ("loft", (22,))):       # where crystals glow
    den += [f"glow {numbers(way_of(name)[0][i])}" for i in some]
den += [f"lamp {numbers(at)}" for at in trophies]
den += [f"bar {numbers(bar + 13 * ACROSS)}", f"bar {numbers(bar - 13 * ACROSS)}"]
# Who goes about: from a place to a place, and back.
den += [f"goes {numbers(a, b)}" for a, b in ((bar + 3 * Y - 13 * ACROSS, DECKS[1][0] + V(4, 8, 6)), (V(-20, 34, -60), DECKS[2][0] + V(0, 9, -4)), (DECKS[0][0] + V(-6, 7, 0), DECKS[3][0] + V(5, 14, 0)), (STORES + V(-20, 9, 26), DECKS[0][0] + V(6, 9, -6)),
                                              (prey + V(6, 9, 10), DECKS[2][0] + V(10, 14, 6)), (prey + V(-14, -12, 10), DECKS[0][0] + V(-4, 15, 8)), (DECKS[4][0] + V(-10, 8, 6), bar + 14 * AHEAD + 6 * Y), (V(-90, -86, -20), DECKS[3][0] + V(-8, 8, -6)))]
den += [f"cargo {numbers(STORES + V(0, 9, 36), HULK - 20 * AHEAD - 30 * ACROSS - 24 * Y)}"]                 # a tug with goods, from here to there and back
# book-end: nest-den
den = ("\n".join(den) + "\n").encode()
at = os.path.join(sys.argv[1], "..", "..", "game", "places", "nest.den")
if "--check" in sys.argv:
    with open(at, "rb") as f:
        if f.read() != den:
            sys.exit("nest.den: tools/space/nest.py would write something else now")
else:
    with open(at, "wb") as f:
        f.write(den)
write(sys.argv[1], "nest", things, [f"station/textures/{n}" for n in ("plate_color.jpg", "plate_normal.png", "plate_orm.jpg", "hull_color.jpg", "hull_normal.png", "hull_orm.jpg", "hull_light.png")] + PICTURES, "nest ", small=True)
