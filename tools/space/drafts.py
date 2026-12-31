"""Rough shapes for ships, before anybody builds one: the outline and one idea each, nothing else.
  blender --background --factory-startup --python tools/space/drafts.py -- <folder>      writes drafts.gltf, a mesh for each
Philipp, 2026-12-31: "Every ship needs a unique silhouette and memorable features. I don't want them all to be built out of the same crude looking cookie cutter toolbox." So here is no part that two of them share: only mathematics,
a skin through outlines, a blade, a ring. tools/space/outlines.py says whether two of them are too alike. Metres, nose along -z."""
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from shapes import body, box, lathe, loft, mirrored, moved, pipe
from tiled import File, Materials, primitives_of, write

A, B, D, S, G, F = "paint", "orange", "dark", "steel", "glass", "glow"          # two paints, what is dark, bare metal, glass, fire


def outline(a, b, up=1.0, low=1.0, sharp=2.4, n=36, ridge=0.0):
    """A closed line around: a wide, b high above and below (times up, low); sharp: 2 an ellipse, 1.2 with an edge at each side, 4 nearly a box; ridge lifts the middle of the top."""
    out = []
    for t in np.linspace(0, 2 * math.pi, n, endpoint=False):
        c, s = math.cos(t), math.sin(t)
        x, y = a * math.copysign(abs(c) ** (2 / sharp), c), b * math.copysign(abs(s) ** (2 / sharp), s) * (up if s > 0 else low)
        out.append((x, y + ridge * max(s, 0) ** 6))
    return out


def fine(rows, many):
    """Rows of numbers, with smooth ones between them."""
    rows = np.array(rows, float)
    xs = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(rows[:, :3], axis=0), axis=1) + 1e-6)])
    d = np.gradient(rows, xs, axis=0)
    out = []
    for x in np.linspace(0, xs[-1], many):
        i = int(np.clip(np.searchsorted(xs, x) - 1, 0, len(xs) - 2))
        h = xs[i + 1] - xs[i]
        t = (x - xs[i]) / h
        out.append((2 * t ** 3 - 3 * t * t + 1) * rows[i] + (t ** 3 - 2 * t * t + t) * h * d[i] + (-2 * t ** 3 + 3 * t * t) * rows[i + 1] + (t ** 3 - t * t) * h * d[i + 1])
    return out


def skin(rows, stuff=A, sharp=2.4, many=30, ridge=0.0, **kw):
    """Through rows of x, y, z, half width, half height, and how much of that above and below."""
    rings = []
    for x, y, z, a, b, up, low in fine([(*r, 1, 1)[:7] for r in rows], many):
        rings.append([(x + p, y + q, z) for p, q in outline(max(a, 0.01), max(b, 0.01), up, low, sharp, ridge=ridge, **kw)])
    return loft(rings[::-1], stuff)


def blade(rows, stuff=A, many=16, blunt=0.0):
    """A wing: rows of (front point, back point, thickness); its edges are sharp."""
    flat = fine([(*f, *b, t) for f, b, t in rows], many)
    rings = []
    for r in flat:
        f, b, t = Vector(r[:3]), Vector(r[3:6]), r[6]
        i = len(rings)
        near = Vector(flat[min(i + 1, len(flat) - 1)][:3]) - Vector(flat[max(i - 1, 0)][:3])
        n = near.cross(b - f).normalized()
        up = [f.lerp(b, q) + n * t * (math.sin(math.pi * q ** 0.8) ** 0.8 + blunt * (q > 0.99)) for q in np.linspace(0, 1, 9)]
        low = [f.lerp(b, q) - n * t * 0.7 * math.sin(math.pi * q ** 0.8) ** 0.8 for q in np.linspace(1, 0, 9)[1:-1]]
        rings.append(up + low)
    return loft(rings, stuff)


def fire(x, y, z, r, inner=0.0, stuff=F):
    return lathe([(inner, z), (r, z), (r, z - 0.05), (inner, z - 0.05)], 36, (x, y, 0), stuff)


def bell(x, y, z0, z1, r0, r1, stuff=S):
    return lathe([(r0, z0), (r1, z1), (r1 * 0.93, z1), (r0 * 0.88, z0 + 0.1)], 36, (x, y, 0), stuff)


