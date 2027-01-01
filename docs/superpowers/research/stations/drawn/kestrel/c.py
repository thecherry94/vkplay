import sys; sys.path[:0] = ["out/draw/kestrel"]
from kit import *
# Kestrel C: six towns at the ends of six towers. They turn around the mouth of the harbour; behind them lies a long quay that stands still.
ship, rest = [], []
rng = random.Random(8)
N, R, TURN = 60, 600.0, 0.0
LEVELS = [(0, 36, 90, 5), (36, 70, 74, 5), (70, 108, 58, 3), (108, 150, 43, 1)]
TOP = LEVELS[1][1] + 2
T = math.tan(math.pi / N)
wide = lambda y: (R - y) * T


def town(k, seed):
    """Bay k of five, -2 to 2: storeys that step back towards the tower. The next bay lies at its -x."""
    b, rng = Bits(), random.Random(seed)
    for s in (1, -1):
        slab(b, [(-8, s * 7), (-8, s * 76), (6, s * 98)], 10, "white", R, N, -s, x0=-16 if k == 2 else 0, x1=16 if k == -2 else 0)
        b.box((0, -18.6, s * 42), (1.62 * wide(0), 1.8, 46), "white", 0.5)
        if not BARE and k:
            b.box((9 * k / abs(k), -19.9, s * 42), (11, 0.7, 26), "dark"), b.box((9 * k / abs(k), -20.1, s * 42), (9.6, 0.7, 24.6), "grey")
            b.box((-19, -19.9, s * 42), (2.2, 1.2, 2.2), "lamp amber")
    b.sweep([(-8, -12), (-8, 12), (2, 12), (2, -12)], R, N, "hull", x0=-14 if k == 2 else 0, x1=14 if k == -2 else 0)
    b.sweep([(-8, -88), (-8, 88), (1, 88), (1, -88)], R, N, "hull", x0=-14 if k == 2 else 0, x1=14 if k == -2 else 0)
    if not BARE:
        for z, r in ((-4.2, 1.4), (-1, 0.8), (1.2, 0.8), (4.4, 1.2)):
            b.tube((-wide(-9), -9.5, z), (wide(-9), -9.5, z), r, "pipe", 8, caps=False)
        for x in (-20, 0, 20):
            b.box((x, -12.5, 0), (2.6, 3, 14), "frame")
    for e in (1, -1):
        if k == -2 * e:                                                          # its two ends are closed and cut in a slant
            x = e * wide(0)
            b.rings([[(x - e * 2, -6, -90), (x - e * 2, -6, 90), (x - e * 2, 30, 84), (x - e * 2, 30, -84)], [(x + e * 15, -6, -86), (x + e * 15, -6, 86), (x + e * 5, 26, 78), (x + e * 5, 26, -78)]], "grey")
    for j, (y0, y1, w, many) in enumerate(LEVELS):
        if abs(k) > many // 2:
            continue
        b.sweep([(y0, -w), (y0, w), (y1, w), (y1, -w)], R, N, "hull")
        b.sweep([(y1 - 2, -w - 5), (y1 - 2, w + 5), (y1 + 2, w + 3), (y1 + 2, -w - 3)], R, N, "blue" if j == 1 else "white")
        for s in (1, -1):
            slab(b, [(y0 + 2, s * w), (y0 + (11 if j else 9), s * w)], 4, "white", R, N, -s)
            if BARE:
                continue
            if j == 0 and abs(k) == 2:                                          # the lowest storey at its ends: doors for goods, shut, with lamps over them
                for x in (-15, 15):
                    b.box((x, 20, s * (w + 0.8)), (22, 19, 1.6), "grey")
                    for y in (14.5, 20, 25.5):
                        b.box((x, y, s * (w + 1.9)), (21, 0.7, 0.8), "frame")
                    b.lights((x - 8, 31.3, s * (w + 1.6)), (x + 8, 31.3, s * (w + 1.6)), 4, (1.4, 0.7, 0.8), "lamp amber")
            else:
                b.panes(R, N, y0 + 12, y1 - 3, s * w, s * w, 0.4 * s, rng, lit=0.62 if j else 0.45)
            for u in (-1, 0, 1):                                                # pillars in front
                b.box((u * (wide(y0) - 1.5), (y0 + y1) / 2, s * (w + 2.2)), (2.4, y1 - y0, 4.5), "frame")
        if BARE:
            continue
        for e in (1, -1):                                                       # the ends of a storey
            if -k * e == many // 2:
                for y in np.arange(y0 + 6, y1 - 3, 3.3):
                    z = -w + 4
                    while z < w - 5:
                        if rng.random() < 0.48:
                            b.box((e * (wide(y) + 0.3), y, z), (0.5, 1.4, 1.7), "warm" if rng.random() < 0.8 else "dim")
                        z += 3 if rng.random() < 0.85 else 9
                for z in (-0.6 * w, 0, 0.6 * w):
                    b.box((e * (wide(y0) + 1.2), (y0 + y1) / 2, z), (3.5, y1 - y0, 2.6), "frame")
        # what is on its roof: a promenade along the edge, and behind it gardens, pads, machines
        inner = LEVELS[j + 1][2] if j < 3 and abs(k) <= LEVELS[j + 1][3] // 2 else 0
        for s in (1, -1):
            if not inner:
                b.lights((-wide(y1) + 4, y1 + 3, s * (w - 1)), (wide(y1) - 4, y1 + 3, s * (w - 1)), 11, (0.8, 0.8, 0.8), "lamp")
                continue
            line = [(y1 + 2, s * (w + 1)), (y1 + 10, s * (w - 1)), (y1 + 13, s * (w - 7)), (y1 + 13, s * (inner + 3))]    # a winter garden along the edge, under glass
            b.sweep(line, R, N, "glass", closed=False)
            for u in (-1, -0.5, 0, 0.5):
                for p, q in zip(line, line[1:]):
                    b.beam((u * wide(p[0]), *p), (u * wide(q[0]), *q), 0.9, 1.0, "frame", (1, 0, 0))
            for p in line[1:3]:
                b.beam((-wide(p[0]), *p), (wide(p[0]), *p), 0.8, 0.9, "frame", (0, 1, 0))
            b.box((0, y1 + 2.3, s * ((w + inner) / 2)), (2 * wide(y1), 0.5, w - inner - 4), "stone"), b.box((0, y1 + 2.7, s * (w - 4)), (2 * wide(y1), 0.5, 4.5), "grass")
            b.lights((-wide(y1) + 6, y1 + 5, s * (w - 8)), (wide(y1) - 6, y1 + 5, s * (w - 8)), 12, (0.7, 0.7, 0.7), "lamp")
            for x in np.arange(-wide(y1) + 5, wide(y1) - 4, 6):
                if rng.random() < 0.75:
                    tree(b, (x + rng.uniform(-2, 2), y1 + 2.5, s * (w - 4 + rng.uniform(-1, 1))), rng.uniform(4.5, 7), rng)
        if not inner and j == 2:
            for z in (-28, 28):                                                 # pads for small craft
                b.turned([(0.1, 0.3), (17, 0.3), (17, 0)], 24, "deck", (0, y1 + 2, z), (0, 1, 0)), b.turned([(13.5, 0.5), (15, 0.5)], 24, "lamp blue", (0, y1 + 2, z), (0, 1, 0))
            small(b, -wide(y1) + 3, wide(y1) - 3, -8, 8, y1 + 2, rng, 6, (3, 7))
    return b


