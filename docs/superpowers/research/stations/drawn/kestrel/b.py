import sys; sys.path[:0] = ["out/draw/kestrel"]
from kit import *
# Kestrel B: two rings of different size, one behind the other, that turn against each other: gardens in the small one, homes in the large one.
ship, rest = [], []
rng = random.Random(6)
Z0, M = -600.0, 8
def what(i, k):
    if k == 0:
        return "plain"
    return {0: "plain", 1: "windows", 2: "trench", 3: "lid"}[(i * 5 + k * 3 + i // 5) % 4] if (i + k) % 3 else "plain"
t = drum(Z0, M, what); ship.append(t[0]); rest += t[1:]
rest += mouth(Z0)
# ---- the large ring: a closed hull, a flat octagon, five decks of windows in the gap of its armour
N, R, Z = 48, 600.0, 90
W = lambda y: (R - y) * math.tan(math.pi / N)
def homes(kind, seed):
    b, rng = Bits(), random.Random(seed)
    b.sweep([(-4, -40), (-4, 40), (14, 60), (44, 60), (62, 40), (62, -40), (44, -60), (14, -60)], R, N, "hull")
    for s in (1, -1):
        f = (lambda l: l) if s > 0 else mirror
        slab(b, f([(-4, 38), (-4, 40), (14, 60), (19, 60)]), 6, "white", R, N, -s)
        slab(b, f([(37, 60), (44, 60), (62, 40), (62, 15)]), 6, "blue" if kind == "gate" else "white", R, N, -s)
        if BARE:
            continue
        b.panes(R, N, 20, 36.5, s * 60, s * 60, 0.4 * s, rng, rows=5, lit=0.72)
        for u in (-0.5, 0, 0.5):
            b.box((u * 2 * W(28), 28.3, s * 62.3), (2.2, 18, 5), "frame")
        for x in (-22, 0, 22):                                                  # lids, flush
            p = V((x, 53 + 4.6, s * (50 + 4.6)))
            d = V((0, 18, -20 * s)).normalized()
            b.box(p, (14, 1.0, 13), "dark", axes=((1, 0, 0), V((1, 0, 0)).cross(d), d)), b.box(p + V((1, 0, 0)).cross(d) * (0.3 if V((1, 0, 0)).cross(d).y > 0 else -0.3), (12.6, 1.0, 11.6), "white", axes=((1, 0, 0), V((1, 0, 0)).cross(d), d))
    tread(b, R, N, -4, 8, 36, rng, {"homes": 1, "more": 0}.get(kind, 0) if seed == 3 else 0, "blue" if kind == "gate" else "white")
    if not BARE:
        b.panes(R, N, 62, 62, -14, 14, 0.5, rng, rows=5, lit=0.5, pitch=5)       # the roof towards the hub: panes along a train's tube
        b.tube((-W(66), 66, 0), (W(66), 66, 0), 4.5, "white", 12, caps=False)
        for s in (1, -1):
            for x in np.arange(-33, 33, 3):
                b.box((x, 67, s * 4.4), (2.0, 1.4, 0.5), "warm")
            if kind != "gate":
                small(b, -32, 32, 19 if s > 0 else -36, 36 if s > 0 else -19, 68, rng, 5, (2, 6))
    return b
kind = lambda i: "gate" if i % 6 == 0 else "homes" if i % 6 == 3 else "more"
for j, k in enumerate(("gate", "homes", "more")):
    t = around(homes(k, j + 2), N, R, Z, only=lambda i: kind(i) == k)
    if j == 0:
        ship.append(t[0]); t = t[1:]
    rest += t
def frame(out, in_, wide):
    b = Bits()
    for x in (-wide / 2, wide / 2):
        for k in range(len(out)):
            e = (k + 1) % len(out)
            b.face([(x, *out[k]), (x, *out[e]), (x, *in_[e]), (x, *in_[k])], "frame")
    for p in (out, in_):
        b.rings([[(x, y, z) for y, z in p] for x in (-wide / 2, wide / 2)], "frame", False)
    return b
b = frame([(-12, -43), (-12, 43), (11, 68.5), (47, 68.5), (70.5, 43), (70.5, -43), (47, -68.5), (11, -68.5)], [(4, -36), (4, 36), (18, 56), (40, 56), (58, 36), (58, -36), (40, -56), (18, -56)], 4.5)
if not BARE:
    for s in (1, -1):
        b.box((0, 28, s * 69), (1.6, 3.2, 1.2), "lamp"), b.box((0, -12.5, s * 30), (1.6, 1.0, 3), "lamp amber")
ship += around(b, N, R, Z, turn=3.75)
b = Bits()                                                                      # eight spokes, slim, each a shaft with lifts
b.rings([[(x, y, z) for x, z in oct_(w, h, c)] for y, w, h, c in ((60, 27, 48, 9), (96, 13, 26, 5), (400, 15, 30, 6), (456, 25, 46, 8))], "white")
if not BARE:
    for s in (1, -1):
        b.box((0, 248, s * 28.4), (7, 290, 1.6), "black"), b.box((s * 14.3, 248, 0), (1.4, 290, 12), "black")
        for y in np.arange(108, 392, 4.1):
            if int(y / 4.1) % 8 < 6:
                strip(b, (0, y, s * (29.6 + 1.0 * (y - 248) / 76)), (1, 0, 0), (0, 0, s), 2, "warm" if int(y) % 7 else "cool")
                strip(b, (s * (15.3 + 0.5 * (y - 248) / 76), y, 0), (0, 0, 1), (s, 0, 0), 5, "warm" if int(y) % 5 else "cool")
    for y in (130, 200, 270, 340):
        w = 13 + 2 * (y - 96) / 304
        b.rings([[(x, q, z) for x, z in oct_(w + 3, 2 * w + 3, 6)] for q in (y - 3, y + 3)], "frame")
        for s in (1, -1):
            b.box((0, y, s * (2 * w + 3.6)), (2.6, 2, 1.2), "lamp")
    b.rings([[(x, q, z) for x, z in oct_(w_, z_, 7)] for q, w_, z_ in ((74, 23, 42), (88, 17.5, 33))], "blue")
rest += around(b, 8, R, Z)
b = Bits()                                                                      # its hub
b.sweep([(-4, -50), (-4, 50), (70, 50), (70, -50)], 150, 16, "hull")
for s in (1, -1):
    f = (lambda l: l) if s > 0 else mirror
    slab(b, f([(-4, 12), (-4, 38), (8, 50), (14, 50)]), 7, "white", 150, 16, -s), slab(b, f([(28, 50), (62, 50)]), 6, "blue", 150, 16, -s)
    if not BARE:
        b.panes(150, 16, 15, 27, s * 50, s * 50, 0.5 * s, rng, rows=3, lit=0.75), b.box((0, 42, s * 57), (2, 2, 1.4), "lamp")
if not BARE:
    b.panes(150, 16, -4, -4, -11, 11, -0.5, rng, rows=5, lit=0.55, pitch=4)
rest += around(b, 16, 150, Z)
# ---- the small ring: broad, with gardens under glass
n, r, z_ = 32, 385.0, -330
b = Bits()
def fields(kind, seed):
    b, rng = Bits(), random.Random(seed)
    b.sweep([(-4, -56), (-4, 56), (10, 72), (36, 72), (46, 62), (46, 50), (8, 44), (8, -44), (46, -50), (46, -62), (36, -72), (10, -72)], r, n, "hull")
    for s in (1, -1):
        f = (lambda l: l) if s > 0 else mirror
        slab(b, f([(-4, 52), (-4, 56), (10, 72), (15, 72)]), 6, "white", r, n, -s)
        slab(b, f([(28, 72), (36, 72), (46, 62), (46, 52)]), 6, "blue" if kind == "gate" else "white", r, n, -s)
        if not BARE:
            b.panes(r, n, 16, 27.5, s * 72, s * 72, 0.4 * s, rng, rows=3, lit=0.7)
            b.panes(r, n, 12, 44, s * 44.6, s * 49.4, -0.3 * s, rng, rows=9, lit=0.5)
            for u in (-0.5, 0, 0.5):
                b.box((u * 2 * (r - 21) * math.tan(math.pi / n), 21.5, s * 74.3), (2.2, 13, 5), "frame")
    tread(b, r, n, -4, 11, 50, rng, 1 if kind == "stores" else 0, "blue" if kind == "gate" else "white")
    return b
which = lambda i: "gate" if i % 8 == 4 else "stores" if i % 8 == 1 else "fields"
for j, k in enumerate(("gate", "fields", "stores")):
    rest += around(fields(k, 4 + j), n, r, z_, only=lambda i: which(i) == k)
GLASS = [(48, 52), (58, 26), (61, 0), (58, -26), (48, -52)]
b, c = Bits(), Bits()
b.sweep(GLASS, r, n, "glass", closed=False)
for (y, z), (y1, z1) in zip(GLASS, GLASS[1:]):
    for u in (-0.5, 0, 0.5):
        w, w1 = ((r - q) * math.tan(math.pi / n) * u for q in (y, y1))
        c.beam((w, y, z), (w1, y1, z1), 0.9, 1.3, "frame", (0, 1, 0))
    w = (r - y) * math.tan(math.pi / n)
    c.beam((-w, y, z), (w, y, z), 1.2, 1.6, "frame", (0, 1, 0))
c.box((0, 59, 0), (58, 0.6, 0.9), "band")
open_ = lambda i: i % 8 != 4
rest += around(b, n, r, z_, only=open_)
if not BARE:
    rest += around(c, n, r, z_, only=open_)
    for j, k in enumerate(("park", "park", "town")):
        rest += around(garden(r, n, 42, 8, 30 + j, k), n, r, z_, only=lambda i: open_(i) and i % 3 == j)
    for i in range(n):
        if open_(i):
            glow((0, 46, 0), 8.0e4, (1.0, 0.90, 0.74), 6, bay(360 * i / n, r, z_))
b = frame([(-12, -59), (-12, 59), (8, 80), (39, 80), (54, 65), (62, 26), (65, 0), (62, -26), (54, -65), (39, -80), (8, -80)], [(4, -50), (4, 50), (14, 68), (34, 68), (44, 54), (57, 24), (60, 0), (57, -24), (44, -54), (34, -68), (14, -68)], 4)
if not BARE:
    for s in (1, -1):
        b.box((0, 22, s * 80.5), (1.5, 3, 1.2), "lamp"), b.box((0, -12.5, s * 40), (1.6, 1, 3), "lamp amber")
rest += around(b, n, r, z_, turn=180 / n)
b = Bits()
b.rings([[(x, y, z) for x, z in oct_(w, h, c)] for y, w, h, c in ((40, 34, 62, 10), (70, 17, 40, 6), (150, 17, 40, 6), (176, 30, 54, 9))], "white")
if not BARE:
    for s in (1, -1):
        b.box((0, 110, s * 40.2), (9, 76, 1.4), "black"), b.box((s * 17.2, 110, 0), (1.4, 76, 30), "black")
        for y in np.arange(76, 146, 4):
            strip(b, (0, y, s * 41.2), (1, 0, 0), (0, 0, s), 3, "warm")
            for z in (-9, 0, 9):
                if rng.random() < 0.8:
                    strip(b, (s * 18.1, y, z), (0, 0, 1), (s, 0, 0), 4, "warm" if rng.random() < 0.85 else "cool")
rest += around(b, 4, r, z_, turn=45)
b = Bits()
b.sweep([(0, -62), (0, 62), (34, 62), (34, -62)], 212, 24, "hull")
for s in (1, -1):
    f = (lambda l: l) if s > 0 else mirror
    slab(b, f([(0, 14), (0, 62), (11, 62)]), 6, "white", 212, 24, -s), slab(b, f([(23, 62), (31, 62)]), 6, "blue", 212, 24, -s)
    if not BARE:
        b.panes(212, 24, 12, 22, s * 62, s * 62, 0.4 * s, rng, rows=3, lit=0.7)
if not BARE:
    b.panes(212, 24, 0, 0, -12, 12, -0.5, rng, rows=6, lit=0.6, pitch=4)
    for s in (1, -1):
        b.box((0, 20, s * 68.5), (2, 2, 1.2), "lamp amber")
rest += around(b, 24, 212, z_)
# ---- what stands still behind: a dock, around which freighters lie with their bows to it; tanks; far behind the reactor between three fins
b = Bits()
Z1 = Z0 + M * STEP
b.turned([(160, Z1), (164, Z1 + 6), (164, Z1 + 16), (90, Z1 + 40), (76, Z1 + 50), (76, 150), (112, 172), (128, 186)], 20, ("white", "white", "grey", "hull", "hull", "grey", "white"))
b.turned([(128, 186), (128, 206)], 20, "blue"), b.turned([(122, 206), (122, 246)], 20, "hull"), b.turned([(128, 206), (122, 206)], 20, "frame"), b.turned([(122, 246), (128, 246), (128, 300), (104, 320), (60, 338), (30, 338)], 20, ("frame", "white", "white", "grey", "hull"))
Zd = 226
DOCKS = [18 + 36 * k for k in range(10)]
if not BARE:
    for a in range(20):                                                         # what else is on its wall: frames, lids, a row of lamps at the edge
        q = Bits()
        q.box((20.2, -1.5, 274), (2.6, 5, 54), "frame")
        for z in (262, 284):
            q.box((0, -0.3, z), (16, 0.9, 13), "dark"), q.box((0, -0.5, z), (14.8, 0.9, 11.8), "grey" if (a + z) % 3 else "white")
        q.box((0, -0.6, 297), (2.2, 1.4, 1.4), "lamp" if a % 2 else "lamp amber")
        b.add(q, bay(9 + 18 * a, 128 * math.cos(math.pi / 20)))
    for d in DOCKS:
        q = Bits()
        q.box((0, -3, 0), (22, 10, 30), "frame", 1.5), q.box((0, -9, 0), (15, 4, 17), "dark"), q.box((0, -8.6, 0), (17, 3, 19), "lamp amber")
        for s in (1, -1):                                                       # two arms hold each ship
            q.beam((s * 14, 0, 0), (s * 14, -46, 0), 5, 4, "frame", (1, 0, 0)), q.box((s * 11.5, -44, 0), (6, 7, 10), "dark"), q.box((s * 14, -47, 0), (2, 2, 2), "lamp")
        b.add(q, bay(d, 128, Zd))
    for k in range(20 * 12):
        a = 2 * math.pi * k / 240
        o = V((math.cos(a), math.sin(a), 0))
        for z in (211, 215, 238, 242):
            if rng.random() < 0.6:
                b.box(o * 122.4 + V((0, 0, z)), (1.8, 0.8, 2.0), "warm" if rng.random() < 0.8 else "cool", axes=(V((0, 0, 1)), o, V((0, 0, 1)).cross(o)))
for k in range(10):                                                             # tanks between dock and boom
    b.ball(V((math.cos(2 * math.pi * k / 10), math.sin(2 * math.pi * k / 10), 0)) * 64 + V((0, 0, 372)), 20, "white", 52)
    b.turned([(20.2, -2), (20.2, 2)], 40, "amber", V((math.cos(2 * math.pi * k / 10), math.sin(2 * math.pi * k / 10), 0)) * 64 + V((0, 0, 372)))
b.add(boom(336, 900, 40)), b.add(reactor(930))
ship.append(b.thing())
for k in range(3):
    rest.append(fin(-300, -40, 520, 850, 0.0, 4).thing(Matrix.Rotation(math.radians(120 * k), 4, "Z") @ Matrix.Diagonal((1, -1, 1, 1))))
there = [k for k in range(10) if k not in (3, 7)]
for k in there:
    m = bay(DOCKS[k], 128 + 53, Zd) @ facing((0, 0, 0), (0, 1, 0), (0, 0, 1))
    rest.append(freighter(k + 1).thing(m))
if not BARE:
    for d in DOCKS:
        for s in (1, -1):
            wash((s * 24, -8, 14), (s * 6, -40, 0), 1.4, (1.0, 0.84, 0.62), m=bay(d, 128, Zd))
    for i in range(0, N, 2):
        m = bay(7.5 * i + 3.75, R, Z)
        for s in (1, -1):
            wash((4, 28, s * 80), (24 * s, 42, s * 66), 0.9, m=m)
    for i in range(0, n, 2):
        m = bay(360 * (i + 0.5) / n, r, z_)
        for s in (1, -1):
            wash((4, 22, s * 90), (22 * s, 33, s * 78), 0.9, m=m)
    for s in (1, -1):                                                           # its name on both flanks of the drum
        a = math.radians(70)
        o, u = V((s * math.sin(a), math.cos(a), 0)), V((-s * math.cos(a), math.sin(a), 0))
        rest += board("KESTREL", on_wall(o * (WALL + 15) + V((0, 0, Z0 + 1.55 * STEP)) - u * 17, (0, 0, -s), u), 128 if False else 118, 34)
FAR = (((-1210, 380, -1760), (10, -10, -60)), 63, (0.115, 0.010))
SHIPS = [seen_at(*FAR, (690, 600), 1480), seen_at(*FAR, (560, 430), 1400)]
to = lambda p, q: facing(p, V(q) - V(p))
rest += copies(fighter(), [to(SHIPS[0], (-60, 0, -600)), to(SHIPS[0] + V((-46, 16, -40)), (-60, 0, -600)), facing((-420, 190, -640), (0.6, -0.1, 0.8)), facing((120, 60, -760), (-0.3, 0.1, -1))])
rest.append(freighter(9).thing(to(SHIPS[1], (-60, 0, -600))))
game_sky(0.9)
idea = "Two rings that turn against each other: gardens and fields in the small one, homes in the large one. Everything heavy stands still behind them."
if os.environ.get("CLOSE"):
    picture("out/draw/kestrel/b_close", ship, rest, title="Kestrel B", length=1200, measures="from 300 m", idea="The dock behind the rings: it stands still, and freighters lie around it with their bows to the wall.", side=False, sun=(-50, 40), eye=((-450, 250, 500), (-30, 30, 170)), fov=66, samples=70)
elif os.environ.get("BEHIND"):
    picture("out/draw/kestrel/b_behind", ship, rest, title="Kestrel B", length=1200, measures="1,230 m across, 1,650 m long", idea="Behind the rings: the dock with its freighters, tanks, and the reactor, far from everybody, between three radiators.", side=False, sun=(38, 34), eye=((-1200, 470, 1750), (20, -20, 180)), fov=65, shift=(0.045, 0.0), samples=90)
else:
    picture("out/draw/kestrel/b", ship, rest, title="Kestrel B", length=1200, measures="1,230 m across, 1,650 m long", idea=idea, sun=(-36, 32), eye=FAR[0], fov=FAR[1], shift=FAR[2], samples=90,
            notes=[(SHIPS[0], "a fighter, 26 m"), (SHIPS[1], "a freighter, 90 m")])
