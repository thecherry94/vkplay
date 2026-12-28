"""The raiders' light ship, 18 m: a hooked beak, claws for wings, two bare engines, two blades below. A skua is a bird that robs terns.

  blender --background --factory-startup -t 4 --python tools/space/skua.py -- <out folder> [size=2048] [draft=1]

Fixed by the game: nose along -z, the middle at the origin; engines at x = +-2.3, y = -0.1, ending at z = 8.6 with a
radius of 0.75; muzzles at (+-1.4, -0.45, -6.6). The same input gives the same files.
"""
import math
import os
import random
import sys

import numpy as np
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kit
import raider
from raider import Body, facets, shift
from shapes import *            # noqa: F401,F403

HULL = [(-9.40, 0.10, -0.66, 0.02, -0.56, 0.04, 0.07, -0.60, -0.80, 0.03, 0.07, -0.75),
        (-8.60, 0.27, -0.52, 0.03, -0.24, 0.08, 0.19, -0.35, -0.74, 0.08, 0.20, -0.67),
        (-6.80, 0.72, -0.28, 0.04, 0.24, 0.15, 0.47, 0.04, -0.72, 0.22, 0.52, -0.56),
        (-4.60, 1.10, -0.13, 0.05, 0.64, 0.26, 0.74, 0.36, -0.90, 0.36, 0.82, -0.68),
        (-1.80, 1.44, -0.02, 0.06, 0.92, 0.34, 0.98, 0.58, -1.10, 0.44, 1.06, -0.80),
        (2.20, 1.50, 0.02, 0.06, 0.96, 0.36, 1.00, 0.62, -1.08, 0.46, 1.08, -0.78),
        (5.20, 1.20, 0.06, 0.06, 0.82, 0.30, 0.82, 0.54, -0.86, 0.36, 0.84, -0.60),
        (7.60, 0.66, 0.12, 0.05, 0.52, 0.18, 0.46, 0.36, -0.34, 0.20, 0.44, -0.20)]
ENGINE = (2.3, -0.1)


def hull(ship):
    b = Body(ship, loft([facets(HULL, k[0]) for k in HULL]), centre=True, middle=(0, 0))
    for q in (-8.1, -6.4, -4.4, 1.2, 3.9, 6.2):
        b.ring(q)
    for q in (-7.3, -0.4, 2.6, 5.1):
        b.ring(q, 0.02, 0.024)
    for z0, z1 in ((-8.1, -6.4), (-6.4, -4.4), (-4.4, -0.4), (-0.4, 3.9), (3.9, 7.4)):
        chine = lambda q: float(np.interp(q, [k[0] for k in HULL], [k[2] for k in HULL]))
        for up in (0.10, -0.10):
            b.joint("side", [(chine(z0) + up, z0), (chine(z1) + up, z1)], 0.024, 0.03)
    b.open("side", 0.26, -3.55, 0.20, 0.95, 0.07, slats=12)
    b.open("side", -0.42, -2.0, 0.30, 1.05, 0.12, 71)
    b.open("top", 0.78, 2.0, 0.34, 1.6, 0.15, 72)
    b.open("top", 0.66, 4.55, 0.28, 1.0, 0.13, 73)
    b.open("top", 0.72, -0.65, 0.26, 0.80, 0.07, slats=9)
    b.open("bottom", 0.0, 1.0, 0.60, 1.9, 0.16, 74)
    b.open("bottom", 0.0, 4.4, 0.44, 1.0, 0.07, slats=11)
    b.open("bottom", 0.62, -1.1, 0.30, 1.0, 0.07, slats=11)
    b.lid("top", 0.46, -6.95, 0.18, 0.5), b.lid("side", 0.12, -5.4, 0.22, 0.6), b.lid("bottom", 0.5, 2.9, 0.4, 0.8)
    # plates like scales at the neck, longer ones behind
    b.plate([(0.16, -8.0), (0.36, -7.7), (0.66, -6.0), (0.50, -5.75), (0.22, -6.6)], "top", low=-0.3)
    b.plate([(0.62, -4.30), (0.98, -4.15), (1.20, -2.3), (1.02, -1.35), (0.70, -1.55)], "top", low=0.0)
    b.plate([(1.08, 1.35), (1.42, 1.5), (1.38, 3.3), (1.02, 3.75)], "top", low=0.0)
    b.plate([(0.0, -7.9), (0.30, -7.4), (0.42, -5.4), (0.0, -4.9)], "bottom", share="both")
    b.plate([(-0.62, -5.9), (-0.40, -6.0), (-0.36, -4.75), (-0.72, -4.55)], "side")
    for y, q in ((-0.16, -7.35), (-0.52, -7.30)):
        w = b.at("side", y, q)
        b.tool(moved(prism(rectangle(0.18, 0.42, 0.05), -0.05, 0.1, "heat"), frame(*w)), True)
        for d in (-0.11, 0.11):
            ship.add(moved(kit.thruster(0.055, 0.10), frame(*w) @ shift(0, d, -0.02)), "thrusters", "frame", "half", limit=40)
    b.tool(loft([[(p[0] * 0.78, 0.09 + (p[1] - 0.09) * 0.78, q) for p in facets(HULL, 7.6)] for q in (7.2, 8.0)], "dark"), False)
    b.done("fuselage")
    ship.add(moved(kit.louvres(0.86, 0.62, 7, 0.06, "steel", 0.8), shift(0, 0.09, 7.34)), "tail", "frame", tile=True)
    b.lay(kit.antenna(0.5, 0.34), "bottom", 0, -2.8), b.lay(kit.antenna(0.26, 0.22), "bottom", 0, 3.1)
    b.lay(kit.lamp(0.07, 0.10, 0.04), "bottom", 0, 2.35, "beacon below")
    b.lay(kit.lamp(0.018, 0.5, 0.016), "side", -0.13, -6.0, "strip lamps")
    for k in range(3):
        b.lay(kit.grip(0.20, 0.035), "side", 0.44 - 0.16 * k, -1.0 - 0.02 * k)
    return b


