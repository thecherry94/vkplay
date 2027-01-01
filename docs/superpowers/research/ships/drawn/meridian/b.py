"""Meridian B, second round: a slim, high hull in which people live, and at its sides two hulls with the engines and the hangars, on three beams. Behind the middle hull, between the others, a dock in which a corvette lies."""
import sys; sys.path[:0] = ["out/draw/meridian2"]
from kit import *

rng = random.Random(11)
K = 13.0
step = lambda a: (lambda s: 0 if s < 1.01 else a)
ship = Yard()
r, mid, plate = ship.r, ship.mid, ship.plate

# ================================================================ the middle hull: dark inside, up to eight decks between the armour above and below
core = [Hull([(-336, [(0, 4), (12, 4), (16, 0), (16, -11), (10, -17), (0, -17)]), (-160, [(0, 23), (15, 23), (28, 12), (28, -15), (16, -29), (0, -29)]), (-112, [(0, 25), (15, 25), (30, 14), (30, -16), (17, -31), (0, -31)])]),
        Hull([(-150, [(0, 27), (15, 27), (26, 18), (26, -15), (17, -31), (0, -31)]), (-120, [(0, 27), (15, 27), (35, 18), (35, -17), (17, -33), (0, -33)]), (50, [(0, 28), (15, 28), (35, 18), (35, -17), (17, -34), (0, -34)]), (64, [(0, 22), (15, 22), (35, 15), (35, -17), (17, -34), (0, -34)]), (206, [(0, 22), (15, 22), (35, 15), (35, -17), (17, -34), (0, -34)])])]
c1, c2 = (h.body("dark") for h in core)
one = Hull([(-350, [(0, 10), (K, 10), (20, 5), (20, -3)]), (-160, [(0, 31), (K, 31), (33, 20), (33, 10)]), (-60, [(0, 34), (K, 34), (36, 22), (36, 12)])])
two = Hull([(-170, [(0, 40), (K, 40), (41, 26), (41, 14)]), (212, [(0, 41), (K, 41), (41, 26), (41, 14)])])
low1 = Hull([(-330, [(20, -9), (20, -13), (11, -21), (0, -21)]), (-110, [(34, -15), (34, -21), (18, -36), (0, -36)])])
low2 = Hull([(-130, [(41, -16), (41, -23), (20, -41), (0, -41)]), (206, [(41, -16), (41, -23), (20, -42), (0, -42)])])
plate(one, -350, -244, 0, 3, 6.5, both=False, ends=3, slant0=step(8), slant1=step(8))
H = [ship.well(deck(one, z, 1.56), 11.5, 18, n=2) for z in (-215,)]
plate(one, -237, -100, 0, 3, 6.5, both=False, ends=2.5, slant0=step(8), holes=[q for t in H for q in (t, copy(mirrored(t)))])
ship.gap(core[0], -240.5, 1, 2, 8, 7, 6)
aft = Hull([(40, [(0, 36), (K, 36), (41, 23), (41, 12)]), (212, [(0, 36), (K, 36), (41, 23), (41, 12)])])          # behind the town she steps down
plate(two, -165, 52, 1, 3, 8, slant0=step(36), slant1=step(14), ends=6), plate(aft, 60, 206, 1, 3, 8, slant0=step(14), slant1=step(-10), ends=4, holes=[ship.well(deck(aft, z, 1.5), 13, 18) for z in (96, 118, 140)])
plate(two, -165, 56, 0, 1, 8, both=False, ends=6)
ship.gap(core[1], 56, 1, 2, 14, 8, 7)
plate(low1, -330, -100, 0, 3, 5, "metal", both=False, ends=2)
plate(low2, -128, 30, 0, 3, 6, "metal", both=False, slant0=lambda s: 0 if s < 1.01 else 14, ends=5), plate(low2, 37, 204, 0, 3, 6, "metal", both=False, ends=3)
for z0, z1 in ((-318, -248), (-233, -190)): ship += one.slab(z0, z1, 0, 1, 0.3, 0.5, "orange", whole=True, crease=0)

