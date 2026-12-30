"""The workshop of a yard: a closed hall in which one ship stands and is worked on. The ship comes down through the lid in its ceiling; a camera goes round it, close by, so everything here is built for an eye three metres away.

    python3 tools/space/workshop.py assets/models/space

Writes workshop.gltf and workshop.bin, one object `workshop`: x to the right, y up, the ship looks along -z, its middle stands at (0, 3.4, 0). Needs numpy. Its lamps stand once more in src/scenes/space/workshop_shown.cpp.
"""
import math
import sys

import numpy as np

import girders
from girders import *           # noqa: F401,F403

seed(4711)
X, Y, Z = np.eye(3)
V = lambda *p: np.array(p, float)
W, H, L = 17.0, 13.0, 23.0                      # half as wide as it is, its height, half its length

# The pictures of the stations' plates, four times as fine: a plate is three metres wide here, a bolt a finger.
def fine(colour, rough, often=4, lit=False):
    k = 3 if lit else 0
    t = lambda i: {"index": i, "extensions": {"KHR_texture_transform": {"scale": [often, often]}}}
    return {"pbrMetallicRoughness": {"baseColorTexture": t(k), "metallicRoughnessTexture": t(k + 2), "metallicFactor": 1, "roughnessFactor": rough, "baseColorFactor": [*colour, 1]}, "normalTexture": t(k + 1), "occlusionTexture": t(k + 2)}


plain = lambda c, rough, metal=0.0: {"pbrMetallicRoughness": {"baseColorFactor": [*c, 1], "metallicFactor": metal, "roughnessFactor": rough}}
materials.update({
    "wall": fine((0.34, 0.36, 0.39), 0.9), "wall dark": fine((0.13, 0.14, 0.155), 0.8), "floor": fine((0.23, 0.235, 0.25), 0.62, 3), "frame": fine((0.30, 0.31, 0.33), 0.6, 9), "machine": fine((0.62, 0.36, 0.06), 0.75, 7),
    "stripe": plain((0.62, 0.36, 0.03), 0.55), "stripe dark": plain((0.025, 0.025, 0.028), 0.6), "white": plain((0.55, 0.54, 0.51), 0.55), "rubber": plain((0.02, 0.02, 0.022), 0.75), "chrome": plain((0.62, 0.62, 0.64), 0.22, 1.0),
    "copper": plain((0.55, 0.26, 0.13), 0.38, 1.0), "red": plain((0.42, 0.035, 0.02), 0.45), "blue": plain((0.03, 0.11, 0.30), 0.5), "lamp": shine([1, 0.95, 0.86], 9), "lamp cool": shine([0.80, 0.91, 1], 6), "screen": shine([0.16, 0.55, 1], 1.1),
    "screen amber": shine([1, 0.55, 0.14], 1.0), "pane": shine([1, 0.76, 0.48], 0.5), "small red": shine([1, 0.08, 0.03], 5), "small green": shine([0.15, 1, 0.35], 3)})


def wall_plane(at, right, up, out, half, high):
    """One wall between two ribs: two rows of plates, a dark gap with pipes, a rail to hang things on."""
    y = 0.0
    for part, material, deep in ((2.6, "wall dark", 0.0), (0.35, None, -0.35), (3.4, "wall", 0.05), (0.35, None, -0.35), (high - 6.7, "wall", 0.0)):
        c = at + up * (y + part / 2)
        if material:
            n = int(rng.integers(1, 4))
            for k in range(n):
                w = 2 * half / n
                box(material, c + right * (-half + w * (k + 0.5)) + out * (deep + rng.uniform(0, 0.06) - 0.15), right, up, out, (w / 2 - 0.03, part / 2 - 0.03, 0.15), 0.05)
        else:
            box("stripe dark", c + out * deep, right, up, out, (half, part / 2, 0.05))
            for q in (-0.09, 0.06):
                tube(("copper", "chrome", "rubber")[int(rng.integers(3))], c - right * half + up * q + out * -0.12, c + right * half + up * q + out * -0.12, 0.055, n=8)
        y += part


def rib(z, s):
    """What carries the roof."""
    box("frame", V(s * (W - 0.35), H / 2, z), X, Y, Z, (0.35, H / 2, 0.32), 0.08)
    for y in (1.2, 4.4, 7.6):
        box("wall dark", V(s * (W - 0.72), y, z), X, Y, Z, (0.05, 0.5, 0.2), 0.02), box("lamp cool", V(s * (W - 0.78), y, z), X, Y, Z, (0.02, 0.34, 0.035))
    beam(V(s * (W - 0.4), H - 3.2, z), V(s * (W - 4.0), H - 0.4, z), 0.22, "frame")


