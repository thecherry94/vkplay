"""Corvettes, about 150 m long, and the turret that they carry.
  blender --background --factory-startup --python tools/space/corvettes.py -- assets/models/space [preview=<mesh>]
writes corvettes.gltf and .bin: `caracara` (the raiders'), `osprey` (the Watch's), `goshawk` (Kestrel's) and `petrel` (the player's own), their turrets, and what is left of them. preview: also corvettes_preview.gltf, one of them to look at.
Nothing is baked, and it takes seconds. Where the turrets sit is said once more in assets/game/hulls/mounts.txt.
"""
import json
import math
import os
import random
import sys

import bpy
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import capital as c
from capital import ACCENT, ARMOUR, COIL, DARK, FINS, LAMP, MACHINE, MARKS, RED, SECOND, SHEET, STEEL, WINDOWS, Field, Hull, Ship, mount, nozzle, stuff
from kit import blade
from shapes import box, copy, frame, lathe, loft, mirrored, moved, pipe, prism, tube
from tiled import File, Materials, primitives_of, write

WATCH = stuff((0.50, 0.52, 0.55), (0.72, 0.73, 0.74), (0.030, 0.085, 0.30), (0.10, 0.12, 0.15), (0.25, 0.6, 1.0, 6.0))
KESTREL = stuff((0.27, 0.28, 0.285), (0.50, 0.50, 0.49), (0.62, 0.20, 0.022), (0.075, 0.08, 0.085), (1.0, 0.5, 0.14, 6.0))
PETREL = stuff((0.52, 0.51, 0.475), (0.034, 0.062, 0.145), (0.62, 0.19, 0.03), (0.10, 0.105, 0.115), (0.45, 1.0, 0.75, 5.0))       # the player's own, as his fighter is painted
RAIDERS = stuff((0.085, 0.083, 0.082), (0.215, 0.205, 0.19), (0.33, 0.026, 0.018), (0.15, 0.145, 0.14))

# Where turrets sit: place, and which way is out. The same in assets/game/hulls/mounts.txt.
MOUNTS = {"caracara": [((0, 11.1, 4.0), (0, 1, 0)), ((0, 9.9, 46.0), (0, 1, 0)), ((0, -8.9, -2.0), (0, -1, 0)), ((0, -9.2, 40.0), (0, -1, 0)),
                       ((25.2, 0.6, 14.0), (1, 0, 0)), ((-25.2, 0.6, 14.0), (-1, 0, 0))],
          "goshawk": [((0, 8.0, -53.0), (0, 1, 0)), ((0, 10.6, 38.0), (0, 1, 0)), ((0, -7.4, -50.0), (0, -1, 0)), ((0, -9.6, 26.0), (0, -1, 0)),
                      ((28.0, 0, 26.0), (1, 0, 0)), ((-28.0, 0, 26.0), (-1, 0, 0))]}


def both(ship, build):
    """Builds once for the right side and lays a mirror image of it on the left."""
    before = len(ship.things)
    build()
    ship.add([mirrored(t) for t in ship.things[before:]])


def step(ship, z0, z1, w0, w1, y0, y1, lean=0.35, stuff_=ARMOUR):
    """A storey of a tower, narrower above, with a leaning front."""
    d = (y1 - y0) * lean
    ship.add(loft([[(-w0, y0, z0), (w0, y0, z0), (w0, y0, z1), (-w0, y0, z1)], [(-w0, y0 + (y1 - y0) * 0.7, z0 + d * 0.7), (w0, y0 + (y1 - y0) * 0.7, z0 + d * 0.7), (w0, y0 + (y1 - y0) * 0.7, z1), (-w0, y0 + (y1 - y0) * 0.7, z1)],
                   [(-w1, y1, z0 + d), (w1, y1, z0 + d), (w1, y1, z1 - d * 0.6), (-w1, y1, z1 - d * 0.6)]], stuff_))


def gap_things(s, hull, sides, breaks_):
    """What one sees between the plates: along every seam pipes and blocks on the core, and small lamps."""
    for k in sides:
        for z in breaks_[1:-1]:
            a, b = hull.at(k, z, 0.06), hull.at(k, z, 0.94)
            n = hull.normal(k, z)
            low = -n * (hull.deep - 0.15)
            s.add(pipe([a + low, b + low], 0.13, STEEL, 6))
            for t in (0.22, 0.5, 0.78):
                p = a.lerp(b, t)
                s.add(moved(box((0, 0, 0.1), (0.5, 0.62, 0.45), s.chance.choice((DARK, STEEL, MACHINE)), 0.08), frame(p + low, n)))


