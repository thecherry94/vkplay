"""Where one sits in a Buzzard: the inside of an armoured car. A wide room with quilted mats on its walls, a brow of steel over the instruments, a round scope in a ring that one could stand on, gauges with needles, five levers
for five engines, and at the right the feed of the gun that lies on the roof beside. The seat is at the left of the ship, so the nose with its armour stretches away to the right.
  blender --background --factory-startup --python tools/space/cockpit_buzzard.py -- assets/models/space
writes cockpit_buzzard.gltf and .bin: `cockpit_buzzard`, with its stick and throttle, and `pilot_buzzard`, whom one sees from outside only. Philipp, 2026-12-31: "make sure the cockpit internals and POV view are unique and just
as high quality and detailed like the new ship upgrades", and of this one: "Loving the cockpit design being off center".
Kit, pictures and small plates are those of cockpit.py. Everything here is counted from the pilot's eyes, x to the right, y up, z back, and is moved into the ship at the end; the glass over it is SKY_ROWS in buzzard.py."""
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
from cockpit import AMBER, CLOTH, FRAME, GLOW, ORANGE, PAD, PANEL, SCREEN, SHELL, STEEL, add, bezel, both, button, chamfered, frame, knob, lamp, module, plate, put, rounded_line, screw, sign, sweep, toggle, towards_eyes
from shapes import beam, body, box, lathe, loft, moved, pipe, prism, rectangle, tube
from tiled import File, Materials, primitives_of, write

EYES = Vector((-3.30, 2.97, -6.07))                       # in the ship; kCockpits in cockpit.cpp
kit.EYES = Vector((0, 0, 0))
STUFF = {**kit.STUFF,
         SHELL: ("cockpit olive", (0.088, 0.099, 0.063), 0, 1.0, "paint", 0.42, None),
         PANEL: ("cockpit grey", (0.150, 0.152, 0.136), 0, 0.9, "paint", 0.36, None),
         CLOTH: ("cockpit mat", (0.165, 0.137, 0.085), 0, 1.0, "weave", 0.10, None),
         ORANGE: ("cockpit yellow", (0.50, 0.315, 0.030), 0, 0.85, "paint", 0.30, None),
         GLOW: ("cockpit amber light", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (1.0, 0.56, 0.20, 1.7)),
         AMBER: ("cockpit green", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (0.30, 1.0, 0.45, 1.2))}
SCREENS = {                                                 # middle, wide, high: the same in cockpit.cpp
    "middle": ((0, -0.374, -0.790), 0.372, 0.214), "left": ((-0.500, -0.346, -0.700), 0.262, 0.203), "right": ((0.500, -0.346, -0.700), 0.262, 0.203),
    "side_left": ((-0.840, -0.380, -0.270), 0.176, 0.135), "side_right": ((0.840, -0.380, -0.270), 0.176, 0.135)}
FLOOR, WALL = -1.235, 1.185
ROWS = [(-9.75, (0.52, 1.08), (0.98, 0.80), 1.10), (-7.9, (0.74, 2.45), (1.26, 1.72), 2.50), (-5.5, (0.80, 3.56), (1.36, 2.70), 3.62), (-3.5, (0.80, 3.74), (1.32, 3.02), 3.80)]


def pane(z):
    """The glass at this place: (its roof line, its sill, the middle of its roof), from the eyes."""
    from flowing import Curve
    global _pane
    if "_pane" not in globals():
        _pane = Curve([r[0] - EYES.z for r in ROWS], np.array([[*r[1], *r[2], r[3], 0] for r in ROWS]))
    p = _pane(z)
    return Vector((p[0], p[1] - EYES.y, z)), Vector((p[2], p[3] - EYES.y, z)), p[4] - EYES.y


def bolt(at, out, r=0.011, stuff=STEEL):
    q = Vector(out).normalized().to_track_quat("Z", "Y").to_matrix().to_4x4()
    q.translation = Vector(at)
    add(moved(lathe([(0, 0.0075), (r * 0.80, 0.0075), (r, 0.0050), (r, 0.0020), (r * 1.45, 0.0016), (r * 1.45, -0.001), (0, -0.001)][::-1], 6, (0, 0, 0), stuff), q))


# ---------------------------------------------------------------- the frame of the glass, from inside

