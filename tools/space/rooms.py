"""Rooms to sit in: what the cockpits of our ships share. A room is built around the pilot's eyes, x to the right, y up, z back, inside the real glass and the real hull of its ship, so that in first person one sees that ship around
one. Philipp, 2026-12-31: "Make sure the updated cockpit visuals capture the ship chassis around you. It shouldn't obstruct the view annoyingly but still be present especially when you look around", "This is meant for all ships".
What is before the pilot, and what a room is known by, stands in the ship's own file: cockpit_buzzard.py, cockpit_shrike.py, cockpit_gyrfalcon.py. Switches, screens and pictures are those of cockpit.py."""
import math
import os
import random
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cabin
import cockpit as kit
import cockpit_words as words
from cockpit import AMBER, CLOTH, FRAME, GLOW, MIRROR, ORANGE, PAD, PANEL, SCREEN, SHELL, STEEL, add, bezel, both, button, chamfered, frame, knob, lamp, module, plate, put, rounded_line, screw, sign, sweep, toggle, towards_eyes
from flowing import Curve
from shapes import beam, body, box, lathe, loft, moved, pipe, prism, rectangle, tube
from tiled import File, Materials, primitives_of, write


class R:
    """The room that is being built."""
    eyes = Vector()                 # in the ship
    floor, wall = -1.235, 1.185     # how far below his eyes one stands; half its width
    front, back = -3.45, 1.90       # how far it goes
    base = -0.48                    # how high the desks are at his hands
    stuff = {}
    glass = None


def room(eyes, rows, stuff, **more):
    """rows: of the ship's glass, (z, roof line (x, y), sill (x, y), middle of the roof), in the ship. stuff: what is different from the first cockpit."""
    kit.EYES = Vector((0, 0, 0))
    R.eyes, R.stuff = Vector(eyes), {**kit.STUFF, **stuff}
    R.glass = Curve([r[0] - R.eyes.z for r in rows], np.array([[*r[1], *r[2], r[3], 0] for r in rows]))
    for k, v in more.items():
        setattr(R, k, v)


def pane(z):
    """The glass at this place: (its roof line, its sill, the middle of its roof), from the eyes."""
    p = R.glass(z)
    return Vector((p[0], p[1] - R.eyes.y, z)), Vector((p[2], p[3] - R.eyes.y, z)), p[4] - R.eyes.y


def bolt(at, out, r=0.011, stuff=STEEL):
    q = Vector(out).normalized().to_track_quat("Z", "Y").to_matrix().to_4x4()
    q.translation = Vector(at)
    add(moved(lathe([(0, 0.0075), (r * 0.80, 0.0075), (r, 0.0050), (r, 0.0020), (r * 1.45, 0.0016), (r * 1.45, -0.001), (0, -0.001)][::-1], 6, (0, 0, 0), stuff), q))