def jaw(ship, body):
    """The lower half of the beak: a blade that sees and listens, with a dark gap above it."""
    keys = [(-8.75, -1.02, 0.05, 0.05), (-8.1, -1.08, 0.17, 0.11), (-6.4, -1.20, 0.34, 0.17), (-4.2, -1.24, 0.42, 0.20), (-3.0, -1.12, 0.30, 0.16)]
    thing = loft([[(w * a, y + h * u, z) for a, u in ((0, 1), (0.7, 1), (1, 0.25), (0.72, -0.8), (0, -1.15), (-0.72, -0.8), (-1, 0.25), (-0.7, 1))] for z, y, w, h in keys])
    b = Body(ship, thing, centre=True, middle=(0, -1.16))
    for q in (-7.7, -6.0, -4.6):
        b.ring(q, 0.026, 0.03)
    b.open("bottom", 0.2, -5.3, 0.18, 0.8, 0.06, slats=9)
    b.done("jaw", inside=[body])
    b.forget()
    for q, y in ((-7.2, -1.05), (-5.9, -1.1), (-4.4, -1.1)):
        for x in (0.12, 0.26) if q > -7 else (0.10,):
            ship.add(box((x, y + 0.16, q), (0.06, 0.42, 0.16), "steel", 0.012), "tail", "frame", "half", tile=True)
    ship.add(pipe([(0.2, -0.75, -4.0), (0.21, -0.98, -4.4), (0.18, -0.96, -6.2), (0.10, -0.86, -6.8), (0.10, -0.68, -6.9)], 0.028, "rubber", 8, 0.08), "hoses", "frame", "half", tile=True)
    ship.add(joined([tube(0.11, 0.16, 18, (0, -1.24, -7.98), "dark", 0.02), kit.ball((0, -1.24, -7.99), (0.085, 0.085, 0.05), "visor", 16, 8)]), "sensors", "frame", tile=True, limit=50)


