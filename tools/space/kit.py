"""Parts that every ship can use: wings, nozzles, thrusters, vents, bays full of pipes, a pilot."""
import math
import random

from mathutils import Matrix, Vector

from shapes import (beam, body, box, cut, joined, laid, lathe, loft, moved, pipe, prism, rectangle, tube)


def blade(stations, substance="paint", section=((0.0, 0.14), (0.035, 0.5), (0.24, 1.0), (0.62, 0.92), (1.0, 0.14)), below=0.85):
    """A wing or a fin. A station is (front edge, rear edge, thickness's direction, half thickness)."""
    rings = []
    for front, rear, up, half in stations:
        f, r, n = Vector(front), Vector(rear), Vector(up).normalized()
        upper = [f.lerp(r, a) + n * half * h for a, h in section]
        lower = [f.lerp(r, a) - n * half * h * below for a, h in section]
        rings.append(upper + lower[::-1])
    return loft(rings, substance)


def nozzle(at, z0, z1, r0, r1, petals=16, bottom=0.55, seed=1):
    """An engine's end, from z0 to z1: overlapping petals outside, a ribbed throat inside, spokes and a glowing bottom. Returns its parts by name."""
    x, y = at
    chance = random.Random(seed)
    out = {"petals": [], "inside": [], "glow": []}
    long = z1 - z0
    for k in range(petals):
        middle, half = 2 * math.pi * k / petals, math.pi / petals
        for under in (True, False):
            a0 = middle + (half if under else 0)
            w0, w1 = (0.42, 0.42) if under else (0.86, 0.78)
            drop_ = 0.035 if under else 0.0
            rings = []
            end = z1 - (0.05 if under else 0.0) - (0 if under else chance.uniform(0, 0.012))
            for t in (0, 0.10, 0.12, 0.55, 0.97, 1.0):
                z = z0 + (end - z0) * t
                r = r0 + (r1 - r0) * (t ** 1.35) - drop_
                thick = 0.045 if t < 0.11 else 0.028 if t < 0.98 else 0.012
                ring = []
                for s in (-1, -0.33, 0.33, 1):
                    a = a0 + half * s * (w0 + (w1 - w0) * t)
                    ring.append((x + r * math.cos(a), y + r * math.sin(a), z))
                for s in (1, -1):
                    a = a0 + half * s * (w0 + (w1 - w0) * t)
                    ring.append((x + (r - thick) * math.cos(a), y + (r - thick) * math.sin(a), z))
                rings.append(ring)
            out["petals"].append(loft(rings, "heat"))
        # a rib on every petal, and the lever that moves it
        r = [r0 + (r1 - r0) * (t ** 1.35) for t in (0.14, 0.5, 0.86)]
        rib = [Vector((x + (q + 0.012) * math.cos(middle), y + (q + 0.012) * math.sin(middle), z0 + long * t)) for q, t in zip(r, (0.14, 0.5, 0.86))]
        way = (math.cos(middle), math.sin(middle), 0)
        out["petals"] += [beam(rib[0], rib[1], way, 0.045, 0.05, "heat"), beam(rib[1], rib[2], way, 0.045, 0.045, "heat")]
        q = Vector((x + (r0 + 0.03) * math.cos(middle), y + (r0 + 0.03) * math.sin(middle), z0 - 0.06))
        out["petals"].append(moved(box((0, 0, 0), (0.06, 0.10, 0.16), "steel", 0.012), Matrix.Translation(q) @ Matrix.Rotation(middle, 4, "Z")))
    deep = z0 + 0.10
    throat = [(r0 - 0.07, z0 - 0.02), (r0 - 0.075, z0 + 0.2), (r1 - 0.05, z1 - 0.10)]
    # the lining: rings, one behind the other, narrower towards the bottom
    lining = [(r0 - 0.03, z0 - 0.05), (r1 - 0.028, z1 - 0.09), (r1 - 0.045, z1 - 0.09)]
    steps = 7
    for k in range(steps):
        t = (k + 1) / steps
        z = z1 - 0.10 - (z1 - 0.10 - deep) * t
        r = (r1 - 0.05) + (bottom + 0.03 - (r1 - 0.05)) * t ** 1.5
        lining += [(r + 0.028, z + 0.055), (r, z + 0.05), (r - 0.004, z)]
    lining += [(bottom + 0.03, deep - 0.05)]
    out["inside"].append(lathe(lining, 48, (x, y, 0), "duct"))
    out["glow"].append(lathe([(0, deep - 0.05), (bottom + 0.035, deep - 0.05), (bottom + 0.035, deep), (0.2, deep + 0.01), (0, deep + 0.01)], 40, (x, y, 0), "glow"))
    # rings and spokes that hold the fire, and a cone in the middle
    for r, w in ((bottom * 0.86, 0.022), (bottom * 0.58, 0.022)):
        out["inside"].append(lathe([(r - w, deep + 0.10), (r, deep + 0.055), (r + w, deep + 0.10), (r + w * 0.6, deep + 0.125), (r - w * 0.6, deep + 0.125)], 40, (x, y, 0), "duct"))
    out["inside"].append(lathe([(0, deep), (0.17, deep), (0.165, deep + 0.10), (0.11, deep + 0.26), (0.05, deep + 0.36), (0, deep + 0.38)], 24, (x, y, 0), "duct"))
    for k in range(8):
        a = 2 * math.pi * (k + 0.5) / 8
        d = Vector((math.cos(a), math.sin(a), 0))
        o = Vector((x, y, deep + 0.09))
        out["inside"].append(beam(o + d * 0.14, o + d * (bottom + 0.02), (0, 0, 1), 0.04, 0.05, "duct"))
    return out


