"""Kestrel, the star: six towers like blades. Their feet run on over the hub and into a well around the harbour's mouth, out of which its light falls.

  LOOK=far bash out/draw/run.sh docs/superpowers/research/stations/drawn/kestrel2/star.py          far, side, close, near, behind, mouth
  SEEN="far;side" bash out/draw/draft.sh ...                                                         small and quick"""
import os, sys
sys.path[:0] = [os.path.dirname(os.path.abspath(__file__))]
from parts import *

LOOK = os.environ.get("SEEN") or os.environ.get("LOOK") or "far"
ship, rest = [], []
N, R, TURN = 72, 1010.0, 0.0                    # bays of 5 degrees; the outer hull of the towns
T = math.tan(math.pi / N)
wide = lambda y: (R - y) * T
WIDE = [158, 136, 112, 84]                      # half of what the walls of each storey group are apart
LEVELS = [(72, 10), (111.5, 8), (143.5, 8)]     # where each begins, and how many decks it has
TOPS = [108.0, 140.3, 172.3]
MANY = [2, 2, 1]                                # bays at each side of the middle one


def dress(b, k, s, rng):
    """Few things of middle size on the armour, each in a field with a border: a hatch for goods, a row of round ports, slats, a line of handles beside a seam."""
    d, out = V((0, 26, s * 24)).normalized(), V((0, -24, s * 26)).normalized()   # the slanted course: up along it, and out of it
    c = V((0, 17, s * 134)) + out * 7
    at = lambda x, q, h=0.0: c + V((x, 0, 0)) + d * q + out * h
    ax = (V((1, 0, 0)), out, d)
    b.box(at(0, -11.5), (1.86 * wide(17), 0.7, 0.9), "dark", axes=ax), b.box(at(0, 11.0), (1.86 * wide(17), 0.7, 0.9), "dark", axes=ax)
    if k % 2 == 0:
        for x in (-24, 24):
            b.box(at(x, 0), (22, 0.8, 17), "dark", axes=ax), b.box(at(x, 0, 0.2), (20.4, 0.9, 15.4), "grey", axes=ax)
            for q in (-5, 0, 5):
                b.box(at(x, q, 0.8), (19, 0.6, 0.8), "frame", axes=ax)
            b.box(at(x, 9.6, 1.0), (14, 1.2, 0.8), "lamp amber", axes=ax) if x > 0 else None
        for x in np.arange(-7, 8, 7):
            b.turned([(2.3, -0.2), (2.3, 0.9), (1.7, 1.0), (1.6, 0.3), (0.1, 0.3)], 16, ("frame", "frame", "dark", "cool"), tuple(at(x, 0)), tuple(out))
    else:
        for x in np.arange(-wide(17) + 9, wide(17) - 6, 6.4):
            b.box(at(x, 0), (4.4, 0.9, 13), "dark", axes=ax)
            for q in np.arange(-5.4, 5.5, 1.8):
                b.box(at(x, q, 0.5), (4.0, 0.9, 0.7), "grey", axes=ax)
    for x in (-0.9, 0.9):
        for q in np.arange(-9, 10, 2.2):
            b.box(at(x * wide(17), q, 0.4), (0.9, 0.5, 0.35), "rail", axes=ax)
    for x in np.arange(-0.84, 0.85, 0.12):                                       # below the street: lids in the side wall
        b.box((x * wide(45), 44.5, s * 157.0), (3.6, 9, 0.6), "dark" if round(x * 25) % 3 else "frame")
    b.box((0, 54.6, s * 157.1), (1.9 * wide(54), 0.8, 0.8), "dark")