# ================================================================ what stands on it: armour above, in its shadow a band in which people live, and that twice; ahead it ends like a cliff
hood1 = Hull([(-201, [(0, 45.5), (9, 45.5), (21, 42), (21, 38.5)]), (-172, [(0, 51.5), (11, 51.5), (31, 45.5), (31, 41)]), (26, [(0, 51.5), (11, 51.5), (31, 45.5), (31, 41)]), (62, [(0, 47.5), (11, 47.5), (27, 43), (27, 39.5)])])
hood2 = Hull([(-184, [(0, 60), (7, 60), (13, 58), (13, 56)]), (-168, [(0, 63.5), (8, 63.5), (20.5, 60), (20.5, 57.5)]), (-44, [(0, 63.5), (8, 63.5), (20.5, 60), (20.5, 57.5)]), (-18, [(0, 61), (8, 61), (17, 58.5), (17, 56.5)])])
plate(hood1, -201, 62, 0, 3, 3.0, both=False, ends=2), plate(hood2, -184, -18, 0, 3, 2.2, both=False, ends=1.2)
ship += [under(hood1, -201, 62), under(hood2, -184, -18, 1.2)]
base, bw = terrace(-184, 59, 25, 22, 44, "dark", 13, 8, (0, 0, 0), 0)
ship.append(base)
prow, pw = terrace(-206, -150, 24, 24, 41, "paint", 13, 8, (9, 0, 0.01), 0.4)             # its front: a slanted wall of armour with one band of panes high up, where those off duty look ahead
ship.append(prow)
for i, k in ((0, mid), (1, r)):
    with k.at(pw[i][0] @ moved_to(0, pw[i][2] - 9.6, 0.05)):
        k.box((0.5, 0.1, -0.2), (pw[i][1] - 0.5, 6.7, 0.06), "dark"), k.homes(pw[i][1], 6.6, rng, 0.9, step=2.2, size=(1.8, 1.7), warm=0.7)
for za, zb in ((-164, -88), (-84, -12), (-8, 44)):
    with r.at(frame_of((25.1, 34.2, zb), (0, 0, -1), (0, 1, 0))): r.homes(zb - za, 6.6, rng, 0.6, ribs=12)
for z in np.arange(-166, 46, 17.0): r.rings([[(24, 33, z + d), (24, 44, z + d), (30, 43.5, z + d), (30, 41.5, z + d)] for d in (-0.6, 0.6)], "metal")
with mid.at(bw[4][0] @ moved_to(0, 8.5, 0.05)): mid.homes(bw[4][1], 9.4, rng, 0.8)
with r.at(bw[3][0] @ moved_to(0, 8.5, 0.05)): r.homes(bw[3][1], 9.4, rng, 0.8)
block2, bw2 = terrace(-178, -24, 17, 49, 60, "dark", 8, 5, (0, 0, 0), 0)
ship.append(block2)
for i in (1, 2, 3):
    with r.at(bw2[i][0] @ moved_to(0, 2.5, 0)): r.homes(bw2[i][1], 6.3, rng, 0.7, ribs=12)
with mid.at(bw2[4][0] @ moved_to(0, 2.5, 0)): mid.homes(bw2[4][1], 6.3, rng, 0.8)
prow2, pw2 = terrace(-189, -160, 18, 50, 59, "paint", 9, 5, (5, 0, 0.01), 0.3)
ship.append(prow2)
for i, k in ((0, mid), (1, r)):
    with k.at(pw2[i][0] @ moved_to(0, 4.6, 0.05)): k.box((0.4, 0.0, -0.2), (pw2[i][1] - 0.4, 3.3, 0.06), "dark"), k.homes(pw2[i][1], 3.2, rng, 0.9, step=2.2, size=(1.8, 1.7), warm=0.6)
