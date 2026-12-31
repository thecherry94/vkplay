"""Where one sits in a Shrike: astride the gun. Its breech lies between his feet, dark steel with fire in its slots, and runs ahead under the board; the screens hang one by one in a frame of tubes, so that one sees past them; the
hood is of leather and parted in the middle, like the ship. Left and right the two armoured prongs reach out ahead of him.
  blender --background --factory-startup --python tools/space/cockpit_shrike.py -- assets/models/space
writes cockpit_shrike.gltf and .bin. Philipp, 2026-12-31, after flying the Shrike from the seat of a Sparrow: "the retracted weapon hardpoints are visible through the meshes from the cockpit and the rest of the ship isn't really
visible". Everything here is counted from the pilot's eyes, x to the right, y up, z back (rooms.py); the glass over it is SKY_ROWS in shrike.py."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from rooms import *

EYES = (0, 1.72, -4.50)                                    # in the ship; the same in shrike.py and cockpit.cpp
STUFF = {SHELL: ("cockpit umber", (0.062, 0.054, 0.045), 0, 1.0, "paint", 0.42, None),
         PANEL: ("cockpit sand", (0.205, 0.176, 0.128), 0, 0.9, "paint", 0.36, None),
         CLOTH: ("cockpit leather", (0.165, 0.058, 0.024), 0, 0.85, "grain", 0.16, None),
         ORANGE: ("cockpit rust", (0.46, 0.105, 0.014), 0, 0.80, "paint", 0.30, None),
         GLOW: ("cockpit white light", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (0.86, 0.94, 1.0, 1.6)),
         AMBER: ("cockpit fire", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (1.0, 0.33, 0.06, 1.5))}
SCREENS = {                                                 # middle, wide, high: the same in cockpit.cpp
    "middle": ((0, -0.392, -0.770), 0.350, 0.205), "left": ((-0.475, -0.352, -0.665), 0.268, 0.203), "right": ((0.475, -0.352, -0.665), 0.268, 0.203),
    "side_left": ((-0.835, -0.415, -0.255), 0.176, 0.135), "side_right": ((0.835, -0.415, -0.255), 0.176, 0.135)}
# From -5.0 on the seat is sunk into the hull, whose back stands higher than the glass's own sill: there the sill is where the glass comes out of it.
ROWS = [(-8.6, (0.50, 0.01), (0.92, -0.18), 0.02), (-7.0, (0.70, 1.10), (1.28, 0.42), 1.13), (-5.15, (0.79, 2.00), (1.42, 1.14), 2.05), (-4.85, (0.80, 2.14), (1.37, 1.45), 2.19), (-4.6, (0.80, 2.25), (1.37, 1.49), 2.30), (-2.4, (0.82, 2.41), (1.33, 1.87), 2.46)]


def hoods():
    """Leather over foam, in two halves that end in points ahead, as the prongs do; between them the sight."""
    def one(s):
        line = [Vector((s * x, y, z)) for x, y, z in ((0.205, -0.262, -0.850), (0.330, -0.243, -0.812), (0.520, -0.232, -0.715), (0.760, -0.236, -0.555), (0.960, -0.262, -0.420), (1.120, -0.300, -0.330))]
        ahead = [Vector((s * a, 0, -b)) for a, b in ((0.02, 1.0), (0.10, 1.0), (0.30, 0.95), (0.46, 0.89), (0.60, 0.80), (0.72, 0.70))]
        deep = (0.62, 0.52, 0.42, 0.36, 0.32, 0.28)
        rings = []
        for p, a, d in zip(line, ahead, deep):
            rings.append([p + a * 0.030 + Vector((0, -0.034, 0)), p + Vector((0, -0.026, 0)), p + a * -0.006 + Vector((0, -0.008, 0)), p + a * 0.010 + Vector((0, 0.010, 0)), p + a * 0.050 + Vector((0, 0.020, 0)), p + a * d * 0.55 + Vector((0, 0.010, 0)),
                          p + a * d + Vector((0, -0.080 - 0.14 * d, 0)), p + a * (d - 0.02) + Vector((0, -0.125 - 0.14 * d, 0))])
        add(loft(rings, CLOTH))
        for k, lift in ((0.050, 0.0222), (0.20, 0.0185)):                      # seams: a cord, and stitches beside it
            cord = [p + a * k + Vector((0, lift, 0)) for p, a in zip(line, ahead)]
            add(pipe(cord, 0.0024, PAD, 6, 0.05))
            fine = rounded_line(cord, 0.2)
            for a, b in zip(fine, fine[1:]):
                n = max(1, round((b - a).length / 0.016))
                for i in range(n):
                    c, d = a.lerp(b, (i + 0.25) / n), a.lerp(b, (i + 0.75) / n)
                    add(pipe([c + Vector((0, 0.0002, 0.0075)), d + Vector((0, 0.0002, 0.0075))], 0.0009, PANEL, 4))
        add(sweep([p + Vector((0, -0.036, -0.030)) for p in line[1:-1]], chamfered(0.005, 0.009, 0.0012), GLOW, lambda p: Vector((0, -1, 0.2))))
        # what the points of the hood end in: a cap of steel
        add(box(line[0] + Vector((-s * 0.004, -0.010, -0.020)), (0.016, 0.044, 0.070), STEEL, 0.005))
    both(one)


def screens():
    """Each in a case of its own, on a frame of two bent tubes that hang from the sill."""
    frames = {k: towards_eyes(at) for k, (at, _, _) in SCREENS.items()}
    for y, back, r in ((0.055, 0.075, 0.0165), (-0.080, 0.085, 0.0165)):
        line = [(-1.26, -0.46, -0.62), (-0.90, -0.405, -0.560), (-0.475, -0.352, -0.690), (-0.20, -0.385, -0.800), (0.20, -0.385, -0.800), (0.475, -0.352, -0.690), (0.90, -0.405, -0.560), (1.26, -0.46, -0.62)]
        add(pipe([Vector(p) + Vector((0, y, -back)) for p in line], r, STEEL, 14, 0.07))
    for k in ("middle", "left", "right"):
        m, (_, w, h) = frames[k], SCREENS[k]
        rim = 0.016 if k == "middle" else 0.014
        put(m, prism(rectangle(w + 0.052, h + 0.056, 0.026), -0.060, 0.001, SHELL, 0.012), prism(rectangle(w * 0.72, h * 0.72, 0.03), -0.105, -0.055, FRAME, 0.012))
        bezel(m, w, h, rim, 0.015, keys=0 if k == "middle" else 5)
        for x in (-1, 1):
            put(m, box((x * (w / 2 + 0.034), 0, -0.024), (0.020, h * 0.62, 0.040), PANEL, 0.006))                            # what one takes hold of to swing it aside
            for y in (-1, 1):
                bolt(m @ Vector((x * (w / 2 + 0.034), y * h * 0.24, -0.003)), m.to_3x3() @ Vector((0, 0, 1)), 0.0065)
        for y in (0.055, -0.080):
            add(box(m @ Vector((0, y, -0.075)), (0.050, 0.052, 0.050), FRAME, 0.010))
    # columns of light between them
    for s in (-1, 1):
        t = towards_eyes((s * 0.268, -0.372, -0.752))
        ladder(t @ Matrix.Translation((-0.029, 0, 0)), 0.052, 0.225, "CAPACITOR" if s < 0 else "COOLANT", 0.8 if s < 0 else 0.55, AMBER if s < 0 else GLOW), ladder(t @ Matrix.Translation((0.029, 0, 0)), 0.052, 0.225, "REACTOR" if s < 0 else "HEAT", 0.62 if s < 0 else 0.35, GLOW if s < 0 else AMBER)
    for s in (-1, 1):
        t = towards_eyes((s * 0.722, -0.372, -0.530), 0.9)
        module(t, 0.150, 0.185, "toggles", 61 + s, ["ENGINE L", "ENGINE R", "IGNITION", "BOOST", "RCS", "GYRO", "YAW DAMP", "TRIM"] if s < 0 else ["RACK 1", "RACK 2", "LASER L", "LASER R", "GUN SLED", "FLARES", "MASTER ARM", "HATCH"])
        put(t, prism(rectangle(0.166, 0.201, 0.014), -0.040, -0.002, SHELL, 0.006))
        t = towards_eyes((s * 0.935, -0.405, -0.415), 0.9)
        module(t, 0.180, 0.100, "knobs", 65 + s, ["COMMS", "RADAR", "TRANSPONDER"] if s < 0 else ["SHIELD GEN", "CAPACITOR", "HEAT"]), put(t, prism(rectangle(0.196, 0.116, 0.014), -0.040, -0.002, SHELL, 0.006))
    # lamps that tell of trouble, on the points of the hood
    for s, names in ((-1, ("HULL", "SHIELD", "HEAT", "MASTER CAUTION")), (1, ("MISSILE", "MASS LOCK", "FUEL LOW", "O2 LOW"))):
        t = towards_eyes((s * 0.400, -0.196, -0.850))
        put(t, box((0, 0, -0.014), (0.140, 0.050, 0.030), FRAME, 0.006))
        for i, n in enumerate(names):
            x, y = (-0.034 if i % 2 == 0 else 0.034), (0.0112 if i < 2 else -0.0112)
            put(t, box((x, y, 0.001), (0.062, 0.0190, 0.004), SCREEN, 0.001)), sign(t, n, x, y, 0.059, 0.0170, 0.0034)
    # the sight in the gap: a tube with a lens that looks up at its slanting pane
    q = Matrix.Translation((0, -0.262, -0.985)) @ Matrix.Rotation(-math.pi / 2 + 0.25, 4, "X")
    add(moved(lathe([(0.040, -0.090), (0.060, -0.080), (0.060, 0.020), (0.068, 0.026), (0.068, 0.046), (0.058, 0.052), (0.048, 0.050), (0.046, 0.040), (0, 0.036)], 40, (0, 0, 0), FRAME), q), moved(lathe([(0, 0.0375), (0.0455, 0.0375), (0.0455, 0.040), (0, 0.043)][::-1], 32, (0, 0, 0), SCREEN), q))
    add(moved(lathe([(0.0605, -0.020), (0.0665, -0.016), (0.0665, -0.002), (0.0605, 0.002)], 40, (0, 0, 0), ORANGE), q))
    for k in range(18):
        add(moved(box((0, 0.0685, 0.036), (0.006, 0.003, 0.016), STEEL, 0.001), q @ Matrix.Rotation(2 * math.pi * k / 18, 4, "Z")))
    for s in (-1, 1):
        add(beam((s * 0.074, -0.330, -0.955), (s * 0.074, -0.205, -0.990), (1, 0, 0), 0.008, 0.050, STEEL, 0.6))
    # what opens the gun and shuts it: five guards in a row, below the screen in the middle
    below = frames["middle"] @ Matrix.Translation((0, -0.176, 0.012)) @ Matrix.Rotation(-0.62, 4, "X")
    put(below, prism(rectangle(0.560, 0.108, 0.022), -0.034, 0.0, SHELL, 0.008))
    for i, n in enumerate(("GUN SLED", "FIRE L", "MASTER ARM", "FIRE R", "SHIELD GEN")):
        t = below @ Matrix.Translation((-0.212 + 0.106 * i, 0, 0))
        plate(t, 0.096, 0.090, PANEL, 0.005, 0.007), toggle(t @ Matrix.Translation((0, 0, 0.005)), 0, -0.012, i != 2, ORANGE), sign(t @ Matrix.Translation((0, 0, 0.005)), n, 0, 0.030, 0.076, 0.020), lamp(t @ Matrix.Translation((0, 0, 0.005)), 0.034, -0.012, (GLOW, AMBER, AMBER, FRAME, GLOW)[i])


def breech():
    """The rear end of the gun: a block with a wedge in it, a jacket with fire in its slots, two rods that brake it, and hoses that cool it."""
    y = -0.900
    axis = Matrix.Translation((0, y, 0))
    ring = lambda w, h, c: [(-w + c, -h), (w - c, -h), (w, -h + c), (w, h - c), (w - c, h), (-w + c, h), (-w, h - c), (-w, -h + c)]
    add(loft([[(a, y + b, z) for a, b in ring(w, h, c)] for z, w, h, c in ((-0.520, 0.120, 0.120, 0.040), (-0.545, 0.160, 0.155, 0.050), (-0.840, 0.160, 0.155, 0.050), (-0.870, 0.135, 0.130, 0.045))], FRAME))
    # the wedge, its handle, and a sheet with what one has to know
    add(box((0, y + 0.020, -0.500), (0.150, 0.210, 0.060), STEEL, 0.012), box((0, y + 0.168, -0.690), (0.120, 0.030, 0.220), STEEL, 0.008))
    add(pipe([(0.050, y + 0.05, -0.485), (0.120, y + 0.05, -0.455), (0.235, y + 0.09, -0.470)], 0.013, STEEL, 12, 0.03), moved(lathe([(0, -0.045), (0.018, -0.040), (0.024, -0.010), (0.024, 0.020), (0.016, 0.040), (0, 0.044)], 20, (0, 0, 0), CLOTH), Matrix.Translation((0.262, y + 0.098, -0.472)) @ Matrix.Rotation(math.pi / 2, 4, "Y")))
    t = frame((0, y + 0.1845, -0.690), (1, 0, 0), (0, 0, -1))
    sign(t, "stripes", 0, 0.075, 0.100, 0.026, 0.0010), sign(t, "GUN SLED", 0, 0.010, 0.095, 0.036, 0.0010), sign(t, "28 V DC", 0, -0.050, 0.080, 0.030, 0.0010)
    # the jacket: rings, and between them slots in which it glows
    prof = [(0, -0.86)]
    for k in range(9):
        z = -0.880 - 0.100 * k
        prof += [(0.146, z), (0.152, z - 0.006), (0.152, z - 0.030), (0.146, z - 0.036), (0.126, z - 0.040), (0.126, z - 0.094)]
    prof += [(0.146, -1.790), (0.120, -1.840), (0, -1.840)]
    add(moved(lathe(prof[::-1], 48, (0, 0, 0), STEEL), axis))
    for k in range(9):
        z = -0.880 - 0.100 * k - 0.067
        for a in range(12):
            r = Matrix.Rotation(2 * math.pi * (a + 0.5) / 12, 4, "Z")
            add(moved(box((0, 0.1262, z), (0.036, 0.004, 0.026), AMBER if k < 5 and (a + k) % 2 == 0 else FRAME, 0.001), axis @ r))
    for s in (-1, 1):                                       # brakes: rod and cylinder, each with a coil around it
        x, h = s * 0.108, y + 0.172
        add(pipe([(x, h, -0.86), (x, h, -1.80)], 0.013, STEEL, 14), moved(tube(0.028, 0.34, 20, (0, 0, 0), SHELL, 0.004), Matrix.Translation((x, h, -0.72))))
        coil = [Vector((x + 0.024 * math.cos(a), h + 0.024 * math.sin(a), -0.905 - 0.0050 * a)) for a in np.arange(0, 2 * math.pi * 17, math.pi / 5)]
        add(pipe(coil, 0.0042, STEEL, 6))
        for k in range(2):
            add(pipe([(s * (0.150 + 0.02 * k), y - 0.06 + 0.07 * k, -0.62), (s * (0.215 + 0.03 * k), y - 0.09 + 0.07 * k, -0.66), (s * (0.225 + 0.035 * k), y - 0.20, -0.90), (s * (0.20 + 0.035 * k), R.floor + 0.05, -1.40)], 0.014 - 0.003 * k, (PAD, ORANGE)[k], 12, 0.05))
        # a cradle holds it
        for z in (-0.930, -1.430):
            add(sweep([Vector((s * 0.275, R.floor, z)), Vector((s * 0.215, y - 0.02, z)), Vector((s * 0.158, y + 0.040, z))], chamfered(0.040, 0.050, 0.009), SHELL, lambda p: Vector((s, 0, 0))))
            bolt((s * 0.195, y - 0.005, z + 0.027), (0, 0, 1), 0.010), bolt((s * 0.250, R.floor + 0.10, z + 0.027), (0, 0, 1), 0.010)


def sides():
    """Armour as thick as a hand stands behind these sheets: ribs, sheets with round holes, and along each side one of the rams that push the gun out."""
    def one(s):
        zs = [-1.30, -0.80, -0.36, 0.13, 0.62, 0.98, R.back]
        for a, b in zip(zs, zs[1:]):
            z, sill = (a + b) / 2, min(pane(a)[1].y, pane(b)[1].y) - 0.060
            low = TOP(z) + 0.004 if -0.70 < z < 1.0 else R.floor
            if sill - low < 0.08:
                continue
            m = frame((s * (R.wall - 0.006), (low + sill) / 2, z), (0, 0, s), (0, 1, 0))
            put(m, prism(rectangle(b - a - 0.05, sill - low - 0.01, 0.014), -0.006, 0.010, PANEL, 0.004))
            for k in range(round((b - a) / 0.14)):
                q = m @ Matrix.Translation(((k - (round((b - a) / 0.14) - 1) / 2) * 0.13, 0, 0.0))
                add(moved(lathe([(0.030, 0.010), (0.034, 0.016), (0.042, 0.016), (0.046, 0.010)], 24, (0, 0, 0), SHELL), q), moved(lathe([(0, 0.0102), (0.031, 0.0102), (0.031, 0.0108), (0, 0.0108)][::-1], 20, (0, 0, 0), FRAME), q))
        for z in zs:
            sill = pane(z)[1].y - 0.07
            if z < 0.7:
                add(sweep([Vector((s * (R.wall - 0.020), sill, z)), Vector((s * (R.wall - 0.024), R.floor, z))], chamfered(0.044, 0.050, 0.009), SHELL, lambda p: Vector((s, 0, 0))))
        # the ram
        x, y = s * (R.wall - 0.075), TOP(0.2) + 0.066
        add(moved(tube(0.044, 0.92, 28, (0, 0, 0), SHELL, 0.008), Matrix.Translation((x, y, 0.62))), pipe([(x, y, 0.20), (x, y, -0.60)], 0.020, STEEL, 18))
        for z in (0.185, 0.40, 0.85):
            add(moved(lathe([(0.044, -0.022), (0.056, -0.016), (0.056, 0.016), (0.044, 0.022)], 28, (0, 0, 0), STEEL if z < 0.2 else FRAME), Matrix.Translation((x, y, z))))
        add(moved(lathe([(0.0445, -0.030), (0.0465, -0.028), (0.0465, 0.028), (0.0445, 0.030)], 28, (0, 0, 0), ORANGE), Matrix.Translation((x, y, 0.62))))
        add(box((x, y - 0.012, -0.600), (0.060, 0.080, 0.070), STEEL, 0.010), pipe([(x - s * 0.02, y + 0.050, 0.30), (x - s * 0.05, y + 0.070, 0.50), (x - s * 0.04, y + 0.055, 0.98), (x, y - 0.05, 1.18)], 0.010, PAD, 10, 0.06))
    both(one)


def sled():
    """Left, before the large lever: two of steel that send the gun out and bring it home, with leather on their knobs."""
    for k in range(2):
        x, z = -0.955 + 0.085 * k, -0.500
        t = Matrix.Translation((x, TOP(z) + 0.001, z)) @ Matrix.Rotation(-0.50 + 0.85 * k, 4, "X")
        add(box((x, TOP(z) + 0.004, z), (0.030, 0.010, 0.190), FRAME, 0.003), moved(box((0, 0.062, 0), (0.010, 0.130, 0.022), STEEL, 0.003), t))
        add(moved(lathe([(0, -0.026), (0.016, -0.024), (0.027, -0.010), (0.029, 0.004), (0.022, 0.022), (0, 0.028)], 20, (0, 0, 0), CLOTH), t @ Matrix.Translation((0, 0.140, 0)) @ Matrix.Rotation(-math.pi / 2, 4, "X")))
    sign(frame((-0.912, TOP(-0.385) + 0.001, -0.385), (1, 0, 0), (0, 0, -1)), "GUN SLED", 0, 0, 0.110, 0.034)


if __name__ == "__main__":
    begin()
    room(EYES, ROWS, STUFF, front=-4.05, back=1.30, base=-0.530)
    cage(hoops=((-3.15, 0.050), (0.20, 0.070)), rail=(0.056, 0.076), latches=(-0.10, 0.66), grab=(-0.05, 0.42), leads=False), overhead(0.14, 0.9)
    hoods(), screens(), desks(SCREENS, (0.590, -0.520, -0.400)), sled(), sides(), breech(), floor_and_nose(feet=0.315), seat(), behind()
    finish(sys.argv[sys.argv.index("--") + 1], "shrike", (0.92, 0.96, 1.0))