for k in range(-2, 3):
    t = around(town(k, 10 + k), 6, R, turn=TURN + 6 * k)
    ship += t
if not BARE:                                                                    # on the shoulders of each town a park under glass
    roof = [(TOP, 62), (TOP + 14, 44), (TOP + 22, 16), (TOP + 22, -16), (TOP + 14, -44), (TOP, -62)]
    b, c = Bits(), Bits()
    b.sweep(roof, R, N, "glass", closed=False, x0=3, x1=-3)
    for (y, z), (y1, z1) in zip(roof, roof[1:]):
        for u in (-1, -0.33, 0.33, 1):
            c.beam((u * (wide(y) - 3), y, z), (u * (wide(y1) - 3), y1, z1), 1.0, 1.5, "frame", (0, 1, 0))
        c.beam((-wide(y) + 3, y, z), (wide(y) - 3, y, z), 1.2, 1.6, "frame", (0, 1, 0))
    for e in (1, -1):
        for (y, z), (y1, z1) in zip(roof, roof[1:]):
            b.face([(e * (wide(TOP) - 3), TOP, z), (e * (wide(y) - 3), y, z), (e * (wide(y1) - 3), y1, z1), (e * (wide(TOP) - 3), TOP, z1)], "glass")
    for k in (-2, 2):
        for q in (b, c, garden(R, N, 56, TOP, 40 + k, "park")):
            rest += around(q, 6, R, turn=TURN + 6 * k)
        for i in range(6):
            glow((0, TOP + 18, 0), 4.5e4, (1.0, 0.90, 0.74), 6, bay(TURN + 60 * i + 6 * k, R))
