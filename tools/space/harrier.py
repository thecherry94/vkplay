"""The Watch's heavy fighter, 26 m: a broad hull between two large engines, a cannon below the nose and one in each wing. What a new pilot flies in the first night, and what everybody saves for afterwards.
  blender --background --factory-startup --python tools/space/harrier.py -- assets/models/space
writes harrier.gltf and .bin: `harrier`, `harrier_dead` without fire in its engines, and what moves: on each engine a bay whose two lids open and what a laser swings up on, below the nose what carries a gun
behind two doors. The laser and the gun are those of fighter.gltf, 1.4 and 1.7 times as large ("I liked them previously a little bit more where a hatch opened and they popped out of the chassis", Philipp, 2026-12-30). Where they turn and how far they go stands once more in
src/scenes/space/mounts.cpp. Built four times as large with the kit of the corvettes and then made smaller, so that
its plates, hatches and seams have the size that they have on a fighter. Nose along -z, the middle at the origin; muzzles, when they are out, at (0, -3.45, -9.9) and (+-4.1, 3.69, 0), engines at (+-4.1, 0.4, 14.8) with a radius of 1.4.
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
WATCH = {**stuff((0.60, 0.615, 0.635), (0.40, 0.42, 0.45), (0.014, 0.060, 0.27), (0.055, 0.060, 0.070), (0.25, 0.6, 1.0, 6.0)), GLASS: ("canopy", (0.010, 0.013, 0.016), 0, 0.07, None, 1, None)}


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
                f = Field(hull, k, z0, z1, cuts=((1.4, 0, 0, 1.4) if i % 2 else (0, 1.6, 1.6, 0)), stuff=ACCENT if i == 0 or i >= 4 and k == 1 else ARMOUR, wide=0.42)
                if (i, k) in ((2, 1), (4, 3)):                  # ribs in a few places only: on every plate they looked like corrugated iron
                    f.lines(1.6, None, (z0 + z1) / 2 if i % 2 else None)
                if i == 4 and k == 1:
                    f.vents(20, 0, 5, 2.4)
                if i in (1, 5):
                    f.port((z0 + z1) / 2 + 2, 0, 1.7)
                if i == 3:
                    f.stripe(4.6, 7.2, 0.5, SHEET)
                if i == 2 and k == 3:
                    f.hatch(-20, 0), f.hatch(-15.5, 0)
            f = Field(hull, 2, z0, z1, cuts=(0.4,) * 4, stuff=SECOND, wide=0.32)
            if i == 3:
                f.lines(1.3)
            if not (i in (1, 2)):                               # there the canopy stands
                f = Field(hull, 0, z0, z1, cuts=(0, 1.0, 1.0, 0), wide=0.4, stuff=SECOND if i == 0 else ARMOUR)
                if i == 4:
                    f.lines(1.6, None, (z0 + z1) / 2)
            if i not in (1, 2, 3):
                Field(hull, 4, z0, z1, cuts=(0, 1.0, 1.0, 0), wide=0.4)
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
                f = Field(e, k, z0, z1, cuts=((0.9, 0, 0.9, 0) if (i + k) % 2 else (0, 0.9, 0, 0.9)), stuff=ACCENT if i == 0 else SECOND if i == 3 else ARMOUR, wide=0.36, gap=0.32)
                f.vents((z0 + z1) / 2, 0, 5, 1.7) if (i == 3 and k in (1, 6)) else f.lines(1.5, None, (z0 + z1) / 2) if (i, k) in ((2, 0), (1, 6)) else None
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
        # Below the wing a box with four missiles behind their covers.
        s.add(loft([[(30.4 + x * w, -3.8 + y * h, z) for x, y in ((-1, 0.6), (-0.6, 1), (0.6, 1), (1, 0.6), (1, -0.6), (0.6, -1), (-0.6, -1), (-1, -0.6))] for z, w, h in ((-8, 1.3, 1.2), (-5, 2.1, 1.9), (18, 2.2, 2.0), (30, 1.2, 1.1))], SHEET))
        s.add(lathe([(0, -8.2), (1.5, -8.2), (1.5, -7.0), (0, -7.0)], 24, (30.4, -3.8, 0), DARK))
        for dx, dy in ((0.62, 0.62), (0.62, -0.62), (-0.62, 0.62), (-0.62, -0.62)):
            s.add(lathe([(0, -8.35), (0.46, -8.35), (0.52, -8.2), (0, -8.2)], 16, (30.4 + dx, -3.8 + dy, 0), SHEET))
        for z in (-2, 4, 10):
            s.add(box((32.65, -3.8, z), (0.25, 1.6, 3.6), DARK, 0.05))
        # On the engine the bay of a cannon: two walls, a floor, light, and ends that let the air pass.
        x0, z0, z1 = 16.4, BAY[0], BAY[1]
        for side in (1, -1):
            s.add(loft([[(x0 + side * x, y, z) for x, y in ((3.9, 5.6), (3.2, 11.1), (2.65, 11.1), (2.65, 5.6))][::side] for z in (z0, z1)], ARMOUR))
            s.add(box((x0 + side * 2.58, 10.45, (z0 + z1) / 2), (0.14, 0.22, z1 - z0 - 3), LAMP))
            for q in range(7):
                s.add(box((x0 + side * 2.5, 9.2, z0 + 2.5 + q * (z1 - z0 - 5) / 6), (0.3, 2.4, 0.35), STEEL))
        s.add(box((x0, 7.7, (z0 + z1) / 2), (5.4, 0.3, z1 - z0), DARK))
        for za, zb, low, thin in ((z0, z0 - 5.0, 6.5, 0.5), (z1, z1 + 10, 6.9, 0.35)):
            ends = [[(x0 - 3.9 * w, 5.6, z), (x0 - 3.2 * w, y, z), (x0 + 3.2 * w, y, z), (x0 + 3.9 * w, 5.6, z)] for z, w, y in ((za, 1, 11.1), ((za + zb) / 2, 0.86, 9.9), (zb, thin, low))]
            s.add(loft(ends if zb > za else ends[::-1], ACCENT if zb < za else ARMOUR))
        s.add(box((x0, 9.5, z0 - 0.02), (6.3, 3.2, 0.3), SECOND), box((x0, 9.5, z1 + 0.02), (6.3, 3.2, 0.3), SECOND))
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
    # The bay of the large gun below, open at its foot.
    z0, z1 = LOW
    for side in (1, -1):
        s.add(loft([[(side * x, y, z) for x, y in ((3.9, -5.4), (3.6, -11.05), (3.05, -11.05), (3.05, -5.4))][::-side] for z in (z0, z1)], ARMOUR))
        s.add(box((side * 2.98, -10.3, (z0 + z1) / 2), (0.14, 0.22, z1 - z0 - 4), LAMP))
        for q in range(8):
            s.add(box((side * 2.9, -9.2, z0 + 3 + q * (z1 - z0 - 6) / 7), (0.3, 2.6, 0.35), STEEL))
        for z in (-27, -18, -9):
            s.add(box((side * 3.86, -8.4, z), (0.25, 1.8, 4.6), DARK, 0.05))
    s.add(box((0, -7.35, (z0 + z1) / 2), (6.2, 0.3, z1 - z0), DARK))
    for za, zb, low, w1 in ((z0, z0 - 8, -5.6, 0.45), (z1, z1 + 13, -7.6, 0.5)):
        ends = [[(-3.9 * w, -5.2, z), (3.9 * w, -5.2, z), (3.6 * w, y, z), (-3.6 * w, y, z)] for z, w, y in ((za, 1, -11.05), ((za + zb) / 2, 0.86, -10.0), (zb, w1, low))]
        s.add(loft(ends if zb < za else ends[::-1], ARMOUR))
    s.add(box((0, -9.2, z0), (7.1, 3.7, 0.3), SECOND), box((0, -9.2, z1), (7.1, 3.7, 0.3), SECOND))
    s.add(box((0, 0.2, -52.2), (3.2, 0.7, 0.5), LAMP, 0.1))
    return s


def lid(hinge, to, up, long):
    """A cover that is shut: from its hinge (x, y) across to x = `to`. up: 1 for one that lies on top of a bay, -1 for one below. Bright inside, with ribs."""
    s = Ship(27)
    (x, y), (z0, z1) = hinge, long
    wide, side, middle = abs(to - x) - 0.06, math.copysign(1, to - x), (z0 + z1) / 2
    at = x + side * wide / 2
    s.add(box((at, y + 0.10 * up, middle), (wide, 0.30, z1 - z0 - 0.15), ARMOUR, 0.06))
    s.add(box((at, y - 0.14 * up, middle), (wide - 1.2, 0.16, z1 - z0 - 0.9), ACCENT))
    for q in range(8):
        s.add(box((at, y - 0.27 * up, z0 + 1.6 + q * (z1 - z0 - 3.2) / 7), (wide - 1.4, 0.16, 0.45), ARMOUR))
    s.add(box((at, y + 0.27 * up, z0 + 4.5), (wide * 0.72, 0.05, 1.1), ACCENT))
    return s


def arms(at, to, x):
    """What a laser swings up on, a pair at each side of the ship: two beams, a ram beside each, an axle at both ends. at, to: (y, z) of the axle it turns around, which is the middle of the mesh, and of the laser, while it lies there."""
    s = Ship(28)
    (y0, z0), (y1, z1) = at, to
    long, up = math.hypot(y1 - y0, z1 - z0), math.atan2(y1 - y0, z0 - z1)
    for side in (1, -1):
        m = Matrix.Translation((side * x, 0, 0)) @ Matrix.Rotation(up, 4, "X")
        put = lambda *things: s.add(*(moved(t, m) for t in things))
        for q in (1, -1):
            put(box((q * 2.06, 0, -long / 2), (0.40, 0.92, long), STEEL, 0.08), box((q * 2.06, 0.52, -long * 0.42), (0.26, 0.30, long * 0.55), DARK, 0.05))
            put(pipe([(q * 2.20, 0.50, 0.3), (q * 2.20, 0.62, -long * 0.5), (q * 2.20, 0.4, -long)], 0.09, DARK, 8, 0.4))
            for z in (0, -long):
                put(moved(lathe([(0, -0.30), (0.62, -0.30), (0.62, 0.30), (0, 0.30)], 20, (0, 0, 0), STEEL), Matrix.Translation((q * 2.06, 0, z)) @ Matrix.Rotation(math.pi / 2, 4, "Y")))
        for z, r in ((0, 0.24), (-long * 0.42, 0.17)):
            put(moved(lathe([(0, -2.1), (r, -2.1), (r, 2.1), (0, 2.1)], 16, (0, 0, 0), STEEL), Matrix.Translation((0, 0, z)) @ Matrix.Rotation(math.pi / 2, 4, "Y")))
    return s


def posts(at, way, wide, off):
    """What carries the gun: two pairs of pistons that go into the hull. way: 1 upwards. off: how far from its middle they begin."""
    s = Ship(29)
    for z in at:
        for x in (-wide, wide):
            s.add(moved(lathe([(0, off), (0.42, off), (0.42, off + 2.2), (0.60, off + 2.2), (0.60, off + 5.0), (0, off + 5.0)], 14, (0, 0, 0), STEEL), Matrix.Translation((x, 0, z)) @ Matrix.Rotation(math.radians(-90 * way), 4, "X")))
        s.add(box((0, (off + 0.1) * way, z), (2 * wide + 1.0, 0.4, 0.9), STEEL, 0.05))
    return s


BAY, LOW = (-6.5, 8.5), (-31.0, -2.5)


def moving():
    r, h = BAY, LOW
    yield "harrier_lid_right_outer", lid((19.6, 11.2), 16.4, 1, r)
    yield "harrier_lid_right_inner", lid((13.2, 11.2), 16.4, 1, r)
    yield "harrier_lid_left_outer", lid((-19.6, 11.2), -16.4, 1, r)
    yield "harrier_lid_left_inner", lid((-13.2, 11.2), -16.4, 1, r)
    yield "harrier_door_right", lid((3.6, -11.15), 0, -1, h)
    yield "harrier_door_left", lid((-3.6, -11.15), 0, -1, h)
    yield "harrier_arms", arms((8.4, 6.4), (9.408, 0.04), 16.4)
    yield "harrier_gun_posts", posts((-3.0, 6.0), 1, 1.2, 1.35)


def finish(folder):
    file, out = File(), Materials()
    livery(out, "harrier", WATCH)
    out.put(MARKS, {"name": "hull marks", "alphaMode": "MASK", "alphaCutoff": 0.5, "pbrMetallicRoughness": {"baseColorTexture": out.picture("hull/marks_base.png", "hull marks base"), "baseColorFactor": [0.03, 0.045, 0.09, 1], "metallicFactor": 0, "roughnessFactor": 0.6}})
    numbers = {**{k: out.numbers[("harrier", k)] for k in WATCH}, MARKS: out.numbers[MARKS]}
    out.stuff(("dead", FIRE), ("dead fire", (0.03, 0.028, 0.026), 0, 0.9, None, 1, None), "hull", "hull")
    for name, ship in (("harrier", harrier()), *moving()):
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
