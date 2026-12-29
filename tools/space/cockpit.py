"""The cockpit as the pilot sees it, built around his eyes, in the frame of the fighter it belongs to.
  blender --background --factory-startup --python tools/space/cockpit.py -- assets/models/space
writes cockpit.gltf and cockpit.bin: `cockpit`, `cockpit_stick`, `cockpit_throttle` (both around the joint they turn on), and `fighter_open`, the fighter's own hull without its canopy and
whoever sits in it, so that one sees one's own wings. The pictures come from paint_cockpit.py. Nothing is baked: the materials repeat, and what is dark in a corner the light finds out itself.

The screens are only dark glass here. What is on them is drawn by src/scenes/space/cockpit.cpp, which has the same places: SCREENS.
"""
import json
import math
import os
import random
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cockpit_words as words
from shapes import NUMBER, SUBSTANCES, beam, body, box, joined, lathe, loft, mirrored, moved, pipe, prism, rectangle, tube
from yard import corner_normals, triangles_of
from wrecks import read

EYES = Vector((0, 1.13, -3.92))                             # kEyes in steering.h

# Our own names for the substances that shapes.py knows.
SHELL, PANEL, FRAME, PAD, CLOTH, STEEL, ORANGE, SCREEN, MIRROR, GLOW, AMBER = "paint", "metal", "dark", "rubber", "seat", "steel", "orange", "glass", "visor", "glow", "light"
# substance: name, colour, metal, rough (factors on the pictures), picture, metres that it repeats after, emission
STUFF = {
    SHELL: ("cockpit shell", (0.050, 0.055, 0.062), 0, 1.0, "paint", 0.42, None),
    PANEL: ("cockpit panel", (0.150, 0.160, 0.172), 0, 0.9, "paint", 0.36, None),
    FRAME: ("cockpit frame", (0.022, 0.024, 0.028), 0, 0.85, "paint", 0.50, None),
    PAD: ("cockpit pad", (0.030, 0.029, 0.029), 0, 1.0, "grain", 0.16, None),
    CLOTH: ("cockpit cloth", (0.090, 0.082, 0.062), 0, 1.0, "weave", 0.10, None),
    STEEL: ("cockpit steel", (0.56, 0.55, 0.53), 1, 1.0, "brushed", 0.20, None),
    ORANGE: ("cockpit orange", (0.62, 0.17, 0.018), 0, 0.85, "paint", 0.30, None),
    SCREEN: ("cockpit screen", (0.004, 0.005, 0.006), 0, 0.07, None, 1, None),
    MIRROR: ("cockpit mirror", (0.90, 0.91, 0.92), 1, 0.0, None, 1, None),
    GLOW: ("cockpit glow", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (0.30, 0.68, 1.0, 1.6)),
    AMBER: ("cockpit amber", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (1.0, 0.48, 0.10, 1.2)),
}
PLATES = "cockpit plates"

THINGS, SIGNS = [], []                                      # bodies; (four corners, name of the plate)


def add(*things):
    for t in things:
        THINGS.extend(t if isinstance(t, (list, tuple)) else [t])


def both(build):
    for s in (1, -1):
        build(s)


def frame(origin, right, up):
    """x to the right, y up, z towards whoever looks."""
    r, u = Vector(right).normalized(), Vector(up)
    n = r.cross(u).normalized()
    u = n.cross(r)
    m = Matrix((r, u, n)).transposed().to_4x4()
    m.translation = Vector(origin)
    return m


def put(m, *things):
    add(*[moved(t, m) for t in things])


def sign(m, name, x, y, wide, high, lift=0.0008):
    SIGNS.append(([m @ Vector((x + a * wide / 2, y + b * high / 2, lift)) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))], name))


def screw(m, x, y, z=0.0, r=0.0035):
    put(m, moved(tube(r, 0.0022, 8, (0, 0, 0), STEEL, 0.0008), Matrix.Translation((x, y, z))), moved(box((0, 0, 0.0021), (r * 1.3, r * 0.3, 0.0008), FRAME), Matrix.Translation((x, y, z)) @ Matrix.Rotation(x * 91 + y * 57, 4, "Z")))


def plate(m, wide, high, stuff=PANEL, thick=0.006, corner=0.008, screws=True):
    """A sheet on a surface, with a screw in each corner. Its top is at z = thick."""
    put(m, prism(rectangle(wide, high, corner), 0, thick, stuff, 0.0014))
    if screws:
        for a in (-1, 1):
            for b in (-1, 1):
                screw(m, a * (wide / 2 - 0.009), b * (high / 2 - 0.009), thick)


# ---------------------------------------------------------------- what one can press and turn

def toggle(m, x, y, up=True, guard=None):
    put(m, moved(lathe([(0, 0), (0.0062, 0), (0.0062, 0.0030), (0.0042, 0.0034), (0.0040, 0.0060), (0, 0.0060)], 10, (0, 0, 0), STEEL), Matrix.Translation((x, y, 0))),
        moved(lathe([(0, 0), (0.0016, 0), (0.0026, 0.017), (0.0020, 0.0185), (0, 0.0190)], 10, (0, 0, 0), STEEL), Matrix.Translation((x, y, 0.004)) @ Matrix.Rotation(-0.42 if up else 0.42, 4, "X")))
    if guard:
        for s in (-1, 1):
            put(m, box((x + s * 0.0095, y, 0.009), (0.0016, 0.026, 0.018), guard, 0.0006))
        put(m, moved(box((0, 0, 0), (0.0206, 0.0016, 0.026), guard, 0.0006), Matrix.Translation((x, y + 0.013, 0.022)) @ Matrix.Rotation(0.35, 4, "X")))


def button(m, x, y, stuff=PAD, wide=0.014, high=0.011):
    put(m, box((x, y, 0.0015), (wide + 0.004, high + 0.004, 0.003), FRAME, 0.0008), box((x, y, 0.0048), (wide, high, 0.0050), stuff, 0.0014))


def knob(m, x, y, r=0.011, turn=0.4, stuff=PAD):
    profile = [(0, 0), (r * 1.18, 0), (r * 1.18, 0.0024), (r, 0.0036), (r * 0.94, 0.0150), (r * 0.82, 0.0168), (0, 0.0168)]
    put(m, moved(lathe(profile, 20, (0, 0, 0), stuff), Matrix.Translation((x, y, 0))))
    for k in range(10):
        a = turn + 2 * math.pi * k / 10
        put(m, moved(box((r * 0.98, 0, 0.0092), (0.0022, 0.0026, 0.0108), stuff, 0.0006), Matrix.Translation((x, y, 0)) @ Matrix.Rotation(a, 4, "Z")))
    put(m, moved(box((r * 0.45, 0, 0.0172), (r * 0.78, 0.0014, 0.0010), PANEL), Matrix.Translation((x, y, 0)) @ Matrix.Rotation(turn, 4, "Z")))