def cage(hoops=((-1.98, 0.050), (0.16, 0.060)), rail=(0.052, 0.072), latches=(-0.62, 0.42), grab=(-0.30, 0.02), leads=True, roof_from=None):
    """The frame of the glass, from inside: rails along its roof line (from there on) and its sill, hoops across."""
    inwards = lambda p: p - Vector((0, -0.55, p.z))
    def one(s):
        roof = [pane(z)[0] for z in np.linspace(R.front if roof_from is None else roof_from, R.back + 0.05, 17)]
        roof = [Vector((s * (p.x - 0.022), p.y - 0.050, p.z)) for p in roof]
        add(sweep(roof, chamfered(*rail, 0.012), FRAME, inwards), sweep([p + Vector((-s * 0.012, -0.034, 0)) for p in roof], chamfered(0.018, 0.7 * rail[1], 0.006), PAD, inwards))
        for k, (r, stuff) in enumerate(() if not leads else ((0.0075, PAD), (0.0055, ORANGE), (0.0055, STEEL))):        # leads along it, and clips
            add(pipe([p + Vector((s * (0.038 + 0.004 * k), -0.018 - 0.014 * k, 0)) for p in roof[2:-1]], r, stuff, 8, 0.05))
        for p in roof[3:-1:2] if leads else ():
            add(box(p + Vector((s * 0.030, -0.026, 0)), (0.046, 0.058, 0.020), STEEL, 0.004))
        for p in roof[2:-1:2]:
            bolt(p + Vector((-s * 0.024, -0.010, 0.05)), (-s, -0.35, 0), 0.008)
        edge = [pane(z)[1] for z in np.linspace(R.front, R.back + 0.05, 17)]
        edge = [Vector((s * (p.x - 0.055), p.y - 0.030, p.z)) for p in edge]
        side = lambda p: Vector((s, 0.3, 0))
        add(sweep(edge, chamfered(0.085, 0.070, 0.016), SHELL, side), sweep([p + Vector((-s * 0.046, 0.006, 0)) for p in edge[4:]], chamfered(0.020, 0.052, 0.007), PAD, side))
        for i, p in enumerate(edge[5:-1]):
            bolt(p + Vector((-s * 0.012, 0.037, 0.0)), (-s * 0.25, 1, 0), 0.009)
        # latches of the hood, one large lever each
        for z in latches:
            p = pane(z)[1]
            c = Vector((s * (p.x - 0.105), p.y + 0.012, z))
            add(box(c, (0.040, 0.060, 0.110), STEEL, 0.008), box(c + Vector((-s * 0.012, 0.045, 0.02)), (0.022, 0.030, 0.150), ORANGE, 0.007), box(c + Vector((0, -0.045, 0)), (0.052, 0.034, 0.140), FRAME, 0.008))
        # a bar to hold on to, where one climbs in
        if not grab:
            return
        a, b = pane(grab[0])[0], pane(grab[1])[0]
        a, b = Vector((s * (a.x - 0.050), a.y - 0.092, a.z)), Vector((s * (b.x - 0.050), b.y - 0.092, b.z))
        out = Vector((-s * 0.030, -0.055, 0))
        add(pipe([a, a + out, b + out, b], 0.0105, PAD, 10, 0.022), *[box(q, (0.034, 0.020, 0.040), STEEL, 0.005) for q in (a, b)])
    both(one)
    for z, thick in hoops:
        r, e, top = pane(z)
        line = [Vector((e.x - 0.05, e.y, z)), Vector((r.x - 0.03, r.y - 0.045, z)), Vector((0.30, top - 0.050, z)), Vector((-0.30, top - 0.050, z)), Vector((-r.x + 0.03, r.y - 0.045, z)), Vector((-e.x + 0.05, e.y, z))]
        add(sweep(line, chamfered(0.046, thick, 0.011), FRAME, inwards), sweep([p + (Vector((0, -0.55, z)) - p).normalized() * 0.030 for p in line], chamfered(0.016, thick * 0.66, 0.005), PAD, inwards))
        for a, b in zip(line, line[1:]):
            for k in (0.18, 0.5, 0.82):
                p = a.lerp(b, k)
                bolt(p + (Vector((0, -0.55, z)) - p).normalized() * 0.010 + Vector((0, 0, thick / 2)), (0, 0, 1), 0.0085)


def overhead(z=0.10, wide=1.0, flood=True):
    """On the hoop over his head: a box with what one touches once in a flight, and two lamps on arms."""
    top = pane(z)[2]
    m = frame((0, top - 0.105, z), (1, 0, 0), (0, 0.42, -1)) @ Matrix.Diagonal((wide, wide, wide, 1))
    put(m, box((0, 0, -0.030), (0.560, 0.235, 0.050), SHELL, 0.012))
    module(m @ Matrix.Translation((-0.185, 0, -0.005)), 0.170, 0.205, "toggles", 3, ["BUS A", "BUS B", "REACTOR", "FUEL PUMP", "HYD 1", "HYD 2", "COOLANT", "BLEED AIR"]), module(m @ Matrix.Translation((0, 0.045, -0.005)), 0.180, 0.110, "lamps", 4, ["ENGINE L", "ENGINE R", "REACTOR", "GYRO"])
    module(m @ Matrix.Translation((0, -0.062, -0.005)), 0.180, 0.080, "knobs", 5, ["FLOOD", "PANEL LT"]), module(m @ Matrix.Translation((0.185, 0, -0.005)), 0.170, 0.205, "toggles", 6, ["NAV LIGHTS", "DEFROST", "CABIN PRESS", "LIFE SUPPORT", "O2 MIX", "MAG BOOTS", "EXT. PWR", "CANOPY"])
    for s in (-1, 1) if flood else ():
        a = Vector((s * 0.34 * wide, top - 0.095, z - 0.08))
        add(pipe([a, a + Vector((s * 0.03, -0.040, -0.05)), a + Vector((s * 0.035, -0.055, -0.11))], 0.0075, FRAME, 8, 0.015))
        q = Vector((0, -0.75, -0.66)).normalized().to_track_quat("Z", "Y").to_matrix().to_4x4()
        q.translation = a + Vector((s * 0.035, -0.058, -0.115))
        add(moved(lathe([(0, -0.030), (0.016, -0.028), (0.026, -0.005), (0.030, 0.022), (0.026, 0.022), (0.022, 0.004), (0, 0.002)][::-1], 20, (0, 0, 0), SHELL), q), moved(lathe([(0, 0.006), (0.021, 0.006), (0.021, 0.009), (0, 0.009)][::-1], 16, (0, 0, 0), GLOW), q))