def cabinet(at, right, out):
    h = rng.uniform(1.9, 2.4)
    box("blue" if rng.random() < 0.3 else "wall dark", at + Y * h / 2 + out * 0.45, right, Y, out, (0.75, h / 2, 0.42), 0.04)
    for q in (-0.36, 0.36):
        box("frame", at + Y * h * 0.52 + right * q + out * 0.88, right, Y, out, (0.33, h * 0.42, 0.012), 0.01), box("chrome", at + Y * h * 0.52 + right * (q - math.copysign(0.24, q)) + out * 0.92, right, Y, out, (0.015, 0.12, 0.02))
    if rng.random() < 0.6:
        box("screen" if rng.random() < 0.6 else "screen amber", at + Y * h * 0.80 + right * 0.36 + out * 0.897, right, Y, out, (0.2, 0.12, 0.006))
    box("small green" if rng.random() < 0.7 else "small red", at + Y * (h - 0.12) + right * -0.6 + out * 0.88, right, Y, out, (0.02, 0.02, 0.01))


def bench(at, right, out, long):
    """A table with what lies on it, and tools on the wall behind."""
    box("frame", at + Y * 0.95 + out * 0.55, right, Y, out, (long, 0.05, 0.5), 0.02)
    for q in np.arange(-long + 0.2, long, 1.4):
        box("frame", at + Y * 0.45 + right * q + out * 0.9, right, Y, out, (0.04, 0.45, 0.04)), box("wall dark", at + Y * 0.45 + right * (q + 0.5) + out * 0.5, right, Y, out, (0.42, 0.32, 0.4), 0.02)
    for _ in range(int(long * 4)):
        p = at + Y * 1.0 + right * rng.uniform(-long + 0.2, long - 0.2) + out * rng.uniform(0.25, 0.9)
        a, kind = rng.uniform(0, 3.14), rng.random()
        r, o = math.cos(a) * right + math.sin(a) * out, -math.sin(a) * right + math.cos(a) * out
        if kind < 0.45:
            box(rng.choice(["red", "blue", "frame", "white", "stripe"]), p + Y * 0.06, r, Y, o, (rng.uniform(0.06, 0.22), 0.06, rng.uniform(0.04, 0.12)), 0.01)
        elif kind < 0.8:
            tube(rng.choice(["chrome", "copper", "rubber"]), p + Y * 0.03, p + Y * 0.03 + r * rng.uniform(0.2, 0.5), 0.028, n=8)
        else:
            tube("frame", p, p + Y * rng.uniform(0.12, 0.26), 0.07, n=14)
    box("wall dark", at + Y * 1.95 + out * 0.06, right, Y, out, (long, 0.62, 0.05), 0.02)
    for q in np.arange(-long + 0.2, long - 0.1, 0.17):
        h = rng.uniform(0.12, 0.42)
        box(rng.choice(["chrome", "chrome", "red", "rubber", "stripe"]), at + Y * (2.35 - h) + right * q + out * 0.14, right, Y, out, (rng.uniform(0.015, 0.05), h, 0.018), 0.005)
    box("lamp", at + Y * 2.75 + out * 0.42, right, Y, out, (long * 0.8, 0.03, 0.07)), box("frame", at + Y * 2.81 + out * 0.42, right, Y, out, (long * 0.84, 0.04, 0.13), 0.02)


def arm(foot, elbow, hand, tip):
    """A robot that holds still: a turning foot, two long members with cylinders, a hand with a tool, cables."""
    tube("frame", foot, foot + Y * 0.35, 0.75, 0.62, n=28), tube("machine", foot + Y * 0.35, foot + Y * 1.05, 0.52, 0.42, n=24)
    shoulder = foot + Y * 1.1
    for a, b, r in ((shoulder, elbow, 0.26), (elbow, hand, 0.19)):
        d = unit(b - a)
        side = unit(np.cross(d, V(0.3, 1, 0.2)))
        over = np.cross(side, d)
        box("machine", (a + b) / 2, d, side, over, (np.linalg.norm(b - a) / 2, r * 0.8, r), 0.07)
        tube("chrome", a + over * r * 1.35, (a + b) / 2 + over * r * 1.35, 0.06, n=10), tube("frame", (a + b) / 2 + over * r * 1.35, b + over * r * 1.2, 0.09, n=10)
        for q in (-0.5, 0.5):
            tube("rubber", a + side * r + over * q * r, b + side * r * 0.9 + over * q * r, 0.035, n=6)
        tube("frame", a - side * r * 1.25, a + side * r * 1.25, r * 1.25, n=24), tube("stripe dark", a - side * r * 1.4, a + side * r * 1.4, r * 0.6, n=16)
    side = unit(np.cross(tip - hand, V(0.2, 1, 0.3)))
    tube("frame", hand - side * 0.2, hand + side * 0.2, 0.22, n=20), tube("machine", hand, hand + (tip - hand) * 0.45, 0.13, 0.11, n=16), tube("chrome", hand + (tip - hand) * 0.45, tip, 0.055, 0.03, n=12)
    box("small green", hand + side * 0.22, unit(tip - hand), side, np.cross(unit(tip - hand), side), (0.04, 0.012, 0.02))


