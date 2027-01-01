"""Meridian A, second round: one long hull that widens to the stern in three layers; on it, a third of the way aft, a town in terraces; below it a keel out of which her fighters start; at the stern four drives and between them a dock one can fly into."""
import sys; sys.path[:0] = ["out/draw/meridian2"]
from kit import *

rng = random.Random(7)
K = 15.0                                                                       # half the trench
step = lambda a: (lambda s: 0 if s < 1.01 else a)
ship, r, mid = [], Kit(), Kit()                                                # r: the right side, mirrored at the end; mid: what stands in the middle

# ================================================================ the hull inside, dark: between the armour above and below one sees up to nine decks of it
core = [Hull([(-334, [(0, 5), (14, 5), (22, 0), (22, -11), (11, -18), (0, -18)]), (-110, [(0, 18), (18, 18), (54, 6), (54, -14), (24, -28), (0, -28)]), (-56, [(0, 20), (18, 20), (58, 8), (58, -15), (26, -30), (0, -30)])]),
        Hull([(-100, [(0, 24), (18, 24), (58, 9), (58, -15), (30, -31), (0, -31)]), (-86, [(0, 24), (18, 24), (68, 11), (68, -15), (30, -34), (0, -34)]), (118, [(0, 28), (18, 28), (80, 14), (80, -16), (34, -39), (0, -39)])]),
        Hull([(102, [(0, 32), (18, 32), (80, 15), (80, -16), (40, -40), (0, -40)]), (118, [(0, 32), (18, 32), (94, 17), (94, -16), (40, -41), (0, -41)]), (240, [(0, 32), (18, 32), (96, 17), (96, -16), (40, -41), (0, -41)]), (318, [(0, 27), (18, 27), (88, 14), (88, -14), (38, -34), (0, -34)])])]
c1, c2, c3 = (h.body("dark") for h in core)
# ================================================================ armour: above light, below middle grey
one = Hull([(-350, [(0, 11), (K, 11), (27, 5), (27, -3)]), (-110, [(0, 28), (K, 28), (60, 11), (60, 4)]), (-40, [(0, 31), (K, 31), (66, 14), (66, 7)])])
two = Hull([(-140, [(0, 37), (K, 37), (75, 18), (75, 8)]), (130, [(0, 42), (K, 42), (86, 21), (86, 11)])])
three = Hull([(50, [(0, 50), (K, 50), (101, 24), (101, 13)]), (240, [(0, 50), (K, 50), (104, 25), (104, 14)]), (330, [(0, 42), (K, 42), (93, 21), (93, 12)])])
low1 = Hull([(-326, [(26, -8), (26, -12), (14, -21), (0, -21)]), (-110, [(60, -14), (60, -19), (26, -33), (0, -33)]), (-40, [(67, -15), (67, -20), (28, -37), (0, -37)])])
low2 = Hull([(-130, [(75, -15), (75, -21), (33, -38), (0, -38)]), (110, [(87, -16), (87, -22), (38, -44), (0, -44)])])
low3 = Hull([(60, [(101, -17), (101, -24), (46, -48), (0, -48)]), (240, [(104, -17), (104, -24), (46, -48), (0, -48)]), (326, [(94, -15), (94, -20), (40, -40), (0, -40)])])


def plate(h, z0, z1, s0, s1, thick, stuff="paint", holes=(), off=0.0, both=True, **how):
    t, = h.slab(z0, z1, s0, s1, off, thick, stuff, both=False, whole=not both, **how)
    if holes:
        cut(t, list(holes))
    ship.append(t)
    if both:
        ship.append(mirrored(t))