def caracara():
    """Split prow with the long gun between, broad shoulders, a tower far back, two large engines: seen from afar a claw. Its plates are drawn, one by one."""
    s = Ship(11)
    chance = s.chance

    # the body: ten corners, five sides to the right of the middle
    def eight(w, top, bot, a, b):
        return [(0, top), (w * a, top), (w, top * b), (w, bot * b), (w * a, bot), (0, bot), (-w * a, bot), (-w, bot * b), (-w, top * b), (-w * a, top)]
    trunk = Hull(s, [(-24, 7.5, 5.2, -5.0, 0.55, 0.35), (-8, 11, 7.5, -6.8, 0.55, 0.3), (12, 13.5, 9.0, -7.6, 0.52, 0.3), (36, 14, 9.0, -7.8, 0.52, 0.32), (50, 12.5, 8.2, -7.0, 0.55, 0.35), (57, 10, 7.0, -6.0, 0.6, 0.4)], eight, 1.1)
    trunk.core()
    seams = [-24, -9.5, 13.5, 34, 57]

    def body_plates():
        for k in (1, 3):                                    # the slopes carry the drawing
            f = Field(trunk, k, -24, -9.5, cuts=(2.0, 0, 1.5, 0))
            f.lines(1.5), f.stripe(-20, -16.5), f.stripe(-15, -13.8), f.port(-12.6, 0.2)
            f = Field(trunk, k, -9.5, 13.5, cuts=(0, 3.0, 0, 1.5))
            f.lines(1.5, -8.5, 1), f.upper(1.5, 11.5, 0.10, 0.90, 1.4), f.vents(-4.6, 0.3, 6, 1.8), f.teeth(k == 3)
            f = Field(trunk, k, 13.5, 34, cuts=(3.0, 1.2, 0, 0))
            f.lines(1.5, 21), f.stripe(15.2, 18.6), f.stripe(19.6, 20.6), f.port(31.2, 0.4), f.hatch(27.2, -0.6), f.hatch(24.6, -0.6)
            f = Field(trunk, k, 34, 57, cuts=(1.2, 3.0, 2.0, 0))
            f.lines(1.5, 35, 42), f.vents(46.5, 0, 8, 2.4), f.upper(51.5, 55.2, 0.15, 0.85, 1.0), f.teeth(k == 1)
        for z0, z1 in ((-24, -9.5), (-9.5, 13.5), (13.5, 34), (34, 57)):
            f = Field(trunk, 2, z0, z1, cuts=(0.6,) * 4, stuff=SECOND, wide=0.35)
            f.lines(1.2)
        for k in (0, 4):
            for z0, z1, c in ((-24, -12, (0, 0, 0, 2.5)), (-12, 10, (0, 0, 0, 0)), (30 if k == 0 else 28, 57, (0, 0, 2.5, 0))):
                f = Field(trunk, k, z0, z1, cuts=c, wide=0.45)
                f.lines(1.5, None, None if z1 < 0 else z0 + 6), f.teeth(False)
                if z1 < 0:
                    f.stripe(z0 + 2.5, z0 + 5.5, -0.6)
        gap_things(s, trunk, (0, 1, 2, 3, 4), seams)
    both(s, body_plates)

    # two prongs with the long gun between them
    def claw(x, w, top, bot):
        return [(x - w, top * 0.55), (x - 0.1 * w, top), (x + w, top * 0.25), (x + w, bot * 0.30), (x + 0.2 * w, bot), (x - w, bot * 0.6)]

    def prongs():
        prong = Hull(s, [(-77, 5.2, 0.9, 0.6, -1.3), (-66, 6.2, 2.1, 2.2, -2.8), (-46, 7.6, 3.3, 4.2, -4.2), (-26, 8.6, 4.2, 5.6, -5.2), (-12, 9.4, 4.6, 6.4, -5.8)], claw, 0.7)
        prong.core()
        cut = [-77, -62, -43, -27, -13]
        for i, (z0, z1) in enumerate(zip(cut, cut[1:])):
            for k in (1, 3):                                # outer slopes, above and below
                f = Field(prong, k, z0, z1, cuts=(0, 1.8, 0, 1.2) if i % 2 else (1.4, 0, 1.6, 0), stuff=ACCENT if i in (0, 1) else ARMOUR, wide=0.40, gap=0.4)
                if i == 0:
                    f.lines(1.5, -70), f.port(-65.5, 0.0, 1.2)
                elif i == 1:
                    f.stripe(-58, -55.5, 0.7, SHEET), f.stripe(-54, -52.8, 0.7, SHEET), f.lines(1.5, -51), f.port(-45.6, 0, 1.4)
                elif i == 2:
                    f.lines(1.5), f.vents(-35, 0, 6, 1.4, 0.8), f.teeth()
                else:
                    f.lines(1.5, None, -21), f.upper(-20.5, -15, 0.12, 0.88, 1.0), f.hatch(-23, 0, 1.2, 1.8)
            for k in (0, 4):
                f = Field(prong, k, z0, z1, cuts=(0.5,) * 4, wide=0.3, gap=0.4)
                f.lines(1.5), f.teeth(True) if i % 2 else None
            f = Field(prong, 2, z0, z1, cuts=(0.3,) * 4, stuff=SECOND, rim=SECOND, wide=0.2, gap=0.4, sunk=0.1)
        for z0, z1 in ((-72, -60), (-44, -34), (-24, -15)):  # inside most lies open
            Field(prong, 5, z0, z1, cuts=(1.0,) * 4, stuff=SECOND, wide=0.3, gap=0.3).lines(1.0)
        for z in (-55, -50, -30):
            n = prong.normal(5, z)
            s.clump(prong.at(5, z, 0.5) - n * 0.7, n, (0, 0, 1), 4.0, 3.0, 0.7)
        s.lamps((3.0, 0.2, -60), (3.8, 0.2, -22), (-1, 0, 0), 9, RED, 0.2)
        gap_things(s, prong, (0, 1, 3, 4), cut)
    both(s, prongs)
    s.add(lathe([(0, -8), (2.1, -8), (2.1, -22), (1.5, -23), (1.5, -40), (1.15, -41), (1.15, -66), (1.45, -66.3), (1.45, -69), (0.62, -69), (0.6, -60), (0, -60)], 24, (0, 0, 0), STEEL))
    for k in range(13):
        z = -26 - 3.0 * k
        r = 2.05 - 0.028 * k
        s.add(lathe([(1.0, z), (r, z), (r, z - 0.9), (1.0, z - 0.9)], 12, (0, 0, 0), DARK), lathe([(1.0, z - 1.15), (r * 0.86, z - 1.15), (r * 0.86, z - 1.4), (1.0, z - 1.4)], 24, (0, 0, 0), COIL))
        s.add(pipe([(-1.0, r * 0.85, z - 0.4), (-1.0, r * 0.95, z - 3.4)], 0.11, STEEL, 6), pipe([(1.0, r * 0.85, z - 0.4), (1.0, r * 0.95, z - 3.4)], 0.11, SHEET, 6))
    for z in (-52, -37, -25):
        s.add(box((0, -1.9, z), (10.5, 0.8, 1.6), DARK, 0.15), box((0, 1.9, z), (10.5, 0.6, 1.2), DARK, 0.15))

    # shoulders: wedges that carry a turret each
    def shoulder():
        def wedge(d, t):
            return [(11.5, t * 0.8), (11.5 + d * 0.5, t), (11.5 + d, t * 0.42), (11.5 + d, -t * 0.42), (11.5 + d * 0.5, -t), (11.5, -t * 0.8)]
        w = Hull(s, [(-22, 1.4, 1.2), (-10, 7.0, 3.3), (4, 12.6, 5.2), (24, 13.2, 5.6), (36, 10.5, 4.8), (43, 6.0, 3.6)], wedge, 0.95)
        w.core()
        cut = [-22, -3.5, 19.5, 43]
        for k in (1, 3):
            f = Field(w, k, -22, -3.5, cuts=(0, 1.6, 0, 0), stuff=ACCENT, wide=0.5)
            f.lines(1.5, -13), f.stripe(-10, -7.6, 0.8, SHEET)
            f = Field(w, k, -3.5, 19.5, cuts=(1.0, 2.6, 0, 1.6))
            f.lines(1.5, None, 5), f.vents(9.0, 0.6, 7, 2.6), f.teeth(k == 1), f.port(15.8, 0.4, 2.0), f.stripe(-1.8, 1.4), f.stripe(2.2, 3.2)
            f = Field(w, k, 19.5, 43, cuts=(1.6, 0, 3.0, 0))
            f.lines(1.5, 29), f.upper(21, 28, 0.12, 0.90, 1.6), f.hatch(37.5, 0), f.port(33.2, 0.2, 1.7)
        for k in (0, 4):
            for z0, z1 in ((-3.5, 19.5), (19.5, 43)):
                Field(w, k, z0, z1, cuts=(0.8,) * 4, wide=0.45).lines(1.5)
        for z0, z1 in ((-22, -4), (-4, 7.8), (20.2, 43)):
            f = Field(w, 2, z0, z1, cuts=(0.5,) * 4, stuff=SECOND, wide=0.35)
            f.lines(1.2)
        gap_things(s, w, (0, 1, 3, 4), cut)
        s.add(loft([[(x, y, z) for x, y in ((24.4, 1.7), (26.0, 1.2), (26.0, -1.2), (24.4, -1.7))] for z in (21.5, 32)], ACCENT))
        # fins that shed heat, behind it
        for k in range(9):
            y, e = -3.2 + 0.8 * k, abs(k - 4) * 0.5
            s.add(loft([[(11, y + t, 38), (20.5 - e, y + t, 42), (19.5 - e, y + t, 54), (11, y + t, 55)] for t in (-0.06, 0.06)], FINS))
        s.add(pipe([(12, 3.9, 40), (18.5, 3.9, 43), (18.5, 3.9, 53), (12, 3.9, 55)], 0.22, STEEL, 8), pipe([(12, -4.1, 40), (18.5, -4.1, 43), (18.5, -4.1, 53), (12, -4.1, 55)], 0.22, SHEET, 8))
        mount(s, Vector(MOUNTS["caracara"][4][0]) - Vector((0.9, 0, 0)), (1, 0, 0))
        s.add(moved(lathe([(0, -3.0), (5.0, -3.0), (4.3, 0.0), (0, 0.0)], 8, (0, 0, 0), SHEET, math.pi / 8), frame((24.2, 0.6, 14), (1, 0, 0))))
    both(s, shoulder)

    # engines
    def engine():
        def ring(r):
            return [(9.2 + r * math.cos(math.pi * (k + 0.5) / 5), 0.2 + r * math.sin(math.pi * (k + 0.5) / 5)) for k in range(10)]
        e = Hull(s, [(38, 4.6), (46, 6.9), (58, 7.0), (63, 6.0)], ring, 0.9)
        e.core()
        for k in range(10):
            f = Field(e, k, 40, 49.5, cuts=(0.8, 0, 0, 0.8), wide=0.35, gap=0.35)
            f.lines(1.3)
            f = Field(e, k, 49.5, 63, cuts=(0, 0.9, 0.9, 0), stuff=ACCENT if k in (1, 8) else ARMOUR, wide=0.35, gap=0.35)
            f.vents(55.5, 0, 7, 1.6, 0.8) if k % 2 else f.lines(1.3)
        gap_things(s, e, range(10), [40, 49.5, 63])
        s.add(nozzle((9.2, 0.2), 63.5, 73.5, 5.2, 6.2, 22))
        s.add(nozzle((3.0, -4.6), 56.5, 62.5, 1.7, 2.1, 14), nozzle((3.0, 5.0), 56.5, 62.5, 1.7, 2.1, 14))
        lean = Matrix.Rotation(math.radians(-28), 4, "Z")
        fin = Matrix.Translation((11.5, 4.6, 40)) @ lean
        s.add(moved(blade([((0, 0, 0), (0, 0, 17), (1, 0, 0), 0.75), ((0, 13, 13), (0, 13, 20), (1, 0, 0), 0.28)], SHEET), fin))
        for x in (0.62, -0.62):                             # a field of its own on each side of the fin
            s.add(moved(loft([[(x * q * (1 - 0.045 * y), y, z) for y, z in ((1.5, 4.5), (1.5, 14.5), (10.5, 17.2), (10.5, 13.0))] for q in (0.6, 1.16)], ACCENT), fin))
        s.add(moved(blade([((0, 0, 0), (0, 0, 14), (1, 0, 0), 0.6), ((0, -9, 10), (0, -9, 16), (1, 0, 0), 0.25)], SHEET), Matrix.Translation((11.5, -4.4, 42)) @ Matrix.Rotation(math.radians(32), 4, "Z")))
        s.lamp(Vector((11.5, 4.6, 57)) + lean.to_3x3() @ Vector((0, 13.05, 0)), (0.47, 0.88, 0), RED, 0.4)
    both(s, engine)
    s.add(box((0, 0, 57.5), (9, 6, 3), MACHINE, 0.3))

    # the tower
    step(s, 14, 40, 6.6, 6.0, 8.4, 11.6)
    step(s, 18, 37, 4.8, 4.2, 11.6, 14.4, 0.5, SECOND)
    step(s, 19.5, 33, 6.4, 5.4, 14.6, 17.4, 0.75, SHEET)
    s.add(box((0, 14.5, 27), (7.5, 0.5, 11), DARK, 0.1))
    n = Vector((0, 2.1, -2.8)).normalized()
    s.window_row(Vector((0, 16.0, 20.5)) + n * 0.12, (-1, 0, 0), n, 7, 1.25, 0.95, 0.22, 0.0)
    s.rail((-5.0, 17.4, 22.4), (-5.0, 17.4, 31), (0, 1, 0)), s.rail((5.0, 17.4, 22.4), (5.0, 17.4, 31), (0, 1, 0)), s.rail((-5.0, 17.4, 31), (5.0, 17.4, 31), (0, 1, 0))
    for side in (1, -1):
        r = (0, 0, -side)
        s.window_row((side * 6.18, 15.7, 27.5), r, (side, 0.12, 0), 5, 1.15, 0.85, 0.5, 0.3)
        s.window_row((side * 6.62, 9.9, 28), r, (side, 0, 0), 9, 1.15, 0.85, 0.6, 0.45)
        s.window_row((side * 4.72, 12.9, 28.5), r, (side, 0.05, 0), 6, 1.0, 0.7, 0.6, 0.5)
        s.add(tube(0.55, 2.2, 14, (side * 3.2, 17.9, 26), STEEL))
        s.rail((side * 7.2, 9.1, 15), (side * 7.2, 9.1, 39), (0, 1, 0))
    s.add(moved(lathe([(0, 0), (0.55, 0), (0.38, 5), (0.22, 5.2), (0.12, 10), (0, 10)], 10, (0, 0, 0), STEEL), frame((0, 17.2, 29), (0, 1, 0))), box((0, 21.8, 29), (5.2, 0.18, 0.18), STEEL), box((0, 23.4, 29), (3.0, 0.14, 0.14), STEEL), box((0, 20.2, 28.4), (2.4, 0.9, 0.3), DARK, 0.08))
    s.lamp((0, 27.1, 29), (0, 1, 0), RED, 0.35)
    for x, z, h in ((-3.6, 30, 4.5), (3.9, 29, 3.4), (2.0, 24, 2.2), (-1.8, 24.5, 2.8)):
        s.add(moved(lathe([(0, 0), (0.12, 0), (0.05, h), (0, h)], 6, (0, 0, 0), STEEL), frame((x, 17.3, z), (0, 1, 0))))
    s.add(moved(lathe([(0, 0), (0.4, 0.05), (1.5, 0.75), (1.55, 0.72), (0.4, -0.05), (0, -0.05)], 20, (0, 0, 0), SHEET), frame((3.4, 18.6, 31.5), (0.3, 0.6, 0.7))), box((3.4, 17.8, 31.7), (0.4, 1.4, 0.4), STEEL))

    # turrets, and sockets below them
    for place, out in MOUNTS["caracara"][:4]:
        p, o = Vector(place), Vector(out)
        s.add(moved(lathe([(0, -3.2), (5.4, -3.2), (4.4, -0.7), (0, -0.7)], 8, (0, 0, 0), SHEET, math.pi / 8), frame(p, o)))
        mount(s, p - o * 0.9, o)

    # a hatch for boats in the belly, open, with light in it
    for x in (-1, 1):
        s.add(box((x * 5.4, -8.1, 19), (1.2, 1.6, 17), SHEET, 0.2))
    for z in (10.6, 27.4):
        s.add(box((0, -8.1, z), (12, 1.6, 1.2), SHEET, 0.2))
    for k in range(5):
        s.add(box((-4.6, -7.9, 13 + 3 * k), (0.25, 0.25, 1.8), LAMP), box((4.6, -7.9, 13 + 3 * k), (0.25, 0.25, 1.8), LAMP))

    # windows low on the sides, marks, lamps
    up = Vector((0, 1, 0))
    for side in (1, -1):
        for z, many in ((-17, 4), (0, 3)):
            p, q = trunk.at(2, z, 0.5), trunk.normal(2, z)
            s.window_row((side * (p.x + 0.12), p.y, z), (0, 0, -side), (side * q.x, q.y, q.z), many, 1.1, 0.8, 0.5, 0.35)
        s.lamps((side * 4.4, 5.75, -23), (side * 6.9, 9.35, 9), (0, 1, 0), 6, LAMP, 0.18)
        s.sign("skull", (side * 6.68, 9.9, 18.8), (0, 0, -side), up, 2.2)
        s.sign("notice:DANGER", (side * 6.70, 9.9, 36.6), (0, 0, -side), up, 0.8)
        s.sign("word:AIRLOCK 1", (side * 6.70, 10.9, 36.6), (0, 0, -side), up, 0.45)
        s.sign("word:CARACARA", (side * 26.05, 0, 26.8), (0, 0, -side), up, 1.5)
    return s