rail_around(r, -166, 24, 24, 47.8, 10, 6, 0.0)
band, vw = terrace(-176, -146, 10, 63, 66.6, "visor", 4.5, 3, (-1.2, 0, -0.7), 0)
roof_ = Hull([(-182, [(0, 67.6), (5, 67.6), (7, 67.2), (7, 66.4)]), (-173, [(0, 69.2), (6, 69.2), (12.5, 67.8), (12.5, 66.6)]), (-142, [(0, 69.2), (6, 69.2), (12.5, 67.8), (12.5, 66.6)])])
ship.append(band); plate(roof_, -182, -142, 0, 3, 0.9, both=False)
for i in (0, 1, 2, 7, 6):
    f, l, h = vw[i]
    with mid.at(f):
        for x in np.arange(0.4, l - 1.5, 2.2): mid.pane(x, 1.1, 1.9, 1.9, 0.06, rng, True, 0.3)
for s in (1, -1):
    with mid.at(Matrix.Diagonal((s, 1, 1, 1))):
        mid.box((9, 63.7, -167), (23, 65.5, -162), "paint", 0.3), mid.box((12, 65.4, -166.4), (22.2, 67.4, -162.6), "visor"), mid.box((9, 67.3, -167.6), (23.4, 68.0, -161.6), "paint", 0.2)
t, walls = terrace(-128, -92, 7.5, 62.5, 70, "metal", 4, 3, (2, 2, 1.5), 0.2)
ship.append(t)
with mid.at(moved_to(0, 70, -110)): mid.mast(17, 2.2)
for s in (1, -1):
    with mid.at(moved_to(s * 5, 63, -80)): mid.dish(4.0, 52, s * 40)
    with mid.at(frame_of((s * 7.1, 63.7, -110 + s * 5), (0, 0, -s), (0, 1, 0.0))): mid.box((1, 0, -0.3), (9, 5.0, 0.5), "mark", 0.3), mid.box((1.5, 0.5, 0.4), (8.5, 4.5, 0.62), "dark")
with mid.at(moved_to(0, 63, -58)): mid.turned([(4.0, 0), (4.0, 1.2), (3.9, 2.4), (3.1, 4.0), (1.6, 5.0), (0.01, 5.3)], "paint", 16)
for z in (4, 20):
    with r.at(moved_to(7, 50.6, z)): r.machine(6, 5, 8, rng)
ship += hood1.slab(-166, -134, 1.06, 1.95, 0.25, 0.4, "orange", crease=0)
m, l, h = flank(hood1, -166, -134, 1.06, 1.95)
with r.at(m @ moved_to(l / 2, h / 2, 0.3)): r.emblem(10.5)
NZ, NS = -208, 2.50                                                                # her name ahead of the side hulls, where nothing hides it
ship += name_on(one, NZ, NS, 6.0, 0.36)
ship.lamps_over(one, (NZ - 17, NZ, NZ + 17), 2, 5)

# ================================================================ her flanks: a garden walk behind glass where one looks out ahead of the side hulls, homes elsewhere
GZ0, GZ1, GY = -206, -142, -9.0
gx = core[0].at((GZ0 + GZ1) / 2, 2.5).x
p0, p1 = core[0].at(GZ1, 2.5), core[0].at(GZ0, 2.5)
gm = frame_of((p0.x - 0.3, GY, GZ1), (p1.x - p0.x, 0, GZ0 - GZ1), (0, 1, 0))
gl = math.hypot(p1.x - p0.x, GZ1 - GZ0)
t = moved(box((gl / 2, 4.3, -1), (gl, 8.6, 14), "wall"), gm)
cut(c1, [t, mirrored(t)])
with r.at(gm): r.promenade(gl, 8.6, rng, 7.4)
with r.at(gm):
    r.box((-1, -1.0, -1), (gl + 1, 0.0, 1.0), "metal"), r.box((-1, 8.6, -1), (gl + 1, 9.5, 1.0), "metal")