# ---- six towers, each with lifts behind glass
b = Bits()
b.rings([[(x, y, z) for x, z in oct_(w, h, c)] for y, w, h, c in ((146, 30, 42, 8), (178, 23, 34, 7), (326, 20, 31, 7), (366, 34, 62, 10))], "white")
if not BARE:
    for s in (1, -1):
        b.box((0, 252, s * 33.0), (9, 146, 1.4), "black")
        for t in (1, -1):
            b.beam((t * 23.0, 179, 0), (t * 20.2, 325, 0), 22, 1.4, "black", (1, 0, 0))
            for y in np.arange(182, 322, 4.1):
                if int(y / 4.1) % 8 < 6:
                    for z in (-7, 0, 7):
                        if rng.random() < 0.8:
                            strip(b, (t * (23.9 - 2.8 * (y - 179) / 146), y, z), (0, 0, 1), (t, 0, 0), 3, "warm" if rng.random() < 0.85 else "cool")
        for y in np.arange(182, 322, 4.1):
            if rng.random() < 0.8:
                strip(b, (0, y, s * (34.5 - 3 * (y - 178) / 148 + 0.6)), (1, 0, 0), (0, 0, s), 3, "warm" if rng.random() < 0.85 else "cool")
    for y in (194, 238, 282, 318):
        w = 23 - 3 * (y - 178) / 148
        b.rings([[(x, q, z) for x, z in oct_(w + 3.5, w + 14.5, 8)] for q in (y - 3.5, y + 3.5)], "frame")
        for s in (1, -1):
            b.box((0, y, s * (w + 15)), (3, 2.2, 1.4), "lamp")
    b.rings([[(x, q, z) for x, z in oct_(w_, w_ + 12, 8)] for q, w_ in ((160, 30.2), (174, 26.5))], "blue")
rest += around(b, 6, R, turn=TURN)
# ---- from town to town: two tubes for trains, with frames around them
b = Bits()
for z in (-15, 15):
    b.sweep([(10 + 6 * math.cos(q), z + 6 * math.sin(q)) for q in np.linspace(0, 2 * math.pi, 13)[:-1]], R, N, "white")
if not BARE:
    for z in (-15, 15):
        for s in (1, -1):
            for x in np.arange(-29, 29, 3):
                b.box((x, 10.5, z + s * 6.1), (2.0, 1.5, 0.4), "warm")
    b.beam((-31, -2, -20), (31, -2, 20), 1.6, 1.6, "frame"), b.beam((-31, 22, 20), (31, 22, -20), 1.6, 1.6, "frame")
for z in (-22, 22):
    for y in (-2, 22):
        b.beam((-wide(y), y, z), (wide(y), y, z), 2.6, 2.6, "frame", (0, 1, 0))
rest += around(b, N, R, turn=TURN, only=lambda i: 3 <= i % 10 <= 7)
b = Bits()
for y in (-2, 22):
    b.box((0, y, 0), (3, 3, 46), "frame")
