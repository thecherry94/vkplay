import sys; sys.path.insert(0, "out/draw/caracara")
from kit import *
MID = ((-79, 3.2, 3.4, 6.4, 2.8, 9.2, 0.4, -2.4, 6.0, -4.4), (-48, 4, 6.8, 9.8, 5.4, 14.0, 1.6, -3.0, 9, -6.8), (-14, 4.6, 9.4, 11.8, 7.6, 15.4, 2.6, -3.6, 11, -8.8), (40, 4.6, 10.0, 11.8, 8.2, 15.4, 2.8, -3.6, 11, -9.2), (72, 4.6, 9.2, 11.4, 7.4, 14.6, 2.6, -3.4, 10, -8.4))
core = parts(MID, 0, "metal")
T, S = 4.8, Holes()
deep = lambda z: deck(MID)(z) - 2.8
def hold(d, inwards=0.0):
    """The outline of a side hull, thicker by d above; the three hulls together are one flat lens."""
    i = inwards
    return [(17.6 + i, 7.4 + d - i), (24 + 0.35 * d - 0.3 * i, 6.8 + d - i), (33.6 + d - i, 1.6 + 0.45 * d - 0.5 * i), (33.6 + d - i, -4.0 + 0.3 * i), (24 - 0.3 * i, -8.6 + i), (17.6 + i, -8.6 + i)]
LEAN = 0.30
def at_z(line, z, lean=0.0):
    return [(x, y, z + lean * (y + 8.6)) for x, y in line]
# ---- the armour: over the slim bow, and over the front of both holds; once more over the engines
cap = only(parts(MID, 1.3, "paint"), prism_y([(-30, -90), (30, -90), (30, -69), (9, -66.5), (-9, -66.5), (-30, -69)], -1.3))
s1 = only(parts(MID, 1.3, "paint"), prism_y([(T, -66), (9, -66), (30, -68.5), (30, -20), (T, -20)], -1.3))
s2 = only(parts(MID, 2.5, "paint"), prism_y([(T, -46, 0.8), (11, -46, 0.8), (30, -37, 0.8), (30, 14), (15, 14), (11, 8), (T, 8)], -2.0))
line = only(parts(MID, 2.54, "orange"), prism_y([(T + 0.05, -45.2, 0.8), (11, -45.2, 0.8), (30, -36.2, 0.8), (30, -34.6, 0.8), (10.6, -43.7, 0.8), (T + 0.05, -43.7, 0.8)], -1.98))
side_ = solid([at_z(hold(0), -13, LEAN), at_z(hold(0), 30), at_z(hold(0), 62), at_z(hold(0, 1.2), 70)], "metal")
h1 = only(solid([at_z(hold(1.4), -15.5, LEAN), at_z(hold(1.4), 16)], "paint"), prism_x([(-40, -2.6), (40, -2.6), (40, 40), (-40, 40)]))
h2 = only(solid([at_z(hold(1.4), 49), at_z(hold(1.4), 66)], "paint"), prism_x([(-40, -2.6), (47.5, -2.6), (52, 12), (80, 12), (67.5, 12), (64, -2.6)]))
old = [only(solid([at_z(hold(0.25), 10), at_z(hold(0.25), 54)], "dark"), prism_x([(-10, -3.4), (19.5, -3.4), (17.2, 12), (-10, 12)]))]
moved(cap, Matrix.Translation((0, 0, -0.4)))
raked([core], -79.2, -4.6, -75.0, 4.8)
raked([cap], -79.6, -4.6, -75.4, 4.8, "paint")
collar = [(17.2, 8.75), (24.5, 8.15), (34.8, 2.15), (34.8, -4.3), (24.2, -9.2), (17.2, -9.2)]
h0 = solid([at_z(collar, -15.9, LEAN), at_z(collar, -9.0, LEAN)], "paint")
# ---- the mouths: each hold is a hall that is open ahead
mouth = [(18.9, 5.4), (23.6, 5.0), (31.9, 0.5), (31.9, -3.9), (23.6, -7.0), (18.9, -7.0)]
inner = loft([at_z(mouth, -40, 0), at_z(mouth, 14, 0)], "seat")
for q in (side_, h1, h0):
    cut(q, copy(inner))
