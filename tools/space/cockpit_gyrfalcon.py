"""Where one sits in a Gyrfalcon: high in its head, under one bubble of glass without a bar in it, before a blade as thin as a wing with one band of dark screens below it. All is light grey and as little as possible: a post
between the knees, an arm at each side that ends in a point, walls of sheets that lie over each other like feathers. What is yellow is touched, as the falcon's feet are.
  blender --background --factory-startup --python tools/space/cockpit_gyrfalcon.py -- assets/models/space
writes cockpit_gyrfalcon.gltf and .bin. Philipp, 2026-12-31: every ship its own cockpit, "just as high quality and detailed like the new ship upgrades". Everything here is counted from the pilot's eyes, x to the right, y up, z back
(rooms.py); the glass over it is CANOPY in gyrfalcon.py."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from rooms import *

EYES = (0, 1.92, -8.30)                                    # in the ship; the same in gyrfalcon.py and cockpit.cpp
STUFF = {SHELL: ("cockpit pearl", (0.265, 0.275, 0.285), 0, 0.72, "paint", 0.42, None),
         PANEL: ("cockpit slate", (0.070, 0.077, 0.088), 0, 0.80, "paint", 0.36, None),
         FRAME: ("cockpit carbon", (0.018, 0.019, 0.021), 0, 0.62, "weave", 0.10, None),
         CLOTH: ("cockpit blue cloth", (0.052, 0.070, 0.100), 0, 1.0, "weave", 0.10, None),
         ORANGE: ("cockpit falcon yellow", (0.60, 0.385, 0.030), 0, 0.70, "paint", 0.30, None),
         GLOW: ("cockpit ice light", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (0.42, 0.88, 1.0, 1.7)),
         AMBER: ("cockpit gold light", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (1.0, 0.70, 0.20, 1.3))}
SCREENS = {                                                 # middle, wide, high: the same in cockpit.cpp
    "middle": ((0, -0.440, -0.725), 0.330, 0.190), "left": ((-0.330, -0.427, -0.645), 0.262, 0.190), "right": ((0.330, -0.427, -0.645), 0.262, 0.190),
    "side_left": ((-0.655, -0.420, -0.330), 0.150, 0.115), "side_right": ((0.655, -0.420, -0.330), 0.150, 0.115)}
# The sill is where the glass comes out of the hull, which stands higher than its own lower edge.
ROWS = [(-11.8, (0.27, 0.46), (0.52, 0.41), 0.48), (-10.3, (0.44, 1.52), (0.95, 0.79), 1.56), (-8.2, (0.52, 2.35), (1.08, 1.29), 2.40), (-6.4, (0.56, 2.48), (1.09, 1.62), 2.50)]


def blade():
    """The hood: a wing, thick as a thumb in the middle, whose tips are drawn back to the pilot's hands."""
    # x, height of its upper side, its edge towards him, its edge ahead, how thick
    cuts = [(0.0, -0.334, -0.840, -1.330, 0.034), (0.16, -0.332, -0.835, -1.320, 0.033), (0.34, -0.324, -0.775, -1.230, 0.030), (0.52, -0.324, -0.660, -1.060, 0.026), (0.68, -0.330, -0.520, -0.860, 0.021), (0.80, -0.345, -0.385, -0.650, 0.016), (0.880, -0.362, -0.250, -0.450, 0.010)]
    def ring(x, y, z0, z1, t):
        d = z1 - z0
        up = 0.016 * (1 - x)
        return [Vector((x, y - t, z0 - 0.010)), Vector((x, y - 0.45 * t, z0)), Vector((x, y, z0 - 0.012)), Vector((x, y + up, z0 + 0.30 * d)), Vector((x, y + 0.6 * up - 0.02, z0 + 0.65 * d)), Vector((x, y - 0.075 - 0.09 * (1 - x), z1)), Vector((x, y - 0.090 - 0.09 * (1 - x) - t * 0.3, z1)), Vector((x, y - t - 0.03, z0 + 0.55 * d))]
    mirror = [ring(*c) for c in cuts]
    left = [[Vector((-p.x, p.y, p.z)) for p in r] for r in reversed(mirror[1:])]
    add(loft(left + mirror, SHELL))
    edge = [Vector((c[0], c[1] - 0.45 * c[4], c[2] + 0.002)) for c in cuts]
    line = [Vector((-p.x, p.y, p.z)) for p in reversed(edge[1:])] + edge
    add(sweep(line, chamfered(0.012, 0.020, 0.004), FRAME, lambda p: Vector((0, 0, 1))), sweep([p + Vector((0, -0.020, -0.020)) for p in line[1:-1]], chamfered(0.004, 0.007, 0.001), GLOW, lambda p: Vector((0, -1, 0.2))))
    # two joints in it, as between feathers, and a mat that does not mirror
    for s in (-1, 1):
        for x in (0.255, 0.600):
            c = [np.interp(x, [q[0] for q in cuts], [q[i] for q in cuts]) for i in range(5)]
            r = ring(x, *c[1:])
            add(pipe([Vector((s * p.x, p.y + 0.0008, p.z)) for p in r[2:6]], 0.0022, FRAME, 6, 0.02))
        inner = [(x, [np.interp(x, [q[0] for q in cuts], [q[i] for q in cuts]) for i in range(1, 5)]) for x in (0.275, 0.38, 0.48, 0.585)]
        add(loft([[Vector((s * x, p.y + h, p.z)) for p, h in ((r[2] + Vector((0, 0.002, -0.020)), 0.0008), (r[3], 0.0035), (r[4], 0.0035), (r[4], -0.002), (r[2] + Vector((0, 0, -0.020)), -0.002))] for x, c in inner for r in (ring(x, *c),)], PAD))
    # the projector lies flush in the middle
    m = frame((0, -0.3185, -0.985), (1, 0, 0), (0, 0.05, -1))
    put(m, prism(rectangle(0.200, 0.140, 0.040), -0.006, 0.006, FRAME, 0.004), prism(rectangle(0.150, 0.092, 0.024), 0.004, 0.0075, SCREEN, 0.001))
    for k in range(5):
        put(m, box((-0.052 + 0.026 * k, -0.058, 0.0068), (0.014, 0.004, 0.002), GLOW if k == 2 else STEEL, 0.0005))


