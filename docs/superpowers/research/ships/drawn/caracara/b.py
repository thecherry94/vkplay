import sys; sys.path.insert(0, "out/draw/caracara")
from kit import *
CORE = ((-71, 5, 3.0, 13, 2.2, 15.5, 0.4, -2.6, 11, -4.6), (-24, 6, 9.6, 21, 7.0, 36, 1.8, -4.0, 22, -9.4), (-2, 6, 10.4, 21, 7.8, 36, 2.0, -4.0, 22, -10.0), (2, 6, 9.8, 18, 7.8, 27, 2.6, -4.0, 18, -9.8), (50, 6, 9.0, 17, 7.2, 26, 2.6, -4.0, 17, -9.2))
STERN = ((44, 6, 8.2, 16, 6.4, 25, 2.2, -3.4, 16, -8.4), (51, 6, 9.8, 19, 8.2, 31, 3.2, -4.6, 20, -9.8), (62, 6, 9.6, 19, 8.0, 31, 3.2, -4.6, 20, -9.6), (68, 6, 8.4, 18, 6.8, 29, 2.8, -4.0, 19, -8.4))
core, stern = parts(CORE, 0, "metal", 0.2), parts(STERN, 0, "metal")
T, S = 6.0, Holes()
deep = lambda z: deck(CORE)(z) - 2.8
# ---- the armour: one cap over the bow, two pairs of slabs behind it, the second as wide as the ship
cap = only(parts(CORE, 1.5, "paint", 0.2), prism_y([(-50, -90), (50, -90), (50, -61), (14, -57), (-14, -57), (-50, -61)], -1.4))
s1 = only(parts(CORE, 1.5, "paint", 0.2), prism_y([(T, -56.4), (14, -56.4), (50, -60.4), (50, -12), (T, -12)], -1.4))
s2 = only(parts(CORE, 3.0, "paint", 0.2), prism_y([(T, -38, 0.9), (18, -38, 0.9), (50, -19, 0.9), (50, -5), (24, 1.0), (T, 1.0)], -2.4))
line = only(parts(CORE, 3.04, "orange", 0.2), prism_y([(T + 0.05, -37.1, 0.9), (18, -37.1, 0.9), (50, -18.1, 0.9), (50, -16.7, 0.9), (17.6, -35.8, 0.9), (T + 0.05, -35.8, 0.9)], -2.38))
slabs = [(s1, mirrored(s1)), (s2, mirrored(s2))]
mouth = boxed(-10.3, 10.3, -3.7, 2.3, -90, -69.8)                                  # the bow is cut: below its brow lie the tubes of the launcher
moved(cap, Matrix.Translation((0, 0, -0.5)))
cut(cap, copy(mouth)); cut(core, [mouth, boxed(-T + 0.7, T - 0.7, 0.5, 20, -57, -30)])
# ---- behind it the freighter: a hold that is open above, tanks in the flanks, frames over them
HOLD = (-11.5, 11.5, 1.6, 20, 11, 39)
wells = [boxed(17.2, 40, -3.0, 20, 7, 47)]
cut(core, wells + [mirrored(wells[0]), boxed(*HOLD, "seat")])
ship = [core, stern, cap, *both([line])]
R = rows_of(CORE)
for z in (6.6, 14.7, 22.8, 30.9, 39.0, 47.2):
    r = rib(ring_at(R, z, 0.5), ring_at(R, z, -1.3), z, 1.1)
    if HOLD[4] - 1 < z < HOLD[5] + 1:
        cut(r, boxed(HOLD[0] - 0.9, HOLD[1] + 0.9, 0, 20, z - 2, z + 2))
    ship.append(r)
for z0, z1 in ((7.4, 26.4), (27.4, 46.6)):
    ship += both(tank(21.7, 0.8, z0, z1, 3.95, "duct", 2))
skin_ = [only(parts(CORE, d, w), boxed(11.5, x, 4, 20, z0, z1)) for d, w, x, z0, z1 in ((0.18, "paint", 16.9, 7.4, 46.4),)]
ship += both(skin_)
ship += [only(parts(CORE, 0.18, "paint"), boxed(-11.5, 11.5, 4, 20, 2, 9.6))]
# the hold: its frame, its floor, light, and two of theirs
x0, x1, y0, _, z0, z1 = HOLD
top = deck(CORE)((z0 + z1) / 2)
for s in (1, -1):
    ship.append(boxed(*sorted((s * x1, s * (x1 + 0.9))), top - 2.2, top + 0.75, z0 - 0.9, z1 + 0.9, "edge"))
    for z in (16, 25, 34):
        ship.append(boxed(*sorted((s * (x1 - 0.5), s * x1)), y0, top - 1, z - 0.5, z + 0.5, "metal"))
        ship.append(boxed(*sorted((s * (x1 - 0.22), s * (x1 - 0.02))), top - 3.4, top - 3.0, z + 1.5, z + 6.5, "helmet"))
        hall_lamp((s * (x1 - 1.2), top - 2.6, z), (-s * 0.5, -1, 0), 9)