def goshawk(names, badge, number):
    """A hammer: a broad head with the guns, a neck, a long body with the bridge far forward, and an engine on each side on two arms. For whoever keeps the peace: clean, every plate in its place."""
    s = Ship(23)

    def eight(w, top, bot, a, b):
        return [(0, top), (w * a, top), (w, top * b), (w, bot * b), (w * a, bot), (0, bot), (-w * a, bot), (-w, bot * b), (-w, top * b), (-w * a, top)]
    head = Hull(s, [(-76, 9.0, 2.4, -2.2, 0.72, 0.30), (-66, 14.5, 4.6, -4.2, 0.62, 0.28), (-50, 15.5, 5.6, -5.0, 0.58, 0.30), (-39, 12.0, 5.2, -4.8, 0.60, 0.34)], eight, 1.0)
    trunk = Hull(s, [(-40, 7.2, 4.6, -4.4, 0.6, 0.4), (-28, 8.0, 5.6, -5.2, 0.6, 0.4), (-12, 11.0, 7.6, -6.6, 0.58, 0.36), (12, 12.0, 8.2, -7.2, 0.56, 0.34), (40, 11.6, 8.0, -7.0, 0.56, 0.36), (56, 8.6, 6.2, -5.6, 0.62, 0.42)], eight, 1.1)
    head.core(), trunk.core()
    cut_h, cut_t = [-76, -63, -39], [-39, -26, -8, 14, 34, 56]

    def head_plates():
        for k in (1, 3):
            f = Field(head, k, -76, -63, cuts=(1.0, 0, 1.6, 0), stuff=ACCENT)
            f.lines(1.5), f.stripe(-73, -71.6, 0.5, SHEET)
            f = Field(head, k, -63, -39, cuts=(0, 3.0, 0, 1.4))
            f.lines(1.5, None, -54), f.stripe(-61.5, -58.5), f.vents(-49, 0, 6, 2.2), f.port(-43.2, 0.2, 1.8), f.teeth(k == 1)
        for k in (0, 4):
            Field(head, k, -76, -61, cuts=(0, 0, 1.4, 1.4), wide=0.45).lines(1.5)
            f = Field(head, k, -45.5, -39, cuts=(0, 0, 1.2, 0), wide=0.45)
            f.lines(1.5)
            f = Field(head, k, -61, -45.5, b0=0.42, cuts=(0.8, 0.8, 0, 0), wide=0.40)
            f.lines(1.5), f.teeth(False)
        for z0, z1 in ((-76, -63), (-63, -39)):
            Field(head, 2, z0, z1, cuts=(0.4,) * 4, stuff=SECOND, wide=0.35).lines(1.2)
        gap_things(s, head, (0, 1, 2, 3, 4), cut_h)
        # the bow: a grating with two lamps, and tubes for missiles below them
        s.add(box((4.4, 0.1, -76.2), (6.6, 2.6, 1.2), DARK, 0.25), box((2.6, 0.5, -76.9), (1.8, 0.7, 0.3), LAMP, 0.08))
        for q in range(3):
            s.add(lathe([(0.45, -77.0), (0.62, -77.0), (0.62, -75.5), (0.45, -75.5)], 14, (4.6 + 1.35 * q, -0.45, 0), STEEL))
    both(s, head_plates)

    def body_plates():
        for k in (1, 3):
            f = Field(trunk, k, -39, -26, cuts=(1.0, 0, 1.0, 0), wide=0.45)
            f.lines(1.5), f.hatch(-32.5, 0, 1.4, 2.0)
            f = Field(trunk, k, -26, -8, cuts=(0, 2.0, 0, 1.4))
            f.lines(1.5, None, -18), f.upper(-17, -10, 0.12, 0.88, 1.2), f.port(-21.5, 0, 1.6)
            f = Field(trunk, k, -8, 14, cuts=(1.4, 1.4, 1.4, 1.4), stuff=ACCENT)
            f.lines(1.5), f.stripe(9.4, 12.6, 0.6, SHEET), f.stripe(6.6, 7.6, 0.6, SHEET)
            f = Field(trunk, k, 14, 34, cuts=(1.0, 1.0, 1.0, 1.0))
            f.lines(1.5, None, 20), f.vents(26, 0, 9, 2.4), f.teeth(k == 1)
            f = Field(trunk, k, 34, 56, cuts=(1.0, 2.0, 2.4, 0))
            f.lines(1.5), f.hatch(39.5, 0.2), f.hatch(43, 0.2), f.port(50, 0, 1.6)
        for z0, z1 in ((-39, -26), (-26, -8), (-8, 14), (14, 34), (34, 56)):
            f = Field(trunk, 2, z0, z1, cuts=(0.5,) * 4, stuff=SECOND, wide=0.35)
            f.lines(1.2)
        for k in (0, 4):
            for z0, z1 in ((-39, -26), (-26, -14 if k == 0 else 2), (2, 20)) if k == 4 else ((-39, -26), (-26, -14), (18, 32)):
                f = Field(trunk, k, z0, z1, cuts=(0, 0.9, 0.9, 0.9), wide=0.45)
                f.lines(1.5), f.teeth(False)
            Field(trunk, k, 44 if k == 0 else 32, 56, cuts=(0, 0, 2.0, 0), wide=0.45).lines(1.5)
        gap_things(s, trunk, (0, 1, 2, 3, 4), cut_t)
        # cooling fins along the back
        for q in range(7):
            z = 19.4 + 1.9 * q
            s.add(loft([[(1.2, 8.2, z + t), (5.6, 8.2, z + t), (4.6, 9.7, z + 0.7 + t), (1.2, 10.0, z + 0.7 + t)] for t in (-0.08, 0.08)], FINS))
    both(s, body_plates)

    # an engine on two arms
    def side():
        def ring(r):
            return [(21.5 + r * math.cos(math.pi * (k + 0.5) / 4), r * math.sin(math.pi * (k + 0.5) / 4)) for k in range(8)]
        e = Hull(s, [(-12, 2.0), (-6, 4.4), (8, 5.6), (40, 5.8), (56, 5.6), (61, 5.0)], ring, 0.85)
        e.core()
        cut = [-12, 3, 22, 41, 61]
        for k in range(8):
            out = k in (7, 3)                               # straight out, and straight in: corners between 7 and 0
            f = Field(e, k, -12, 3, cuts=(0, 0.9, 0, 0.9), stuff=ACCENT if k in (0, 1, 2) else ARMOUR, wide=0.35, gap=0.35)
            f.lines(1.4)
            if k == 7:
                Field(e, k, 3, 20.6, cuts=(0.8,) * 4, wide=0.4, gap=0.35).lines(1.4), Field(e, k, 31.4, 41, cuts=(0.8,) * 4, wide=0.4, gap=0.35).lines(1.4)
            else:
                f = Field(e, k, 3, 22, cuts=(0.9, 0, 0.9, 0), wide=0.4, gap=0.35)
                f.lines(1.4, None, 12 if k in (0, 6) else None)
                if k in (0, 6):
                    f.vents(17, 0, 5, 1.7), f.stripe(4.6, 7.0)
                f = Field(e, k, 22, 41, cuts=(0, 0.9, 0, 0.9), wide=0.4, gap=0.35)
                f.lines(1.4)
                if k == 1:
                    f.upper(26, 37, 0.12, 0.88, 1.0)
            f = Field(e, k, 41, 61, cuts=(0.9, 0, 0, 0.9), wide=0.4, gap=0.35, stuff=ARMOUR if k % 2 else SECOND)
            f.vents(51, 0, 8, 1.8) if k % 2 == 0 and not out else f.lines(1.4)
        gap_things(s, e, range(8), cut)
        s.add(nozzle((21.5, 0), 61.5, 71.5, 4.3, 5.3, 20))
        for z0, z1 in ((8, 19), (40, 51)):                  # the arms: a wing with a pipe in front and behind
            s.add(loft([[(x, y * t, z) for z, y in ((z0 + d, 0.2), (z0 + 1.2 + d, 1), (z1 - 1.2 - d, 1), (z1 - d, 0.2), (z1 - 1.2 - d, -1), (z0 + 1.2 + d, -1))] for x, t, d in ((9.5, 2.6, 0), (17.5, 1.7, 1.2))], ARMOUR))
            s.add(box((13.3, 0, (z0 + z1) / 2), (3.0, 5.0, 4.6), SHEET, 0.4))
            for y in (1.1, -1.1):
                s.add(pipe([(9.0, y, z0 - 0.4), (17.6, y * 0.8, z0 + 0.9)], 0.30, STEEL, 10), pipe([(9.0, y, z1 + 0.4), (17.6, y * 0.8, z1 - 0.9)], 0.24, SECOND, 10))
        mount(s, Vector((27.1, 0, 26)), (1, 0, 0))
        s.add(moved(lathe([(0, -2.6), (5.0, -2.6), (4.3, 0.0), (0, 0.0)], 8, (0, 0, 0), SHEET, math.pi / 8), frame((27.0, 0, 26), (1, 0, 0))))
        # a place for boats in the flank: a mouth with light in it
        for y in (3.3, -3.3):
            s.add(box((11.5, y, -1), (3.0, 0.9, 15), SHEET, 0.2))
        for z in (-8.6, 6.6):
            s.add(box((11.5, 0, z), (3.0, 7.2, 0.9), SHEET, 0.2))
        s.add(box((11.2, 0, -1), (1.6, 5.6, 14.0), DARK))
        for q in range(4):
            s.add(box((12.15, 2.55, -6.4 + 3.6 * q), (0.25, 0.22, 2.4), LAMP))
        s.add(moved(blade([((0, 0, 0), (0, 0, 13), (1, 0, 0), 0.6), ((0, 8, 9), (0, 8, 15), (1, 0, 0), 0.25)], ACCENT), Matrix.Translation((21.5, 5.0, 43)) @ Matrix.Rotation(math.radians(-14), 4, "Z")))
        s.lamp((23.5, 12.9, 56), (0.24, 0.97, 0), RED, 0.35)
    both(s, side)
    s.add(nozzle((0, 0.4), 56.5, 64.5, 3.2, 4.0, 18))

    # the bridge, forward on the body
    step(s, -14, 17, 6.0, 5.4, 7.2, 10.4, 0.6)
    step(s, -10, 12, 4.8, 4.0, 10.4, 13.0, 0.8, SECOND)
    step(s, -9, 7, 6.2, 5.0, 13.1, 15.9, 0.85, SHEET)
    n = Vector((0, 2.38, -2.8)).normalized()
    s.window_row(Vector((0, 14.5, -7.75)) + n * 0.12, (-1, 0, 0), n, 7, 1.2, 0.95, 0.2, 0.0)
    up = Vector((0, 1, 0))
    for side_ in (1, -1):
        r = (0, 0, -side_)
        s.window_row((side_ * 5.98, 14.2, 1), r, (side_, 0.2, 0), 5, 1.15, 0.85, 0.5, 0.25)
        s.window_row((side_ * 6.02, 8.7, 2), r, (side_, 0, 0), 10, 1.15, 0.85, 0.6, 0.35)
        s.window_row((side_ * 4.72, 11.6, 3), r, (side_, 0.12, 0), 6, 1.0, 0.7, 0.6, 0.4)
        p, q = trunk.at(2, -17, 0.5), trunk.normal(2, -17)
        s.window_row((side_ * (p.x + 0.12), p.y, -17), r, (side_ * q.x, q.y, q.z), 6, 1.1, 0.8, 0.5, 0.35)
        s.rail((side_ * 4.7, 15.9, -5.6), (side_ * 4.7, 15.9, 5), up)
        s.lamps((side_ * 5.2, 5.75, -60), (side_ * 5.2, 5.5, -41), (0, 1, 0), 5, LAMP, 0.18)
        out = 21.5 + 5.8 * math.cos(math.pi / 8)
        s.sign(names[0], (side_ * (out + 0.06), 0, 12.0), r, up, 1.9)
        s.sign(badge, (side_ * 6.03, 8.7, 12.6), r, up, 1.7)
        s.sign(number, (side_ * (out + 0.06), 0, 36.2), r, up, 1.7)
        s.sign("notice:RESCUE", (side_ * 6.05, 8.4, -8.2), r, up, 0.8)
    s.rail((-4.7, 15.9, 5), (4.7, 15.9, 5), up)
    s.add(moved(lathe([(0, 0), (0.55, 0), (0.38, 4), (0.22, 4.2), (0.12, 8), (0, 8)], 10, (0, 0, 0), STEEL), frame((0, 15.7, 3), (0, 1, 0))), box((0, 19.6, 3), (4.6, 0.18, 0.18), STEEL), box((0, 18.4, 2.5), (2.8, 1.0, 0.3), DARK, 0.08))
    s.lamp((0, 23.6, 3), (0, 1, 0), RED, 0.35)
    for x in (-3.2, 3.2):
        s.add(moved(lathe([(0, 0), (0.4, 0.05), (1.3, 0.65), (1.35, 0.62), (0.4, -0.05), (0, -0.05)], 20, (0, 0, 0), SHEET), frame((x, 17.0, 5.4), (x * 0.1, 0.8, 0.6))), box((x, 16.4, 5.6), (0.35, 1.2, 0.35), STEEL))
    for place, o in MOUNTS["goshawk"][:4]:
        p, o = Vector(place), Vector(o)
        s.add(moved(lathe([(0, -3.2), (5.2, -3.2), (4.3, -0.7), (0, -0.7)], 8, (0, 0, 0), SHEET, math.pi / 8), frame(p, o)))
        mount(s, p - o * 0.9, o)
    return s