def lamp(m, x, y, stuff):
    put(m, moved(lathe([(0, 0), (0.0046, 0), (0.0046, 0.0024), (0.0034, 0.0030), (0, 0.0030)], 10, (0, 0, 0), STEEL), Matrix.Translation((x, y, 0))), moved(lathe([(0, 0), (0.0030, 0), (0.0026, 0.0018), (0, 0.0026)], 8, (0, 0, 0), stuff), Matrix.Translation((x, y, 0.0028))))


def module(m, wide, high, kind, seed, names):
    """One of the boxes that a console is put together from. names: what is written on it, used up from the front."""
    c = random.Random(seed)
    plate(m, wide, high, PANEL if kind != "blank" else SHELL)
    t = m @ Matrix.Translation((0, 0, 0.006))
    name = lambda: names.pop(0) if names else c.choice(words.PLATES)
    if kind == "toggles":
        many = max(2, int((wide - 0.03) / 0.032))
        rows = max(1, int((high - 0.02) / 0.052))
        for j in range(rows):
            for i in range(many):
                x, y = (i - (many - 1) / 2) * 0.032, (j - (rows - 1) / 2) * 0.052 - 0.006
                toggle(t, x, y, c.random() < 0.7, ORANGE if c.random() < 0.13 else None)
                sign(t, name(), x, y + 0.026, 0.028, 0.0115)
    elif kind == "buttons":
        many, rows = max(2, int((wide - 0.022) / 0.024)), max(1, int((high - 0.022) / 0.021))
        for j in range(rows):
            for i in range(many):
                button(t, (i - (many - 1) / 2) * 0.024, (j - (rows - 1) / 2) * 0.021, c.choices((PAD, SHELL, AMBER, GLOW, ORANGE), (9, 5, 1.0, 1.2, 0.5))[0], 0.018, 0.014)
    elif kind == "knobs":
        many = max(1, int((wide - 0.01) / 0.050))
        for i in range(many):
            x = (i - (many - 1) / 2) * 0.050
            sign(t, "dial", x, 0.002, 0.050, 0.034 * 0.92), knob(t, x, 0.001, 0.0105, c.uniform(-0.6, 3.6)), sign(t, name(), x, -0.024, 0.032, 0.0110)
    elif kind == "lamps":
        many = max(2, int((wide - 0.02) / 0.040))
        for i in range(many):
            for j in range(max(1, int((high - 0.016) / 0.022))):
                x, y = (i - (many - 1) / 2) * 0.040, (j - (int((high - 0.016) / 0.022) - 1) / 2) * 0.022
                lamp(t, x - 0.013, y, c.choice((AMBER, GLOW, GLOW, FRAME))), sign(t, name(), x + 0.0075, y, 0.025, 0.0105)
    elif kind == "vent":
        for i in range(int((high - 0.02) / 0.0085)):
            put(t, moved(box((0, 0, 0), (wide - 0.03, 0.0052, 0.0016), FRAME), Matrix.Translation((0, -high / 2 + 0.014 + 0.0085 * i, 0.0016)) @ Matrix.Rotation(0.5, 4, "X")))
    elif kind == "blank":
        sign(t, name(), 0, 0, min(wide * 0.55, 0.05), 0.016)


def bezel(m, wide, high, rim=0.013, deep=0.012, keys=0):
    """A screen: dark glass behind a frame, with keys along its lower edge."""
    ring = lambda w, h, z, c: [(a, b, z) for a, b in rectangle(w, h, c)]
    o, i = (wide + 2 * rim, high + 2 * rim), (wide, high)
    n = 8
    rings = [ring(o[0], o[1], 0, 0.012), ring(o[0], o[1], deep - 0.003, 0.012), ring(o[0] - 0.006, o[1] - 0.006, deep, 0.010), ring(i[0] + 0.004, i[1] + 0.004, deep, 0.005), ring(i[0], i[1], deep - 0.004, 0.004), ring(i[0], i[1], 0, 0.004)]
    v = [p for r in rings for p in r]
    f = [(k * n + a, k * n + (a + 1) % n, ((k + 1) % 6) * n + (a + 1) % n, ((k + 1) % 6) * n + a) for k in range(6) for a in range(n)]
    put(m, body(v, f, FRAME), box((0, 0, 0.0022), (wide + 0.002, high + 0.002, 0.0044), SCREEN))
    for k in range(keys):
        x = (k - (keys - 1) / 2) * wide / keys
        put(m, box((x, -high / 2 - rim * 0.5, deep + 0.0008), (0.017, 0.0062, 0.0034), PAD, 0.0010))
    for a in (-1, 1):
        for b in (-1, 1):
            screw(m, a * (o[0] / 2 - 0.0055), b * (o[1] / 2 - 0.0055), deep, 0.0026)


# ---------------------------------------------------------------- the screens: the same numbers stand in src/scenes/space/cockpit.cpp

def towards_eyes(at, tilt=1.0):
    """A frame at that place whose z looks at the eyes, upright."""
    n = (EYES - Vector(at)).normalized()
    n = Vector((n.x * tilt, n.y, n.z)).normalized()
    right = Vector((0, 1, 0)).cross(n).normalized()
    return frame(at, right, n.cross(right))


SCREENS = {                                                 # middle, wide, high; each looks at the eyes
    "middle": ((0, 0.765, -4.700), 0.330, 0.190),
    "left": ((-0.345, 0.780, -4.640), 0.245, 0.190),
    "right": ((0.345, 0.780, -4.640), 0.245, 0.190),
    "side_left": ((-0.545, 0.700, -4.180), 0.150, 0.115),
    "side_right": ((0.545, 0.700, -4.180), 0.150, 0.115),
}


def sill(z):
    """Half the width and the height of the edge on which the canopy closes."""
    keys = ((-6.05, 0.26, 0.60), (-5.4, 0.54, 0.70), (-4.75, 0.70, 0.83), (-4.0, 0.735, 0.88), (-3.10, 0.72, 0.92))
    z = min(max(z, keys[0][0]), keys[-1][0])
    for a, b in zip(keys, keys[1:]):
        if z <= b[0]:
            t = (z - a[0]) / (b[0] - a[0])
            return a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t


def rounded_line(points, by=0.3):
    """Corners cut twice, so that a line of few points looks bent."""
    p = [Vector(q) for q in points]
    for _ in range(2):
        out = [p[0]]
        for a, b in zip(p, p[1:]):
            out += [a.lerp(b, by), a.lerp(b, 1 - by)]
        p = [out[0]] + out[2:-2] + [p[-1]] if len(p) > 3 else out[1:] and [p[0]] + out[2:-1] + [p[-1]]
    return p


def sweep(points, section, stuff, out=lambda p: p - Vector((0, 0.95, p.z)), caps=True):
    """A section (outwards, along) drawn along a line; outwards is away from the middle of the cockpit."""
    rings = []
    for i, p in enumerate(points):
        d = (points[min(i + 1, len(points) - 1)] - points[max(i - 1, 0)]).normalized()
        n = out(p)
        n = (n - d * n.dot(d)).normalized()
        b = d.cross(n)
        rings.append([p + n * a + b * c for a, c in section])
    return loft(rings, stuff, caps)


