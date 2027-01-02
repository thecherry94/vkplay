"""Kestrel, the gardens: each town is a valley of 600 m under one glass roof, and lies along the axis like a ship. Its tower divides in two like the fork of a tree.

  LOOK=far bash out/draw/run.sh docs/superpowers/research/stations/drawn/kestrel2/gardens.py          far, side, close, near, behind, mouth
  SEEN="far;side" bash out/draw/draft.sh ...                                                            small and quick"""
import os, sys
sys.path[:0] = [os.path.dirname(os.path.abspath(__file__))]
from parts import *

ship, rest = [], []
R, TURN = 990.0, 0.0                            # the outer hull of the towns
CELL, FIRST, CELLS = 44.0, -160.0, 12           # a town is twelve cells long, and a bow at each end
LAST = FIRST + CELL * CELLS
MID = (FIRST + LAST) / 2
ROOF = [(122, 120), (112, 148), (84, 172), (44, 185), (0, 189)]       # the glass: how far to the side, how high


def plate(b, line, thick, z0, z1, stuff, side=1):
    """Armour along a line in the cross-section, from z0 to z1. side 1: to the left of the way one goes."""
    p = [V((x, y, 0)) for x, y in line]
    n = []
    for i in range(len(p)):
        d = [(p[j + 1] - p[j]).normalized() for j in (i - 1, i) if 0 <= j < len(p) - 1]
        q = [V((-e.y, e.x, 0)) * side for e in d]
        m = sum(q, V())
        n.append(m / max(m.dot(q[0]), 0.3))
    o = [a + c * thick for a, c in zip(p, n)]
    pts = [(a.x, a.y) for a in p] + [(a.x, a.y) for a in o[::-1]]
    b.rings([[(x, y, z) for x, y in pts] for z in (z0, z1)], stuff)


mir = lambda l: [(-x, y) for x, y in l]


def valley(b, k, rng, z0, z1):
    """What one sees through the roof: a stream, meadows that climb to both sides in steps, houses, trees, ways with lamps; and under the ridge the line of light that is their sun."""
    l, zc = z1 - z0, (z0 + z1) / 2
    wind = lambda z: 10 * math.sin(z / 37.0) + 5 * math.sin(z / 17.0)
    b.box((0, 117.2, zc), (236, 1.6, l), "grass")
    for i in range(4):                                                           # the stream, and its banks
        a, e = z0 + l * i / 4, z0 + l * (i + 1) / 4
        for w, y, stuff in ((11, 118.2, "stone"), (8, 118.5, "water")):
            b.face([(wind(a) - w, y, a), (wind(a) + w, y, a), (wind(e) + w, y, e), (wind(e) - w, y, e)], stuff)
    for s in (1, -1):
        b.box((s * 84, 120.6, zc), (64, 5.4, l), "stone", 0, "grass"), b.box((s * 101, 125, zc), (34, 4, l), "stone", 0, "grass"), b.box((s * 52.5, 120.6, zc), (1.4, 5.8, l), "stone"), b.box((s * 84, 125.2, zc), (1.4, 4.8, l), "stone")
        for x, y in ((36, 118.1), (60, 123.4)):                                  # ways
            b.box((s * x, y, zc), (4.2, 0.3, l), "stone"), b.lights((s * (x + 3), y + 3.6, z0 + 7), (s * (x + 3), y + 3.6, z1 - 7), 15, (0.6, 0.4, 0.6), "lantern")
        for z in np.arange(z0 + 8, z1 - 5, 14.6):                                 # houses on both steps
            for x, y, high in ((72, 123.3, (6.5, 9.8, 9.8)), (102, 127, (6.5, 9.8, 13))):
                if rng.random() < 0.72:
                    house(b, (s * (x + rng.uniform(-3, 3)), y, z + rng.uniform(-1.5, 1.5)), rng.uniform(9, 13), rng.choice(high), rng.uniform(9, 12.5), rng, rng.choice(("stone", "white", "frame")), 0.55, rng.choice(("grass", "deck", "stone")))
                else:
                    grove(b, (s * x, y, z), 7, 6, rng, 5, (4, 13))
    for s in (1, -1):
        for z in (z0 + 10, z0 + 31):
            if rng.random() < 0.85:
                grove(b, (s * 24 + wind(z) * 0.5, 118, z), 5, 9, rng, rng.randint(4, 7), (4, rng.uniform(9, 16)))
            grove(b, (s * 46, 118, z + 6), 3, 8, rng, 3, (3, 8))
    if k % 3 == 1:
        b.beam((wind(zc) - 14, 120, zc), (wind(zc) + 14, 120, zc), 4, 0.8, "stone", (0, 1, 0))      # a bridge
    b.box((0, 184.0, zc), (4.4, 1.0, l - 3), "street"), b.box((0, 190.2, zc), (1.6, 0.8, l - 4), "line")
    if FINE:
        for _ in range(16):
            person(b, (rng.choice((1, -1)) * rng.uniform(34.5, 38), 118.2, rng.uniform(z0, z1)))