def hood(ship, body):
    """Where the pilot sits: armour with slits."""
    #        z      y foot half foot half top  top
    keys = [(-6.05, 0.20, 0.16, 0.05, 0.42), (-5.35, 0.36, 0.52, 0.24, 0.92), (-4.30, 0.52, 0.66, 0.32, 1.27), (-3.00, 0.66, 0.68, 0.30, 1.34), (-1.80, 0.72, 0.50, 0.20, 1.12)]
    thing = loft([[(x, y, z) for x, y in ((0, t), (w1, t), (0.5 * (w1 + w0) + 0.05, 0.42 * f + 0.58 * t), (w0, f), (w0, f - 0.4), (-w0, f - 0.4), (-w0, f), (-0.5 * (w1 + w0) - 0.05, 0.42 * f + 0.58 * t), (-w1, t))] for z, f, w0, w1, t in keys])
    b = Body(ship, thing, centre=True, middle=(0, 0.6))
    raider.eyes(ship, b, [(0.90, -4.75, 0.13, 0.62), (0.98, -3.95, 0.13, 0.72), (1.02, -3.08, 0.13, 0.62)])
    raider.eyes(ship, b, [(0.17, -5.42, 0.16, 0.34)], "top")
    for q in (-4.36, -3.52, -2.55):
        b.joint("around", [(a, q) for a in np.arange(-4, 184.1, 2)], 0.022, 0.028)
    b.plate([(0.0, -5.15), (0.16, -5.05), (0.25, -3.4), (0.16, -2.7), (0.0, -2.6)], "top", low=0.5)
    b.done("hood", inside=[body])
    b.lay(joined([tube(0.10, 0.06, 20, (0, 0, -0.02), "dark", 0.01), kit.ball((0, 0, 0.05), (0.08, 0.08, 0.06), "visor", 16, 8)]), "top", 0, -2.25, "sensors", limit=50)
    b.lay(pipe([(0, 0, -0.03), (0, -0.04, 0.5), (0, -0.16, 0.95)], 0.013, "dark", 6), "top", 0.12, -2.05, "antennas")
    b.forget()


def yokes(ship, body):
    """What holds the engines: a slab with pipes in it, and three arms."""
    thing = loft([[(x, y, z) for x, y in ((1.0, t), (1.75, t - 0.04), (1.75, l + 0.04), (1.0, l))] for z, t, l in ((-0.9, -0.05, -0.20), (0.0, 0.16, -0.42), (4.6, 0.16, -0.42), (6.0, 0.0, -0.24))])
    b = Body(ship, thing)
    b.open("top", 1.42, 1.0, 0.24, 1.5, 0.12, 81), b.open("top", 1.40, 3.3, 0.24, 1.5, 0.12, 82)
    b.done("deck", "frame", "auto", inside=[body])
    b.forget()
    for q in (-0.35, 2.12, 4.7):
        ship.add(loft([[(x, y + a, q + c) for a, c in ((-0.15, -h), (0.08, -h), (0.15, -0.55 * h), (0.15, 0.55 * h), (0.08, h), (-0.15, h))] for x, y, h in ((0.95, 0.38, 0.26), (1.35, 0.42, 0.18), (1.75, 0.45, 0.18))]), "yokes", "hull", "both", limit=22)
        for d in (-0.1, 0.1):
            ship.add(tube(0.035, 0.05, 8, (0, 0, 0), "steel", 0.008), "bolts", "frame", "half", tile=True)
            moved(ship.parts[-1]["thing"], shift(1.36, 0.55, q + d) @ Matrix.Rotation(-math.pi / 2, 4, "X"))
    for k, (r, stuff) in enumerate(((0.05, "rubber"), (0.035, "copper"), (0.045, "rubber"))):
        q = 0.45 + 1.5 * k
        ship.add(pipe([(1.02, 0.42, q), (1.18, 0.62, q + 0.05), (1.50, 0.60, q + 0.18), (1.72, 0.42, q + 0.2)], r, stuff, 10, 0.14), "hoses", "frame", "half", tile=True)