def town(k, seed):
    """Bay k of five, -2 to 2; the next one lies at its -x."""
    b, rng = Bits(), random.Random(seed)
    b.sweep([(0, -118), (0, 118), (30, 146), (56, 150), (56.5, 136), (70, 136), (70, -136), (56.5, -136), (56, -150), (30, -146)], R, N, "hull")
    for s in (1, -1):
        # ---- outside: armour in three courses with dark grooves between them, and a frame where two bays meet
        plate = lambda line, t=9, stuff="white", u0=-0.97, u1=0.97: slab(b, line, t, stuff, R, N, -s, u0, u1)
        plate([(0, s * 27), (0, s * 68)])
        if abs(k) == 1:                                                          # a cut: louvres with light behind them, in a field with a border
            plate([(0, s * 74), (0, s * 114)], 9, "white", -0.97, -0.55), plate([(0, s * 74), (0, s * 114)], 9, "white", 0.55, 0.97), plate([(0, s * 74), (0, s * 80)], 9, "white", -0.55, 0.55), plate([(0, s * 108), (0, s * 114)], 9, "white", -0.55, 0.55)
            b.box((0, -1, s * 94), (1.1 * wide(0), 0.6, 28), "dim")
            for z in np.arange(81.5, 108, 3.1):
                b.box((0, -5, s * z), (1.1 * wide(0), 5, 1.3), "frame")
        else:
            plate([(0, s * 74), (0, s * 114)], 9, "blue" if k == 0 else "white")
        plate([(5, s * 122), (29, s * 145)], 7), plate([(36, s * 150), (53, s * 151)], 6, "grey")
        border(b, [(-9, s * 25), (-9, s * 117), (28, s * 153), (58, s * 156)], R, N, 5, 2.2, "frame", -s)
        for z in (47, 94):
            if k % 2 == 0 and z == 47:
                b.box((-wide(0) * 0.62, -9.4, s * z), (9, 0.8, 7), "dark")
        dress(b, k, s, rng)
        b.box((0, -9.6, s * 71), (1.8 * wide(0), 1.0, 2.0), "dark")
        b.lights((-wide(0) * 0.66, -2.2, s * 71), (wide(0) * 0.66, -2.2, s * 71), 29, (3.0, 1.0, 1.6), "lamp amber")
        # ---- the street: the whole side open between two floors, bright, with columns, trees and people
        b.box((0, 57.2, s * 148), (2 * wide(57), 0.8, 20), "stone"), b.box((0, 63.5, s * 137.6), (2 * wide(63), 12, 0.6), "off")
        x = -wide(60) + 1
        while x < wide(60) - 4:
            w = rng.choice((5, 7, 7, 10))
            b.box((min(x + w / 2, wide(60) - 1), 61.4, s * 138.2), (min(w - 1.2, 9), 5.6, 0.5), rng.choice(("street", "street", "warm", "cool", "dim")))
            x += w
        for u in (-0.75, -0.25, 0.25, 0.75):
            b.box((u * wide(60), 63, s * 155), (1.6, 12, 2.4), "frame")
        b.box((0, 68.0, s * 149), (2 * wide(68), 0.5, 1.0), "street")
        if FINE:
            railing(b, (-wide(58), 57.6, s * 157.4), (wide(58), 57.6, s * 157.4))
            for _ in range(26):
                person(b, (rng.uniform(-1, 1) * wide(60), 57.6, s * rng.uniform(142, 156)))
            for u in (-0.55, 0.15, 0.7):
                grove(b, (u * wide(58), 57.6, s * 153), 3.5, 1.2, rng, 2, (3, 5.5))
            for u in np.arange(-0.88, 0.9, 0.22):
                door(b, (u * wide(60), 57.6, s * 138.5), (0, 0, s))
            for x0 in (-0.5, 0.5):
                door(b, (x0 * wide(73), 72.6, s * 136.4), (0, 0, s)) if k else None
                for _ in range(5):
                    person(b, (rng.uniform(-1, 1) * wide(73), 72.2, s * rng.uniform(140, 148)))
        # ---- the floor above it, with the one line of blue that runs round the town
        b.box((0, 70.6, s * 148), (2 * wide(70), 3.2, 27), "grey"), b.box((0, 72.4, s * 152), (2 * wide(72), 0.5, 3.5), "grass"), [grove(b, (u * wide(72), 72.4, s * 152), 6, 1.6, rng, 3, (2.4, rng.uniform(4, 6.5))) for u in (-0.6, 0.35) if k], b.lights((-wide(72) + 7, 73.6, s * 158.5), (wide(72) - 7, 73.6, s * 158.5), 18, (0.45, 0.35, 0.45), "lantern"), (railing(b, (-wide(72), 72.3, s * 160.6), (wide(72), 72.3, s * 160.6)) if FINE else None), slab(b, [(68.4, s * 162), (73.4, s * 162)], 1.4, "blue", R, N, -s)
    b.sweep([(70, -150), (70, 150), (72, 150), (72, -150)], R, N, "deck")
    # ---- the trench between the two halves of the armour
    for z, r, stuff in ((-17, 2.6, "pipe"), (-11, 1.5, "amber"), (11, 2.0, "bare"), (17, 3.0, "pipe")):
        b.tube((-wide(0), -r, z), (wide(0), -r, z), r, stuff, 8, caps=False)
    b.box((0, -1.4, 0), (2 * wide(0), 2.4, 9), "dark"), b.box((0, -2.8, 0), (2 * wide(0), 0.6, 1.4), "line")
    for u in (-1, -0.5, 0, 0.5, 1):
        b.box((u * (wide(0) - 1.2), -3, 0), (2.4, 5, 52), "frame")
    small(b, -wide(0) + 4, wide(0) - 4, 5, 15, 0, rng, 6, (-6, -3), long_=(3, 8)), small(b, -wide(0) + 4, wide(0) - 4, -15, -5, 0, rng, 6, (-6, -3), long_=(3, 8))
    # ---- three groups of decks, each farther back than the one below
    for j, (y0, n) in enumerate(LEVELS):
        if abs(k) > MANY[j]:
            continue
        y1, w, zw = TOPS[j], wide(TOPS[j]), WIDE[j + 1]
        b.sweep([(y0, -zw + 3), (y0, zw - 3), (y1, zw - 3), (y1, -zw + 3)], R, N, "off")
        for s in (1, -1):
            fields = ((-0.94, -0.06), (0.06, 0.94)) if k else ()
            for i, (u0, u1) in enumerate(fields):
                x0, x1 = u0 * w, u1 * w
                lit = (0.62, 0.48, 0.34)[j] * (1.25 if (k + i) % 2 else 0.7)
                decks(b, (x0 if s > 0 else x1, y0, s * zw), (s, 0, 0), (0, 1, 0), (0, 0, s), x1 - x0, n, rng, lit=lit, mullion=3)
            for u in (-1, 0, 1):                                                 # pillars between the fields
                b.box((u * (w - 1), (y0 + y1) / 2, s * (zw - 0.5)), (4.4 if u else 5, y1 - y0, 6), "white")
            # the floor above, whose edge throws a shadow, with a garden behind a rail
            b.box((0, y1 + 1.3, s * (zw - 8)), (2 * wide(y1), 2.6, 30), "white"), b.box((0, y1 + 0.2, s * (zw + 4.6)), (1.9 * wide(y1), 0.4, 0.8), "line")
            inner = WIDE[j + 2] if j < 2 and k and abs(k) <= MANY[j + 1] else None
            if inner is None:
                if k:
                    b.lights((-w + 6, y1 + 3.0, s * (zw + 5)), (w - 6, y1 + 3.0, s * (zw + 5)), 18, (0.5, 0.4, 0.5), "lantern")
                continue
            top, mid = y1 + 2.6, (zw + inner) / 2
            b.box((0, top + 0.2, s * (mid + 1)), (2 * wide(top), 0.4, zw - inner - 4), "stone"), b.box((0, top + 0.5, s * (zw - 6)), (2 * wide(top), 0.6, 9), "grass")
            line = [(top, s * (zw + 5)), (top + 9, s * (zw + 3)), (top + 15, s * (zw - 6)), (top + 16, s * (inner + 3))]
            b.sweep(line, R, N, "glass", closed=False)
            for u in (-1, -0.5, 0, 0.5):
                for p, q in zip(line, line[1:]):
                    b.beam((u * wide(p[0]), *p), (u * wide(q[0]), *q), 0.9, 1.1, "frame", (1, 0, 0))
            for p in line[1:3]:
                b.beam((-wide(p[0]), *p), (wide(p[0]), *p), 0.7, 0.9, "frame", (0, 1, 0))
            b.lights((-w + 7, top + 3.6, s * (inner + 7)), (w - 7, top + 3.6, s * (inner + 7)), 16, (0.5, 0.4, 0.5), "lantern")
            for u in (-0.70, -0.12, 0.52):
                if rng.random() < 0.85:
                    grove(b, ((u + rng.uniform(-0.1, 0.1)) * w, top + 0.6, s * (zw - 6)), rng.uniform(5, 9), 3.6, rng, rng.randint(3, 6), (2.5, rng.uniform(6, 10)))
            if FINE:
                for _ in range(9):
                    person(b, (rng.uniform(-1, 1) * w, top + 0.4, s * rng.uniform(inner + 5, zw - 12)))
        b.sweep([(y1, -zw + 10), (y1, zw - 10), (y1 + 2, zw - 10), (y1 + 2, -zw + 10)], R, N, "deck")
    if abs(k) == 1:                                                              # pads for small craft beside the tower's head
        y = TOPS[2] + 2.0
        for z in (-52, 0, 52):
            b.turned([(0.1, 0.6), (19, 0.6), (21, 0)], 32, "deck", (0, y, z), (0, 1, 0)), b.turned([(16.5, 0.8), (17.6, 0.8)], 32, "lamp blue", (0, y, z), (0, 1, 0))
        for z in (-26, 26):
            b.box((0.45 * wide(y), y + 3, z), (10, 6, 9), "white", 0.8), b.box((0.45 * wide(y) - 5.2, y + 3.6, z), (0.4, 2.2, 7), "warm")
        small(b, -wide(y) + 2, -0.35 * wide(y), -70, 70, y, rng, 9, (2, 5), ("grey", "frame", "white"), (3, 9))
    return b


