"""Where one sits in a Buzzard: the inside of an armoured car. A wide room with quilted mats on its walls, a brow of steel over the instruments, a round scope in a ring that one could stand on, gauges with needles, five levers
for five engines, and at the right the feed of the gun that lies on the roof beside. The seat is at the left of the ship, so the nose with its armour stretches away to the right.
  blender --background --factory-startup --python tools/space/cockpit_buzzard.py -- assets/models/space
writes cockpit_buzzard.gltf and .bin: `cockpit_buzzard`, with its stick and throttle, and `pilot_buzzard`, whom one sees from outside only. Philipp, 2026-12-31: "make sure the cockpit internals and POV view are unique and just
as high quality and detailed like the new ship upgrades", and of this one: "Loving the cockpit design being off center".
Kit, pictures and small plates are those of cockpit.py. Everything here is counted from the pilot's eyes, x to the right, y up, z back, and is moved into the ship at the end; the glass over it is SKY_ROWS in buzzard.py."""
import sys

import os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from rooms import *

EYES = (-3.30, 2.97, -6.07)                                # in the ship; the same in cockpit.cpp
STUFF = {SHELL: ("cockpit olive", (0.088, 0.099, 0.063), 0, 1.0, "paint", 0.42, None),
         PANEL: ("cockpit grey", (0.150, 0.152, 0.136), 0, 0.9, "paint", 0.36, None),
         CLOTH: ("cockpit mat", (0.165, 0.137, 0.085), 0, 1.0, "weave", 0.10, None),
         ORANGE: ("cockpit yellow", (0.50, 0.315, 0.030), 0, 0.85, "paint", 0.30, None),
         GLOW: ("cockpit amber light", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (1.0, 0.56, 0.20, 1.7)),
         AMBER: ("cockpit green", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (0.30, 1.0, 0.45, 1.2))}
SCREENS = {                                                 # middle, wide, high: the same in cockpit.cpp
    "middle": ((0, -0.374, -0.790), 0.372, 0.214), "left": ((-0.500, -0.346, -0.700), 0.262, 0.203), "right": ((0.500, -0.346, -0.700), 0.262, 0.203),
    "side_left": ((-0.840, -0.380, -0.270), 0.176, 0.135), "side_right": ((0.840, -0.380, -0.270), 0.176, 0.135)}
ROWS = [(-9.75, (0.52, 1.08), (0.98, 0.80), 1.10), (-7.9, (0.74, 2.45), (1.26, 1.72), 2.50), (-5.5, (0.80, 3.56), (1.36, 2.70), 3.62), (-3.5, (0.80, 3.74), (1.32, 3.02), 3.80)]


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
        rings.append([p + u * 0.120 - n * 0.004, p - u * 0.150 - n * 0.004, p - u * 0.185 - n * 0.045, Vector((p.x, R.floor + 0.35, p.z - 0.10)), Vector((p.x, R.floor + 0.35, p.z - 0.34)), p + u * 0.105 - n * 0.26])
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


def levers():
    """Left: five in a row, one for each engine, before the large one."""
    for k in range(5):
        x, z = -0.985 + 0.052 * k, -0.500
        t = Matrix.Translation((x, TOP(z) + 0.001, z)) @ Matrix.Rotation(-0.55 + 0.10 * (k % 2), 4, "X")
        add(box((x, TOP(z) + 0.003, z), (0.014, 0.008, 0.170), FRAME, 0.002), moved(box((0, 0.050, 0), (0.007, 0.110, 0.018), STEEL, 0.002), t), moved(tube(0.0135, 0.040, 14, (0, 0, 0), PAD if k != 2 else ORANGE, 0.004), t @ Matrix.Translation((-0.020, 0.112, 0)) @ Matrix.Rotation(math.pi / 2, 4, "Y")))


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
    m = frame((R.wall - 0.090, -0.375, -0.170), (0.35, 0, 1), (0, 1, 0))
    put(m, box((0, 0, -0.030), (0.300, 0.190, 0.060), SHELL, 0.012))
    plate(m, 0.280, 0.170, PANEL), sign(m @ Matrix.Translation((0, 0, 0.006)), "stripes", 0, 0.066, 0.250, 0.024)
    t = m @ Matrix.Translation((0, 0, 0.006))
    for i, n in enumerate(("GUN SLED", "MASTER ARM", "HOLD")):
        lamp(t, -0.105, 0.028 - 0.032 * i, (AMBER, GLOW, FRAME)[i]), sign(t, n, -0.055, 0.028 - 0.032 * i, 0.070, 0.026)
    q = t @ Matrix.Translation((0.075, -0.020, 0)) @ Matrix.Rotation(-0.5, 4, "Z")
    add(moved(lathe([(0, 0), (0.036, 0), (0.036, 0.016), (0.028, 0.024), (0, 0.024)], 24, (0, 0, 0), STEEL), q), moved(box((0, 0.085, 0.032), (0.022, 0.200, 0.014), STEEL, 0.004), q), moved(tube(0.017, 0.080, 16, (0, 0, 0), ORANGE, 0.006), q @ Matrix.Translation((0, 0.160, 0.032)) @ Matrix.Rotation(-math.pi / 2, 4, "X")))


if __name__ == "__main__":
    begin()
    room(EYES, ROWS, STUFF)
    cage(), overhead(), board(), desks(SCREENS), levers(), walls(), feed(), floor_and_nose(), seat(), behind()
    finish(sys.argv[sys.argv.index("--") + 1], "buzzard", pilot=True)