def engines(ship):
    raider.engine(ship, ENGINE, 8.6, -0.6, plates=[(28, 88, 0.35, 2.55, 2), (100, 150, 0.35, 1.9, 2), (28, 100, 2.75, 5.2, 3), (112, 150, 2.2, 4.3, 1), (-74, -28, 0.5, 3.4, 2), (-150, -86, 0.9, 4.6, 3), (52, 128, 5.4, 6.75, 3), (-128, -60, 4.9, 6.7, 3)])
    x, y = ENGINE
    # the mouth: eight flat sides, cut slanting, the upper lip far in front
    side = lambda r, z: [(x + r * 1.02 * math.cos(math.radians(a)) / math.cos(math.radians(22.5)), y + r * math.sin(math.radians(a)) / math.cos(math.radians(22.5)), z) for a in np.arange(22.5, 360, 45)]
    b = Body(ship, loft([side(0.74, -3.3), side(0.90, -1.9), side(0.98, -0.2), side(0.94, 0.42)]), middle=ENGINE)
    b.tool(laid(prism(rectangle(6, 6), 0, 5), (Vector((x, y + 0.80, -3.1)), Vector((0, -0.85, -1.0))), (0, 1, 0)), False)
    b.tool(loft([side(0.66, -4.0), side(0.72, -1.9), side(0.72, -0.95)], "duct"), False)
    b.joint("around", [(a, -1.0) for a in np.arange(0, 360, 3)], 0.03, 0.035, True)
    b.joint("around", [(67, -2.6), (67, 0.3)], 0.022, 0.028), b.joint("around", [(20, -1.9), (20, 0.3)], 0.022, 0.028)
    b.lid("top", x, -0.4, 0.5, 0.6)
    b.done("mouth", "hull", "auto")
    b.forget()
    raider.fan(ship, ENGINE, 0.70, -1.0)
    for a in (-0.44, -0.22, 0, 0.22, 0.44):                             # a grid like teeth
        top = 0.42 if abs(a) > 0.3 else 0.6
        ship.add(beam((x + a, y + top, -2.55), (x + a, y - 0.6, -1.55), (0, -0.6, -1), 0.045, 0.12, "steel", 0.4), "teeth", "frame", "half", tile=True)


def wings(ship):
    b, on = raider.claw(ship, [(2.75, -0.6, 4.9, 0.05, 0.27), (3.55, -1.35, 3.75, 0.22, 0.24), (4.60, -2.75, 1.75, 0.50, 0.19), (5.60, -4.25, -0.65, 0.84, 0.135), (6.35, -5.55, -2.95, 1.12, 0.085), (6.85, -6.75, -5.55, 1.33, 0.03)], bites=[(4.15, 0.42, 0.45), (5.95, 0.30, 0.40)])
    for view in ("top", "bottom"):
        b.joint(view, [on(x, 0.13) for x in (2.95, 3.55, 4.6, 5.6, 6.35)], 0.034, 0.03)
        b.joint(view, [on(6.12, s) for s in np.linspace(0, 1, 6)], 0.034, 0.03)
        b.joint(view, [on(3.62, s) for s in np.linspace(0.13, 1, 6)]), b.joint(view, [on(4.9, s) for s in np.linspace(0.13, 1, 6)])
        b.joint(view, [on(x, 0.72) for x in (3.1, 3.55, 4.6, 5.6, 6.1)], 0.045, 0.04)
        b.joint(view, [on(x, 0.42) for x in (3.62, 4.6, 5.6, 6.1)], 0.018, 0.022)
    b.open("top", 4.22, 0.05, 0.62, 0.95, 0.09, slats=12, lean=0.95)
    b.open("top", 3.32, 1.0, 0.24, 1.3, 0.10, 91)
    b.open("top", 5.35, -2.15, 0.22, 0.75, 0.06, 92)
    b.open("bottom", 4.1, 0.2, 0.5, 1.2, 0.08, 93)
    b.plate([(3.72, -0.85), (4.55, -1.9), (4.72, -1.75), (4.72, -0.95), (3.85, -0.35)], "top", low=-3)
    b.plate([(5.05, -2.95), (5.85, -4.15), (6.0, -4.05), (6.0, -3.4), (5.2, -2.6)], "top", low=-3)
    b.plate([(3.75, 1.35), (4.65, 0.75), (4.75, 0.9), (4.7, 1.2), (3.78, 2.2)], "top", low=-3)
    b.done("wing", "hull", "auto")
    b.forget()
    x, z = on(6.80, 0.3)
    ship.add(moved(kit.ball((0, 0, 0), (0.05, 0.05, 0.10), "light", 12, 8), shift(6.62, 1.24, on(6.62, 1.0)[1] + 0.04)), "tip lamp", "frame", "half", tile=True, limit=60)
    for p in (0.30, 0.55):                                              # nozzles to turn with, in the claw's bend
        b2 = on(6.25, p)
        w = b.skin.top(*b2)
        ship.add(laid(kit.thruster(0.05, 0.05), w), "thrusters", "frame", "half", limit=40)
    for x in (4.55, 5.35):                                              # rails with what they shoot with
        z = on(x, 0.5)[1]
        y = b.skin.bottom(x, z)[0].y
        ship.add(box((x, y - 0.05, z), (0.09, 0.16, 1.5), "steel", 0.02), "pylons", "frame", "half", tile=True)
        ship.add(lathe([(0, z - 1.25), (0.05, z - 1.18), (0.095, z - 0.85), (0.10, z + 0.75), (0.07, z + 0.85), (0, z + 0.85)], 14, (x, y - 0.22, 0), ["orange", "orange", "dark", "steel", "dark"]), "pylons", "frame", "half", tile=True, limit=40)
        for a in (45, 135, 225, 315):
            d = Vector((math.cos(math.radians(a)), math.sin(math.radians(a)), 0))
            ship.add(beam(Vector((x, y - 0.22, z + 0.40)) + d * 0.09, Vector((x, y - 0.22, z + 0.78)) + d * 0.21, d.cross(Vector((0, 0, 1))), 0.12, 0.012, "dark", 0.9), "pylons", "frame", "half", tile=True)