# ---- Floor -------------------------------------------------------------------------------------------------
for i in range(8):
    for k in range(10):
        x, z = -W + (i + 0.5) * 2 * W / 8, -L + (k + 0.5) * 2 * L / 10
        box("floor", V(x, -0.1, z), X, Z, Y, (W / 8 - 0.015, L / 10 - 0.015, 0.1), 0.012)
disc_ = lambda m, r0, r1, y, n=96: [quad(m, V(r0 * math.cos(b), y, r0 * math.sin(b)), V(r0 * math.cos(a), y, r0 * math.sin(a)), V(r1 * math.cos(a), y, r1 * math.sin(a)), V(r1 * math.cos(b), y, r1 * math.sin(b)))
                                    for b, a in ((2 * math.pi * q / n, 2 * math.pi * (q + 1) / n) for q in range(n))]
disc_("wall dark", 0.05, 10.6, 0.02), disc_("chrome", 10.6, 10.72, 0.022), disc_("stripe", 11.2, 11.5, 0.012), disc_("lamp cool", 10.86, 10.92, 0.014)
for q in range(48):                             # hatching round the turntable
    a = 2 * math.pi * q / 48
    d, s = V(math.cos(a), 0, math.sin(a)), V(-math.sin(a), 0, math.cos(a))
    box("stripe dark", d * 11.35 + Y * 0.014, unit(d + s), unit(s - d), -Y, (0.17, 0.09, 0.002))
    if q % 4 == 0:
        tube("frame", d * 10.0 + Y * 0.0, d * 10.0 + Y * 0.05, 0.10, n=12)
for s in (-1, 1):                               # a channel with cables at each side, under a grating, and a way that is painted
    for z in np.arange(-L + 0.4, L, 0.22):
        box("frame", V(s * 13.0, 0.015, z), X, Z, Y, (0.45, 0.02, 0.012))
    box("lamp cool", V(s * 13.0, -0.02, 0), X, Z, Y, (0.05, L - 0.5, 0.01))
    box("stripe", V(s * 12.3, 0.006, 0), X, Z, Y, (0.06, L - 0.4, 0.004)), box("stripe", V(s * 13.7, 0.006, 0), X, Z, Y, (0.06, L - 0.4, 0.004))
text_on("01", V(0, 0.03, 16.4), X, -Z, Y, 0.34, "white", flat=True), text_on("KEEP CLEAR", V(-13.0, 0.03, 12), Z, X, Y, 0.075, "stripe", flat=True)

# ---- What the ship stands on: three clamps on columns that come out of the turntable --------------------------
# Where our fighter is flat below, as high as it is there; the front one ahead of the gun, which comes down as far as z = -6.
for x, z, top in ((0, -7.4, 2.42), (-2.3, 3.2, 2.305), (2.3, 3.2, 2.305)):
    tube("frame", V(x, 0, z), V(x, 0.5, z), 0.55, 0.48, n=28), tube("chrome", V(x, 0.5, z), V(x, top - 0.27, z), 0.17, n=20), box("machine", V(x, top - 0.16, z), X, Y, Z, (0.5, 0.10, 0.36), 0.03), box("rubber", V(x, top - 0.03, z), X, Y, Z, (0.46, 0.035, 0.32), 0.01)
    for a in range(4):
        d = V(math.cos(a * math.pi / 2 + 0.78), 0, math.sin(a * math.pi / 2 + 0.78))
        beam(V(x, 0.1, z) + d * 0.95, V(x, 0.9, z) + d * 0.2, 0.06, "frame")