for z in (-22, 22):
    b.box((0, 10, z), (3, 24, 3), "frame")
if not BARE:
    b.box((0, 24, -22), (1.6, 1.4, 1.6), "lamp amber"), b.box((0, 24, 22), (1.6, 1.4, 1.6), "lamp amber")
rest += around(b, N, R, turn=TURN + 3, only=lambda i: 2 <= i % 10 <= 7)
# ---- the hub: six broad faces that turn around the harbour
H_ = 240
b = Bits()
b.sweep([(0, -88), (0, 88), (60, 88), (60, -88)], H_, 6, "hull")
for s in (1, -1):
    f = (lambda l: l) if s > 0 else mirror
    slab(b, f([(0, 24), (0, 82), (8, 90), (14, 90)]), 7, "white", H_, 6, -s)
    slab(b, f([(30, 89), (52, 89)]), 6, "blue", H_, 6, -s)
    if not BARE:
        b.panes(H_, 6, 15, 29, s * 88, s * 88, 0.5 * s, rng, rows=4, lit=0.75)
if not BARE:
    slab(b, [(0, -8), (0, 8)], 5, "white", H_, 6, -1)
    b.panes(H_, 6, 0, 0, -22, -9, -0.5, rng, rows=3, lit=0.7, pitch=4), b.panes(H_, 6, 0, 0, 9, 22, -0.5, rng, rows=3, lit=0.7, pitch=4)
    for x in np.arange(-120, 121, 30):
        b.box((x, 10, 0), (3, 36, 158), "frame") if abs(x) > 40 else None
rest += around(b, 6, H_, turn=TURN)
b = Bits()
for s in (1, -1):
    b.turned([(173, s * 80), (212, s * 80)], 48, "hull"), b.turned([(173, s * 81), (173, s * 90), (184, s * 90), (184, s * 81)], 48, "frame")