def blades(ship):
    """Two below, leaning outwards, like the feet of a bird that strikes."""
    out, tip = Vector((0.62, -0.78, 0)).normalized(), 1.62
    n = Vector((out.y, -out.x, 0))
    root = Vector((ENGINE[0] + 0.25, ENGINE[1] - 0.72, 0))
    ks = ((0.0, 2.3, 6.5, 0.12), (0.45, 3.6, 6.9, 0.10), (0.8, 5.0, 7.6, 0.07), (1.0, 6.6, 8.25, 0.03))
    ends = [(root + out * tip * s + Vector((0, 0, f)), root + out * tip * s + Vector((0, 0, r)), n, t) for s, f, r, t in ks]
    b = Body(ship, kit.blade(ends, below=1.0))
    for side in ("side", "inner"):
        def on(s, share):
            f, r = (np.interp(s, [k[0] for k in ks], [k[i] for k in ks]) for i in (1, 2))
            p = root + out * tip * s + Vector((0, 0, f + (r - f) * share))
            return b.skin.hit(p + n * (3 if side == "side" else -3), n * (-1 if side == "side" else 1))
        for pts, w in ((((0.10, 0.14), (0.85, 0.16)), 0.03), (((0.42, 0.02), (0.42, 0.98)), 0.026), (((0.12, 0.70), (0.85, 0.66)), 0.04)):
            line = [on(pts[0][0] + (pts[1][0] - pts[0][0]) * t, pts[0][1] + (pts[1][1] - pts[0][1]) * t) for t in np.linspace(0, 1, 9)]
            b.lines.append(groove(thin([p for p in line if p], 0.0015), w, 0.028))
    b.done("blade", "frame", "both")
    b.forget()


