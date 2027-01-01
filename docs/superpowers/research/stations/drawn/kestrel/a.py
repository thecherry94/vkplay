import sys; sys.path[:0] = ["out/draw/kestrel"]
from kit import *
# Kestrel A: one broad wheel. A valley 100 m wide and 3.7 km long under glass, and the harbour, which stands still, is its axle.
N, R = 48, 600.0
ship, rest = [], []
rng = random.Random(4)
HALF = [(-9, 102), (0, 122), (72, 122), (86, 112), (86, 90), (72, 90), (72, 78), (56, 78), (56, 68), (40, 68), (40, 58), (24, 58), (24, 50), (8, 50)]
CORE = HALF + [(y, -z) for y, z in HALF[::-1]]


def rim(kind, seed):
    """One bay of the wheel without what grows in it."""
    b, rng = Bits(), random.Random(seed)
    b.sweep(CORE, R, N, "hull")
    for s in (1, -1):
        f = (lambda l: l) if s > 0 else mirror
        slab(b, f([(-9, 92), (-9, 101), (1, 121.5)]), 7, "white", R, N, -s)
        slab(b, f([(5, 122), (25, 122)]), 6, "white", R, N, -s)
        slab(b, f([(46, 122), (58, 122)]), 6, "blue", R, N, -s)
        slab(b, f([(66, 122), (72, 122), (86, 112), (86, 93)]), 6, "blue" if kind == "gate" else "white", R, N, -s)
        if BARE:
            continue
        b.panes(R, N, 26, 45, s * 122, s * 122, 0.4 * s, rng, rows=6, lit=0.7)
        b.panes(R, N, 59, 65.5, s * 122, s * 122, 0.4 * s, rng, rows=2, lit=0.6)
        w = lambda y: (R - y) * math.tan(math.pi / N)
        for y0, y1, z in ((9, 23, 50), (26, 39, 58), (42, 55, 68), (58, 71, 78), (74, 85, 90)):
            b.panes(R, N, y0, y1, s * z, s * z, -0.3 * s, rng, rows=4, lit=0.6)
        for y, z, d in ((24.3, 54, 7), (40.3, 63, 9), (56.3, 73, 9), (72.3, 84, 11)):     # terraces: green along their edge
            b.box((0, y, s * z), (1.9 * w(y), 0.6, d), "stone")
            for x in np.arange(-w(y) + 4, w(y) - 3, 6.5):
                if rng.random() < 0.7:
                    b.ball((x, y + 2.2, s * (z - d / 2 + 2.2)), rng.uniform(1.6, 2.6), "leaf", 6)
        for u in (-0.5, 0, 0.5):                                                # pillars between the windows
            b.box((u * 2 * w(36), 35.5, s * 124.5), (2.2, 20, 5), "frame")
        if kind in ("works", "stores"):                                                     # below the windows something else: machines in the gap of the armour
            for x, r in ((-22, 7), (0, 7), (22, 7)):
                b.tube((x - 9, 35, s * 124), (x + 9, 35, s * 124), 6.5, "bare", 14)
        x = 16 * s * (1 if seed % 2 else -1)                                    # one lid in the roof over the homes, and its lamp
        b.box((x, 92.2, s * 102), (22, 0.7, 11), "dark"), b.box((x, 92.4, s * 102), (20.6, 0.7, 9.6), "grey"), b.box((-x, 92.6, s * 102), (1.6, 1.0, 1.6), "lamp")
    tread(b, R, N, -9, 15, 88, rng, {"works": -1, "stores": 1}.get(kind, 0), "blue" if kind == "gate" else "white")
    return b


kind = lambda i: "gate" if i % 8 == 0 else "works" if i % 8 == 3 else "stores" if i % 8 == 6 else "homes" if i % 2 else "more"
for j, k in enumerate(("gate", "works", "stores", "homes", "more")):
    t = around(rim(k, j + 1), N, R, only=lambda i: kind(i) == k)
    if j == 0:
        ship.append(t[0]); rest += t[1:]
    else:
        rest += t