def chamfered(w, h, c):
    """A section, w outwards, h along."""
    return [(b, a) for a, b in rectangle(h, w, c)]


# ---------------------------------------------------------------- the canopy's frame

ARCH = [(0.700, 0.80, -4.775), (0.690, 1.02, -4.745), (0.640, 1.26, -4.700), (0.520, 1.475, -4.655), (0.300, 1.590, -4.625), (0, 1.615, -4.615)]


def arch_line(points, grow=0.0, dz=0.0):
    half = rounded_line(points)
    line = half + [Vector((-p.x, p.y, p.z)) for p in half[-2::-1]]
    return [Vector((p.x * (1 + grow), 0.95 + (p.y - 0.95) * (1 + grow), p.z + dz)) for p in line]


def canopy():
    front = arch_line(ARCH)
    add(sweep(front, chamfered(0.046, 0.092, 0.012), FRAME), sweep(arch_line(ARCH, -0.052, 0.012), chamfered(0.016, 0.056, 0.006), PAD), sweep(arch_line(ARCH, 0.004, 0.0535), chamfered(0.024, 0.016, 0.004), SHELL),
        sweep(arch_line(ARCH, 0.03, -0.05), chamfered(0.020, 0.018, 0.004), PAD))
    rear_points = [(x * 1.02, y - 0.01, z + 1.46) for x, y, z in ARCH]
    add(sweep(arch_line(rear_points), chamfered(0.060, 0.120, 0.014), FRAME), sweep(arch_line(rear_points, -0.06, 0), chamfered(0.020, 0.070, 0.006), SHELL))
    # a strip of light along the inner side of the front arch, from knee to shoulder
    both(lambda s: add(sweep([Vector((s * p.x, p.y, p.z)) for p in arch_line(ARCH, -0.045, 0.047)[2:6]], chamfered(0.005, 0.005, 0.0012), GLOW)))
    # rails: at the shoulder, along the roof, and the sill all around
    def side(s):
        shoulder = [Vector((s * 0.655, 1.265, -4.70)), Vector((s * 0.672, 1.285, -4.0)), Vector((s * 0.655, 1.275, -3.24))]
        add(sweep(shoulder, chamfered(0.036, 0.046, 0.010), FRAME), sweep([p - Vector((s * 0.022, 0, 0)) for p in shoulder], chamfered(0.010, 0.026, 0.004), PAD))
        roof = [Vector((s * 0.285, 1.600, -4.63)), Vector((s * 0.290, 1.625, -4.0)), Vector((s * 0.285, 1.600, -3.20))]
        add(sweep(roof, chamfered(0.030, 0.040, 0.008), FRAME))
        edge = [Vector((s * w, h, z)) for z in (-6.0, -5.7, -5.4, -5.05, -4.75, -4.4, -4.0, -3.6, -3.15) for w, h in [sill(z)]]
        add(sweep(edge, chamfered(0.062, 0.050, 0.014), FRAME, lambda p: Vector((s, 0.25, 0))), sweep([p + Vector((-s * 0.034, 0.012, 0)) for p in edge[4:]], chamfered(0.026, 0.036, 0.009), PAD, lambda p: Vector((s, 0.25, 0))))
        for z in (-4.42, -3.95, -3.50):                     # hooks that hold the canopy down
            w, h = sill(z)
            add(box((s * (w - 0.050), h + 0.030, z), (0.030, 0.030, 0.052), STEEL, 0.006), box((s * (w - 0.066), h + 0.046, z), (0.014, 0.026, 0.026), SHELL, 0.004), box((s * (w - 0.050), h + 0.052, z + 0.004), (0.018, 0.014, 0.080), ORANGE if z == -3.95 else SHELL, 0.004))
        # a handle to climb in by
        a, b = Vector((s * 0.648, 1.045, -4.700)), Vector((s * 0.612, 1.245, -4.662))
        out = Vector((-s * 0.052, 0, 0.030))
        add(pipe([a, a + out, b + out, b], 0.0095, PAD, 10, 0.022), *[moved(tube(0.017, 0.010, 12, (0, 0, 0), STEEL, 0.002), Matrix.Translation(p) @ out.to_track_quat("Z", "Y").to_matrix().to_4x4()) for p in (a, b)])
        # cables along the arch, held by clips
        for k in range(3):
            line = [Vector((s * p.x, p.y, p.z)) for p in arch_line(ARCH, 0.004 - 0.012 * k, 0.068 + 0.004 * k)]
            add(pipe([line[i] for i in (0, 2, 4, 6, 8, 10)], 0.0042 if k else 0.0060, (FRAME, PAD, ORANGE)[k], 7, 0.05))
        for i in (2, 5, 8):
            p = arch_line(ARCH, -0.002, 0.070)[i]
            n = Vector((p.x, p.y - 0.95, 0)).normalized()
            add(moved(box((0, 0, 0), (0.052, 0.014, 0.022), STEEL, 0.003), frame((s * p.x, p.y, p.z), (s * n.x, n.y, 0), (-s * n.y, n.x, 0))))
        # a mirror: whoever sits here cannot turn his ship to look behind it
        at = Vector((s * 0.500, 1.425, -4.590))
        n = ((EYES - at).normalized() + Vector((s * 0.16, 0.045, 1)).normalized()).normalized()
        right = Vector((0, 1, 0)).cross(n).normalized()
        m = frame(at, right, n.cross(right))
        put(m, prism(rectangle(0.146, 0.062, 0.016), -0.014, 0.0, FRAME, 0.003), prism(rectangle(0.134, 0.050, 0.012), -0.002, 0.0012, MIRROR))
        add(pipe([m @ Vector((0, 0.01, -0.012)), m @ Vector((s * 0.02, 0.034, -0.030)), Vector((s * 0.525, 1.475, -4.645))], 0.0070, STEEL, 8, 0.012))
        for k, n_ in enumerate(("NO HANDHOLD", "RESCUE") if s > 0 else ("CANOPY", "CHECK SEALS")):
            p, q = arch_line(ARCH, -0.066, 0.012)[4 + k], arch_line(ARCH, -0.066, 0.012)[5 + k]
            u = Vector((s * (q.x - p.x), q.y - p.y, q.z - p.z)).normalized()
            m = frame(Vector((s * p.x, p.y, p.z)), Vector((0, 0, 1)) if s > 0 else Vector((0, 0, -1)), u)
            sign(m, n_, 0, 0, 0.040, 0.018, 0.004)
    both(side)
    # overhead: a box with what one touches once in a flight
    m = frame((0, 1.565, -4.500), (1, 0, 0), (0, 0.18, -1))
    put(m, box((0, 0, -0.022), (0.420, 0.190, 0.040), SHELL, 0.010))
    m = m @ Matrix.Translation((0, 0, -0.002))
    module(m @ Matrix.Translation((-0.135, 0, 0)), 0.130, 0.165, "toggles", 3, ["BUS A", "BUS B", "REACTOR", "FUEL PUMP", "HYD 1", "HYD 2"]), module(m @ Matrix.Translation((0, 0.030, 0)), 0.128, 0.105, "lamps", 4, ["ENGINE L", "ENGINE R", "COOLANT", "O2 MIX", "GYRO", "RCS"])
    module(m @ Matrix.Translation((0, -0.055, 0)), 0.128, 0.052, "blank", 5, ["EMERGENCY"]), module(m @ Matrix.Translation((0.135, 0, 0)), 0.130, 0.165, "toggles", 6, ["NAV LIGHTS", "FLOOD", "PANEL LT", "DEFROST", "BLEED AIR", "CABIN PRESS"])