def ball():
    s = Ship(5)
    c.turret(s)
    return s


def livery(out, key, stuffs):
    """The materials of a people, each under a name of its own."""
    for k, what in stuffs.items():
        out.stuff((key, k), (f"{key} {what[0]}", *what[1:]), "hull", "hull")


# The same as big_piece in src/game/sim/world.h.
ROWS, ASIDE = (-54, -18, 17, 52), 9


def burnt_numbers(out):
    return {k: out.numbers[("burnt", DARK if RAIDERS[k][6] else k)] for k in RAIDERS}          # no lamp is on any more


def looking(place, out):
    """Where a turret stands that looks ahead over its deck."""
    fwd, o = (Vector((0, 0, -1)) + Vector(out) * 0.12).normalized(), Vector(out).normalized()
    right = fwd.cross(o).normalized()
    m = Matrix((right, right.cross(fwd), -fwd)).transposed().to_4x4()
    m.translation = Vector(place)
    return m


def finish(folder, preview):
    file, out = File(), Materials()
    livery(out, "raiders", RAIDERS)
    livery(out, "watch", WATCH), livery(out, "kestrel", KESTREL), livery(out, "petrel", PETREL)
    livery(out, "burnt", {k: (name, tuple(0.22 * x + 0.004 for x in colour), metal, 1.0, *rest) for k, (name, colour, metal, _, *rest) in RAIDERS.items()})
    out.put(MARKS, {"name": "hull marks", "alphaMode": "MASK", "alphaCutoff": 0.5, "pbrMetallicRoughness": {"baseColorTexture": out.picture("hull/marks_base.png", "hull marks base"), "metallicFactor": 0, "roughnessFactor": 0.6}})
    out.put("dark " + MARKS, {"name": "hull marks dark", "alphaMode": "MASK", "alphaCutoff": 0.5, "pbrMetallicRoughness": {"baseColorTexture": out.picture("hull/marks_base.png", "hull marks base"), "baseColorFactor": [0.03, 0.045, 0.09, 1], "metallicFactor": 0, "roughnessFactor": 0.5}})
    out.put(WINDOWS, {"name": "hull windows", "pbrMetallicRoughness": {"baseColorFactor": [0.01, 0.012, 0.015, 1], "metallicFactor": 0, "roughnessFactor": 0.08},
                      "emissiveTexture": out.picture("hull/windows_glow.png", "hull windows glow"), "emissiveFactor": [1, 1, 1], "extensions": {"KHR_materials_emissive_strength": {"emissiveStrength": 4.0}}})

    def numbers(key):
        return {**{k: out.numbers[(key, k)] for k in RAIDERS}, MARKS: out.numbers[MARKS], WINDOWS: out.numbers[WINDOWS]}
    # Pieces take each other's place, so all of them have the same materials: a crumb of what one lacks lies inside of it.
    def breaks_into(name, ship):
        for i, things in enumerate(ship.pieces(ROWS, ASIDE, 45)):
            crumbs = [box((0, 0, 0), (0.05, 0.05, 0.05), stuff_) for stuff_ in RAIDERS]
            file.mesh(f"wreck_{name}_{i}", primitives_of(file, things + crumbs, [], burnt_numbers(out), RAIDERS, needs=list(RAIDERS), limit=32))

    ship = caracara()
    file.mesh("caracara", ship.primitives(file, numbers("raiders"), RAIDERS))
    breaks_into("caracara", ship)
    # The same ship for two owners: its marks differ, and its paint. `_armed`: with its turrets fixed, for those that only fly past (Trade::Frigate).
    guns = ball()

    def painted(primitives, key):
        """The same shape in the paint of somebody else: only the numbers of the materials change."""
        other = {**{out.numbers[("watch", k)]: out.numbers[(key, k)] for k in RAIDERS}, out.numbers["dark " + MARKS]: out.numbers["dark " + MARKS]}
        return [{**p, "material": other.get(p["material"], p["material"])} for p in primitives]

    def of(key):
        return {**numbers(key), MARKS: out.numbers["dark " + MARKS]}
    ship, theirs, his = goshawk(["word:OSPREY"], "wing", "word:AW-14"), goshawk(["word:GOSHAWK"], "word:KC-3", "word:KESTREL"), goshawk(["word:PETREL"], "word:TK-31", "word:TK-31")
    marks, ship.marks = ship.marks, []
    whole = ship.primitives(file, of("watch"), WATCH)
    still = Ship(5)
    for place, o in MOUNTS["goshawk"]:
        still.add([moved(copy(t), looking(place, o)) for t in guns.things])
    turrets, one = still.primitives(file, of("watch"), WATCH), guns.primitives(file, of("watch"), WATCH)
    for name, key, their in (("osprey", "watch", marks), ("goshawk", "kestrel", theirs.marks), ("petrel", "petrel", his.marks)):
        said = primitives_of(file, [], their, of(key), WATCH, MARKS, c.words.mark)
        file.mesh(name, painted(whole, key) + said)
        file.mesh(name + "_armed", painted(whole, key) + said + painted(turrets, key))
        file.mesh(name + "_turret", painted(one, key))
    breaks_into("goshawk", ship)
    file.mesh("corvette_turret", guns.primitives(file, numbers("raiders"), RAIDERS))
    if preview:
        whole, at = list(file.nodes), {m["name"]: i for i, m in enumerate(file.meshes)}
        file.nodes = [{"name": preview, "mesh": at[preview]}]
        for place, o in MOUNTS.get(preview, []):
            q = looking(place, o).to_quaternion()
            file.nodes.append({"name": "turret", "mesh": at["corvette_turret"], "translation": list(place), "rotation": [q.x, q.y, q.z, q.w]})
        write(file, out, folder, "corvettes_preview", "corvettes.py")
        file.nodes = whole
    write(file, out, folder, "corvettes", "corvettes.py")


if __name__ == "__main__":
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o)
    words_ = sys.argv[sys.argv.index("--") + 1:]
    finish(words_[0], next((w[8:] for w in words_ if w.startswith("preview=")), None))