def pair(new):
    return new + [mirrored(t) for t in new]


def sparrow():
    """A seat bolted to an engine that is far too large for it. 17 m."""
    t = [lathe([(1.75, -2.6), (2.35, -3.0), (2.75, -2.2), (2.95, 0.5), (2.75, 4.0), (2.1, 7.2), (1.75, 7.2), (1.75, -2.6)], 48, (0, 0.55, 0), A)]
    t += [lathe([(0, -4.4), (0.45, -3.9), (0.85, -2.6), (1.0, 0), (0.8, 5.5), (0, 5.5)], 32, (0, 0.55, 0), D), fire(0, 0.55, 6.4, 1.7, 0.8), bell(0, 0.55, 7.0, 8.6, 2.05, 1.8)]
    t += [lathe([(2.78, -1.9), (2.98, -1.7), (3.06, -1.0), (2.90, -0.9)], 48, (0, 0.55, 0), B)]
    for a in range(12):                          # blades in its mouth
        t.append(moved(box((0, 1.3, -2.3), (0.10, 1.0, 0.7), S), Matrix.Translation((0, 0.55, 0)) @ Matrix.Rotation(a * math.pi / 6, 4, "Z")))
    # the seat hangs below its lip like a chin
    t += [skin([(0, -1.9, -8.2, 0.25, 0.2), (0, -1.75, -7.0, 0.95, 0.75), (0, -1.6, -5.0, 1.30, 1.15), (0, -1.7, -2.6, 1.30, 1.15), (0, -2.0, 1.5, 0.95, 0.85), (0, -2.0, 4.6, 0.4, 0.4)], A, 2.6)]
    t += [skin([(0, -1.25, -7.1, 0.45, 0.25), (0, -1.0, -5.8, 0.88, 0.78), (0, -0.85, -4.4, 0.95, 0.85), (0, -1.0, -3.0, 0.6, 0.5)], G, 2.3, 16)]
    # three stubs: two down like legs, one up
    t += pair([blade([((2.3, -0.6, -0.4), (2.3, -0.6, 4.6), 0.32), ((4.6, -2.0, 1.4), (4.6, -2.0, 5.2), 0.22), ((6.0, -2.8, 3.0), (6.0, -2.8, 5.8), 0.10)], A), pipe([(6.0, -2.8, -0.6), (6.0, -2.8, 5.9)], 0.24, B, 16)])
    t += [blade([((0, 3.0, 1.2), (0, 3.0, 5.4), 0.22), ((0, 5.0, 3.6), (0, 5.0, 6.4), 0.08)], B)]
    return t


def harrier():
    """A swallow in its dive: wings swept forwards, bent like a W, the seat at the point where they meet. 26 m."""
    t = [skin([(0, 0.4, -7.4, 0.2, 0.2), (0, 0.45, -6.2, 0.95, 0.75), (0, 0.5, -3.0, 1.45, 1.35), (0, 0.3, 2.0, 1.75, 1.35), (0, 0.1, 7.0, 1.3, 0.95), (0, 0.1, 11.6, 0.35, 0.35)], A, 2.0, ridge=0.35)]
    t += [skin([(0, 1.05, -6.3, 0.35, 0.2), (0, 1.35, -4.7, 0.80, 0.65), (0, 1.6, -2.8, 0.80, 0.75), (0, 1.5, 0.4, 0.4, 0.3)], G, 2.2, 16)]
    t += pair([blade([((1.0, 0.1, -1.6), (1.0, 0.1, 8.4), 0.95), ((3.6, 1.9, -1.4), (3.6, 1.9, 6.4), 0.72), ((6.4, 1.2, -4.4), (6.4, 1.2, 2.6), 0.45), ((9.2, -0.8, -8.4), (9.2, -0.8, -2.8), 0.28), ((11.6, -2.6, -13.2), (11.6, -2.6, -8.6), 0.06)], A, 30)])
    t += pair([blade([((8.9, -0.55, -8.1), (8.9, -0.55, -6.4), 0.34), ((11.7, -2.65, -13.4), (11.7, -2.65, -11.6), 0.12)], B)])
    # engines in the knees of the wings
    t += pair([skin([(3.7, 1.7, -3.6, 0.75, 0.55), (3.7, 1.75, 0, 1.15, 0.95), (3.7, 1.6, 5.0, 1.05, 0.85), (3.7, 1.5, 8.6, 0.75, 0.6)], D, 3.2), fire(3.7, 1.5, 8.65, 0.5), box((3.7, 1.72, -3.62), (1.2, 0.8, 0.1), D)])
    # a tail like that bird's: two long points
    t += pair([blade([((0.3, 0.1, 7.0), (0.3, 0.1, 11.2), 0.35), ((1.9, 0.5, 10.6), (1.9, 0.5, 13.0), 0.16), ((3.0, 0.9, 14.4), (3.0, 0.9, 15.0), 0.03)], B, 12)])
    t += [pipe([(0, -1.2, -9.6), (0, -1.2, -1.0)], 0.30, S, 16), skin([(0, -1.0, -5.0, 0.5, 0.4), (0, -1.1, -2, 0.7, 0.6), (0, -0.8, 3, 0.4, 0.4)], D)]
    return t