# ---------------------------------------------------------------- the board with the screens

def board():
    frames = {k: towards_eyes(at) for k, (at, _, _) in SCREENS.items()}
    # one body behind all of it, from the left screen to the right one, and down into the dark
    line = [(-0.66, 0.700, -4.500), (-0.56, 0.735, -4.560), (-0.345, 0.780, -4.665), (-0.19, 0.772, -4.722), (0, 0.765, -4.725), (0.19, 0.772, -4.722), (0.345, 0.780, -4.665), (0.56, 0.735, -4.560), (0.66, 0.700, -4.500)]
    rings = []
    for i, p in enumerate(line):
        p = Vector(p)
        n = (EYES - p)
        n = Vector((n.x * 0.9, n.y, n.z)).normalized()
        d = (Vector(line[min(i + 1, 8)]) - Vector(line[max(i - 1, 0)])).normalized()
        u = n.cross(d).normalized()
        u = u if u.y > 0 else -u
        rings.append([p + u * 0.120 - n * 0.002, p - u * 0.118 - n * 0.002, p - u * 0.150 - n * 0.045, Vector((p.x, 0.40, p.z - 0.12)), Vector((p.x, 0.40, p.z - 0.30)), p + u * 0.110 - n * 0.24])
    add(loft(rings, SHELL))
    for k, keys in (("middle", 0), ("left", 5), ("right", 5)):
        _, w, h = SCREENS[k]
        bezel(frames[k], w, h, keys=keys)
    # below the screens, before the knees
    m = frames["middle"]
    below = m @ Matrix.Translation((0, -0.140, -0.022)) @ Matrix.Rotation(-0.5, 4, "X")
    put(below, box((0, 0, -0.012), (0.42, 0.080, 0.024), SHELL, 0.006))
    module(below @ Matrix.Translation((-0.105, 0, 0)), 0.200, 0.068, "buttons", 11, []), module(below @ Matrix.Translation((0.105, 0, 0)), 0.200, 0.068, "toggles", 12, ["MASTER ARM", "GUN SLED", "LASER L", "LASER R", "FLARES"])
    # outside of the outer screens
    def wing(s):
        t = towards_eyes((s * 0.590, 0.742, -4.538), 0.9)
        module(t, 0.130, 0.150, "knobs" if s < 0 else "toggles", 21 + s, ["PANEL LT", "TRIM"] if s < 0 else ["RACK 1", "RACK 2", "CARGO LOCK", "TRANSPONDER"])
        module(t @ Matrix.Translation((0, 0.050, 0.0)), 0.110, 0.030, "lamps", 25 + s, ["YAW DAMP", "GYRO"]) if s < 0 else None
    both(wing)
    hood()


def hood():
    """A soft roof over the screens, so that the sun does not wash them out; and what lies before it, down to the windscreen."""
    lip = [(-0.695, 0.800, -4.445), (-0.60, 0.842, -4.485), (-0.470, 0.884, -4.560), (-0.235, 0.889, -4.660), (0, 0.880, -4.690), (0.235, 0.889, -4.660), (0.470, 0.884, -4.560), (0.60, 0.842, -4.485), (0.695, 0.800, -4.445)]
    lip = [Vector(p) for p in lip]
    fine = []
    for i in range(len(lip) - 1):                           # through all of them, smoothly
        p0, p1, p2, p3 = lip[max(i - 1, 0)], lip[i], lip[i + 1], lip[min(i + 2, len(lip) - 1)]
        for k in range(4):
            t = k / 4
            fine.append(0.5 * ((2 * p1) + (p2 - p0) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (3 * p1 - p0 - 3 * p2 + p3) * t ** 3))
    fine.append(lip[-1])
    rings = []
    for p in fine:
        back = Vector((p.x * 0.10, 0, -1)).normalized()
        up = Vector((0, 1, 0))
        q = lambda b, u: p + back * b + up * u
        rings.append([q(0.010, -0.014), q(0, -0.008), q(-0.002, 0.002), q(0.006, 0.012), q(0.022, 0.018), q(0.10, 0.016), q(0.20, 0.004), q(0.20, -0.03), q(0.06, -0.012)])
    add(loft(rings, PAD))
    # a seam: a thread along the edge
    for i in range(1, len(fine) - 1):
        a = fine[i] + Vector((0, 0.0185, -0.030))
        for t in (0.2, 0.7):
            b = a.lerp(fine[i + 1] + Vector((0, 0.0185, -0.030)), t)
            d = (fine[i + 1] - fine[i]).normalized()
            add(box(b, (0.016, 0.0016, 0.0020), CLOTH, 0.0006, Matrix.Rotation(-math.atan2(d.z, d.x), 3, "Y")))
    # the deck before it
    rings = []
    for z, crown in ((-4.80, 0.008), (-4.92, 0.012), (-5.2, 0.020), (-5.6, 0.016), (-6.02, 0.0)):
        w, h = sill(z)
        rings.append([Vector((w * x, h - 0.035 + crown * (1 - x * x) + (0.045 * (1 - x * x) if z > -4.9 else 0), z)) for x in np.linspace(-1, 1, 13)] + [Vector((w, 0.35, z)), Vector((-w, 0.35, z))])
    add(loft(rings, FRAME))
    for s in (-1, 1):                                       # slits that keep the pane clear
        for k in range(9):
            z = -5.02 - 0.030 * k
            w, h = sill(z)
            add(box((s * (w - 0.13), h - 0.010, z), (0.120, 0.004, 0.013), PAD, 0.0015))
    # what throws the marks onto the pane: a box with a lens, low enough to look over
    add(box((0, 0.885, -4.905), (0.150, 0.026, 0.120), SHELL, 0.008), box((0, 0.899, -4.905), (0.104, 0.004, 0.076), SCREEN, 0.0015))
    for x in (-0.062, 0.062):
        for z in (-4.955, -4.855):
            screw(frame((x, 0.898, z), (1, 0, 0), (0, 0, -1)), 0, 0)
    # lamps that tell of trouble, on the hood, left and right of the view
    for s, names in ((-1, ("HULL", "SHIELD", "HEAT", "MASTER CAUTION")), (1, ("MISSILE", "MASS LOCK", "FUEL LOW", "O2 LOW"))):
        m = towards_eyes((s * 0.330, 0.927, -4.655))
        put(m, box((0, 0, -0.010), (0.128, 0.040, 0.022), FRAME, 0.004))
        for i, n in enumerate(names):
            x, y = (-0.031 if i % 2 == 0 else 0.031), (0.0095 if i < 2 else -0.0095)
            put(m, box((x, y, 0.001), (0.058, 0.0165, 0.004), SCREEN, 0.001)), sign(m, n, x, y, 0.055, 0.0145, 0.0034)