def cage():
    inwards = lambda p: p - Vector((0, -0.55, p.z))
    def one(s):
        roof = [pane(z)[0] for z in np.linspace(-3.45, 1.95, 17)]
        roof = [Vector((s * (p.x - 0.022), p.y - 0.050, p.z)) for p in roof]
        add(sweep(roof, chamfered(0.052, 0.072, 0.012), FRAME, inwards), sweep([p + Vector((-s * 0.012, -0.034, 0)) for p in roof], chamfered(0.018, 0.050, 0.006), PAD, inwards))
        for k, (r, stuff) in enumerate(((0.0075, PAD), (0.0055, ORANGE), (0.0055, STEEL))):        # leads along it, and clips
            add(pipe([p + Vector((s * (0.038 + 0.004 * k), -0.018 - 0.014 * k, 0)) for p in roof[2:-1]], r, stuff, 8, 0.05))
        for p in roof[3:-1:2]:
            add(box(p + Vector((s * 0.030, -0.026, 0)), (0.046, 0.058, 0.020), STEEL, 0.004))
        for p in roof[2:-1:2]:
            bolt(p + Vector((-s * 0.024, -0.010, 0.05)), (-s, -0.35, 0), 0.008)
        edge = [pane(z)[1] for z in np.linspace(-3.45, 1.95, 17)]
        edge = [Vector((s * (p.x - 0.055), p.y - 0.030, p.z)) for p in edge]
        side = lambda p: Vector((s, 0.3, 0))
        add(sweep(edge, chamfered(0.085, 0.070, 0.016), SHELL, side), sweep([p + Vector((-s * 0.046, 0.006, 0)) for p in edge[4:]], chamfered(0.020, 0.052, 0.007), PAD, side))
        for i, p in enumerate(edge[5:-1]):
            bolt(p + Vector((-s * 0.012, 0.037, 0.0)), (-s * 0.25, 1, 0), 0.009)
        # latches of the hood, one large lever each
        for z in (-0.62, 0.42):
            p = pane(z)[1]
            c = Vector((s * (p.x - 0.105), p.y + 0.012, z))
            add(box(c, (0.040, 0.060, 0.110), STEEL, 0.008), box(c + Vector((-s * 0.012, 0.045, 0.02)), (0.022, 0.030, 0.150), ORANGE, 0.007), box(c + Vector((0, -0.045, 0)), (0.052, 0.034, 0.140), FRAME, 0.008))
        # a bar to hold on to, where one climbs in
        a, b = pane(-0.30)[0], pane(0.02)[0]
        a, b = Vector((s * (a.x - 0.050), a.y - 0.092, a.z)), Vector((s * (b.x - 0.050), b.y - 0.092, b.z))
        out = Vector((-s * 0.030, -0.055, 0))
        add(pipe([a, a + out, b + out, b], 0.0105, PAD, 10, 0.022), *[box(q, (0.034, 0.020, 0.040), STEEL, 0.005) for q in (a, b)])
    both(one)
    for z, thick in ((-1.98, 0.050), (0.16, 0.060)):
        r, e, top = pane(z)
        line = [Vector((e.x - 0.05, e.y, z)), Vector((r.x - 0.03, r.y - 0.045, z)), Vector((0.30, top - 0.050, z)), Vector((-0.30, top - 0.050, z)), Vector((-r.x + 0.03, r.y - 0.045, z)), Vector((-e.x + 0.05, e.y, z))]
        add(sweep(line, chamfered(0.046, thick, 0.011), FRAME, inwards), sweep([p + (Vector((0, -0.55, z)) - p).normalized() * 0.030 for p in line], chamfered(0.016, thick * 0.66, 0.005), PAD, inwards))
        for a, b in zip(line, line[1:]):
            for k in (0.18, 0.5, 0.82):
                p = a.lerp(b, k)
                bolt(p + (Vector((0, -0.55, z)) - p).normalized() * 0.010 + Vector((0, 0, thick / 2)), (0, 0, 1), 0.0085)
    # overhead, on the hoop: a box with what one touches once in a flight, two lamps on arms, and the telescope that is folded up
    top = pane(0.10)[2]
    m = frame((0, top - 0.105, 0.10), (1, 0, 0), (0, 0.42, -1))
    put(m, box((0, 0, -0.030), (0.560, 0.235, 0.050), SHELL, 0.012))
    module(m @ Matrix.Translation((-0.185, 0, -0.005)), 0.170, 0.205, "toggles", 3, ["BUS A", "BUS B", "REACTOR", "FUEL PUMP", "HYD 1", "HYD 2", "COOLANT", "BLEED AIR"]), module(m @ Matrix.Translation((0, 0.045, -0.005)), 0.180, 0.110, "lamps", 4, ["ENGINE L", "ENGINE R", "REACTOR", "GYRO"])
    module(m @ Matrix.Translation((0, -0.062, -0.005)), 0.180, 0.080, "knobs", 5, ["FLOOD", "PANEL LT"]), module(m @ Matrix.Translation((0.185, 0, -0.005)), 0.170, 0.205, "toggles", 6, ["NAV LIGHTS", "DEFROST", "CABIN PRESS", "LIFE SUPPORT", "O2 MIX", "MAG BOOTS", "EXT. PWR", "CANOPY"])
    for s in (-1, 1):
        a = Vector((s * 0.34, top - 0.095, 0.02))
        add(pipe([a, a + Vector((s * 0.03, -0.040, -0.05)), a + Vector((s * 0.035, -0.055, -0.11))], 0.0075, FRAME, 8, 0.015))
        q = Vector((0, -0.75, -0.66)).normalized().to_track_quat("Z", "Y").to_matrix().to_4x4()
        q.translation = a + Vector((s * 0.035, -0.058, -0.115))
        add(moved(lathe([(0, -0.030), (0.016, -0.028), (0.026, -0.005), (0.030, 0.022), (0.026, 0.022), (0.022, 0.004), (0, 0.002)][::-1], 20, (0, 0, 0), SHELL), q), moved(lathe([(0, 0.006), (0.021, 0.006), (0.021, 0.009), (0, 0.009)][::-1], 16, (0, 0, 0), GLOW), q))