def gauge(m, r, turn, name):
    """A round dial behind glass: a rim with four screws, a scale, a needle."""
    put(m, moved(lathe([(r * 0.86, 0.001), (r * 0.86, 0.010), (r * 0.92, 0.0135), (r, 0.012), (r * 1.06, 0.004), (r * 1.06, 0.0)], 36, (0, 0, 0), FRAME), Matrix.Identity(4)), moved(lathe([(0, 0.0010), (r * 0.88, 0.0010), (r * 0.88, 0.0022), (0, 0.0022)][::-1], 32, (0, 0, 0), SCREEN), Matrix.Identity(4)))
    for i in range(23):
        a = math.radians(-132 + 12 * i)
        long_ = i % 5 == 1
        put(m, moved(box((0, r * (0.72 if long_ else 0.755), 0.0026), (0.0021 if long_ else 0.0012, r * (0.17 if long_ else 0.10), 0.0006), GLOW if long_ else PANEL), Matrix.Rotation(-a, 4, "Z")))
    put(m, moved(box((0, r * 0.27, 0.0046), (0.0024, r * 0.86, 0.0012), ORANGE), Matrix.Rotation(turn, 4, "Z")), moved(lathe([(0, 0.0075), (r * 0.13, 0.0065), (r * 0.15, 0.0024), (0, 0.0024)], 16, (0, 0, 0), PAD), Matrix.Identity(4)))
    sign(m, name, 0, -r * 0.50, r * 0.80, r * 0.32, 0.0030)


def ladder(m, wide, high, name, full, stuff=GLOW, many=12):
    """A column of short bars that tells how much there is of something."""
    put(m, prism(rectangle(wide, high, 0.010), -0.020, 0.004, PANEL, 0.003), box((0, 0.012, 0.0045), (wide * 0.62, high * 0.80, 0.003), SCREEN, 0.001))
    for i in range(many):
        put(m, box((0, 0.012 + high * (-0.37 + 0.74 * i / (many - 1)), 0.0068), (wide * (0.34 + 0.16 * i / many), high * 0.030, 0.0016), stuff if i < full * many else FRAME))
    sign(m, name, 0, -high * 0.445, wide * 0.86, high * 0.066, 0.0046)


TOP = lambda z: R.base - 0.055 * min(max((z + 0.55) / 1.0, 0), 1)             # how high the desks are


