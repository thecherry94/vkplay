"""The heaviest fighter one can own: a crescent of smooth armour, 21 m wide, and through the middle of it a gun of 26 m.
  blender --background --factory-startup --python tools/space/gyrfalcon.py -- assets/models/space
Philipp, 2026-12-31, about the first one, which was made of the same parts as all others: "All ships no matter the size look kinda similar to each other. I don't like that." So nothing here comes out of the kit of the corvettes: no hull
with eight corners, no plates in frames, no round nozzles, no pointed nose. Its armour are smooth shells that overlap like those of a crab's leg, each laid over the next one farther out; the engines are two flat slits.
writes gyrfalcon.gltf and .bin: `gyrfalcon`, `gyrfalcon_dead` without fire in its engines, and what moves: the barrel, which slides out of its jacket; at the end of each horn a beak of two halves that opens for a laser; two shields that shut
before the bow and a hood that slides over the window (key B). Where they go stands once more in src/scenes/space/mounts.cpp.
Metres, nose along -z, the middle at the origin. Muzzles, when they are out: (0, 0, -14.4) and (+-6.7, -0.3, -10.2); engines at (+-5.3, 0, 9.4), slits of 3.6 by 1.1.
"""
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from shapes import body, box, lathe, loft, mirrored, moved, pipe
from tiled import File, Materials, primitives_of, write

SHELL, BAND, BELLY, DARK, STEEL, MACHINE, FIRE, LAMP, RED, GLASS = "paint", "orange", "metal", "dark", "steel", "duct", "glow", "light", "red", "glass"
STUFF = {                                       # name, colour, metal, roughness, picture, metres of it, light
    SHELL: ("shell", (0.050, 0.098, 0.088), 0, 0.72, "sheet", 6.5, None),
    BAND: ("shell band", (0.58, 0.55, 0.48), 0, 0.72, "sheet", 6.5, None),
    BELLY: ("belly", (0.050, 0.053, 0.058), 0, 0.9, "sheet", 3.2, None),
    DARK: ("composite", (0.022, 0.023, 0.026), 0, 0.72, None, 1, None),
    STEEL: ("gun steel", (0.40, 0.385, 0.37), 1, 0.62, "sheet", 2.6, None),
    MACHINE: ("machinery", (0.20, 0.20, 0.205), 1, 1.0, "machinery", 3.4, None),
    FIRE: ("fire", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (0.35, 0.62, 1.0, 26.0)),
    LAMP: ("lamp", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (1.0, 0.86, 0.66, 14.0)),
    RED: ("red lamp", (0.02, 0.0, 0.0), 0, 0.5, None, 1, (1.0, 0.07, 0.03, 14.0)),
    GLASS: ("canopy", (0.010, 0.013, 0.016), 0, 0.07, None, 1, None),
}


# ---------------------------------------------------------------- the crescent

def bend(p, t):
    (a, b, c, d), u = p, 1 - t
    return u ** 3 * np.array(a) + 3 * u * u * t * np.array(b) + 3 * u * t * t * np.array(c) + t ** 3 * np.array(d)