for z0, z1, s0, s1 in ((-324, -248, 2.05, 2.95), (-238, -212, 2.05, 2.95)):
    m, l, h = flank(core[0], z0, z1, s0, s1)
    with r.at(m): r.homes(l, h, rng, 0.55, ribs=13)
m, l, h = wall_of((28.6, GY + 10.2, GZ1), (26.0, GY + 10.2, GZ0), (28.6, GY + 17, GZ1))
for z0, z1 in ((-112, -66), (-12, 42), (100, 152)):
    m, l, h = flank(core[1], z0, z1, 2.05, 2.90)
    with r.at(m): r.homes(l, h, rng, 0.5, ribs=13)
for z0, z1 in ((-62, -16), (46, 96), (156, 204)):
    m, l, h = flank(core[1], z0, z0 + 12, 2.03, 2.97)
    with r.at(m): r.pipes(l, h, rng)

# ================================================================ the trench
floor, high = (lambda z: 22.5), (lambda z: 13)
mid.trench(64, 200, K, floor, high, rng, corridors=(1, 3))

# ================================================================ the side hulls
C, X0, X1 = 101, -19, 22                                                            # their middle; the inner wall and the outer flank from there


def ring(z, u=1.0, d=0.0, sl=0.0):
    return [(x, y, z + sl * (x - X0) / (X1 - X0)) for x, y in ((X0 - d, 24 * u + d), (-3, 24 * u + d), (X1 + d, 13 * u), (X1 + d, -13 * u), (-3, -26 * u - d), (X0 - d, -26 * u - d))]


def cap(z0, z1, off, thick, top=True, u0=1.0, u1=1.0, sl0=30, sl1=30, stuff="paint", crease=0.5):
    """Armour over its upper (or lower) half: the inner wall, the roof, down the outer side to the lip."""
    def q(z, u, sl):
        t, e = thick, off * 0.3
        if top:
            a = [(X0 - off, 6), (X0 - off, 24 * u + off), (-3 + e, 24 * u + off), (X1 + off, 13 * u + off * 0.4), (X1 + off, 13 * u + off * 0.4 - 8)]
            b = [(X0 - off + t, 6), (X0 - off + t, 24 * u + off - t), (-3 + e - t * 0.35, 24 * u + off - t), (X1 + off - t, 13 * u + off * 0.4 - t * 0.6), (X1 + off - t, 13 * u + off * 0.4 - 8)]
        else:
            a = [(X1 + off, -13 * u - off * 0.4 + 5), (X1 + off, -13 * u - off * 0.4), (-3 + e, -26 * u - off), (X0 - off, -26 * u - off), (X0 - off, -8)]
            b = [(X1 + off - t, -13 * u - off * 0.4 + 5), (X1 + off - t, -13 * u - off * 0.4 + t * 0.6), (-3 + e - t * 0.35, -26 * u - off + t), (X0 - off + t, -26 * u - off + t), (X0 - off + t, -8)]
        return [(x, y, z + sl * (x - X0) / (X1 - X0)) for x, y in a + b[::-1]]
    m = Many()
    m.rings([q(z0, u0, sl0), q(z1, u1, sl1)], stuff)
    return solid(m, crease)