def desks(screens, at_=(0.610, -0.478, -0.400), boxes=3):
    """Left and right of him: a desk along each wall with modules, a screen on a post, a rest for his arm, the boot of stick or throttle."""
    far, wide = R.wall - 0.015, R.wall - 0.370
    def one(s):
        ring = lambda z, a, b: [Vector((s * x, y, z)) for x, y in ((a, TOP(z) - 0.014), (a + 0.016, TOP(z)), (b, TOP(z)), (b, R.floor), (a + 0.05, R.floor), (a, TOP(z) - 0.42))]
        add(loft([ring(-0.700, 0.375, far), ring(-0.50, 0.360, far), ring(0.10, 0.355, far), ring(1.02, 0.355, far)], SHELL))
        add(sweep([Vector((s * 0.366, TOP(z) - 0.004, z)) for z in (-0.66, -0.50, -0.05, 0.40, 1.00)], chamfered(0.026, 0.024, 0.008), PAD, lambda p: Vector((0, 1, 0))))
        top = lambda x, z: frame((s * x, TOP(z) + 0.0005, z), (1, 0, 0), (0, 0.055 if -0.55 < z < 0.45 else 0, -1))
        # a screen on a post, turned to him
        at, w, h = screens["side_right" if s > 0 else "side_left"]
        m = towards_eyes(at)
        put(m, prism(rectangle(w + 0.052, h + 0.056, 0.020), -0.050, 0.0, SHELL, 0.008))
        bezel(m, w, h, 0.015, 0.014, keys=4)
        c = Vector(at) + (m.to_3x3() @ Vector((0, -0.02, -0.055)))
        add(pipe([c, Vector((s * 0.870, TOP(-0.33) + 0.05, -0.335)), Vector((s * 0.870, TOP(-0.33) - 0.02, -0.335))], 0.020, STEEL, 12), box((s * 0.870, TOP(-0.33) + 0.006, -0.335), (0.110, 0.014, 0.110), FRAME, 0.004))
        module(top(0.455, -0.290), 0.160, 0.170, "buttons", 40 + s, []), module(top(0.780, -0.180), 0.150, 0.150, "toggles", 43 + s, ["DEFROST", "FLOOD", "PANEL LT", "NAV LIGHTS"] if s < 0 else ["COOLANT", "BLEED AIR", "SHIELD GEN", "CARGO LOCK"])
        module(top(0.455, -0.095), 0.160, 0.180, "toggles", 46 + s, []), module(top(0.620, -0.150), 0.140, 0.190, "knobs", 49 + s, ["O2 MIX", "CABIN PRESS"]), module(top(0.930, -0.110), 0.280, 0.130, "lamps", 52 + s, []), module(top(0.930, 0.045), 0.280, 0.150, "vent", 55 + s, [])
        add(box((s * 0.560, TOP(0.18) + 0.024, 0.175), (0.230, 0.052, 0.290), CLOTH, 0.020), box((s * 0.560, TOP(0.18) + 0.002, 0.175), (0.250, 0.016, 0.310), FRAME, 0.004))       # where his arm lies
        plate(top(0.900, 0.230), 0.36, 0.20, PANEL), sign(top(0.900, 0.230) @ Matrix.Translation((0, 0, 0.006)), "stripes", 0, 0.065, 0.30, 0.024), sign(top(0.900, 0.230) @ Matrix.Translation((0, 0, 0.006)), "INSPECTED" if s < 0 else "28 V DC", 0, -0.02, 0.080, 0.032)
        plate(top(0.760, 0.560), 0.66, 0.40, SHELL)
        for k in range(3):                                    # boxes on the rear half: what one takes along
            add(box((s * (0.56 + 0.225 * k), TOP(0.56) + 0.060, 0.565), (0.200, 0.110, 0.300), (SHELL, PANEL, SHELL)[k], 0.014), box((s * (0.56 + 0.225 * k), TOP(0.56) + 0.119, 0.480), (0.120, 0.010, 0.018), STEEL, 0.003))
        # the boot of stick or throttle
        base = Vector((s * at_[0], at_[1], at_[2]))
        add(box(base + Vector((0, -0.010, 0.0)), (0.150, 0.030, 0.180), FRAME, 0.010))
        for k in range(4):
            add(moved(lathe([(0, 0), (0.040 - 0.007 * k, 0), (0.042 - 0.007 * k, 0.004), (0.033 - 0.007 * k, 0.010), (0, 0.010)], 18, (0, 0, 0), PAD), Matrix.Translation(base + Vector((0, 0.004 + 0.009 * k, 0))) @ Matrix.Rotation(-math.pi / 2, 4, "X")))
        # beside the knee: a sheet with holes in it
        knee = frame((s * 0.3535, -0.80, -0.10), (0, 0, -s), (0, 1, 0))
        plate(knee, 0.90, 0.30, PANEL), sign(knee @ Matrix.Translation((0, 0, 0.006)), "KESTREL YARD", 0.28, 0.10, 0.10, 0.040), sign(knee @ Matrix.Translation((0, 0, 0.006)), "SERIAL 0417", 0.28, 0.05, 0.10, 0.040)
    both(one)