def prow(e):
    """What closes a town at its end: a slanted wall out of armour, in it the gate through which the trains come, and above it a wall of windows. e: 1 for the end at +x of bay -2."""
    b, rng = Bits(), random.Random(77 + e)
    x0 = e * wide(0)
    out = lambda x, pts: [(x0 + e * x, y, z) for y, z in pts]
    full = [(-9, -118), (-9, 118), (28, 153), (70, 158), (70, -158), (28, -153)]
    less = [(8, -96), (8, 96), (30, 122), (62, 128), (62, -128), (30, -122)]
    b.rings([out(-2, full), out(5, full), out(30, less), out(26, less)], lambda i: "white" if i != 3 else "grey")
    b.rings([out(28, [(10, -93), (10, 93), (31, 118), (60, 124), (60, -124), (31, -118)]), out(31, [(10, -93), (10, 93), (31, 118), (60, 124), (60, -124), (31, -118)])], "hull")
    for z in (-15, 15):
        b.tube((x0 + e * 24, 44, z), (x0 + e * 46, 44, z), 13, "frame", 20), b.tube((x0 + e * 46.2, 44, z), (x0 + e * 46.6, 44, z), 11.5, "warm", 20)
    for s in (1, -1):
        z = s * 63
        decks(b, (x0 + e * 34.2, 24, z + e * 29), (0, 0, -e), (0, 1, 0), (e, 0, 0), 58, 9, rng, lit=0.8)
        b.box((x0 + e * 33, 41, s * 96), (6, 40, 5), "white"), b.box((x0 + e * 33, 41, s * 31), (6, 40, 5), "white")
    for j, (y0, n) in enumerate(LEVELS[:2]):
        zw = WIDE[j + 1]
        x1 = e * (wide(y0) + 3.4)
        k = 3
        for i in range(k):
            l = (2 * zw - 14) / k
            z = -zw + 7 + (i + 0.5) * l
            decks(b, (x1, y0, z + e * (l / 2 - 2.5)), (0, 0, -e), (0, 1, 0), (e, 0, 0), l - 5, n, rng, lit=0.7 if i != 1 else 0.85)
        for i in range(k + 1):
            b.box((x1 - e, y0 + n * 1.8, -zw + 7 + i * (2 * zw - 14) / k), (6, n * 3.6, 5), "white")
        b.box((x1, TOPS[j] + 1.3, 0), (8, 2.6, 2 * zw + 10), "white")
    b.box((x0 + e * 3, 70.6, 0), (22, 3.2, 322), "grey"), b.box((x0 + e * 14.4, 70.9, 0), (1.4, 5, 324), "blue")
    for z in np.arange(-136, 137, 34):
        grove(b, (x0 + e * 9, 72.4, z + rng.uniform(-5, 5)), 2.2, 9, rng, 5, (2.5, rng.uniform(5, 8)))
    b.box((x0 + e * 9, 72.3, 0), (5, 0.5, 300), "grass"), b.lights((x0 + e * 12.6, 73.6, -150), (x0 + e * 12.6, 73.6, 150), 20, (0.5, 0.4, 0.5), "lantern")
    if FINE:
        railing(b, (x0 + e * 13.6, 72.2, -160), (x0 + e * 13.6, 72.2, 160))
    return b


def third_end(e):
    """The end of the highest group, one bay farther in."""
    b, rng = Bits(), random.Random(5 + e)
    y0, n = LEVELS[2]
    zw = WIDE[3]
    x1 = e * (wide(y0) + 3.4)
    for i in range(2):
        l = (2 * zw - 12) / 2
        decks(b, (x1, y0, -zw + 6 + (i + 0.5) * l + e * (l / 2 - 2.5)), (0, 0, -e), (0, 1, 0), (e, 0, 0), l - 5, n, rng, lit=0.55)
        b.box((x1 - e, y0 + n * 1.8, -zw + 6 + i * l), (6, n * 3.6, 5), "white")
    b.box((x1 - e, y0 + n * 1.8, zw - 6), (6, n * 3.6, 5), "white"), b.box((x1, TOPS[2] + 1.3, 0), (8, 2.6, 2 * zw + 8), "white")
    return b


SEEDS = [11, 12, 13, 14, 15]
import parts
CLOSE_BY = FINE
for k in range(-2, 3):
    FINE = parts.FINE = CLOSE_BY and k in (-1, 0)
    ship += around(town(k, SEEDS[k + 2]), 6, R, turn=TURN + 5 * k)
FINE = parts.FINE = False
for e in (1, -1):
    rest += around(prow(e), 6, R, turn=TURN - 10 * e)
    rest += around(third_end(e), 6, R, turn=TURN - 5 * e)
# a park under one vault on each shoulder, where the second group ends
b, c = Bits(), Bits()
TOP = TOPS[1] + 2.6
roof = [(TOP, 104), (TOP + 17, 92), (TOP + 30, 58), (TOP + 35, 20), (TOP + 35, -20), (TOP + 30, -58), (TOP + 17, -92), (TOP, -104)]
b.sweep(roof, R, N, "glass", closed=False, x0=3, x1=-3)
for (y, z), (y1, z1) in zip(roof, roof[1:]):
    for u in (-1, -0.5, 0, 0.5, 1):
        c.beam((u * (wide(y) - 3), y, z), (u * (wide(y1) - 3), y1, z1), 1.0, 1.6, "frame", (1, 0, 0))
    c.beam((-wide(y) + 3, y, z), (wide(y) - 3, y, z), 1.2, 1.6, "frame", (0, 1, 0))
