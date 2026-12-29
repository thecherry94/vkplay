"""Builds Shrike, the raiders' nest: an asteroid of 1600 metres with caves in it. A throat, a shaft through which the sun falls in, a back door and a squeeze for the brave lead to a hall in its middle, and
there hangs what they live in: a stolen freighter, decks, huts out of containers, a reactor, and what they have taken. Around the throat stand thorns, with ships on them: that is what a shrike does.

    python3 tools/space/nest.py assets/models/space

Writes nest.gltf and nest.bin: `nest`, its throat open towards +Z. The numbers in src/game/nest.h and src/scenes/space/nest_shown.h are repeated from here. Needs numpy.
"""
import math
import os
import sys

os.environ.setdefault("OPENBLAS_NUM_THREADS", "1")       # else numpy keeps all cores busy with products of three numbers
import numpy as np

from girders import *           # noqa: F401,F403
from stone import PICTURES, STONES, layers, normals_of, put_rock, skin

seed(1313)
X, Y, Z = np.eye(3)
V = lambda *p: np.array(p, float)
materials.update(STONES)
materials.update({"blood": tinted((0.42, 0.05, 0.04), 1.0), "light ember": shine([1, 0.24, 0.05], 26), "bone": tinted((0.70, 0.66, 0.56), 1.0),
    "crystal": {"emissiveFactor": [0.05, 0.55, 0.62], "extensions": {"KHR_materials_emissive_strength": {"emissiveStrength": 1.1}}, "pbrMetallicRoughness": {"baseColorFactor": [0.10, 0.42, 0.46, 1], "metallicFactor": 0, "roughnessFactor": 0.12}}})
SUN = unit(V(0.514, 0.266, 0.813))                          # where it stands, seen from here: system.txt says where the rock is and how it is turned

# ---- The rock, as a formula: below 0 it is solid ---------------------------------------------------------------------------
HALL, ROOM = V(-20, -20, -20), V(275, 170, 220)             # the hall in the middle, and half its size
# Each cave is a line of balls: x, y, z and how wide. The balls between them follow.
CAVES = {
    "throat": [(70, -80, 900, 90), (60, -70, 700, 68), (25, -62, 560, 55), (-25, -45, 410, 50), (10, -30, 270, 58), (0, -20, 130, 80)],
    "sun": [(*(SUN * 60), 60), (*(SUN * 300), 46), (*(SUN * 560), 50), (*(SUN * 900), 74)],
    "back": [(-980, 60, -240, 70), (-760, 70, -230, 50), (-560, 100, -250, 40), (-420, 40, -170, 38), (-250, -20, -70, 66)],
    "squeeze": [(330, 760, -320, 46), (280, 560, -260, 27), (225, 390, -170, 22), (130, 260, -150, 23), (60, 110, -90, 50)],
    "blind": [(300, -760, 260, 80), (270, -520, 210, 52), (300, -370, 90, 40), (390, -290, -40, 46), (470, -230, -120, 54)]}
CRATERS = [(unit(rng.normal(size=3)), a) for a in [330, 260, 220, 200, 170, 150, 130] + list(rng.uniform(45, 110, 26))]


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
    size = V(800, 545, 650)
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


p, t = skin(solid, V(-960, -720, -800), V(960, 720, 800), 10.0)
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


for name, many, size in (("squeeze", 20, 5.5), ("back", 22, 8), ("blind", 34, 11), ("sun", 7, 7)):
    q, r, d = way_of(name)
    for _ in range(many):
        i = int(rng.integers(4, len(q) - 8))
        side, other = upright(unit(d[i]))
        a = rng.uniform(0, 2 * math.pi)
        at, far = wall(q[i], math.cos(a) * side + math.sin(a) * other, 130)
        if far >= 130 or np.linalg.norm(at / V(800, 545, 650)) > 0.93:       # out of a mouth
            continue
        crystals(at, slope(at), size * rng.uniform(0.6, 1.3))

