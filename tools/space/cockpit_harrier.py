"""Where one sits in a Harrier: the smallest bridge of a navy. A rail of two steel tubes bends around him from hand to hand, and everything he reads hangs on it, each screen on a carriage with rollers that one could push to another
place; between them one looks down into the bow. Before him a gyroscope in a cage, at his left a telegraph for the engines, at his right a lit chart. He sits in a round well, and the roof behind his head is armour.
  blender --background --factory-startup --python tools/space/cockpit_harrier.py -- assets/models/space
writes cockpit_harrier.gltf and .bin: `cockpit_harrier`, with its stick and throttle. Philipp, 2026-12-31: "make sure the cockpit internals and POV view are unique and just as high quality and detailed like the new ship upgrades".
Kit, pictures and small plates are those of cockpit.py. Everything here is counted from the pilot's eyes, x to the right, y up, z back, and is moved into the ship at the end; the glass over it is SKY_ROWS in harrier.py."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from rooms import *

EYES = (0, 2.80, -7.60)                                    # in the ship; the same in harrier.py and cockpit.cpp
STUFF = {SHELL: ("cockpit navy", (0.030, 0.047, 0.088), 0, 0.85, "paint", 0.42, None),
         PANEL: ("cockpit sea grey", (0.175, 0.190, 0.202), 0, 0.85, "paint", 0.36, None),
         FRAME: ("cockpit iron", (0.020, 0.022, 0.026), 0, 0.75, "paint", 0.50, None),
         CLOTH: ("cockpit grey leather", (0.070, 0.073, 0.082), 0, 0.85, "grain", 0.16, None),
         STEEL: ("cockpit bright steel", (0.46, 0.46, 0.45), 1, 0.33, None, 1, None),
         ORANGE: ("cockpit rescue orange", (0.58, 0.150, 0.020), 0, 0.80, "paint", 0.30, None),
         GLOW: ("cockpit watch blue", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (0.26, 0.50, 1.0, 1.9)),
         AMBER: ("cockpit warm white", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (1.0, 0.84, 0.62, 1.2))}
SCREENS = {                                                 # middle, wide, high: the same in cockpit.cpp
    "middle": ((0, -0.405, -0.770), 0.350, 0.205), "left": ((-0.482, -0.382, -0.672), 0.262, 0.203), "right": ((0.482, -0.382, -0.672), 0.262, 0.203),
    "side_left": ((-0.850, -0.450, -0.235), 0.176, 0.135), "side_right": ((0.850, -0.450, -0.235), 0.176, 0.135)}
ROWS = [(-10.75, (0.62, 0.88), (1.10, 0.60), 0.90), (-9.0, (0.94, 2.46), (1.52, 1.46), 2.52), (-7.2, (0.92, 3.36), (1.58, 2.14), 3.42), (-5.4, (0.84, 3.52), (1.48, 2.52), 3.57)]
WELL = 0.57                                                 # the round hole in which he sits


# ---------------------------------------------------------------- the rail, and what hangs on it

def on_rail(a, upper=True, out=0.0):
    """A place on one of its tubes: a degrees to the right of straight ahead."""
    w = math.radians(a)
    r, y = (0.912, -0.268) if upper else (0.905, -0.560)
    return Vector(((r + out) * math.sin(w), y - 0.045 * (abs(a) / 90) ** 2, -(r + out) * math.cos(w)))


def rail():
    for upper, r in ((True, 0.0165), (False, 0.0140)):
        add(pipe([on_rail(a, upper) for a in np.linspace(-90, 90, 41)], r, STEEL, 16))
    # a strip of light below the upper tube, and the mat on it that keeps the screens from shining into the glass
    add(pipe([on_rail(a) + Vector((0, -0.020, 0)) for a in np.linspace(-60, 60, 33)], 0.0032, GLOW, 6))
    add(sweep([on_rail(a, out=0.030) + Vector((0, 0.010, 0)) for a in np.linspace(-62, 62, 33)], chamfered(0.090, 0.013, 0.004), PAD, lambda p: Vector((p.x, 0, p.z))))
    for a in np.arange(-84, 85, 14):                        # what it stands on: ribs, down and out to the wall of the bow
        p, q = on_rail(a), on_rail(a, False)
        if min(abs(a - b) for b in (0, -35.6, 35.6, -74.5, 74.5)) < 6:
            continue
        add(pipe([p + Vector((0, -0.010, 0)), q + Vector((0, 0.010, 0))], 0.0085, FRAME, 10))
        for c in (p, q):
            add(box(c, (0.044, 0.044, 0.044), FRAME, 0.010, Matrix.Rotation(-math.radians(a), 3, "Y")))
    for s in (-1, 1):                                       # its ends, held by the desks
        for upper in (True, False):
            p = on_rail(s * 90, upper)
            add(box(p, (0.060, 0.060, 0.050), SHELL, 0.010, Matrix.Rotation(-math.radians(s * 90), 3, "Y")))
        add(box(on_rail(s * 90) + Vector((s * 0.02, -0.16, 0)), (0.050, 0.300, 0.060), SHELL, 0.010))
    # the cables of all of them, in a chain of links along the lower tube
    line = [on_rail(a, False, 0.045) + Vector((0, -0.020, 0)) for a in np.linspace(-82, 82, 92)]
    for i in range(1, len(line) - 1):
        d = (line[i + 1] - line[i - 1]).normalized()
        out = Vector((line[i].x, 0, line[i].z)).normalized()
        m = Matrix((out, Vector((0, 1, 0)), d)).transposed().to_4x4()
        m.translation = line[i]
        add(moved(box((0, 0, 0), (0.030, 0.040, 0.021), FRAME if i % 2 else PAD, 0.005), m))


def carriage(at, wide, high, side):
    """What a screen hangs on: a block with four rollers on both tubes, a neck, a brake."""
    a = math.degrees(math.atan2(at[0], -at[2]))
    turn = Matrix.Rotation(-math.radians(a), 3, "Y")
    p, q = on_rail(a), on_rail(a, False)
    m = Matrix.Translation((p + q) / 2) @ turn.to_4x4()      # x along the rail, z to him
    tall = (p - q).length
    add(moved(box((0, 0, -0.004), (0.116, tall + 0.052, 0.030), SHELL, 0.010), m), moved(box((0, 0, 0.014), (0.080, tall - 0.060, 0.012), PANEL, 0.004), m))
    for s in (-1, 1):
        for y, r in ((tall / 2 + 0.024, 0.0165), (-tall / 2 - 0.022, 0.0140)):
            wheel = [(0, -0.016), (0.016, -0.016), (0.016, -0.011), (0.0105, -0.005), (0.0105, 0.005), (0.016, 0.011), (0.016, 0.016), (0, 0.016)][::-1]
            add(moved(lathe(wheel, 20, (0, 0, 0), STEEL), m @ Matrix.Translation((s * 0.036, y, 0.0))), moved(lathe([(0, 0.016), (0.006, 0.016), (0.006, 0.021), (0, 0.021)][::-1], 6, (0, 0, 0), FRAME), m @ Matrix.Translation((s * 0.036, y, 0))))
        add(moved(box((s * 0.050, 0, 0.012), (0.008, tall * 0.8, 0.012), STEEL, 0.002), m))
    t = towards_eyes(at)
    back = Vector(at) + t.to_3x3() @ Vector((0, 0, -0.030))
    add(pipe([(p + q) / 2 + turn @ Vector((0, 0, 0.010)), back], 0.022, STEEL, 16))
    put(t, prism(rectangle(wide + 0.064, high + 0.068, 0.022), -0.034, 0.0, SHELL, 0.007))
    bezel(t, wide, high, 0.015, 0.015, keys=5)
    for s in (-1, 1):                                       # handles, to push it aside or to hold on to when the ship turns
        x, h = s * (wide / 2 + 0.046), high * 0.36
        put(t, pipe([(s * (wide / 2 + 0.026), h, -0.012), (x, h * 0.92, 0.010), (x, -h * 0.92, 0.010), (s * (wide / 2 + 0.026), -h, -0.012)], 0.0062, STEEL, 10, 0.012))
    # the brake, and a lead in a loop
    e = m @ Matrix.Translation((side * 0.075, -tall * 0.30, 0.020)) @ Matrix.Rotation(-side * 0.5, 4, "Z")
    add(moved(lathe([(0, 0), (0.014, 0), (0.014, 0.010), (0, 0.010)], 16, (0, 0, 0), STEEL), e), moved(box((side * 0.026, 0, 0.008), (0.060, 0.014, 0.010), ORANGE, 0.004), e))
    c = m @ Vector((-side * 0.045, -tall / 2 + 0.02, 0.03))
    add(pipe([back + t.to_3x3() @ Vector((-side * 0.05, -high * 0.35, 0.0)), back + t.to_3x3() @ Vector((-side * 0.07, -high * 0.75, 0.01)), c + Vector((0, -0.05, 0.02)), c], 0.0065, PAD, 8, 0.03))


def instruments():
    for s, k in ((0, "middle"), (-1, "left"), (1, "right")):
        carriage(*SCREENS[k], s or 1)
    gyroscope()
    # at its right two dials, one above the other
    t = towards_eyes((0.276, -0.395, -0.800))
    put(t, prism(rectangle(0.108, 0.222, 0.016), -0.026, 0.004, PANEL, 0.004))
    add(pipe([t @ Vector((0, 0, -0.02)), on_rail(19, out=-0.01) + Vector((0, -0.14, 0))], 0.014, STEEL, 12))
    for i, y in enumerate((0.055, -0.054)):
        gauge(t @ Matrix.Translation((0, y, 0.004)), 0.046, (0.7, -0.9)[i], ("RCS", "YAW DAMP")[i])
    # beyond the screens: two boxes with what is switched in a fight
    for s in (-1, 1):
        t = towards_eyes((s * 0.722, -0.385, -0.470), 0.95)
        add(pipe([t @ Vector((0, 0, -0.01)), on_rail(s * 57, out=-0.01) + Vector((0, -0.14, 0))], 0.014, STEEL, 12))
        put(t, box((0, 0, -0.016), (0.140, 0.225, 0.036), SHELL, 0.010))
        module(t, 0.126, 0.118, "toggles", 121 + s, ["ENGINE L", "ENGINE R", "IGNITION", "RCS", "GYRO", "TRIM"] if s < 0 else ["LASER L", "LASER R", "GUN SLED", "RACK 1", "RACK 2", "MASTER ARM"])
        module(t @ Matrix.Translation((0, 0.088, 0)), 0.126, 0.044, "lamps", 133 + s, ["TEST", "RESET", "AUTO"]), module(t @ Matrix.Translation((0, -0.086, 0)), 0.126, 0.046, "buttons", 135 + s, [])
    # lamps that tell of trouble, on the rail left and right of the view
    for s, names in ((-1, ("HULL", "SHIELD", "HEAT", "MASTER CAUTION")), (1, ("MISSILE", "MASS LOCK", "FUEL LOW", "O2 LOW"))):
        t = towards_eyes((s * 0.380, -0.212, -0.850))
        put(t, box((0, 0, -0.012), (0.146, 0.052, 0.026), SHELL, 0.007), box((0, -0.034, -0.018), (0.030, 0.030, 0.020), STEEL, 0.004))
        for i, n in enumerate(names):
            x, y = (-0.034 if i % 2 == 0 else 0.034), (0.0112 if i < 2 else -0.0112)
            put(t, box((x, y, 0.001), (0.062, 0.0190, 0.004), SCREEN, 0.001)), sign(t, n, x, y, 0.059, 0.0170, 0.0034)
    # what throws marks onto the glass stands on two feet on the rail
    add(box((0, -0.214, -0.992), (0.176, 0.026, 0.130), SHELL, 0.008), box((0, -0.1995, -0.992), (0.126, 0.005, 0.086), SCREEN, 0.0015), *[box((s * 0.060, -0.240, -0.945), (0.020, 0.044, 0.060), STEEL, 0.005) for s in (-1, 1)])
    add(*[box((-0.050 + 0.025 * k, -0.2130, -0.9265), (0.013, 0.005, 0.002), GLOW if k == 2 else STEEL, 0.0005) for k in range(5)])


def ring(r, thick, wide, stuff, turn, at, sides=48):
    """A hoop around its own z, turned there."""
    return moved(lathe([(r - thick, -wide / 2), (r, -wide / 2), (r, wide / 2), (r - thick, wide / 2), (r - thick, -wide / 2)], sides, (0, 0, 0), stuff), Matrix.Translation(at) @ turn)


def gyroscope():
    """What this ship is flown by: a wheel in three hoops that can turn into each other, in a cage, half of it painted dark."""
    at = Vector((-0.276, -0.392, -0.800))
    t = towards_eyes(at)
    add(pipe([at + t.to_3x3() @ Vector((0, 0, -0.066)), on_rail(-19, out=-0.01) + Vector((0, -0.14, 0))], 0.014, STEEL, 12))
    put(t, moved(lathe([(0.064, -0.070), (0.072, -0.066), (0.072, 0.004), (0.068, 0.010), (0.061, 0.010), (0.061, -0.062), (0, -0.062), (0, -0.070)], 44, (0, 0, 0), SHELL), Matrix.Identity(4)))
    c, flat = at + t.to_3x3() @ Vector((0, 0, -0.012)), t.to_3x3().to_4x4()
    for r, thick, wide, stuff, way in ((0.0575, 0.0030, 0.0085, STEEL, Matrix.Rotation(0.5, 4, "Z") @ Matrix.Rotation(1.15, 4, "X")), (0.0510, 0.0030, 0.0075, ORANGE, Matrix.Rotation(1.9, 4, "Z") @ Matrix.Rotation(0.95, 4, "X"))):
        add(ring(r, thick, wide, stuff, flat @ way, c))
    lean = flat @ Matrix.Rotation(0.35, 4, "Z") @ Matrix.Rotation(-1.05, 4, "X")
    add(moved(lathe([(0, -0.010), (0.014, -0.010), (0.018, -0.0035), (0.030, -0.0030), (0.033, -0.0095), (0.043, -0.0095), (0.043, 0.0095), (0.033, 0.0095), (0.030, 0.0030), (0.018, 0.0035), (0.014, 0.010), (0, 0.010)], 40, (0, 0, 0), STEEL), Matrix.Translation(c) @ lean), moved(tube(0.0035, 0.098, 10, (0, 0, -0.049), STEEL), Matrix.Translation(c) @ lean))
    for k in range(4):                                      # the cage before it
        q = t @ Matrix.Rotation(math.radians(45 + 90 * k), 4, "Z")
        add(pipe([q @ Vector((0.066, 0, 0.008)), q @ Vector((0.050, 0, 0.040)), q @ Vector((0.016, 0, 0.052))], 0.0026, STEEL, 8, 0.012))
    add(moved(lathe([(0.013, -0.003), (0.019, -0.003), (0.019, 0.003), (0.013, 0.003), (0.013, -0.003)], 24, (0, 0, 0), STEEL), t @ Matrix.Translation((0, 0, 0.052))))
    sign(t, "GYRO", 0, -0.088, 0.056, 0.019, -0.010)
    put(t, box((0, -0.088, -0.016), (0.066, 0.026, 0.010), PANEL, 0.003))


# ---------------------------------------------------------------- the well he sits in, and a desk at each hand

def inner(z):
    return math.sqrt(max(WELL * WELL - z * z, 0.42 ** 2))


def wings():
    far = R.wall - 0.012
    def one(s):
        cuts = list(np.linspace(-0.400, 0.400, 13)) + [0.60, 1.02]
        ring_ = lambda z: [Vector((s * x, y, z)) for x, y in ((inner(z), TOP(z) - 0.030), (inner(z) + 0.008, TOP(z) - 0.008), (inner(z) + 0.030, TOP(z)), (far, TOP(z)), (far, TOP(z) - 0.12), (inner(z) + 0.16, TOP(z) - 0.15), (inner(z) + 0.03, TOP(z) - 0.11))]
        add(loft([ring_(z) for z in cuts], SHELL))
        edge = [Vector((s * (inner(z) + 0.006), TOP(z) - 0.022, z)) for z in cuts]
        add(sweep(edge, chamfered(0.020, 0.026, 0.008), CLOTH, lambda p: Vector((s, 0, 0))), sweep([p + Vector((s * 0.014, -0.028, 0)) for p in edge[:-1]], chamfered(0.004, 0.006, 0.001), GLOW, lambda p: Vector((s, 0, 0))))
        # the wall of the well, in staves, down to the floor
        for a in np.arange(38, 143, 15):
            w = math.radians(a)
            m = frame((s * (WELL + 0.060) * math.sin(w), (TOP(0) - 0.14 + R.floor) / 2, -(WELL + 0.060) * math.cos(w)), (-math.cos(w) * s, 0, -math.sin(w)) if s > 0 else (math.cos(w), 0, math.sin(w)) if False else (math.cos(w), 0, math.sin(w) * s), (0, 1, 0))
            high = TOP(0) - 0.14 - R.floor
            put(m, box((0, 0, 0), (0.150, high, 0.020), PANEL, 0.006), box((0, high * 0.30, 0.0), (0.110, 0.012, 0.030), SHELL, 0.003), box((0, -high * 0.30, 0.0), (0.110, 0.012, 0.030), SHELL, 0.003))
        top = lambda x, z: frame((s * x, TOP(z) + 0.0005, z), (1, 0, 0), (0, 0.055 if -0.55 < z < 0.45 else 0, -1))
        at, w, h = SCREENS["side_right" if s > 0 else "side_left"]
        m = towards_eyes(at)
        put(m, prism(rectangle(w + 0.048, h + 0.052, 0.018), -0.030, 0.0, SHELL, 0.007))
        bezel(m, w, h, 0.013, 0.013, keys=4)
        c = Vector(at) + m.to_3x3() @ Vector((0, 0, -0.030))
        p = on_rail(s * 74.5, out=0.062) + Vector((0, -0.14, 0))
        add(pipe([c, p], 0.018, STEEL, 14), box(p, (0.046, 0.330, 0.090), SHELL, 0.010, Matrix.Rotation(-math.radians(s * 74.5), 3, "Y")), *[box(on_rail(s * 74.5, u, 0.026), (0.030, 0.050, 0.070), STEEL, 0.006, Matrix.Rotation(-math.radians(s * 74.5), 3, "Y")) for u in (True, False)])
        # stick or throttle
        base = Vector((s * 0.610, -0.583, -0.400))
        add(box(base + Vector((0, -0.016, 0.0)), (0.140, 0.036, 0.170), FRAME, 0.012))
        for k in range(4):
            add(moved(lathe([(0, 0), (0.040 - 0.007 * k, 0), (0.042 - 0.007 * k, 0.004), (0.033 - 0.007 * k, 0.010), (0, 0.010)], 18, (0, 0, 0), PAD), Matrix.Translation(base + Vector((0, 0.002 + 0.009 * k, 0))) @ Matrix.Rotation(-math.pi / 2, 4, "X")))
        add(loft([[Vector((s * x, TOP(z) + y, z)) for x, y in ((0.585, 0), (0.592, h_), (0.765, h_), (0.772, 0))] for z, h_ in ((-0.060, 0.010), (-0.030, 0.036), (0.300, 0.042), (0.350, 0.012))], CLOTH))       # where his arm lies
        module(top(0.690, -0.190), 0.130, 0.110, "buttons", 140 + s, []), module(top(0.960, 0.345), 0.330, 0.120, "toggles", 143 + s, ["COMMS", "RADAR", "TRANSPONDER", "NAV LIGHTS", "FLOOD", "PANEL LT"] if s < 0 else ["SHIELD GEN", "CAPACITOR", "COOLANT", "BLEED AIR", "CARGO LOCK", "HATCH"])
        module(top(0.960, 0.475), 0.330, 0.110, "vent", 146 + s, []), plate(top(0.800, 0.620), 0.62, 0.15, PANEL), sign(top(0.800, 0.620) @ Matrix.Translation((0, 0, 0.006)), "KESTREL YARD" if s < 0 else "INSPECTED", 0, 0.03, 0.10, 0.040)
        sign(top(0.800, 0.620) @ Matrix.Translation((0, 0, 0.006)), "SERIAL 0417" if s < 0 else "28 V DC", 0, -0.035, 0.10, 0.040)
        for k in range(2):                                  # what they bring whoever they find: a box of each, held by straps
            x = 0.66 + 0.30 * k
            add(box((s * x, TOP(0.84) + 0.085, 0.84), (0.260, 0.160, 0.260), ORANGE if (k == 0) == (s > 0) else PANEL, 0.016), *[box((s * x + e, TOP(0.84) + 0.086, 0.84), (0.026, 0.166, 0.266), CLOTH, 0.003) for e in (-0.075, 0.075)], box((s * x, TOP(0.84) + 0.110, 0.706), (0.070, 0.026, 0.014), STEEL, 0.003))
            sign(frame((s * x, TOP(0.84) + 0.055, 0.7085), (-1, 0, 0), (0, 1, 0)), "RESCUE" if (k == 0) == (s > 0) else "EMERGENCY", 0, 0, 0.10, 0.036)
    both(one)


def telegraph():
    """At his left: how fast the engines shall run, as on old ships: a drum on a foot, a dial, and a handle on each side of it."""
    at = Vector((-0.930, -0.450, 0.150))
    t = towards_eyes(at, 1.0)
    add(moved(lathe([(0, 0), (0.060, 0), (0.060, 0.010), (0.034, 0.022), (0.028, 0.060), (0.040, 0.085), (0, 0.085)], 32, (0, 0, 0), STEEL), Matrix.Translation((at.x - 0.02, TOP(0.15), at.z + 0.01)) @ Matrix.Rotation(-math.pi / 2, 4, "X")))
    put(t, moved(lathe([(0, -0.085), (0.088, -0.085), (0.100, -0.075), (0.100, -0.006), (0.106, -0.002), (0.106, 0.006), (0.100, 0.010), (0.092, 0.010), (0.090, 0.003), (0.086, 0.003)], 56, (0, 0, 0), STEEL), Matrix.Identity(4)), moved(lathe([(0, -0.002), (0.088, -0.002), (0.088, 0.003), (0, 0.003)], 48, (0, 0, 0), FRAME), Matrix.Identity(4)))
    for k in range(7):                                      # its sectors, and what is written in them
        a = math.radians(-105 + 35 * k)
        m = t @ Matrix.Rotation(-a, 4, "Z") @ Matrix.Translation((0, 0.062, 0.0032))
        put(m, prism([(-0.0165, -0.024), (0.0165, -0.024), (0.0255, 0.025), (-0.0255, 0.025)], 0, 0.0022, ORANGE if k == 6 else PANEL if k % 2 else SHELL, 0.0008))
        name = ("HOLD", "TRIM", "AUTO", "CRUISE", "THROTTLE", "BOOST", "FULL DRIVE")[k]
        sign(m, name, 0, 0.010, 0.040, 0.0150, 0.0026)
    for a, stuff in ((0.55, ORANGE), (-0.25, STEEL)):         # one needle for what is wanted, one for what is so
        put(t, moved(box((0, 0.030, 0.0075), (0.005, 0.066, 0.0022), stuff, 0.0006), Matrix.Rotation(a, 4, "Z")))
    put(t, moved(lathe([(0, 0.018), (0.012, 0.016), (0.014, 0.003), (0, 0.003)], 20, (0, 0, 0), STEEL), Matrix.Identity(4)))
    for s in (-1, 1):
        q = t @ Matrix.Translation((0, 0, -0.040 + s * 0.052)) @ Matrix.Rotation(-0.55 if s > 0 else 0.10, 4, "Z")
        add(moved(box((0, 0.118, 0), (0.014, 0.075, 0.008), STEEL, 0.003), q), moved(tube(0.0115, 0.046, 16, (0, 0, -0.023), PAD if s < 0 else ORANGE, 0.004), q @ Matrix.Translation((0, 0.160, 0))))


def chart():
    """At his right: a pane with a map of the lanes in it, lit from its edge, and what one measures with."""
    at = Vector((0.930, -0.470, 0.130))
    t = towards_eyes(at, 1.0)
    put(t, prism(rectangle(0.270, 0.205, 0.016), -0.030, -0.004, SHELL, 0.006), prism(rectangle(0.252, 0.188, 0.010), -0.006, 0.0, STEEL, 0.002), box((0, 0, 0.001), (0.236, 0.172, 0.004), SCREEN, 0.001))
    add(pipe([at + t.to_3x3() @ Vector((0, -0.03, -0.03)), (at.x + 0.06, TOP(0.13) - 0.01, at.z)], 0.018, STEEL, 14))
    def line(points, r=0.0007, stuff=GLOW):
        put(t, pipe([(x, y, 0.0036) for x, y in points], r, stuff, 5))
    for x, y, r in ((-0.040, 0.010, 0.022), (-0.040, 0.010, 0.046), (-0.040, 0.010, 0.070), (0.072, 0.040, 0.014), (0.072, 0.040, 0.026)):
        line([(x + r * math.cos(a), y + r * math.sin(a)) for a in np.linspace(0, 2 * math.pi, 29)])
    line([(-0.040, 0.010), (0.006, 0.040), (0.072, 0.040)], 0.0009, AMBER), line([(-0.094, -0.060), (0.010, -0.058), (0.098, -0.030)])
    for x, y, stuff in ((-0.040, 0.010, AMBER), (0.072, 0.040, AMBER), (0.006, 0.040, ORANGE), (0.010, -0.058, GLOW), (-0.086, 0.010, GLOW), (0.060, 0.014, GLOW)):
        put(t, box((x, y, 0.0042), (0.006, 0.006, 0.002), stuff, 0.0008))
    for a in (-0.16, 0.16):                                 # dividers, in a clip at its edge
        put(t, moved(box((0, -0.045, 0.010), (0.004, 0.095, 0.004), STEEL, 0.001), Matrix.Translation((0.095, 0.010, 0)) @ Matrix.Rotation(a, 4, "Z")))
    put(t, moved(lathe([(0, 0.016), (0.007, 0.015), (0.007, 0.006), (0, 0.006)], 16, (0, 0, 0), STEEL), Matrix.Translation((0.095, 0.010, 0))))


def column():
    """Between his knees: what the gyroscope steers. A post with four handwheels, one for each corner of the ship, and its leads."""
    z = -0.640
    add(moved(lathe([(0, 0), (0.120, 0), (0.120, 0.016), (0.060, 0.040), (0.050, 0.060), (0.050, 0.420), (0.062, 0.440), (0.062, 0.470), (0, 0.470)], 40, (0, 0, 0), SHELL), Matrix.Translation((0, R.floor, z)) @ Matrix.Rotation(-math.pi / 2, 4, "X")))
    for k in range(4):
        a, y = (0.75, -0.75, 2.39, -2.39)[k], R.floor + (0.34 if k < 2 else 0.22)
        m = Matrix.Translation((0.050 * math.sin(a), y, z + 0.050 * math.cos(a))) @ Matrix.Rotation(a, 4, "Y")
        add(moved(tube(0.008, 0.040, 12, (0, 0, 0), STEEL), m), ring(0.040, 0.007, 0.010, ORANGE if k == 0 else STEEL, m.to_3x3().to_4x4(), m @ Vector((0, 0, 0.040)), 28), *[moved(box((0, 0, 0.040), (0.070, 0.006, 0.005), STEEL, 0.001), m @ Matrix.Rotation(b, 4, "Z")) for b in (0, 1.05, 2.09)])
    for s, r, stuff in ((-1, 0.012, PAD), (1, 0.012, PAD), (0, 0.016, STEEL)):
        add(pipe([(s * 0.035, R.floor + 0.44, z - 0.02), (s * 0.06, R.floor + 0.56, z - 0.10), (s * 0.07, -0.62, z - 0.22), (s * 0.07, -0.575, z - 0.255)], r, stuff, 10, 0.05))
    add(box((0, R.floor + 0.485, z), (0.150, 0.030, 0.110), PANEL, 0.006)), sign(frame((0, R.floor + 0.5008, z), (1, 0, 0), (0, 0, -1)), "RCS", 0, 0, 0.07, 0.028)


def bow():
    """The wall ahead of his feet, below the rail: staves with lockers, so that one looks past the screens onto something built."""
    for a in np.arange(-70, 71, 14):
        w = math.radians(a)
        high = -0.640 - R.floor
        m = frame((1.055 * math.sin(w), R.floor + high / 2, -1.055 * math.cos(w)), (math.cos(w), 0, math.sin(w)), (0, 1, 0))
        put(m, box((0, 0, -0.012), (0.262, high, 0.024), SHELL, 0.006), prism(rectangle(0.212, high - 0.10, 0.018), 0.0, 0.010, PANEL, 0.003))
        put(m, box((0.070, 0.05, 0.016), (0.016, 0.070, 0.014), STEEL, 0.003)), sign(m, ("FUEL PUMP", "HYD 1", "HYD 2", "COOLANT", "BUS A", "BUS B", "LIFE SUPPORT", "CABIN PRESS", "REACTOR", "EXT. PWR", "CHECK SEALS")[int(round((a + 70) / 14))], -0.030, high * 0.28, 0.090, 0.030, 0.0108)


def walls_of_steel():
    """Left and right behind the desks: ribs of the hull, sheets between them, a hand rail below the sill."""
    def one(s):
        for z in np.arange(-1.30, R.back, 0.40):
            sill = pane(z)[1].y - 0.06
            low = TOP(z) - 0.02 if -0.45 < z < 1.05 else R.floor
            add(box((s * (R.wall - 0.016), (max(sill, low + 0.02) + R.floor) / 2, z), (0.034, max(sill, low + 0.02) - R.floor, 0.050), SHELL, 0.008))
            if z > 0.95:
                m = frame((s * (R.wall - 0.006), (sill + R.floor) / 2, z + 0.2), (0, 0, s), (0, 1, 0))
                put(m, prism(rectangle(0.330, sill - R.floor - 0.06, 0.016), -0.004, 0.008, PANEL, 0.003))
                for y in np.arange(-0.30, 0.31, 0.15):
                    put(m, box((0, y, 0.009), (0.300, 0.010, 0.006), SHELL, 0.002))
        bar_ = [Vector((s * (R.wall - 0.075), pane(z)[1].y - 0.060, z)) for z in np.linspace(0.62, R.back - 0.08, 7)]
        add(pipe(bar_, 0.0130, STEEL, 12), *[box(p + Vector((s * 0.03, -0.006, 0)), (0.070, 0.026, 0.026), FRAME, 0.005) for p in bar_[::2]])
    both(one)


if __name__ == "__main__":
    begin()
    room(EYES, ROWS, STUFF, front=-3.08, back=1.90, base=-0.585)
    cage(hoops=((-1.52, 0.044), (0.65, 0.060)), rail=(0.044, 0.060), latches=(0.36,), grab=(0.66, 0.98), leads=False), overhead(0.62, 0.88)
    rail(), instruments(), wings(), telegraph(), chart(), column(), bow(), walls_of_steel(), floor_and_nose(drop=0.10, ribs=8, feet=0.215), seat(), behind()
    finish(sys.argv[sys.argv.index("--") + 1], "harrier", (0.60, 0.78, 1.0))