for e in (1, -1):
    for (y, z), (y1, z1) in zip(roof, roof[1:]):
        b.face([(e * (wide(y) - 3), TOP, z), (e * (wide(y) - 3), y, z), (e * (wide(y1) - 3), y1, z1), (e * (wide(y1) - 3), TOP, z1)], "glass")
c.box((0, TOP + 0.6, 104), (2 * wide(TOP) - 4, 2.4, 2), "white"), c.box((0, TOP + 0.6, -104), (2 * wide(TOP) - 4, 2.4, 2), "white")
for k in (-2, 2):
    for q in (b, c, park(R, N, 100, TOP, 40 + k)):
        rest += around(q, 6, R, turn=TURN + 5 * k)
    for i in range(6):
        for z in (-50, 50):
            glow((0, TOP + 27, z), 2.4e5, (1.0, 0.90, 0.72), 7, bay(TURN + 60 * i + 5 * k, R))


# ------------------------------------------------------------ the towers
def curve(points, r):
    """Soft through rows of numbers, the first of which counts."""
    p = np.array(points, float)
    d = np.gradient(p, p[:, 0], axis=0)
    i = min(max(np.searchsorted(p[:, 0], r) - 1, 0), len(p) - 2)
    h = p[i + 1, 0] - p[i, 0]
    s = (r - p[i, 0]) / h
    return (2 * s ** 3 - 3 * s ** 2 + 1) * p[i] + (s ** 3 - 2 * s ** 2 + s) * h * d[i] + (3 * s ** 2 - 2 * s ** 3) * p[i + 1] + (s ** 3 - s ** 2) * h * d[i + 1]


def buttress(x, s, thick, line, stuff, lit):
    """A rib that stands on the floors of a town like a wall: its upper edge is a line of straight pieces, below it follows the steps. With a dark field in it and a line of light along its edge."""
    b = Bits()
    steps = [(70, 160), (70, WIDE[1] - 2), (TOPS[0] + 2, WIDE[1] - 2), (TOPS[0] + 2, WIDE[2] - 2), (TOPS[1] + 2, WIDE[2] - 2), (TOPS[1] + 2, WIDE[3] - 2), (line[0][0] if lit else TOPS[2], WIDE[3] - 2)]
    for d, e, m in ((-thick / 2, thick / 2, stuff),):
        for (y0, z0), (y1, z1) in zip(line, line[1:]):                           # piece by piece: a band of 9 m below the edge, closed down to the floor by a thinner wall
            w = V((0, y1 - y0, z1 - z0)).normalized()
            n = V((0, w.z, -w.y))
            n = n if n.z < 0 else -n
            p = [V((0, y0, z0)), V((0, y1, z1)), V((0, y1, z1)) + n * 9, V((0, y0, z0)) + n * 9]
            b.rings([[(x + q, c.y, s * c.z) for c in p] for q in (d, e)], m)
            if lit:
                b.rings([[(x + q, c.y, s * c.z) for c in (p[0] - n * 0.5, p[1] - n * 0.5, p[1], p[0])] for q in (-0.6, 0.6)], "dim")
    inner = [(line[1][0], line[1][1] - 6)] + [(y, z - 6) for y, z in line[2:-1]] + [(70, line[-1][1] - 8)]
    for (ya, za), (yb, zb) in ((steps[0], steps[1]), (steps[2], steps[3]), (steps[4], steps[5])):      # a wall on each floor
        top = np.interp(zb, [q for _, q in inner], [y for y, _ in inner]), np.interp(za, [q for _, q in inner], [y for y, _ in inner])
        b.rings([[(x + q, y, s * z) for y, z in ((ya, za), (ya, zb), (max(top[0], ya + 2), zb), (max(top[1], ya + 1), za))] for q in (-thick * 0.28, thick * 0.28)], "grey")
    return b


# radius, half as broad along the ring, half as deep along the axis, and where its middle lies there. It widens at both ends by the same soft curve: into the hub, and down over the steps of the town to its street.
BLADE = [(262, 54, 292, 34), (300, 47, 236, 26), (360, 40, 180, 12), (440, 33, 140, 2), (560, 28, 112, 0), (680, 24.5, 93, 0), (760, 25, 90, 0), (806, 26, 98, 0), (842, 28, 113, 0), (874, 30, 132, 0), (905, 32, 153, 0), (950, 35, 175, 0)]
CUTS = [268, 306, 352, 404, 460, 518, 576, 634, 692, 748, 798, 840, 878, 914, 950]
ENTERS = 842                                    # from here on it stands in the town


BRIGHT = (CUTS[1], CUTS[2], CUTS[10], CUTS[11])                                 # where lamps are: at the foot, and where the town begins. It is dark between