def skua():
    """A sickle: one curved blade, and he sits at the end of its handle, not in its middle. 17 m."""
    way = [((-1.6, 0.0, 8.6), (0.8, 0.0, 8.2), 0.35), ((-3.4, 0.1, 4.0), (0.4, 0.1, 4.4), 0.62), ((-3.6, 0.25, 0.0), (0.9, 0.2, 1.4), 0.72), ((-1.6, 0.35, -4.4), (2.2, 0.3, -0.6), 0.58), ((2.4, 0.3, -6.8), (3.8, 0.25, -2.6), 0.36), ((6.4, 0.0, -6.6), (6.2, 0.0, -3.8), 0.18), ((9.4, -0.5, -3.6), (9.0, -0.5, -2.9), 0.03)]
    t = [blade([(f, b, h) for f, b, h in way], A, 40)]
    t += [blade([((-1.7, 0.36, -4.6), (-0.6, 0.36, -3.5), 0.62), ((2.4, 0.3, -7.0), (2.8, 0.3, -5.8), 0.38), ((6.4, 0.0, -6.8), (6.35, 0.0, -5.9), 0.2), ((9.5, -0.5, -3.7), (9.3, -0.5, -3.3), 0.03)], S, 30)]
    t += [skin([(-2.2, 0.5, -1.4, 0.3, 0.2), (-2.1, 0.75, 0.0, 0.85, 0.65), (-1.8, 0.8, 2.4, 0.95, 0.75), (-1.2, 0.5, 6.0, 0.7, 0.55), (-0.6, 0.3, 9.4, 0.5, 0.45)], D, 2.2), skin([(-2.2, 0.95, -0.6, 0.3, 0.2), (-2.1, 1.15, 0.7, 0.62, 0.5), (-1.9, 1.1, 2.0, 0.55, 0.4)], G, 2.2, 14)]
    t += [bell(-0.55, 0.3, 8.6, 10.2, 0.55, 0.8), fire(-0.55, 0.3, 9.6, 0.62)]
    # against its turning a small second engine out on the blade, on its own
    t += [skin([(3.3, 0.45, -3.6, 0.3, 0.3), (3.3, 0.45, -2.2, 0.55, 0.5), (3.3, 0.45, 0.2, 0.45, 0.4)], D), fire(3.3, 0.45, 0.25, 0.36)]
    return t