def thruster(radius=0.07, depth=0.12):
    """A small nozzle for turning, z up out of the surface."""
    r = radius
    return lathe([(r * 0.45, -depth), (r * 0.5, -depth * 0.5), (r * 0.92, 0.012), (r * 1.08, 0.012), (r * 1.1, -depth * 0.2), (r * 0.7, -depth * 0.6), (r * 0.7, -depth)], 16, (0, 0, 0), "heat")


def louvres(w, l, many, depth=0.05, substance="dark", lean=0.6):
    """Slats across a pocket of w by l; z = 0 is the skin's height."""
    slats = []
    pitch = l / many
    for k in range(many):
        y = -l / 2 + pitch * (k + 0.5)
        turn = Matrix.Rotation(lean, 3, "X")
        slats.append(box((0, y, -depth * 0.55), (w, pitch * 1.05, 0.012), substance, 0, turn))
    return joined(slats)


def bay(w, l, depth, seed, crowd=1.0, substances=("steel", "metal", "dark", "copper", "blanket")):
    """What lies in an open pocket of w by l: pipes along it, boxes, clamps, a tank. z = 0 is the skin's height."""
    c = random.Random(seed)
    things = []
    floor = -depth
    x = -w / 2 + 0.03
    while x < w / 2 - 0.03:
        kind = c.random()
        if kind < 0.62:
            r = c.choice((0.014, 0.018, 0.026, 0.036))
            if x + 2 * r > w / 2 - 0.01:
                break
            h = floor + r + c.uniform(0.01, 0.05)
            pts = [(x + r, -l / 2 - 0.01, h)]
            if c.random() < 0.7 * crowd and l > 0.6:                # a pipe that steps aside or dives
                at = c.uniform(-0.3, 0.3) * l
                to = c.uniform(-1, 1) * 0.05
                pts += [(x + r, at, h), (x + r + to, at + 0.10, h + abs(to) * 0.8), (x + r + to, l / 2 + 0.01, h + abs(to) * 0.8)]
            else:
                pts += [(x + r, l / 2 + 0.01, h)]
            things.append(pipe(pts, r, c.choice(("steel", "steel", "copper", "dark", "blanket")), 8))
            x += 2 * r + c.uniform(0.006, 0.022)
        else:
            wide = min(c.uniform(0.08, 0.16), w / 2 - x - 0.01)
            if wide < 0.05:
                break
            y = -l / 2 + 0.03
            while y < l / 2 - 0.08:
                long = min(c.uniform(0.10, 0.36), l / 2 - y - 0.02)
                tall = c.uniform(0.35, 0.8) * depth
                if long < 0.05:
                    break
                if c.random() < 0.78 * crowd:
                    kind2 = c.random()
                    m = (x + wide / 2, y + long / 2, floor + tall / 2)
                    if kind2 < 0.3 and long > 0.15:
                        r = min(wide / 2, tall / 2)
                        things.append(moved(tube(r, long, 14, (0, 0, -long / 2), c.choice(substances), r * 0.3), Matrix.Translation((m[0], m[1], floor + r)) @ Matrix.Rotation(math.pi / 2, 4, "X")))
                        for s in (-0.3, 0.3):
                            things.append(box((m[0], m[1] + s * long, floor + r), (2 * r + 0.012, 0.018, 2 * r + 0.012), "dark"))
                    else:
                        things.append(box(m, (wide, long, tall), c.choice(substances), 0.012))
                        if kind2 > 0.55:
                            for k in range(c.randint(2, 4)):
                                things.append(box((m[0], y + long * (k + 0.8) / 5, floor + tall + 0.006), (wide * 0.7, 0.014, 0.016), "dark"))
                        elif kind2 > 0.42:
                            things.append(tube(wide * 0.26, 0.022, 12, (m[0], m[1], floor + tall - 0.002), "steel", 0.004))
                y += long + c.uniform(0.015, 0.05)
            x += wide + c.uniform(0.01, 0.03)
    # clamps across everything
    for k in range(max(1, int(l / 0.7))):
        y = -l / 2 + l * (k + 0.5) / max(1, int(l / 0.7)) + c.uniform(-0.06, 0.06)
        things.append(box((0, y, floor + 0.075), (w + 0.01, 0.028, 0.018), "dark", 0.004))
    return joined(things)