bpy.data.objects.remove(inner)
wider = lambda k: [(25.4 + (x - 25.4) * k, -0.8 + (y + 0.8) * k) for x, y in mouth]
portal = loft([at_z(wider(1.05), -16.1, LEAN), at_z(wider(1.05), -13.0, LEAN)], "edge")
cut(portal, loft([at_z(mouth, -40), at_z(mouth, 20)], "edge"))
# ---- behind them what the holds were: tanks between frames
well_ = boxed(21.6, 60, -3.4, 20, 18.5, 47.5)
for q in (side_, old[0]):
    cut(q, copy(well_))
bpy.data.objects.remove(well_)
h_, i_ = engine(25.4, -1.0, 6.3, 5.4, 70, 6, 2)
cut(side_, h_)
right = [side_, portal, h0, *old, line, *i_]
for z in (18.2, 25.6, 33.0, 40.4, 47.8):
    right.append(rib(hold(0.5), hold(0, 1.25), z, 1.1))
for z0, z1 in ((18.9, 32.6), (33.4, 47.1)):
    right += tank(27.2, 0.4, z0, z1, 3.65, "duct", 1)
right.append(loft([[(x, y, z) for x, y in mouth] for z in (13.4, 13.9)], "seat"))
right.append(boxed(18.9, 31.5, -7.0, -6.0, -8.5, 14, "seat"))
for z in (-6, 1, 8):
    right.append(boxed(19.6, 23.4, 4.75, 4.95, z - 0.15, z + 0.15, "helmet"))
    right.append(boxed(18.9, 19.5, -6.5, 5.3, z + 2.5, z + 3.4, "metal"))
    for s in (1, -1):
        hall_lamp((s * 22.5, 4.4, z), (s * 0.35, -1, 0), 9)
right += [moved(q, Matrix.Translation((25.2, -3.2, -4.5)) @ Matrix.Scale(0.62, 4)) for q in fighter(Matrix())]
ship = [core, cap, *both(right)]
# ---- between the three hulls: one deck that joins them, beams, lines
ship.append(boxed(-20, 20, -7.4, 3.6, -7, 66, "metal"))
ship += both([pipe([(16.5, 4.2, -2), (16.5, 4.2, 64)], 0.55, "duct", 10), pipe([(15.9, 5.3, 2), (15.9, 5.3, 64)], 0.28, "copper", 8)])
for z in (-1, 9, 19, 29, 39, 49, 59):
    ship += both([box((16.4, 5.4, z), (4.0, 1.4, 1.2), "metal", 0.2)])
cut(core, [boxed(-T + 0.7, T - 0.7, 0.8, 20, -66.3, -24), boxed(-T + 0.7, T - 0.7, 6.4, 20, 4, 66)])
# ---- engines: one in each hull, sunk into it
mid = [engine(s * 5.6, 0.0, 4.7, 5.2, 72, 6, 2) for s in (1, -1)]
ship += mid[0][1] + mid[1][1]
cut(core, mid[0][0] + mid[1][0])
M = rows_of(MID)
for z in (18.2, 25.6, 33.0, 40.4, 47.8):
    r = rib(ring_at(M, z, 0.45), ring_at(M, z, -1.2), z, 1.1)
    cut(r, boxed(-T + 0.7, T - 0.7, 6.4, 20, z - 2, z + 2))
    ship.append(r)