# ---------------------------------------------------------------- the instruments below a brow of steel

BROW = [(-1.10, -0.262, -0.395), (-0.790, -0.236, -0.560), (-0.360, -0.232, -0.830), (0.360, -0.232, -0.830), (0.790, -0.236, -0.560), (1.10, -0.262, -0.395)]


def board():
    brow = [Vector(p) for p in BROW]
    # A plate of armour bent at four places: its lip, its upper side, and what it covers.
    def ring(p, ahead):
        return [p + ahead * 0.012 + Vector((0, -0.030, 0)), p + Vector((0, -0.024, 0)), p + Vector((0, 0.004, 0)), p + ahead * 0.014 + Vector((0, 0.018, 0)), p + ahead * 0.30 + Vector((0, 0.004, 0)), p + ahead * 0.56 + Vector((0, -0.105, 0)), p + ahead * 0.56 + Vector((0, -0.145, 0)), p + ahead * 0.07 + Vector((0, -0.022, 0))]
    way = [Vector((0.42, 0, -0.90)), Vector((0.30, 0, -0.95)), Vector((0.10, 0, -1)), Vector((-0.10, 0, -1)), Vector((-0.30, 0, -0.95)), Vector((-0.42, 0, -0.90))]
    add(loft([ring(p, a) for p, a in zip(brow, way)], SHELL))
    add(sweep([p + Vector((0, -0.010, 0.006)) for p in brow], chamfered(0.026, 0.034, 0.009), PAD, lambda p: Vector((0, 0.2, 1))))
    for a, b, w0, w1 in zip(brow, brow[1:], way, way[1:]):
        for k in np.linspace(0.08, 0.92, max(3, round((b - a).length / 0.14))):
            for d in (0.052, 0.255):
                bolt(a.lerp(b, k) + w0.lerp(w1, k) * d + Vector((0, 0.0125, 0)), (0, 1, 0.05), 0.0095)
        c, n = a.lerp(b, 0.5) + w0.lerp(w1, 0.5) * 0.155 + Vector((0, 0.0130, 0)), (b - a).normalized()          # a second sheet, welded on
        m = frame(c, n, w0.lerp(w1, 0.5) + Vector((0, -0.045, 0)))
        put(m, prism(rectangle((b - a).length * 0.72, 0.135, 0.020), -0.002, 0.0075, SHELL, 0.003))
    # a strip of light below the lip
    add(sweep([p + Vector((0, -0.036, -0.022)) for p in brow[1:-1]], chamfered(0.006, 0.010, 0.0015), GLOW, lambda p: Vector((0, -1, 0.2))))
    # behind the screens one body with a face for each of them
    line = [(-1.12, -0.38, -0.36), (-0.80, -0.350, -0.545), (-0.655, -0.346, -0.640), (-0.345, -0.360, -0.790), (0, -0.374, -0.822), (0.345, -0.360, -0.790), (0.655, -0.346, -0.640), (0.80, -0.350, -0.545), (1.12, -0.38, -0.36)]
    rings = []
    for i, p in enumerate(line):
        p = Vector(p)
        n = Vector((-p.x * 0.9, -p.y, -p.z)).normalized()
        d = (Vector(line[min(i + 1, 8)]) - Vector(line[max(i - 1, 0)])).normalized()
        u = n.cross(d).normalized()
        u = u if u.y > 0 else -u
        rings.append([p + u * 0.120 - n * 0.004, p - u * 0.150 - n * 0.004, p - u * 0.185 - n * 0.045, Vector((p.x, FLOOR + 0.35, p.z - 0.10)), Vector((p.x, FLOOR + 0.35, p.z - 0.34)), p + u * 0.105 - n * 0.26])
    add(loft(rings, PANEL))
    frames = {k: towards_eyes(at) for k, (at, _, _) in SCREENS.items()}
    for k in ("left", "right"):
        _, w, h = SCREENS[k]
        put(frames[k], prism(rectangle(w + 0.070, h + 0.072, 0.024), -0.030, 0.0, SHELL, 0.006))
        bezel(frames[k], w, h, 0.017, 0.016, keys=6)
    # the scope: a screen in a heavy frame, and on it the ring in which the picture of what is around floats
    m = frames["middle"]
    _, w, h = SCREENS["middle"]
    put(m, prism(rectangle(w + 0.085, h + 0.088, 0.044), -0.034, 0.002, SHELL, 0.008))
    bezel(m, w, h, 0.019, 0.018)
    ring_ = [(0.112, 0.004), (0.112, 0.020), (0.1155, 0.026), (0.1225, 0.026), (0.1265, 0.020), (0.1265, 0.004)]
    put(m, moved(lathe(ring_, 64, (0, 0, 0), STEEL), Matrix.Translation((0, 0, 0))))
    for i in range(12):
        a = 2 * math.pi * i / 12
        put(m, moved(box((0, 0.1192, 0.0275), (0.0030 if i % 3 else 0.0060, 0.0085, 0.0015), PAD if i % 3 else ORANGE), Matrix.Rotation(a, 4, "Z")))
    for a in (45, 135, 225, 315):
        put(m, moved(box((0, 0.1335, 0.010), (0.030, 0.018, 0.018), STEEL, 0.004), Matrix.Rotation(math.radians(a), 4, "Z")))
    for x in (-1, 1):
        for y in (-1, 1):
            n = m.to_3x3() @ Vector((0, 0, 1))
            bolt(m @ Vector((x * (w / 2 + 0.030), y * (h / 2 + 0.031), 0.002)), n, 0.0085)
    # gauges with needles between scope and screens
    for s in (-1, 1):
        t = towards_eyes((s * 0.290, -0.358, -0.768))
        put(t, prism(rectangle(0.112, 0.232, 0.016), -0.026, 0.004, PANEL, 0.004))
        for i, y in enumerate((0.058, -0.056)):
            gauge(t @ Matrix.Translation((0, y, 0.004)), 0.047, (0.9 if s < 0 else -0.5) - 1.3 * i, ("HYD 1", "COOLANT")[i] if s < 0 else ("REACTOR", "CAPACITOR")[i])
    # outside of the screens: what is switched in a fight
    for s in (-1, 1):
        t = towards_eyes((s * 0.748, -0.345, -0.560), 0.9)
        module(t, 0.150, 0.190, "toggles", 21 + s, ["ENGINE L", "ENGINE R", "IGNITION", "BOOST", "RCS", "GYRO", "YAW DAMP", "TRIM"] if s < 0 else ["RACK 1", "RACK 2", "LASER L", "LASER R", "GUN SLED", "FLARES", "MASTER ARM", "HATCH"])
        t = towards_eyes((s * 0.955, -0.372, -0.430), 0.9)
        module(t, 0.180, 0.100, "knobs", 31 + s, ["COMMS", "RADAR", "TRANSPONDER"] if s < 0 else ["SHIELD GEN", "CAPACITOR", "HEAT"]), module(t @ Matrix.Translation((0, 0.085, 0)), 0.180, 0.056, "lamps", 33 + s, ["TEST", "RESET", "AUTO", "HOLD"])
    # below the scope, tilted towards the hands: keys as large as thumbs in gloves
    below = m @ Matrix.Translation((0, -0.192, 0.010)) @ Matrix.Rotation(-0.62, 4, "X")
    put(below, box((0, 0, -0.016), (0.94, 0.112, 0.030), SHELL, 0.010))
    for i in range(9):
        x = -0.40 + 0.100 * i
        t = below @ Matrix.Translation((x, 0, 0.0))
        plate(t, 0.092, 0.092, PANEL, 0.005, 0.007)
        if i in (0, 8):
            toggle(t @ Matrix.Translation((0, 0, 0.005)), 0, -0.010, True, ORANGE), sign(t @ Matrix.Translation((0, 0, 0.005)), "FIRE L" if i == 0 else "FIRE R", 0, 0.030, 0.052, 0.020)
        else:
            c = random.Random(70 + i)
            for a in (-0.0195, 0.0195):
                for b in (-0.018, 0.018):
                    button(t @ Matrix.Translation((0, 0, 0.004)), a, b, c.choices((PAD, SHELL, GLOW, AMBER, ORANGE), (9, 4, 1.3, 0.6, 0.7))[0], 0.030, 0.026)
    # lamps that tell of trouble: in a row on the brow, left and right of the view
    for s, names in ((-1, ("HULL", "SHIELD", "HEAT", "MASTER CAUTION")), (1, ("MISSILE", "MASS LOCK", "FUEL LOW", "O2 LOW"))):
        t = towards_eyes((s * 0.400, -0.186, -0.850))
        put(t, box((0, 0, -0.014), (0.140, 0.050, 0.030), FRAME, 0.006))
        for i, n in enumerate(names):
            x, y = (-0.034 if i % 2 == 0 else 0.034), (0.0112 if i < 2 else -0.0112)
            put(t, box((x, y, 0.001), (0.062, 0.0190, 0.004), SCREEN, 0.001)), sign(t, n, x, y, 0.059, 0.0170, 0.0034)
    # what throws marks onto the glass: a box with a lens between two cheeks
    add(box((0, -0.206, -1.010), (0.190, 0.030, 0.150), SHELL, 0.008), box((0, -0.189, -1.010), (0.128, 0.005, 0.092), SCREEN, 0.0015), *[box((s * 0.105, -0.192, -1.010), (0.018, 0.056, 0.170), STEEL, 0.006) for s in (-1, 1)])