side, s_ = [], Kit()                                                               # built around x = 0, moved out at the end
m = Many(); m.rings([ring(-112, 0.82, -4, 10), ring(20, 1, -4), ring(20.5, 1, 0), ring(170, 1, 0), ring(170.5, 1, 4), ring(300, 1, 4)], "dark")
d0 = solid(m)
n1, n2, n3 = cap(-124, 14, 0, 4, u0=0.82, sl0=14), cap(22, 166, 5, 5), cap(174, 300, 10, 5, sl1=-14)
side += [n1, n2, n3, cap(-118, 100, 0, 4, False, 0.82, sl0=14, stuff="metal"), cap(108, 290, 4, 5, False, sl1=-12, stuff="metal")]
side += [cap(24, 34, 5.35, 5.2, stuff="orange", crease=0), cap(35.5, 37, 5.35, 5.2, stuff="edge", crease=0)]
FLANK = lambda z: X1 + (-4 if z < 20 else 0 if z < 170 else 4)
HB = [dict(x=X1 - 4, z=-26, l=58, y0=-8.8, h=14.2, deep=31), dict(x=X1, z=104, l=60, y0=-10.5, h=17, deep=33)]
NOSE = dict(x0=-13, w=29, y0=-8.8, h=14.2, z=-117, deep=60)
cut(d0, [hangar_cut(**q, out=12) for q in HB] + [box((NOSE["x0"] + NOSE["w"] / 2, NOSE["y0"] + NOSE["h"] / 2, NOSE["z"] + NOSE["deep"] / 2), (NOSE["w"], NOSE["h"], NOSE["deep"]), "wall")])
with s_.at(frame_of((NOSE["x0"] + NOSE["w"], NOSE["y0"], NOSE["z"]), (-1, 0, 0), (0, 1, 0))): s_.tunnel(NOSE["w"], NOSE["h"], NOSE["deep"], rng, 1.6, 1.0, back=False, walls=False)
side.append(d0)
on_roof = lambda x, z, y: Matrix.Translation((x, y, z))
H = []
for z in (62, 84, 106, 128):                                                       # four batteries in a row on the roof
    f = on_roof(-11, z, 29)
    w_, l_, deep = 13, 18, 4.3
    H.append(moved(box((0, 3 - deep / 2 - 0.5, 0), (w_, 7 + deep, l_), "bay"), f))
    with s_.at(f @ moved_to(0, -deep, 3.0)): s_.turret(2)
    with s_.at(f):
        for a, b in (((-w_ / 2 - 0.7, -0.4, -l_ / 2 - 0.7), (-w_ / 2, 0.45, l_ / 2 + 0.7)), ((w_ / 2, -0.4, -l_ / 2 - 0.7), (w_ / 2 + 0.7, 0.45, l_ / 2 + 0.7)), ((-w_ / 2, -0.4, -l_ / 2 - 0.7), (w_ / 2, 0.45, -l_ / 2)), ((-w_ / 2, -0.4, l_ / 2), (w_ / 2, 0.45, l_ / 2 + 0.7))): s_.box(a, b, "metal")
cut(n2, H)
cut(d0, [box((FLANK(260) - 4, -2.3, 242 + (i + 0.5) * 6.4), (14, 5.2, 5.4), "bay") for i in range(5)])
with s_.at(frame_of((FLANK(260), -5, 242 + 32), (0, 0, -1), (0, 1, 0))): s_.boats(5, rng)
for z0, z1, y0, y1 in ((36, 70, -11, 8), (138, 168, -11, 8), (278, 297, -12, 11)):
    with s_.at(frame_of((FLANK(z1) + 0.02, y0, z1), (0, 0, -1), (0, 1, 0))): s_.homes(z1 - z0, y1 - y0, rng, 0.5, ribs=12)
for z in (196, 222):
    with s_.at(frame_of((FLANK(z), -0.5, z), (0, 0, -1), (0, 1, 0))): s_.collar(rng, 5.0)
for z0, z1 in ((8, 19), (171, 180)):
    with s_.at(frame_of((FLANK(z0), -12, z1), (0, 0, -1), (0, 1, 0))): s_.pipes(z1 - z0, 21, rng)
with s_.at(on_roof(-11, -62, 24.2 * 0.90) @ turn("X", -1.8)): s_.lids(2, 6)
for z in (208, 236): 
    with s_.at(on_roof(-11, z, 34.05)): s_.vent(13, 22)