def wells(h, places, w=15.0, l=19.0, deep=4.4):
    """Compartments in the armour, and a battery in each."""
    made = []
    for z, s in places:
        f = deck(h, z, s)
        t = box((0, 3 - deep / 2 - 0.5, 0), (w, 7 + deep, l), "bay")
        made.append(moved(t, f))
        with r.at(f):
            for a, b in (((-w / 2 - 0.7, -0.4, -l / 2 - 0.7), (-w / 2, 0.45, l / 2 + 0.7)), ((w / 2, -0.4, -l / 2 - 0.7), (w / 2 + 0.7, 0.45, l / 2 + 0.7)), ((-w / 2, -0.4, -l / 2 - 0.7), (w / 2, 0.45, -l / 2)), ((-w / 2, -0.4, l / 2), (w / 2, 0.45, l / 2 + 0.7))):
                r.box(a, b, "metal")
        with r.at(f @ moved_to(0, -deep, 3.2)):
            r.turret()
            for s_ in (-1, 1):
                r.box((s_ * 6.5 - 0.5, -0.3, -11), (s_ * 6.5 + 0.5, 1.4, 5), "duct", 0.1), r.box((s_ * 6.6 - 0.15, 2.2, -2.3), (s_ * 6.6 + 0.15, 2.5, -1.7), "warm")
    return made


def gap(h, upper, z, s0, s1, slant, wide, below):
    """Between two slabs: ribs over the gap and pipes that run down in it, on the dark hull h."""
    frac = lambda s: (s - s0) / (s1 - s0)
    line = lambda dz, off, a, b: [h.at(z + dz + slant * frac(s), s, off) for s in np.linspace(a, b, 5)]
    for dz, off, q, stuff in ((-wide * 0.30, 1.0, 0.7, "duct"), (-wide * 0.05, 0.9, 0.5, "copper"), (wide * 0.13, 0.9, 0.5, "steel"), (wide * 0.34, 1.0, 0.6, "duct")):
        r.tube(line(dz, off, s0 + 0.03, s1 - 0.02), q, stuff, 8)
    for s in np.linspace(s0 + 0.08, s1 - 0.06, 8):
        with r.at(deck(h, z + slant * frac(s), s)):
            r.box((-0.7, -0.5, -wide * 0.8), (0.7, below * 0.55, wide * 0.8), "metal", 0.15), r.box((-0.25, below * 0.56, -0.25), (0.25, below * 0.62, 0.25), "light")


# ---- the first layer: two lengths, a notch in her bow with the long ears in it
notch = prism_y([(-9, -362), (9, -362), (9, -330), (5, -322), (-5, -322), (-9, -330)], -10, 20, "bay")
plate(one, -350, -236, 0, 3, 7, holes=[notch], both=False, ends=3, slant0=step(9), slant1=step(10))
plate(one, -229, -60, 0, 3, 7, holes=(lambda q: q + [copy(mirrored(t)) for t in q])(wells(one, ((-206, 1.50), (-182, 1.46), (-158, 1.42)))), both=False, ends=2.5, slant0=step(10))
gap(core[0], one, -232, 1, 2, 10, 7, 7)
# ---- the second: one great quiet slab a side that carries her name, and a shorter one behind it
plate(two, -140, -32, 1, 3, 9, slant0=step(46), slant1=step(30), ends=7)
plate(two, -25, 80, 1, 3, 9, slant0=step(30), slant1=step(42), ends=4, holes=wells(two, ((4, 1.30), (27, 1.30))))
plate(two, -140, -28, 0, 1, 9, both=False, ends=7)
gap(core[1], two, -28.5, 1, 2, 30, 7, 9)
# ---- the third
plate(three, 52, 180, 1, 3, 10, slant0=step(58), slant1=step(18), ends=8, holes=wells(three, ((98, 1.24), (121, 1.24), (144, 1.24), (167, 1.24))))
plate(three, 188, 316, 1, 3, 10, slant0=step(18), slant1=step(-22), ends=5)
gap(core[2], three, 184, 1, 2, 18, 8, 10)
# ---- below
plate(low1, -326, -60, 0, 3, 5, "metal", both=False, ends=2)
plate(low2, -112, 18, 0, 3, 7, "metal", both=False, slant0=lambda s: 0 if s < 1.01 else 16, ends=6)
plate(low2, 25, 122, 0, 3, 7, "metal", both=False, ends=3)
plate(low3, 82, 190, 0, 3, 8, "metal", both=False, slant0=lambda s: 0 if s < 1.01 else 16, ends=7)
plate(low3, 198, 300, 0, 3, 8, "metal", both=False, ends=4)