def look():
    """What is painted where: red above on armour, wings and back, black on the rest; the claw's mark on both wings and on the engines."""
    from paint_raiders import canvas, claw_mark
    from surface import split
    body, wing = canvas(7.3, -9.8, 9.0, 2.6, -2.4), canvas(7.3, -9.8, 9.0, 2.6, -2.4)
    for s in (1, -1):
        body.area("top", "red", [(0, -8.3), (s * 0.30, -8.2), (s * 0.62, -6.4), (s * 0.30, -6.0), (0, -6.6)])
        body.area("top", "ochre", [(s * 0.72, 1.12), (s * 1.5, 1.12), (s * 1.5, 1.2), (s * 0.72, 1.2)])
        body.area("top", "red", [(s * 1.0, -4.4), (s * 1.6, -4.4), (s * 1.6, -0.5), (s * 1.0, -0.5)])
        body.area("top", "black", [(s * 1.6, -1.05), (s * 3.3, -1.05), (s * 3.3, -0.70), (s * 1.6, -0.70)])
        for k in range(6):                                              # one stroke for each that they brought down
            body.line("top", "bone", [(s * (1.86 + 0.11 * k), -1.75), (s * (1.90 + 0.11 * k), -1.48)], 0.035)
        for x, z, w, l in ((0.72, -0.65, 0.26, 0.8), (0.66, 4.55, 0.28, 1.0)):
            body.area("top", "vent", [(s * x - w / 2, z + l / 2 - 0.1), (s * x + w / 2, z + l / 2 - 0.1), (s * x + w / 2, z + l / 2), (s * x - w / 2, z + l / 2)])
        wing.area("top", "red", [(s * 2.4, -3), (s * 7.2, -8), (s * 7.2, 0), (s * 2.4, 6)])
        wing.area("top", "black", [(s * 5.62, -8), (s * 7.2, -8), (s * 7.2, 0), (s * 5.62, 0)])
        wing.area("top", "ochre", [(s * 5.54, -8), (s * 5.62, -8), (s * 5.62, 0), (s * 5.54, 0)])
        wing.area("top", "bare", [(s * 2.7, -0.7), (s * 3.55, -1.5), (s * 4.6, -2.9), (s * 5.6, -4.4), (s * 6.35, -5.7), (s * 6.85, -6.9), (s * 6.35, -5.25), (s * 5.6, -3.85), (s * 4.6, -2.2), (s * 3.55, -0.75), (s * 2.7, 0.1)])
        claw_mark(wing, "top", (s * 4.62, -0.55), 1.55, 0.45, s)
        claw_mark(body, "top", (s * 2.34, 3.35), 2.9, 0.42, s)          # across all plates of the engine
        body.area("top", "black", [(s * 1.4, 6.05), (s * 3.4, 6.05), (s * 3.4, 6.9), (s * 1.4, 6.9)])
        body.area("top", "ochre", [(s * 1.4, 5.97), (s * 3.4, 5.97), (s * 3.4, 6.05), (s * 1.4, 6.05)])
        split(body, "top", "joint", (min(s * 1.55, s * 3.1), 0.4, max(s * 1.55, s * 3.1), 6.7), int(300 + s), 0.34)
        wing.text("top", "ink", "07", (s * 3.35, 2.6), 0.42, 0, 0.17)
        wing.area("top", "vent", [(s * 3.93, 0.45), (s * 4.5, 0.45), (s * 4.5, 0.53), (s * 3.93, 0.53)])
        for corners in ((3.0, 0.0, 3.6, 4.0), (3.65, -0.8, 4.85, 1.9), (4.95, -3.0, 5.6, 0.0)):
            split(wing, "top", "joint", (min(s * corners[0], s * corners[2]), corners[1], max(s * corners[0], s * corners[2]), corners[3]), int(50 + 10 * corners[0] + s), 0.32)
            split(wing, "bottom", "joint", (min(s * corners[0], s * corners[2]), corners[1], max(s * corners[0], s * corners[2]), corners[3]), int(80 + 10 * corners[0]), 0.4)
        for corners in ((0.10, -6.4, 0.75, -4.4), (0.45, -0.4, 1.45, 1.2), (0.45, 1.2, 1.45, 3.9), (0.3, 3.9, 1.2, 6.2)):
            split(body, "top", "joint", (min(s * corners[0], s * corners[2]), corners[1], max(s * corners[0], s * corners[2]), corners[3]), int(120 + 7 * corners[1] + s), 0.28)
            split(body, "bottom", "joint", (min(s * corners[0], s * corners[2]), corners[1], max(s * corners[0], s * corners[2]), corners[3]), int(160 + 7 * corners[1]), 0.36)
    for view, seed in (("right", 210), ("left", 230)):
        body.area(view, "vent", [(-3.12, 0.16), (-3.05, 0.16), (-3.05, 0.36), (-3.12, 0.36)])
        body.area(view, "red", [(-5.6, 0.45), (-4.36, 0.62), (-2.0, 0.8), (-2.0, 1.6), (-5.6, 1.6)])
        body.area(view, "bone", [(-8.05, -0.34), (-6.45, -0.02), (-6.45, 0.05), (-8.05, -0.27)])
        for k in range(5):                                              # teeth along the beak
            z = -8.0 + 0.32 * k
            y = -0.50 + 0.075 * k
            body.area(view, "bone", [(z, y), (z + 0.26, y + 0.06), (z + 0.15, y - 0.19)])
        body.text(view, "bone", "SKUA", (-3.6, -0.14), 0.15)
        body.text(view, "bone", "07", (-1.0, 0.10), 0.34)
        body.text(view, "ink", "NO MERCY NO REFUNDS", (-5.1, 0.74), 0.045)
        for k, corners in enumerate(((-6.4, -0.6, -4.4, 0.3), (-4.4, -0.75, -0.4, 0.5), (-0.4, -0.75, 3.9, 0.55), (3.9, -0.6, 6.2, 0.5))):
            split(body, view, "joint", corners, seed + k, 0.26)
    return {"unit": 1.0, "body": body, "wing": wing, "wings": ("wing",), "red": ("shells", "back", "armour"), "plain": ("deck", "gun house", "blade", "yokes"), "stolen": 0.07,
            "engines": [(ENGINE, 8.6, 1.0)],
            "burnt": [((1.4, -0.45, -6.5), 0.55, 0.9), ((1.4, -0.45, -4.4), 0.5, 0.5), ((0.62, -0.16, -7.3), 0.30, 0.9), ((0.5, -0.52, -7.3), 0.30, 0.9), ((2.3, -0.1, 6.9), 1.7, 0.8), ((0, 0.1, 7.6), 0.8, 0.9)],
            "scars": [((-1.3, 0.42, 0.6), 0.34), ((2.75, 0.86, 3.6), 0.30), ((-4.35, 0.6, -0.9), 0.26), ((0.55, 0.75, 3.1), 0.22), ((-2.7, 0.85, -0.9), 0.24)]}