# ---------------------------------------------------------------- left and right of the pilot

def sides():
    def one(s):
        # the wall: a skin with ribs, cushions between them
        rings = []
        for z in (-5.0, -4.75, -4.4, -4.0, -3.6, -3.15):
            w, h = sill(z)
            rings.append([Vector((s * x, y, z)) for x, y in ((w - 0.030, h - 0.02), (w - 0.045, 0.55), (w - 0.080, 0.05), (w - 0.08, -0.04), (w + 0.03, -0.04), (w + 0.03, h - 0.02))])
        add(loft(rings, SHELL))
        for z in (-4.36, -4.04, -3.72, -3.40):
            w, h = sill(z)
            add(sweep([Vector((s * (w - 0.040), h - 0.03, z)), Vector((s * (w - 0.055), 0.62, z)), Vector((s * (w - 0.075), 0.30, z))], chamfered(0.026, 0.030, 0.006), PANEL, lambda p: Vector((s, 0, 0))))
        for a, b in ((-4.36, -4.04), (-4.04, -3.72), (-3.72, -3.40)):
            z = (a + b) / 2
            w, h = sill(z)
            m = frame((s * (w - 0.046), 0.735, z), (0, 0, s), (-s * 0.06, 1, 0)) if s < 0 else frame((s * (w - 0.046), 0.735, z), (0, 0, s), (-s * 0.06, 1, 0))
            m = frame((s * (w - 0.050), 0.740, z), (0, 0, s), (0.10 * s, 1, 0))
            for k in range(3):
                put(m, prism(rectangle(0.27, 0.058, 0.014), -0.004, 0.014, CLOTH, 0.009).copy() if False else moved(prism(rectangle(0.27, 0.058, 0.014), -0.004, 0.014, CLOTH, 0.009), Matrix.Translation((0, (k - 1) * 0.061, 0))))
        for k, (r, stuff) in enumerate(((0.011, FRAME), (0.007, ORANGE), (0.007, PAD), (0.009, STEEL))):      # what runs along it, under the edge
            line = [Vector((s * (sill(z)[0] - 0.060 - 0.004 * (k % 2)), sill(z)[1] - 0.058 - 0.019 * k, z)) for z in (-4.70, -4.36, -4.04, -3.72, -3.40, -3.16)]
            add(pipe(line, r, stuff, 8, 0.05))
        for z in (-4.20, -3.88, -3.56):
            w, h = sill(z)
            add(box((s * (w - 0.060), h - 0.086, z), (0.034, 0.086, 0.020), STEEL, 0.004))
        # the console
        ring = lambda z, y, a, b: [Vector((s * x, q, z)) for x, q in ((a, y - 0.010), (a + 0.012, y), (b, y), (b, 0.05), (a + 0.03, 0.05), (a, 0.12))]
        add(loft([ring(-4.58, 0.655, 0.355, 0.70), ring(-4.40, 0.640, 0.345, 0.70), ring(-3.95, 0.600, 0.335, 0.70), ring(-3.30, 0.585, 0.335, 0.70)], SHELL))
        add(sweep([Vector((s * 0.352, 0.652, -4.56)), Vector((s * 0.345, 0.640, -4.40)), Vector((s * 0.337, 0.600, -3.95)), Vector((s * 0.337, 0.586, -3.32))], chamfered(0.020, 0.018, 0.006), PAD, lambda p: Vector((0, 1, 0))))
        slope = lambda z: 0.640 - (z + 4.40) * 0.089 if z < -3.95 else 0.600 - (z + 3.95) * 0.023
        top = lambda x, z: frame((s * x, slope(z) + 0.0005, z), (1, 0, 0), (0, 0.089 if z < -3.95 else 0.023, -1))
        m = towards_eyes(SCREENS["side_right" if s > 0 else "side_left"][0])
        at, w, h = SCREENS["side_right" if s > 0 else "side_left"]
        put(m, box((0, -0.01, -0.028), (w + 0.040, h + 0.050, 0.055), SHELL, 0.012))
        bezel(m, w, h, 0.012, keys=4)
        add(box((s * 0.548, 0.640, -4.205), (0.100, 0.080, 0.080), SHELL, 0.012))
        module(top(0.425, -4.215), 0.130, 0.170, "buttons", 40 + s, []), module(top(0.420, -4.020), 0.140, 0.190, "toggles", 43 + s, [n for n in (["COMMS", "RADAR", "TRANSPONDER", "NAV LIGHTS"] if s < 0 else ["SHIELD GEN", "CAPACITOR", "COOLANT", "BLEED AIR"])] * 3)
        module(top(0.570, -4.020), 0.140, 0.190, "knobs", 46 + s, ["TRIM", "O2 MIX"]), module(top(0.492, -3.840), 0.285, 0.140, "lamps", 49 + s, [])
        add(box((s * 0.485, 0.622, -3.640), (0.190, 0.060, 0.230), PAD, 0.022))      # where the arm lies
        module(top(0.492, -3.42), 0.285, 0.170, "vent", 52 + s, [])
        knee = frame((s * 0.3345, 0.40, -4.05), (0, 0, -s), (0, 1, 0))
        plate(knee, 0.44, 0.26, SHELL), sign(knee @ Matrix.Translation((0, 0, 0.006)), "stripes", 0, 0.10, 0.36, 0.016), sign(knee @ Matrix.Translation((0, 0, 0.006)), "28 V DC", -0.12, 0.0, 0.05, 0.022)
        # the joints of stick and throttle, each in a boot
        base = Vector((s * 0.500, 0.660, -4.470))
        add(box(base + Vector((0, -0.012, 0)), (0.110, 0.030, 0.150), PANEL, 0.008))
        for k in range(4):
            add(moved(lathe([(0, 0), (0.036 - 0.006 * k, 0), (0.038 - 0.006 * k, 0.004), (0.030 - 0.006 * k, 0.009), (0, 0.009)], 18, (0, 0, 0), PAD), Matrix.Translation(base + Vector((0, 0.001 + 0.008 * k, 0))) @ Matrix.Rotation(-math.pi / 2, 4, "X")))
    both(one)
    module(frame((0.492, 0.760, -3.20), (1, 0, 0), (0, 1, 0)), 0.20, 0.18, "vent", 60, [])