GLASS = [(88, 92), (102, 56), (108, 18), (108, -18), (102, -56), (88, -92)]
b = Bits()                                                                      # the roof
b.sweep(GLASS, R, N, "glass", closed=False)
bars = Bits()
if not BARE:
    for (y, z), (y1, z1) in zip(GLASS, GLASS[1:]):
        for u in (-0.5, 0, 0.5):
            w, w1 = ((R - q) * math.tan(math.pi / N) * u for q in (y, y1))
            bars.beam((w, y, z), (w1, y1, z1), 0.9, 1.4, "frame", (0, 1, 0))
        w = (R - y) * math.tan(math.pi / N)
        bars.beam((-w, y, z), (w, y, z), 1.3, 1.8, "frame", (0, 1, 0))
    for z in (-16, 16):
        bars.box((0, 106.2, z), (66, 0.6, 0.9), "band")
open_ = lambda i: i % 8 != 0
rest += around(b, N, R, only=open_)
if not BARE:
    rest += around(bars, N, R, only=open_)
    for j, k in enumerate(("park", "town", "park", "town", "town")):
        rest += around(garden(R, N, 50, 8, 20 + j, k), N, R, only=lambda i: open_(i) and i % 8 in ((1,), (2, 6), (4, 7), (3,), (5,))[j])
    for i in range(N):
        if open_(i):
            glow((0, 88, 0), 3.0e5, (1.0, 0.90, 0.74), 8, bay(360 * i / N, R))
# the frames between the bays
OUT_ = [(-18.5, 103), (-2, 130.5), (74, 130.5), (95, 116), (95, 92), (105, 58), (111, 18)]
IN_ = [(4, 94), (14, 114), (66, 114), (80, 106), (82, 91), (98, 56), (105, 17)]
OUT_, IN_ = (q + [(y, -z) for y, z in q[::-1]] for q in (OUT_, IN_))
b = Bits()
for x in (-2.5, 2.5):
    for k in range(len(OUT_)):
        q = lambda p, i: (x, *p[i % len(p)])
        b.face([q(OUT_, k), q(OUT_, k + 1), q(IN_, k + 1), q(IN_, k)], "frame")
for p in (OUT_, IN_):
    b.rings([[(x, y, z) for y, z in p] for x in (-2.5, 2.5)], "frame", False)
if not BARE:
    for s in (1, -1):
        b.box((0, 36, s * 131), (1.6, 4.0, 1.2), "lamp"), b.box((0, -19.5, s * 60), (1.6, 1.0, 3.0), "lamp amber")
ship += around(b, N, R, turn=3.75)
if not BARE:
    for i in range(0, N, 2):
        m = bay(7.5 * i + 3.75, R)
        for s in (1, -1):
            wash((3, 36, s * 146), (26 * s, 50, s * 128), 0.9, m=m)
        wash((0, -30, 40), (22, -17, 20), 0.7, m=m)
# ---- six spokes: each two shafts and what joins them; a house where they end
b = Bits()
for s in (1, -1):
    z = s * 66
    b.rings([[(x, y, z + q) for x, q in oct_(*w)] for y, *w in ((92, 28, 34, 8), (126, 15, 18, 5), (344, 14, 17, 5), (378, 22, 27, 6))], "white")
    if not BARE:
        for t in (1, -1):                                                       # lifts behind a strip of panes
            b.box((t * 14.7, 235, z), (1.2, 214, 9), "black"), b.box((0, 235, z + s * 17.7), (8, 214, 1.2), "black")
            for y in np.arange(132, 342, 4.2):
                if int(y / 4.2) % 7 < 5:
                    strip(b, (t * 15.4, y, z), (0, 0, 1), (t, 0, 0), 4, "warm" if int(y) % 5 else "cool")
                    strip(b, (0, y, z + s * 18.4), (1, 0, 0), (0, 0, s), 3, "warm" if int(y) % 7 else "cool")