def blade():
    b, rng = Bits(), random.Random(3)
    at = lambda r: curve(BLADE, r)[1:]
    def level(r, pts):
        """pts: (x, z) as a function of the half width and depth there."""
        x, z, m = at(r)
        return [(p, R - r, m + q) for p, q in pts(x, z)]
    def between(r0, r1, pts, stuff, steps=3):
        b.rings([level(r0 + (r1 - r0) * i / steps, pts) for i in range(steps + 1)], stuff)
    for i, (r0, r1) in enumerate(zip(CUTS, CUTS[1:])):
        a, e = (r0 + 3.5, r1 - 3.5) if r1 < ENTERS else (r0 + 1.0, r1 - 1.0)
        between(r0, r1, lambda x, z: oct_(x - 7, z - 8, 9), "hull")
        paint = "blue" if i == 8 else "white"
        for s in (1, -1):                                                        # its front and its back edge: two plates around a shaft of glass
            for t in (1, -1):
                between(a, e, lambda x, z: [(t * 8, s * z), (t * (x - 10), s * z), (t * x, s * (z - 12)), (t * x, s * z * 0.50), (t * (x - 6), s * z * 0.50), (t * (x - 6), s * (z - 15)), (t * (x - 12), s * (z - 6)), (t * 8, s * (z - 6))], paint)
        for t in (1, -1) if r1 < ENTERS else ():                                 # its broad sides: a deep slot with the girders, pipes and lifts in it, rooms in groups beside them
            x0, z0, m0 = at(a)
            x1, z1, m1 = at(e)
            p = lambda r, f: V((t * (at(r)[0] - 5.5), R - r, at(r)[2] + f * at(r)[1]))
            b.beam(p(a, -0.44), p(e, 0.0), 3.4, 3.0, "frame", (1, 0, 0)), b.beam(p(a, 0.44), p(e, 0.0), 3.4, 3.0, "frame", (1, 0, 0)), b.beam(p(a, 0), p(e, 0), 2.6, 2.6, "frame", (1, 0, 0))
            for f, q, stuff in ((-0.30, 1.9, "pipe"), (-0.24, 1.1, "amber"), (0.30, 2.3, "pipe"), (0.36, 1.1, "bare")):
                b.tube(p(a, f), p(e, f), q, stuff, 8, caps=False)
            if i in (2, 4, 5, 7):
                zc = (m0 + m1) / 2
                l = 0.60 * min(z0, z1)
                r_ = (a + e) / 2
                xx = at(r_)[0] - 3.5
                n = int((e - a - 14) / 3.6)
                b.box((t * (xx - 2), R - r_, zc), (5, n * 3.6 + 5, l + 6), "grey")
                decks(b, (t * (xx + 1), R - r_ - n * 1.8, zc + t * l / 2), (0, 0, -t), (0, 1, 0), (t, 0, 0), l, n, rng, lit=0.6)
    for s in (1, -1):                                                            # the shaft in its edges: a lit hall at each floor
        r = 300.0
        while r < 944:
            x, z, m = at(r)
            if min(abs(r - c) for c in CUTS) > 5:
                b.box((0, R - r, m + s * (z - 5.0)), (14.5, 2.5, 0.5), "warm" if rng.random() < 0.8 else "dim")
            r += 4.2
        for i in range(1, len(CUTS) - 1):
            b.beam((-8, R - CUTS[i], m + s * at(CUTS[i])[1]), (-8, R - CUTS[i + 1], at(CUTS[i + 1])[2] + s * at(CUTS[i + 1])[1]), 1.2, 2.0, "frame", (1, 0, 0)), b.beam((8, R - CUTS[i], m + s * at(CUTS[i])[1]), (8, R - CUTS[i + 1], at(CUTS[i + 1])[2] + s * at(CUTS[i + 1])[1]), 1.2, 2.0, "frame", (1, 0, 0))
    for s in (1, -1):                                                            # seams across its edge, and a round port beside each third of them
        r = 330.0
        while r < 940:
            x, z, m = at(r)
            if min(abs(r - c) for c in CUTS) > 6:
                for t in (1, -1):
                    b.beam((t * 9, R - r, m + s * (z + 0.05)), (t * (x - 10), R - r, m + s * (z + 0.05)), 0.35, 0.3, "dark", (0, 1, 0)), b.beam((t * (x - 10), R - r, m + s * (z + 0.05)), (t * (x + 0.05), R - r, m + s * (z - 12)), 0.35, 0.3, "dark", (0, 1, 0))
                    if int(r / 9) % 3 == 0:
                        b.box((t * (x - 13), R - r - 4, m + s * (z + 0.02 + (at(r + 4)[1] - z))), (2.4, 1.4, 0.5), "dark"), b.box((t * (x - 13), R - r - 4, m + s * (z + 0.1 + (at(r + 4)[1] - z))), (1.8, 0.8, 0.5), "frame")
            r += 9.0
    for i, r in enumerate(CUTS[1:-1], 1):                                        # frames; in the town only what stands out before it
        x, z, m = at(r)
        h = 5 if i % 3 else 8
        if r < ENTERS:
            b.rings([[(p, R - r + d, m + q) for p, q in oct_(x + 4.5, z + 5, 13)] for d in (-h / 2, h / 2)], "grey")
        else:
            for s in (1, -1):
                b.box((0, R - r, s * (z - 2.5)), (2 * x + 2, 2.4, 7.5), "grey")
        for s in (1, -1):
            if r in BRIGHT:
                b.box((0, R - r, m + s * (z + 5.6)), (5, 2.0, 1.4), "lamp")
    for s in (1, -1):                                                            # its foot in the street: the way to the lifts, as high as three storeys
        b.box((0, 62.5, s * 176.6), (30, 11, 1.2), "street"), b.box((0, 69.6, s * 176), (74, 3.2, 8), "white")
        for x in (-16.5, -5.5, 5.5, 16.5):
            b.box((x, 62.5, s * 177.6), (1.6, 11, 3), "white")
        b.box((0, 56.6, s * 172), (78, 1.4, 22), "stone")
        for t in (1, -1):                                                        # and along the ring: a wall at each side that falls in the same curve to the end of the highest decks; between both lies the court for boats
            outer = [(24, 306), (29, 268), (40, 240), (60, 217), (86, 203), (121, 196)]
            b.rings([[(t * x, y, s * 84 + d) for x, y in outer + [(121, 176), (24, 172)]] for d in (-2.6, 2.6)], "white")
            b.rings([[(t * x, y, s * 84 + d) for x, y in [(x, y + 1.2) for x, y in outer] + [(x - 1, y - 4.5) for x, y in outer[::-1]]] for d in (-3.8, 3.8)], "frame")
            for x0, x1, low, high in ((34, 43, 178, 224), (46, 57, 178, 209), (60, 80, 178, 201), (84, 112, 180, 192)):      # sunk fields, with homes in the lower half
                for e in (1, -1):
                    b.box((t * (x0 + x1) / 2, (low + high) / 2, s * 84 + e * 2.7), (x1 - x0, high - low, 0.5), "dark")
                    n = min(int((high - low - 4) / 3.6), 4)
                    decks(b, (t * (x0 if t * e > 0 else x1) + 0.8 * e, low + 1.5, s * 84 + e * 3.9), (e, 0, 0), (0, 1, 0), (0, 0, e), x1 - x0 - 1.6, n, rng, 3.6, 0.9, 0.7)
    return b


rest += around(blade(), 6, R, turn=TURN)
b = Bits()                                                                       # lower ribs where the highest group of decks ends
for s in (1, -1):
    b.add(buttress(0, s, 5, [(TOPS[2] + 2, 88), (TOPS[1] + 19, 124), (TOPS[0] + 20, 152), (84, 171), (66, 171)], "white", False))