def band():
    """One band of dark glass and carbon that bends around him; the pictures are in it, not on it."""
    line = [(-0.572, -0.440, -0.4520), (-0.463, -0.431, -0.5840), (-0.330, -0.427, -0.6495), (-0.185, -0.434, -0.7305), (0, -0.440, -0.7360), (0.185, -0.434, -0.7305), (0.330, -0.427, -0.6495), (0.463, -0.431, -0.5840), (0.572, -0.440, -0.4520)]
    rings = []
    for i, p in enumerate(line):
        p = Vector(p)
        n = (-p).normalized()
        d = (Vector(line[min(i + 1, 8)]) - Vector(line[max(i - 1, 0)])).normalized()
        u = n.cross(d).normalized()
        u = u if u.y > 0 else -u
        e = 0.62 if i in (0, 8) else 1
        rings.append([p + u * 0.112 * e - n * 0.002, p + u * 0.118 * e - n * 0.012, p + u * 0.095 * e - n * 0.050, p - u * 0.085 * e - n * 0.055, p - u * 0.122 * e - n * 0.014, p - u * 0.114 * e - n * 0.002])
    add(loft(rings, FRAME))
    frames = {k: towards_eyes(at) for k, (at, _, _) in SCREENS.items()}
    for k in ("middle", "left", "right"):
        _, w, h = SCREENS[k]
        bezel(frames[k], w, h, 0.007, 0.009)
        put(frames[k], box((0, -h / 2 - 0.0125, 0.004), (w * 0.86, 0.0022, 0.002), GLOW, 0.0004))
    # keys that lie flat at both ends of the band
    for s in (-1, 1):
        t = towards_eyes((s * 0.526, -0.432, -0.500))
        for i in range(2):
            for j in range(5):
                c = random.Random(10 * i + j + 5 * s).random()
                button(t @ Matrix.Translation((0, 0, 0.006)), -0.016 + 0.032 * i, -0.064 + 0.032 * j, GLOW if c < 0.22 else AMBER if c < 0.32 else ORANGE if c < 0.42 else PAD, 0.026, 0.024)
    # lamps that tell of trouble, let into the hood's edge
    for s, names in ((-1, ("HULL", "SHIELD", "HEAT", "MASTER CAUTION")), (1, ("MISSILE", "MASS LOCK", "FUEL LOW", "O2 LOW"))):
        t = towards_eyes((s * 0.300, -0.272, -0.850))
        put(t, prism(rectangle(0.146, 0.052, 0.012), -0.040, 0.0, FRAME, 0.003))
        for i, n in enumerate(names):
            x, y = (-0.034 if i % 2 == 0 else 0.034), (0.0112 if i < 2 else -0.0112)
            put(t, box((x, y, 0.001), (0.062, 0.0190, 0.004), SCREEN, 0.001)), sign(t, n, x, y, 0.059, 0.0170, 0.0034)