def gauge(m, r, turn, name):
    """A round dial behind glass: a rim with four screws, a scale, a needle."""
    put(m, moved(lathe([(r * 0.86, 0.001), (r * 0.86, 0.010), (r * 0.92, 0.0135), (r, 0.012), (r * 1.06, 0.004), (r * 1.06, 0.0)], 36, (0, 0, 0), FRAME), Matrix.Identity(4)), moved(lathe([(0, 0.0010), (r * 0.88, 0.0010), (r * 0.88, 0.0022), (0, 0.0022)][::-1], 32, (0, 0, 0), SCREEN), Matrix.Identity(4)))
    for i in range(23):
        a = math.radians(-132 + 12 * i)
        long_ = i % 5 == 1
        put(m, moved(box((0, r * (0.72 if long_ else 0.755), 0.0026), (0.0021 if long_ else 0.0012, r * (0.17 if long_ else 0.10), 0.0006), GLOW if long_ else PANEL), Matrix.Rotation(-a, 4, "Z")))
    put(m, moved(box((0, r * 0.27, 0.0046), (0.0024, r * 0.86, 0.0012), ORANGE), Matrix.Rotation(turn, 4, "Z")), moved(lathe([(0, 0.0075), (r * 0.13, 0.0065), (r * 0.15, 0.0024), (0, 0.0024)], 16, (0, 0, 0), PAD), Matrix.Identity(4)))
    sign(m, name, 0, -r * 0.50, r * 0.80, r * 0.32, 0.0030)


