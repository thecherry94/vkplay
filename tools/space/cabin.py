"""Where a pilot sits, seen from outside through real glass: a tub, a seat, somebody in it, a desk with lit screens, and boxes behind him. Around the point where his hips are; he looks to -z. Metres.
Stuffs of its own: `gap` cushions, `blanket` his suit, `helmet`, `visor`, `edge` screens, `heat` amber screens. Frames are `steel`, housings `metal` and `duct`."""
import math

import numpy as np
from mathutils import Matrix, Vector

from shapes import body, box, lathe, loft, moved, pipe

STUFFS = {"gap": ("cushion", (0.028, 0.027, 0.027), 0, 0.85, "sheet", 1.2, None), "blanket": ("flight suit", (0.105, 0.115, 0.095), 0, 0.90, None, 1, None), "helmet": ("helmet", (0.46, 0.46, 0.44), 0, 0.30, None, 1, None),
          "visor": ("visor", (0.020, 0.014, 0.006), 0, 0.06, None, 1, None), "edge": ("cabin screen", (0.004, 0.006, 0.007), 0, 0.2, None, 1, (0.16, 0.62, 0.80, 5.5)), "heat": ("cabin amber", (0.006, 0.004, 0.002), 0, 0.2, None, 1, (1.0, 0.42, 0.08, 6.0))}


def ring(w, h, x=0.0, y=0.0, n=16, k=2.6):
    """A rounded rectangle: half a width, half a height."""
    out = []
    for i in range(n):
        a = 2 * math.pi * (i + 0.5) / n
        c, s = math.cos(a), math.sin(a)
        r = (abs(c) ** k + abs(s) ** k) ** (-1 / k)
        out.append((x + w * r * c, y + h * r * s))
    return out


def along(points, sizes, stuff, n=12, k=2.4):
    """A limb: rounded cross-sections along a line. sizes: (half a width, half a height) at each point."""
    p = [Vector(q) for q in points]
    rings = []
    for i, q in enumerate(p):
        t = ((p[min(i + 1, len(p) - 1)] - p[max(i - 1, 0)])).normalized()
        x = t.cross(Vector((0, 1, 0)) if abs(t.y) < 0.9 else Vector((0, 0, 1))).normalized()
        y = x.cross(t)
        rings.append([tuple(q + x * a + y * b) for a, b in ring(*sizes[i], n=n, k=k)])
    return loft(rings, stuff)


def helmet(at, r=0.150):
    """A shell with a visor in it that is a little farther out."""
    n, m = 28, 20
    v, f, s = [], [], []
    for i in range(m + 1):
        e = math.pi * i / m
        for j in range(n):
            a = 2 * math.pi * j / n
            d = Vector((math.sin(e) * math.sin(a), math.cos(e), math.sin(e) * math.cos(a)))
            shown = d.z < -0.30 and -0.62 < d.y < 0.42 and abs(d.x) < 0.80
            k = r * (1.035 if shown else 1.0)
            v.append((at[0] + k * d.x * 0.92, at[1] + k * d.y * (1.10 if d.y > 0 else 1.0), at[2] + k * d.z * 1.10))
    for i in range(m):
        for j in range(n):
            q = [i * n + j, i * n + (j + 1) % n, (i + 1) * n + (j + 1) % n, (i + 1) * n + j]
            c = sum((Vector(v[x]) - Vector(at) for x in q), Vector()) / 4 / r
            f.append(q), s.append("visor" if c.z < -0.36 and -0.50 < c.y < 0.38 and abs(c.x) < 0.66 else "helmet")
    out = [body(v, f, s)]
    out += [lathe([(0.115, -0.03), (0.128, -0.02), (0.128, 0.02), (0.115, 0.03)], 20, (0, 0, 0), "steel")]
    moved(out[-1], Matrix.Translation(Vector(at) + Vector((0, -r * 0.92, 0.01))) @ Matrix.Rotation(math.pi / 2, 4, "X"))
    for x in (1, -1):
        out.append(moved(lathe([(0, -0.012), (0.045, -0.012), (0.045, 0.012), (0, 0.012)], 16, (0, 0, 0), "duct"), Matrix.Translation(Vector(at) + Vector((x * r * 0.93, 0, 0.02))) @ Matrix.Rotation(math.pi / 2, 4, "Y")))
    return out