# ---- Walls ------------------------------------------------------------------------------------------------------
STEP = 2 * L / 8
for s in (-1, 1):
    for k in range(9):
        rib(-L + k * STEP, s)
    for k in range(8):
        z = -L + (k + 0.5) * STEP
        wall_plane(V(s * W, 0, z), Z * s, Y, X * -s, STEP / 2 - 0.3, H)
        at, right, out = V(s * (W - 0.15), 0, z), Z * s, X * -s
        if k in (1, 5) or (k == 3 and s > 0):
            bench(at, right, out, 2.2)
        elif k in (0, 2, 4, 6):
            for q in (-1.65, 0, 1.65):
                if rng.random() < 0.85:
                    cabinet(at + right * q, right, out)
        else:
            for q in range(3):
                for h in range(int(rng.integers(1, 4))):
                    box(rng.choice(["blue", "red", "wall dark", "stripe"]), at + right * (q - 1) * 1.5 + out * 0.75 + Y * (0.42 + 0.84 * h), right, Y, out, (0.66, 0.4, 0.6), 0.04)
# The far end: a room behind glass where somebody watches, over a door for what is brought in.
for s in (-1, 1):
    z, out = s * L, -s * Z
    right = np.cross(Y, out)
    for k in range(4):
        wall_plane(V(0, 0, z) + right * (-W + (k + 0.5) * W / 2), right, Y, out, W / 4 - 0.05, H)
    box("frame", V(0, 3.1, z) + out * 0.2, right, Y, out, (6.6, 3.3, 0.22), 0.08)
    for q in range(-6, 6):
        box("wall" if s < 0 else "wall dark", V(0, 3.0, z) + right * (q + 0.5) * 1.02 + out * 0.34, right, Y, out, (0.49, 2.95, 0.12), 0.04)
    for q in range(-9, 9):
        quad("stripe" if q % 2 else "stripe dark", *(V(0, y, z) + right * (q * 0.7 + lean) + out * 0.475 for y, lean in ((0.12, 0), (0.12, 0.7), (0.62, 1.1), (0.62, 0.4))))
    text_on("KESTREL WORKSHOP" if s < 0 else "NO OPEN FIRE", V(0, 7.15, z) + out * 0.35, right, Y, out, 0.085 if s < 0 else 0.06, "white")
    box("wall dark", V(0, 9.3, z) + out * 0.6, right, Y, out, (7.4, 1.35, 0.6), 0.1)
    for q in range(-5, 5):
        box("pane", V(0, 9.35, z) + right * (q + 0.5) * 1.4 + out * 1.19, right, Y, out, (0.62, 0.85, 0.02)), box("frame", V(0, 9.35, z) + right * q * 1.4 + out * 1.22, right, Y, out, (0.05, 1.0, 0.05))
    for q in (-7.2, 7.2):
        box("small red", V(q, 6.75, z) + out * 0.42, right, Y, out, (0.10, 0.10, 0.08), 0.02)

# ---- Under the roof ------------------------------------------------------------------------------------------------
box("wall dark", V(0, H + 0.2, 0), X, Z, -Y, (W, L, 0.2))
for s in (-1, 1):                               # the lid through which the ship came
    box("wall", V(s * 5.1, H - 0.12, 0), X, Z, -Y, (5.05, 12.0, 0.16), 0.05)
    for k in range(6):
        box("frame", V(s * 5.1, H - 0.34, -10 + 4 * k), X, Z, -Y, (5.0, 0.16, 0.10), 0.03)
    for k in range(17):
        quad("stripe" if k % 2 else "stripe dark", *(V(s * x, H - 0.285, -12 + 1.4 * k + dz) for x, dz in (((0.06, 0), (0.06, 1.4), (0.55, 1.4), (0.55, 0)) if s < 0 else ((0.06, 0), (0.55, 0), (0.55, 1.4), (0.06, 1.4)))))
for s in (-1, 1):                               # two rails with lamps, a crane that runs on them
    box("frame", V(s * 11.6, H - 1.5, 0), X, Y, Z, (0.20, 0.32, L - 0.3), 0.04), box("chrome", V(s * 11.6, H - 1.16, 0), X, Y, Z, (0.08, 0.03, L - 0.4))
    for z in np.arange(-L + 2.5, L - 1, 4.6):
        beam(V(s * 11.6, H - 1.2, z), V(s * 11.6, H, z), 0.10, "frame")
        box("frame", V(s * 9.0, H - 0.75, z), X, Z, -Y, (0.5, 1.75, 0.13), 0.05), box("lamp", V(s * 9.0, H - 0.90, z), X, Z, -Y, (0.34, 1.6, 0.03))
        for q in (-1.4, 1.4):
            beam(V(s * 9.0, H - 0.65, z + q), V(s * 9.0, H, z + q), 0.03, "frame")
    for q in (0, 0.55, 1.0):
        tube(("frame", "copper", "rubber")[int(q * 2)], V(s * (14.3 + q), H - 0.8 - 0.2 * q, -L), V(s * (14.3 + q), H - 0.8 - 0.2 * q, L), 0.30 - 0.18 * q, n=16)