for a in (-7.5, 7.5):
    rest += around(Bits().add(b), 6, R, turn=TURN + a)
# ---- from town to town: two tubes for trains in a light girder; outside one thin rail on posts, all the way round
b = Bits()
for z in (-15, 15):
    b.sweep([(44 + 7.5 * math.cos(q), z + 7.5 * math.sin(q)) for q in np.linspace(0, 2 * math.pi, 15)[:-1]], R, N, "white")
    for s in (1, -1):
        for x in np.arange(-38, 39, 4):
            b.box((x, 44.5, z + s * 7.5), (2.8, 1.8, 0.5), "warm")
for z in (-27, 27):
    for y in (30, 58):
        b.beam((-wide(y), y, z), (wide(y), y, z), 2.2, 2.2, "frame", (0, 1, 0))
for e in (1, -1):
    b.beam((-wide(58), 58, e * 27), (wide(58), 58, -e * 27), 1.3, 1.3, "frame")
    b.beam((0, 30, e * 27), (wide(58), 58, e * 27), 1.4, 1.4, "frame", (0, 0, 1)), b.beam((0, 30, e * 27), (-wide(58), 58, e * 27), 1.4, 1.4, "frame", (0, 0, 1))
rest += around(b, N, R, turn=TURN, only=lambda i: 3 <= i % 12 <= 9)
b = Bits()
b.rings([[(x, y, z) for y, z in ((28, -29), (28, 29), (60, 29), (60, -29))] for x in (-1.2, 1.2)], "frame", caps=False)
b.box((0, 62, 0), (1.4, 1, 1.4), "lantern")
rest += around(b, N, R, turn=TURN + 2.5, only=lambda i: 2 <= i % 12 <= 9)
for z in (-62, 62):
    rest += ring_rail(1036, z, N, TURN)
b = Bits()
for z in (-62, 62):
    b.beam((0, -5, z), (0, -25, z), 1.4, 1.8, "rail", (0, 0, 1))
rest += around(b, N, R, turn=TURN + 2.5, only=lambda i: i % 12 in (0, 1, 2, 9, 10, 11))
b = Bits()                                                                       # where there is no town, a light cross holds the rail
for z in (-62, 62):
    b.beam((0, 30, z * 0.43), (0, -25, z), 1.3, 1.6, "rail", (0, 0, 1))
b.beam((0, -25, -62), (0, -25, 62), 1.2, 1.2, "rail")
rest += around(b, N, R, turn=TURN + 2.5, only=lambda i: 3 <= i % 12 <= 8 and i % 2)

# ------------------------------------------------------------ the hub: between two feet always the same field, 40 degrees wide
HR = 262.0
def hub_side():
    """A bay of 20 degrees."""
    b, rng, n = Bits(), random.Random(21), 18
    w = lambda y: (HR - y) * math.tan(math.pi / n)
    b.sweep([(26, -172), (26, 312), (58, 312), (58, -172)], HR, n, "hull")
    plate = lambda z0, z1, y=0.0, t=9, stuff="white", u0=-0.985, u1=0.985: slab(b, [(y + 9, z0), (y + 9, z1)], t, stuff, HR, n, -1, u0, u1)
    slab(b, [(9, -197), (-27, -232), (-31, -280)], 9, "white", HR, n, -1, -0.985, 0.985), plate(-120, 24), plate(112, 168), plate(226, 290)
    plate(174, 220, 0, 9, "white", -0.985, -0.5), plate(174, 220, 0, 9, "white", 0.5, 0.985)      # a dense place with a straight border
    for x in np.arange(-0.46, 0.47, 0.115):
        b.box((x * w(0), 6, 197), (2.4, 9, 44), "frame")
    b.box((0, 11, 197), (0.98 * w(0), 0.8, 45), "dim")
    slab(b, [(9, -116), (9, -104)], 11, "blue", HR, n, -1)
    # offices in a groove, their windows look out of its walls
    for s, z in ((1, -195), (-1, -121)):
        for i in range(2):
            l = 0.9 * w(8)
            decks(b, ((i - 1) * w(8) + 0.05 * w(8) if s > 0 else i * w(8) - 0.05 * w(8), 8, z), (s, 0, 0), (0, 1, 0), (0, 0, s), l, 5, rng, lit=0.75, mullion=3)
    for z, r, stuff in ((-176, 4, "pipe"), (-166, 2, "amber"), (-150, 5, "pipe"), (-139, 2.4, "bare")):
        b.tube((-w(26), 26 - r, z), (w(26), 26 - r, z), r, stuff, 8, caps=False)
    for u in (-1, 0, 1):
        b.box((u * (w(20) - 2), 17, -158), (4, 14, 74), "frame")
    # machines and tanks lie open in the middle
    for z in (44, 68, 92):
        for s in (1, -1):
            b.turned([(0.1, -18), (6, -17), (9.5, -12), (9.5, 12), (6, 17), (0.1, 18)], 16, "white" if z != 68 else "grey", (s * w(14) * 0.5, 15, z), (1, 0, 0))
    for u in (-1, 0, 1):
        b.box((u * (w(20) - 2.4), 13, 68), (4.8, 22, 86), "frame")
    b.lights((-w(8) * 0.7, 8, 27), (w(8) * 0.7, 8, 27), 14, (2.5, 1, 1), "lamp amber")
    # the rear edge
    slab(b, [(10, 292), (34, 314), (80, 318)], 8, "grey", HR, n, -1, -0.985, 0.985)
    b.sweep([(80, 300), (80, 318), (88, 318), (88, 300)], HR, n, "blue")
    for z in (-226, -48, 140, 258):
        x = rng.choice((-0.5, 0.5)) * w(0)
        b.box((x, -0.4, z), (12, 0.9, 20), "dark"), b.box((x, -0.7, z), (10.6, 0.7, 18.6), "grey")
    border(b, [(0, -196), (0, 290)], HR, n, 3, 1.6, "frame", -1), border(b, [(0, -197), (-36, -232), (-40, -280)], HR, n, 3, 1.6, "frame", -1)
    return b