# radiators on its inner wall, behind the middle hull: three sheets above each other that stand out to the dock
for y in (17, 4, -9, -22):
    for i in range(4):
        with s_.at(Matrix.Translation((X0 - 9, y, 226 + 20 * i)) @ turn("Z", 90)): s_.radiator(18.5, 13, 0, 5)
# its stern: a mouth higher than wide, two drives above each other


def mouth(z, d, lean=0.0):
    a, b, c = 27 - d, 38 - d, 12 - 0.4 * d
    return [(2 + p, -1 + q, z + lean * q) for p, q in ((-a, b - c * 0.5), (-a + c * 0.5, b), (a - c * 1.3, b), (a, b - c * 1.5), (a, -b + c * 1.5), (a - c * 1.3, -b), (-a + c * 0.5, -b), (-a, -b + c * 0.5))]


cowl = Many()
rings = [mouth(270, 2), mouth(284, 0), mouth(345, 0, 0.12), mouth(345, 3.2, 0.12), mouth(312, 3.2), mouth(312, 4)]
for p, q, stuff in zip(rings, rings[1:], ("paint", "paint", "metal", "bay", "bay")):
    for i in range(8): cowl.face([p[i], q[i], q[(i + 1) % 8], p[(i + 1) % 8]], stuff)
cowl.face(rings[0], "dark"), cowl.face(rings[-1], "bay")
side.append(solid(cowl, 0.5))
s_.rings([mouth(322, -0.35, 0.12), mouth(324, -0.35, 0.12)], "orange", caps=False), s_.rings([mouth(324.6, -0.35, 0.12), mouth(325.4, -0.35, 0.12)], "edge", caps=False)
for y in (16.5, -18.5):
    with s_.at(moved_to(2, y, 0)): s_.engine(16.2, 40, 347, rng)
for x in (-17.5, 21.5):
    with s_.at(moved_to(x, -1, 0)): s_.engine(3.4, 14, 338, rng)
side.append(s_.thing())
for t in side:
    moved(t, Matrix.Translation((C, 0, 0)))
    ship += [t, mirrored(t)]
for x in (C - 17, C + 21): lamp_at("point", (x, 8, 332), (x, 0, 300), 4200, (1.0, 0.80, 0.58), 0.6)
for q in HB: hangar(r, **{**q, "x": q["x"] + C}, rng=rng, ships=2 if q["z"] < 0 else 3, power=1.7)
lamp_at("area", (C + 1.5, 4.2, -88), (C + 1.5, -9, -88), 7000, (1.0, 0.90, 0.76), 18, 44)
for x, z in ((-5.5, -96), (8.5, -78)): craft("harrier", (C + x, -4.2, z), (0, 0, -1), 0, True)
wash(Hull([(-200, [(C + X1 - 4, 20), (C + X1 - 4, -20)]), (20, [(C + X1 - 4, 20), (C + X1 - 4, -20)])]), (-66, 10), r, y=3, s=0, watts=2600, out=4)
wash(Hull([(20, [(C + X1, 20), (C + X1, -20)]), (170, [(C + X1, 20), (C + X1, -20)])]), (46, 60, 146, 160), r, y=7.5, s=0, watts=3000, out=5)
wash(Hull([(170, [(C + X1 + 4, 20), (C + X1 + 4, -20)]), (300, [(C + X1 + 4, 20), (C + X1 + 4, -20)])]), (196, 222, 258, 284), r, y=8.5, s=0, watts=3000, out=5.5)