def walls():
    """Mats against splinters: quilted, held by large buttons, between ribs that carry the hull."""
    def one(s):
        zs = [z for z in (-1.55, -1.05, -0.55, -0.05, 0.45, 0.95, 1.45, 1.95) if z < R.back + 0.06]
        for a, b in zip(zs, zs[1:]):
            z = (a + b) / 2
            sill = pane(z)[1].y - 0.075
            low = max(TOP(z) + 0.02, R.floor) if -0.75 < z < 1.05 else R.floor + 0.10
            high = sill - low
            if high < 0.12:
                continue
            m = frame((s * (R.wall - 0.010), (low + sill) / 2, z), (0, 0, s), (0, 1, 0))
            rows, cols = max(1, round(high / 0.155)), 3
            for i in range(cols):
                for j in range(rows):
                    w, h = 0.43 / cols, (high - 0.02) / rows
                    put(m, moved(prism(rectangle(w - 0.004, h - 0.004, 0.020), -0.004, 0.026, CLOTH, 0.016), Matrix.Translation(((i - (cols - 1) / 2) * w, (j - (rows - 1) / 2) * h, 0))))
                    if i < cols - 1:
                        q = m @ Matrix.Translation(((i - (cols - 1) / 2 + 0.5) * w, (j - (rows - 1) / 2) * h, 0.012))
                        add(moved(lathe([(0, 0.0), (0.0085, 0.0), (0.0085, 0.004), (0.004, 0.0065), (0, 0.0065)], 12, (0, 0, 0), STEEL), q))
        for z in zs[1:-1]:
            sill = pane(z)[1].y - 0.07
            add(sweep([Vector((s * (R.wall - 0.020), sill, z)), Vector((s * (R.wall - 0.024), (sill + R.floor) / 2, z)), Vector((s * (R.wall - 0.024), R.floor, z))], chamfered(0.044, 0.052, 0.009), SHELL, lambda p: Vector((s, 0, 0))))
            for y in np.arange(sill - 0.06, TOP(z), -0.13):
                bolt((s * (R.wall - 0.043), y, z), (-s, 0, 0), 0.009)
        for k, (r, stuff) in enumerate(((0.014, FRAME), (0.009, STEEL), (0.009, ORANGE))):     # below the sill
            add(pipe([Vector((s * (R.wall - 0.060), pane(z)[1].y - 0.105 - 0.028 * k, z)) for z in np.linspace(-1.5, R.back, 9)], r, stuff, 10, 0.05))
    both(one)


def floor_and_nose(drop=0.20, ribs=9, feet=0.165):
    """What he stands on, pedals, and the deck before the brow, down into the nose."""
    add(box((0, R.floor - 0.02, 0.1), (2 * R.wall, 0.04, 4.0), SHELL))
    for i in range(26):
        add(box((0, R.floor + 0.006, -1.35 + 0.125 * i), (0.66, 0.012, 0.055), PAD, 0.004))
    for s in (-1, 1):                                       # pedals
        t = Matrix.Translation((s * feet, R.floor + 0.22, -1.02)) @ Matrix.Rotation(-0.55, 4, "X")
        add(moved(box((0, 0, 0), (0.130, 0.200, 0.024), STEEL, 0.006), t), pipe([(s * feet, R.floor + 0.16, -1.05), (s * feet, R.floor + 0.05, -1.22), (s * feet, R.floor + 0.30, -1.42)], 0.018, FRAME, 8))
        for k in range(5):
            add(moved(box((0, -0.072 + 0.036 * k, 0.014), (0.112, 0.012, 0.008), PAD, 0.002), t))
    # the deck before the brow, down into the nose: ribbed sheet with two ducts that keep the glass clear
    rings = []
    for z in np.linspace(-1.34, R.front, 5):
        e = pane(z)[1]
        y = min(e.y - 0.02, -0.335 - drop * (-1.34 - z))
        w = e.x - 0.02
        rings.append([Vector((x * w, y + 0.030 * (1 - x * x), z)) for x in np.linspace(-1, 1, 9)] + [Vector((w, y - 0.12, z)), Vector((-w, y - 0.12, z))])
    add(loft(rings, FRAME))
    for i in range(ribs):
        z = -1.45 - 0.155 * i
        e = pane(z)[1]
        y = min(e.y - 0.02, -0.335 - drop * (-1.34 - z))
        add(box((0, y + 0.036, z), (0.62, 0.012, 0.030), PANEL, 0.004))
        for s in (-1, 1):
            add(box((s * (e.x - 0.17), y + 0.020, z), (0.170, 0.012, 0.060), PAD, 0.003), box((s * (e.x - 0.17), y + 0.030, z), (0.150, 0.006, 0.012), STEEL, 0.002))