def pocket(w, l, depth, corner=0.03, substance="bay"):
    """The tool that cuts a pocket; z = 0 is the skin's height."""
    return prism(rectangle(w, l, corner), -depth, 0.12, substance)


def antenna(high=0.32, chord=0.22):
    """A blade that listens."""
    return loft([[(s * 0.012 * k, y, z) for s, y in ((0, -c / 2), (1, -c * 0.15), (1, c * 0.2), (0, c / 2), (-1, c * 0.2), (-1, -c * 0.15))]
                 for k, c, z, in ((1.6, chord, -0.02), (1, chord * 0.55, high))], "dark")


def grip(length=0.22, high=0.045):
    return pipe([(0, -length / 2, -0.02), (0, -length / 2, high), (0, length / 2, high), (0, length / 2, -0.02)], 0.009, "steel", 6, 0.02)


def lamp(w=0.05, l=0.16, high=0.022):
    """A small light in a rim: two bodies."""
    return joined([box((0, 0, 0), (w + 0.03, l + 0.03, high), "dark", 0.006), box((0, 0, high * 0.6), (w, l, high * 0.6), "light", 0.004)])


def ball(middle, radii, substance, sides=20, rings=12, low=-1.0, high=1.0):
    """An ellipsoid, or its part between two heights (-1 to 1)."""
    from math import asin, cos, pi, sin
    a0, a1 = asin(low), asin(high)
    rows = []
    for k in range(rings + 1):
        a = a0 + (a1 - a0) * k / rings
        r = max(cos(a), 0.004)
        rows.append([(middle[0] + radii[0] * r * cos(2 * pi * i / sides), middle[1] + radii[1] * sin(a), middle[2] + radii[2] * r * sin(2 * pi * i / sides)) for i in range(sides)])
    return loft(rows, substance)


def pilot(at, scale=1.0):
    """Somebody in a suit and a helmet, seated, looking along -z. `at`: the hip."""
    p = []
    p.append(loft([[(w * math.cos(a), y, z + d * math.sin(a)) for a in [2 * math.pi * i / 14 for i in range(14)]]
                   for y, z, w, d in ((-0.05, 0, 0.17, 0.13), (0.12, 0.02, 0.165, 0.12), (0.30, 0.04, 0.20, 0.135), (0.44, 0.05, 0.21, 0.12), (0.52, 0.05, 0.13, 0.09), (0.58, 0.04, 0.08, 0.08))], "seat"))
    for s in (-1, 1):
        p.append(ball((s * 0.215, 0.44, 0.05), (0.075, 0.075, 0.075), "seat", 12, 8))
        p.append(pipe([(s * 0.22, 0.44, 0.05), (s * 0.27, 0.20, -0.02), (s * 0.24, 0.16, -0.30)], 0.052, "seat", 10, 0.06))
        p.append(ball((s * 0.24, 0.165, -0.33), (0.042, 0.04, 0.055), "dark", 10, 6))
        p.append(pipe([(s * 0.09, -0.02, 0.0), (s * 0.12, 0.05, -0.42), (s * 0.11, -0.34, -0.55)], 0.075, "seat", 10, 0.08))
        p.append(beam((s * 0.09, 0.52, -0.05), (s * 0.05, 0.1, -0.125), (0, 0.1, -1), 0.045, 0.02, "dark"))
    p.append(box((0, 0.27, -0.12), (0.20, 0.13, 0.07), "dark", 0.02))
    p.append(lathe([(0.0, -0.04), (0.12, -0.04), (0.125, 0.0), (0.10, 0.03), (0, 0.03)], 18, substance="steel"))
    moved(p[-1], Matrix.Translation((0, 0.575, 0.035)) @ Matrix.Rotation(math.pi / 2, 4, "X"))
    p.append(ball((0, 0.725, 0.02), (0.135, 0.155, 0.16), "helmet", 24, 16))
    p.append(ball((0, 0.735, -0.022), (0.122, 0.105, 0.135), "visor", 24, 12))
    p.append(box((0, 0.875, 0.03), (0.05, 0.02, 0.2), "helmet", 0.008))
    for s in (-1, 1):
        p.append(moved(tube(0.05, 0.03, 14, (0, 0, 0), "dark", 0.008), Matrix.Translation((s * 0.12, 0.70, 0.04)) @ Matrix.Rotation(s * math.pi / 2, 4, "Y")))
    p.append(pipe([(0.07, 0.62, -0.10), (0.14, 0.50, -0.16), (0.20, 0.30, -0.10), (0.22, 0.0, 0.02)], 0.018, "rubber", 8, 0.05))
    m = Matrix.Translation(at) @ Matrix.Scale(scale, 4)
    return [moved(t, m) for t in p]
