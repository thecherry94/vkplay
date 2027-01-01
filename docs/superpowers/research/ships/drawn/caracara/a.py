import sys; sys.path.insert(0, "out/draw/caracara")
from kit import *
#        z    a    t     s    u     w    m     n    c     b
CORE = ((-75, 3.4, 3.4, 7.0, 2.8, 10.0, 0.4, -2.4, 6.5, -4.4), (-44, 4.0, 6.8, 10.5, 5.4, 16.0, 1.4, -3.0, 10.0, -6.8), (-8, 4.6, 9.2, 13.5, 7.4, 21.5, 2.2, -3.6, 13.0, -8.8), (40, 4.8, 9.8, 14.5, 7.8, 22.5, 2.4, -3.8, 14.0, -9.4), (66, 4.8, 9.2, 13.0, 7.2, 21.0, 2.4, -3.6, 13.0, -8.6))
REAR = (5.0, 10.6, 22.0, 8.6, 31.5, 3.2, -4.6, 21.0, -9.6)
STERN = tuple((z, *(k * q for q in REAR)) for z, k in ((39.0, 0.68), (52, 1), (68, 1), (75, 0.93)))
core, stern = parts(CORE, 0, "metal"), parts(STERN, 0, "metal", 0)
T, S = 5.0, Holes()
deep = lambda z: deck(CORE)(z) - 2.8
# ---- the armour: three pairs of slabs over the first half, one pair over the engines. Below the third the freighter's old paint comes out
tools = [prism_y([(T - 1.0, -90), (T, -44), (T, -32), (40, -18), (40, -90)], -1.2), prism_y([(T, -46, 0.8), (14, -46, 0.8), (40, -33, 0.8), (40, 2), (20, 2), (T + 4, -6), (T, -6)], -2.0), prism_y([(T + 1, -13, 0.8), (16, -13, 0.8), (40, 0, 0.8), (40, 12), (26, 12), (19, 5), (T + 1, 5)], -2.4)]
s1, s2, s3 = (only(parts(CORE, d, "paint"), t) for d, t in zip((1.3, 2.5, 3.6), tools))
s4 = only(parts(STERN, 1.3, "paint", 0), prism_y([(T + 2, 51, 0.5), (21, 51, 0.5), (40, 46.5, 0.5), (40, 68), (27, 71.5), (T + 2, 71.5)], -2.4))
cut(s4, [loft([[(x + a_ * 1.06, -0.2 + c_ * 1.06, z) for a_, c_ in chamfered(5.1, 4.9, 2.45)] for z in (60, 90)], "duct") for x in (11.0, 23.4)])
line = only(parts(CORE, 3.64, "orange"), prism_y([(T + 1.05, -12.2, 0.8), (15.8, -12.2, 0.8), (40, -0.1, 0.8), (40, 1.5, 0.8), (15.5, -10.7, 0.8), (T + 1.05, -10.7, 0.8)], -2.38))
old = only(parts(CORE, 0.35, "dark"), prism_y([(T + 0.6, -10), (T + 0.6, 8.6), (11, 8.6), (13, 11.5), (19, 11.5), (21, 15.5), (40, 15.5), (40, -10)], -3.3))
# ---- the middle: what it was. A trench from the bridge to the stern, tanks in the back, frames over them, and in the flanks the gates of the old hold
cut(core, [boxed(-T + 0.7, T - 0.7, 1.0, 20, -69, -22), boxed(-T + 0.7, T - 0.7, 6.2, 20, 2, 80)])
cut(stern, boxed(-T + 0.7, T - 0.7, 6.2, 20, 30, 69))
HALL = (13.0, 37.0)
wells = [boxed(6.0, 15.2, 1.8, 20, 13.5, 45.5), boxed(3.0, 40, -5.2, 1.3, *HALL, "seat")]
cut(core, wells + [mirrored(w) for w in wells])
cut(old, copy(wells[1]) if False else boxed(3.0, 40, -5.4, 1.5, *HALL))
raked([core], -75.2, -4.4, -71.8, 4.6)
raked([s1], -75.6, -4.4, -72.2, 4.6, "paint")
ship = [core, stern, *both([line, old])]
slabs = [(q, mirrored(q)) for q in (s1, s2, s3, s4)]
R = rows_of(CORE)
for z in (13.5, 21.5, 29.5, 37.5, 45.0):
    r = rib(ring_at(R, z, 0.55), ring_at(R, z, -1.25), z, 1.1)
    if HALL[0] < z < HALL[1]:
        cut(r, [boxed(3, 40, -7, 1.3, z - 2, z + 2), boxed(-40, -3, -7, 1.3, z - 2, z + 2)])
    cut(r, boxed(-T + 0.7, T - 0.7, 6.2, 20, z - 2, z + 2))
    ship.append(r)
for z0, z1 in ((14.2, 29.2), (29.9, 44.8)):
    ship += both(tank(10.6, 5.2, z0, z1, 3.35, "duct", 2))
