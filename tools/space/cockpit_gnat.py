"""Where one sits in a Gnat: a tub as wide as a pair of shoulders, one large pane before it, and right beside it, behind the left sill, the block of the engine. It was built for somebody who had no money, and every owner since has
changed what broke: a round scope out of an older ship, two small screens that are not a pair, a plate over the hole of an instrument that nobody missed, a lever bolted onto the stump of the first one, cables in straps, a
frame that has been scratched by a thousand buckles and splinted once. No joke in it: all of it works.
  blender --background --factory-startup --python tools/space/cockpit_gnat.py -- assets/models/space
writes cockpit_gnat.gltf and .bin: `cockpit_gnat` with its stick and throttle; whoever is seen from outside is `gnat_cabin` in gnat.gltf. Philipp's rule for all of them, 2026-12-31: "Make sure the updated cockpit visuals capture the ship
chassis around you. It shouldn't obstruct the view annoyingly but still be present especially when you look around".
Kit, pictures and small plates are those of cockpit.py. Everything is counted from the pilot's eyes, x to the right, y up, z back, and is moved into the ship at the end; the glass over it is SKY in gnat.py."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from rooms import *

EYES = (0.84, 0.795, -1.535)                               # in the ship; the same in cockpit.cpp and gnat.py
STUFF = {SHELL: ("cockpit grey green", (0.105, 0.120, 0.098), 0, 1.0, "paint", 0.42, None),
         PANEL: ("cockpit ivory", (0.205, 0.188, 0.150), 0, 0.9, "paint", 0.36, None),
         CLOTH: ("cockpit canvas", (0.150, 0.078, 0.038), 0, 1.0, "weave", 0.10, None),
         ORANGE: ("cockpit faded yellow", (0.390, 0.270, 0.055), 0, 0.95, "paint", 0.30, None),
         GLOW: ("cockpit bulb", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (1.0, 0.70, 0.36, 1.5)),
         AMBER: ("cockpit green lamp", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (0.34, 1.0, 0.42, 1.2))}
SCREENS = {                                                 # middle, wide, high: the same in cockpit.cpp. The one in the middle lies in a round glass
    "middle": ((0, -0.388, -0.752), 0.215, 0.140), "left": ((-0.262, -0.358, -0.686), 0.190, 0.140), "right": ((0.262, -0.358, -0.686), 0.190, 0.140),
    "side_left": ((-0.416, -0.366, -0.556), 0.112, 0.086), "side_right": ((0.416, -0.366, -0.556), 0.112, 0.086)}
ROOF, SILL = ((-1.665, 0.40, -0.560), (-0.645, 0.42, 0.245), (0.485, 0.42, 0.335)), ((-1.665, 0.47, -0.650), (-0.645, 0.60, -0.295), (0.485, 0.61, -0.280))         # of the glass: z, half its width, how high
EDGE = lambda z: -0.195 + 0.4066 * min(z + 0.365, 0)        # how high the skin of the ship is beside him, where the tub is cut out of it: half a metre to each side
WALL, BACK, DESK = 0.482, 0.560, -0.470
at_roof = lambda z: tuple(float(np.interp(z, [r[0] for r in ROOF], [r[k] for r in ROOF])) for k in (1, 2))
at_sill = lambda z: tuple(float(np.interp(z, [r[0] for r in SILL], [r[k] for r in SILL])) for k in (1, 2))


def strap(p, d, r, stuff=CLOTH):
    """A band with a buckle around a bundle that runs along d."""
    q = Vector(d).normalized().to_track_quat("Z", "Y").to_matrix().to_4x4()
    q.translation = Vector(p)
    add(moved(lathe([(r, -0.011), (r + 0.0025, -0.011), (r + 0.0025, 0.011), (r, 0.011)], 14, (0, 0, 0), stuff), q), moved(box((0, r + 0.004, 0), (0.016, 0.006, 0.026), STEEL, 0.0015), q))


def clamp(p, d, r):
    """What one closes with a screw: a steel band around a hose or a bar."""
    q = Vector(d).normalized().to_track_quat("Z", "Y").to_matrix().to_4x4()
    q.translation = Vector(p)
    add(moved(lathe([(r, -0.005), (r + 0.0016, -0.005), (r + 0.0016, 0.005), (r, 0.005)], 16, (0, 0, 0), STEEL), q), moved(box((0.006, r + 0.005, 0), (0.016, 0.008, 0.009), STEEL, 0.0012), q), moved(tube(0.0030, 0.022, 8, (0, 0, 0), STEEL, 0.0008), q @ Matrix.Translation((-0.006, r + 0.005, 0)) @ Matrix.Rotation(math.pi / 2, 4, "Y")))


# ---------------------------------------------------------------- the frame of the glass, from inside

def lining():
    inwards = lambda p: p - Vector((0, -0.10, p.z))
    def one(s):
        for line, w in ((ROOF, 0.034), (SILL, 0.030)):
            for (z0, x0, y0), (z1, x1, y1) in zip(line, line[1:]):
                a, b = Vector((s * (x0 - 0.026), y0 - (0.030 if line is ROOF else -0.014), z0 + 0.03)), Vector((s * (x1 - 0.026), y1 - (0.030 if line is ROOF else -0.014), z1 - 0.01))
                add(sweep([a, b], chamfered(0.012, w, 0.004), FRAME, inwards))
                for k in np.linspace(0.06, 0.94, max(3, round((b - a).length / 0.16))):
                    p = a.lerp(b, k)
                    bolt(p + inwards(p).normalized() * -0.006, -inwards(p), 0.0060)
        for i in (1, 2):                                    # the posts between the panes, padded where a head may meet them
            (z, x0, y0), (_, x1, y1) = ROOF[i], SILL[i]
            a, b = Vector((s * (x0 - 0.030), y0 - 0.02, z)), Vector((s * (x1 - 0.034), y1 + 0.02, z))
            add(sweep([a, b], chamfered(0.012, 0.036, 0.004), FRAME, inwards), sweep([a.lerp(b, 0.10) + inwards(a).normalized() * -0.010, a.lerp(b, 0.90) + inwards(b).normalized() * -0.010], chamfered(0.012, 0.026, 0.005), PAD, inwards))
    both(one)
    for i in (1, 2):
        z, x, y = ROOF[i]
        a, b = Vector((-x + 0.01, y - 0.028, z)), Vector((x - 0.01, y - 0.028, z))
        add(sweep([a, b], chamfered(0.012, 0.036, 0.004), FRAME, lambda p: Vector((0, 1, 0))), *[box(a.lerp(b, k) + Vector((0, -0.008, 0)), (0.20, 0.010, 0.026), PAD, 0.004) for k in (0.24, 0.76)])
        for k in (0.03, 0.5, 0.97):
            bolt(a.lerp(b, k) + Vector((0, -0.006, 0)), (0, -1, 0), 0.0065)
    # The post at the left was broken once: two halves of a tube around it, held by clamps
    a, b = Vector((-0.447, 0.10, -0.645)), Vector((-0.525, -0.13, -0.645))
    d = (b - a).normalized()
    add(pipe([tuple(a), tuple(b)], 0.021, STEEL, 14))
    for k in (0.10, 0.36, 0.64, 0.90):
        clamp(a.lerp(b, k), d, 0.0212)
    # a bundle of cables along the roof at the right, in straps, down the post and into the wall
    line = [Vector((0.372, 0.190, -0.60)), Vector((0.372, 0.212, -0.30)), Vector((0.370, 0.250, 0.10)), Vector((0.366, 0.282, 0.46))]
    for k, (r, stuff) in enumerate(((0.0060, FRAME), (0.0045, ORANGE), (0.0045, PAD), (0.0035, STEEL))):
        o = Vector((0.0065 * (k % 2), -0.0075 * (k // 2), 0))
        add(pipe([tuple(p + o) for p in (Vector((0.505, -0.215, -0.600)), Vector((0.470, -0.05, -0.600)), *line)], r, stuff, 7, 0.03))
    for a, b, k in ((line[0], line[1], 0.5), (line[1], line[2], 0.25), (line[1], line[2], 0.8), (line[2], line[3], 0.6)):
        strap(a.lerp(b, k) + Vector((0.003, -0.004, 0)), b - a, 0.0135)
    strap(Vector((0.483, -0.11, -0.600)) + Vector((0.003, -0.004, 0)), (0.035, -0.165, 0), 0.0135)
    # latches: one large lever at each side
    for s, z in ((-1, -0.10), (1, -0.02), (1, 0.34), (-1, 0.30)):
        x, y = at_sill(z)
        c = Vector((s * (x - 0.052), y + 0.022, z))
        add(box(c, (0.026, 0.030, 0.085), STEEL, 0.005), box(c + Vector((-s * 0.006, 0.022, 0.015)), (0.014, 0.016, 0.115), ORANGE if z < 0.1 else SHELL, 0.004))


def coaming():
    """The edge over which one climbs in: rubber on a rail, worn through to the metal in the middle; below it the skin of the tub."""
    zs = [-1.48, -1.15, -0.80, -0.365, 0.0, 0.30, BACK]
    def one(s):
        edge = [Vector((s * 0.494, EDGE(z) - 0.004, z)) for z in zs]
        add(sweep(edge, chamfered(0.030, 0.026, 0.008), PAD, lambda p: Vector((0, 1, 0))), sweep([p + Vector((-s * 0.010, -0.030, 0)) for p in edge], chamfered(0.020, 0.040, 0.005), SHELL, lambda p: Vector((s, 0, 0))))
        for a, b in zip(edge[2:], edge[3:]):
            for k in (0.2, 0.7):
                bolt(a.lerp(b, k) + Vector((-s * 0.021, -0.030, 0)), (-s, 0, 0), 0.0062)
        for (z0, y0), (z1, y1) in zip([(z, EDGE(z) - 0.02) for z in zs], [(z, EDGE(z) - 0.02) for z in zs[1:]]):        # the wall itself
            add(loft([[Vector((s * x, y, z)) for x, y in ((WALL + 0.014, top), (WALL, top), (WALL, R.floor), (WALL + 0.014, R.floor))] for z, top in ((z0, y0), (z1, y1))], SHELL))
        for z in (-0.98, -0.66, -0.16, 0.16, 0.44):         # its ribs, with holes that make them lighter
            top, low = EDGE(z) - 0.045, (DESK + 0.01 if -0.62 < z < 0.50 else R.floor)
            if top - low > 0.1:
                add(box((s * (WALL - 0.012), (top + low) / 2, z), (0.026, top - low, 0.030), SHELL, 0.004))
                for y in np.arange(low + 0.07, top - 0.04, 0.085):
                    add(moved(lathe([(0.012, -0.002), (0.019, 0.0), (0.019, 0.004), (0.012, 0.004)], 14, (0, 0, 0), STEEL), Matrix.Translation((s * (WALL - 0.025), float(y), z)) @ Matrix.Rotation(-s * math.pi / 2, 4, "Y")))
    both(one)
    # left: what keeps the heat of the engine out, quilted, and one of them is missing
    for a, b, mat in ((-0.490, -0.175, 1), (-0.145, 0.145, 1), (0.175, 0.425, 0)):
        z, l = (a + b) / 2, b - a
        low, top = DESK + 0.035, EDGE(z) - 0.060
        m = frame((-(WALL - 0.002), (low + top) / 2, z), (0, 0, -1), (0, 1, 0))
        if mat:
            cols, rows = max(2, round(l / 0.10)), 2
            for i in range(cols):
                for j in range(rows):
                    w, h = l / cols, (top - low) / rows
                    put(m, moved(prism(rectangle(w - 0.003, h - 0.003, 0.014), -0.003, 0.015, STEEL if i % 5 == 4 else CLOTH, 0.010), Matrix.Translation(((i - (cols - 1) / 2) * w, (j - (rows - 1) / 2) * h, 0))))
        else:
            plate(m, l - 0.01, top - low - 0.02, PANEL, 0.004), sign(m @ Matrix.Translation((0, 0, 0.004)), "INSPECTED", 0.05, 0.035, 0.070, 0.028), sign(m @ Matrix.Translation((0, 0, 0.004)), "SERIAL 0417", -0.05, -0.045, 0.070, 0.028)
    # right: a pocket with a book in it, and a bottle against fire
    m = frame((WALL - 0.004, -0.335, 0.290), (0, 0, 1), (0, 1, 0))
    put(m, box((0, -0.020, 0.018), (0.225, 0.120, 0.030), CLOTH, 0.006), box((-0.02, 0.040, 0.016), (0.150, 0.090, 0.012), PANEL, 0.002), box((0.06, 0.030, 0.022), (0.060, 0.080, 0.005), ORANGE, 0.001), *[box((x, -0.005, 0.0345), (0.018, 0.125, 0.003), PAD, 0.001) for x in (-0.07, 0.07)])
    m = frame((WALL - 0.004, -0.335, -0.400), (0, 0, 1), (0, 1, 0))
    module(m, 0.400, 0.120, "lamps", 91, ["BUS A", "BUS B", "REACTOR", "COOLANT", "HYD 1", "HYD 2", "GYRO", "RCS"])


# ---------------------------------------------------------------- before him

BROW = [(-0.478, -0.256, -0.440), (-0.392, -0.252, -0.560), (-0.200, -0.252, -0.690), (0.0, -0.250, -0.725), (0.200, -0.252, -0.690), (0.392, -0.252, -0.560), (0.478, -0.256, -0.440)]


def board():
    brow = [Vector(p) for p in BROW]
    way = [Vector((-0.62 * p.x / 0.478, 0, -1)).normalized() if abs(p.x) > 0.01 else Vector((0, 0, -1)) for p in brow]
    ring = lambda p, a: [p + Vector((0, -0.012, 0)), p + Vector((0, 0.002, 0)), p + a * 0.012 + Vector((0, 0.010, 0)), p + a * 0.150 + Vector((0, 0.006, 0)), p + a * 0.300 + Vector((0, -0.050, 0)), p + a * 0.300 + Vector((0, -0.075, 0)), p + a * 0.030 + Vector((0, -0.014, 0))]
    add(loft([ring(p, a) for p, a in zip(brow, way)], SHELL), sweep([p + Vector((0, -0.005, 0.004)) for p in brow], chamfered(0.018, 0.022, 0.007), PAD, lambda p: Vector((0, 0.2, 1))))
    for a, b, u, v in zip(brow, brow[1:], way, way[1:]):
        for k in (0.22, 0.78):
            bolt(a.lerp(b, k) + u.lerp(v, k) * 0.040 + Vector((0, 0.0095, 0)), (0, 1, 0.05), 0.0065)
    # a patch of canvas somebody has glued over a crack in it
    m = frame(brow[4].lerp(brow[5], 0.35) + way[4] * 0.085 + Vector((0, 0.0090, 0)), (brow[5] - brow[4]).normalized(), way[4] + Vector((0, -0.05, 0)))
    put(m, prism(rectangle(0.110, 0.072, 0.010), -0.002, 0.0022, CLOTH, 0.001))
    # one body behind all of it
    line = [(-0.480, -0.360, -0.490), (-0.414, -0.352, -0.598), (-0.345, -0.360, -0.668), (-0.264, -0.366, -0.726), (-0.140, -0.380, -0.768), (0, -0.390, -0.782), (0.140, -0.380, -0.768), (0.264, -0.366, -0.726), (0.345, -0.360, -0.668), (0.414, -0.352, -0.598), (0.480, -0.360, -0.490)]
    rings = []
    for i, p in enumerate(line):
        p = Vector(p)
        n = Vector((-p.x * 0.95, -p.y, -p.z)).normalized()
        d = (Vector(line[min(i + 1, 10)]) - Vector(line[max(i - 1, 0)])).normalized()
        u = n.cross(d).normalized()
        u = u if u.y > 0 else -u
        rings.append([p + u * 0.100 - n * 0.002, p - u * 0.175 - n * 0.002, p - u * 0.200 - n * 0.030, Vector((p.x, -0.80, p.z - 0.10)), Vector((p.x, -0.80, p.z - 0.24)), p + u * 0.090 - n * 0.20])
    add(loft(rings, SHELL))
    frames = {k: towards_eyes(at) for k, (at, _, _) in SCREENS.items()}
    # the scope: a round glass in a heavy ring, out of an older ship; its flange is larger than the hole was
    m, r = frames["middle"], 0.1315
    put(m, moved(lathe([(r, 0.0), (r, 0.0125), (r + 0.004, 0.0165), (r + 0.014, 0.0165), (r + 0.019, 0.0120), (r + 0.021, 0.0045), (r + 0.030, 0.0045), (r + 0.030, -0.030), (r, -0.030)], 72, (0, 0, 0), STEEL), Matrix.Identity(4)), moved(lathe([(0, -0.004), (r + 0.001, -0.004), (r + 0.001, 0.0044), (0, 0.0044)][::-1], 64, (0, 0, 0), SCREEN), Matrix.Identity(4)),
        moved(lathe([(r + 0.0215, 0.0046), (r + 0.0215, 0.0095), (r + 0.0285, 0.0095), (r + 0.0285, 0.0046)], 72, (0, 0, 0), FRAME), Matrix.Identity(4)))
    for i in range(36):
        put(m, moved(box((0, r + 0.0090, 0.0168), (0.0012 if i % 3 else 0.0024, 0.0060 if i % 3 else 0.0090, 0.0008), PAD if i % 9 else ORANGE), Matrix.Rotation(2 * math.pi * i / 36, 4, "Z")))
    for i in range(8):
        a = math.pi / 8 + i * math.pi / 4
        bolt(m @ Vector(((r + 0.025) * math.cos(a), (r + 0.025) * math.sin(a), 0.0095)), m.to_3x3() @ Vector((0, 0, 1)), 0.0062)
    # two small screens, which are no pair: the left one has keys below it, the right one was made for something larger and sits in a plate
    _, w, h = SCREENS["left"]
    put(frames["left"], prism(rectangle(w + 0.040, h + 0.046, 0.014), -0.024, 0.0, FRAME, 0.005)), bezel(frames["left"], w, h, 0.013, 0.012, keys=5)
    _, w, h = SCREENS["right"]
    plate(frames["right"] @ Matrix.Translation((0, 0, -0.006)), w + 0.052, h + 0.058, ORANGE, 0.006, 0.006), bezel(frames["right"], w, h, 0.011, 0.010)
    for s, k in ((-1, "side_left"), (1, "side_right")):
        _, w, h = SCREENS[k]
        put(frames[k], prism(rectangle(w + 0.022, h + 0.030, 0.008), -0.040, 0.0, SHELL if s < 0 else PANEL, 0.004)), bezel(frames[k], w, h, 0.009, 0.009, keys=3)
        add(pipe([tuple(frames[k] @ Vector((0, -0.045, -0.030))), tuple(frames[k] @ Vector((0, -0.085, -0.035))), (s * 0.420, DESK - 0.01, -0.560)], 0.011, STEEL, 10))
    sunk = lambda p: Vector(p) * 0.968                     # nearer to him, so that they stand on the board and not in it
    # below: two gauges with needles at the left, and at the right the plate over a hole where a third one was
    for i, (x, name) in enumerate(((-0.302, "HYD 1"), (-0.222, "COOLANT"))):
        gauge(towards_eyes(sunk((x, -0.492, -0.664 - 0.030 * i))) @ Matrix.Translation((0, 0, 0.004)), 0.0345, 0.8 - 1.7 * i, name)
    t = towards_eyes(sunk((0.222, -0.492, -0.694)))
    put(t, moved(lathe([(0, 0.000), (0.041, 0.000), (0.041, 0.0040), (0.039, 0.0052), (0, 0.0052)][::-1], 32, (0, 0, 0), SHELL), Matrix.Identity(4)))
    for i in range(4):
        screw(t, 0.033 * math.cos(0.785 + 1.571 * i), 0.033 * math.sin(0.785 + 1.571 * i), 0.0052, 0.0042)
    gauge(towards_eyes(sunk((0.304, -0.492, -0.662))) @ Matrix.Translation((0, 0, 0.004)), 0.0345, -0.4, "REACTOR")
    # a row of switches below the scope, a guard over the one in the middle
    t = frames["middle"] @ Matrix.Translation((0, -0.190, 0.008)) @ Matrix.Rotation(-0.35, 4, "X")
    plate(t, 0.300, 0.066, PANEL)
    q = t @ Matrix.Translation((0, 0, 0.006))
    for i, n in enumerate(("FUEL PUMP", "IGNITION", "LASER R", "MASTER ARM", "GUN SLED", "FLARES", "NAV LIGHTS")):
        toggle(q, -0.120 + 0.040 * i, -0.010, i not in (2, 5), ORANGE if i == 3 else None), sign(q, n, -0.120 + 0.040 * i, 0.019, 0.034, 0.014)
    # lamps of trouble: one box at each side of the view
    for s, names in ((-1, ("HULL", "SHIELD", "HEAT", "MASTER CAUTION")), (1, ("MISSILE", "MASS LOCK", "FUEL LOW", "O2 LOW"))):
        t = towards_eyes((s * 0.300, -0.218, -0.735))
        put(t, box((0, 0, -0.014), (0.128, 0.046, 0.028), FRAME, 0.005), *[box((x, -0.036, -0.016), (0.012, 0.040, 0.006), STEEL, 0.001) for x in (-0.040, 0.040)])
        for i, n in enumerate(names):
            x, y = (-0.031 if i % 2 == 0 else 0.031), (0.0102 if i < 2 else -0.0102)
            put(t, box((x, y, 0.001), (0.0565, 0.0173, 0.004), SCREEN, 0.001)), sign(t, n, x, y, 0.0537, 0.0155, 0.0034)
    # what throws marks onto the pane, on a bracket of its own
    add(box((0, -0.236, -0.905), (0.130, 0.024, 0.105), SHELL, 0.006), box((0, -0.2235, -0.905), (0.092, 0.004, 0.066), SCREEN, 0.0012), *[box((s * 0.073, -0.226, -0.905), (0.012, 0.040, 0.115), STEEL, 0.004) for s in (-1, 1)])


def consoles():
    """Beside his thighs, as wide as a hand."""
    a, b = 0.305, WALL - 0.002
    def one(s):
        ring = lambda z, y: [Vector((s * x, q, z)) for x, q in ((a, y - 0.012), (a + 0.012, y), (b, y), (b, R.floor), (a + 0.03, R.floor), (a, -0.80))]
        add(loft([ring(-0.630, DESK), ring(-0.10, DESK), ring(BACK, DESK - 0.008)], SHELL), sweep([Vector((s * (a + 0.006), DESK - 0.004, z)) for z in (-0.60, -0.10, BACK - 0.03)], chamfered(0.018, 0.018, 0.006), PAD, lambda p: Vector((0, 1, 0))))
        top = lambda x, z: frame((s * x, DESK + 0.0005, z), (1, 0, 0), (0, 0, -1))
        base = Vector((s * 0.390, DESK, -0.360))             # the boot of stick or lever
        add(box(base + Vector((0, 0.002, 0)), (0.108, 0.014, 0.130), FRAME, 0.005))
        for k in range(4):
            add(moved(lathe([(0, 0), (0.036 - 0.006 * k, 0), (0.038 - 0.006 * k, 0.004), (0.030 - 0.006 * k, 0.009), (0, 0.009)], 18, (0, 0, 0), PAD), Matrix.Translation(base + Vector((0, 0.008 + 0.008 * k, 0))) @ Matrix.Rotation(-math.pi / 2, 4, "X")))
        module(top(0.392, -0.205), 0.140, 0.130, "toggles" if s < 0 else "knobs", 40 + s, ["BUS A", "BUS B", "HYD 1", "HYD 2", "DEFROST", "FLOOD"] if s < 0 else ["O2 MIX", "TRIM"])
        add(box((s * 0.392, DESK + 0.018, 0.030), (0.140, 0.040, 0.230), CLOTH, 0.016))                                   # where his arm lies
        if s < 0:
            module(top(0.392, 0.245), 0.140, 0.150, "buttons", 47, []), module(top(0.392, 0.415), 0.140, 0.150, "vent", 48, [])
        else:                                               # one box that is newer than all the rest, on two angles, with its cable
            add(box((0.392, DESK + 0.046, 0.270), (0.128, 0.078, 0.190), ORANGE, 0.008), *[box((0.392, DESK + 0.006, 0.270 + q * 0.112), (0.100, 0.012, 0.040), STEEL, 0.002) for q in (-1, 1)], *[box((0.392, DESK + 0.0875, 0.215 + 0.018 * k), (0.086, 0.005, 0.007), PAD, 0.001) for k in range(6)])
            add(pipe([(0.392, DESK + 0.055, 0.365), (0.392, DESK + 0.070, 0.420), (0.440, DESK + 0.10, 0.455), (0.466, DESK + 0.19, 0.440)], 0.0075, FRAME, 8, 0.03)), module(top(0.392, 0.455), 0.140, 0.100, "blank", 50, ["EXT. PWR"])
        knee = frame((s * (a - 0.001), -0.66, -0.16), (0, 0, -s), (0, 1, 0))
        plate(knee, 0.66, 0.24, PANEL if s > 0 else SHELL, 0.004), sign(knee @ Matrix.Translation((0, 0, 0.004)), "KESTREL YARD" if s < 0 else "28 V DC", 0.22, 0.07, 0.10, 0.040)
        for k, (r, stuff) in enumerate(((0.0080, FRAME), (0.0060, ORANGE), (0.0060, PAD))):                             # cables along the knee, in straps
            add(pipe([(s * (a - 0.012), -0.525 - 0.014 * k, z) for z in (-0.64, -0.30, 0.10, 0.50)], r, stuff, 7))
        for z in (-0.52, -0.24, 0.06, 0.36):
            add(box((s * (a - 0.011), -0.539, z), (0.024, 0.052, 0.020), CLOTH, 0.003), box((s * (a - 0.0245), -0.539, z), (0.005, 0.022, 0.024), STEEL, 0.001))
    both(one)


def lever():
    """The throttle: the stump of the first one, and bolted to it a flat bar with holes out of some machine, with a ball of rubber."""
    t = [beam((0, -0.02, 0), (0, 0.055, 0.0), (1, 0, 0), 0.030, 0.014, FRAME, 0.85), box((0.010, 0.092, 0), (0.006, 0.120, 0.026), STEEL, 0.002)]
    t += [moved(lathe([(0, 0), (0.0062, 0), (0.0062, 0.005), (0, 0.006)][::-1], 6, (0, 0, 0), STEEL), Matrix.Translation((0.013, y, 0)) @ Matrix.Rotation(math.pi / 2, 4, "Y")) for y in (0.040, 0.056)]
    t += [moved(lathe([(0.0038, -0.0005), (0.0060, -0.0005), (0.0060, 0.0012), (0.0038, 0.0012)], 12, (0, 0, 0), PAD), Matrix.Translation((0.0128, y, 0)) @ Matrix.Rotation(math.pi / 2, 4, "Y")) for y in (0.082, 0.098, 0.114)]
    ball = [(0, -0.030), (0.012, -0.028), (0.022, -0.020), (0.028, -0.009), (0.030, 0.002), (0.027, 0.014), (0.019, 0.024), (0.009, 0.029), (0, 0.030)]
    t += [moved(lathe(ball[::-1], 24, (0, 0, 0), PAD), Matrix.Translation((0.010, 0.166, 0)) @ Matrix.Rotation(-math.pi / 2, 4, "X")), moved(lathe([(0, 0), (0.010, 0), (0.010, 0.010), (0, 0.010)][::-1], 6, (0, 0, 0), STEEL), Matrix.Translation((0.010, 0.131, 0)) @ Matrix.Rotation(-math.pi / 2, 4, "X"))]
    return t + [box((0.010, 0.1965, 0), (0.010, 0.004, 0.010), ORANGE, 0.001)]


def below():
    """Floor, pedals, the way down into the nose, and behind the pedals what the ship is held together by."""
    add(box((0, R.floor - 0.015, -0.45), (2 * WALL, 0.03, 2.10), SHELL), box((0, (R.floor - 0.56) / 2, -1.500), (2 * WALL, 0.72, 0.03), SHELL))
    for i in range(16):
        add(box((0, R.floor + 0.005, -1.30 + 0.100 * i), (0.50, 0.010, 0.042), PAD, 0.003))
    for s in (-1, 1):
        t = Matrix.Translation((s * 0.135, R.floor + 0.18, -1.05)) @ Matrix.Rotation(-0.55, 4, "X")
        add(moved(box((0, 0, 0), (0.105, 0.170, 0.018), STEEL, 0.005), t), pipe([(s * 0.135, R.floor + 0.13, -1.07), (s * 0.135, R.floor + 0.04, -1.20), (s * 0.135, R.floor + 0.22, -1.44)], 0.014, FRAME, 8), *[moved(box((0, -0.058 + 0.030 * k, 0.011), (0.092, 0.010, 0.006), PAD, 0.0015), t) for k in range(5)])
    # the deck before the brow, down to the foot of the pane, a sheet with stiffeners and two slots of warm air
    rings = []
    for z, y in ((-0.965, -0.330), (-1.20, -0.480), (-1.46, -0.648)):
        w = 0.480
        rings.append([Vector((x * w, y + 0.016 * (1 - x * x), z)) for x in np.linspace(-1, 1, 7)] + [Vector((w, y - 0.06, z)), Vector((-w, y - 0.06, z))])
    add(loft(rings, FRAME))
    for x in (-0.30, -0.10, 0.10, 0.30):
        add(beam((x, -0.318, -0.97), (x, -0.632, -1.45), (0, 0.84, 0.54), 0.024, 0.014, SHELL, 0.7))
    for x in (-0.20, 0.20):
        for k in range(6):
            z = -1.34 - 0.016 * k
            add(box((x, -0.480 + 0.6462 * (z + 1.20) + 0.020, z), (0.130, 0.008, 0.007), PAD))
    for k, (r, stuff) in enumerate(((0.010, STEEL), (0.007, ORANGE), (0.009, FRAME))):
        add(pipe([(-0.42 + 0.022 * k, -0.70, -0.70), (-0.42 + 0.022 * k, -0.95, -0.92), (-0.42 + 0.022 * k, -0.98, -1.49)], r, stuff, 8))


def rear():
    """The wall at his back, a hand behind his head: what he breathes, a net with what he owns, a lamp."""
    z = BACK
    ring = [(WALL, R.floor), (WALL, -0.20), (0.44, 0.0), (0.37, 0.285), (-0.37, 0.285), (-0.44, 0.0), (-WALL, -0.20), (-WALL, R.floor)]
    add(loft([[(x, y, q) for x, y in ring] for q in (z, z + 0.03)], SHELL))
    for s in (-1, 1):                                       # around the opening of the hood
        add(sweep([Vector((s * 0.455, -0.17, z - 0.012)), Vector((s * 0.425, 0.0, z - 0.012)), Vector((s * 0.358, 0.268, z - 0.012)), Vector((0, 0.270, z - 0.012))], chamfered(0.026, 0.024, 0.006), PAD, lambda p: Vector((p.x, p.y + 0.3, 0))))
        add(box((s * 0.300, -0.10, z - 0.012), (0.016, 0.60, 0.022), FRAME, 0.003))
    at = Matrix.Translation((-0.385, -0.215, z - 0.075)) @ Matrix.Rotation(-math.pi / 2, 4, "X")                       # a bottle, upright, in two bands
    add(moved(lathe([(0, 0), (0.030, 0.003), (0.052, 0.022), (0.055, 0.045), (0.055, 0.300), (0.042, 0.338), (0.018, 0.350), (0.016, 0.372), (0, 0.372)], 24, (0, 0, 0), ORANGE), at))
    for y in (0.09, 0.25):
        add(moved(lathe([(0.0560, -0.011), (0.0595, -0.009), (0.0595, 0.009), (0.0560, 0.011)], 24, (0, 0, 0), STEEL), at @ Matrix.Translation((0, 0, y))))
    add(pipe([(-0.385, 0.160, z - 0.075), (-0.330, 0.205, z - 0.060), (-0.250, 0.150, z - 0.045), (-0.235, -0.10, z - 0.045), (-0.20, -0.42, z - 0.05)], 0.0095, PAD, 10, 0.04))
    # a net over a bag
    add(box((0.375, -0.050, z - 0.055), (0.150, 0.220, 0.095), CLOTH, 0.030))
    for k in range(5):
        add(pipe([(0.298, -0.14 + 0.045 * k, z - 0.010), (0.305, -0.14 + 0.045 * k, z - 0.108), (0.445, -0.14 + 0.045 * k, z - 0.108), (0.455, -0.14 + 0.045 * k, z - 0.010)], 0.0025, FRAME, 5, 0.012))
    for k in range(4):
        add(pipe([(0.315 + 0.040 * k, -0.165, z - 0.030), (0.315 + 0.040 * k, -0.160, z - 0.109), (0.315 + 0.040 * k, 0.060, z - 0.109), (0.315 + 0.040 * k, 0.065, z - 0.030)], 0.0025, FRAME, 5, 0.012))
    m = frame((0, 0.205, z - 0.002), (1, 0, 0), (0, 1, 0))
    module(m, 0.300, 0.075, "toggles", 61, ["CABIN PRESS", "LIFE SUPPORT", "O2 MIX", "CANOPY", "SEAT ARM", "JETTISON", "EMERGENCY", "HATCH"])
    add(box((0.300, 0.235, z - 0.030), (0.060, 0.020, 0.030), FRAME, 0.004), box((0.300, 0.2235, z - 0.030), (0.046, 0.004, 0.020), GLOW))


if __name__ == "__main__":
    begin()
    room(EYES, [(r[0] + EYES[2], (r[1], r[2] + EYES[1]), (s[1], s[2] + EYES[1]), r[2] + EYES[1]) for r, s in zip(ROOF, SILL)], STUFF, wall=WALL, back=BACK)
    lining(), coaming(), board(), consoles(), below(), seat(soft=(0.015, 0.018)), rear()
    kit.throttle = lever
    finish(sys.argv[sys.argv.index("--") + 1], "gnat", lights=(1.0, 0.78, 0.50))