def seat():
    b = lambda at, size, stuff, c, tilt=0.0: add(box(at, size, stuff, c, Matrix.Rotation(tilt, 3, "X")))
    b((0, 0.225, -3.97), (0.50, 0.10, 0.56), FRAME, 0.02, 0.06)
    for k in range(5):
        b((0, 0.292 + 0.010 * k, -3.80 - 0.105 * k), (0.40, 0.046, 0.100), CLOTH, 0.016, 0.10)
    for s in (-1, 1):
        b((s * 0.225, 0.310, -3.98), (0.055, 0.080, 0.50), PAD, 0.020, 0.06), b((s * 0.215, 0.66, -3.60), (0.070, 0.66, 0.12), PAD, 0.024, -0.14)
        # belts: over the shoulder, and from the hips to the buckle
        add(sweep([Vector((s * 0.085, 1.065, -3.560)), Vector((s * 0.088, 1.020, -3.640)), Vector((s * 0.090, 0.72, -3.690)), Vector((s * 0.080, 0.44, -3.735)), Vector((s * 0.050, 0.352, -3.83))], chamfered(0.004, 0.046, 0.0012), CLOTH, lambda p: Vector((0, 0, -1))))
        add(sweep([Vector((s * 0.225, 0.40, -3.74)), Vector((s * 0.16, 0.372, -3.79)), Vector((s * 0.03, 0.368, -3.89))], chamfered(0.004, 0.046, 0.0012), CLOTH, lambda p: Vector((0, 1, -0.4))))
        add(box((s * 0.089, 0.80, -3.691), (0.058, 0.040, 0.012), STEEL, 0.004), box((s * 0.105, 1.065, -3.50), (0.030, 0.50, 0.040), STEEL, 0.006))
    add(moved(lathe([(0, 0), (0.034, 0), (0.036, 0.010), (0.028, 0.018), (0, 0.018)], 20, (0, 0, 0), STEEL), Matrix.Translation((0, 0.362, -3.880)) @ Matrix.Rotation(-math.pi / 2 - 0.25, 4, "X")), moved(box((0, 0, 0), (0.040, 0.010, 0.012), ORANGE, 0.002), Matrix.Translation((0, 0.386, -3.886))))
    for k in range(6):
        b((0, 0.42 + 0.108 * k, -3.645 + 0.017 * k), (0.36, 0.102, 0.050), CLOTH, 0.018, -0.14)
    b((0, 0.66, -3.560), (0.46, 0.86, 0.08), FRAME, 0.02, -0.14)
    b((0, 1.200, -3.555), (0.300, 0.250, 0.085), FRAME, 0.022, -0.08), b((0, 1.200, -3.606), (0.250, 0.200, 0.036), PAD, 0.016, -0.08)
    for s in (-1, 1):
        add(box((s * 0.155, 1.200, -3.630), (0.034, 0.200, 0.150), PAD, 0.014, Matrix.Rotation(-s * 0.30, 3, "Y")))
        add(sweep([Vector((s * 0.052, 1.34, -3.60)), Vector((s * 0.060, 1.375, -3.585)), Vector((s * 0.02, 1.39, -3.585)), Vector((0, 1.392, -3.585))], chamfered(0.010, 0.010, 0.003), ORANGE, lambda p: Vector((0, 0, -1))))


def below_and_behind():
    add(box((0, -0.055, -4.35), (1.40, 0.05, 2.6), SHELL), box((0, 0.35, -5.42), (1.1, 0.85, 0.06), SHELL))
    for k in range(9):
        add(box((0, -0.026, -4.98 + 0.13 * k), (0.60, 0.010, 0.040), PANEL, 0.003))
    for s in (-1, 1):                                       # pedals
        add(box((s * 0.150, 0.150, -5.02), (0.110, 0.170, 0.022), STEEL, 0.006, Matrix.Rotation(-0.55, 3, "X")), pipe([(s * 0.150, 0.10, -5.04), (s * 0.150, 0.02, -5.20), (s * 0.150, 0.20, -5.38)], 0.016, FRAME, 8))
        for k in range(4):
            add(moved(box((0, -0.055 + 0.036 * k, 0.013), (0.095, 0.010, 0.008), PAD, 0.002), Matrix.Translation((s * 0.150, 0.150, -5.02)) @ Matrix.Rotation(-0.55, 4, "X")))
    # behind the seat: a wall to the shoulders, full of what keeps one alive
    add(box((0, 0.52, -3.13), (1.50, 1.12, 0.06), SHELL, 0.01), box((0, 1.090, -3.17), (1.40, 0.060, 0.13), FRAME, 0.016))
    c = random.Random(9)
    for s in (-1, 1):
        add(moved(lathe([(0, 0), (0.030, 0.004), (0.052, 0.030), (0.056, 0.060), (0.056, 0.330), (0.044, 0.372), (0.020, 0.388), (0.018, 0.410), (0, 0.410)], 24, (0, 0, 0), PANEL if s < 0 else ORANGE), Matrix.Translation((s * 0.400, 0.66, -3.230)) @ Matrix.Rotation(-math.pi / 2, 4, "X")))
        for y in (0.74, 0.96):
            add(moved(lathe([(0.0575, -0.012), (0.0620, -0.010), (0.0620, 0.010), (0.0575, 0.012)], 24, (0, 0, 0), STEEL), Matrix.Translation((s * 0.400, y, -3.230)) @ Matrix.Rotation(-math.pi / 2, 4, "X")))
        for k in range(4):
            x = s * (0.50 + 0.040 * k)
            add(pipe([(x, 0.60, -3.20), (x, 1.00 - 0.02 * k, -3.20), (x * 0.92, 1.045, -3.21)], 0.0075 + 0.003 * c.random(), c.choice((FRAME, PAD, STEEL, ORANGE)), 8))
        module(frame((s * 0.215, 1.150 - 0.0, -3.100 - 0.0), (1, 0, 0), (0, 1, 0)), 0.18, 0.055, "lamps", 70 + s, [])


# ---------------------------------------------------------------- stick and throttle, each around its joint