# ---------------------------------------------------------------- left and right of him

TOP = lambda z: -0.480 - 0.055 * min(max((z + 0.55) / 1.0, 0), 1)             # how high the desks are


def desks():
    def one(s):
        ring = lambda z, a, b: [Vector((s * x, y, z)) for x, y in ((a, TOP(z) - 0.014), (a + 0.016, TOP(z)), (b, TOP(z)), (b, FLOOR), (a + 0.05, FLOOR), (a, TOP(z) - 0.42))]
        add(loft([ring(-0.700, 0.375, 1.17), ring(-0.50, 0.360, 1.17), ring(0.10, 0.355, 1.17), ring(1.02, 0.355, 1.17)], SHELL))
        add(sweep([Vector((s * 0.366, TOP(z) - 0.004, z)) for z in (-0.66, -0.50, -0.05, 0.40, 1.00)], chamfered(0.026, 0.024, 0.008), PAD, lambda p: Vector((0, 1, 0))))
        top = lambda x, z: frame((s * x, TOP(z) + 0.0005, z), (1, 0, 0), (0, 0.055 if -0.55 < z < 0.45 else 0, -1))
        # a screen on a post, turned to him
        at, w, h = SCREENS["side_right" if s > 0 else "side_left"]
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
        base = Vector((s * 0.610, -0.478, -0.400))
        add(box(base + Vector((0, -0.010, 0.0)), (0.150, 0.030, 0.180), FRAME, 0.010))
        for k in range(4):
            add(moved(lathe([(0, 0), (0.040 - 0.007 * k, 0), (0.042 - 0.007 * k, 0.004), (0.033 - 0.007 * k, 0.010), (0, 0.010)], 18, (0, 0, 0), PAD), Matrix.Translation(base + Vector((0, 0.004 + 0.009 * k, 0))) @ Matrix.Rotation(-math.pi / 2, 4, "X")))
        # beside the knee: a sheet with holes in it
        knee = frame((s * 0.3535, -0.80, -0.10), (0, 0, -s), (0, 1, 0))
        plate(knee, 0.90, 0.30, PANEL), sign(knee @ Matrix.Translation((0, 0, 0.006)), "KESTREL YARD", 0.28, 0.10, 0.10, 0.040), sign(knee @ Matrix.Translation((0, 0, 0.006)), "SERIAL 0417", 0.28, 0.05, 0.10, 0.040)
    both(one)
    # left: five levers in a row, one for each engine, before the large one
    for k in range(5):
        x, z = -0.985 + 0.052 * k, -0.500
        t = Matrix.Translation((x, TOP(z) + 0.001, z)) @ Matrix.Rotation(-0.55 + 0.10 * (k % 2), 4, "X")
        add(box((x, TOP(z) + 0.003, z), (0.014, 0.008, 0.170), FRAME, 0.002), moved(box((0, 0.050, 0), (0.007, 0.110, 0.018), STEEL, 0.002), t), moved(tube(0.0135, 0.040, 14, (0, 0, 0), PAD if k != 2 else ORANGE, 0.004), t @ Matrix.Translation((-0.020, 0.112, 0)) @ Matrix.Rotation(math.pi / 2, 4, "Y")))