# ================================================================ three beams: a street for people and freight in a box, a girder ahead of it and one behind, pipes below
for z, l in ((-38, 20), (70, 20), (180, 22)):
    o = lambda x, k=1.0: [(x, 2 + p, z + a) for a, p in chamfered(l / 2 * k, 8.5 * k, 3)]
    b = Many(); b.rings([o(33, 1.25), o(44), o(74), o(86, 1.25)], "paint"); t = solid(b, 0.4)
    ship += [t, mirrored(t)]
    for d in (-1, 1):
        r.girder((34, 2, z + d * (l / 2 + 7)), (84, 2, z + d * (l / 2 + 7)), (0, 1, 0), 9, 8, "metal", 6, 0.55)
        with r.at(frame_of((44 if d > 0 else 74, 1.2, z + d * (l / 2 + 0.05)), (d, 0, 0), (0, 1, 0))):
            for i in range(13): r.pane(0.6 + 2.25 * i, 0, 1.9, 1.7, 0.03, rng, True, 0.85)
        for y, q, stuff in ((-7.5, 0.9, "duct"), (-9.3, 0.6, "copper")): r.tube([(33, y, z + d * 4), (86, y, z + d * 4)], q, stuff, 8)
    for x in (50, 59, 68): r.box((x - 1, -11, z - 7), (x + 1, -5, z + 7), "metal"), r.box((x - 0.5, 10.6, z - 0.5), (x + 0.5, 11.0, z + 0.5), "warm")

# ================================================================ the keel: her water, in vessels between frames, and below them armour
kz0, kz1, kw = -92, 196, 15
ship.append(loft([[(-9, -36, z0), (9, -36, z0), (9, -58, z1), (-9, -58, z1)] for z0, z1 in ((kz0, kz0 + 22), (kz1, kz1 - 10))], "dark"))
ship.append(loft([[(-kw, -56, z0), (kw, -56, z0), (kw - 4, -63, z1), (-kw + 4, -63, z1)] for z0, z1 in ((kz0 + 10, kz0 + 30), (kz1, kz1 - 16))], "metal"))
for i, z in enumerate(np.arange(kz0 + 34, kz1 - 4, 24.0)):
    r.box((0, -57, z - 1.5), (kw + 1.5, -38, z + 1.5), "metal")
    if z + 24 < kz1:
        with r.at(moved_to(kw - 1.5, -48.5, z + 2.6)): r.tank(18.8, 6.4, "mark" if i % 3 else "paint", 3)

for z in np.arange(kz0 + 46, kz1 - 12, 48.0):
    r.box((kw + 1.5, -40.6, z - 0.9), (kw + 6.5, -40.1, z + 0.9), "metal"), r.box((kw + 5.6, -40.9, z - 0.8), (kw + 6.4, -40.6, z + 0.8), "warm")
    lamp_at("spot", (kw + 6, -41.2, z), (kw - 2, -56, z), 3600, (1.0, 0.78, 0.52), 0.5, angle=130)

# ================================================================ the dock between the hulls
t, walls = terrace(196, 216, 33, -30, 33, "dark", 2, 6, (0, 3, 3), 0.5)
ship += [t, c1, c2]
with mid.at(walls[4][0]):                                                          # the gallery that looks down on whoever lies here
    l = walls[4][1]
    with mid.at(moved_to(4, 36, 0.3)): mid.homes(l - 8, 15.8, rng, 0.8, ribs=11)
    with mid.at(moved_to(l / 2, 22, 0)): mid.collar(rng, 6.0)
    mid.box((l / 2 - 10, 30.5, 0), (l / 2 + 10, 34.5, 5), "paint", 0.3)
    for i in range(8): mid.pane(l / 2 - 9 + 2.3 * i, 31.5, 2.0, 1.9, 5.1, rng, True, 0.3)
ship.append(edge_of(194, 219, 34, 33, 2, 6, 1.3))
DOCKED = (0, -5, 303)
for z in (262, 318):                                                               # arms from both sides that hold her
    r.girder((C + X0 - 1, 6, z), (34, 1, z), (0, 1, 0), 7, 7, "metal", 7, 0.5)
    r.box((28.5, -7, z - 5), (35, 6, z + 5), "metal", 0.6), r.box((28.3, -1.0, z - 5.1), (35.2, 0.2, z + 5.1), "yellow"), r.box((31.4, 6, z - 0.5), (32.4, 6.5, z + 0.5), "light")
    r.box((C + X0 - 4, -4, z - 7), (C + X0 + 1, 14, z + 7), "metal", 0.5)