def stick():
    t = [pipe([(0, -0.02, 0), (0, 0.075, 0.004), (0, 0.10, 0.0)], 0.011, STEEL, 12)]
    grip = []
    for y, r, f, x in ((0.055, 0.021, 1.25, 0), (0.066, 0.026, 1.3, 0), (0.085, 0.0195, 1.4, 0.001), (0.108, 0.0215, 1.45, 0.002), (0.130, 0.0190, 1.45, 0.001), (0.150, 0.0215, 1.4, 0), (0.172, 0.0260, 1.25, -0.002), (0.192, 0.0285, 1.12, -0.004), (0.204, 0.0250, 1.05, -0.005), (0.210, 0.0170, 1.0, -0.005)):
        grip.append([(x + r * math.cos(a), y - 0.16 * (r * f * math.sin(a)), -0.10 * (y - 0.055) + r * f * math.sin(a)) for a in np.linspace(0, 2 * math.pi, 20, endpoint=False)])
    t.append(loft(grip, PAD))
    for y in (0.100, 0.118, 0.136):
        t.append(moved(box((0, 0, 0), (0.036, 0.0035, 0.030), FRAME, 0.0012), Matrix.Translation((0, y, 0.016)) @ Matrix.Rotation(0.16, 4, "X")))
    t += [box((0, 0.160, -0.043), (0.012, 0.030, 0.016), ORANGE, 0.004, Matrix.Rotation(0.3, 3, "X")), box((0, 0.120, -0.036), (0.012, 0.026, 0.013), FRAME, 0.004)]
    t += [moved(lathe([(0, 0), (0.0085, 0), (0.0085, 0.004), (0.0060, 0.008), (0, 0.009)], 12, (0, 0, 0), STEEL), Matrix.Translation((-0.012, 0.207, 0.008)) @ Matrix.Rotation(-math.pi / 2 + 0.3, 4, "X")), box((0.010, 0.211, 0.006), (0.011, 0.008, 0.011), ORANGE, 0.003), box((-0.004, 0.209, -0.013), (0.020, 0.008, 0.009), FRAME, 0.002)]
    t += [moved(lathe([(0, 0), (0.026, 0), (0.028, 0.010), (0.021, 0.016), (0, 0.016)], 20, (0, 0, 0), FRAME), Matrix.Translation((0, 0.036, 0)) @ Matrix.Rotation(-math.pi / 2, 4, "X"))]
    return t


def throttle():
    t = [beam((0, -0.02, 0), (0, 0.105, 0.0), (1, 0, 0), 0.030, 0.012, STEEL, 0.8)]
    ring = lambda x, r, f: [(x, 0.130 + r * math.cos(a), r * f * math.sin(a) - 0.004) for a in np.linspace(0, 2 * math.pi, 20, endpoint=False)]
    t.append(loft([ring(x, r, 1.35) for x, r in ((-0.050, 0.014), (-0.046, 0.019), (-0.036, 0.0225), (-0.012, 0.0215), (0.012, 0.0215), (0.036, 0.0225), (0.046, 0.019), (0.050, 0.014))], PAD))
    for x in (-0.024, 0, 0.024):
        t.append(box((x, 0.130, 0.024), (0.0035, 0.030, 0.012), FRAME, 0.0012))
    t += [box((0.030, 0.150, 0.010), (0.014, 0.010, 0.014), ORANGE, 0.003), moved(lathe([(0, 0), (0.0075, 0), (0.0075, 0.004), (0.005, 0.007), (0, 0.007)], 12, (0, 0, 0), STEEL), Matrix.Translation((0.008, 0.150, 0.008)) @ Matrix.Rotation(-math.pi / 2, 4, "X")), box((-0.022, 0.151, 0.006), (0.020, 0.007, 0.010), FRAME, 0.002)]
    t.append(box((0, 0.095, 0), (0.044, 0.022, 0.030), FRAME, 0.005))
    return t


# ---------------------------------------------------------------- the file

class File:
    def __init__(self):
        self.data, self.views, self.accessors, self.meshes, self.nodes = bytearray(), [], [], [], []

    def put(self, a, kind, target, normalized=False, stride=None, bounds=False, as_type=None):
        a = np.ascontiguousarray(a)
        while len(self.data) % 4:
            self.data.append(0)
        view = {"buffer": 0, "byteOffset": len(self.data), "byteLength": a.nbytes, "target": target}
        if stride:
            view["byteStride"] = stride
        self.data += a.tobytes()
        self.views.append(view)
        code = {np.dtype(np.float32): 5126, np.dtype(np.uint32): 5125, np.dtype(np.uint16): 5123, np.dtype(np.int16): 5122, np.dtype(np.int8): 5120}[a.dtype]
        one = {"bufferView": len(self.views) - 1, "componentType": code, "count": len(a), "type": as_type or kind}
        if normalized:
            one["normalized"] = True
        if bounds:
            one["min"], one["max"] = [float(x) for x in a.min(axis=0)], [float(x) for x in a.max(axis=0)]
        self.accessors.append(one)
        return len(self.accessors) - 1

    def primitive(self, v, n, g, uv, material):
        """Corners, three to a triangle; those that are alike are kept once. g: which way the picture runs, and its hand."""
        q = np.concatenate((np.round(v * 65536).astype(np.int64), np.round(n * 32767).astype(np.int64), np.round(g * 127).astype(np.int64), np.round(uv * 65536).astype(np.int64)), axis=1)
        _, some, back = np.unique(q, axis=0, return_index=True, return_inverse=True)
        normal = np.zeros((len(some), 4), np.int16)
        normal[:, :3] = np.round(n[some] * 32767)
        return {"attributes": {"POSITION": self.put(v[some].astype(np.float32), "VEC3", 34962, bounds=True), "NORMAL": self.put(normal, "VEC4", 34962, True, 8, as_type="VEC3"),
                               "TANGENT": self.put(np.round(g[some] * 127).astype(np.int8), "VEC4", 34962, True), "TEXCOORD_0": self.put(uv[some].astype(np.float32), "VEC2", 34962)},
                "indices": self.put(back.reshape(-1).astype(np.uint32), "SCALAR", 34963), "material": material}

    def mesh(self, name, primitives):
        self.meshes.append({"name": name, "primitives": primitives})
        self.nodes.append({"name": name, "mesh": len(self.meshes) - 1})


def boxed(v, n, long):
    """The picture is laid on from whichever side a triangle looks to most. Returns uv and tangent."""
    f = n.reshape(-1, 3, 3).sum(axis=1)
    side = np.abs(f).argmax(axis=1)
    sign_ = np.sign(f[np.arange(len(f)), side])
    side, sign_ = np.repeat(side, 3), np.repeat(sign_, 3)
    u, w = np.zeros((len(v), 3)), np.zeros((len(v), 3))
    u[side == 0, 2], w[side == 0, 1] = -sign_[side == 0], 1
    u[side == 1, 0], w[side == 1, 2] = 1, -sign_[side == 1]
    u[side == 2, 0], w[side == 2, 1] = sign_[side == 2], 1
    uv = np.stack(((v * u).sum(axis=1) / long, -(v * w).sum(axis=1) / long), axis=1)
    g = u - n * (u * n).sum(axis=1)[:, None]
    g /= np.maximum(np.linalg.norm(g, axis=1), 1e-9)[:, None]
    hand = np.sign((np.cross(n, g) * w).sum(axis=1))
    return uv, np.concatenate((g, np.where(hand < 0, -1, 1)[:, None]), axis=1)