def walls():
    """Mats against splinters: quilted, held by large buttons, between ribs that carry the hull."""
    def one(s):
        zs = [-1.55, -1.05, -0.55, -0.05, 0.45, 0.95, 1.45, 1.95]
        for a, b in zip(zs, zs[1:]):
            z = (a + b) / 2
            sill = pane(z)[1].y - 0.075
            low = max(TOP(z) + 0.02, FLOOR) if -0.75 < z < 1.05 else FLOOR + 0.10
            high = sill - low
            if high < 0.12:
                continue
            m = frame((s * (WALL - 0.010), (low + sill) / 2, z), (0, 0, s), (0, 1, 0))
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
            add(sweep([Vector((s * (WALL - 0.020), sill, z)), Vector((s * (WALL - 0.024), (sill + FLOOR) / 2, z)), Vector((s * (WALL - 0.024), FLOOR, z))], chamfered(0.044, 0.052, 0.009), SHELL, lambda p: Vector((s, 0, 0))))
            for y in np.arange(sill - 0.06, TOP(z), -0.13):
                bolt((s * (WALL - 0.043), y, z), (-s, 0, 0), 0.009)
        for k, (r, stuff) in enumerate(((0.014, FRAME), (0.009, STEEL), (0.009, ORANGE))):     # below the sill
            add(pipe([Vector((s * (WALL - 0.060), pane(z)[1].y - 0.105 - 0.028 * k, z)) for z in np.linspace(-1.5, 1.9, 9)], r, stuff, 10, 0.05))
    both(one)


def feed():
    """At the right: the way of the shells, out of a drum behind him, along the wall and through it, to the gun that lies beside; and what holds them back."""
    c = [Vector(p) for p in ((1.02, -0.98, 1.46), (1.045, -0.56, 1.34), (1.055, -0.36, 1.08), (1.070, -0.365, 0.74), (1.130, -0.385, 0.48), (1.300, -0.390, 0.30))]
    line = rounded_line(c, 0.28)
    fine = []
    for a, b in zip(line, line[1:]):
        n = max(1, round((b - a).length / 0.034))
        fine += [a.lerp(b, i / n) for i in range(n)]
    for i in range(1, len(fine) - 1):
        d = (fine[i + 1] - fine[i - 1]).normalized()
        side = Vector((0, 1, 0)).cross(d).normalized()
        m = Matrix((side, d.cross(side), d)).transposed().to_4x4()
        m.translation = fine[i]
        add(moved(box((0, 0, 0), (0.074, 0.150, 0.026), STEEL if i % 2 else FRAME, 0.007), m))
        if i % 6 == 3:
            add(moved(box((0, 0, 0), (0.082, 0.158, 0.012), ORANGE if i % 12 == 3 else STEEL, 0.004), m))
    add(moved(tube(0.300, 0.34, 40, (0, 0, 0), SHELL, 0.016), Matrix.Translation((0.86, -0.86, 1.50)) @ Matrix.Rotation(math.pi / 2, 4, "Y")))
    for a in range(12):
        t = Matrix.Translation((0.852, -0.86, 1.50)) @ Matrix.Rotation(2 * math.pi * a / 12, 4, "X")
        add(moved(box((0, 0.262, 0), (0.014, 0.022, 0.022), STEEL, 0.004), t))
    # its gate: a block on the wall with a lever as long as a forearm
    m = frame((WALL - 0.090, -0.375, -0.170), (0.35, 0, 1), (0, 1, 0))
    put(m, box((0, 0, -0.030), (0.300, 0.190, 0.060), SHELL, 0.012))
    plate(m, 0.280, 0.170, PANEL), sign(m @ Matrix.Translation((0, 0, 0.006)), "stripes", 0, 0.066, 0.250, 0.024)
    t = m @ Matrix.Translation((0, 0, 0.006))
    for i, n in enumerate(("GUN SLED", "MASTER ARM", "HOLD")):
        lamp(t, -0.105, 0.028 - 0.032 * i, (AMBER, GLOW, FRAME)[i]), sign(t, n, -0.055, 0.028 - 0.032 * i, 0.070, 0.026)
    q = t @ Matrix.Translation((0.075, -0.020, 0)) @ Matrix.Rotation(-0.5, 4, "Z")
    add(moved(lathe([(0, 0), (0.036, 0), (0.036, 0.016), (0.028, 0.024), (0, 0.024)], 24, (0, 0, 0), STEEL), q), moved(box((0, 0.085, 0.032), (0.022, 0.200, 0.014), STEEL, 0.004), q), moved(tube(0.017, 0.080, 16, (0, 0, 0), ORANGE, 0.006), q @ Matrix.Translation((0, 0.160, 0.032)) @ Matrix.Rotation(-math.pi / 2, 4, "X")))