with r.at(deck(one, -270, 1.5)): r.lids(2, 5)                                  # missiles, in the quiet of her bow
for z in (214, 250, 286):
    with r.at(deck(three, z, 1.68)): r.vent(15, 15)
# ================================================================ paint
blue = lambda h, z0, z1, **how: ship.extend(h.slab(z0, z1, 0, 1, 0.3, 0.5, "orange", whole=True, crease=0, **how))
blue(one, -318, -240), blue(one, -226, -142)
ship += three.slab(84, 112, 1, 3, 0.3, 0.5, "orange", slant0=step(58), slant1=step(58), crease=0) if False else []
for h, z, s0, s1, sl in ((three, 58, 1.0, 3, 58),):                            # a blue edge along the third layer, a thin orange line behind it
    ship += h.slab(z, z + 11, s0, s1, 0.3, 0.5, "orange", slant0=step(sl), slant1=step(sl), crease=0)
    ship += h.slab(z + 12.5, z + 14, s0, s1, 0.3, 0.5, "edge", slant0=step(sl), slant1=step(sl), crease=0)

# ================================================================ her flanks between the armour, from the bow to the stern
m, l, h = flank(core[0], -322, -240, 2.05, 2.95)
with r.at(m): r.homes(l, h, rng, 0.55, ribs=14)
m, l, h = flank(core[0], -222, -152, 2.05, 2.95)
with r.at(m): r.homes(l, h, rng, 0.6, ribs=14)
# boats: six niches
BOATS, PITCH = 6, 6.4
bz = -128
p0, p1 = core[0].at(bz + 20, 2.5), core[0].at(bz - 20, 2.5)
bm = frame_of(core[0].at(bz + BOATS * PITCH / 2, 2) + V((0, -11.5, 0)), p1 - p0, (0, 1, 0))
cut(c1, [q for i in range(BOATS) for t in [moved(box(((i + 0.5) * PITCH, 2.7, -4), (PITCH - 1.0, 5.2, 14)), bm)] for q in (t, mirrored(t))])
with r.at(bm): r.boats(BOATS, rng, PITCH)
# the first hangar, below her name
H1 = dict(x=core[1].at(-34, 2.5).x, z=-36, l=62, y0=-13.5, h=16.5, deep=46)
# the second and the third
H2 = dict(x=core[2].at(150, 2.5).x, z=150, l=62, y0=-14, h=18, deep=52)
for body_, h in ((c2, H1), (c3, H2)):
    t = hangar_cut(**h)
    cut(body_, [t, mirrored(t)])
m, l, h = wall_of(V((core[1].at(98, 2.5).x, -14.5, 98)), V((core[1].at(24, 2.5).x, -14.5, 24)), V((core[1].at(98, 2.5).x, 7.5, 98)))
with r.at(m): r.homes(l, h, rng, 0.5, ribs=12.4)
# collars for ships of ours, one behind the first hangar, two before the third layer's end
for hull, z, y in ((core[1], 10, -3.0), (core[2], 206, -1.0), (core[2], 228, -1.0)):
    with r.at(frame_of((hull.at(z, 2.5).x, y, z), (0, 0, -1), (0, 1, 0))): r.collar(rng, 5.0)
m, l, h = flank(core[2], 242, 300, 2.05, 2.95)
with r.at(m): r.homes(l, h, rng, 0.5, ribs=14.5)
with r.at(flank(core[1], -84, -70, 2, 3)[0]): r.homes(14, 23, rng, 0.6)