def post():
    """What carries the band: one post between his knees, narrower than a hand is long, with what he needs once in a fight."""
    line = [(-0.530, -0.760, 0.100), (-0.580, -0.760, 0.104), (-0.840, -0.690, 0.098), (-1.000, -0.640, 0.092), (R.floor + 0.02, -0.620, 0.110)]
    add(loft([[Vector((x, y, z)) for x, z in ((-w, a), (-w + 0.02, a + 0.022), (w - 0.02, a + 0.022), (w, a), (w, a - 0.12), (w - 0.03, a - 0.16), (-w + 0.03, a - 0.16), (-w, a - 0.12))] for y, a, w in line], SHELL))
    face = lambda y: frame((0, y, float(np.interp(-y, [0.560, 0.840, 1.0], [-0.770, -0.690, -0.640])) + 0.0225), (1, 0, 0), (0, 1, -0.29))
    module(face(-0.612), 0.150, 0.082, "toggles", 71, ["MASTER ARM", "LASER L", "LASER R", "GUN SLED"])
    t = face(-0.720)
    plate(t, 0.150, 0.110, PANEL)
    q = t @ Matrix.Translation((0, 0, 0.006))
    add(moved(lathe([(0, 0), (0.043, 0), (0.043, 0.004), (0.036, 0.010), (0.036, 0.022), (0.031, 0.026), (0, 0.026)], 40, (0, 0, 0), FRAME), q), moved(lathe([(0.0365, 0.010), (0.0375, 0.012), (0.0375, 0.019), (0.0365, 0.021)], 40, (0, 0, 0), ORANGE), q))
    for k in range(24):
        add(moved(box((0, 0.0370, 0.016), (0.0032, 0.0022, 0.014), STEEL if k else GLOW, 0.0005), q @ Matrix.Rotation(2 * math.pi * k / 24, 4, "Z")))
    module(face(-0.835), 0.150, 0.095, "buttons", 73, []), module(face(-0.930), 0.150, 0.070, "vent", 74, [])
    sign(face(-0.985), "SERIAL 0417", 0, 0, 0.090, 0.032, 0.0010)


