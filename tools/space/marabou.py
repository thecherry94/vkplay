"""The raiders' heavy ship, 35 m: two jaws with a gap between them, shoulders like a bull, three engines, and what it took from others tied below. A marabou is a stork that lives on what is left over.

  blender --background --factory-startup -t 4 --python tools/space/marabou.py -- <out folder> [size=2048] [draft=1]

Fixed by the game: nose along -z, the middle at the origin; engines at x = +-7.4, y = -1.1, ending at z = 16.6, and one in the
middle at y = 0.2, ending at z = 17.4, each with a radius of 1.5; muzzles at (+-3.2, -1.6, -15). The same input gives the same files.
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

HULL = [(-10.6, 1.9, -0.25, 0.10, 1.15, 0.8, 1.45, 0.75, -1.70, 0.8, 1.45, -1.15),
        (-8.8, 3.7, -0.15, 0.12, 1.90, 1.2, 2.70, 1.25, -2.40, 1.4, 2.80, -1.70),
        (-2.5, 5.0, -0.05, 0.14, 2.75, 1.6, 3.70, 1.90, -2.90, 1.9, 3.90, -2.10),
        (5.5, 5.1, 0.00, 0.14, 2.90, 1.6, 3.80, 2.00, -2.90, 1.9, 3.90, -2.10),
        (11.5, 4.2, 0.10, 0.12, 2.50, 1.4, 3.10, 1.80, -2.30, 1.5, 3.10, -1.60),
        (15.2, 2.5, 0.20, 0.10, 2.35, 1.1, 1.75, 1.75, -1.95, 1.1, 1.75, -1.30)]
SIDE, MIDDLE = (7.4, -1.1), (0.0, 0.2)
chine = lambda q: float(np.interp(q, [k[0] for k in HULL], [k[2] for k in HULL]))


def hull(ship):
    b = Body(ship, loft([facets(HULL, k[0], 0.10) for k in HULL]), centre=True, plates=0.07, unit=1.7)
    for q in (-8.6, -4.6, 0.6, 5.6, 10.0, 13.2):
        b.ring(q)
    for q in (-6.7, -2.0, 3.2, 7.9):
        b.ring(q, 0.02, 0.024)
    for z0, z1 in ((-8.6, -4.6), (-4.6, 0.6), (0.6, 5.6), (5.6, 10.0), (10.0, 15.0)):
        for up in (0.24, -0.24):
            b.joint("side", [(chine(z0) + up, z0), (chine(z1) + up, z1)], 0.022, 0.028)
    for view, a, q, w, l, seed, slats in (("top", 2.55, 1.9, 1.0, 2.0, 11, 0), ("top", 2.45, 7.0, 0.9, 2.4, 12, 0), ("top", 1.9, 11.7, 0.8, 1.6, 0, 11), ("top", 2.5, 4.35, 0.9, 1.0, 0, 8), ("top", 2.2, -5.6, 0.7, 1.3, 13, 0),
                                          ("side", 0.95, -6.0, 0.55, 1.6, 0, 11), ("side", -1.0, -3.2, 0.8, 2.0, 14, 0), ("side", 0.95, -0.7, 0.6, 1.8, 15, 0), ("bottom", 0.0, -5.5, 1.4, 2.4, 16, 0), ("bottom", 1.2, 9.0, 1.0, 2.2, 0, 14), ("bottom", 0.0, 12.2, 1.2, 1.6, 17, 0)):
        b.open(view, a, q, w, l, 0.24 if seed else 0.14, seed, slats)
    for view, a, q, w, l in (("top", 1.9, -7.6, 0.6, 0.9), ("top", 3.3, -3.3, 0.5, 1.2), ("side", -0.8, 1.9, 0.9, 1.4), ("bottom", 2.5, 1.5, 1.2, 1.6), ("bottom", 2.2, -3.4, 0.9, 1.6)):
        b.lid(view, a, q, w, l)
    b.plate([(0.55, -9.9), (1.35, -9.5), (2.55, -7.2), (2.1, -6.6), (1.0, -7.4)], "top", low=0.2)
    b.plate([(2.0, -4.4), (3.3, -4.2), (3.75, -2.4), (3.6, -0.2), (2.1, -0.4)], "top", low=0.4)
    b.plate([(2.7, 5.75), (3.7, 5.75), (3.6, 9.4), (3.1, 9.85), (2.95, 8.6)], "top", low=0.4)
    b.plate([(0.45, -7.9), (0.42, -4.8), (1.55, -4.8), (1.05, -7.6)], "side")
    b.plate([(-0.42, -7.8), (-0.45, -4.7), (-1.6, -4.7), (-1.3, -7.2)], "side")
    b.plate([(0.9, -7.8), (2.3, -7.4), (2.9, -4.4), (1.1, -4.4)], "bottom")
    b.tool(loft([[(p[0] * 0.91, 0.2 + (p[1] - 0.2) * 0.91, q) for p in facets(HULL, 15.2)] for q in (13.9, 15.6)], "dark"), False)
    b.tool(loft([[(x, y, q) for x, y in ((-1.3, -1.25), (1.3, -1.25), (1.45, -0.2), (1.1, 0.72), (-1.1, 0.72), (-1.45, -0.2))] for q in (-11.5, -8.9)], "dark"), False)
    b.done("fuselage")
    for a, q in ((1.5, 14.0), (0.7, 14.4)):
        b.lay(kit.antenna(0.6, 0.4), "bottom", a, q - 0.6)
    b.lay(kit.antenna(1.0, 0.6), "bottom", 0, -7.6)
    for q in (-8.0, -3.4, 2.0, 6.8):
        b.lay(kit.lamp(0.035, 1.1, 0.03), "side", chine(q) + 0.02, q, "strip lamps")
    for k in range(7):
        b.lay(kit.grip(0.42, 0.07), "side", 1.45 - 0.33 * k, 2.4)
    b.lay(kit.lamp(0.16, 0.2, 0.08), "bottom", 0, -3.2, "beacon below")
    return b


def maw(ship):
    """Between the jaws: a ring that pulls at whatever drifts there, with a fire in its middle."""
    z = -8.95
    for r, w, q, stuff in ((1.02, 0.14, z - 0.35, "steel"), (0.78, 0.08, z - 0.15, "heat"), (0.52, 0.07, z - 0.05, "heat")):
        ship.add(lathe([(r - w, q), (r - 0.3 * w, q - 0.12), (r + 0.3 * w, q - 0.12), (r + w, q), (r + w, q + 0.12), (r - w, q + 0.12)], 32, (0, -0.28, 0), stuff), "maw", "frame", tile=True, limit=30)
    ship.add(lathe([(0.60, z - 0.02), (0.70, z - 0.02), (0.70, z + 0.02), (0.60, z + 0.02)], 32, (0, -0.28, 0), "light"), "maw lamp", "light", tile=True)
    ship.add(lathe([(0, z - 0.02), (0.34, z - 0.02), (0.34, z + 0.02), (0, z + 0.02)], 24, (0, -0.28, 0), "light"), "maw lamp", "light", tile=True)
    for k in range(9):
        a = 2 * math.pi * k / 9
        d = Vector((math.cos(a), math.sin(a), 0))
        o = Vector((0, -0.28, z - 0.3))
        ship.add(beam(o + d * 1.05, o + d * 0.42 + Vector((0, 0, -0.35)), (0, 0, -1), 0.16, 0.14, "steel", 0.4), "maw", "frame", tile=True)


def jaws(ship, body):
    """Two of them, each a wedge with teeth on its inner side and a gun below."""
    #        z      x in  x out  y mid  half high
    keys = [(-17.45, 2.15, 2.45, -0.75, 0.20), (-16.2, 1.75, 3.05, -0.62, 0.62), (-13.2, 1.55, 3.85, -0.42, 1.10), (-10.0, 1.45, 4.25, -0.25, 1.45), (-7.6, 1.6, 4.1, -0.15, 1.50)]
    def ring(z, i, o, y, h):
        w = o - i
        return [(x, yy, z) for x, yy in ((i, y - 0.45 * h), (i, y + 0.45 * h), (i + 0.22 * w, y + h), (i + 0.62 * w, y + 0.92 * h), (o, y + 0.16 * h), (o, y - 0.10 * h), (i + 0.66 * w, y - 0.86 * h), (i + 0.22 * w, y - h))]
    b = Body(ship, loft([ring(*k) for k in keys]), plates=0.06, middle=(2.7, -0.4), unit=1.6)
    for q in (-15.6, -13.0, -10.6):
        b.ring(q)
    b.ring(-11.8, 0.02, 0.024)
    b.open("top", 2.5, -12.4, 0.5, 1.3, 0.2, 31), b.open("side", 0.35, -10.0, 0.45, 1.4, 0.12, 0, 10), b.open("side", -0.75, -11.7, 0.5, 1.2, 0.18, 32)
    b.lid("top", 2.4, -14.5, 0.5, 0.9)
    b.plate([(2.0, -16.6), (2.7, -16.4), (3.25, -13.6), (2.95, -13.2), (2.1, -13.4)], "top", low=-1)
    b.plate([(1.95, -11.4), (3.4, -11.4), (3.7, -9.2), (2.0, -9.2)], "top", low=-1)
    for q in (-14.6,):
        w = b.at("side", -0.45, q)
        b.tool(moved(prism(rectangle(0.36, 0.8, 0.08), -0.10, 0.2, "heat"), frame(*w)), False)
        for d in (-0.2, 0.2):
            ship.add(moved(kit.thruster(0.11, 0.18), frame(*w) @ shift(0, d, -0.03)), "thrusters", "frame", "half", limit=40)
    b.done("jaw", "hull", "auto", inside=[body])
    b.forget()
    for k in range(6):                                                  # teeth, larger towards the rear
        q, s = -15.9 + 1.05 * k, 0.55 + 0.09 * k
        x = float(np.interp(q, [j[0] for j in keys], [j[1] for j in keys]))
        ship.add(loft([[(x + 0.18, -0.55 + 0.30 * s, q - 0.42 * s), (x + 0.18, -0.55 - 0.30 * s, q - 0.42 * s), (x + 0.18, -0.55 - 0.30 * s, q + 0.42 * s), (x + 0.18, -0.55 + 0.30 * s, q + 0.42 * s)],
                       [(x - 0.55 * s, -0.55 + 0.03, q + 0.20 * s), (x - 0.55 * s, -0.55 - 0.03, q + 0.20 * s), (x - 0.55 * s, -0.55 - 0.03, q + 0.30 * s), (x - 0.55 * s, -0.55 + 0.03, q + 0.30 * s)]], "metal"), "teeth", "frame", "half", limit=20)
    ship.add(pipe([(1.45, 0.45, -8.6), (1.5, 0.75, -9.6), (1.62, 0.62, -11.6), (1.7, 0.35, -12.8), (1.85, 0.2, -13.0)], 0.07, "rubber", 10, 0.3), "hoses", "frame", "half", tile=True)
    # the gun's house below each jaw
    c = lambda q, w, h: [(3.2 + a * w, -1.6 + u * h, q) for a, u in ((-1, 0.5), (-0.5, 1), (0.5, 1), (1, 0.5), (1, -0.5), (0.5, -1), (-0.5, -1), (-1, -0.5))]
    g = Body(ship, loft([c(-11.0, 0.42, 0.42), c(-10.4, 0.62, 0.62), c(-7.2, 0.72, 0.74), c(-5.0, 0.40, 0.5)]), middle=(3.2, -1.6), unit=1.6, plates=0.05)
    g.ring(-9.9), g.ring(-7.0)
    g.open("side", -1.6, -8.5, 0.5, 1.6, 0.18, 33), g.open("bottom", 3.2, -8.5, 0.5, 1.4, 0.12, 0, 10)
    g.done("gun house", "hull", "both", inside=[body])
    g.forget()
    raider.cannon(ship, (3.2, -1.6), -15.0, -10.9, 2.1)


def bridge(ship, body):
    """High on the shoulders: a hood with slits, and an eye that turns on top of it."""
    #        z     foot  half foot half top top
    keys = [(-7.0, 1.7, 0.9, 0.35, 2.05), (-5.7, 2.1, 1.55, 0.75, 3.45), (-3.4, 2.4, 1.75, 0.95, 4.15), (0.6, 2.6, 1.70, 0.90, 4.10), (2.4, 2.7, 1.20, 0.60, 3.45)]
    thing = loft([[(x, y, z) for x, y in ((0, t), (w1, t), (0.5 * (w1 + w0) + 0.12, 0.42 * f + 0.58 * t), (w0, f), (w0, f - 0.8), (-w0, f - 0.8), (-w0, f), (-0.5 * (w1 + w0) - 0.12, 0.42 * f + 0.58 * t), (-w1, t))] for z, f, w0, w1, t in keys])
    b = Body(ship, thing, centre=True, middle=(0, 2.8), unit=1.6, plates=0.06)
    raider.eyes(ship, b, [(3.05, -4.55, 0.22, 1.35), (3.28, -2.75, 0.22, 1.5), (3.30, -1.0, 0.22, 1.3)])
    raider.eyes(ship, b, [(0.36, -5.95, 0.42, 0.55)], "top")
    for q in (-3.6, -1.85, 0.7):
        b.joint("around", [(a, q) for a in np.arange(-6, 186.1, 2)], 0.024, 0.03)
    b.open("side", 3.1, 1.55, 0.5, 1.0, 0.18, 41)
    b.plate([(0.0, -5.1), (0.55, -4.9), (0.75, -2.2), (0.5, -1.3), (0.0, -1.2)], "top", low=2.5)
    b.done("hood", inside=[body])
    b.lay(joined([tube(0.42, 0.24, 24, (0, 0, -0.05), "dark", 0.05), kit.ball((0, 0, 0.32), (0.34, 0.34, 0.30), "steel", 24, 12), moved(tube(0.15, 0.10, 18, (0, 0, 0.28), "visor", 0.02), shift(0, 0, 0.34) @ Matrix.Rotation(math.radians(78), 4, "X"))]), "top", 0, -0.2, "sensors", limit=50)
    for a, q, h in ((0.55, 1.2, 1.0), (0.35, 1.7, 0.75), (0.15, 1.5, 0.9)):
        b.lay(pipe([(0, 0, -0.05), (0, -0.05, h * 0.6), (0, -0.2, h)], 0.028, "dark", 6), "top", a, q, "antennas")
    b.forget()


def engines(ship):
    raider.engine(ship, SIDE, 16.6, 1.8, 2.0, seed=8, petals=20, plates=[(20, 78, 3.4, 7.4, 2), (92, 150, 3.4, 6.2, 2), (20, 110, 7.9, 11.4, 3), (122, 158, 6.8, 9.8, 1), (-78, -22, 3.6, 8.6, 2), (-156, -90, 4.4, 9.4, 2), (40, 140, 11.8, 13.4, 3), (-140, -40, 10.2, 13.2, 3), (-30, 12, 9.4, 12.6, 1)])
    x, y = SIDE
    side = lambda r, z: [(x + r * 1.02 * math.cos(math.radians(a)) / math.cos(math.radians(22.5)), y + r * math.sin(math.radians(a)) / math.cos(math.radians(22.5)), z) for a in np.arange(22.5, 360, 45)]
    b = Body(ship, loft([side(1.55, -4.6), side(1.85, -2.0), side(2.02, 1.4), side(1.95, 3.3)]), middle=SIDE, unit=1.7, plates=0.07)
    b.tool(laid(prism(rectangle(12, 12), 0, 9), (Vector((x, y + 1.7, -4.2)), Vector((0, -0.75, -1.0))), (0, 1, 0)), False)
    b.tool(loft([side(1.38, -6), side(1.50, -2.0), side(1.50, 0.4)], "duct"), False)
    for q in (-0.6, 1.6):
        b.ring(q)
    b.joint("around", [(67, -3.0), (67, 3.2)]), b.joint("around", [(20, -1.6), (20, 3.2)], 0.022, 0.028), b.joint("around", [(115, -2.6), (115, 3.2)], 0.022, 0.028)
    b.open("top", x, 0.5, 1.0, 1.5, 0.14, 0, 9), b.open("side", y + 0.1, 0.5, 0.8, 1.6, 0.22, 52)
    b.plate([(x - 0.7, 1.75), (x + 0.7, 1.75), (x + 0.7, 2.7), (x + 0.45, 3.0), (x - 0.7, 3.0)], "top", low=-0.5)
    b.done("mouth", "hull", "auto")
    b.forget()
    raider.fan(ship, SIDE, 1.46, 0.3, 26)
    for a in (-1.0, -0.6, -0.2, 0.2, 0.6, 1.0):
        top = 0.95 if abs(a) > 0.8 else 1.25
        ship.add(beam((x + a, y + top, -3.45), (x + a, y - 1.25, -1.55), (0, -0.6, -1), 0.09, 0.26, "steel", 0.4), "teeth", "frame", "half", tile=True)
    raider.engine(ship, MIDDLE, 17.4, 12.2, 2.0, share="centre", seed=12, petals=20, plates=[(40, 140, 12.9, 14.3, 3), (-150, -30, 12.9, 14.2, 3)])


def shoulders(ship, body):
    """What carries the engines: a thick stub with plates on it, and struts below."""
    keys = [(-1.2, 0.35, -0.9), (0.6, 1.05, -1.75), (8.6, 1.10, -1.75), (11.2, 0.55, -1.2)]
    b = Body(ship, loft([[(x, y, z) for x, y in ((3.6, t + 0.15), (5.6, t), (6.6, t - 0.45), (6.6, l + 0.35), (5.6, l), (3.6, l))] for z, t, l in keys]), unit=1.7, plates=0.07)
    b.open("top", 5.15, 2.0, 0.8, 2.2, 0.26, 61), b.open("top", 5.15, 5.4, 0.8, 2.6, 0.26, 62), b.open("bottom", 5.0, 4.0, 0.8, 3.0, 0.22, 63)
    for q in (0.6, 3.6, 7.2, 9.4):
        b.joint("top", [(4.0, q), (6.6, q)])
        b.joint("bottom", [(4.0, q), (6.6, q)])
    b.done("deck", "hull", "auto", inside=[body])
    b.forget()
    for q in (0.0, 3.62, 7.1, 9.9):                                     # ribs over it, from the hull to the engine
        ship.add(loft([[(x, y + a, q + c) for a, c in ((-0.35, -h), (0.16, -h), (0.32, -0.55 * h), (0.32, 0.55 * h), (0.16, h), (-0.35, h))] for x, y, h in ((3.3, 2.05, 0.5), (4.6, 1.55, 0.36), (5.9, 1.0, 0.34), (6.7, 0.75, 0.40))]), "yokes", "hull", "both", limit=22)
    c = random.Random(3)
    for k in range(5):
        q = 1.2 + 1.75 * k + c.uniform(-0.2, 0.2)
        ship.add(pipe([(3.7, 1.75, q), (4.3, 1.75, q + 0.1), (5.4, 1.35, q + 0.3), (6.1, 0.8, q + 0.35), (6.3, 0.4, q + 0.35)], c.choice((0.07, 0.10, 0.12)), c.choice(("rubber", "copper", "rubber")), 10, 0.4), "hoses", "frame", "half", tile=True)


def claws(ship):
    b, on = raider.claw(ship, [(7.9, 3.2, 10.6, -0.9, 0.55), (8.9, 0.8, 8.4, -0.7, 0.48), (9.8, -2.2, 4.6, -0.35, 0.36), (10.6, -5.2, -0.4, 0.15, 0.20), (11.1, -7.6, -5.4, 0.55, 0.06)], unit=1.6, bites=[(9.4, 0.5, 0.9), (10.35, 0.36, 0.8)], plates=0.05)
    for view in ("top", "bottom"):
        b.joint(view, [on(x, 0.12) for x in (8.2, 8.9, 9.8, 10.6)], 0.03, 0.028)
        for x in (9.15, 10.1):
            b.joint(view, [on(x, s) for s in np.linspace(0.12, 1, 7)])
        b.joint(view, [on(x, 0.70) for x in (8.3, 8.9, 9.8, 10.5)], 0.04, 0.036)
    b.open("top", 9.6, 2.0, 0.55, 1.6, 0.14, 71), b.open("top", 8.75, 5.4, 0.5, 1.7, 0.12, 0, 12)
    b.plate([(9.25, 0.4), (9.95, -1.9), (10.05, -1.6), (10.0, 0.4), (9.35, 1.0)], "top", low=-3)
    b.done("wing", "hull", "auto")
    b.forget()
    ship.add(moved(kit.ball((0, 0, 0), (0.10, 0.10, 0.20), "light", 12, 8), shift(10.85, 0.38, on(10.85, 1.0)[1] + 0.05)), "tip lamp", "frame", "half", tile=True, limit=60)


def blades(ship):
    x, y = SIDE
    out = Vector((0.45, -0.90, 0)).normalized()
    n = Vector((out.y, -out.x, 0))
    root = Vector((x + 0.3, y - 1.5, 0))
    ends = [(root + out * 1.9 * s + Vector((0, 0, f)), root + out * 1.9 * s + Vector((0, 0, r)), n, t) for s, f, r, t in ((0, 5.6, 12.8, 0.22), (0.5, 8.4, 13.6, 0.17), (1.0, 13.0, 15.6, 0.05))]
    ship.add(kit.blade(ends, below=1.0), "blade", "frame", "both", limit=25)


def loot(ship, body):
    """Two containers from somebody else's ship, chained below the belly, and a cage of struts around them."""
    for z, lean in ((0.3, 0.03), (4.3, -0.04)):
        turn = Matrix.Translation((0.05, -3.55, z)) @ Matrix.Rotation(lean, 4, "Y") @ Matrix.Rotation(lean * 0.7, 4, "Z")
        ship.add(moved(box((0, 0, 0), (2.5, 1.35, 3.5), "paint", 0.05), turn), "loot", "hull", "centre")
        for x in np.arange(-1.05, 1.06, 0.30):                          # ribs of a container
            ship.add(moved(box((x, -0.69, 0), (0.13, 0.05, 3.3), "paint", 0.015), turn), "loot", "hull", "centre", limit=20)
        for q in np.arange(-1.55, 1.56, 0.31):
            for s in (1, -1):
                ship.add(moved(box((s * 1.265, 0, q), (0.05, 1.15, 0.14), "paint", 0.015), turn), "loot", "hull", "centre", limit=20)
        for sx in (1, -1):
            for sy in (1, -1):
                for sz in (1, -1):
                    ship.add(moved(box((sx * 1.17, sy * 0.60, sz * 1.70), (0.24, 0.24, 0.24), "steel", 0.03), turn), "tail", "frame", tile=True)
        for q in (-0.9, 0.9):                                           # straps
            ship.add(pipe([(1.75, -2.55, z + q), (1.42, -2.95, z + q), (1.36, -4.27, z + q), (0, -4.32, z + q), (-1.30, -4.27, z + q), (-1.42, -2.95, z + q), (-1.75, -2.55, z + q)], 0.05, "dark", 8, 0.12), "straps", "frame", tile=True)
    for q in (-2.1, 2.3, 6.7):
        for s in (1, -1):
            ship.add(beam((s * 2.6, -2.45, q), (s * 1.62, -4.15, q), (s, -0.6, 0), 0.26, 0.18, "steel", 0.7), "cage", "frame", tile=True)
        ship.add(box((0, -4.18, q), (3.3, 0.16, 0.26), "steel", 0.04), "cage", "frame", tile=True)