ys = (140, 190, 240, 290, 338)
for y in ys:
    b.box((0, y, 0), (17, 13, 100), "grey", 2)
    for s in (1, -1):
        b.rings([[(x, h, s * 66 + q) for x, q in oct_(18.5, 21.5, 6)] for h in (y - 4, y + 4)], "frame")
        if not BARE:
            b.box((0, y, s * 88.2), (3, 2, 1.2), "lamp red" if y == 240 else "lamp")
for i, (p, q) in enumerate(zip(ys, ys[1:])):
    for w in (1, -1):
        b.beam((w * 4, p + 6, -46 * (-1) ** i * w), (w * 4, q - 6, 46 * (-1) ** i * w), 4, 4, "frame", (1, 0, 0))
b.box((0, 93, 0), (64, 18, 184), "white", 5)
b.box((0, 109, 0), (50, 16, 150), "grey", 5)
if not BARE:
    for t in (1, -1):
        for y in (105, 109, 113):
            b.lights((t * (25.3 - (y - 101) * 0.31), y, -66), (t * (25.3 - (y - 101) * 0.31), y, 66), 4.1, (0.4, 1.5, 2.0), "warm")
rest += around(b, 6, R)
# ---- the hub that turns: a broad collar around the harbour
n, H_ = 24, 236
b = Bits()
b.sweep([(0, -92), (0, 92), (54, 92), (54, -92)], H_, n, "hull")
for s in (1, -1):
    f = (lambda l: l) if s > 0 else mirror
    slab(b, f([(0, 34), (0, 92), (12, 98), (18, 98)]), 6, "white", H_, n, -s)
    slab(b, f([(31, 92), (52, 92)]), 6, "blue", H_, n, -s)
    if not BARE:
        b.panes(H_, n, 18, 31, s * 92, s * 92, 0.4 * s, rng, rows=4, lit=0.75)
        b.box((0, 40, s * 99), (2.2, 2.2, 1.6), "lamp")
if not BARE:
    b.panes(H_, n, 0, 0, -31, 31, -0.5, rng, rows=14, lit=0.5, pitch=4)
    b.box((27, -3, 0), (3, 8, 192), "frame")