# ================================================================ the town on her back, built as the ship is: armour above, below it in its shadow a band in which people live, and that twice
hood1 = Hull([(-214, [(0, 23.5), (9, 23.5), (16, 21), (16, 17)]), (-150, [(0, 45), (12, 45), (34, 39), (34, 32)]), (-128, [(0, 51.5), (13, 51.5), (38, 45), (38, 41)]), (16, [(0, 52.5), (13, 52.5), (39, 46.5), (39, 42.5)]), (46, [(0, 49), (13, 49), (33, 44), (33, 41)])])
hood2 = Hull([(-152, [(0, 61), (7, 61), (13, 59.5), (13, 57.8)]), (-130, [(0, 65), (9, 65), (23, 61.5), (23, 59)]), (-26, [(0, 65), (9, 65), (23, 61.5), (23, 59)]), (-4, [(0, 62.5), (9, 62.5), (19, 59.8), (19, 57.8)])])
plate(hood1, -214, 46, 0, 3, 3.0, both=False, ends=2), plate(hood2, -152, -4, 0, 3, 2.2, both=False, ends=1.2)
ship += [under(hood1, -214, 46), under(hood2, -152, -4, 1.2)]
ship += hood1.slab(-206, -152, 0, 1, 0.3, 0.5, "orange", whole=True, crease=0)
inner, iw = terrace(-137, 43, 27.5, 18, 43, "dark", 10, 8, (0, 0, 0), 0)
ship.append(inner)
GZ0, GZ1, GW, GY = -84, -16, 34.5, 33.6                                            # the walk behind glass: seventy metres a side, and no more
up = [box((s * 31, GY - 2.5, (GZ0 + GZ1) / 2), (7, 5, GZ1 - GZ0 + 3), "metal") for s in (1, -1)]
ship += up
with r.at(frame_of((GW, GY, GZ1), (0, 0, -1), (0, 1, 0))): r.promenade(GZ1 - GZ0, 8.2, rng, 6.5)
for za, zb in ((-130, GZ0 - 3), (GZ1 + 3, 26)):                                    # homes ahead of it and behind it
    with r.at(frame_of((27.6, 32.5, zb), (0, 0, -1), (0, 1, 0))): r.homes(zb - za, 9.4, rng, 0.6, ribs=12)
for z in np.arange(-130, 34, 17.0):                                                # what carries the armour over them
    if not GZ0 - 2 < z < GZ1 + 2: r.rings([[(27, 33, z + d), (27, 44, z + d), (37, 43.5, z + d), (37, 41.5, z + d)] for d in (-0.6, 0.6)], "metal")
with mid.at(iw[4][0] @ moved_to(0, 14.5, 0.05)): mid.homes(iw[4][1], 9.4, rng, 0.8)
with r.at(iw[3][0] @ moved_to(0, 14.5, 0.05)): r.homes(iw[3][1], 9.4, rng, 0.8)
block2, bw2 = terrace(-144, -10, 19.5, 50, 61, "dark", 9, 5, (0, 0, 0), 0)
ship.append(block2)
for i in (1, 2, 3):
    with r.at(bw2[i][0] @ moved_to(0, 2.6, 0)): r.homes(bw2[i][1], 6.3, rng, 0.7, ribs=12)
with mid.at(bw2[4][0] @ moved_to(0, 2.6, 0)): mid.homes(bw2[4][1], 6.3, rng, 0.8)
prow2, pw2 = terrace(-158, -126, 20, 48, 60.5, "paint", 10, 5, (7, 0, 0.01), 0.3)                        # its front: slanted armour with one band of panes
ship.append(prow2)
for i, k in ((0, mid), (1, r)):
    with k.at(pw2[i][0] @ moved_to(0, pw2[i][2] - 4.4, 0.05)): k.box((0.4, 0.0, -0.2), (pw2[i][1] - 0.4, 3.3, 0.06), "dark"), k.homes(pw2[i][1], 3.2, rng, 0.9, step=2.2, size=(1.8, 1.7), warm=0.6)