def look():
    """Red on armour, jaws, claws and back, black on the rest; the claw's mark across the shoulders, teeth along the jaws, and the containers in the colours of those who lost them."""
    from paint_raiders import canvas, claw_mark
    from surface import split
    body, wing = (canvas(11.6, -18.0, 17.9, 5.4, -4.9, 85.0) for _ in range(2))
    for s in (1, -1):
        body.area("top", "red", [(s * 1.4, -17.6), (s * 4.4, -17.6), (s * 4.4, -9.0), (s * 1.4, -9.0)])
        body.area("top", "bone", [(s * 1.4, -17.6), (s * 3.6, -17.6), (s * 3.6, -16.3), (s * 1.4, -16.3)])
        body.area("top", "black", [(s * 1.4, -13.1), (s * 4.4, -13.1), (s * 4.4, -11.75), (s * 1.4, -11.75)])
        body.area("top", "red", [(0, -6.0), (s * 1.7, -6.0), (s * 1.8, -3.55), (0, -3.55)])
        body.area("top", "red", [(s * 1.0, -4.6), (s * 5.2, -4.6), (s * 5.2, 0.5), (s * 1.0, 0.5)])
        body.area("top", "ochre", [(s * 1.8, 0.62), (s * 6.5, 0.62), (s * 6.5, 0.80), (s * 1.8, 0.80)])
        body.area("top", "ochre", [(s * 2.0, 9.85), (s * 6.5, 9.85), (s * 6.5, 10.0), (s * 2.0, 10.0)])
        body.area("top", "red", [(s * 5.4, 1.7), (s * 9.5, 1.7), (s * 9.5, 13.4), (s * 5.4, 13.4)])
        body.area("top", "black", [(s * 5.4, 11.7), (s * 9.5, 11.7), (s * 9.5, 13.6), (s * 5.4, 13.6)])
        claw_mark(body, "top", (s * 7.5, 7.3), 6.4, 0.42, s)
        claw_mark(body, "top", (s * 2.75, -10.35), 2.2, 0.42, s)
        body.text("top", "ink", "HANDS OFF", (s * 5.1, 1.15), 0.24)
        body.text("top", "ink", "NO STEP", (s * 3.3, 9.0), 0.20)
        for k in range(9):
            body.line("top", "bone", [(s * (6.3 + 0.24 * k), -1.5), (s * (6.38 + 0.24 * k), -0.95)], 0.075)
        for x, z, w, l in ((1.9, 11.7, 0.8, 1.6), (2.5, 4.35, 0.9, 1.0), (7.4, 0.5, 1.0, 1.5)):
            body.area("top", "vent", [(s * x - w / 2, z + l / 2 - 0.2), (s * x + w / 2, z + l / 2 - 0.2), (s * x + w / 2, z + l / 2), (s * x - w / 2, z + l / 2)])
        wing.area("top", "red", [(s * 7.6, -8), (s * 10.35, -8), (s * 10.35, 11), (s * 7.6, 11)])
        wing.area("top", "ochre", [(s * 10.35, -8), (s * 10.45, -8), (s * 10.45, 11), (s * 10.35, 11)])
        wing.text("top", "bone", "13", (s * 9.4, 3.9), 0.62, 0, 0.17)
        for i, corners in enumerate(((0.3, -8.6, 2.0, -6.7), (1.8, -8.0, 4.6, -4.6), (1.8, -4.6, 4.9, 0.6), (1.3, 0.6, 3.8, 5.6), (1.3, 5.6, 3.8, 10.0), (1.1, 10.0, 3.0, 13.2), (1.6, -15.6, 3.8, -13.0), (1.6, -11.8, 4.1, -9.0), (5.8, -3.0, 9.0, 3.2), (5.8, 3.4, 9.0, 7.4), (5.8, 7.9, 9.0, 13.2), (3.9, 0.6, 6.6, 9.4))):
            box_ = (min(s * corners[0], s * corners[2]), corners[1], max(s * corners[0], s * corners[2]), corners[3])
            split(body, "top", "joint", box_, 400 + 2 * i + (s > 0), 0.42, 0.018), split(body, "bottom", "joint", box_, 440 + i, 0.55, 0.018)
        split(wing, "top", "joint", (min(s * 8, s * 10.3), -3, max(s * 8, s * 10.3), 9), 470 + s, 0.45, 0.018)
    for view, seed in (("right", 500), ("left", 520)):
        body.area(view, "red", [(-17.6, -0.75), (-13.2, -0.42), (-9.0, -0.2), (-9.0, 1.7), (-17.6, 1.7)])
        body.area(view, "red", [(-6.5, 2.35), (2.6, 2.9), (2.6, 4.4), (-6.5, 4.4)])
        for k in range(9):                                              # teeth painted on the jaws, though there are real ones as well
            z = -16.4 + 0.72 * k
            y = -0.62 + 0.045 * k
            body.area(view, "bone", [(z, y), (z + 0.60, y + 0.04), (z + 0.33, y - 0.50 - 0.02 * k)])
        for r, layer in ((0.36, "bone"), (0.23, "ink")):                # and an eye
            body.spot(view, layer, (-14.4, 0.12), r)
        body.text(view, "bone", "13", (1.9, 0.95), 0.95)
        body.text(view, "bone", "MARABOU", (-5.6, -0.72), 0.42)
        body.text(view, "ink", "WE TAKE WHAT IS LEFT", (-3.0, 2.72), 0.13)
        body.text(view, "bone", "TERN LINES", (0.3, -3.35), 0.36)
        body.text(view, "ink", "MEDICAL - DO NOT DELAY", (4.3, -3.4), 0.20)
        for z, w, l in ((-6.0, 0.55, 1.6),):
            body.area(view, "vent", [(z + l / 2 - 0.2, 0.7), (z + l / 2, 0.7), (z + l / 2, 1.2), (z + l / 2 - 0.2, 1.2)])
        for i, corners in enumerate(((-8.6, -1.9, -4.6, 1.8), (-4.6, -2.2, 0.6, 2.2), (0.6, -2.2, 5.6, 2.2), (5.6, -2.1, 10.0, 2.1), (10.0, -1.6, 13.2, 1.8), (-15.6, -1.1, -13.0, 0.6), (-13.0, -1.5, -8.6, 1.0))):
            split(body, view, "joint", corners, seed + i, 0.42, 0.018)
    return {"unit": 1.7, "body": body, "wing": wing, "wings": ("wing",), "red": ("shells", "back", "armour"), "plain": ("gun house", "blade", "yokes"), "stolen": 0.10,
            "foreign": [("loot", -9, 2.3, (0.030, 0.071, 0.150)), ("loot", 2.3, 9, (0.43, 0.415, 0.37))],      # the colours of the player's side
            "engines": [(SIDE, 16.6, 2.0), (MIDDLE, 17.4, 2.0)],
            "burnt": [((3.2, -1.6, -14.8), 1.1, 0.9), ((3.2, -1.6, -10.9), 1.0, 0.5), ((3.4, -0.45, -14.5), 0.7, 0.9), ((7.4, -1.1, 13.4), 3.2, 0.8), ((0, 0.2, 15.0), 2.6, 0.9)],
            "scars": [((-3.2, 2.2, 3.0), 0.7), ((4.4, 1.6, -3.6), 0.6), ((-8.0, 0.85, 5.4), 0.7), ((3.0, 0.5, -13.6), 0.5), ((-1.2, 3.8, -2.6), 0.5), ((2.6, 2.3, 10.6), 0.6), ((-3.9, 0.9, -9.6), 0.5)]}


def build():
    from yard import Ship
    ship = Ship("marabou")
    body = hull(ship)
    maw(ship)
    jaws(ship, body)
    bridge(ship, body)
    shoulders(ship, body)
    raider.back(ship, [(2.1, 2.88, 0.95), (5.5, 2.90, 1.05), (11.5, 2.48, 0.95), (14.3, 2.38, 0.75)], 8, 1.05)
    engines(ship)
    claws(ship)
    blades(ship)
    loot(ship, body)
    body.forget()
    ship.look = look
    return ship


if __name__ == "__main__":
    import ship_yard
    ship_yard.main(build)