rest += around(b, n, H_, turn=7.5)
# ---- the harbour: it stands still
Z0 = -430.0
PART = {0: "plain", 1: "windows", 2: "trench", 3: "lid"}
def what(i, k):
    if i in (5, 19) and 0 < k < 4:
        return "plain"
    if k == 0:
        return "plain"
    return PART[(i * 5 + k * 3 + i // 5) % 4] if (i + k) % 3 else "plain"
t = drum(Z0, 8, what); ship.append(t[0]); rest += t[1:]
rest += mouth(Z0)
# ---- what stands still behind: rooms, stores, and far away the reactor with its radiators
b = Bits()
Z1 = Z0 + 8 * STEP
b.turned([(160, Z1), (190, Z1 + 8), (190, Z1 + 26)], 24, "white"); b.turned([(182, Z1 + 26), (182, Z1 + 44)], 24, "hull"); b.turned([(190, Z1 + 44), (190, Z1 + 70), (150, Z1 + 96), (70, Z1 + 120), (70, Z1 + 150), (30, Z1 + 150)], 24, ("white", "white", "grey", "hull", "white"))
if not BARE:
    for k in range(24 * 14):
        if rng.random() < 0.66:
            a = 2 * math.pi * k / (24 * 14)
            o = V((math.cos(a), math.sin(a), 0))
            for z in (30, 34, 38):
                b.box(o * 183 + V((0, 0, Z1 + z)), (1.6, 0.8, 1.9), "warm", axes=(V((0, 0, 1)), o, V((0, 0, 1)).cross(o)))
Z2 = Z1 + 150
b.add(boom(Z2, 790)), b.add(reactor(820))
ship.append(b.thing())
for k in range(8):
    a = math.pi * (k + 0.5) / 4
    rest.append(tank(18, 104).thing(Matrix.Translation((math.cos(a) * 54, math.sin(a) * 54, Z2 + 66))))
for d in (90, 270):
    rest.append(fin(-380, -44, 480, 720, 0.0, 4).thing(Matrix.Rotation(math.radians(d), 4, "Z") @ Matrix.Diagonal((1, -1, 1, 1)) @ Matrix.Translation((0, 0, 0))))
# ---- a quay at each side of the harbour
for s in (1, -1):
    rest.append(quay(262, 78, 3 + s, (-66, 62), side=s).thing(Matrix.Translation((s * 169, 0, -272))))
ships = [(1, -66), (1, 62), (-1, -66), (-1, 62)]
for j, (s, z) in enumerate(ships):
    rest.append(freighter(j + 1).thing(facing((s * (169 + 78 + 21), -4, -272 + z), (0, 0, -1))))
FAR = (((-1200, 380, -1660), (-20, -20, -60)), 64, (0.125, 0.012))
SHIPS = [seen_at(*FAR, (690, 600), 1480), seen_at(*FAR, (560, 430), 1400)]
to = lambda p, q: facing(p, V(q) - V(p))
rest += copies(fighter(), [to(SHIPS[0], (-60, 0, -430)), to(SHIPS[0] + V((-46, 16, -40)), (-60, 0, -430)), facing((-330, 190, -470), (0.6, -0.1, 0.8)), facing((120, 60, -560), (-0.3, 0.1, -1)), facing((-222, -352, -26), (-0.8, 0.5, 0.15))])
if not BARE:
    for k in range(6):                                                          # the number of each spoke, on the outer side
        for z in (-52, 52):
            rest.append(words(str(k + 1), 32, bay(60 * k, R) @ Matrix.Translation((0, -18.2, 0)) @ on_wall((0, 0, z - 16), (1, 0, 0), (0, 0, 1)), "frame", 0.6))
    for s in (1, -1):                                                           # its name on both flanks of the drum
        a = math.radians(70)
        o, u = V((s * math.sin(a), math.cos(a), 0)), V((-s * math.cos(a), math.sin(a), 0))
        rest += board("KESTREL", on_wall(o * (WALL + 15) + V((0, 0, Z0 + 2.3 * STEP)) - u * 17, (0, 0, -s), u), 128 if True else 118, 34)
rest.append(freighter(9).thing(to(SHIPS[1], (-60, 0, -430))))
game_sky(0.9)
close = os.environ.get("CLOSE")
idea = "One broad wheel. Inside its rim lies a valley under glass, 100 m wide and 3.7 km long; the harbour stands still and is its axle."
if close:
    picture("out/draw/kestrel/a_close", ship, rest, title="Kestrel A", length=1200, measures="from 300 m", idea="Over the valley: homes in terraces at both sides, parks and streets between them.", side=False, sun=(-66, 60), eye=((-45, -414, -62), (-365, -292, 6)), fov=70, samples=64,
            notes=[((-222, -352, -26), "a fighter, 26 m")])
elif os.environ.get("BEHIND"):
    picture("out/draw/kestrel/a_behind", ship, rest, title="Kestrel A", length=1200, measures="1,240 m across, 1,370 m long", idea="Behind the wheel: stores that stand still, tanks, and the reactor, far from everybody, between its radiators.", side=False, sun=(38, 34), eye=((-1150, 470, 1560), (20, -20, 130)), fov=66, shift=(0.055, 0.005), samples=90,
            notes=[((-262, -2, -330), "freighters at a quay")])
else:
    picture("out/draw/kestrel/a", ship, rest, title="Kestrel A", length=1200, measures="1,240 m across, 1,370 m long", idea=idea, sun=(-36, 32), eye=FAR[0], fov=FAR[1], shift=FAR[2], samples=90,
            notes=[(SHIPS[0], "a fighter, 26 m"), (SHIPS[1], "a freighter, 90 m")])