rail_around(r, -126, 8, 30, 47.6, 12, 6, 0.0)
# the bridge: one band of panes below an edge, and a short wing to each side from which one sees along her flanks
band, vw = terrace(-139, -106, 10.5, 64.5, 68.0, "visor", 5.0, 3, (-1.2, 0, -0.7), 0)
roof_ = Hull([(-146, [(0, 69), (6, 69), (8, 68.6), (8, 67.9)]), (-136, [(0, 70.6), (7, 70.6), (13, 69.2), (13, 68.0)]), (-102, [(0, 70.6), (7, 70.6), (13, 69.2), (13, 68.0)])])
ship.append(band); plate(roof_, -146, -102, 0, 3, 0.9, both=False)
for i in (0, 1, 2, 7, 6):
    f, l, h = vw[i]
    with mid.at(f):
        for x in np.arange(0.4, l - 1.5, 2.2): mid.pane(x, 1.0, 1.9, 1.9, 0.06, rng, True, 0.3)
for s in (1, -1):
    with mid.at(Matrix.Diagonal((s, 1, 1, 1))):
        mid.box((9, 65.2, -129), (24, 67.0, -124), "paint", 0.3), mid.box((12, 66.9, -128.4), (23.2, 68.9, -124.6), "visor"), mid.box((9, 68.8, -129.6), (24.4, 69.5, -123.6), "paint", 0.2)
# behind it the mast house, ears and eyes
t, walls = terrace(-92, -58, 8, 64, 72, "metal", 4, 3, (2, 2, 1.5), 0.2)
ship.append(t)
with mid.at(moved_to(0, 72, -75)): mid.mast(17, 2.2)
for s in (1, -1):
    with mid.at(moved_to(s * 5.5, 64.4, -48)): mid.dish(4.2, 52, s * 40)
    with mid.at(frame_of((s * 7.6, 65.2, -75 + s * 5), (0, 0, -s), (0, 1, 0.0))): mid.box((1, 0, -0.3), (9, 5.2, 0.5), "mark", 0.3), mid.box((1.5, 0.5, 0.4), (8.5, 4.7, 0.62), "dark")
with mid.at(moved_to(0, 64.5, -26)): mid.turned([(4.2, 0), (4.2, 1.2), (4.1, 2.4), (3.3, 4.2), (1.7, 5.2), (0.01, 5.5)], "mark", 16)
for z in (4, 17):
    with r.at(moved_to(8, 51.6, z)): r.machine(6, 5, 8, rng)
pw = {2: flank(hood1, -120, -90, 1.1, 1.95)}
# her emblem on the blue, and her name on the quiet slab below it
ship += hood1.slab(-122, -88, 1.06, 1.97, 0.25, 0.4, "orange", crease=0)
with r.at(pw[2][0] @ moved_to(pw[2][1] * 0.5, pw[2][2] * 0.5, 0.3)): r.emblem(13)
NZ, NS = -44, 2.52                                                                 # painted on the edge of the armour above the hangar, lit from above
ship += name_on(two, NZ, NS, 6.6, 0.36)

# ================================================================ the trench behind it
floor = lambda z: 26 if z < 60 else 28 if z < 110 else 32
high = lambda z: 14 if z < 60 else 19 if z < 110 else 17
r_ = mid.trench(26, 108, K, floor, high, rng, corridors=(1,)), mid.trench(112, 308, K, floor, high, rng, corridors=(2, 5))
# radiators: a field of long fins a side, over the reactors, where the drives begin
with r.at(deck(three, 253, 1.24)): r.comb(92, 7, 4.8, 6.0)