def pilot():
    out = [along([(0, 0.02, -0.02), (0, 0.16, 0.03), (0, 0.34, 0.06), (0, 0.48, 0.07), (0, 0.555, 0.06), (0, 0.60, 0.04)], [(0.165, 0.115), (0.150, 0.110), (0.175, 0.125), (0.205, 0.120), (0.170, 0.095), (0.075, 0.075)], "blanket")]
    out += helmet((0, 0.735, 0.015))
    for s in (1, -1):
        out.append(along([(s * 0.195, 0.49, 0.06), (s * 0.255, 0.40, 0.04), (s * 0.275, 0.27, -0.02), (s * 0.265, 0.23, -0.10), (s * 0.255, 0.235, -0.27)], [(0.066, 0.066), (0.062, 0.062), (0.052, 0.052), (0.050, 0.050), (0.038, 0.038)], "blanket"))
        out.append(along([(s * 0.255, 0.235, -0.265), (s * 0.255, 0.240, -0.33), (s * 0.250, 0.235, -0.37)], [(0.043, 0.036), (0.046, 0.040), (0.034, 0.030)], "gap"))
        out.append(along([(s * 0.085, 0.02, -0.04), (s * 0.115, 0.075, -0.25), (s * 0.130, 0.075, -0.45), (s * 0.130, -0.10, -0.57), (s * 0.125, -0.33, -0.66)], [(0.092, 0.085), (0.086, 0.080), (0.068, 0.068), (0.062, 0.062), (0.048, 0.048)], "blanket"))
        out.append(box((s * 0.125, -0.375, -0.72), (0.095, 0.095, 0.27), "gap", 0.02))
        out.append(along([(s * 0.120, 0.555, 0.075), (s * 0.105, 0.51, -0.055), (s * 0.085, 0.34, -0.080), (s * 0.055, 0.14, -0.095)], [(0.022, 0.006)] * 4, "dark", n=8, k=6))      # his belts
    out.append(box((0, 0.13, -0.10), (0.075, 0.075, 0.025), "steel", 0.008))
    out.append(box((0, 0.36, -0.075), (0.16, 0.10, 0.04), "duct", 0.012))
    return out


def seat():
    out = [box((0, -0.10, -0.10), (0.46, 0.12, 0.52), "gap", 0.035), box((0, -0.17, -0.08), (0.54, 0.06, 0.60), "metal", 0.015)]
    tilt = Matrix.Translation((0, 0.32, 0.215)) @ Matrix.Rotation(0.14, 4, "X")
    out += [moved(box((0, 0, 0.0), (0.42, 0.72, 0.10), "gap", 0.035), tilt), moved(box((0, 0.02, 0.08), (0.52, 0.86, 0.07), "metal", 0.02), tilt), moved(box((0, 0.44, -0.015), (0.28, 0.20, 0.11), "gap", 0.035), tilt)]
    for s in (1, -1):
        out += [moved(box((s * 0.235, -0.02, -0.03), (0.07, 0.62, 0.17), "gap", 0.03), tilt), box((s * 0.265, -0.04, -0.10), (0.06, 0.13, 0.50), "gap", 0.025)]
        out += [moved(box((s * 0.18, 0.02, 0.15), (0.05, 1.15, 0.06), "steel", 0.008), tilt)]
    return out