# The line through the middle of the shell, from the middle of the stern to the end of the right horn: x, z.
WAY = [((0, 5.2), (4.4, 5.2), (8.2, 3.9), (8.2, -0.4)), ((8.2, -0.4), (8.2, -3.2), (6.95, -4.6), (6.7, -7.0))]
_fine = np.array([bend(WAY[int(k)], t) for k, t in ((min(1, u // 1), u - min(1, u // 1)) for u in np.linspace(0, 2, 801))])
_long = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(_fine, axis=0), axis=1))])
_long /= _long[-1]
AT = [0.0, 0.18, 0.40, 0.60, 0.80, 1.0]         # shares of that line, and there: half as thick across, half as high, and how far below the middle
ACROSS, HIGH, LOW = [4.1, 3.9, 3.0, 2.35, 1.65, 1.15], [2.15, 2.0, 1.55, 1.30, 1.10, 0.95], [0.0, -0.02, -0.16, -0.34, -0.36, -0.30]


def smooth(x, xs, ys):
    """Through the points without corners."""
    d = np.gradient(ys, xs)
    i = int(np.clip(np.searchsorted(xs, x) - 1, 0, len(xs) - 2))
    h = xs[i + 1] - xs[i]
    t = (x - xs[i]) / h
    return (2 * t ** 3 - 3 * t * t + 1) * ys[i] + (t ** 3 - 2 * t * t + t) * h * d[i] + (-2 * t ** 3 + 3 * t * t) * ys[i + 1] + (t ** 3 - t * t) * h * d[i + 1]


def shell_at(s, v, off=0.0):
    """A place on it. s: -1 to 1 along the line, below 0 left; v: degrees around it, 0 outwards, 90 up, 180 inwards, 270 down; off: metres above."""
    q, side = abs(s), 1 if s >= 0 else -1
    x, z = (np.interp(q, _long, _fine[:, k]) for k in (0, 1))
    e = 0.004
    x0, x1 = np.interp([max(q - e, 0), min(q + e, 1)], _long, _fine[:, 0])
    z0, z1 = np.interp([max(q - e, 0), min(q + e, 1)], _long, _fine[:, 1])
    t = np.array([x1 - x0, z1 - z0]) / math.hypot(x1 - x0, z1 - z0)
    if q < e:
        t = np.array([1.0, 0.0])
    out = np.array([-t[1], t[0]])
    a, b, y = (smooth(q, AT, k) for k in (ACROSS, HIGH, LOW))
    c, w = math.cos(math.radians(v)), math.sin(math.radians(v))
    # Blunt on its inner side, where the machinery lies; outwards it gets thin and ends in an edge.
    if c < 0:
        r, h = -(a + off) * abs(c) ** 0.8, (b + off) * math.copysign(abs(w) ** 0.8, w)
    else:
        r, h = (1.22 * a + off) * c, b * math.copysign(abs(w) ** 1.75, w) + off * w
    return np.array([side * (x + out[0] * r), y + h, z + out[1] * r])


def swept(s, v, off=0.0):
    """The same, but whoever goes along v goes a little forwards at the edge: so the ends of the shells are swept like feathers."""
    q = abs(s)
    return shell_at(math.copysign(min(q + 0.050 * math.cos(math.radians(v)) * min(1, q / 0.15) * max(0.0, 1 - q ** 5), 1.0), s) if q > 0 else 0.0, v, off)


def plate(at, us, vs, thick, stuff, lift=lambda u: 0.0, edge=0.05):
    """A closed shell over the surface at(u, v, off), its rim rounded a little. lift(share of u): how high it lies."""
    u0, u1, v0, v1 = us[0], us[-1], vs[0], vs[-1]
    many, wide = len(us), len(vs)
    top, low = [], []
    for i, u in enumerate(us):
        for j, v in enumerate(vs):
            h = lift((u - u0) / (u1 - u0))
            rim = i in (0, many - 1) or j in (0, wide - 1)
            top.append(at(u, v, h + thick - (edge if rim else 0)))
            low.append(at(u, v, h))
    n = len(top)
    f = []
    for i in range(many - 1):
        for j in range(wide - 1):
            a, b, c, d = i * wide + j, i * wide + j + 1, (i + 1) * wide + j + 1, (i + 1) * wide + j
            f += [(a, b, c, d), (n + d, n + c, n + b, n + a)]
    ring = [j for j in range(wide)] + [i * wide + wide - 1 for i in range(1, many)] + [(many - 1) * wide + j for j in range(wide - 2, -1, -1)] + [i * wide for i in range(many - 2, 0, -1)]
    f += [(p, q, n + q, n + p) for p, q in zip(ring, ring[1:] + ring[:1])]
    return body(top + low, f, stuff)


def rimmed(a, b, many, by):
    """Steps from a to b, and one more close to each end, where the rim bends down."""
    s = 1 if b > a else -1
    return [a, a + s * by, *np.linspace(a + s * by, b - s * by, many)[1:-1], b - s * by, b]


def egg(middle, half):
    """An egg that lies along z: u -1 (front) to 1, v degrees around it."""
    def at(u, v, off=0.0):
        r = math.sqrt(max(0.0, 1 - u * u)) if abs(u) < 1 else 0.0
        r = r ** 0.85
        c, w = math.cos(math.radians(v)), math.sin(math.radians(v))
        return np.array([middle[0] + (half[0] + off) * r * c, middle[1] + (half[1] + off) * r * w, middle[2] + (half[2] + off) * u])
    return at


def slab(w, h, n=5, square=0.35):
    """The outline of a slit: w and h are half of its size; its corners are round."""
    r = min(w, h) * (1 - square)
    return [(sx * (w - r) + r * math.cos(a), sy * (h - r) + r * math.sin(a)) for sx, sy, a0 in ((1, 1, 0), (-1, 1, 90), (-1, -1, 180), (1, -1, 270)) for a in np.radians(np.linspace(a0, a0 + 90, n))]


def on(s, v, off):
    """There, with its own z away from the shell and its x along it."""
    p, q, a = Vector(shell_at(s, v, off)), Vector(shell_at(s, v, off + 0.5)), Vector(shell_at(s + 0.004, v, off))
    z = (q - p).normalized()
    x = (a - p).normalized()
    y = z.cross(x).normalized()
    m = Matrix((y.cross(z), y, z)).transposed().to_4x4()
    m.translation = p
    return m


def bolts(both, s, vs, off):
    both([moved(lathe([(0, 0.022), (0.030, 0.022), (0.038, 0.0)], 8, (0, 0, 0), STEEL), on(s + 0.050 * math.cos(math.radians(v)) * max(0.0, 1 - s ** 5), v, off)) for v in vs if abs(v) > 12])


def hatch(both, s, v, ds, dv, stuff):
    lies = 0.235 if s > LAMES[0] else 0.30
    both([plate(shell_at, rimmed(s - ds - 0.0025, s + ds + 0.0025, 6, 0.001), rimmed(v - dv - 0.9, v + dv + 0.9, 8, 0.4), 0.010, DARK, lambda q: lies, 0.008), plate(shell_at, rimmed(s - ds, s + ds, 6, 0.0015), rimmed(v - dv, v + dv, 8, 0.6), 0.030, stuff, lambda q: lies, 0.018)])
    both([moved(box((0, 0, 0), (0.20, 0.07, 0.03), STEEL, 0.01), on(s, v + k * (dv - 2.5), lies + 0.035)) for k in (-1, 1)])


SEAT = egg((-2.35, 1.35, 2.1), (1.30, 1.25, 3.3))
LAMES = [0.150, 0.335, 0.515, 0.690, 0.855, 0.995]


def gyrfalcon():
    things = []
    add = things.extend

    def both(new):
        add(new), add([mirrored(t) for t in new])

    # What lies below the shells: one dark body.
    s_all = np.linspace(-1, 1, 81)
    around = np.arange(0, 360, 12)
    add([loft([[shell_at(s, v, -0.17) for v in around] for s in s_all], DARK)])

    # The shells of the back: each lies over the next one farther out, so their ends make steps that one sees from far away.
    over = lambda q: 0.02 + 0.15 * q
    for v0, v1 in ((-34, -5), (5, 58), (59.0, 156)):
        add([plate(swept, rimmed(-LAMES[0], LAMES[0], 21, 0.004), rimmed(v0, v1, 15, 1.2), 0.13, SHELL, lambda q: 0.17)])
    bolts(both, LAMES[0] - 0.010, range(-26, 150, 9), 0.30)
    # Hatches that lie in the shells, each with a dark line around it and two latches; grilles; steps for whoever climbs to the seat.
    for s, v, ds, dv, stuff in ((0.24, 96, 0.030, 9, SHELL), (0.42, 60, 0.040, 11, SHELL), (0.42, 134, 0.028, 8, BELLY), (0.60, 96, 0.034, 13, SHELL), (0.77, 60, 0.026, 14, BAND), (0.60, 34, 0.036, 9, BELLY), (0.27, 34, 0.036, 9, BELLY)):
        hatch(both, s, v, ds, dv, stuff)
    for s in (0.455, 0.470, 0.485):
        both([plate(shell_at, rimmed(s, s + 0.0055, 3, 0.001), rimmed(76, 104, 9, 1), 0.012, DARK, lambda q: 0.245)])
    for i, (a, b) in enumerate(zip(LAMES, LAMES[1:])):
        end = b + (0.012 if i < 4 else 0)
        both([plate(swept, rimmed(a - 0.008, end - 0.004, 9, 0.004), [-6, -4.5, 0, 4.5, 6], 0.10, BAND if i in (1, 3) else STEEL, lambda q: 0.05)])          # the edge itself: bare metal
        for v0, v1 in ((-36, -6.5), (6.5, 52), (53, 112), (113.2, 158 - 3 * i)):
            both([plate(swept, rimmed(a - 0.012, end, 11, 0.004), rimmed(v0, v1, 11, 1.2), 0.12, BAND if i == 3 else SHELL, over)])
        bolts(both, end - 0.011, range(-28, 156 - 3 * i, 11), 0.29)
    # The belly: flat dark plates, three at each side.
    for a, b in ((0.0, 0.30), (0.31, 0.62), (0.63, 0.99)):
        both([plate(shell_at, rimmed(max(a, 0.045), b, 10, 0.004), rimmed(-42, -148, 13, 1.6), 0.10, BELLY, lambda q: -0.02)])
    # Along the inner side nothing is covered: there lies what the shells protect.
    for v, r, stuff in ((172, 0.10, STEEL), (184, 0.07, DARK), (196, 0.13, STEEL)):
        both([pipe([Vector(shell_at(s, v, 0.03)) for s in np.linspace(0.30, 0.985, 26)], r, stuff, 8)])
    for s in np.linspace(0.34, 0.95, 9):
        p, q = Vector(shell_at(s, 186, -0.05)), Vector(shell_at(s + 0.01, 186, -0.05))
        both([moved(box((0, 0, 0), (0.62, 0.74, 0.34), MACHINE, 0.05), Matrix.Translation(p) @ (q - p).to_track_quat("X", "Y").to_matrix().to_4x4())])

    # ---- The gun. Its breech looks out of the stern, its jacket out of the bow, between them it goes through everything.
    add([lathe([(0, 11.3), (0.55, 11.3), (0.80, 11.05), (0.80, 10.5), (1.22, 10.35), (1.32, 10.1), (1.32, 8.6), (1.12, 8.4), (1.12, 6)], 40, (0, 0, 0), STEEL)])
    add([lathe([(1.36, 9.9), (1.44, 9.8), (1.44, 9.45), (1.36, 9.35)], 40, (0, 0, 0), BAND), lathe([(0.82, 10.95), (0.90, 10.9), (0.90, 10.62), (0.82, 10.55)], 40, (0, 0, 0), DARK)])
    for a in range(6):
        t = math.pi * (a + 0.5) / 3
        add([moved(box((0, 1.02, 10.75), (0.34, 0.34, 0.42), DARK, 0.05), Matrix.Rotation(t, 4, "Z"))])
    # The jacket: rings with slits between them, through which one sees the barrel
    add([lathe([(1.30, 2.4), (1.38, 1.0), (1.30, 0.2), (1.06, -0.1), (1.06, -0.5)], 40, (0, 0, 0), BELLY)])
    add([lathe([(0.74, 0), (0.74, -5.2)], 32, (0, 0, 0), DARK)])
    for k in range(6):
        z = -0.55 - 0.78 * k
        add([lathe([(0.76, z), (1.00, z - 0.05), (1.00, z - 0.50), (0.76, z - 0.55)], 40, (0, 0, 0), STEEL)])
    add([lathe([(0.78, -5.1), (1.10, -5.16), (1.14, -5.3), (1.14, -5.75), (1.02, -5.9), (0.70, -5.9), (0.70, -5.1)], 40, (0, 0, 0), BAND)])
    for a in (45, 135, 225, 315):               # four rods hold them
        x, y = 1.06 * math.cos(math.radians(a)), 1.06 * math.sin(math.radians(a))
        add([pipe([(x, y, 0.4), (x, y, -5.5)], 0.095, DARK, 10)])
    # two cylinders above it take the push
    both([pipe([(0.62, 1.22, 2.6), (0.62, 1.22, -1.9)], 0.30, SHELL, 20), pipe([(0.62, 1.22, -1.9), (0.62, 1.22, -4.9)], 0.15, STEEL, 16), lathe([(0.32, -1.75), (0.37, -1.8), (0.37, -2.05), (0.16, -2.1)], 20, (0.62, 1.22, 0), STEEL)])
    add([moved(box((0, 0, 0), (1.9, 0.62, 0.42), STEEL, 0.08), Matrix.Translation((0, 1.12, -5.0)))])
    # and two webs carry it, from below the bow
    both([loft([[(x, y, z) for z, y in ((2.2, -1.5), (2.2, 0.5), (-1.0, 0.25), (-3.6, -0.55), (-3.6, -0.85))] for x in (0.80, 0.98)], BELLY)])

    # ---- The engines: two flat slits in the stern, with vanes in them.
    x0 = 5.3
    rings = [(2.6, 1.6, 1.30), (4.4, 2.35, 1.72), (6.2, 2.45, 1.45), (7.7, 2.28, 1.06), (8.75, 2.06, 0.76)]
    new = [loft([[(x0 + x, y, z) for x, y in slab(w, h, 9, 0.02)] for z, w, h in rings], SHELL, caps=False), loft([[(x0 + x, y, z) for x, y in slab(w, h)] for z, w, h in ((8.2, 1.96, 0.68), (9.35, 1.90, 0.62))], BELLY, caps=False)]
    new += [loft([[(x0 + x, y, z) for x, y in slab(w, h, 9, 0.02)] for z, w, h in ((8.70, 2.09, 0.79), (8.86, 2.07, 0.77), (8.90, 1.95, 0.67))], BAND, caps=False)]
    new += [loft([[(x0 + x, y, z) for x, y in slab(w, h)][::-1] for z, w, h in ((7.3, 1.62, 0.44), (8.6, 1.70, 0.50), (9.35, 1.80, 0.54))], DARK, caps=False)]
    outer, inner = slab(1.90, 0.62), slab(1.80, 0.54)
    n = len(outer)
    new += [body([(x0 + x, y, 9.35) for x, y in outer] + [(x0 + x, y, 9.35) for x, y in inner] + [(x0 + x, y, 9.40) for x, y in slab(1.85, 0.58)], [(i, (i + 1) % n, 2 * n + (i + 1) % n, 2 * n + i) for i in range(n)] + [(2 * n + i, 2 * n + (i + 1) % n, n + (i + 1) % n, n + i) for i in range(n)], STEEL, outward=False)]
    new += [box((x0, 0, 7.42), (3.3, 0.92, 0.10), FIRE)]
    for k in range(9):
        new += [box((x0 - 1.44 + 0.36 * k, 0, 8.0), (0.05, 0.96, 0.95), STEEL)]
    new += [box((x0, 0, 8.05), (3.35, 0.05, 0.8), STEEL)]
    for up in (1, -1):                          # two lips that lie over it, in five leaves
        for k in range(5):
            x = x0 - 1.44 + 0.72 * k
            new += [loft([[(x + sx * 0.335, up * (y + sy), z) for sx, sy in ((-1, 0), (1, 0), (1, 0.07), (-1, 0.07))][::up] for z, y in ((8.6, 0.66), (9.4, 0.60), (9.95, 0.47))], STEEL if up > 0 else BELLY)]
    both(new)

    # ---- Where he sits: an egg at the left side of the back; at the right lies the drum that feeds the gun.
    add([loft([[SEAT(u, v, -0.05) for v in range(0, 360, 12)] for u in np.linspace(-0.995, 0.995, 24)], DARK)])
    add([plate(SEAT, rimmed(-0.93, 0.16, 15, 0.02), rimmed(16, 164, 21, 2), 0.05, GLASS)])
    add([plate(SEAT, rimmed(0.20, 0.97, 13, 0.02), rimmed(-20, 200, 21, 2), 0.10, SHELL)])
    add([plate(SEAT, rimmed(-0.985, 0.17, 15, 0.015), rimmed(-60, 12, 9, 2), 0.10, SHELL), plate(SEAT, rimmed(-0.985, 0.17, 15, 0.015), rimmed(240, 168, 9, 2), 0.10, SHELL)])
    add([plate(SEAT, rimmed(-0.90, 0.22, 13, 0.02), rimmed(84, 96, 5, 1), 0.13, SHELL)])
    for x0, x1 in ((112, 160), (68, 20)):        # brows: he looks angry
        add([plate(lambda u, v, off=0.0, a=x0, b=x1: SEAT(u + 0.42 * (v - a) / (b - a), v, off), rimmed(-0.46, -0.02, 9, 0.02), rimmed(x0, x1, 9, 2), 0.17, SHELL)])
    for u in (-0.72,):
        add([pipe([Vector(SEAT(u, v, 0.05)) for v in range(14, 168, 11)], 0.045, DARK, 8)])
    drum = Matrix.Translation((2.45, 1.45, 3.3))
    new = [lathe([(0, 2.0), (0.95, 2.0), (1.12, 1.85), (1.12, -1.75), (0.98, -1.9), (0.40, -1.9), (0.34, -2.0), (0, -2.0)], 40, (0, 0, 0), BELLY)]
    new += [lathe([(1.12, z + 0.09), (1.19, z + 0.05), (1.19, z - 0.05), (1.12, z - 0.09)], 40, (0, 0, 0), STEEL) for z in (-1.4, -0.5, 0.4, 1.3)]
    new += [moved(lathe([(0, -1.98), (0.15, -1.98), (0.17, -1.9)], 14, (0, 0, 0), STEEL), Matrix.Rotation(math.pi * a / 3, 4, "Z") @ Matrix.Translation((0.67, 0, 0))) for a in range(6)]
    add([moved(t, drum) for t in new])
    # a belt of links from the drum into the gun
    way = [bend(((2.2, 2.5), (1.5, 3.3), (0.6, 2.9), (0.35, 1.5)), t) for t in np.linspace(0, 1, 12)]
    for (x, y), (x1, y1) in zip(way, way[1:]):
        turn = math.atan2(y1 - y, x1 - x)
        add([moved(box((0, 0, 0), (0.30, 0.17, 0.95), STEEL, 0.03), Matrix.Translation(((x + x1) / 2, (y + y1) / 2, 3.1)) @ Matrix.Rotation(turn, 4, "Z"))])

    # ---- The end of each horn, below a beak: a wall, and the rail on which a laser slides.
    x, y = 6.7, -0.30
    new = [loft([[(x + a, y + b, z) for a, b in [(r * 1.15 * math.cos(t), r * 0.95 * math.sin(t)) for t in np.radians(range(0, 360, 12))]] for z, r in ((-6.6, 1.0), (-7.05, 0.98), (-7.12, 0.90))], DARK)]
    new += [box((x, y - 0.55, -7.7), (0.5, 0.14, 1.5), STEEL, 0.03), box((x + 0.62, y, -7.15), (0.10, 0.9, 0.12), LAMP, 0.02), box((x - 0.62, y, -7.15), (0.10, 0.9, 0.12), LAMP, 0.02)]
    # Below it four missiles in a case that is half in the belly.
    case = Matrix.Translation((7.35, -1.72, -1.0))
    new += [moved(loft([[(a, b, z) for a, b in slab(w, h)] for z, w, h in ((-2.3, 0.62, 0.42), (-2.0, 0.78, 0.52), (2.2, 0.78, 0.52), (3.2, 0.45, 0.25))], BELLY), case)]
    for a in (0.37, -0.37):
        for b in (0.23, -0.23):
            new += [moved(lathe([(0, -2.33), (0.16, -2.33), (0.18, -2.28)], 18, (a, b, 0), STEEL), case)]
    # Lamps: one at the widest place, one thin line in the bow of each horn.
    p = shell_at(0.62, 0, 0.16)
    new += [box(tuple(p), (0.10, 0.16, 0.7), RED, 0.03)]
    both(new)
    # Small thrusters in the shells
    for s in (0.24, 0.60):
        for v in (62, 74):
            p, q = Vector(shell_at(s, v, 0.27)), Vector(shell_at(s, v, 1.0))
            both([moved(lathe([(0.05, 0), (0.13, 0), (0.13, 0.10), (0.09, 0.12), (0.05, 0.04)], 14, (0, 0, 0), STEEL), Matrix.Translation(p) @ (q - p).to_track_quat("Z", "Y").to_matrix().to_4x4())])
    return things


def barrel():
    """The bore is the axis; it lies there as deep as it goes in, with its middle where the jacket ends. The muzzle is 6.4 m ahead of that."""
    out = [lathe([(0.66, 3.4), (0.66, -1.2), (0.60, -1.35), (0.60, -3.2), (0.55, -3.3), (0.55, -4.7)], 36, (0, 0, 0), STEEL)]
    # the brake: three swept plates across the bore, as on a field gun
    out += [lathe([(0.55, -4.2), (0.70, -4.35), (0.70, -6.3), (0.62, -6.4), (0.34, -6.4), (0.32, -4.0)], 36, (0, 0, 0), STEEL), lathe([(0, -3.9), (0.33, -3.9)], 24, (0, 0, 0), DARK)]
    for k, w in ((0, 1.30), (1, 1.22), (2, 1.10)):
        z = -4.65 - 0.62 * k
        for s in (1, -1):
            out += [loft([[(s * x, y, z + dz + e) for y, e in ((-h, 0), (h, 0), (h, -0.20), (-h, -0.20))][::s] for x, h, dz in ((0.55, 0.60, 0.0), (w * 0.8, 0.56, 0.22), (w, 0.40, 0.36))], STEEL)]
    out += [lathe([(0.63, -1.8), (0.70, -1.85), (0.70, -2.15), (0.63, -2.2)], 36, (0, 0, 0), DARK)]
    return out


def beak(up):
    """Half of the end of a horn, a smooth point. Its hinge is the middle of the mesh: at the wall, above for the upper half and below for the lower one. up: 1 or -1."""
    a, b, long_ = 1.18, 0.98, 3.7 if up > 0 else 3.25
    hook = 0.52 if up > 0 else 0.26                          # both bend down, the upper one farther

    def at(u, v, off=0.0):
        r = max(0.0, 1 - u ** 1.55) ** 0.80
        c, w = math.cos(math.radians(v)), math.sin(math.radians(v))
        return np.array([(a + off) * r * c, (b + off) * r * w - up * b - hook * u ** 2.2, -(long_ + off) * u])
    vs = rimmed(2, 178, 19, 2) if up > 0 else rimmed(-178, -2, 19, 2)
    out = [plate(at, [0, 0.012, *np.linspace(0.08, 0.92, 14), 0.965, 0.992], vs, 0.10, SHELL if up > 0 else BELLY, lambda q: -0.05, 0.04)]
    out += [moved(lathe([(0, -0.35), (0.11, -0.35), (0.11, 0.35), (0, 0.35)], 14, (0, 0, 0), BAND if up > 0 else BAND), Matrix.Translation((0, -0.02 * up, 0.02)) @ Matrix.Rotation(math.pi / 2, 4, "Y"))]
    return out


def shield(x):
    """What shuts before the bow: a curved plate as high as a man is tall and twice as wide, that hangs on the horn. x: 1 right, -1 left; its hinge is the middle of the mesh, and it reaches inwards from there."""
    long_ = 4.25

    def at(u, v, off=0.0):                      # u 0 hinge to 1 at the gun, v -1 to 1 from below
        h = 0.85 + 0.75 * math.sin(math.pi * min(u * 0.62, 0.5))
        return np.array([-x * long_ * u, h * v, -0.75 * math.sin(math.pi * (0.08 + 0.72 * u)) * (1 - 0.18 * v * v) - off])
    out = [plate(at, rimmed(0.0, 1.0, 15, 0.012), rimmed(-1, 1, 11, 0.03), 0.20, SHELL, lambda q: 0.0, 0.07)]
    band = lambda u, v, off=0.0: at(u, v, off + 0.17)
    out += [plate(band, rimmed(0.70, 0.80, 4, 0.004), rimmed(-0.93, 0.93, 11, 0.03), 0.05, BAND, lambda q: 0.0, 0.02)]
    for v in (-0.55, 0.55):
        out += [pipe([Vector(at(u, v, -0.10)) for u in np.linspace(0.02, 0.95, 9)], 0.09, DARK, 8)]
    out += [moved(lathe([(0, -0.8), (0.15, -0.8), (0.15, 0.8), (0, 0.8)], 16, (0, 0, 0), DARK), Matrix.Rotation(math.pi / 2, 4, "X"))]
    return out


def hood():
    """Over the window: it lies behind it, and slides ahead."""
    m = egg((-2.35, 1.35, 3.6), (1.42, 1.38, 3.4))
    return [plate(m, rimmed(-0.42, 0.50, 11, 0.02), rimmed(4, 176, 21, 2), 0.09, SHELL), plate(m, rimmed(-0.44, -0.36, 4, 0.01), rimmed(4, 176, 21, 2), 0.13, DARK)]


def moving():
    yield "gyrfalcon_barrel", barrel()
    yield "gyrfalcon_beak_top", beak(1)
    yield "gyrfalcon_beak_low", beak(-1)
    yield "gyrfalcon_shield_right", shield(1)
    yield "gyrfalcon_shield_left", shield(-1)
    yield "gyrfalcon_hood", hood()


def finish(folder):
    file, out = File(), Materials()
    for k, what in STUFF.items():
        out.stuff(k, (f"gyrfalcon {what[0]}", *what[1:]), "hull", "hull")
    out.stuff("dead", ("dead fire", (0.03, 0.028, 0.026), 0, 0.9, None, 1, None), "hull", "hull")
    for name, things in (("gyrfalcon", gyrfalcon()), *moving()):
        all_ = primitives_of(file, things, [], out.numbers, STUFF, limit=34)
        file.mesh(name, all_)
        if name == "gyrfalcon":
            file.mesh("gyrfalcon_dead", [{**p, "material": out.numbers["dead"]} if p["material"] == out.numbers[FIRE] else p for p in all_])
    write(file, out, folder, "gyrfalcon", "gyrfalcon.py")


if __name__ == "__main__":
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o)
    finish(sys.argv[sys.argv.index("--") + 1])