portal = only(parts(CORE, 0.55, "edge"), boxed(15, 40, -6.1, 2.2, HALL[0] - 0.9, HALL[1] + 0.9))
cut(portal, boxed(2, 50, -5.2, 1.3, *HALL))
ship += both([portal])
# the gate: a portal around it, a hall with light, and one of theirs in it
for s in (1, -1):
    ship.append(boxed(*sorted((s * 3.2, s * 21.5)), -5.25, -4.95, HALL[0], HALL[1], "seat"))
    for z in (17, 25, 33):
        ship.append(boxed(*sorted((s * 6, s * 20)), 1.05, 1.25, z - 0.15, z + 0.15, "helmet"))
        hall_lamp((s * 15, 1.0, z), (-s * 0.2, -1, 0), 9)
    for z in (19, 31):
        ship.append(boxed(*sorted((s * 3.2, s * 3.9)), -5, 1.2, z - 0.5, z + 0.5, "metal"))
    ship += fighter(Matrix.Translation((s * 11.5, -2.6, 25)) @ Matrix.Rotation(-s * math.pi / 2, 4, "Y"), 0.66) if False else [moved(q, Matrix.Translation((s * 11.5, -3.0, 25)) @ Matrix.Rotation(-s * math.pi / 2, 4, "Y") @ Matrix.Scale(0.62, 4)) for q in fighter(Matrix())]
# ---- engines: two pairs of nozzles sunk into the stern
holes = []
for x in (11.0, 23.4):
    for s in (1, -1):
        h, i = engine(s * x, -0.2, 5.1, 4.9, 75, 5.0, 2)
        holes += h; ship += i
cut(stern, holes); cut(core, boxed(-40, 40, -20, 20, 60, 90))
# ---- the bridge: low, between the slabs, one band of panes
house = house_of(4.3, 6.4, 13.5, -26.0, 5.0, 5.5, 7.0)
ship += bridge_band(house, Skin([house]), -60, 11.9, 4.2, 6, 1.0)
ship.append(house)
# ---- launcher in the bow, and what lies in the trench
for z in (-62.5, -55.5):
    m = Matrix.Translation((0, deck(CORE)(z) - 0.9, z)) @ Matrix.Rotation(math.atan(0.11), 4, "X")
    h, i = cells(m, 2, 2, 2.3, 2.8)
    [drop_ for drop_ in map(bpy.data.objects.remove, h)]
    ship += [moved(box((0, -1.1, 0), (6.4, 2.1, 6.4), "bay", 0.15), m)] + i
ship += trench(T - 0.9, deep, -50, -27, 3) + trench(T - 0.9, lambda z: 6.25, 5, 68, 8)
low, low2 = both([belly(CORE, 0.9, -68, 46)]), both([belly(CORE, 1.9, -44, -4)])
# ---- what is sunk into the armour; each thing at both sides
for side in (0, 1):
    s = 1 - 2 * side
    K = {n: (slabs[n][side], Skin([slabs[n][side]])) for n in range(4)}
    C, D = Skin([core]), Skin([stern])
    down, out_, up = (0, -1, 0), (-s, 0, 0), (0, 1, 0)
    def on(n, x, z, way=down, y=40):
        return K[n][1].hit((s * x, y, z) if way == down else (s * 60, y, z), way, (0, 0, 1))
    for n, x, z in ((1, 12.2, -27), (3, 15.5, 61.5)):
        ship += S.put(K[n][0], turret(on(n, x, z)))
    ship += S.put(K[1][0], slats(on(1, 10.5, -14.5), 4.6, 5.4)) + S.put(K[3][0], slats(on(3, 27, 61), 5.0, 9.0)) + S.put(K[2][0], lid(on(2, 11, 1.4), 3.6, 4.4, 0.6, 1))
    for n, x, z, k in ((0, 7.6, -69, 3), (0, 9.5, -50, 2), (2, 18.5, 3.5, 3), (3, 11, 68.2, 3)):
        ship += S.put(K[n][0], ports(on(n, x, z), k))
    ship += S.put(K[0][0], windows(on(0, 0, -56, out_, 0.6), 5)) + S.put(K[1][0], windows(on(1, 0, -14, out_, 0.9), 9)) + S.put(K[1][0], windows(on(1, 0, -24, out_, -0.9), 6))
    for n, x, z in ((0, 8.5, -60), (1, 8.0, -36), (1, 17.5, -21), (2, 9.5, 3.2), (3, 12, 53.8), (3, 25, 53)):
        ship += lamp(on(n, x, z), 0.26, 9)
    b0, b1 = low[side], low2[side]
    ship += S.put(b1, turret(Skin([b1]).hit((s * 8.0, -40, -22), up, (0, 0, 1)), stuff="metal"))
    for z in (-50, 20):
        ship += lamp(Skin([b0]).hit((s * 6.0, -40, z), up, (0, 0, 1)), 0.26, 9)
S.cut()
ship += low + low2
ship += [q for pair in slabs for q in pair]
# a mast behind the bridge
ship += [pipe([(0.0, 13.6, -1.5), (0.0, 18.6, -0.8)], 0.11, "metal", 8), pipe([(1.1, 13.6, -2.2), (1.1, 16.4, -1.8)], 0.08, "metal", 8), box((0, 17.0, -1.0), (2.4, 0.12, 0.3), "metal")]
measured(ship)
ship += [moved(q, Matrix.Translation((-38, -13, -42))) for q in fighter(Matrix())]
looks("out/draw/caracara/a", ship, title="Caracara A", idea="A freighter behind the bow of a warship. Three steps of armour cover the first half; behind them its old frames and tanks lie open.", seed=2, length=150, size_of="below it a fighter of 26 m", view=(-48, 20),
      notes=[((-10.6, 8.6, 30), "the freighter's tanks and frames, without armour"), ((-22.5, -1.5, 27), "the old hold: their fighters come out of its gates"), ((-12.2, 10.3, -27), "six turrets, each in a compartment of its own")])
