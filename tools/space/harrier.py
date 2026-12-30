"""The Watch's heavy fighter, 26 m: a broad hull between two large engines, a cannon below the nose and one in each wing. What a new pilot flies in the first night, and what everybody saves for afterwards.
  blender --background --factory-startup --python tools/space/harrier.py -- assets/models/space
writes harrier.gltf and .bin: `harrier`, `harrier_dead` without fire in its engines, and `harrier_guns`, the three barrels, which slide 2.4 m back into their houses (src/scenes/space/mounts.cpp). Built four times as large with the kit of the corvettes and then made smaller, so that
its plates, hatches and seams have the size that they have on a fighter. Nose along -z, the middle at the origin; muzzles at (0, -2.15, -13.4) and (+-7.6, -0.95, -5.2), engines at (+-4.1, 0.4, 14.8) with a radius of 1.4.
"""
import math
import os
import sys

import bpy
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import capital as c
from capital import ACCENT, ARMOUR, COIL, DARK, FINS, FIRE, LAMP, MACHINE, MARKS, RED, SECOND, SHEET, STEEL, Field, Hull, Ship, nozzle, stuff
from corvettes import both, gap_things, livery
from kit import blade
from shapes import box, frame, lathe, loft, moved, pipe
from tiled import File, Materials, primitives_of, write

SMALLER = 0.25
GLASS = "glass"
WATCH = {**stuff((0.46, 0.48, 0.51), (0.66, 0.67, 0.68), (0.030, 0.085, 0.30), (0.075, 0.085, 0.10), (0.25, 0.6, 1.0, 6.0)), GLASS: ("canopy", (0.010, 0.013, 0.016), 0, 0.07, None, 1, None)}


def ten(w, top, bot, a, b):
    return [(0, top), (w * a, top), (w, top * b), (w, bot * b), (w * a, bot), (0, bot), (-w * a, bot), (-w, bot * b), (-w, top * b), (-w * a, top)]