def roof_ribs(b, z, scale=1.0, lift=0.0, strong=True):
    line = [(x * scale, 120 + (y - 120) * (1 - lift) ) for x, y in ROOF]
    both = line + [(-x, y) for x, y in line[-2::-1]]
    for p, q in zip(both, both[1:]):
        b.beam((*p, z), (*q, z), 1.6 if strong else 0.8, 2.6 if strong else 1.2, "white" if strong else "frame", (0, 0, 1))


def cell(k, seed):
    """44 m of a town, from a frame to the next."""
    b, rng = Bits(), random.Random(seed)
    z0, z1, zc = 0.0, CELL, CELL / 2
    body = [(-24, 10), (24, 10), (94, 18), (124, 62), (124, 80), (112, 84), (112, 114), (-112, 114), (-112, 84), (-124, 80), (-124, 62), (-94, 18)]
    b.rings([[(x, y, z) for x, y in body] for z in (z0, z1)], "hull")
    for s in (1, -1):
        f = (lambda l: l) if s > 0 else mir
        a, e = z0 + 2.0, z1 - 2.0
        # armour outside, in three courses; now and then a cut with slats and light behind them
        if k % 4 == 2:
            plate(b, f([(27, 9), (58, 12.6)]), 9, a, e, "white", -s), plate(b, f([(63, 13), (69, 13.8)]), 9, a, e, "white", -s), plate(b, f([(86, 15.8), (93, 16.6)]), 9, a, e, "white", -s)
            b.box((s * 77.5, 11, zc), (17, 1, 36), "dim")
            for z in np.arange(a + 2, e, 3.0):
                b.box((s * 77.5, 8.2, z), (17, 5, 1.3), "frame")
        else:
            plate(b, f([(27, 9), (58, 12.6)]), 9, a, e, "white", -s), plate(b, f([(63, 13), (93, 16.6)]), 9, a, e, "blue" if k in (3, 8) else "white", -s)
        plate(b, f([(98, 22), (126, 62)]), 7, a, e, "white" if k % 3 else "grey", -s), plate(b, f([(126, 65), (126, 78)]), 6, a, e, "grey", -s), [b.box((s * 132.3, 71.5, z), (0.8, 8, 3.2), "dark") for z in np.arange(a + 5, e - 3, 6.5)]
        b.box((s * 60.5, 10.6, zc), (3.4, 1.0, CELL - 14), "lamp amber") if k % 2 else None
        # the street under the overhang: shops, columns, a rail, trees
        b.box((s * 122, 79.4, zc), (16, 1.2, CELL), "stone"), b.box((s * 112.4, 85.6, zc), (0.5, 9, CELL), "off"), b.box((s * 128.4, 90.2, zc), (1.0, 0.5, CELL), "street")
        z = z0 + 1
        while z < z1 - 4:
            w = rng.choice((5, 7, 9))
            b.box((s * 113, 83.6, min(z + w / 2, z1 - 2)), (0.5, 6, min(w - 1.2, 8)), rng.choice(("street", "street", "warm", "cool", "dim")))
            z += w
        for z in (z0 + 11, z1 - 11):
            b.box((s * 127.5, 85.5, z), (2.2, 12, 1.5), "frame")
        if FINE:
            railing(b, (s * 129.6, 80, z0), (s * 129.6, 80, z1))
            for _ in range(14):
                person(b, (s * rng.uniform(116, 128), 80, rng.uniform(z0, z1)))
            for z in np.arange(z0 + 6, z1 - 3, 11):
                door(b, (s * 113.4, 80.1, z), (s, 0, 0))
        b.box((s * 121, 91.6, zc), (18, 2.4, CELL), "grey"), b.box((s * 130.6, 91.8, zc), (1.2, 4.4, CELL), "blue")
        # homes above it
        for i, (u, l) in enumerate(((z0 + 3.0, 17.2), (z0 + 23.8, 17.2))):
            decks(b, (s * 119, 93, u if s < 0 else u + l), (0, 0, 1 if s < 0 else -1), (0, 1, 0), (s, 0, 0), l, 6, rng, lit=0.62)
        for z in (z0 + 1, zc, z1 - 1):
            b.box((s * 119, 104, z), (6, 22, 3.6), "white")
        b.box((s * 117, 116.6, zc), (16, 3.2, CELL), "white"), b.box((s * 125.2, 115.6, zc), (0.8, 0.5, CELL), "line")
    # the trench below: pipes, a rail for what hangs there, cross frames
    for x, r, stuff in ((-18, 3.0, "pipe"), (-11, 1.6, "amber"), (12, 2.2, "bare"), (18, 3.0, "pipe")):
        b.tube((x, 10 - r, z0), (x, 10 - r, z1), r, stuff, 8, caps=False)
    b.box((0, 8.6, zc), (9, 2.4, CELL), "dark"), b.box((0, 7.1, zc), (1.4, 0.6, CELL), "line"), small(b, -9, 9, z0 + 4, z1 - 4, 10, rng, 6, (-6, -3), long_=(3, 7))
    for z in (z0 + 14, z0 + 29):
        b.box((0, 6.4, z), (52, 5, 2), "frame")
    # a frame around all of it
    for s in (1, -1):
        f = (lambda l: l) if s > 0 else mir
        plate(b, f([(25, -1), (95, 6.4), (133, 60), (133, 92)]), 5, z0 - 1.8, z0 + 1.8, "frame", -s)
    valley(b, k, rng, z0, z1)
    for s in (1, -1):                                                            # the glass
        for (x0, y0), (x1, y1) in zip(ROOF, ROOF[1:]):
            b.face([(s * x0, y0, z0), (s * x0, y0, z1), (s * x1, y1, z1), (s * x1, y1, z0)], "glass")
            b.beam((s * x1, y1, z0), (s * x1, y1, z1), 1.0, 1.3, "frame", (0, 1, 0))
    roof_ribs(b, z0), roof_ribs(b, z0 + CELL / 3, strong=False), roof_ribs(b, z0 + 2 * CELL / 3, strong=False)
    return b