z = -15.5
box("machine", V(0, H - 0.85, z), X, Y, Z, (11.7, 0.34, 0.42), 0.05), box("machine", V(0, H - 0.85, z + 1.3), X, Y, Z, (11.7, 0.34, 0.24), 0.05), box("frame", V(4.2, H - 1.35, z + 0.6), X, Y, Z, (0.9, 0.4, 0.95), 0.06)
tube("chrome", V(4.2, H - 1.7, z + 0.6), V(4.2, H - 4.4, z + 0.6), 0.05, n=8), box("stripe", V(4.2, H - 4.6, z + 0.6), X, Y, Z, (0.22, 0.26, 0.14), 0.05), tube("chrome", V(4.2, H - 4.85, z + 0.6), V(4.2, H - 5.1, z + 0.6), 0.10, 0.03, n=12)
text_on("5 T", V(-5, H - 0.85, z + 1.56), X, Y, Z, 0.07, "stripe dark", flat=True)

# ---- Those who do the work --------------------------------------------------------------------------------------------
for x, z, a in ((-6.5, -13.5, 0.3), (7.6, 14.0, 2.0), (-10.4, 13.2, 1.2)):                                     # carts
    r, o = V(math.cos(a), 0, math.sin(a)), V(-math.sin(a), 0, math.cos(a))
    p = V(x, 0, z)
    box("stripe", p + Y * 0.62, r, Y, o, (1.1, 0.08, 0.6), 0.03)
    for q in (-0.85, 0.85):
        for e in (-0.5, 0.5):
            tube("rubber", p + r * q + o * (e - 0.06) + Y * 0.17, p + r * q + o * (e + 0.06) + Y * 0.17, 0.17, n=16), beam(p + r * q + o * e + Y * 0.2, p + r * q + o * e + Y * 0.6, 0.03, "frame")
    for _ in range(4):
        box(rng.choice(["frame", "blue", "red", "wall dark"]), p + r * rng.uniform(-0.7, 0.7) + o * rng.uniform(-0.25, 0.25) + Y * 0.88, r, Y, o, (0.24, 0.18, 0.2), 0.02)
for s in (-1, 1):                               # hoses from the walls to the ship
    a, b = V(s * (W - 0.4), 1.6, 1.0), V(s * 2.4, 2.4, 4.4)
    way = [a + (b - a) * t - Y * 1.55 * math.sin(math.pi * min(1, 1.25 * t)) for t in np.linspace(0, 1, 22)]
    for p, q in zip(way, way[1:]):
        tube("rubber", np.maximum(p, [-99, 0.08, -99]), np.maximum(q, [-99, 0.08, -99]), 0.075, n=8, caps=False)

hall = taken()
# The robots are things of their own, since they stand elsewhere for a ship that is broader: round a fighter, and round a Harrier, whose wings are where the first ones reach over.
arm(V(-9.0, 0, -4.2), V(-8.1, 5.0, -4.6), V(-6.0, 6.4, -2.6), V(-5.3, 5.8, -2.0)), arm(V(9.0, 0, -4.2), V(8.3, 4.7, -5.2), V(6.4, 6.1, -3.6), V(5.7, 5.5, -3.0))
arm(V(-8.8, 0, 7.2), V(-8.6, 4.4, 5.8), V(-6.6, 4.9, 6.6), V(-5.9, 4.4, 6.9)), arm(V(8.8, 0, 7.2), V(9.4, 4.6, 6.4), V(7.2, 5.4, 6.0), V(6.5, 4.9, 6.1))
arms = taken()
arm(V(-9.8, 0, -8.6), V(-8.8, 6.1, -7.6), V(-6.8, 7.4, -5.4), V(-6.0, 6.7, -4.8)), arm(V(9.8, 0, -8.6), V(9.0, 5.8, -8.2), V(7.0, 6.9, -6.0), V(6.2, 6.2, -5.3))
arm(V(-6.6, 0, 16.6), V(-7.6, 5.0, 16.2), V(-6.8, 6.3, 14.6), V(-6.1, 5.8, 14.1))
arms_wide = taken()

write(sys.argv[1], "workshop", {"workshop": hall, "workshop_arms": arms, "workshop_arms_wide": arms_wide}, [f"station/textures/{n}" for n in ("plate_color.jpg", "plate_normal.png", "plate_orm.jpg", "hull_color.jpg", "hull_normal.png", "hull_orm.jpg", "hull_light.png")], "workshop ", small=True)