# ---- the bridge: low, between the slabs, one band of panes
house = house_of(4.1, 6.0, 13.4, -28.0, 5.0, 5.5, 7.0)
ship += bridge_band(house, Skin([house]), -60, 11.8, 4.0, 5, 1.0)
ship.append(house)
for z in (-62.4, -55.5):
    m = Matrix.Translation((0, deck(MID)(z) - 0.9, z)) @ Matrix.Rotation(math.atan(0.11), 4, "X")
    h, i = cells(m, 2, 2, 2.3, 2.8)
    for q in h: bpy.data.objects.remove(q)
    ship += [moved(box((0, -1.1, 0), (6.4, 2.1, 6.4), "bay", 0.15), m)] + i
ship += trench(T - 0.9, deep, -51, -29, 3) + trench(T - 0.9, lambda z: 6.45, 5, 65, 8)
low, low2, low3 = both([belly(MID, 0.8, -72, 66)]), [belly(MID, 1.7, -42, -8, -60)], [belly(MID, 1.7, 30, 58, -60)]
# ---- what is sunk into the armour
slabs = [(q, mirrored(q)) for q in (s1, s2, h1, h2)]
for side in (0, 1):
    s = 1 - 2 * side
    K = [(p[side], Skin([p[side]])) for p in slabs]
    def on(n, x, z, y=None):
        return K[n][1].hit((s * x, 40, z), (0, -1, 0), (0, 0, 1)) if y is None else K[n][1].hit((s * 60, y, z), (-s, 0, 0), (0, 0, 1))
    for n, x, z in ((2, 29.0, 3.5), (3, 29.0, 57.5)):
        ship += S.put(K[n][0], turret(on(n, x, z)))
    ship += S.put(K[1][0], slats(on(1, 8.6, -12), 4.0, 6.0)) + S.put(K[1][0], lid(on(1, 8.4, 1), 4.0, 6.4, 0.6, 1)) + S.put(K[3][0], slats(on(3, 21, 58), 3.6, 8.0))
    for n, x, z, k in ((0, 8.4, -61, 2), (0, 9.2, -51, 3), (2, 21, -7.5, 2), (2, 21, 12, 3), (3, 24.0, 63.5, 2)):
        ship += S.put(K[n][0], ports(on(n, x, z), k))
    ship += S.put(K[0][0], windows(on(0, 0, -58, 0.6), 5)) + S.put(K[1][0], windows(on(1, 0, -27, 0.8), 6)) + S.put(K[2][0], windows(on(2, 0, 9, -1.2), 4))
    for n, x, z in ((0, 8.0, -56), (1, 8.0, -37), (1, 9.0, -19), (2, 21, -4), (2, 24, 11), (3, 21, 52.5)):
        ship += lamp(on(n, x, z), 0.26, 9)
    b0 = low[side]
    for z in (-60, 10):
        ship += lamp(Skin([b0]).hit((s * 5.0, -40, z), (0, 1, 0), (0, 0, 1)), 0.26, 9)
keel = [q for p in (low2, low3) for q in p]
for q, z in zip(keel, (-26, 44)):
    ship += S.put(q, turret(Skin([q]).hit((0, -40, z), (0, 1, 0), (0, 0, 1)), stuff="metal"))
S.cut()
ship += low + keel
ship += [q for pair in slabs for q in pair]
ship += [pipe([(0.0, 13.6, -2.5), (0.0, 18.4, -1.8)], 0.11, "metal", 8), pipe([(1.1, 13.6, -3.2), (1.1, 16.2, -2.8)], 0.08, "metal", 8), box((0, 16.9, -2.0), (2.4, 0.12, 0.3), "metal")]
measured(ship)
ship += [moved(q, Matrix.Translation((-37, -13, -46))) for q in fighter(Matrix())]
looks("out/draw/caracara/c", ship, title="Caracara C", idea="A slim armoured bow between two old cargo holds. The holds are open ahead now, and fighters come out of them.", seed=2, length=151, size_of="below it a fighter of 26 m", view=(-33, 19),
      notes=[((-26, 0, -14), "each of the old holds is a hangar, open ahead"), ((-27.2, 4.0, 40), "bare frames and tanks behind the armour"), ((0, 11.6, -24), "the bridge, low between slabs of armour")])