def seat(soft=(0.020, 0.024)):
    """The kit's own seat, wider and on two struts that take the blows."""
    first = len(kit.THINGS)
    kit.seat()
    shift = Matrix.Translation((0, -1.13, 3.92))
    for t in kit.THINGS[first:]:
        moved(t, shift)
    for s in (-1, 1):
        add(box((s * 0.262, -0.78, -0.02), (0.050, 0.150, 0.50), CLOTH, soft[0]), box((s * 0.258, -0.42, 0.330), (0.060, 0.62, 0.150), CLOTH, soft[1], Matrix.Rotation(-0.14, 3, "X")))
        a, b = Vector((s * 0.170, R.floor + 0.02, 0.55)), Vector((s * 0.170, -0.32, 0.470))
        add(pipe([a, a.lerp(b, 0.55)], 0.030, SHELL, 16), pipe([a.lerp(b, 0.5), b], 0.017, STEEL, 14), box(a, (0.10, 0.05, 0.10), FRAME, 0.008), box(b, (0.07, 0.06, 0.07), FRAME, 0.008))
        for k in range(9):
            add(moved(lathe([(0.032, -0.006), (0.038, -0.002), (0.038, 0.002), (0.032, 0.006)], 18, (0, 0, 0), FRAME), Matrix.Translation(a.lerp(b, 0.08 + 0.05 * k)) @ (b - a).to_track_quat("Z", "Y").to_matrix().to_4x4()))
    add(box((0, R.floor + 0.10, 0.02), (0.44, 0.20, 0.60), SHELL, 0.02), box((0, R.floor + 0.215, 0.02), (0.50, 0.030, 0.66), STEEL, 0.006))


def behind():
    """The wall at his back: a door to the rest of the ship, what he breathes, and boxes with straps."""
    z, k_ = R.back, R.wall / 1.185
    r, e, top = pane(z)
    ring = [(R.wall, R.floor), (e.x - 0.03, e.y), (r.x - 0.02, r.y - 0.03), (0, top - 0.03), (-r.x + 0.02, r.y - 0.03), (-e.x + 0.03, e.y), (-R.wall, R.floor)]
    add(loft([[(x, y, q) for x, y in ring] for q in (z, z + 0.08)], SHELL))
    m = frame((0, -0.36, z), (1, 0, 0), (0, 1, 0))
    put(m, prism(rectangle(0.86, 1.62, 0.12), 0.0, 0.040, FRAME, 0.010), prism(rectangle(0.70, 1.46, 0.09), 0.030, 0.062, PANEL, 0.010))
    for y in (-0.50, -0.17, 0.17, 0.50):
        put(m, prism(rectangle(0.56, 0.055, 0.012), 0.060, 0.078, SHELL, 0.005))
    q = m @ Matrix.Translation((0.22, 0, 0.070))
    add(moved(lathe([(0.085, 0.030), (0.095, 0.022), (0.105, 0.030), (0.095, 0.040)], 32, (0, 0, 0), STEEL), q), *[moved(box((0, 0.045, 0.031), (0.012, 0.095, 0.010), STEEL, 0.002), q @ Matrix.Rotation(a, 4, "Z")) for a in (0, 2.094, 4.189)], moved(lathe([(0, 0), (0.026, 0), (0.026, 0.040), (0, 0.040)], 20, (0, 0, 0), FRAME), q))
    sign(m, "HATCH", 0, 0.66, 0.16, 0.060, 0.066), sign(m, "stripes", 0, -0.66, 0.50, 0.040, 0.066)
    for s in (-1, 1):
        for k, x in enumerate((0.60, 0.78)):
            at = Matrix.Translation((s * x * k_, -0.92, z - 0.13)) @ Matrix.Rotation(-math.pi / 2, 4, "X")
            add(moved(lathe([(0, 0), (0.050, 0.004), (0.078, 0.030), (0.082, 0.060), (0.082, 0.62), (0.066, 0.68), (0.030, 0.70), (0.026, 0.74), (0, 0.74)], 28, (0, 0, 0), (ORANGE, PANEL)[(k + (s > 0)) % 2]), at))
            for y in (0.16, 0.50):
                add(moved(lathe([(0.0835, -0.016), (0.089, -0.013), (0.089, 0.013), (0.0835, 0.016)], 28, (0, 0, 0), STEEL), at @ Matrix.Translation((0, 0, y))))
        add(box((s * 0.72 * k_, 0.06, z - 0.11), (0.46 * k_, 0.26, 0.20), SHELL, 0.018), box((s * 0.72 * k_, 0.13, z - 0.217), (0.10, 0.030, 0.018), STEEL, 0.004), *[box((s * 0.72 * k_ + a, 0.06, z - 0.214), (0.030, 0.265, 0.008), CLOTH, 0.002) for a in (-0.15, 0.15)])
        for k in range(4):
            x = s * k_ * (0.955 + 0.038 * k)
            add(pipe([(x, R.floor + 0.05, z - 0.03), (x, -0.10 - 0.03 * k, z - 0.03), (x * 0.97, 0.12, z - 0.04)], 0.012 + 0.003 * (k % 2), (FRAME, STEEL, ORANGE, PAD)[k], 10))
    add(box((0, top - 0.17, z - 0.03), (0.44, 0.030, 0.030), GLOW, 0.004), box((0, top - 0.145, z - 0.03), (0.48, 0.022, 0.050), FRAME, 0.005))