def lancer():
    """Nothing but a lance, and a ring that drives it. 22 m."""
    t = [skin([(0, 0, -13.0, 0.03, 0.03), (0, 0, -8.0, 0.30, 0.34), (0, 0, -2.0, 0.55, 0.62), (0, 0, 3.0, 0.80, 0.95), (0, 0, 7.0, 0.70, 0.75), (0, 0, 9.2, 0.15, 0.15)], A, 1.6)]
    t += [skin([(0, 0.62, 1.0, 0.15, 0.15), (0, 0.85, 2.4, 0.45, 0.42), (0, 0.85, 3.9, 0.45, 0.42), (0, 0.6, 5.6, 0.2, 0.2)], G, 2.0, 14)]
    t += [lathe([(3.1, 3.4), (3.45, 3.0), (3.7, 4.2), (3.55, 6.6), (3.2, 7.4), (2.95, 7.2), (3.0, 4.6)], 60, (0, 0, 0), A), lathe([(3.0, 7.05), (3.45, 7.05), (3.45, 7.0), (3.0, 7.0)], 60, (0, 0, 0), F), lathe([(3.46, 3.05), (3.74, 4.1), (3.80, 4.0), (3.5, 2.8)], 60, (0, 0, 0), B)]
    for a in (90, 210, 330):
        c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
        t += [blade([((0.5 * c, 0.5 * s, 3.4), (0.5 * c, 0.5 * s, 7.0), 0.16), ((3.2 * c, 3.2 * s, 4.2), (3.2 * c, 3.2 * s, 6.4), 0.12)], D, 6)]
    for k in range(4):                           # barbs, all to one side of each other
        a = math.radians(45 + 90 * k)
        t += [blade([((0.25 * math.cos(a), 0.25 * math.sin(a), -9.0), (0.4 * math.cos(a), 0.4 * math.sin(a), -5.6), 0.10), ((1.05 * math.cos(a), 1.05 * math.sin(a), -5.6), (1.1 * math.cos(a), 1.1 * math.sin(a), -5.2), 0.02)], S, 6)]
    return t


def marabou():
    """A vulture that sits: a high back, the head low before it, and wings that hang down like a coat. 33 m."""
    t = [skin([(0, 1.6, -5.2, 0.9, 0.8), (0, 3.4, -1.5, 2.6, 2.6), (0, 4.4, 4.0, 3.4, 3.6), (0, 3.2, 10.5, 2.6, 2.7), (0, 1.4, 16.0, 1.2, 1.0)], A, 2.3, 34)]
    t += [skin([(0, 2.9, -2.6, 1.25, 1.2), (0, 0.6, -6.4, 0.85, 0.85), (0, -1.6, -9.6, 0.85, 0.8), (0, -2.0, -12.0, 1.0, 0.85), (0, -2.5, -14.6, 0.75, 0.55), (0, -3.3, -17.0, 0.08, 0.08)], D, 2.2, 34)]
    t += [skin([(0, -1.25, -10.4, 0.5, 0.3), (0, -1.25, -12.0, 0.9, 0.5), (0, -1.75, -14.0, 0.6, 0.35)], G, 2.2, 14), skin([(0, -2.3, -13.6, 0.80, 0.5), (0, -2.8, -15.6, 0.5, 0.4), (0, -3.7, -18.0, 0.05, 0.05)], B, 2.0, 14)]
    for s in (1, -1):
        w = [((2.2 * s, 5.4, -2.6), (2.0 * s, 5.4, 10.0), 0.8), ((6.2 * s, 4.6, -3.4), (5.4 * s, 4.4, 9.6), 0.75), ((8.6 * s, 1.0, -3.0), (7.6 * s, 0.8, 9.4), 0.6), ((9.0 * s, -3.4, -1.2), (8.0 * s, -3.6, 9.8), 0.4), ((7.8 * s, -7.4, 2.4), (7.2 * s, -7.0, 10.4), 0.08)]
        t += [blade(w, A, 34)]
        for k, z in enumerate((2.6, 5.4, 8.0)):  # feathers of the coat
            t += [blade([((8.75 * s, -2.6, z - 1.2), (8.3 * s, -2.8, z + 1.8), 0.34), ((7.7 * s, -9.0 + 0.5 * k, z + 1.2), (7.5 * s, -8.8 + 0.5 * k, z + 2.6), 0.05)], B if k == 1 else D, 10)]
    for x, y in ((0, 4.4), (1.9, 2.6), (-1.9, 2.6)):
        t += [bell(x, y, 11.6, 15.4, 0.9, 1.25), fire(x, y, 14.6, 1.0)]
    return t