# ---- The throat: thorns with ships on them, lamps, a word of welcome -----------------------------------------------------------
q, r, d = way_of("throat")
FONT["P"], FONT["O"], FONT["U"], FONT[" "] = "11110 10001 10001 11110 10000 10000 10000", "01110 10001 10001 10001 10001 10001 01110", "10001 10001 10001 10001 10001 10001 01110", "00000 00000 00000 00000 00000 00000 00000"
for k in range(11):                                         # around its edge
    a = 2 * math.pi * (k + 0.3) / 11
    foot, _ = wall(V(62, -72, 640), V(math.cos(a), math.sin(a), 0.12), 260)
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
gate = V(62, 22, 652)
box("dark", gate, X, Y, Z, (46, 10, 1.2), 0.3)
text_on("KEEP OUT", gate + 1.3 * Z, X, Y, Z, 1.7, "blood")
for x in (-36, -12, 12, 36):
    box("light sodium", gate + V(x, 13, 4), X, Y, Z, (3, 0.5, 0.6))
    beam(gate + V(x, 9, 0), gate + V(x, 13, 4), 0.3)
for x in (-30, 30):
    beam(gate + V(x, 0, -1), wall(gate + V(x, 0, -4), V(0.1 * x / 30, 1, -0.3), 200)[0], 0.9, "rust")
lamps = []                                                  # that burn, a little before the wall: nest_shown.h repeats those of the throat
for name, first, last, every in (("throat", 22, 62, 3), ("back", 24, 52, 5)):          # lamps on the walls, some of them dead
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
text_on("SHRIKE", sign, -AHEAD, Y, ACROSS, 0.62, "blood")
text_on("SHRIKE", HULK + AHEAD * 60 - ACROSS * 9.4, AHEAD, Y, -ACROSS, 0.62, "blood")
for at, way in ((HULK - 60 * AHEAD, V(-0.3, 1, 0.1)), (HULK - 60 * AHEAD, V(-0.4, -1, -0.2)), (HULK + 46 * AHEAD, V(0.2, 1, -0.4)), (HULK + 46 * AHEAD, V(0.3, -1, -0.3)), (HULK - 66 * AHEAD, V(-1, 0.1, -0.2)), (HULK + 70 * AHEAD, V(0.6, 0.1, -1))):
    end, far = wall(at, way, 400)
    start = at + unit(way) * 11
    lattice(start, end + unit(way) * 8, 3.2, max(4, int(far / 14)), 0.6, up=X)
    n = -unit(way)
    u, w = upright(n)
    box("rust", end + n * 2, u, w, n, (9, 9, 5), 1.4)

parked = []                                                 # where ships stand: nest_shown.h repeats it
DECKS = [(V(66, -58, 24), 0.4, "l"), (V(20, 38, -118), 2.2, "l"), (V(-150, 30, 40), -0.9, "l"), (V(-20, -96, 60), 1.3, "l"), (V(90, 20, -60), 0.0, "h")]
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

heart = V(-190, -60, -110)                                  # the reactor, off some large ship, too bright for this place
tube("steel", heart - 26 * Y, heart + 26 * Y, 15, n=20)
for y in np.arange(-20, 21, 8):
    tube("dark", heart + (y - 1.4) * Y, heart + (y + 1.4) * Y, 17.5, n=20)
    tube("light blue", heart + (y + 2.4) * Y, heart + (y + 3.6) * Y, 15.4, n=20)
for a in range(3):
    end, _ = wall(heart, V(math.cos(2.1 * a + 2.4), 0.25 - 0.3 * a, math.sin(2.1 * a + 2.4)), 400)
    beam(heart, end, 1.5, "rust")
for k in range(4):
    beam(heart + (k * 5 - 8) * Y, HULK - AHEAD * 50 + (k * 2 - 3) * Y, 0.55, "dark")

STORES = V(120, -92, -96)                                   # what they have taken: src/game/nest.h knows the place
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

if "--places" in sys.argv:
    print(", ".join("{%.0f, %.0f, %.0f}" % tuple(p) for p in lamps))
    for at, turn, kind in parked:
        print("{{%.0f, %.1f, %.0f}, %.2ff, %s}," % (*at, turn, "true" if kind == "h" else "false"))
write(sys.argv[1], "nest", {"nest": taken()}, [f"station/textures/{n}" for n in ("plate_color.jpg", "plate_normal.png", "plate_orm.jpg", "hull_color.jpg", "hull_normal.png", "hull_orm.jpg", "hull_light.png")] + PICTURES, "nest ", small=True)