def arms():
    """At each side an arm that comes to a point ahead, like a feather: stick or throttle on it, few keys, a cushion."""
    def one(s):
        cut = lambda z, a, b, deep: [Vector((s * x, y, z)) for x, y in ((a, R.base - 0.012), (a + 0.014, R.base), (b, R.base), (b, R.base - deep), ((a + b) / 2 + 0.03, R.base - deep), (a + 0.02, R.base - 0.45 * deep))]
        far = R.wall - 0.012
        add(loft([cut(z, a, far, d) for z, a, d in ((-0.660, 0.700, 0.04), (-0.560, 0.570, 0.06), (-0.440, 0.440, 0.075), (-0.250, 0.425, 0.095), (0.10, 0.430, 0.13), (0.56, 0.440, 0.16), (0.80, 0.520, 0.16))], SHELL))
        add(sweep([Vector((s * x, R.base - 0.006, z)) for x, z in ((0.700, -0.655), (0.575, -0.555), (0.448, -0.440), (0.432, -0.250), (0.437, 0.10), (0.446, 0.56))], chamfered(0.016, 0.018, 0.005), FRAME, lambda p: Vector((0, 1, 0))))
        add(sweep([Vector((s * x, R.base - 0.026, z)) for x, z in ((0.592, -0.540), (0.452, -0.425), (0.436, -0.250), (0.441, 0.10), (0.450, 0.50))], chamfered(0.003, 0.006, 0.0008), GLOW, lambda p: Vector((-s, 0, 0))))
        top = lambda x, z: frame((s * x, R.base + 0.0005, z), (1, 0, 0), (0, 0, -1))
        at, w, h = SCREENS["side_right" if s > 0 else "side_left"]
        m = towards_eyes(at)
        put(m, prism(rectangle(w + 0.026, h + 0.026, 0.012), -0.024, 0.0, FRAME, 0.004))
        bezel(m, w, h, 0.007, 0.009)
        c = Vector(at) + m.to_3x3() @ Vector((0, 0, -0.022))
        add(pipe([c, c + Vector((s * 0.05, -0.03, -0.05)), Vector((s * 0.735, R.base - 0.01, -0.400))], 0.012, STEEL, 12, 0.03))
        base = Vector((s * 0.500, -0.488, -0.360))
        add(box(base + Vector((0, -0.028, 0.0)), (0.120, 0.034, 0.150), PANEL, 0.014))
        for k in range(4):
            add(moved(lathe([(0, 0), (0.040 - 0.007 * k, 0), (0.042 - 0.007 * k, 0.004), (0.033 - 0.007 * k, 0.010), (0, 0.010)], 18, (0, 0, 0), PAD), Matrix.Translation(base + Vector((0, -0.010 + 0.009 * k, 0))) @ Matrix.Rotation(-math.pi / 2, 4, "X")))
        module(top(0.640, -0.170), 0.120, 0.170, "buttons", 80 + s, []), module(top(0.800, -0.170), 0.170, 0.170, "toggles", 83 + s, ["ENGINE L", "ENGINE R", "IGNITION", "BOOST", "RCS", "GYRO"] if s < 0 else ["RACK 1", "RACK 2", "FLARES", "MASTER ARM", "SHIELD GEN", "HATCH"])
        module(top(0.800, -0.010), 0.170, 0.120, "knobs", 86 + s, ["COMMS", "RADAR"] if s < 0 else ["O2 MIX", "CABIN PRESS"]), module(top(0.800, 0.125), 0.170, 0.120, "vent", 88 + s, [])
        add(loft([[Vector((s * x, R.base + y, z)) for x, y in ((0.462, 0), (0.468, h), (0.640, h), (0.648, 0))] for z, h in ((-0.030, 0.012), (0.000, 0.036), (0.300, 0.040), (0.360, 0.012))], CLOTH))            # where his arm lies
        plate(top(0.700, 0.500), 0.400, 0.220, PANEL), sign(top(0.700, 0.500) @ Matrix.Translation((0, 0, 0.006)), "INSPECTED" if s < 0 else "28 V DC", 0.10, 0.05, 0.080, 0.032), sign(top(0.700, 0.500) @ Matrix.Translation((0, 0, 0.006)), "KESTREL YARD", -0.06, 0.05, 0.10, 0.040)
    both(one)
    for k in range(2):                                      # left: a pair of small levers, one for each engine
        t = Matrix.Translation((-0.640 - 0.030 * k, R.base, -0.300)) @ Matrix.Rotation(-0.45 + 0.12 * k, 4, "X")
        add(moved(box((0, 0.030, 0), (0.006, 0.070, 0.014), STEEL, 0.002), t), moved(tube(0.010, 0.026, 14, (0, 0, 0), ORANGE, 0.003), t @ Matrix.Translation((-0.013, 0.070, 0)) @ Matrix.Rotation(math.pi / 2, 4, "Y")))