# ================================================================ the keel: two tubes through which her fighters start, and the water of four thousand people
kz0, kz1, kw = -96, 262, 21
keel = loft([[(-kw, -30, kz0 + 2), (kw, -30, kz0 + 2), (kw, -48, kz0 + 20), (kw - 5, -54, kz0 + 26), (-kw + 5, -54, kz0 + 26), (-kw, -48, kz0 + 20)], [(-kw, -30, kz1 + 14), (kw, -30, kz1 + 14), (kw, -48, kz1), (kw - 5, -54, kz1 - 5), (-kw + 5, -54, kz1 - 5), (-kw, -48, kz1)]], "dark")
foot_ = loft([[(-kw - 1, -57, kz0 + 10), (kw + 1, -57, kz0 + 10), (kw - 4, -65, kz0 + 26), (-kw + 4, -65, kz0 + 26)], [(-kw - 1, -57, kz1 + 4), (kw + 1, -57, kz1 + 4), (kw - 4, -65, kz1 - 14), (-kw + 4, -65, kz1 - 14)]], "metal")
tubes = [box((s * 9.6, -61, kz0 + 50), (14.5, 6.0, 110), "wall") for s in (1, -1)]
cut(foot_, tubes)
ship += [keel, foot_]
for s in (1, -1):
    with mid.at(frame_of((s * 9.6 + 7.25, -64, kz0 + 20), (-1, 0, 0), (0, 1, 0))):
        for a in np.arange(2, 70, 8): mid.box((0.3, 5.5, -a - 4), (14.2, 5.8, -a), "cool"), mid.box((7.0, 0.02, -a - 4), (7.5, 0.06, -a), "yellow")
for i, z in enumerate(np.arange(kz0 + 30, kz1 - 10, 26.0)):                       # frames, and between each two a pair of tanks or a wall with windows
    r.box((kw - 9, -58, z - 1.6), (kw + 2.4, -36, z + 1.6), "metal", 0.0)
    if i % 4 != 3:
        with r.at(moved_to(kw - 1.0, -47.5, z + 3.2)): r.tank(19.6, 6.2, "mark" if i % 4 else "paint", 3)
    else:
        with r.at(frame_of((kw + 0.05, -56, z + 24), (0, 0, -1), (0, 1, 0))): r.homes(22, 15.5, rng, 0.7)

for z in np.arange(kz0 + 44, kz1 - 12, 52.0):
    r.box((kw + 1.5, -37.6, z - 0.9), (kw + 6.5, -37.1, z + 0.9), "metal"), r.box((kw + 5.6, -37.9, z - 0.8), (kw + 6.4, -37.6, z + 0.8), "warm")
    lamp_at("spot", (kw + 6, -38.2, z), (kw - 2, -56, z), 3600, (1.0, 0.78, 0.52), 0.5, angle=130)

# ================================================================ the stern: two armoured mouths with two drives each, a dock between them, a gallery above it
back = terrace(296, 314, 84, -30, 24, "dark", 2, 6, (0, 2, 5), 0.5)[0]
dock = box((0, -2.5, 300), (36, 21, 120), "wall")
cut(c3, [copy(dock)]), cut(back, [dock])
ship += [c1, c2, c3, back]
def mouth(z, d, lean=0.0):
    """Its cross-section, d metres within its outer face."""
    a, b, c = 38.5 - d, 24.5 - d, 11 - 0.4 * d
    return [(57.5 + p, -3.5 + q, z + lean * q) for p, q in ((-a, b - c * 0.5), (-a + c * 0.6, b), (a - c * 1.6, b), (a, b - c * 1.1), (a, -b + c * 1.1), (a - c * 1.6, -b), (-a + c * 0.6, -b), (-a, -b + c * 0.5))]
cowl = Many()
rings = [mouth(282, 0), mouth(345, 0, 0.16), mouth(345, 3.2, 0.16), mouth(312, 3.2), mouth(312, 4)]
for p, q, stuff in zip(rings, rings[1:], ("paint", "metal", "bay", "bay")):
    for i in range(8): cowl.face([p[i], q[i], q[(i + 1) % 8], p[(i + 1) % 8]], stuff)