def primitives_of(file, things, signs, numbers, needs=None):
    """needs: the substances this mesh must have, all of them, since things that take each other's place need equally many."""
    rows = {}
    for thing in things:
        v, t, m = triangles_of(thing)
        if len(t) == 0:
            continue
        n = corner_normals(v, t, 40)
        for k in np.unique(m):
            rows.setdefault(SUBSTANCES[k], []).append((v[t[m == k]].reshape(-1, 3), n[m == k].reshape(-1, 3)))
    assert needs is None or set(rows) == set(needs), (set(rows), needs)
    out = []
    for stuff in STUFF:
        if stuff in rows:
            v, n = (np.concatenate([r[i] for r in rows[stuff]]) for i in (0, 1))
            uv, g = boxed(v, n, STUFF[stuff][5])
            out.append(file.primitive(v, n, g, uv, numbers[stuff]))
    if signs:
        v, n, g, uv = [], [], [], []
        for c, name in signs:
            c = [np.array(p) for p in c]
            u0, v0, u1, v1 = words.corners(name)
            face = np.cross(c[1] - c[0], c[3] - c[0])
            along = (c[1] - c[0]) / np.linalg.norm(c[1] - c[0])
            for i in (0, 1, 2, 0, 2, 3):
                v.append(c[i]), n.append(face / np.linalg.norm(face)), g.append((*along, 1.0)), uv.append(((u0, v1), (u1, v1), (u1, v0), (u0, v0))[i])
        out.append(file.primitive(np.array(v), np.array(n), np.array(g), np.array(uv), numbers[PLATES]))
    return out


def open_fighter(file, folder, numbers):
    """The hull as it is, without what lies in the box where the cockpit is."""
    f = json.load(open(os.path.join(folder, "fighter/fighter.gltf")))
    data = open(os.path.join(folder, "fighter/fighter.bin"), "rb").read()
    out, gone = [], 0
    for p in f["meshes"][0]["primitives"]:
        name = f["materials"][p["material"]]["name"]
        if name == "glass":
            continue
        a = p["attributes"]
        v, n, g, uv = (read(f, data, a[k]) for k in ("POSITION", "NORMAL", "TANGENT", "TEXCOORD_0"))
        t = read(f, data, p["indices"])[:, 0].reshape(-1, 3)
        c = v[t]
        m = c.mean(axis=1)
        inside = (np.abs(m[:, 0]) < 0.84) & (m[:, 1] > -0.32) & (m[:, 2] > -6.35) & (m[:, 2] < -2.93)
        keep = t[~inside].reshape(-1)
        gone += inside.sum()
        n = n / np.maximum(np.linalg.norm(n, axis=1), 1e-9)[:, None]
        out.append(file.primitive(v[keep], n[keep], np.clip(g[keep], -1, 1), uv[keep], numbers["fighter " + name]))
    print("open fighter:", gone, "triangles gone")
    return out, f


def finish(folder):
    file = File()
    materials, textures, images, numbers = [], [], [], {}

    def picture(uri, name):
        if uri not in [i["uri"] for i in images]:
            images.append({"uri": uri, "name": name}), textures.append({"sampler": 0, "source": len(images) - 1})
        return {"index": [i["uri"] for i in images].index(uri)}

    for stuff, (name, colour, metal, rough, pic, _, light) in STUFF.items():
        m = {"name": name, "pbrMetallicRoughness": {"baseColorFactor": [*colour, 1], "metallicFactor": metal, "roughnessFactor": rough}}
        if pic:
            m["pbrMetallicRoughness"]["baseColorTexture"], m["pbrMetallicRoughness"]["metallicRoughnessTexture"] = picture(f"cockpit/{pic}_base.png", f"cockpit {pic} base"), picture(f"cockpit/{pic}_orm.png", f"cockpit {pic} orm")
            m["normalTexture"] = picture(f"cockpit/{pic}_normal.png", f"cockpit {pic} normal")
        if light:
            m["emissiveFactor"], m["extensions"] = list(light[:3]), {"KHR_materials_emissive_strength": {"emissiveStrength": light[3]}}
        numbers[stuff] = len(materials)
        materials.append(m)
    numbers[PLATES] = len(materials)
    materials.append({"name": PLATES, "pbrMetallicRoughness": {"baseColorTexture": picture("cockpit/plates_base.png", "cockpit plates base"), "metallicFactor": 0, "roughnessFactor": 0.5},
                      "emissiveTexture": picture("cockpit/plates_glow.png", "cockpit plates glow"), "emissiveFactor": [1, 1, 1], "extensions": {"KHR_materials_emissive_strength": {"emissiveStrength": 1.5}}})
    ship = json.load(open(os.path.join(folder, "fighter/fighter.gltf")))
    for m in ship["materials"]:
        if m["name"] == "glass":
            continue
        m = json.loads(json.dumps(m))

        def moves(x):
            if isinstance(x, dict):
                for k, y in x.items():
                    if k.endswith("Texture"):
                        i = ship["images"][ship["textures"][y["index"]]["source"]]
                        y["index"] = picture("fighter/" + i["uri"], i.get("name", i["uri"]))["index"]
                    else:
                        moves(y)
        moves(m)
        numbers["fighter " + m["name"]] = len(materials)
        materials.append(m)

    file.mesh("cockpit", primitives_of(file, THINGS, SIGNS, numbers))
    parts = {STEEL, PAD, FRAME, ORANGE}
    file.mesh("cockpit_stick", primitives_of(file, stick(), [], numbers, parts)), file.mesh("cockpit_throttle", primitives_of(file, throttle(), [], numbers, parts))
    file.mesh("fighter_open", open_fighter(file, folder, numbers)[0])
    for m in file.meshes:
        print(m["name"], len(m["primitives"]), "materials,", sum(file.accessors[p["indices"]]["count"] for p in m["primitives"]) // 3, "triangles")
    out = {"asset": {"version": "2.0", "generator": "vkplay tools/space/cockpit.py"}, "scene": 0, "scenes": [{"nodes": list(range(len(file.nodes)))}], "nodes": file.nodes, "meshes": file.meshes, "materials": materials,
           "samplers": [{"magFilter": 9729, "minFilter": 9987, "wrapS": 10497, "wrapT": 10497}], "textures": textures, "images": images, "buffers": [{"uri": "cockpit.bin", "byteLength": len(file.data)}],
           "bufferViews": file.views, "accessors": file.accessors, "extensionsUsed": ["KHR_mesh_quantization", "KHR_materials_emissive_strength"], "extensionsRequired": ["KHR_mesh_quantization"]}
    with open(os.path.join(folder, "cockpit.gltf"), "w") as f:
        f.write(json.dumps(out, indent=1) + "\n")
    with open(os.path.join(folder, "cockpit.bin"), "wb") as f:
        f.write(file.data)
    print(f"{len(file.data) / 1e6:.1f} MB")


if __name__ == "__main__":
    for thing in list(bpy.data.objects):
        bpy.data.objects.remove(thing)
    canopy(), board(), sides(), seat(), below_and_behind()
    finish(sys.argv[sys.argv.index("--") + 1])