def feathers():
    """The walls: sheets that lie over each other from ahead to behind, each with one bolt."""
    def one(s):
        many = 17
        for i in range(many):
            z = -1.75 + (R.back + 1.70) * i / (many - 1)
            sill = pane(z)[1].y - 0.055
            low = R.floor + 0.04
            w = R.wall if z > -1.2 else min(R.wall, pane(z)[1].x - 0.03)
            if sill - low < 0.1:
                continue
            t = Matrix.Translation((s * (w - 0.010), 0, z)) @ Matrix.Rotation(s * 0.10, 4, "Y")
            pts = [(-0.115, low), (0.115, low), (0.115, sill), (-0.115, sill), (-0.135, (sill * 0.7 + low * 0.3))]
            n = len(pts)
            v = [(x, y, q) for x in (-0.004, 0.004) for q, y in pts]
            add(moved(body(v, [tuple(range(n)), tuple(range(2 * n - 1, n - 1, -1)), *[(k, (k + 1) % n, n + (k + 1) % n, n + k) for k in range(n)]], SHELL if i % 3 else PANEL), t))
            bolt(t @ Vector((-s * 0.004, sill - 0.045, -0.085)), (-s, 0, 0), 0.0075)
        for k, (r, stuff) in enumerate(((0.010, FRAME), (0.006, ORANGE))):
            add(pipe([Vector((s * (R.wall - 0.045), pane(z)[1].y - 0.080 - 0.024 * k, z)) for z in np.linspace(-1.1, R.back, 9)], r, stuff, 10, 0.05))
    both(one)


def saddle():
    """The kit's seat, leaned back, narrow at the shoulders, with a rail at each side on which it leaves the ship."""
    first = len(kit.THINGS)
    kit.seat()
    lean = Matrix.Translation((0, -0.735, 0.115)) @ Matrix.Rotation(0.13, 4, "X") @ Matrix.Translation((0, 0.735, -0.115)) @ Matrix.Translation((0, -1.13, 3.92))
    for t in kit.THINGS[first:]:
        moved(t, lean)
    for s in (-1, 1):
        add(beam((s * 0.235, R.floor + 0.05, 0.42), (s * 0.235, 0.10, 0.72), (1, 0, 0), 0.040, 0.070, SHELL, 1), beam((s * 0.235, R.floor + 0.05, 0.375), (s * 0.235, 0.10, 0.675), (1, 0, 0), 0.018, 0.022, STEEL, 1))
        add(pipe([(s * 0.085, -0.02, 0.42), (s * 0.095, 0.075, 0.40), (s * 0.03, 0.095, 0.395), (0, 0.095, 0.395)], 0.010, ORANGE, 10, 0.03))
    add(box((0, R.floor + 0.10, 0.08), (0.40, 0.20, 0.52), PANEL, 0.03))


if __name__ == "__main__":
    begin()
    room(EYES, ROWS, STUFF, wall=0.930, front=-3.45, back=1.17, base=-0.520)
    cage(hoops=((0.32, 0.060),), rail=(0.040, 0.056), latches=(0.52,), grab=(), leads=False, roof_from=0.32), overhead(0.36, 0.62, False)
    blade(), band(), post(), arms(), feathers(), floor_and_nose(ribs=0, feet=0.225), saddle(), behind()
    finish(sys.argv[sys.argv.index("--") + 1], "gyrfalcon", (0.55, 0.86, 1.0))