cowl.face(rings[0], "dark"), cowl.face(rings[-1], "bay")
t = solid(cowl, 0.5); ship += [t, mirrored(t)]
for d0, d1, z0, z1, stuff in ((-0.35, 0.2, 322, 324, "orange"), (-0.35, 0.2, 324.6, 325.4, "edge")):      # a blue ring and a thin orange one
    r.rings([mouth(z0, d0, 0.16), mouth(z1, d0, 0.16)], stuff, caps=False)
for x in (39.6, 75.4):
    with r.at(moved_to(x, -3.5, 0)): r.engine(17.0, 40, 347, rng)
for z in (318, 326, 334):                                                       # ribs within, and what feeds the drives
    for x in (57.5,): r.box((x - 0.8, -24, z), (x + 0.8, 17, z + 2.5), "metal")
for y in (-20, 13.5):
    with r.at(moved_to(57.5, y, 0)): r.engine(3.6, 14, 340, rng)
r.tube([(57.5 - 3, -12, 312), (57.5 - 3, -12, 330), (50, -10, 334)], 1.0, "copper", 8), r.tube([(57.5 + 3, 6, 312), (57.5 + 3, 6, 330), (65, 4, 334)], 1.0, "copper", 8)
for y in (-15, 8): lamp_at("point", (57.5, y, 333), (57.5, y, 300), 5200, (1.0, 0.80, 0.58), 0.6)
# the dock
with mid.at(frame_of((-18, -13, 332), (1, 0, 0), (0, 1, 0))): mid.tunnel(36, 21, 91, rng)
for z in (255, 288, 321): lamp_at("area", (0, 6.4, z), (0, -10, z), 16000, (1.0, 0.90, 0.76), 20, 22, mirror=False)
craft("harrier", (-7, -8.2, 292), (0, 0, 1)), craft("harrier", (9, -8.2, 274), (0, 0, 1))
# the gallery: where one says goodbye
t, walls = terrace(296, 338, 19.5, 11.5, 24, "paint", 3, 5, (0, 2.5, 1.5), 0.3)
ship += [t, edge_of(295, 340, 20.5, 24, 3, 6, 1.2)]
with mid.at(walls[4][0] @ moved_to(0, 0.6, 0.1)): mid.homes(walls[4][1], 11.4, rng, 0.9)
for i in (2, 3):
    with r.at(walls[i][0]): r.homes(walls[i][1], 11.4, rng, 0.8)

# ================================================================ her bow: ears in the notch, eyes below
with mid.at(moved_to(0, -2, -331)):
    for x, y, l in ((-5, 6, 16), (-2.5, 9, 22), (2.5, 9, 24), (5, 6, 14), (0, 4, 27)): mid.tube([(x, y, 8), (x, y, -l + 4)], 0.35, "steel", 6), mid.box((x - 0.6, y - 0.6, -l + 3), (x + 0.6, y + 0.6, -l + 6), "mark", 0.1)
    for z in (-4, 2): mid.box((-9, 2, z), (9, 10, z + 1.2), "metal")
with mid.at(frame_of((17, -9.5, -334.3), (-1, 0, 0), (0, 1, 0))):                # a gallery in her bow, one deck, below the armour
    mid.box((-1, 0, 0), (35, 0.5, 1.4), "metal"), mid.box((-1, 4.6, 0), (35, 5.2, 1.8), "metal"), mid.box((0, 0.5, 0), (34, 4.6, 0.2), "visor")
    for i in range(14): mid.pane(0.7 + 2.35 * i, 1.4, 1.95, 2.3, 0.3, rng, i not in (4, 9), 0.7, "pane" if i % 3 else "pane dim")
    for a in (-2.6, 35.6): mid.box((a + 0.2, 2.0, 0), (a + 0.8, 2.5, 0.5), "light")