side = hub_side()
ship += copies(side, [bay(TURN + 60 * i + a, HR) for i in range(6) for a in (20, 40)])
b = Bits()                                                                       # below the feet
b.sweep([(8, -172), (8, 318), (58, 318), (58, -172)], HR, 18, "hull"), slab(b, [(9, -197), (-27, -232), (-31, -280)], 9, "white", HR, 18, -1)
rest += around(b, 6, HR, turn=TURN)
# ------------------------------------------------------------ the well: four steps down to the mouth, across them the six ribs that come out of the towers' feet
b = Bits()
b.turned([(304, -278), (305, -292), (300, -300), (286, -300), (282, -294), (282, -262)], 72, ("frame", "white", "white", "white", "grey"))
b.turned([(281, -262), (286, -260), (286, -234)], 72, "hull"), b.turned([(286, -234), (250, -234)], 72, "white"), b.turned([(250, -234), (255, -232), (255, -206)], 72, "hull"), b.turned([(255, -206), (224, -206)], 72, "blue"), b.turned([(224, -206), (229, -204), (229, -178)], 72, "hull"), b.turned([(229, -178), (203, -178)], 72, "white")
b.turned([(203, -178), (203, -100)], 72, "dark"), b.turned([(203, -104), (176, -104)], 72, "ice dim"), b.turned([(202.6, -150), (202.6, -144)], 72, "ice")
b.turned([(281.6, -279), (281.6, -275)], 72, "street"), b.turned([(305.6, -286), (305.6, -283)], 72, "line"), b.turned([(279.0, -235), (280.6, -235)], 72, "line"), b.turned([(203.3, -179), (204.6, -179)], 72, "ice dim")
rest.append(b.thing())
def well_bay(k):
    """A sector of 15 degrees of its walls and steps."""
    b, rng, n = Bits(), random.Random(60 + k), 24
    for r, z0, rows, lit in ((281, -261, 7, 0.55), (250, -233, 7, 0.45), (224, -205, 7, 0.65)):
        w = r * math.tan(math.pi / n)
        if k % 3 == 2 and r == 250:                                              # a field with slats instead of windows
            for z in np.arange(z0 + 3, z0 + 26, 2.6):
                b.box((0, r - r + 1.6, z), (1.7 * w, 2.4, 1.0), "frame")
            continue
        m = Bits()
        decks(m, (-0.92 * w, 1.8, z0), (1, 0, 0), (0, 0, 1), (0, 1, 0), 1.84 * w, rows, rng, 3.8, 0.7, lit)
        m.turn(Matrix.Translation((0, HR - r, 0)))
        b.add(m)
    for r0, r1, z in ((281, 250, -234), (250, 224, -206), (224, 203, -178)):      # seams and lids on the steps
        m = (r0 + r1) / 2
        b.box((m * math.tan(math.pi / n), HR - m, z - 0.3), (0.8, r0 - r1 - 3, 0.8), "dark")
        b.box((0, HR - m, z - 0.5), (5, 3.4, 1.0), "frame")
    return b


for k in range(3):
    rest += copies(well_bay(k), [bay(TURN + 7.5 + 15 * i, HR) for i in range(24) if i % 3 == k])
for i in range(72):                                                              # a wash along the foot of each wall: no single lamp is seen in it. It is strong beside the ribs and dies away between them
    a = 5.0 * i + 2.5
    off = abs((a + 30) % 60 - 30)
    m = bay(TURN + a, HR)
    near_ = math.exp(-(off / 11.0) ** 2)
    pool((0, HR - 281 + 2.5, -249), (0, HR - 264, -234), 0.10 + 5.5 * near_, (1.0, 0.76, 0.50), 120, m)
    pool((0, HR - 224 + 2.5, -193), (0, HR - 212, -178), 0.5 + 2.5 * near_, (0.55, 0.78, 1.0), 120, m)
for i in range(6):                                                               # and what falls on the flanks of the ribs and up the towers
    m = bay(TURN + 60 * i, HR)
    for t in (1, -1):
        pool((t * 46, HR - 288, -300), (t * 12, HR - 250, -262), 1.0, (1.0, 0.80, 0.58), 70, m), pool((t * 62, HR - 300, -250), (t * 30, HR - 372, -170), 0.55, (1.0, 0.80, 0.58), 60, m)
b = Bits()                                                                       # one ring of small steady lamps before the mouth
b.box((0, HR - 208, -179), (1.5, 1.5, 1.0), "ice")
rest += around(b, 72, HR, turn=TURN + 2.5)
b = Bits()                                                                       # the ribs: each goes on from the front edge of a tower, over the rim, and down across all steps to the mouth
edge = lambda r: float(curve(BLADE, r)[3] - curve(BLADE, r)[2])
spine = [(372, edge(372) - 1, 10), (345, edge(345) - 4, 13), (322, edge(322) - 14, 15), (311, -262, 15), (306, -304, 14), (290, -316, 13), (264, -290, 12), (238, -262, 11), (213, -236, 10), (198, -212, 9)]
foot = [(372, edge(372) + 14), (345, edge(345) + 14), (316, edge(322) + 10), (300, -236), (300, -282), (288, -286), (256, -236), (230, -208), (206, -180), (198, -178)]
for (r0, z0, w0), (r1, z1, w1), (p0, q0), (p1, q1) in zip(spine, spine[1:], foot, foot[1:]):
    b.rings([[(-w, HR - r, z), (w, HR - r, z), (w * 1.25, HR - p, q), (-w * 1.25, HR - p, q)] for r, z, w, p, q in ((r0, z0, w0, p0, q0), (r1, z1, w1, p1, q1))], "white")
    a, e = V((0, HR - r0, z0)), V((0, HR - r1, z1))
    d = (e - a).normalized()
    n = V((0, d.z, -d.y))
    n = n if n.z < 0 else -n
    b.beam(a + n * 0.5, e + n * 0.5, 9, 1.4, "dark", n)
    for k in range(3):
        c = a.lerp(e, (k + 0.5) / 3)
        b.beam(c - d * 2.6 + n * 1.5, c + d * 2.6 + n * 1.5, 3.2, 0.8, "ice", n)