def floor_and_nose():
    add(box((0, FLOOR - 0.02, 0.1), (2.36, 0.04, 4.0), SHELL))
    for i in range(26):
        add(box((0, FLOOR + 0.006, -1.35 + 0.125 * i), (0.66, 0.012, 0.055), PAD, 0.004))
    for s in (-1, 1):                                       # pedals
        t = Matrix.Translation((s * 0.165, FLOOR + 0.22, -1.02)) @ Matrix.Rotation(-0.55, 4, "X")
        add(moved(box((0, 0, 0), (0.130, 0.200, 0.024), STEEL, 0.006), t), pipe([(s * 0.165, FLOOR + 0.16, -1.05), (s * 0.165, FLOOR + 0.05, -1.22), (s * 0.165, FLOOR + 0.30, -1.42)], 0.018, FRAME, 8))
        for k in range(5):
            add(moved(box((0, -0.072 + 0.036 * k, 0.014), (0.112, 0.012, 0.008), PAD, 0.002), t))
    # the deck before the brow, down into the nose: ribbed sheet with two ducts that keep the glass clear
    rings = []
    for z in (-1.34, -1.75, -2.2, -2.8, -3.45):
        e = pane(z)[1]
        y = min(e.y - 0.02, -0.335 - 0.20 * (-1.34 - z))
        w = e.x - 0.02
        rings.append([Vector((x * w, y + 0.030 * (1 - x * x), z)) for x in np.linspace(-1, 1, 9)] + [Vector((w, y - 0.12, z)), Vector((-w, y - 0.12, z))])
    add(loft(rings, FRAME))
    for i in range(9):
        z = -1.45 - 0.155 * i
        e = pane(z)[1]
        y = min(e.y - 0.02, -0.335 - 0.20 * (-1.34 - z))
        add(box((0, y + 0.036, z), (0.62, 0.012, 0.030), PANEL, 0.004))
        for s in (-1, 1):
            add(box((s * (e.x - 0.17), y + 0.020, z), (0.170, 0.012, 0.060), PAD, 0.003), box((s * (e.x - 0.17), y + 0.030, z), (0.150, 0.006, 0.012), STEEL, 0.002))


def seat():
    """The kit's own seat, wider and on two struts that take the blows."""
    first = len(kit.THINGS)
    kit.seat()
    shift = Matrix.Translation((0, -1.13, 3.92))
    for t in kit.THINGS[first:]:
        moved(t, shift)
    for s in (-1, 1):
        add(box((s * 0.262, -0.78, -0.02), (0.050, 0.150, 0.50), CLOTH, 0.020), box((s * 0.258, -0.42, 0.330), (0.060, 0.62, 0.150), CLOTH, 0.024, Matrix.Rotation(-0.14, 3, "X")))
        a, b = Vector((s * 0.170, FLOOR + 0.02, 0.55)), Vector((s * 0.170, -0.32, 0.470))
        add(pipe([a, a.lerp(b, 0.55)], 0.030, SHELL, 16), pipe([a.lerp(b, 0.5), b], 0.017, STEEL, 14), box(a, (0.10, 0.05, 0.10), FRAME, 0.008), box(b, (0.07, 0.06, 0.07), FRAME, 0.008))
        for k in range(9):
            add(moved(lathe([(0.032, -0.006), (0.038, -0.002), (0.038, 0.002), (0.032, 0.006)], 18, (0, 0, 0), FRAME), Matrix.Translation(a.lerp(b, 0.08 + 0.05 * k)) @ (b - a).to_track_quat("Z", "Y").to_matrix().to_4x4()))
    add(box((0, FLOOR + 0.10, 0.02), (0.44, 0.20, 0.60), SHELL, 0.02), box((0, FLOOR + 0.215, 0.02), (0.50, 0.030, 0.66), STEEL, 0.006))