def build():
    from yard import Ship
    ship = Ship("skua")
    body = hull(ship)
    jaw(ship, body)
    hood(ship, body)
    yokes(ship, body)
    raider.back(ship, [(-1.95, 0.93, 0.36), (0.0, 0.96, 0.42), (2.2, 0.96, 0.42), (5.2, 0.80, 0.34), (7.1, 0.56, 0.20)], 8, 0.50)
    engines(ship)
    # guns in the cheeks
    cheek = loft([[(1.4 + a * w, -0.45 + c * h, z) for a, c in ((-1, 0.6), (-0.4, 1), (0.45, 1), (1, 0.45), (1, -0.5), (0.5, -1), (-1, -1))] for z, w, h in ((-4.55, 0.16, 0.17), (-4.2, 0.24, 0.26), (-2.2, 0.30, 0.34), (-0.9, 0.12, 0.20))])
    b = Body(ship, cheek, middle=(1.4, -0.45))
    b.open("side", -0.45, -3.2, 0.22, 0.8, 0.08, 95)
    b.ring(-3.85, 0.026, 0.03), b.ring(-2.35, 0.026, 0.03)
    b.done("gun house", "hull", "both", inside=[body])
    b.forget()
    raider.cannon(ship, (1.4, -0.45), -6.6, -4.5)
    wings(ship)
    blades(ship)
    body.forget()
    ship.look = look
    return ship


if __name__ == "__main__":
    import ship_yard
    ship_yard.main(build)