craft("osprey", DOCKED, (0, 0, -1))
for z in (240, 290, 335): lamp_at("spot", (58, 24, z), (10, 0, z), 16000, (1.0, 0.90, 0.76), 1.0, angle=100)

# ================================================================ her bow: one deck of glass below the armour, below it the large ear
with mid.at(frame_of((15, -5.6, -336.2), (-1, 0, 0), (0, 1, 0))):
    mid.box((-1, 0, 0), (31, 0.5, 1.2), "metal"), mid.box((0, 0.5, 0), (30, 4.4, 0.2), "visor")
    for i in range(12): mid.pane(0.9 + 2.35 * i, 1.3, 1.95, 2.3, 0.3, rng, i not in (3, 8), 0.7, "pane" if i % 3 else "pane dim")
    mid.box((3, -9.5, 0), (27, -1, 0.6), "metal", 0.2)
    for i in range(10):
        for j in range(4): mid.box((3.8 + 2.3 * i, -9 + 2.0 * j, 0.6), (5.7 + 2.3 * i, -7.4 + 2.0 * j, 0.75), "dark")
# ================================================================ lamps
wash(core[0], (-310, -285, -260, -226), r, watts=2000), wash(core[1], (-90, 14, 126), r, watts=3000, y=12)
for i in range(2): lamp_at("area", (gx - 3.6, GY + 8.0, -190 + 32 * i), (gx - 4.5, GY, -190 + 32 * i), 4200, (1.0, 0.82, 0.58), 3, 30)
e = m = flank(hood1, -166, -134, 1.06, 1.95)
lamp_at("spot", m[0] @ V((m[1] / 2, -3, 8)), m[0] @ V((m[1] / 2, 12, 0)), 2600, (1.0, 0.92, 0.8), 0.4, angle=120)
for z in (80, 130, 180): lamp_at("point", (0, 33, z), (0, 0, z), 2600, (1.0, 0.72, 0.42), 1.0, mirror=False)
ship += [r.both().thing(), mid.thing()]

T_ = "The flagship of the Watch. Four thousand people live in the slim hull in the middle; engines and hangars stand off at its sides, and a corvette lies in the dock behind it."
finish("meridian_b", ship, (), "Meridian B", T_, {
    "ahead": dict(eye=seen_from(-44, 13, 1560, (-22, -12, 12)), notes=[((-11, 66, -165), "the bridge, above homes"), ((-C - X1, -2, 104), "hangars in the side hulls"), ((-235, -56, -20), "a corvette, 150 m")],
                  ships=[("osprey", (-235, -76, -20), (0.20, 0.02, -1), 8), ("harrier", (-145, -48, -175), (0.25, 0.02, -1), 34), ("harrier", (-168, -54, -148), (0.25, 0.02, -1), 28)]),
    "behind": dict(eye=seen_from(150, 14, 1480, (-4, -10, 40)), ships=[("osprey", (255, -66, 60), (-0.15, 0.02, -1)), ("harrier", (168, -52, 330), (-0.10, 0.02, -1), -24), ("harrier", (192, -58, 304), (-0.10, 0.02, -1), -30)]),
    "stern": dict(eye=((98, 46, 505), (4, 6, 262)), fov=46, sun=(-30, 34), measures=" ", idea="The dock behind the middle hull: a corvette lies there, and the gallery looks down on her.", ships=[("harrier", (24, 52, 345), (-0.25, 0.04, -1), -22)]),
    "close": dict(eye=((178, 33, -262), (56, 20, -153)), fov=58, sun=(-8, 38), measures=" ", idea="From 130 m away: a garden behind glass",
                  ships=[("harrier", (106, -4, -152), (0.06, 0.02, -1), -6)]),
})