def finish(folder, name, lights=(1.0, 0.74, 0.42), pilot=False):
    """cockpit_<name>, its stick and throttle, and with `pilot` whoever sits there, who is seen from outside only (else he is in the file of the hull: hull_kit.finish, inside)."""
    file, kinds = File(), Materials()
    for stuff, what in R.stuff.items():
        kinds.stuff(stuff, what, "cockpit", "cockpit")
    kinds.put(kit.PLATES, {"name": kit.PLATES, "pbrMetallicRoughness": {"baseColorTexture": kinds.picture("cockpit/plates_base.png", "cockpit plates base"), "metallicFactor": 0, "roughnessFactor": 0.5},
                           "emissiveTexture": kinds.picture("cockpit/plates_glow.png", "cockpit plates glow"), "emissiveFactor": list(lights), "extensions": {"KHR_materials_emissive_strength": {"emissiveStrength": 1.5}}})
    for k, what in cabin.STUFFS.items() if pilot else ():
        kinds.stuff(("pilot", k), (f"pilot {what[0]}", *what[1:]), "hull", "hull")
    for k in (SHELL, PANEL, FRAME, PAD, CLOTH, STEEL, ORANGE, SCREEN, MIRROR, GLOW, AMBER):      # all rooms have as many stuffs as the first cockpit: they take each other's place
        add(box((0, R.floor - 0.03, 0), (0.002, 0.002, 0.002), k))
    into = Matrix.Translation(R.eyes)
    for t in kit.THINGS:
        moved(t, into)
    signs = [([into @ p for p in c], n) for c, n in kit.SIGNS]
    file.mesh(f"cockpit_{name}", primitives_of(file, kit.THINGS, signs, kinds.numbers, R.stuff, kit.PLATES, words.corners))
    parts = {STEEL, PAD, FRAME, ORANGE}
    file.mesh(f"stick_{name}", primitives_of(file, kit.stick(), [], kinds.numbers, R.stuff, needs=parts)), file.mesh(f"throttle_{name}", primitives_of(file, kit.throttle(), [], kinds.numbers, R.stuff, needs=parts))
    if not pilot:
        return write(file, kinds, folder, f"cockpit_{name}", f"cockpit_{name}.py")
    him = [moved(t, Matrix.Translation(R.eyes + Vector((0, -0.735, 0.115)))) for t in cabin.pilot()]
    own = {**cabin.STUFFS, "dark": ("strap", (0.03, 0.03, 0.03), 0, 0.8, None, 1, None), "steel": ("buckle", (0.33, 0.325, 0.32), 1, 0.5, None, 1, None), "duct": ("valve", (0.11, 0.11, 0.10), 0.7, 0.5, None, 1, None)}
    for k in ("dark", "steel", "duct"):
        kinds.stuff(("pilot", k), (f"pilot {own[k][0]}", *own[k][1:]), "hull", "hull")
    file.mesh(f"pilot_{name}", primitives_of(file, him, [], {k: kinds.numbers[("pilot", k)] for k in own}, own))
    write(file, kinds, folder, f"cockpit_{name}", f"cockpit_{name}.py")


def begin():
    for t in list(bpy.data.objects):
        bpy.data.objects.remove(t)