def bow(e):
    """Both ends: the armour runs together in flat planes, and between its halves stands a wall of homes, as high as the roof, with a gate for small craft at its foot."""
    b, rng = Bits(), random.Random(9 + e)
    zz = lambda d: e * d
    def part(line0, line1, thick, d0, d1, stuff, s):
        """A plate between two lines of as many points."""
        rows = []
        for line, d in ((line0, d0), (line1, d1)):
            inner = [(x - math.copysign(thick * 0.8, x), y + thick * 0.6) for x, y in line]
            rows.append([(x, y, zz(d)) for x, y in line + inner[::-1]])
        b.rings(rows, stuff)
    for s in (1, -1):
        f = (lambda l: l) if s > 0 else mir
        part(f([(27, 0), (95, 7)]), f([(27, 34), (66, 39)]), 9, 2, 88, "white", s), part(f([(98, 9), (134, 60)]), f([(69, 42), (90, 70)]), 9, 2, 88, "white", s), part(f([(134, 62), (134, 90)]), f([(91, 72), (91, 88)]), 7, 2, 88, "blue", s)
        b.rings([[(s * x, y, zz(d)) for x, y in ((54, 86), (w, 86), (w, 89.4), (54, 89.4))] for d, w in ((0, 133), (88, 92))], "grey"), b.rings([[(s * x, y, zz(d)) for x, y in ((w, 86), (w + 1.2, 86), (w + 1.2, 91), (w, 91))] for d, w in ((0, 133), (88, 92))], "blue")
        for d in (30, 60):                                                       # two frames go round it
            t = (d - 2) / 86
            l0, l1 = [(25, -2), (95, 5), (136, 60), (136, 92)], [(25, 32), (67, 37), (92, 70), (92, 90)]
            line = [(s * (p[0] * (1 - t) + q[0] * t), p[1] * (1 - t) + q[1] * t) for p, q in zip(l0, l1)]
            plate(b, line, 3, *sorted((zz(d - 1.4), zz(d + 1.4))), "frame", -s)
    b.rings([[(x, y, zz(d)) for x, y in ((-w, y0), (w, y0), (w, 86), (-w, 86))] for d, w, y0 in ((0, 112, 14), (60, 90, 38))], "hull"), b.rings([[(x, y, zz(d)) for x, y in ((-90, 38), (90, 38), (90, 53), (-90, 53))] for d in (58, 66)], "hull"), b.rings([[(x, y, zz(d)) for x, y in ((-w, 79), (w, 79), (w, 87), (-w, 87))] for d, w in ((58, 90), (86, 74))], "hull"), [b.rings([[(s * x, y, zz(d)) for x, y in ((50, 50), (w, 50), (w, 86), (50, 86))] for d, w in ((58, 90), (85, 72))], "hull") for s in (1, -1)], b.rings([[(x, y, zz(d)) for x, y in ((-w, 44), (w, 44), (w, 54), (-w, 54))] for d, w in ((58, 88), (86, 72))], "hull")
    b.rings([[(x, y, zz(d)) for x, y in ((-64, 39), (64, 39), (72, 52.5), (-72, 52.5))] for d in (80, 91)], "white"), b.box((0, 44, zz(91.4)), (40, 6, 0.8), "dark"), b.lights((-16, 44, zz(92)), (16, 44, zz(92)), 8, (4, 1.2, 0.6), "lamp amber")
    for x in (-34, 0, 34):                                                       # the gate
        b.box((x, 66, zz(66)), (27, 22, 1), "ice dim"), b.box((x, 55.4, zz(76)), (27, 0.8, 22), "deck")
        for t in (1, -1):
            b.box((x + t * 13.6, 66, zz(76)), (0.8, 22, 22), "grey")
        if x:
            b.box((x, 60, zz(77)), (7, 4, 15), "white", 1.2), b.box((x, 61.4, zz(84.8)), (4.6, 1.2, 0.5), "pane")
        for t in (1, -1):
            b.box((x + t * 15.2, 66, zz(86)), (3.4, 27, 4), "white")
        b.box((x, 79, zz(86)), (30, 3.4, 4), "white"), b.box((x, 53.6, zz(88)), (30, 2.4, 8), "white"), b.lights((x - 10, 76.6, zz(87)), (x + 10, 76.6, zz(87)), 5, (1.6, 0.6, 0.8), "lamp")
    # its face: one great window, as high as the valley, through which one sees the gardens from afar; homes at both sides of it; below the town's number
    for s in (1, -1):
        wall = [(s * 60, 92), (s * 106, 92), (s * 106, 146), (s * 80, 168), (s * 60, 175)]
        b.rings([[(x, y, zz(d)) for x, y in wall] for d in (-2, 20)], "hull")
        for x, l, n in ((72, 18, 20), (94, 18, 16)):
            decks(b, (s * x - e * l / 2, 95, zz(23.4)), (e, 0, 0), (0, 1, 0), (0, 0, e), l, n, rng, lit=0.8)
        for x, high in ((60, 88), (83, 78), (105, 58)):
            b.box((s * x, 92 + high / 2, zz(21.5)), (5 if x > 60 else 8, high, 7 if x > 60 else 12), "white")
    b.box((0, 105, zz(9)), (118, 26, 22), "hull"), b.box((0, 105, zz(20.5)), (116, 24, 2), "blue")
    b.box((0, 118.4, zz(18)), (120, 3, 16), "white"), b.box((0, 120.2, zz(25)), (112, 0.6, 0.6), "line")
    window = [(-57, 120), (57, 120), (57, 176), (44, 181), (0, 185), (-44, 181), (-57, 176)]
    b.face([(x, y, zz(15)) for x, y in window], "glass")
    for x in np.arange(-38, 39, 19):
        b.beam((x, 119, zz(16)), (x, 183 if abs(x) < 30 else 180.5, zz(16)), 2.2, 4.5, "white", (0, 0, 1))
    for y in (135, 150, 165):
        b.beam((-57, y, zz(16)), (57, y, zz(16)), 1.0, 2.4, "frame", (0, 1, 0))
    for x in np.arange(-47.5, 48, 9.5):
        b.beam((x, 119, zz(15.6)), (x, 180, zz(15.6)), 0.7, 1.4, "frame", (0, 0, 1))
    full = [(x, y) for x, y in ROOF] + [(-x, y) for x, y in ROOF[-2::-1]]
    for p, q in zip(full, full[1:]):
        b.rings([[(p[0], p[1] + 2, zz(d)), (q[0], q[1] + 2, zz(d)), (q[0] * 0.95, q[1] - 5, zz(d)), (p[0] * 0.95, p[1] - 5, zz(d))] for d in (-1, 27)], "white")
    for s in (1, -1):
        b.box((s * 92, 91, zz(13)), (64, 4, 27), "white")
    # before it a terrace with trees, and pads
    b.box((0, 89.9, zz(52)), (182, 0.8, 58), "deck")
    for x in (-62, 62):
        b.turned([(0.1, 0.7), (18, 0.7), (20, 0)], 32, "deck", (x, 90.2, zz(54)), (0, 1, 0)), b.turned([(15.5, 0.9), (16.6, 0.9)], 32, "lamp blue", (x, 90.2, zz(54)), (0, 1, 0))
    for x, d, many in ((-24, 42, 6), (4, 60, 5), (26, 44, 6)):
        grove(b, (x, 90.2, zz(d)), 9, 9, rng, many, (3, 9))
    b.box((0, 90.4, zz(50)), (78, 0.5, 42), "grass")
    b.lights((-88, 91.4, zz(80)), (88, 91.4, zz(80)), 22, (0.6, 0.4, 0.6), "lantern")
    for s in (1, -1):
        plate(b, [(25 * s, -1), (95 * s, 6.4), (133 * s, 60), (133 * s, 92)], 5, *sorted((zz(-1.8), zz(1.8))), "frame", -s)
    return b