rest.append(b.thing())
# ---- the harbour stands still; its mouth is just ahead of the towns
Z0, M = -150.0, 8
def what(i, k):
    if k == 0:
        return "plain"
    return {0: "plain", 1: "windows", 2: "trench", 3: "lid"}[(i * 5 + k * 3 + i // 5) % 4] if (i + k) % 3 else "plain"
t = drum(Z0, M, what); ship.append(t[0]); rest += t[1:]
rest += mouth(Z0)
Z1 = Z0 + M * STEP
# ---- the quay: a back of 600 m with decks at both sides, cranes and ships
b = Bits()
b.turned([(160, Z1), (176, Z1 + 8), (176, Z1 + 22), (130, Z1 + 46), (30, Z1 + 46)], 24, ("white", "white", "grey", "hull"))
Z2, Z3 = Z1 + 40, Z1 + 620
b.box((0, 0, (Z2 + Z3) / 2), (70, 42, Z3 - Z2), "hull")
for s in (1, -1):
    n = 6
    for k in range(n):
        l = (Z3 - Z2) / n
        b.box((0, s * 24, Z2 + (k + 0.5) * l), (56, 10, l - 7), "blue" if k == 1 else "white", 2)
        if not BARE:
            b.box((0, 0, Z2 + (k + 1) * l - 1), (76, 62, 5), "frame")
            for y in (-12, -8, 4, 8, 12):
                for z in np.arange(Z2 + k * l + 6, Z2 + (k + 1) * l - 8, 3):
                    if rng.random() < 0.5:
                        b.box((s * 35.3, y, z), (0.5, 1.5, 1.8), "warm" if rng.random() < 0.8 else "cool")
ship.append(b.thing())
LIES = []
for s in (1, -1):
    for z, l, w, at in ((Z2 + 140, 230, 120, (-56, 56)), (Z2 + 410, 230, 120, (-56, 56))):
        rest.append(quay(l, w, int(z) % 7 + (s > 0), at, side=s).thing(Matrix.Translation((s * 36, 6, z))))
        LIES += [(s, 36 + w + 21, z + q) for q in at]
for j, (s, x, z) in enumerate(LIES):
    if j not in (2, 5):
        rest.append(freighter(j + 1).thing(facing((s * x, 2, z), (0, 0, -1))))
    if not BARE:
        for q in (-20, 20):
            wash((s * (x - 24), 30, z + q), (s * (x - 2), 4, z + q), 1.6, (1.0, 0.84, 0.62))
# ---- the reactor at its end, and its radiators upright like sails
b = Bits(); b.add(boom(Z3 - 10, Z3 + 190)); b.add(reactor(Z3 + 220)); ship.append(b.thing())
for d in (0, 180):
    rest.append(fin(-320, -36, Z3 - 20, Z3 + 160, 0.0, 4).thing(Matrix.Rotation(math.radians(d), 4, "Z") @ Matrix.Diagonal((1, -1, 1, 1))))
for k in range(4):
    a = math.pi * (k + 0.5) / 2
    rest.append(tank(17, 110).thing(Matrix.Translation((math.cos(a) * 56, math.sin(a) * 42, Z3 + 110))))
FAR = (((-1130, 390, -1500), (30, -20, 60)), 66, (0.120, 0.006))
SHIPS = [seen_at(*FAR, (690, 600), 1480), seen_at(*FAR, (560, 430), 1400)]
to = lambda p, q: facing(p, V(q) - V(p))
rest += copies(fighter(), [to(SHIPS[0], (-60, 0, -150)), to(SHIPS[0] + V((-46, 16, -40)), (-60, 0, -150)), facing((-420, 190, -230), (0.6, -0.1, 0.8)), facing((120, 60, -330), (-0.3, 0.1, -1)), facing((-118, -452, -205), (0.9, 0.12, 0.25))])
if not BARE:
    for i in range(6):
        m = bay(TURN + 60 * i, R)
        for s in (1, -1):
            for x in (-90, -30, 30, 90):
                wash((x, 24, s * 112), (x, 4, s * 96), 1.1, m=m)
            wash((0, 162, s * 76), (0, 200, s * 38), 1.0, m=m)
            for x in (-24, 24):
                wash((x, 76, s * 92), (x * 0.9, 92, s * 62), 1.0, m=m)
        for s in (1, -1):
            rest.append(words(str(i + 1), 34, bay(TURN + 60 * i, R) @ Matrix.Translation((0, -19.6, 0)) @ on_wall((0, 0, 42 * s - 17), (1, 0, 0), (0, 0, 1)), "blue"))
rest.append(freighter(9).thing(to(SHIPS[1], (-60, 0, -150))))
game_sky(0.9)
idea = "Six towns around the mouth of the harbour, each at the end of a tower. Behind them a quay of 600 m, with the reactor at its far end."
if os.environ.get("CLOSE"):
    picture("out/draw/kestrel/c_close", ship, rest, title="Kestrel C", length=1200, measures="from 300 m", idea="One of the six towns: 300 m long, with room for 3,300 people.", side=False, sun=(-16, 42), eye=((-300, -310, -400), (20, -478, 0)), fov=58, shift=(0.04, 0), samples=90,
            notes=[((-118, -452, -205), "a fighter, 26 m"), ((140, -505, 20), "parks under glass")])
elif os.environ.get("BEHIND"):
    picture("out/draw/kestrel/c_behind", ship, rest, title="Kestrel C", length=1200, measures="1,240 m across, 1,550 m long", idea="Behind the towns: the quay, where freighters of 90 m are loaded, and the reactor at its far end.", side=False, sun=(38, 34), eye=((-1420, 640, 1930), (30, -30, 420)), fov=62, shift=(0.02, 0.0), samples=90)
else:
    picture("out/draw/kestrel/c", ship, rest, title="Kestrel C", length=1200, measures="1,240 m across, 1,550 m long", idea=idea, sun=(-36, 32), eye=FAR[0], fov=FAR[1], shift=FAR[2], samples=90,
            notes=[(SHIPS[0], "a fighter, 26 m"), (SHIPS[1], "a freighter, 90 m")])