def harrier():
    s = Ship(26)
    hull = Hull(s, [(-52, 2.6, 0.6, -2.4, 0.5, 0.2), (-45, 5.4, 2.4, -4.6, 0.5, 0.2), (-31, 8.0, 4.4, -6.2, 0.52, 0.2), (-12, 10.0, 6.6, -7.2, 0.54, 0.24), (10, 11.6, 7.6, -7.6, 0.56, 0.28), (34, 10.4, 6.8, -6.8, 0.56, 0.32), (47, 7.6, 4.8, -5.0, 0.6, 0.4)], ten, 0.9)
    hull.core(16)
    cut = [-52, -43, -30, -11, 9, 28, 47]

    def body_():
        for i, (z0, z1) in enumerate(zip(cut, cut[1:])):
            for k in (1, 3):
                f = Field(hull, k, z0, z1, cuts=((1.4, 0, 0, 1.4) if i % 2 else (0, 1.6, 1.6, 0)), stuff=ACCENT if (i, k) in ((0, 1), (0, 3), (3, 1)) else ARMOUR, wide=0.42)
                f.lines(1.6, None, (z0 + z1) / 2 if i % 2 else None)
                if i == 4 and k == 1:
                    f.vents(20, 0, 5, 2.4)
                if i in (1, 5):
                    f.port((z0 + z1) / 2 + 2, 0, 1.7)
                if i == 3:
                    f.stripe(4.6, 7.2, 0.5, SHEET)
                if i == 2 and k == 3:
                    f.hatch(-20, 0), f.hatch(-15.5, 0)
            Field(hull, 2, z0, z1, cuts=(0.4,) * 4, stuff=SECOND, wide=0.32).lines(1.3)
            if not (i in (1, 2)):                               # there the canopy stands
                f = Field(hull, 0, z0, z1, cuts=(0, 1.0, 1.0, 0), wide=0.4, stuff=SECOND if i == 0 else ARMOUR)
                f.lines(1.6, None, None if i % 2 else (z0 + z1) / 2)
            if i not in (1, 2, 3):
                Field(hull, 4, z0, z1, cuts=(0, 1.0, 1.0, 0), wide=0.4).lines(1.6)
        gap_things(s, hull, (0, 1, 2, 3, 4), cut)

        # An engine, close to the hull, longer than it.
        def ring(r):
            return [(16.4 + r * math.cos(math.pi * (k + 0.5) / 4), 1.6 + r * math.sin(math.pi * (k + 0.5) / 4)) for k in range(8)]
        e = Hull(s, [(-14, 4.2), (-9, 5.6), (6, 6.5), (34, 6.5), (45, 6.1), (50, 5.6)], ring, 0.8)
        e.core(8)
        # its mouth: a ring, blades, and something that turns deep in it
        s.add(lathe([(3.4, -8), (3.6, -15.4), (4.4, -16.2), (4.9, -15.0), (4.4, -11)], 32, (16.4, 1.6, 0), SHEET))
        s.add(lathe([(0, -9.5), (3.5, -9.5), (3.5, -9.0), (0, -9.0)], 32, (16.4, 1.6, 0), DARK), lathe([(0, -13.0), (0.7, -12.0), (1.1, -9.4), (0, -9.4)], 18, (16.4, 1.6, 0), STEEL))
        for q in range(11):
            s.add(moved(box((0, 2.2, 0), (0.75, 2.6, 0.12), STEEL), Matrix.Translation((16.4, 1.6, -10.6)) @ Matrix.Rotation(2 * math.pi * q / 11, 4, "Z") @ Matrix.Rotation(0.6, 4, "Y")))
        cute = [-14, 1, 16, 31, 50]
        for k in range(8):
            if k in (3, 4):
                continue
            for i, (z0, z1) in enumerate(zip(cute, cute[1:])):
                f = Field(e, k, z0, z1, cuts=((0.9, 0, 0.9, 0) if (i + k) % 2 else (0, 0.9, 0, 0.9)), stuff=ACCENT if i == 0 and k in (0, 1, 2) else SECOND if (i, k) in ((2, 1), (2, 7)) else ARMOUR, wide=0.36, gap=0.32)
                f.vents((z0 + z1) / 2, 0, 5, 1.7) if (i == 3 and k in (1, 6)) else f.lines(1.5, None, None if (i + k) % 3 else (z0 + z1) / 2)
        gap_things(s, e, (0, 1, 2, 5, 6, 7), cute)
        s.add(nozzle((16.4, 1.6), 50, 59, 4.7, 5.7, 22))
        s.add(loft([[(x, y, z) for y, z in ((-3.0, z0), (4.6, z0 + 1.0), (4.6, z1 - 1.0), (-3.0, z1))] for x, z0, z1 in ((8.0, -4, 42), (12.0, -2, 44))], DARK))

        # The wing: thick, bent down, cut off at its end; a rail along its front.
        up = (0.16, 1, 0)
        s.add(blade([((20.5, -0.6, -2), (20.5, -0.6, 40), up, 1.7), ((29.5, -2.1, 6), (29.5, -2.1, 41), up, 1.35)], ARMOUR))
        s.add(blade([((29.9, -2.2, 6.6), (29.9, -2.2, 41), up, 1.30), ((40, -3.8, 17), (40, -3.8, 42), up, 0.85)], ARMOUR))
        s.add(blade([((40.4, -3.9, 17.6), (40.4, -3.9, 42.4), up, 0.85), ((45.5, -4.7, 25), (45.5, -4.7, 43), up, 0.55)], ACCENT))
        s.add(moved(box((0, 0, 0), (7.0, 0.3, 9.0), SECOND, 0.08), Matrix.Translation((34.6, -1.75, 29)) @ Matrix.Rotation(math.radians(-7.5), 4, "Z")))
        for x in (24, 27, 33, 36.5):
            y = -1.2 - 0.16 * (x - 20.5)
            s.add(box((x, y + 1.95 - 0.018 * (x - 20) * 3, 24), (0.10, 0.25, 22), DARK))
        s.lamp((46.0, -4.8, 31), (1, 0, 0), RED, 0.55)
        # The house of the wing's cannon, below it.
        s.add(loft([[(30.4 + x * w, -3.8 + y * h, z) for x, y in ((-1, 0.6), (-0.6, 1), (0.6, 1), (1, 0.6), (1, -0.6), (0.6, -1), (-0.6, -1), (-1, -0.6))] for z, w, h in ((-8, 1.3, 1.2), (-5, 2.1, 1.9), (18, 2.2, 2.0), (30, 1.2, 1.1))], SHEET))
        s.add(lathe([(0.85, -9.4), (1.45, -9.4), (1.45, -7.0), (0.85, -7.0)], 24, (30.4, -3.8, 0), DARK))
        for z in (-2, 4, 10):
            s.add(box((32.65, -3.8, z), (0.25, 1.6, 3.6), DARK, 0.05))
        # Fins, leaning out.
        s.add(moved(blade([((0, 0, 0), (0, 0, 19), (1, 0, 0), 0.8), ((0, 13.5, 11), (0, 13.5, 21), (1, 0, 0), 0.35)], ARMOUR), Matrix.Translation((18.6, 7.4, 30)) @ Matrix.Rotation(math.radians(-22), 4, "Z")))
        s.add(moved(blade([((0, 13.7, 11.2), (0, 13.7, 21), (1, 0, 0), 0.35), ((0, 16.8, 13.8), (0, 16.8, 21.6), (1, 0, 0), 0.22)], ACCENT), Matrix.Translation((18.6, 7.4, 30)) @ Matrix.Rotation(math.radians(-22), 4, "Z")))
        s.sign("word:07", (21.9, 13.2, 43.4), (0, 0, -1), (0.37, 0.93, 0), 4.2)
        s.sign("word:WATCH", (22.45, 1.6, 24), (0, 0, -1), (0, 1, 0), 3.0)
        s.sign("notice:NO STEP", (25, 0.75, 30), (1, -0.16, 0), (0, 0, -1), 1.6)
        # Landing legs lie behind doors, thrusters at the chin.
        for z in (-38, -35.4):
            p, n = hull.at(1, z, 0.6), hull.normal(1, z)
            s.add(moved(lathe([(0.3, 0), (0.8, 0), (0.8, 0.5), (0.5, 0.6)], 16, (0, 0, 0), STEEL), frame(p, n)))
    both(s, body_)

    # The canopy: dark glass in a frame, and a back that runs down behind it.
    glass = [(-36.0, 1.2, 4.0, 4.4), (-31, 3.2, 4.6, 6.9), (-25, 4.2, 5.2, 9.6), (-18, 4.4, 5.9, 11.0), (-11, 4.0, 6.5, 10.9)]
    s.add(loft([[(-w, y0, z), (-w * 0.86, y0 + 0.62 * (y1 - y0), z), (-w * 0.42, y1, z), (w * 0.42, y1, z), (w * 0.86, y0 + 0.62 * (y1 - y0), z), (w, y0, z)] for z, w, y0, y1 in glass], GLASS))
    for z, w, y0, y1 in glass[1:]:
        s.add(pipe([(-w * 1.02, y0 - 0.2, z), (-w * 0.88, y0 + 0.62 * (y1 - y0), z), (-w * 0.43, y1 + 0.06, z), (w * 0.43, y1 + 0.06, z), (w * 0.88, y0 + 0.62 * (y1 - y0), z), (w * 1.02, y0 - 0.2, z)], 0.24, DARK, 8, 0.4))
    for x in (1, -1):
        s.add(pipe([(x * w * 1.03, y0 + 0.05, z) for z, w, y0, _ in glass], 0.34, SHEET, 8), pipe([(x * w * 0.43, y1 + 0.05, z) for z, w, _, y1 in glass], 0.17, DARK, 8))
    s.add(loft([[(-w, y0, z), (-w * 0.86, y0 + 0.62 * (y1 - y0), z), (-w * 0.42, y1, z), (w * 0.42, y1, z), (w * 0.86, y0 + 0.62 * (y1 - y0), z), (w, y0, z)] for z, w, y0, y1 in ((-10.6, 4.1, 6.2, 11.0), (-4, 4.2, 6.6, 11.0), (12, 3.2, 7.2, 9.4), (26, 2.0, 6.8, 7.6))], ARMOUR))
    for z in (-7, -2, 3):
        s.add(box((0, 11.05 - 0.09 * max(z + 4, 0), z), (2.6, 0.16, 3.4), SECOND, 0.06))
    s.lamp((0, 10.0, 9), (0, 1, 0.1), RED, 0.4)
    # The cannon below: a long house that begins under the seat.
    s.add(loft([[(x * w, -8.6 + y * h, z) for x, y in ((-1, 0.7), (-0.6, 1), (0.6, 1), (1, 0.7), (1, -0.5), (0.6, -1), (-0.6, -1), (-1, -0.5))] for z, w, h in ((-38, 1.9, 1.7), (-33, 3.1, 2.3), (4, 3.5, 2.6), (18, 1.6, 1.2))], SHEET))
    s.add(lathe([(1.25, -39.6), (2.1, -39.6), (2.1, -36.4), (1.25, -36.4)], 28, (0, -8.6, 0), DARK))
    for z in (-28, -20, -12, -4):
        for x in (3.35, -3.35):
            s.add(box((x, -8.6, z), (0.3, 2.0, 4.6), DARK, 0.06))
    s.add(box((0, 0.2, -52.2), (3.2, 0.7, 0.5), LAMP, 0.1))
    return s