# ================================================================ lamps
wash(core[0], (-300, -270, -205, -180, -158), r, watts=2000), wash(core[1], (-77, 10, 36, 61, 86), r, y=7.5, watts=3200, out=6.5), wash(core[2], (206, 228, 256, 282), r, y=11.5, watts=3200, out=6.5)
with r.at(flank(core[1], -69.5, -68.3, 2, 3)[0]): r.box((0, 0, 0), (1, 22, 1.5), "metal")
for h, z0, z1 in ((core[0], -238, -224), (core[1], 99, 112), (core[2], 184, 198), (core[2], 300, 312)):
    m, l, hh = flank(h, z0, z1, 2.03, 2.97)
    with r.at(m): r.pipes(l, hh, rng)
k = Kit()
H1_ = {**H1}
hangar(r, **H1, rng=rng, ships=3, power=1.7), hangar(r, **H2, rng=rng, ships=3, number=2, power=1.7)
for z in (NZ - 17, NZ, NZ + 17):                                                 # three lamps above her name, on arms that reach over the edge
    p = two.at(z, 2, 0)
    r.tube([p + V((-2.5, 0.2, 0)), p + V((-1, 2.2, 0)), p + V((3.2, 2.0, 0))], 0.14, "steel", 5), r.box((p.x + 2.8, p.y + 1.6, z - 1.0), (p.x + 3.6, p.y + 2.1, z + 1.0), "metal"), r.box((p.x + 2.9, p.y + 1.5, z - 0.9), (p.x + 3.5, p.y + 1.6, z + 0.9), "light")
    lamp_at("spot", p + V((3.2, 1.4, 0)), p + V((0, -5.5, 0)), 2200, (1.0, 0.90, 0.75), 0.4, angle=125)
e = pw[2][0] @ V((pw[2][1] * 0.5, -3.0, 9))
lamp_at("spot", e, pw[2][0] @ V((pw[2][1] * 0.5, 12.0, 0)), 2600, (1.0, 0.92, 0.8), 0.4, angle=120)
for z in (-67, -33): lamp_at("area", (30.2, GY + 7.7, z), (29.5, GY, z), 4200, (1.0, 0.82, 0.58), 3, 30)
for z in (60, 140, 200, 262): lamp_at("point", (0, floor(z) + 11, z), (0, 0, z), 2600, (1.0, 0.72, 0.42), 1.0, mirror=False)
ship += [r.both().thing(), mid.thing()]

T_ = "The flagship of the Watch: one long hull that widens to the stern in three layers of armour. Four thousand people live in her, and have a street behind glass below the bridge."
finish("meridian_a", ship, (), "Meridian A", T_, {
    "ahead": dict(eye=seen_from(-44, 11, 1560, (-27, -12, 16)), notes=[((-12, 67, -120), "the bridge, above homes and a walk behind glass"), ((-95, -4, 150), "hangars in her flank"), ((-225, -60, -60), "a corvette, 150 m")],
                  ships=[("osprey", (-225, -76, -60), (0.20, 0.02, -1), 8), ("harrier", (-125, -44, -205), (0.25, 0.02, -1), 34), ("harrier", (-148, -50, -178), (0.25, 0.02, -1), 28)]),
    "behind": dict(eye=seen_from(148, 9, 1380, (-12, -8, 36)), ships=[("osprey", (225, -66, 60), (-0.15, 0.02, -1)), ("harrier", (128, -58, 330), (-0.10, 0.02, -1), -24), ("harrier", (152, -62, 304), (-0.10, 0.02, -1), -30)]),
    "stern": dict(eye=((92, 30, 500), (16, 4, 322)), fov=46, sun=(-30, 34), measures=" ", idea="A dock between her drives", ships=[("harrier", (26, -4, 402), (-0.12, -0.01, -1), -10)]),
    "close": dict(eye=((188, 20, -122), (62, 25, -44)), fov=56, sun=(-24, 38), measures=" ", idea="From 130 m away: one of her hangars, homes beside it, and above them the walk behind glass.",
                  ships=[("harrier", (114, -3, -4), (-0.9, 0.0, 0.3), 4)]),
})
