"""Two ships of 700 metres, for the night in which one of them is lost, and what is mounted on the other.
  blender --background --factory-startup --python tools/space/giants.py -- assets/models/space
writes giants.gltf and .bin: `meridian`, the pride of the Watch, long and pale, with a belt of windows; `wreck_meridian_0` to `_7`, what is left of her; `stranger`, black, without a window or a name, two prongs with a mouth between
them; `great_mouth` and `shielder`, ships of their own that ride on it (assets/game/hulls/mounts.txt). Built like corvettes (corvettes.py, capital.py): few large plates, small lamps. Nothing is baked.
"""
import math
import os
import random
import sys

import bpy
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import capital as c
import corvettes as k_
from capital import ACCENT, ARMOUR, COIL, DARK, FINS, LAMP, MACHINE, MARKS, RED, SECOND, SHEET, STEEL, WINDOWS, Field, Hull, Ship, mount, nozzle, stuff
from corvettes import WATCH, both, gap_things, livery, step
from kit import blade
from shapes import box, copy, frame, lathe, loft, mirrored, moved, pipe, prism, tube
from tiled import File, Materials, primitives_of, write

STRANGER = stuff((0.016, 0.0155, 0.017), (0.040, 0.038, 0.041), (0.060, 0.012, 0.016), (0.024, 0.023, 0.026), (0.78, 0.90, 1.0, 5.0))
MERIDIAN_MOUNTS = [((0, 24.6, -236), (0, 1, 0)), ((0, 31.2, -62), (0, 1, 0)), ((0, -21.4, -210), (0, -1, 0)), ((0, -31.0, -20), (0, -1, 0)), ((0, -30.0, 170), (0, -1, 0)), ((0, 33.2, 262), (0, 1, 0)),
                   ((39.6, 0, -96), (1, 0, 0)), ((-39.6, 0, -96), (-1, 0, 0))]
STRANGER_MOUNTS = [((33.5, 15.2, -236), (0, 1, 0)), ((-33.5, 15.2, -236), (0, 1, 0)), ((0, 38.4, 40), (0, 1, 0)), ((0, -34.4, 60), (0, -1, 0)), ((78.4, 0, 120), (1, 0, 0)), ((-78.4, 0, 120), (-1, 0, 0))]
MOUTH = (0, 0, -104)
SHIELDERS = [((31, 20.6, -168), (0, 1, 0)), ((-31, 20.6, -168), (0, 1, 0))]
ROWS, ASIDE = (-262, -88, 88, 262), 19


def many_windows(s, x, y, z0, z1, side, normal, rows, high=3.4, dark=0.45, wide=1.5):
    """Decks above each other: rows of panes in groups, with walls between them."""
    r = (0, 0, -side)
    for q in range(rows):
        z = z0
        while z < z1 - 14:
            many = s.chance.randint(5, 11)
            long = many * (wide + 0.55)
            if s.chance.random() < 0.84:
                s.window_row((x, y + q * high, z + long / 2), r, normal, many, wide, 1.15, 0.55, dark)
            z += long + s.chance.choice((2.2, 3.4, 7.5))


def ten(w, top, bot, a, b):
    return [(0, top), (w * a, top), (w, top * b), (w, bot * b), (w * a, bot), (0, bot), (-w * a, bot), (-w, bot * b), (-w, top * b), (-w * a, top)]