b.box((0, HR - 298, -313), (6, 3, 2.5), "lamp")
rest += around(b, 6, HR, turn=TURN)
# ---- the mouth stands still
t = mouth(-150.0, calm=True)
rest += t
b = Bits()
b.turned([(160, -60), (176, -66), (176, -98), (172, -104), (172, -120)], 48, "blue")
b.turned([(150, 318), (172, 320), (172, 380), (186, 392), (186, 430), (160, 448), (96, 452), (96, 470)], 48, ("dark", "hull", "white", "white", "grey", "hull", "dark"))
for k in range(24):
    a = math.radians(15 * k + 7.5)
    o = V((math.cos(a), math.sin(a), 0))
    b.box(o * 173 + V((0, 0, 350)), (3, 9, 40), "frame", axes=(o, V((0, 0, 1)).cross(o), V((0, 0, 1)))), b.box(o * 180 + V((0, 0, 386)), (2, 5, 2), "lamp" if k % 2 else "warm", axes=(o, V((0, 0, 1)).cross(o), V((0, 0, 1))))
waist(b, 452, 78, 70)
ship.append(b.thing())
glow((0, 0, -350), 2.4e6, (0.62, 0.82, 1.0), 60), glow((0, 0, -205), 1.0e6, (0.62, 0.82, 1.0), 30), glow((0, 0, -120), 7e5, (0.70, 0.86, 1.0), 20)      # the light of the hall falls out of the mouth and over the steps
# ------------------------------------------------------------ behind it
more, z = quays(520)
rest += more
b = Bits()
b.turned([(60, z - 8), (112, z - 4), (120, z + 8), (120, z + 40), (104, z + 52), (66, z + 62)], 48, ("dark", "white", "white", "grey", "hull"))
for k in range(36):
    a = 2 * math.pi * k / 36
    o = V((math.cos(a), math.sin(a), 0))
    if k % 6:
        for q in range(4):
            b.box(o * 120.4 + V((0, 0, z + 12 + 7 * q)), (0.8, 12, 1.8), "warm" if (k * 5 + q * 3) % 7 < 4 else "off", axes=(o, V((0, 0, 1)).cross(o), V((0, 0, 1))))
    else:
        b.box(o * 121 + V((0, 0, z + 24)), (6, 10, 40), "frame", axes=(o, V((0, 0, 1)).cross(o), V((0, 0, 1))))
waist(b, z + 60, 42, 370)
ship.append(b.thing())
rest += sails(z + 84, 84, 500, 6, TURN + 30)
rest += power(z + 480)
END = z + 480 + 200
# ---- lamps on the towns and towers
for i in range(6):
    m = bay(TURN + 60 * i, R)
    for s in (1, -1):
        for a in (-10, -5, 0, 5, 10):
            q = bay(TURN + 60 * i + a, R)
            pool((0, 62, s * 174), (0, 34, s * 150), 0.26, m=q)
        glow((s * 62, 212, 0), 6.0e4, (1.0, 0.86, 0.66), 5, m)                    # the courts for boats
        for r in BRIGHT:
            x, zz, c = curve(BLADE, r)[1:]
            pool((0, R - r, c + s * (zz + 16)), (0, R - r - 34, c + s * zz), 0.9, m=m)
            for t in (1, -1):
                pool((t * (x + 15), R - r, c + s * zz * 0.72), (t * x, R - r - 30, c + s * zz * 0.72), 0.8, m=m)
        for a in (-20, 20):
            q = bay(TURN + 60 * i + 30 + a / 2, HR)
            pool((0, -22, -210 if s > 0 else 170), (0, 0, -236 if s > 0 else 140), 0.8, m=q)
    for s in (1, -1):
        rest.append(words(str(i + 1), 46, bay(TURN + 60 * i, R) @ Matrix.Translation((0, -9.6, 0)) @ on_wall((0, 0, 94 * s - 17), (1, 0, 0), (0, 0, 1)), "white", 0.4))
to = lambda p, q: facing(p, V(q) - V(p))
SHIPS = [seen_at(*FAR, (560, 640), 2050), seen_at(*FAR, (420, 470), 2150)]
rest += place_fighter(SHIPS[0], V((-60, 0, -150)) - SHIPS[0]) + place_fighter(SHIPS[0] + V((-60, 20, -50)), V((-60, 0, -150)) - SHIPS[0]) + place_fighter((-420, 300, -430), (0.6, -0.1, 0.8)) + place_fighter((60, 20, -420), (-0.1, 0, 1))
LOW = bay(180, R)
low = lambda x, y, z: tuple(LOW @ V((x, y, z)))
CLOSE = (low(330, 250, -470), low(-30, 86, -30))
rest += place_fighter(low(96, 120, -262), LOW.to_3x3() @ V((-0.95, 0.10, 0.22)))
NEAR = (low(112, 98, -206), low(44, 97, -146))
rest += place_fighter(low(58, 91, -187), LOW.to_3x3() @ V((-0.98, 0.04, -0.06)))
rest.append(freighter_at(to(SHIPS[1], (-60, 0, -150))))
idea = "Six towers like blades. Their feet run on over the hub and into the well around the harbour's mouth, and the light of the harbour falls out of it."
shows("star", "Kestrel, the star", idea, ship, rest, {
    "far": dict(eye=FAR[0], fov=FAR[1], shift=FAR[2], side=True, notes=[(SHIPS[0], "a fighter, 26 m"), (SHIPS[1], "a freighter, 157 m")]),
    "side": dict(eye=((-3750, 420, 740), (0, 60, 640)), fov=46, sun=(-50, 38), idea="From the side: the wheel, the quays with their tanks, radiators in a star like the towers, and the reactor far from everybody."),
    "behind": dict(eye=((-2150, 1050, 3350), (40, 60, 480)), fov=52, sun=(44, 34), idea="From behind: the towers' feet, the quays where freighters lie, and the reactor behind its shield."),
    "mouth": dict(eye=((-400, 200, -920), (10, 0, -120)), fov=62, sun=(-40, 40), measures="from 800 m", idea="The well. Warm light is where people are, blue light is the way in, and the ribs of the towers lead down to it."),
    "close": dict(eye=CLOSE, fov=60, sun=(-30, 30), measures="from 400 m", idea="A town of 430 m. The tower widens into it by the same curve as into the hub; beside it the courts for boats, gardens under glass, the street.", notes=[(low(96, 120, -262), "a fighter, 26 m")]),
    "near": dict(eye=NEAR, within=(NEAR[1], 420), fov=66, sun=(-38, 34), measures="from 70 m", idea="Homes above the street, and the edge of the tower with its lifts.", notes=[(low(58, 96, -187), "a fighter, 26 m")])}, "2,070 m across, 2,040 m long")