import parts
CLOSE_BY = FINE
town = [bay(TURN + 60 * i, R) for i in range(6)]
for k in range(CELLS):
    places = [m @ Matrix.Translation((0, 0, FIRST + CELL * k)) for m in town]
    parts.FINE = FINE = CLOSE_BY and k in (1, 2, 3)
    if k < 4:
        kinds = globals().setdefault("KIND", {})
        kinds[k] = copies(cell([0, 1, 2, 3][k], 30 + k), places)
        ship += kinds[k]
    else:
        for m in places:
            t = bpy.data.objects.new("k", KIND[(k * 3 + k // 4) % 4][0].data)
            t.matrix_world = m
            bpy.context.scene.collection.objects.link(t)
            ship.append(t)
parts.FINE = FINE = False
for e, z in ((-1, FIRST), (1, LAST)):
    ship += copies(bow(e), [m @ Matrix.Translation((0, 0, z)) for m in town])
for i, m in enumerate(town):
    for k in range(0, CELLS, 2):
        glow((0, 170, FIRST + CELL * (k + 1)), 7.5e5, (1.0, 0.91, 0.72), 8, m)
    for s in (1, -1):
        for z in (FIRST - 100, LAST + 100):
            q = math.copysign(1, z - MID)
            pool((s * 60, 60, z + q * 34), (s * 60, 40, z - q * 26), 0.5, m=m)
        for k in range(1, CELLS, 2):
            z = FIRST + CELL * (k + 0.5)
            pool((s * 150, 72, z), (s * 122, 44, z), 0.42, m=m)

# ------------------------------------------------------------ the towers: one foot, and a fork
def arm(b, r0, r1, sect, stuff="hull", grow=0.0, steps=1):
    rows = []
    for i in range(steps + 1):
        r = r0 + (r1 - r0) * i / steps
        x, z, m = sect(r)
        rows.append([(p, R - r, m + q) for p, q in oct_(x + grow, z + grow, max(3, min(x, z) * 0.34))])
    b.rings(rows, stuff)


for i, m in enumerate(town):
    for e, z in ((-1, FIRST), (1, LAST)):
        rest.append(words(str(i + 1), 17, m @ Matrix.Translation((0, 96.5, z + e * 21.7)) @ on_wall((0, 0, 0), (e, 0, 0), (0, 1, 0)), "white", 0.4))
FOOT = [(236, 70, 104, MID), (300, 52, 82, MID), (380, 42, 74, MID), (440, 39, 82, MID)]
def foot(r):
    return [np.interp(r, [q[0] for q in FOOT], [q[i] for q in FOOT]) for i in (1, 2, 3)]


def fork(s):
    def at(r):
        t = np.clip((r - 440) / 380, 0, 1)
        f = np.clip((r - 690) / 112, 0, 1) ** 2                                  # soft into the roof, as they come softly out of the fork
        return 35 - 9 * t + 17 * f, 38 - 9 * t + 26 * f, MID + s * (43 + 137 * (t * 0.85 + 0.15 * t * t))
    return at


def tower():
    b, rng = Bits(), random.Random(4)
    def shaft(sect, r0, r1, n, band=None):
        L = (r1 - r0) / n
        for i in range(n):
            a, e = r0 + L * i, r0 + L * (i + 1)
            arm(b, a, e, sect, "hull", -6)
            x0, z0, m0 = sect(a + 3)
            x1, z1, m1 = sect(e - 3)
            for sx in (1, -1):
                for sz in (1, -1):
                    ring = lambda x, z, m, r: [(p, R - r, m + w) for p, w in ((sx * 7, sz * z), (sx * (x - 0.34 * min(x, z)), sz * z), (sx * x, sz * (z - 0.34 * min(x, z))), (sx * x, sz * z * 0.36), (sx * (x - 5), sz * z * 0.36), (sx * (x - 5), sz * (z - 0.34 * min(x, z) - 2)), (sx * (x - 0.34 * min(x, z) - 2), sz * (z - 5)), (sx * 7, sz * (z - 5)))]
                    b.rings([ring(x0, z0, m0, a + 3), ring(x1, z1, m1, e - 3)], "blue" if band is not None and i == band else "white")
                p = lambda f, r: V((sx * (sect(r)[0] - 5), R - r, sect(r)[2] + f * sect(r)[1]))
                b.beam(p(-0.3, a + 3), p(0.3, e - 3), 2.2, 2.2, "frame", (1, 0, 0)), b.beam(p(0.3, a + 3), p(-0.3, e - 3), 2.2, 2.2, "frame", (1, 0, 0))
                b.tube(p(-0.1, a), p(-0.1, e), 1.6, "pipe", 8, caps=False), b.tube(p(0.1, a), p(0.1, e), 1.0, "amber", 8, caps=False)
            for sz in (1, -1):
                r = a + 7
                while r < e - 5:
                    x, z, m = sect(r)
                    b.box((0, R - r, m + sz * (z - 4.4)), (12.5, 2.5, 0.6), "warm" if rng.random() < 0.8 else "dim")
                    r += 4.2
            x, z, m = sect(e)
            arm(b, e - 2.6, e + 2.6, lambda r, x=x, z=z, m=m: (x, z, m), "grey", 4)
            for sz in (1, -1):
                if i in (0, n - 2):
                    b.box((0, R - e, m + sz * (z + 4.6)), (4, 2.0, 1.4), "lamp")
    shaft(foot, 250, 440, 3)
    arm(b, 424, 462, lambda r: (43, 88, MID), "white", 0), arm(b, 438, 448, lambda r: (43, 88, MID), "blue", 2)
    for s in (1, -1):
        shaft(fork(s), 452, 796, 5, 3)
        x, z, m = fork(s)(800)
        arm(b, 794, 812, lambda r, x=x, z=z, m=m: (x + 3, z + 3, m), "white"), arm(b, 806, 811, lambda r, x=x, z=z, m=m: (x + 5, z + 5, m), "blue")
        x, z = 24, 27
        arm(b, 808, 872, lambda r, x=x, z=z, m=m: (x + 12 * np.clip((r - 850) / 22, 0, 1) ** 2, z + 12 * np.clip((r - 850) / 22, 0, 1) ** 2, m), "grey", 0, 6)     # on through the roof and down to the ground
        for y in np.arange(R - 868, R - 822, 4):
            for t in (1, -1):
                b.box((t * (x - 2.6), y, m), (0.5, 1.8, 30), "warm"), b.box((0, y, m + t * (z - 2.6)), (26, 1.8, 0.5), "warm")
    for r in (560, 655, 745):                                                    # struts between the arms, and a walk with windows along the widest
        z0, z1 = fork(-1)(r)[2] + 24, fork(1)(r)[2] - 24
        b.box((0, R - r, MID), (13 if r == 655 else 7, 13 if r == 655 else 7, z1 - z0), "white" if r == 655 else "frame")
        if r == 655:
            for t in (1, -1):
                for z in np.arange(z0 + 8, z1 - 6, 5):
                    b.box((t * 6.7, R - r, z), (0.4, 2.6, 3.4), "warm")
    for s in (1, -1):
        b.beam((0, R - 655, MID), (0, R - 745, fork(s)(745)[2] - s * 24), 4, 4, "frame", (1, 0, 0)), b.beam((0, R - 655, MID), (0, R - 560, fork(s)(560)[2] - s * 24), 4, 4, "frame", (1, 0, 0))
    return b


rest += copies(tower(), town)
for m in town:
    for s in (1, -1):
        for r in (486, 693):
            x, z, c = fork(s)(r)
            pool((0, R - r, c + s * (z + 15)), (0, R - r - 28, c + s * z), 1.0, m=m)
            for t in (1, -1):
                pool((t * (x + 14), R - r, c), (t * x, R - r - 28, c - s * 6), 0.7, m=m)
        for r in (313, 377):
            x, z, c = foot(r)
            pool((0, R - r, c + s * (z + 15)), (0, R - r - 28, c + s * z), 1.0, m=m)
# ---- two lines for trains from town to town, and the thin rails on their posts
N = 90
w = lambda y: (R - y) * math.tan(math.pi / N)
LINES = (MID - 176, MID + 176)
b = Bits()
b.sweep([(50 + 7.5 * math.cos(q), 7.5 * math.sin(q)) for q in np.linspace(0, 2 * math.pi, 15)[:-1]], R, N, "white")
for s in (1, -1):
    for x in np.arange(-30, 31, 4):
        b.box((x, 50.5, s * 7.5), (2.8, 1.8, 0.5), "warm")
    for y in (37, 63):
        b.beam((-w(y), y, s * 13), (w(y), y, s * 13), 1.8, 1.8, "frame", (0, 1, 0))
    b.beam((-w(37), 37, s * 13), (w(63), 63, s * 13), 1.1, 1.1, "frame", (0, 0, 1)), b.beam((-w(63), 63, s * 13), (w(63), 63, -s * 13), 1.1, 1.1, "frame", (0, 1, 0))
for z in LINES:
    rest += around(b, N, R, z, TURN, only=lambda i: 2 <= i % 15 <= 13)
b = Bits()
b.rings([[(x, y, z) for y, z in ((35, -15), (35, 15), (65, 15), (65, -15))] for x in (-1, 1)], "frame", caps=False), b.box((0, 67, 0), (1.4, 1, 1.4), "lantern")
for z in LINES:
    rest += around(b, N, R, z, TURN + 2, only=lambda i: 2 <= i % 15 <= 12)
for z in LINES:
    rest += ring_rail(1016, z, 72, TURN)
    b = Bits()
    b.beam((0, 30, 0), (0, -25, 0), 1.3, 1.6, "rail", (0, 0, 1))
    rest += around(b, 36, R, z, TURN + 5, only=lambda i: i % 6 in (1, 2, 3, 4))

# ------------------------------------------------------------ the hub: what turns is a collar with six feet; the harbour stands still, and stands out before it in steps
HR = 250.0
def collar():
    b, rng, n = Bits(), random.Random(6), 18
    wd = lambda y: (HR - y) * math.tan(math.pi / n)
    z0, z1 = MID - 118, MID + 118
    b.sweep([(18, z0 + 8), (18, z1 - 8), (62, z1 - 8), (62, z0 + 8)], HR, n, "hull")
    sl = lambda a, e, t=9, stuff="white", u0=-0.985, u1=0.985: slab(b, [(9, a), (9, e)], t, stuff, HR, n, -1, u0, u1)
    sl(z0 + 22, MID - 46), sl(MID + 46, z1 - 22)
    for s, z in ((1, MID - 46), (-1, MID + 46)):                                  # a street with homes around its middle
        decks(b, (-0.92 * wd(8) * s, 2, z), (s, 0, 0), (0, 1, 0), (0, 0, s), 1.84 * wd(8), 4, rng, lit=0.85)
    for z, r, stuff in ((MID - 22, 4, "pipe"), (MID - 9, 2.2, "amber"), (MID + 7, 5, "pipe"), (MID + 23, 3, "bare")):
        b.tube((-wd(18), 18 - r, z), (wd(18), 18 - r, z), r, stuff, 8, caps=False)
    for u in (-1, 0, 1):
        b.box((u * (wd(12) - 2), 10, MID), (4, 15, 92), "frame")
    for s in (1, -1):
        zz = z0 if s > 0 else z1
        b.sweep([(2, zz + s * 20), (16, zz), (44, zz), (44, zz + s * 8), (18, zz + s * 9), (9, zz + s * 20)], HR, n, "blue", -0.985, 0.985)
    border(b, [(0, z0 + 22), (0, MID - 46)], HR, n, 3, 1.6, "frame", -1), border(b, [(0, MID + 46), (0, z1 - 22)], HR, n, 3, 1.6, "frame", -1)
    return b


ship += around(collar(), 18, HR, turn=TURN)
b = Bits()
Z0, Z1 = MID - 118, MID + 118
for z, s in ((Z0, -1), (Z1, 1)):                                                 # the gap between what turns and what stands: light all the way round
    b.turned([(206, z), (176, z), (176, z - s * 30)], 72, "dark"), b.turned([(192, z + s * 0.6), (184, z + s * 0.6)], 72, "ice"), b.turned([(200, z + s * 0.6), (197, z + s * 0.6)], 72, "ice dim")
# the harbour's face in four steps, each with its lamps
b.turned([(174, -150), (174, -128)], 72, "blue"), b.turned([(174, -128), (196, -128)], 72, "white"), b.turned([(196, -128), (196, -104)], 72, "hull"), b.turned([(196, -104), (220, -104)], 72, "white"), b.turned([(220, -104), (220, -78)], 72, "hull"), b.turned([(220, -78), (240, -78)], 72, "blue")
b.turned([(240, -78), (246, -70), (246, -44), (232, -30), (176, -26)], 72, ("white", "white", "grey", "hull"))
for r, z in ((196.6, -128), (220.6, -104)):
    b.turned([(r, z + 1.0), (r, z + 2.2)], 72, "line")
ship.append(b.thing())
def step_bay(k):
    b, rng, n = Bits(), random.Random(80 + k), 24
    for r0, r1, z in ((177, 196, -129.2), (199, 220, -105.2)):                    # offices, seen from ahead: two warm rings around the way in
        ww = r0 * math.tan(math.pi / n)
        n_ = int((r1 - r0) / 3.6)
        decks(b, (0.94 * ww, HR - r1 + 1.5, z), (-1, 0, 0), (0, 1, 0), (0, 0, -1), 1.88 * ww, n_, rng, 3.6, 0.5, (0.9, 0.75)[r0 > 180])
    for r0, r1, z in ((220, 240, -78),):
        b.box(((r0 + r1) / 2 * math.tan(math.pi / n), HR - (r0 + r1) / 2, z - 0.3), (0.8, r1 - r0 - 3, 0.8), "dark")
    return b


for k in range(3):
    rest += copies(step_bay(k), [bay(TURN + 7.5 + 15 * i, HR) for i in range(24) if i % 3 == k])
for i in range(72):                                                              # a wash over each step from the wall behind it, strong beside the fins, nearly none between them
    a = 5.0 * i + 2.5
    off = abs((a + 30) % 60 - 30)
    near_ = math.exp(-(off / 11.0) ** 2)
    for r, z, low_ in ((196, -104, 0.10), (220, -78, 0.05)):
        pool((0, HR - r - 2.5, z - 15), (0, HR - r - 13, z), low_ + 1.9 * near_, (1.0, 0.76, 0.50), 120, bay(TURN + a, HR))
b = Bits()
b.box((0, HR - 178, -151), (1.5, 1.5, 1.0), "ice")
rest += around(b, 72, HR, turn=TURN + 2.5)
b = Bits()                                                                       # six fins that hold the steps together
line = [(HR - 166, -156), (HR - 178, -160), (HR - 200, -136), (HR - 224, -112), (HR - 244, -86), (HR - 254, -66), (HR - 254, -44), (HR - 240, -40), (HR - 166, -120)]
b.rings([[(x, y, z) for y, z in line] for x in (-7, 7)], "white")
for (y0, q0), (y1, q1) in zip(line[1:5], line[2:6]):
    b.beam((0, y0 - 0.6, q0 - 0.6), (0, y1 - 0.6, q1 - 0.6), 1.6, 1.0, "ice", (0, 0, 1))
rest += around(b, 6, HR, turn=TURN)
rest += mouth(-150.0, calm=True)
glow((0, 0, -330), 1.8e6, (0.62, 0.82, 1.0), 60), glow((0, 0, -205), 8e5, (0.62, 0.82, 1.0), 30), glow((0, 0, -120), 7e5, (0.70, 0.86, 1.0), 20)
def what(i, k):
    return "plain" if (i + k) % 3 == 0 else {0: "plain", 1: "windows", 2: "trench", 3: "lid"}[(i * 5 + k * 3 + i // 5) % 4]


t = drum(Z1 + 8, 3, what)
ship.append(t[0])
rest += t[1:]
b = Bits()
b.turned([(150, Z1), (158, Z1 + 2), (158, Z1 + 8)], 48, "hull")
zb = Z1 + 8 + 3 * STEP
b.turned([(160, zb), (176, zb + 8), (176, zb + 30), (150, zb + 52), (92, zb + 58), (92, zb + 76)], 48, ("white", "white", "grey", "hull", "dark"))
for k in range(24):
    a = math.radians(15 * k)
    o = V((math.cos(a), math.sin(a), 0))
    b.box(o * 177 + V((0, 0, zb + 19)), (2, 5, 2), "warm", axes=(o, V((0, 0, 1)).cross(o), V((0, 0, 1))))
waist(b, zb + 58, 76, 60)
ship.append(b.thing())
more, z = quays(zb + 112, tanks="round")
rest += more
b = Bits()
b.turned([(60, z - 8), (112, z - 4), (120, z + 8), (120, z + 40), (104, z + 52), (66, z + 62)], 48, ("dark", "white", "white", "grey", "hull"))
for k in range(36):
    a = 2 * math.pi * k / 36
    o = V((math.cos(a), math.sin(a), 0))
    for q in range(4):
        b.box(o * 120.4 + V((0, 0, z + 12 + 7 * q)), (0.8, 12, 1.8), "warm" if (k * 5 + q * 3) % 7 < 4 else "off", axes=(o, V((0, 0, 1)).cross(o), V((0, 0, 1))))
waist(b, z + 60, 42, 330)
ship.append(b.thing())
rest += sails(z + 84, 84, 470, 4, 45)
rest += power(z + 440)
to = lambda p, q: facing(p, V(q) - V(p))
SHIPS = [seen_at(*FAR, (560, 640), 2050), seen_at(*FAR, (420, 470), 2150)]
rest += place_fighter(SHIPS[0], V((-60, 0, -150)) - SHIPS[0]) + place_fighter(SHIPS[0] + V((-60, 20, -50)), V((-60, 0, -150)) - SHIPS[0]) + place_fighter((-420, 300, -430), (0.6, -0.1, 0.8)) + place_fighter((60, 20, -420), (-0.1, 0, 1))
rest.append(freighter_at(to(SHIPS[1], (-60, 0, -150))))
LOW = bay(180, R)                                                               # the lowest town: there its people stand upright for us
low = lambda x, y, z: tuple(LOW @ V((x, y, z)))
CLOSE = (low(-330, 290, FIRST - 330), low(-10, 110, FIRST + 110))
NEAR = (low(-182, 138, FIRST + 112), low(-88, 117, FIRST + 205))
rest += place_fighter(low(-190, 190, FIRST - 30), LOW.to_3x3() @ V((0.25, 0.05, 0.95))) + place_fighter(low(-152, 108, FIRST + 196), LOW.to_3x3() @ V((0.06, 0.03, 0.99)))
shows("gardens", "Kestrel, the gardens", "Each town is a valley of 530 m under one glass roof. Its tower divides in two, and carries it at both ends.", ship, rest, {
    "far": dict(eye=FAR[0], fov=FAR[1], shift=FAR[2], side=True, notes=[(SHIPS[0], "a fighter, 26 m"), (SHIPS[1], "a freighter, 157 m")]),
    "side": dict(eye=((-3650, 420, 760), (0, 60, 650)), fov=46, sun=(-50, 38), idea="From the side: the towns lie along the axis like ships; behind the harbour quays and tanks, radiators and the reactor."),
    "behind": dict(eye=((-1900, 1000, 3000), (40, -20, 480)), fov=54, sun=(44, 34)),
    "mouth": dict(eye=((-380, 190, -860), (10, -20, -120)), fov=62, sun=(-40, 40)),
    "close": dict(eye=CLOSE, fov=60, sun=(-30, 30), measures="from 400 m", idea="The end of a town: a window as high as the valley, homes at both sides, pads and a dock for boats below.", notes=[(low(-190, 190, FIRST - 30), "a fighter, 26 m")]),
    "near": dict(eye=NEAR, within=(NEAR[1], 480), fov=64, sun=(-12, 54), measures="from 60 m", idea="Beside the glass, with the valley behind it.", notes=[(low(-152, 114, FIRST + 206), "a fighter, 26 m")])}, "2,030 m across, 1,980 m long")