def meridian():
    s = Ship(701)
    keys = [(-350, 4.5, 5.0, -4.0, 0.6, 0.4), (-326, 13, 13.0, -11.0, 0.6, 0.4), (-262, 24, 22.0, -19.0, 0.58, 0.38), (-170, 32, 27.0, -24.0, 0.56, 0.36), (-60, 37, 30.0, -29.5, 0.55, 0.36), (110, 38, 31.0, -29.5, 0.55, 0.36),
            (240, 35, 32.0, -28.0, 0.56, 0.38), (318, 27, 25.0, -22.0, 0.62, 0.42)]
    hull = Hull(s, keys, ten, 2.0)
    hull.core(24)
    cut = [-350, -318, -270, -212, -150, -92, -30, 34, 92, 150, 210, 266, 318]

    def plates():
        for i, (z0, z1) in enumerate(zip(cut, cut[1:])):
            accent = i in (0, 8)
            for k in (1, 3):
                b = min(6.0, 0.12 * (z1 - z0))
                f = Field(hull, k, z0, z1, cuts=((b, 0, 0, b) if i % 2 else (0, b, b, 0)), stuff=ACCENT if accent else ARMOUR, wide=0.9, out=0.5, sunk=0.4, gap=0.8)
                f.lines(3.1, None, z0 + (0.35 if i % 3 else 0.62) * (z1 - z0), 0, 0.16)
                if i in (2, 5, 9):
                    f.vents((z0 + z1) / 2 + 8, 0, 8, 5.0, 1.4)
                if i in (1, 4, 7, 10):
                    f.port((z0 + z1) / 2 - 12, 0.5, 3.2), f.port((z0 + z1) / 2 - 6.5, 0.5, 3.2)
                if i in (3, 6):
                    f.upper(z0 + 12, z1 - 14, 0.16, 0.84, 3.0, SHEET, 0.6)
                if i in (5, 8):
                    f.stripe(z1 - 13, z1 - 9, 0.5, SHEET), f.stripe(z1 - 7, z1 - 5.6, 0.5, SHEET)
                f.teeth(k == 1, 2.4, 0.5)
            for k in (0, 4):
                if k == 0 and 60 < (z0 + z1) / 2 < 215:
                    continue                                    # the tower stands there
                halves = ((0.0, 0.52), (0.52, 1.0)) if i % 2 else ((0.0, 1.0),)
                for b0, b1 in halves:
                    f = Field(hull, k, z0, z1, b0, b1, cuts=(0, 2.4, 2.4, 0), wide=0.8, out=0.45, sunk=0.4, gap=0.8, stuff=SECOND if b0 > 0 else ARMOUR)
                    f.lines(3.1, None, None if i % 3 == 1 else z0 + 0.5 * (z1 - z0), 0, 0.16)
                    if i % 4 == 2 and b0 == 0:
                        f.hatch((z0 + z1) / 2 + 10, 1.0, 3.0, 4.4), f.hatch((z0 + z1) / 2 + 16, 1.0, 3.0, 4.4)
            if i == 5 or i == 6:
                continue                                        # the mouth for boats
            f = Field(hull, 2, z0, z1, cuts=(1.2,) * 4, stuff=SECOND, wide=0.7, out=0.35, sunk=0.5, gap=0.8)
            if i in (0, 11):
                f.lines(2.4, None, None, 0, 0.14)
        gap_things(s, hull, (0, 1, 2, 3, 4), cut)
        # decks behind windows, along the belt
        for z0, z1 in ((-262, -214), (-208, -154), (-146, -96), (96, 146), (154, 206), (214, 262)):
            m = (z0 + z1) / 2
            p, n = hull.at(2, m, 0.5), hull.normal(2, m)
            lean = (hull.at(2, z1, 0.5) - hull.at(2, z0, 0.5)).normalized()
            for q in (-1.5, -0.5, 0.5, 1.5):
                z = z0 + 4
                while z < z1 - 12:
                    many = s.chance.randint(4, 9)
                    long = many * 2.05
                    if z + long < z1 - 2 and s.chance.random() < 0.88:
                        t = hull.at(2, z + long / 2, 0.5)
                        s.window_row((t.x + 0.18, t.y + 3.1 * q, t.z), -lean, n, many, 1.5, 1.15, 0.55, 0.22)
                    z += long + s.chance.choice((2.0, 3.2, 6.0))
    both(s, plates)

    def side():
        # The mouth for boats, 90 metres long: a frame, a floor, light from above, and somebody's boats in it.
        x = 37.4
        s.add(box((x + 0.6, 11.6, 2), (5.0, 2.6, 116), ARMOUR, 0.5), box((x + 0.6, -11.6, 2), (5.0, 2.6, 116), ARMOUR, 0.5))
        for z in (-57, 61):
            s.add(box((x + 0.6, 0, z), (5.0, 25.4, 4.4), ARMOUR, 0.5))
        for z in (-28, 2, 32):
            s.add(box((x + 0.4, 0, z), (2.8, 21.0, 1.6), SECOND, 0.2))
        s.add(box((x - 9.5, 0, 2), (0.8, 22.0, 112), DARK))
        s.add(box((x - 4, -10.0, 2), (11, 0.6, 112), SHEET), box((x - 4, 10.1, 2), (11, 0.6, 112), DARK))
        for q in range(16):
            s.add(box((x - 2.0, 9.6, -51 + 7.05 * q), (0.5, 0.3, 4.6), LAMP))
        for q in range(9):
            if q not in (2, 6):
                w = s.chance.uniform(3.2, 5.2)
                s.add(box((x - 5.0, -9.6 + w / 2, -48 + 12.4 * q), (4.4, w, s.chance.uniform(5, 9)), s.chance.choice((ACCENT, SHEET, STEEL, SECOND)), 0.3))
        for q in range(12):
            s.lamp((x + 3.3, 13.0 if q % 2 else -13.0, -54 + 10.2 * q), (1, 0, 0), RED if q in (0, 11) else LAMP, 0.5)
        # Engines on arms, two on each side.
        for y in (15.5, -15.5):
            def ring(r, y=y):
                return [(66 + r * math.cos(math.pi * (q + 0.5) / 4), y + r * math.sin(math.pi * (q + 0.5) / 4)) for q in range(8)]
            e = Hull(s, [(150, 4.0), (166, 9.0), (196, 12.0), (290, 12.4), (322, 11.6), (334, 10.2)], ring, 1.4)
            e.core(10)
            cute = [150, 184, 222, 262, 300, 334]
            for q in range(8):
                for i, (z0, z1) in enumerate(zip(cute, cute[1:])):
                    if (q in (3, 4)) and i in (1, 2, 3):
                        continue                                # there the arm comes in
                    f = Field(e, q, z0, z1, cuts=((1.6, 0, 1.6, 0) if (i + q) % 2 else (0, 1.6, 0, 1.6)), stuff=ACCENT if i == 0 else SECOND if (i + q) % 5 == 4 else ARMOUR, wide=0.6, out=0.4, sunk=0.32, gap=0.6)
                    f.vents((z0 + z1) / 2, 0, 5, 3.2, 1.2) if i == 3 and q % 2 == 0 else f.lines(2.8, None, None if i % 2 else (z0 + z1) / 2, 0, 0.14)
            gap_things(s, e, range(8), cute)
            s.add(nozzle((66, y), 334, 356, 8.6, 11.0, 28))
            for z0, z1 in ((196, 232), (258, 290)):
                s.add(loft([[(x, yy + h * t, z) for z, t in ((z0 + d, 0.25), (z0 + 3 + d, 1), (z1 - 3 - d, 1), (z1 - d, 0.25), (z1 - 3 - d, -1), (z0 + 3 + d, -1))] for x, yy, h, d in ((32, y * 0.72, 4.6, 0), (56.5, y, 3.2, 3))], ARMOUR))
                for o in (3.0, -3.0):
                    s.add(pipe([(31, y * 0.72 + o, z0 - 0.6), (57, y + 0.7 * o, z0 + 2.2)], 0.6, STEEL, 10), pipe([(31, y * 0.72 + o, z1 + 0.6), (57, y + 0.7 * o, z1 - 2.4)], 0.5, SECOND, 10))
            s.lamp((78.3, y, 178), (1, 0, 0), RED, 0.8)
            s.sign("word:AW-01", (66 + 12.4 * math.cos(math.pi / 8) + 0.5, y, 242), (0, 0, -1), (0, 1, 0), 4.4)
        # a spar between the two of them, and a fin
        s.add(loft([[(x, y, z) for x, z in ((64.4, 226), (67.6, 226), (68.2, 236), (67.6, 262), (64.4, 262), (63.8, 236))] for y in (-6, 6)], SHEET))
        s.add(moved(blade([((0, 0, 0), (0, 0, 52), (1, 0, 0), 2.2), ((0, 34, 40), (0, 34, 62), (1, 0, 0), 0.8)], ACCENT), Matrix.Translation((68, 26, 258)) @ Matrix.Rotation(math.radians(-16), 4, "Z")))
        s.lamp((78.6, 60.6, 316), (0.3, 0.95, 0), RED, 0.9)
        s.sign("word:MERIDIAN", (hull.at(1, 63, 0.5) + hull.normal(1, 63) * 0.7), (0, 0, -1), hull.at(1, 63, 0) - hull.at(1, 63, 1), 9.0)          # where her sides run straight
        # small lights along the edges: they draw her shape when nothing else does
        for z in range(-300, 312, 34):
            p = hull.at(1, z, 1.0)
            s.lamp((p.x + 0.4, p.y, p.z), (1, 0.2, 0), LAMP, 0.5)
            p = hull.at(3, z + 17, 0.0)
            s.lamp((p.x + 0.4, p.y, p.z), (1, -0.2, 0), LAMP, 0.4)
    both(s, side)

    # The tower: six storeys, the bridge in front.
    step(s, 52, 214, 22, 20, 30, 38, 0.8)
    step(s, 66, 204, 18, 16.4, 38, 45.5, 0.9, SECOND)
    step(s, 74, 178, 14.4, 12.6, 45.5, 53, 1.0)
    step(s, 82, 150, 11.6, 9.6, 53, 60, 1.0, SHEET)
    step(s, 86, 124, 15.5, 13.0, 60.4, 66, 0.9)
    up = Vector((0, 1, 0))
    for side_ in (1, -1):
        n = (side_, 0.12, 0)
        many_windows(s, side_ * 21.6, 32.2, 66, 208, side_, n, 2, 3.1)
        many_windows(s, side_ * 17.5, 40.0, 80, 200, side_, n, 2, 3.0)
        many_windows(s, side_ * 13.8, 47.4, 86, 174, side_, n, 2, 3.0)
        many_windows(s, side_ * 11.0, 55.4, 92, 146, side_, n, 1)
        many_windows(s, side_ * 15.0, 62.6, 92, 122, side_, n, 1, dark=0.1)
        s.rail((side_ * 19.4, 38, 62), (side_ * 19.4, 38, 210), up), s.rail((side_ * 15.8, 45.5, 76), (side_ * 15.8, 45.5, 200), up)
        for z in range(70, 206, 17):
            s.lamp((side_ * 20.4, 38.1, z), up, LAMP, 0.4)
        s.sign("word:BRIDGE", (side_ * 13.3, 50.2, 160), (0, 0, -side_), up, 1.6)
    n = Vector((0, 0.62, -0.78)).normalized()
    s.window_row(Vector((0, 63.2, 87.6)) + n * 0.3, (-1, 0, 0), n, 13, 1.7, 1.5, 0.25, 0.0)
    for x, z, high in ((0, 108, 40), (5.5, 130, 24), (-5.0, 136, 30)):
        y = 66 if z < 124 else 60
        s.add(moved(lathe([(0, 0), (1.5, 0), (1.0, high * 0.45), (0.55, high * 0.47), (0.25, high), (0, high)], 12, (0, 0, 0), STEEL), frame((x, y, z), up)))
        for q in range(3):
            s.add(box((x, y + high * (0.5 + 0.14 * q), z), (7.0 - 1.8 * q, 0.35, 0.35), STEEL))
        s.lamp((x, y + high, z), up, RED, 0.8)
    for x, z in ((-8, 158), (8, 166), (0, 184)):
        s.add(moved(lathe([(0, 0), (0.8, 0.1), (5.0, 2.4), (5.2, 2.3), (0.8, -0.1), (0, -0.1)], 28, (0, 0, 0), SHEET), frame((x, 58 if z < 180 else 51, z), (x * 0.05, 0.75, 0.6))), box((x, 54 if z < 180 else 48, z), (1.2, 7.0, 1.2), STEEL))
    # Cooling fins behind the tower, and the engine in the middle.
    for q in range(16):
        z = 222 + 2.6 * q
        s.add(loft([[(-15, 31.6, z + t), (15, 31.6, z + t), (12.5, 37.4, z + 1.6 + t), (-12.5, 37.4, z + 1.6 + t)] for t in (-0.16, 0.16)], FINS))
    s.add(nozzle((0, 1.5), 318, 344, 12.5, 16.5, 34))
    # The bow: a grating with lamps, like the Watch's other ships.
    s.add(box((0, 0.5, -350.6), (8.6, 7.0, 3.0), DARK, 0.6))
    for y in (-1.6, 0.6, 2.8):
        s.add(box((0, y, -352.3), (6.2, 0.9, 0.5), LAMP, 0.15))
    for place, o in MERIDIAN_MOUNTS:
        p, o = Vector(place), Vector(o)
        s.add(moved(lathe([(0, -5.0), (8.0, -5.0), (6.4, -0.8), (0, -0.8)], 8, (0, 0, 0), SHEET, math.pi / 8), frame(p, o)))
        mount(s, p - o * 0.9, o)
    return s