for z in (z0 - 0.9, z1):
    ship.append(boxed(x0, x1, top - 2.2, top + 0.75, z, z + 0.9, "edge"))
ship.append(boxed(x0, x1, y0, y0 + 0.15, z0, z1, "seat"))
for x, z in ((-5.6, 25.5), (5.6, 24.0)):
    ship += [moved(q, Matrix.Translation((x, y0 + 1.5, z)) @ Matrix.Scale(0.62, 4)) for q in fighter(Matrix())]
# the covers of the hold, slid back on each other
for k in range(3):
    ship.append(box((0, top + 0.5 + 0.55 * k, 43.4 + 0.25 * k), (22.4, 0.38, 6.4), "paint", 0.1))
ship += both([box((9.5, top + 0.5, 43.4), (0.5, 1.6, 7.4), "metal")])
ship += both([only(parts(STERN, d, w), prism_y([(x, 52.6 - k), (40, 50.5 - k), (40, 61 + k), (x, 61 + k)], y)) for d, w, x, y, k in ((0.18, "paint", 10.4, 3.5, 0.0),)])
# ---- engines: four nozzles in a row
holes = []
for x in (7.4, 21.0):
    for s in (1, -1):
        h, i = engine(s * x, -0.5, 5.9, 5.0, 68, 5.0, 2)
        holes += h; ship += i
cut(stern, holes); cut(core, boxed(-40, 40, -20, 20, 49, 90))
# ---- the bridge: below the brow of the slabs, as high as they are
house = house_of(5.0, 5.9, 13.7, -39.0, 3.5, 6.0, 5.0, 5.5)
ship += bridge_band(house, Skin([house]), -75, 12.1, 5, 7, 1.0)
ship.append(house)
ship += trench(T - 0.9, deep, -56, -38, 3)
# ---- the launcher in the bow
m = Matrix.Translation((0, -0.7, -69.75)) @ Matrix.Rotation(-math.pi / 2, 4, "X")
h, i = cells(m, 7, 2, 2.3, 2.75)
for q in h: bpy.data.objects.remove(q)
ship += i
low, low2 = both([belly(CORE, 0.9, -64, 44)]), both([belly(CORE, 1.9, -40, -3)])
# ---- what is sunk into the armour
for side in (0, 1):
    s = 1 - 2 * side
    K = [(p[side], Skin([p[side]])) for p in slabs] + [(stern, Skin([stern]))]
    def on(n, x, z, y=None):
        return K[n][1].hit((s * x, 40, z), (0, -1, 0), (0, 0, 1)) if y is None else K[n][1].hit((s * 60, y, z), (-s, 0, 0), (0, 0, 1))
    for n, x, z in ((0, 13.0, -46), (1, 19.5, -13)):
        ship += S.put(K[n][0], turret(on(n, x, z)))
    ship += S.put(K[1][0], slats(on(1, 10.5, -17.5), 4.4, 5.0)) + S.put(K[1][0], lid(on(1, 10.5, -7), 4.2, 7.0, 0.6, 1)) + S.put(stern, slats(on(2, 20, 57), 6.0, 7.0))
    for n, x, z, k in ((0, 15.5, -55.5, 2), (1, 31, -12, 3), (1, 27.5, -4.6, 2), (2, 11, 64.5, 3)):
        ship += S.put(K[n][0], ports(on(n, x, z), k))
    ship += S.put(K[1][0], windows(on(1, 0, -13, 0.4), 6)) + S.put(K[0][0], windows(on(0, 0, -44, 0.0), 8))
    for n, x, z in ((0, 9.0, -52), (0, 20, -40), (1, 13, -31), (1, 29, -15.5), (1, 13, -2), (2, 12, 54)):
        ship += lamp(on(n, x, z), 0.26, 9)
    b0, b1 = low[side], low2[side]
    ship += S.put(b1, turret(Skin([b1]).hit((s * 11.0, -40, -18), (0, 1, 0), (0, 0, 1)), stuff="metal"))
    for z in (-46, 22):
        ship += lamp(Skin([b0]).hit((s * 8.0, -40, z), (0, 1, 0), (0, 0, 1)), 0.26, 9)
S.cut()
ship += low + low2
ship += [q for pair in slabs for q in pair]
ship += [pipe([(2.0, 13.6, -8), (2.0, 18.0, -7.3)], 0.11, "metal", 8), pipe([(3.1, 13.6, -8.6), (3.1, 16.0, -8.3)], 0.08, "metal", 8), box((2.0, 16.6, -7.5), (2.4, 0.12, 0.3), "metal")]
measured(ship)
ship += [moved(q, Matrix.Translation((-37, -12.5, -27))) for q in fighter(Matrix())]
looks("out/draw/caracara/b", ship, title="Caracara B", idea="A broad head of armour on a freighter's body. From ahead nothing gets through; behind the shoulders it is only a freighter.", seed=2, length=139, size_of="below it a fighter of 26 m", view=(-40, 25),
      notes=[((-21.7, 4.9, 17), "tanks between the old frames, without armour"), ((9, 9.5, 36), "the old hold, open above: their fighters start here"), ((-3, -0.6, -70.5), "fourteen missile tubes below the brow")])