def bulwark():
    """A shield that somebody hides behind. 30 m."""
    t = [body(*dish(6.6, 8.2, 2.8, 0.9), A), lathe([(0, -11.8), (1.1, -11.6), (1.5, -10.9), (1.6, -10.2)], 32, (0, 0.8, 0), S)]
    for a in range(9):
        q = math.radians(40 * a + 20)
        t += [moved(box((0, 0, 0), (0.5, 0.9, 0.5), B, 0.1), Matrix.Translation((6.0 * math.cos(q), 0.8 + 7.5 * math.sin(q), -8.0)) @ Matrix.Rotation(q, 4, "Z"))]
    for x, y in ((3.2, 3.8), (-3.2, 3.8), (3.2, -2.6), (-3.2, -2.6)):       # arms that carry it
        t += [pipe([(x * 0.35, y * 0.25, 2.0), (x * 0.9, y * 0.8, -4.0), (x, y, -9.0)], 0.38, D, 12, 1.0)]
    t += [skin([(0, 0.2, -2.6, 1.0, 1.0), (0, 0.2, 1.0, 2.2, 1.8), (0, 0.1, 7.0, 2.4, 1.9), (0, 0, 13.0, 1.6, 1.3), (0, 0, 16.0, 0.7, 0.6)], D, 4.0)]
    t += [skin([(0, 2.3, -0.8, 0.3, 0.3), (0, 2.7, 1.2, 0.8, 0.8), (0, 2.6, 3.6, 0.7, 0.6), (0, 2.0, 6.0, 0.3, 0.3)], G, 2.2, 14)]
    t += pair([skin([(3.6, -0.2, 3.0, 0.7, 0.7), (3.6, -0.2, 5.5, 1.35, 1.35), (3.6, -0.2, 12.5, 1.25, 1.25), (3.6, -0.2, 16.4, 0.95, 0.95)], A, 3.4), fire(3.6, -0.2, 16.45, 0.75), box((2.4, -0.1, 8.0), (1.4, 0.8, 5.0), D)])
    return t


def dish(a, b, deep, thick):
    """A shield, higher than wide, pointed below, bent back at its rim. Before z = -8."""
    v, f = [], []
    rows, around = 12, 48
    for back in (0, 1):
        for i in range(rows + 1):
            q = i / rows
            for k in range(around):
                w = 2 * math.pi * k / around
                x, y = a * q * math.cos(w) * (1 - 0.28 * max(0, -math.sin(w)) ** 2), b * q * math.sin(w) * (1.18 if math.sin(w) < 0 else 1)
                v.append((x, 0.8 + y, -11.2 + deep * q * q + back * thick * (1 - 0.6 * q ** 6)))
    n = around
    m = (rows + 1) * n
    for i in range(rows):
        for k in range(n):
            p = (i * n + k, i * n + (k + 1) % n, (i + 1) * n + (k + 1) % n, (i + 1) * n + k)
            f += [p, tuple(m + j for j in p[::-1])]
    f += [(rows * n + k, rows * n + (k + 1) % n, m + rows * n + (k + 1) % n, m + rows * n + k) for k in range(n)]
    return v, f


def petrel():
    """Two long hulls like those of a catamaran, and a bridge between them that carries one gun as long as the ship. 150 m."""
    t = pair([skin([(19, -3, -52, 0.5, 2.0), (19, -2.6, -40, 3.2, 5.0), (19, -2, -10, 5.6, 6.6), (19.5, -1.5, 30, 6.4, 7.0), (20, -1, 62, 5.0, 5.4), (20, -1, 72, 4.0, 4.4)], A, 2.6, 34, ridge=1.0), fire(20, -1, 72.2, 3.2, 1.2), blade([((22, 3, 30), (22, 3, 58), 0.9), ((28, 15, 52), (28, 15, 66), 0.2)], B, 10)])
    t += [blade([((-20, 1.5, -4), (-20, 1.5, 34), 2.6), ((0, 7.5, -16), (0, 7.5, 40), 3.6), ((20, 1.5, -4), (20, 1.5, 34), 2.6)], A, 30)]
    t += [pipe([(0, 2.5, -78), (0, 2.5, 30)], 1.5, S, 24), pipe([(0, 2.5, -50), (0, 2.5, 34)], 2.6, D, 24), pipe([(0, 2.5, -79), (0, 2.5, -72)], 2.2, B, 24)]
    t += [skin([(0, 11, -8, 2.0, 1.0), (0, 13, 0, 5.0, 3.2), (0, 14, 10, 5.4, 3.6), (0, 11.5, 26, 3.0, 2.0)], A, 3.0), skin([(0, 13.6, -4.6, 3.0, 0.8), (0, 14.4, 1.0, 5.3, 1.1), (0, 14.6, 5.0, 5.7, 1.0)], G, 3.0, 12), pipe([(0, 17, 12), (0, 26, 14)], 0.35, S, 10)]
    return t