def stranger():
    s = Ship(13)

    def six(x, w, top, bot, lean):
        """A shard: a sharp edge outside, a flat face inside."""
        return [(x - w * 0.75, top * 0.55), (x + w * 0.05, top), (x + w, lean), (x + w * 0.1, bot), (x - w * 0.75, bot * 0.55)]

    def prong():
        h = Hull(s, [(-350, 30, 2.0, 2.5, -2.0, 0.4), (-300, 33, 8.0, 9.0, -8.0, 1.0), (-220, 34, 13.0, 16.0, -14.0, 1.6), (-150, 33, 17.0, 20.0, -18.0, 2.0), (-84, 30, 23.0, 25.0, -23.0, 2.0), (-40, 26, 30.0, 29.0, -27.0, 2.0)], six, 1.6)
        h.core(14)
        cut = [-350, -292, -246, -196, -138, -90, -40]
        for i, (z0, z1) in enumerate(zip(cut, cut[1:])):
            for k in range(5):
                if k == 4:                                      # inside, towards the other: slots that glow before it burns
                    f = Field(h, k, z0, z1, cuts=(1.0,) * 4, stuff=SHEET, wide=0.6, out=0.2, sunk=0.4, gap=0.6)
                    if i > 0:
                        for z in range(int(z0) + 9, int(z1) - 6, 9):
                            f.put(box((0, 0, 0.8), (2.2, min(9.0, 0.6 * f.wide(z)), 0.5), COIL), z, 0)
                            f.put(box((0, 0, 0.7), (3.0, min(10.5, 0.7 * f.wide(z)), 1.2), DARK), z - 3.4, 0)
                    continue
                c_ = min(9.0, 0.2 * (z1 - z0))
                f = Field(h, k, z0, z1, cuts=((c_, 0, c_, 0) if (i + k) % 2 else (0, c_, 0, c_)), stuff=ARMOUR, rim=ARMOUR, wide=0.5, out=0.3 + 0.5 * ((i * 3 + k) % 3), sunk=0.25, gap=0.7)
                if (i + 2 * k) % 4 == 1:
                    f.lines(2.2, z0 + 0.4 * (z1 - z0), None, 0.4, 0.2)
        gap_things(s, h, (0, 1, 2, 3), cut)
        # blades on the edge, like a jaw
        for q in range(9):
            z = -300 + 27 * q
            p = h.at(1, z, 1.0)
            s.add(moved(blade([((0, 0, 0), (0, 0, 17), (0, 1, 0), 1.6), ((7 + 0.6 * q, 0, 15), (7 + 0.6 * q, 0, 21), (0, 1, 0), 0.4)], SECOND), Matrix.Translation((p.x - 1.0, p.y, z))))
    both(s, prong)

    def body_():
        return Hull(s, [(-70, 40, 31, -28, 0.42, 0.12), (-20, 58, 37, -33, 0.42, 0.10), (60, 74, 39, -35, 0.40, 0.08), (150, 78, 36, -33, 0.40, 0.08), (240, 58, 29, -26, 0.42, 0.10), (318, 34, 19, -17, 0.46, 0.14)], ten, 2.2)
    h = body_()
    h.core(16)
    cut = [-70, -14, 46, 104, 158, 216, 268, 318]

    def plates():
        for i, (z0, z1) in enumerate(zip(cut, cut[1:])):
            for k in (0, 1, 3, 4):
                halves = ((0.0, 0.46), (0.46, 1.0)) if (i + k) % 2 else ((0.0, 0.62), (0.62, 1.0))
                for j, (b0, b1) in enumerate(halves):
                    c_ = min(11.0, 0.2 * (z1 - z0))
                    f = Field(h, k, z0 - (7 if j else 0), z1 - (7 if j else 0), b0, b1, cuts=((c_, 0, c_, 0) if (i + k + j) % 2 else (0, c_, 0, c_)), stuff=ARMOUR if (i + j + k) % 4 else SHEET, rim=ARMOUR, wide=0.6, out=0.3 + 0.55 * ((i * 2 + k + j) % 3), sunk=0.3, gap=0.9)
                    if (i * 3 + k + j) % 5 == 0:
                        f.lines(2.4, z0 + 0.3 * (z1 - z0), None, 0.5, 0.22)
                    if (i + k + 3 * j) % 7 == 3:
                        f.upper(z0 + 14, z1 - 16, 0.2, 0.8, 5.0, ARMOUR, 0.9)
            f = Field(h, 2, z0, z1, cuts=(0.6,) * 4, stuff=DARK, rim=ARMOUR, wide=0.4, out=0.3, sunk=0.5, gap=0.9)
            for z in range(int(z0) + 8, int(z1) - 5, 11):       # a seam of light around it, thin, and nowhere a window
                f.put(box((0, 0, 0.1), (5.0, 0.35, 0.25), COIL), z, 0)
        gap_things(s, h, (0, 1, 3, 4), cut)
        # ribs that lie over the hull like a hand
        for q, (z, w, y) in enumerate(((16, 1.0, 38), (76, 1.08, 40), (134, 1.0, 38), (190, 0.86, 34))):
            line = [(5, y + 1.5, z - 16), (30 * w, y + 4.0, z - 6), (62 * w, y * 0.46, z + 6), (86 * w, 5, z + 26), (80 * w, 0.8, z + 44)]
            s.add(loft([[(x - 0.6, yy - 3.6, zz - 2.2), (x + 0.4, yy, zz - 3.0), (x + 0.6, yy, zz + 3.0), (x - 0.6, yy - 3.6, zz + 2.6)] for x, yy, zz in line], SECOND))
        # engines: slits, not bells
        for x, y, w in ((13, 7.0, 9.0), (13, -6.0, 9.0), (27, 0.5, 6.0)):
            s.add(box((x, y, 322), (w + 3.0, 6.4, 12), ARMOUR, 0.8), box((x, y, 327.6), (w, 2.6, 2.0), COIL, 0.2))
            s.add(box((x, y + 2.4, 330), (w + 2.2, 0.8, 5), SECOND, 0.2), box((x, y - 2.4, 330), (w + 2.2, 0.8, 5), SECOND, 0.2))
        # two spines, back and up
        s.add(moved(blade([((0, 0, 0), (0, 0, 74), (1, 0, 0), 3.6), ((0, 46, 78), (0, 46, 96), (1, 0, 0), 0.8)], ARMOUR), Matrix.Translation((24, 30, 170)) @ Matrix.Rotation(math.radians(-24), 4, "Z")))
        s.add(moved(blade([((0, 0, 0), (0, 0, 50), (1, 0, 0), 3.0), ((0, -30, 56), (0, -30, 68), (1, 0, 0), 0.7)], ARMOUR), Matrix.Translation((20, -27, 190)) @ Matrix.Rotation(math.radians(24), 4, "Z")))
    both(s, plates)
    # What holds the mouth, between the prongs.
    s.add(moved(lathe([(9.0, -26), (15.5, -26), (19.0, -14), (22.0, 0), (22.0, 34), (0, 34), (0, 8), (9.0, 8)], 10, (0, 0, 0), SHEET, math.pi / 10), Matrix.Translation((0, 0, -78))))
    for q in range(10):
        a = 2 * math.pi * (q + 0.5) / 10
        s.add(pipe([(17 * math.cos(a), 17 * math.sin(a), -102), (24 * math.cos(a), 21 * math.sin(a), -84), (27 * math.cos(a), 22 * math.sin(a), -58)], 1.3, STEEL if q % 2 else DARK, 10, 4.0))
    for place, o in STRANGER_MOUNTS + SHIELDERS:
        p, o = Vector(place), Vector(o)
        s.add(moved(lathe([(0, -6.0), (9.0, -6.0), (7.0, -0.8), (0, -0.8)], 6, (0, 0, 0), ARMOUR, math.pi / 6), frame(p, o)))
        mount(s, p - o * 0.9, o)
    return s