def guns():
    """Out as far as they come."""
    s = Ship(27)
    s.add(lathe([(0.62, -53.6), (1.08, -53.6), (1.08, -50.6), (0.86, -50.2), (0.86, -46.6), (1.02, -46.2), (1.02, -40), (1.14, -39.6), (1.14, -24), (0, -24)], 24, (0, -8.6, 0), STEEL))
    for k in range(6):
        a = math.pi * k / 3
        s.add(box((1.02 * math.cos(a), -8.6 + 1.02 * math.sin(a), -52.2), (0.24, 0.24, 1.8), STEEL))
    for x in (30.4, -30.4):
        s.add(lathe([(0.36, -20.8), (0.66, -20.8), (0.66, -18.4), (0.50, -18.0), (0.50, -13.6), (0.74, -13.2), (0.74, 2), (0, 2)], 20, (x, -3.8, 0), STEEL))
    return s


def finish(folder):
    file, out = File(), Materials()
    livery(out, "harrier", WATCH)
    out.put(MARKS, {"name": "hull marks", "alphaMode": "MASK", "alphaCutoff": 0.5, "pbrMetallicRoughness": {"baseColorTexture": out.picture("hull/marks_base.png", "hull marks base"), "baseColorFactor": [0.03, 0.045, 0.09, 1], "metallicFactor": 0, "roughnessFactor": 0.6}})
    numbers = {**{k: out.numbers[("harrier", k)] for k in WATCH}, MARKS: out.numbers[MARKS]}
    out.stuff(("dead", FIRE), ("dead fire", (0.03, 0.028, 0.026), 0, 0.9, None, 1, None), "hull", "hull")
    for name, ship in (("harrier", harrier()), ("harrier_guns", guns())):
        m = Matrix.Scale(SMALLER, 4)
        ship.things = [moved(t, m) for t in ship.things]
        ship.marks = [([m @ Vector(p) for p in corners], what) for corners, what in ship.marks]
        all_ = ship.primitives(file, numbers, WATCH)
        file.mesh(name, all_)
        if name == "harrier":                                   # the same with engines that have gone out
            file.mesh("harrier_dead", [{**p, "material": out.numbers[("dead", FIRE)]} if p["material"] == numbers[FIRE] else p for p in all_])
    write(file, out, folder, "harrier", "harrier.py")


if __name__ == "__main__":
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o)
    finish(sys.argv[sys.argv.index("--") + 1])