def desk(wide=0.62):
    """Before him: a hood, three screens below it, a stick and a lever, and a desk at each side with rows of keys."""
    out = []
    hood = [[(-wide, 0.34, z), (-wide * 0.72, 0.47, z), (wide * 0.72, 0.47, z), (wide, 0.34, z), (wide, 0.31, z), (wide * 0.70, 0.435, z), (-wide * 0.70, 0.435, z), (-wide, 0.31, z)] for z in (-1.22, -0.80)]
    out.append(loft(hood, "dark"))
    for x, w, stuff, turn in ((0, 0.36, "edge", 0), (0.40, 0.28, "edge", -0.42), (-0.40, 0.28, "heat", 0.42)):
        m = Matrix.Translation((x, 0.27, -0.94 + 0.10 * abs(x))) @ Matrix.Rotation(turn, 4, "Y") @ Matrix.Rotation(-0.30, 4, "X")
        out += [moved(box((0, 0, -0.03), (w + 0.05, 0.25, 0.06), "duct", 0.012), m)]
        rng = np.random.default_rng(int(100 * abs(x)) + 3)
        for r in range(5):                                                   # lines of light, not a lit pane: a screen is mostly dark
            y = 0.085 - 0.040 * r
            l = float(rng.uniform(0.35, 0.95)) * w * 0.86
            out.append(moved(box((-(w * 0.86 - l) / 2, y, 0.004), (l, 0.010 if r else 0.020, 0.004), stuff), m))
        out.append(moved(box((w * 0.25, -0.03, 0.004), (0.07, 0.05, 0.004), stuff), m))
    out += [pipe([(0.255, 0.02, -0.36), (0.255, 0.17, -0.345), (0.250, 0.25, -0.33)], 0.020, "dark", 10), pipe([(-0.255, 0.02, -0.42), (-0.250, 0.23, -0.36)], 0.018, "dark", 10)]
    for s in (1, -1):
        out += [box((s * 0.47, -0.06, -0.38), (0.24, 0.16, 1.10), "metal", 0.02), box((s * 0.47, 0.024, -0.38), (0.21, 0.012, 1.04), "duct", 0.004)]
        rng = np.random.default_rng(11 + s)
        for i in range(8):
            for j in range(4):
                lit = rng.random()
                out.append(box((s * (0.41 + 0.042 * j), 0.034, -0.82 + 0.105 * i), (0.026, 0.014, 0.050), "edge" if lit < 0.12 else "heat" if lit < 0.20 else "dark", 0.003))
    return out


def behind(wide=0.80, high=1.05):
    """The wall behind the seat: boxes, pipes, a bottle, and a few lights."""
    rng = np.random.default_rng(5)
    out = [box((0, high / 2 - 0.35, 0.62), (2 * wide, high, 0.05), "bay", 0.01)]
    for x, y, w, h, d in ((-0.52, 0.42, 0.34, 0.30, 0.16), (-0.50, 0.08, 0.30, 0.26, 0.12), (0.50, 0.45, 0.30, 0.24, 0.13), (0.55, 0.12, 0.26, 0.32, 0.18), (0.0, 0.62, 0.40, 0.10, 0.10)):
        out += [box((x, y, 0.60 - d / 2), (w, h, d), "duct", 0.014), box((x, y + h * 0.28, 0.60 - d - 0.004), (w * 0.7, 0.012, 0.010), "steel"), box((x + w * 0.3, y - h * 0.3, 0.60 - d - 0.004), (0.022, 0.022, 0.012), "heat" if rng.random() < 0.5 else "edge")]
    for i in range(5):
        x = -0.28 + 0.14 * i
        out.append(pipe([(x, -0.3, 0.56), (x, 0.30 + 0.05 * (i % 2), 0.56), (x + 0.06, 0.52, 0.55)], 0.016, "copper" if i % 2 else "dark", 8))
    return out


def cabin(at, wide=0.62, wall=0.80, back=None):
    """back: how far behind him the boxes stand; None: right behind."""
    m = Matrix.Translation(Vector(at))
    boxes = behind(wall) if back is None else []
    return [moved(t, m) for t in [*seat(), *pilot(), *desk(wide), *boxes]]