def great_mouth():
    """An iris of eight blades around something that glows; ahead is -z."""
    s = Ship(3)
    s.add(lathe([(6.2, -9.0), (8.8, -9.0), (10.4, -5.0), (10.4, 9.0), (0, 9.0), (0, 5.0), (6.2, 1.0)], 24, (0, 0, 0), ARMOUR))
    s.add(lathe([(0, 1.5), (3.4, 1.0), (5.0, 3.0), (5.0, 4.6), (0, 4.6)], 20, (0, 0, 0), COIL))
    for q in range(8):
        m = Matrix.Rotation(2 * math.pi * q / 8, 4, "Z")
        s.add(moved(loft([[(2.8, -1.2, z), (6.4, -2.3, z), (6.4, 2.3, z), (2.8, 1.2, z)] for z in (-1.4, -0.2)], STEEL), m))
        s.add(moved(box((9.8, 0, -1.0), (2.4, 2.2, 14.0), SECOND, 0.3), m), moved(box((11.2, 0, 0), (0.4, 0.7, 9.0), COIL, 0.1), m))
    return s


def shielder():
    """What feeds the shield before the mouth: a core that glows in a cage, on a low drum. Away from the deck is +y."""
    s = Ship(4)
    up = frame((0, 0, 0), (0, 1, 0))
    s.add(moved(lathe([(0, -1.0), (8.2, -1.0), (7.8, 1.6), (6.4, 2.4), (0, 2.4)], 12, (0, 0, 0), ARMOUR), up))
    s.add(moved(lathe([(5.6, 2.3), (6.0, 2.3), (6.0, 3.1), (5.6, 3.1)], 36, (0, 0, 0), COIL), up))
    ball = [(4.3 * math.sin(math.pi * q / 12), 7.4 - 4.3 * math.cos(math.pi * q / 12)) for q in range(13)]
    s.add(moved(lathe([(max(r, 0.0), y) for r, y in ball], 28, (0, 0, 0), COIL), up))
    for q in range(6):                                          # the cage: ribs from the drum over the core
        a = 2 * math.pi * q / 6
        c_, d = math.cos(a), math.sin(a)
        s.add(pipe([(6.6 * c_, 1.8, 6.6 * d), (6.9 * c_, 7.0, 6.9 * d), (4.6 * c_, 12.2, 4.6 * d), (0.9 * c_, 13.6, 0.9 * d)], 0.62, STEEL if q % 2 else SECOND, 10, 2.4))
    for y, r in ((4.6, 6.8), (9.6, 6.3)):
        s.add(moved(lathe([(r - 0.3, y - 0.3), (r + 0.35, y - 0.3), (r + 0.35, y + 0.3), (r - 0.3, y + 0.3)], 36, (0, 0, 0), DARK), up))
    s.add(moved(lathe([(0, 13.0), (1.7, 13.0), (1.2, 15.2), (0, 15.6)], 14, (0, 0, 0), ARMOUR), up))
    return s