def behind():
    """The wall at his back: a door to the rest of the ship, what he breathes, and boxes with straps."""
    z = 1.90
    r, e, top = pane(z)
    ring = [(WALL, FLOOR), (e.x - 0.03, e.y), (r.x - 0.02, r.y - 0.03), (0, top - 0.03), (-r.x + 0.02, r.y - 0.03), (-e.x + 0.03, e.y), (-WALL, FLOOR)]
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
            at = Matrix.Translation((s * x, -0.92, z - 0.13)) @ Matrix.Rotation(-math.pi / 2, 4, "X")
            add(moved(lathe([(0, 0), (0.050, 0.004), (0.078, 0.030), (0.082, 0.060), (0.082, 0.62), (0.066, 0.68), (0.030, 0.70), (0.026, 0.74), (0, 0.74)], 28, (0, 0, 0), (ORANGE, PANEL)[(k + (s > 0)) % 2]), at))
            for y in (0.16, 0.50):
                add(moved(lathe([(0.0835, -0.016), (0.089, -0.013), (0.089, 0.013), (0.0835, 0.016)], 28, (0, 0, 0), STEEL), at @ Matrix.Translation((0, 0, y))))
        add(box((s * 0.72, 0.06, z - 0.11), (0.46, 0.26, 0.20), SHELL, 0.018), box((s * 0.72, 0.13, z - 0.217), (0.10, 0.030, 0.018), STEEL, 0.004), *[box((s * 0.72 + a, 0.06, z - 0.214), (0.030, 0.265, 0.008), CLOTH, 0.002) for a in (-0.15, 0.15)])
        for k in range(4):
            x = s * (0.955 + 0.038 * k)
            add(pipe([(x, FLOOR + 0.05, z - 0.03), (x, -0.10 - 0.03 * k, z - 0.03), (x * 0.97, 0.12, z - 0.04)], 0.012 + 0.003 * (k % 2), (FRAME, STEEL, ORANGE, PAD)[k], 10))
    add(box((0, top - 0.17, z - 0.03), (0.44, 0.030, 0.030), GLOW, 0.004), box((0, top - 0.145, z - 0.03), (0.48, 0.022, 0.050), FRAME, 0.005))


def finish(folder):
    file, kinds = File(), Materials()
    for stuff, what in STUFF.items():
        kinds.stuff(stuff, what, "cockpit", "cockpit")
    kinds.put(kit.PLATES, {"name": kit.PLATES, "pbrMetallicRoughness": {"baseColorTexture": kinds.picture("cockpit/plates_base.png", "cockpit plates base"), "metallicFactor": 0, "roughnessFactor": 0.5},
                           "emissiveTexture": kinds.picture("cockpit/plates_glow.png", "cockpit plates glow"), "emissiveFactor": [1.0, 0.74, 0.42], "extensions": {"KHR_materials_emissive_strength": {"emissiveStrength": 1.5}}})
    for k, what in cabin.STUFFS.items():
        kinds.stuff(("pilot", k), (f"pilot {what[0]}", *what[1:]), "hull", "hull")
    into = Matrix.Translation(EYES)
    for t in kit.THINGS:
        moved(t, into)
    signs = [([into @ p for p in c], n) for c, n in kit.SIGNS]
    file.mesh("cockpit_buzzard", primitives_of(file, kit.THINGS, signs, kinds.numbers, STUFF, kit.PLATES, words.corners))
    parts = {STEEL, PAD, FRAME, ORANGE}
    file.mesh("stick_buzzard", primitives_of(file, kit.stick(), [], kinds.numbers, STUFF, needs=parts)), file.mesh("throttle_buzzard", primitives_of(file, kit.throttle(), [], kinds.numbers, STUFF, needs=parts))
    him = [moved(t, Matrix.Translation(EYES + Vector((0, -0.735, 0.115)))) for t in cabin.pilot()]
    own = {**cabin.STUFFS, "dark": ("strap", (0.03, 0.03, 0.03), 0, 0.8, None, 1, None), "steel": ("buckle", (0.33, 0.325, 0.32), 1, 0.5, None, 1, None), "duct": ("valve", (0.11, 0.11, 0.10), 0.7, 0.5, None, 1, None)}
    for k in ("dark", "steel", "duct"):
        kinds.stuff(("pilot", k), (f"pilot {own[k][0]}", *own[k][1:]), "hull", "hull")
    file.mesh("pilot_buzzard", primitives_of(file, him, [], {k: kinds.numbers[("pilot", k)] for k in own}, own))
    write(file, kinds, folder, "cockpit_buzzard", "cockpit_buzzard.py")


if __name__ == "__main__":
    for thing_ in list(bpy.data.objects):
        bpy.data.objects.remove(thing_)
    cage(), board(), desks(), walls(), feed(), floor_and_nose(), seat(), behind()
    finish(sys.argv[sys.argv.index("--") + 1])