def goshawk():
    """The raiders' large one: a thorn from below and a sail above, thin, tall, and full of spikes. 145 m."""
    t = [skin([(0, -4, -76, 0.2, 0.3), (0, -2, -50, 2.4, 4.0), (0, 0, -10, 6.0, 9.5), (0, 1, 30, 7.4, 12.0), (0, 0, 58, 5.0, 8.0), (0, 0, 70, 3.4, 5.4)], A, 1.7, 40)]
    t += [blade([((0, 8, -18), (0, 8, 52), 2.4), ((0, 24, 6), (0, 24, 56), 1.6), ((0, 44, 36), (0, 44, 66), 0.5), ((0, 54, 56), (0, 54, 72), 0.1)], A, 24)]
    t += [blade([((0, -8, 0), (0, -8, 46), 2.0), ((0, -22, 22), (0, -22, 52), 1.0), ((0, -34, 46), (0, -34, 58), 0.1)], D, 18)]
    for k in range(5):
        z = -44 + 20 * k
        t += pair([blade([((3.0, -1, z), (4.6, -1, z + 14), 1.0), ((11 + 2.0 * k, -6 - k, z + 14), (12 + 2.0 * k, -6 - k, z + 19), 0.12)], B if k % 2 else D, 8)])
    t += [fire(0, 3.0, 70.2, 2.4), fire(0, -2.8, 70.2, 2.0), bell(0, 3.0, 68, 73, 2.6, 3.0), bell(0, -2.8, 68, 73, 2.2, 2.5)]
    t += [skin([(0, 30, 24, 0.8, 0.8), (0, 32, 30, 3.0, 2.0), (0, 32, 42, 3.2, 2.0), (0, 30, 52, 1.4, 1.0)], D, 3.0), skin([(0, 32.4, 26.5, 1.6, 0.4), (0, 32.8, 30, 3.2, 0.7), (0, 32.8, 36, 3.4, 0.6)], G, 3.0, 10)]
    return t


# Its two paints, and that of its glass is the same everywhere.
SHIPS = {"sparrow": (sparrow, (0.42, 0.035, 0.022), (0.66, 0.62, 0.54)), "harrier": (harrier, (0.52, 0.55, 0.60), (0.018, 0.075, 0.33)), "petrel": (petrel, (0.62, 0.59, 0.52), (0.62, 0.20, 0.02)),
         "skua": (skua, (0.075, 0.070, 0.072), (0.55, 0.07, 0.02)), "lancer": (lancer, (0.33, 0.045, 0.03), (0.60, 0.55, 0.45)), "marabou": (marabou, (0.095, 0.085, 0.085), (0.45, 0.05, 0.03)), "bulwark": (bulwark, (0.40, 0.24, 0.06), (0.10, 0.10, 0.11)), "goshawk": (goshawk, (0.17, 0.035, 0.03), (0.50, 0.46, 0.40))}

if __name__ == "__main__":
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o)
    folder, file, out = sys.argv[sys.argv.index("--") + 1], File(), Materials()
    for name, (make, one, two) in SHIPS.items():
        stuffs = {A: ("paint", one, 0, 0.36, None, 1, None), B: ("second", two, 0, 0.4, None, 1, None), D: ("dark", (0.035, 0.036, 0.04), 0, 0.5, None, 1, None), S: ("steel", (0.42, 0.41, 0.40), 1, 0.34, None, 1, None),
                  G: ("glass", (0.010, 0.013, 0.016), 0, 0.07, None, 1, None), F: ("fire", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (0.35, 0.62, 1.0, 12.0) if name in ("sparrow", "harrier", "petrel") else (1.0, 0.30, 0.08, 12.0))}
        for k, w in stuffs.items():
            out.stuff((name, k), (f"{name} {w[0]}", *w[1:]), "hull", "hull")
        file.mesh(name, primitives_of(file, make(), [], {k: out.numbers[(name, k)] for k in stuffs}, stuffs, limit=38))
    write(file, out, folder, "drafts", "drafts.py")