def finish(folder):
    file, out = File(), Materials()
    livery(out, "watch", WATCH), livery(out, "stranger", STRANGER)
    livery(out, "burnt", {k: (name, tuple(0.22 * x + 0.004 for x in colour), metal, 1.0, *rest) for k, (name, colour, metal, _, *rest) in WATCH.items()})
    out.put(MARKS, {"name": "hull marks", "alphaMode": "MASK", "alphaCutoff": 0.5, "pbrMetallicRoughness": {"baseColorTexture": out.picture("hull/marks_base.png", "hull marks base"), "baseColorFactor": [0.03, 0.045, 0.09, 1], "metallicFactor": 0, "roughnessFactor": 0.6}})
    out.put(WINDOWS, {"name": "hull windows", "pbrMetallicRoughness": {"baseColorFactor": [0.01, 0.012, 0.015, 1], "metallicFactor": 0, "roughnessFactor": 0.08},
                      "emissiveTexture": out.picture("hull/windows_glow.png", "hull windows glow"), "emissiveFactor": [1, 1, 1], "extensions": {"KHR_materials_emissive_strength": {"emissiveStrength": 4.0}}})

    def of(key):
        return {**{k: out.numbers[(key, k)] for k in WATCH}, MARKS: out.numbers[MARKS], WINDOWS: out.numbers[WINDOWS]}
    ship = meridian()
    file.mesh("meridian", ship.primitives(file, of("watch"), WATCH))
    burnt = {k: out.numbers[("burnt", DARK if WATCH[k][6] else k)] for k in WATCH}
    for i, things in enumerate(ship.pieces(ROWS, ASIDE, 130)):
        crumbs = [box((0, 0, 0), (0.05, 0.05, 0.05), one) for one in WATCH]
        file.mesh(f"wreck_meridian_{i}", primitives_of(file, things + crumbs, [], burnt, WATCH, needs=list(WATCH), limit=32))
    for name, made in (("stranger", stranger()), ("great_mouth", great_mouth()), ("shielder", shielder())):
        file.mesh(name, made.primitives(file, of("stranger"), STRANGER))
    write(file, out, folder, "giants", "giants.py")


if __name__ == "__main__":
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o)
    finish(sys.argv[sys.argv.index("--") + 1])
