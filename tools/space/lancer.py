"""The raider that comes from far away, straight and fast, shoots once and is gone: 18 m, high and narrow. Its bow is two blades of armour with a gun of coils between them; while that loads they swing apart, and whoever is meant
sees a slit of light that gets wider. Behind it is all engine, and bare: who has let it pass has its weak side before him.
  blender --background --factory-startup --python tools/space/lancer.py -- assets/models/space
writes lancer.gltf and .bin: `lancer`, `lancer_fire` in its engines, `lancer_glass`, `lancer_cabin` with its pilot, and the blades, `lancer_blade_right` and `_left`. Each turns around an axis that leans as the blade does (HINGE, LEAN), pushed by
two rams; the same numbers stand in mounts.cpp. Made as our own ships are (flowing.py, fittings.py, plated.py), its lamps are in assets/game/hulls/lamps.txt. Metres, nose along -z. Engines at (0, 1.85, 8.2), (0, 0.05, 7.6) and (0, -1.75, 7.0)."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hull_kit import *
from detail import Skin, antenna, clipped, grip, lens, ram, round_, slab_on
from fittings import *
from shapes import copy
import cabin
import plated
import skin

begin()
SOFT[0] = True
BONE, SOOT, RED_, BLACK = ((0.245, 0.228, 0.195), 0.42, 0.25), ((0.046, 0.046, 0.047), 0.46, 0.25), ((0.225, 0.026, 0.014), 0.44, 0.2), ((0.022, 0.022, 0.023), 0.50, 0.2)
WHAT = stuffs(BONE[0], SOOT[0], (0.060, 0.060, 0.062), **{SEAM: ("seam", (0.05, 0.05, 0.05), 0, 1.0, "lacquer", 5.0, None), "copper": ("copper", (0.42, 0.20, 0.10), 1, 0.42, None, 1, None), **cabin.STUFFS})
WHAT[LAMP] = ("lamp", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (1.0, 0.70, 0.40, 50.0))
WHAT[MACHINE] = ("machinery", (0.110, 0.105, 0.098), 0.7, 0.9, "sheet", 1.6, None)
WHAT["bay"] = ("bay", (0.040, 0.040, 0.040), 0, 0.8, "sheet", 2.0, None)
WHAT[FIRE] = ("fire", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (1.0, 0.40, 0.11, 26.0))
right, middle = [], []
two = lambda made: [q for a in made for q in (a, mirrored(a))]
T = lambda *p: Matrix.Translation(p)

# ---- the blades: a shell each, open to the inside, that leans: its chin is ahead of its crown
LEAN = 0.34
HINGE, OPENS = Vector((1.34, 0.0, -1.25)), 13.0
AXIS = Vector((0, 1, LEAN)).normalized()
rake = lambda k: Matrix(((1, 0, 0, 0), (0, 1, 0, 0), (0, k, 1, 0), (0, 0, 0, 1)))
def half(w, yt, yb, thick=0.24):
    i = max(w - thick, 0.05)
    return [(0.022, yt), (0.42 * w + 0.02, yt - 0.05), (w, 0.30 * yt), (w, 0.38 * yb), (0.42 * w + 0.02, yb + 0.05), (0.022, yb), (0.022, yb + 0.36), (i, 0.34 * yb), (i, 0.26 * yt), (0.022, yt - 0.36)]
BOW = ((-9.9, 0.10, 0.95, -1.30), (-8.3, 0.50, 1.75, -1.75), (-4.4, 1.12, 2.95, -2.60), (-1.42, 1.50, 3.28, -2.98))
at_bow = lambda z, k: float(np.interp(z, [r[0] for r in BOW], [r[k] for r in BOW]))
blade = moved(shell(bent([(z, half(w, yt, yb)) for z, w, yt, yb in BOW], 0.12), SHELL, 0.5, 0.045), rake(LEAN))
GILLS = ((0.66, -6.3, -3.3), (-0.02, -7.0, -3.0), (-0.70, -6.9, -3.6))
cut(blade, [moved(loft([[(x, y + a, z + b) for a, z, b in ((-0.095, z0 + 0.12, 0), (0.095, z0, 0), (0.095, z1 - 0.12, 0), (-0.095, z1, 0))] for x in (0.1, 2.5)], "bay"), rake(LEAN)) for y, z0, z1 in GILLS])
b = bmesh.new()
b.from_mesh(blade.data)
b.normal_update()
for f in b.faces:
    m = f.calc_center_median()
    z, n = m.z - LEAN * m.y, f.normal
    deep = at_bow(z, 1) - 0.115 > m.x and (n.x < -0.25 or abs(n.y) > 0.5 and m.x < at_bow(z, 1) * 0.9 and (at_bow(z, 3) + 0.25 < m.y < at_bow(z, 2) - 0.25))
    f.material_index = NUMBER[DARK if deep else SHELL]
b.to_mesh(blade.data)
b.free()
blade = tagged(blade, "blade")
skin_of_blade = Skin([blade])
def outside(y, z):
    """A place on the outer side of the blade, z counted along its lean."""
    return skin_of_blade.hit((20, y, z + LEAN * y), (-1, 0, 0), (0, 0, 1))
def inside_of(y, z):
    return skin_of_blade.hit((0.0, y, z + LEAN * y), (1, 0, 0), (0, 0, 1))
with_blade = []
for z in (-7.6, -6.55, -2.75, -2.0):                                    # ribs on its inner side
    i = at_bow(z, 1) - 0.24
    line = [(0.10 * i + 0.03, at_bow(z, 2) - 0.50), (i - 0.015, 0.26 * at_bow(z, 2)), (i - 0.015, 0.34 * at_bow(z, 3)), (0.10 * i + 0.03, at_bow(z, 3) + 0.50)]
    for p, q in zip(line, line[1:]):
        p, q = Vector((p[0], p[1], z + LEAN * p[1])), Vector((q[0], q[1], z + LEAN * q[1]))
        with_blade.append(pipe([tuple(p), tuple(q)], 0.035, STEEL, 8))
for y, z, w, l in ((0.33, -6.4, 0.30, 0.9), (-0.36, -6.35, 0.30, 0.9), (0.32, -3.45, 0.34, 0.9), (-0.36, -3.5, 0.34, 0.9), (0.33, -7.95, 0.36, 0.5), (-0.55, -7.95, 0.40, 0.5)):      # plates against the heat, a finger before it
    m = inside_of(y, z)
    with_blade += [moved(box((0, 0.028, 0), (w, 0.016, l), STEEL, 0.006), m)] + [moved(box((a * (w / 2 - 0.05), 0.012, b_ * (l / 2 - 0.06)), (0.04, 0.03, 0.04), DARK), m) for a in (-1, 1) for b_ in (-1, 1)]
for y in (0.52, -0.86):                                                 # what feeds them, along the whole blade
    line = [inside_of(y, z) for z in np.linspace(-8.2, -2.0, 9)]
    with_blade.append(pipe([tuple(m @ Vector((0, 0.045, 0))) for m in line], 0.030, DARK, 8))
for y, z0, z1 in GILLS:                                                 # a frame around each gill
    for dy, e in ((0.118, 0.10), (-0.118, 0.0)):
        line = [outside(y + dy, z).translation + 0.004 * Vector((1, 0, 0)) for z in np.linspace(z0 + 0.02, z1 - 0.02, 7)]
        with_blade.append(pipe([tuple(p) for p in line], 0.020, STEEL, 8))
edge = [Vector((0.030, y, z)) for y, z in [(0.86, -9.82 + LEAN * 0.86), (-1.20, -9.84 - LEAN * 1.20)]]
with_blade.append(pipe([tuple(p) for p in edge], 0.032, STEEL, 8))
slabs = []                                                              # armour bolted onto it, in two sheets
for y, z, w, l in ((1.10, -3.15, 0.85, 1.7), (-1.28, -3.35, 0.60, 1.9)):
    m = outside(y, z)
    slabs.append(tagged(slab_on(m, clipped(round_([(-w / 2, -l / 2), (w / 2, -l / 2), (w / 2, l / 2), (-w / 2, l / 2)]), 0.12), 0.050, SHELL, 0.020), "blade"))
    for a in (-1, 1):
        for b_ in np.linspace(-l / 2 + 0.15, l / 2 - 0.15, 3):
            with_blade.append(moved(lathe([(0, 0.018), (0.026, 0.018), (0.031, 0.008), (0.040, 0.006), (0.040, -0.004), (0, -0.004)][::-1], 6, (0, 0, 0), STEEL), m @ T(a * (w / 2 - 0.10), 0.050, float(b_)) @ Matrix.Rotation(-math.pi / 2, 4, "X")))
with_blade += slabs
# where its two rams push: an eye on a plate; the same places in mounts.cpp
PUSH = [(y, -4.95) for y in (0.31, -0.37)]
pushes = []
for y, z in PUSH:
    m = inside_of(y, z)
    with_blade += [moved(box((0, 0.012, 0), (0.24, 0.03, 0.30), STEEL, 0.01), m), moved(box((0.055, 0.07, 0), (0.030, 0.13, 0.13), STEEL, 0.01), m), moved(box((-0.055, 0.07, 0), (0.030, 0.13, 0.13), STEEL, 0.01), m)]
    pushes.append(m @ Vector((0, 0.10, 0)))

# ---- between them the gun: a beam from the body, three bundles of coils on it, and what the light comes out of
gun = [moved(box((0, -0.12, -4.35), (0.24, 1.75, 5.1), LOWER, 0.05), rake(LEAN)), moved(box((0, -0.12, -3.6), (0.34, 2.3, 2.6), MACHINE, 0.06), rake(LEAN))]
COILS = (0.50, -0.12, -0.74)
for y in COILS:
    at = T(0, y, LEAN * y)
    gun += [moved(lathe([(0, -7.9), (0.150, -7.9), (0.185, -7.75), (0.185, -7.15), (0.150, -7.05), (0.135, -7.05), (0.135, -1.6), (0, -1.6)], 28, (0, 0, 0), STEEL), at), moved(lathe([(0, -7.915), (0.11, -7.935), (0.12, -7.90), (0, -7.88)][::-1], 24, (0, 0, 0), GLASS), at)]
    for i, z in enumerate(np.arange(-6.85, -2.2, 0.36)):
        r = float(np.interp(z, [-6.9, -5.6, -2.2], [0.215, 0.285, 0.300]))
        gun.append(moved(lathe([(0.13, z), (r - 0.015, z + 0.005), (r, z + 0.03), (r, z + 0.17), (r - 0.015, z + 0.195), (0.13, z + 0.20)], 28, (0, 0, 0), "copper" if i % 2 else MACHINE), at))
    gun += [moved(pipe([(s_ * 0.16, 0.16, -6.9), (s_ * 0.25, 0.235, -5.5), (s_ * 0.25, 0.25, -2.0)], 0.018, DARK, 8), at) for s_ in (1, -1)]
gun += [moved(box((0, -0.12, z), (0.52, 1.86, 0.10), STEEL, 0.02), rake(LEAN)) for z in (-5.72, -4.28, -2.84)]
middle += gun

# ---- the body behind them: flat sides, sloped above and below
SMALL = [(0, 2.02), (0.34, 1.98), (0.96, 0.82), (0.96, -0.82), (0.34, -1.70), (0, -1.74)]                   # what of it lies inside the blades
ROWS = [(-2.25, SMALL), (-1.37, SMALL), (-1.28, [(0, 3.14), (0.90, 3.09), (1.52, 1.46), (1.52, -1.22), (0.60, -2.80), (0, -2.85)]), (1.4, [(0, 3.22), (0.94, 3.17), (1.68, 1.52), (1.68, -1.25), (0.66, -2.92), (0, -2.97)]), (4.3, [(0, 2.78), (0.68, 2.73), (1.30, 1.30), (1.30, -1.10), (0.55, -2.52), (0, -2.57)])]
many, LINES = rows_through(bent(ROWS, 0.14), 0.5)
b = cage(many)
painted_faces(b, SHADE)
rounded_creases(b, 0.06, 6, 3)
hull = tagged(moved(thing(b), rake(LEAN)), "hull")
whole_hull = copy(hull)

# ---- hips: what turns it, and where its heat goes
HIP = ((-1.1, 1.95, 0.22, 0.44, 0.50), (0.7, 2.42, 0.12, 0.92, 1.18), (4.1, 2.50, 0.02, 0.92, 1.18), (6.0, 2.34, -0.02, 0.60, 0.68))
hip = tagged(shell(bent([(z, [(x + a, y + b_) for a, b_ in ((0.34 * w, h), (w, 0.40 * h), (w, -0.55 * h), (0.34 * w, -h), (-w, -0.7 * h), (-w, 0.75 * h))]) for z, x, y, w, h in HIP], 0.13), SHELL, 0.5, 0.05), "hip")

# ---- the seat, high behind the blades, in a hood with a narrow window
SKY_ROWS = [(-0.24, [(0, 3.10), (0.40, 3.07), (0.80, 2.70)]), (0.85, [(0, 3.86), (0.50, 3.82), (0.98, 2.96)]), (2.35, [(0, 4.10), (0.50, 4.06), (0.98, 3.18)])]
more, SKY = rows_through(SKY_ROWS, 0.22)
CROWN = 1.50
g = cage(more, (False, False))
bmesh.ops.bisect_plane(g, geom=[*g.verts, *g.edges, *g.faces], dist=1e-5, plane_co=(0, 0, CROWN + 0.04), plane_no=(0, 0, 1))
layer = g.faces.layers.int["strip"]
bmesh.ops.delete(g, geom=[f for f in g.faces if f[layer] == 0 and f.calc_center_median().z > CROWN + 0.04], context="FACES")
painted_faces(g, GLASS)
glass = thing(g)
c = cage(rows_through([(z, [(0, SKY(z)[0][1] + 0.05), (SKY(z)[1][0] - 0.02, SKY(z)[1][1] + 0.05), (SKY(z)[1][0] + 0.06, SKY(z)[1][1] - 0.05), (SKY(z)[1][0] - 0.02, SKY(z)[1][1] - 0.06), (0, SKY(z)[0][1] - 0.06)]) for z in (CROWN, 1.95, 2.42)], 0.3)[0])
painted_faces(c, SHELL)
rounded_creases(c, 0.020, 8, 3)
crown = tagged(thing(c), "hood")
CO = []
for z, dy in ((-0.34, 0.05), (0.85, 0), (2.75, 0)):
    sx, sy = SKY(min(max(z, -0.24), 2.35))[2][:2]
    CO.append((z, [(0, sy - dy - 0.02), (sx, sy - dy - 0.02), (sx + 0.12, sy - dy - 0.26), (sx + 0.10, sy - 0.9), (0, sy - 0.9)]))
c = cage(rows_through(CO, 0.4)[0])
painted_faces(c, SHELL)
rounded_creases(c, 0.040, 8, 3)
coaming = tagged(thing(c), "coaming")
seat_hole = loft([[(x, y, z) for x, y in ((-w, lo), (w, lo), (w, 5.0), (-w, 5.0))] for z, w, lo in ((-0.16, 0.58, 2.20), (0.65, 0.78, 2.14), (2.30, 0.80, 2.14))], "bay")
cut(coaming, copy(seat_hole))
def bar(points, r=0.032, stuff=STEEL, sides=10):
    return pipe([tuple(p) for p in points], r, stuff, sides)
def pane_ring(z):
    p = SKY(z)
    return [Vector((-p[2][0], p[2][1], z)), Vector((-p[1][0], p[1][1], z)), Vector((p[1][0], p[1][1], z)), Vector((p[2][0], p[2][1], z))]
middle += [bar([Vector((s * SKY(z)[k][0], SKY(z)[k][1], z)) for z in np.linspace(-0.21, 2.32, 10)], r, stuff) for s in (1, -1) for k, r, stuff in ((1, 0.032, STEEL), (2, 0.046, SHADE))] + [bar(pane_ring(-0.21), 0.040, SHADE), bar(pane_ring(0.80), 0.030), bar(pane_ring(2.32), 0.050, SHADE)] + [bar(pane_ring(CROWN)[q:q + 2], 0.032) for q in (0, 2)]
EYES = Vector((0, 3.47, 1.25))
seated = cabin.cabin(EYES - Vector((0, 0.735, -0.115)), 0.60, 0.74, 0.60) + bulkhead([(x * 0.96, y - 0.03) for x, y, _ in SKY(2.3)], 2.17, 2.22, 0.9)
lamps = [((0, 3.76, 1.85), (0, 0, 0), 0, (1.3, 0.9, 0.55)), ((0, 3.22, 0.50), (0, -0.88, 0.47), 78, (0.34, 0.16, 0.06))]
c = cage(rows_through(bent([(2.35, [(0, 4.15), (0.56, 4.11), (1.06, 3.22), (1.14, 2.4), (0, 2.4)]), (4.3, [(0, 3.98), (0.54, 3.94), (1.00, 3.08), (1.08, 2.4), (0, 2.4)]), (6.2, [(0, 3.20), (0.40, 3.17), (0.66, 2.84), (0.74, 2.5), (0, 2.5)])], 0.14), 0.5)[0])
painted_faces(c, lambda k, m, n: SHADE if k == -1 else SHELL)
rounded_creases(c, 0.055, 8, 3)
hood = tagged(thing(c), "hood")

# ---------------------------------------------------------------- what sits in its skin
f = Fitted(hull=hull, hip=hip)
on = f.skin
low_side = lambda z: on["hull"].hit((1.17 + 6 * 0.853, -2.08 - 6 * 0.522, z - 0.7), (-0.853, 0.522, 0), (0, 0, 1))         # the slopes of the body, below and above
high_side = lambda z: on["hull"].hit((1.31 + 6 * 0.912, 2.34 + 6 * 0.41, z + 0.8), (-0.912, -0.41, 0), (0, 0, 1))
f.sink("hip", louvres(on["hip"].down(2.62, 0.05), 0.72, 1.1, 0.110, 0.20, 0.5)), f.sink("hip", jets(on["hip"].hit((20, 0.0, 1.30), (-1, 0, 0), (0, 0, 1)), 0.62)), f.sink("hip", jets(on["hip"].down(2.45, 4.55), 0.52)), f.sink("hip", jets(on["hip"].up(2.45, 1.0), 0.56))
f.sink("hip", louvres(on["hip"].hit((20, -0.05, 2.95), (-1, 0, 0), (0, 0, 1)), 0.78, 1.7, 0.110, 0.17, 0.6)), f.sink("hip", slots(on["hip"].down(2.5, 2.7), 2, 0.11, 1.3, 0.28, 0.11, 0.0)), f.sink("hip", workings(on["hip"].up(2.45, 2.9), 0.75, 1.5, 0.28, 5))
f.sink("hull", louvres(low_side(1.2), 0.95, 2.0, 0.110, 0.17, 0.6)), f.sink("hull", workings(low_side(3.3), 0.8, 1.0, 0.28, 8))
f.sink("hull", slots(high_side(2.6), 2, 0.12, 1.5, 0.30, 0.11, 0.1))
EMBER = (7.6, 5.2, 3.0)
for where, x, z, below, strong in (("hip", 2.35, -0.55, False, 0.9), ("hip", 2.45, 1.75, False, 1.0), ("hip", 2.4, 0.1, True, 1.0), ("hull", 0.35, -0.2, True, 1.0), ("hull", 0.35, 2.4, True, 1.0)):
    f.lamp(where, x, z, below, strong, EMBER)
right += f.things
one = Fitted(hood=hood)
one.sink("hood", louvres(one.skin["hood"].down(0, 3.55), 0.74, 1.3, 0.105, 0.17, 0.6)), one.sink("hood", louvres(one.skin["hood"].down(0, 5.25), 0.55, 0.9, 0.105, 0.17, 0.6))
middle += one.things + antenna(one.skin["hood"].down(-0.34, 4.45), 0.7) + antenna(one.skin["hood"].down(0.30, 4.55), 0.45)
m = one.skin["hood"].down(0, 2.62)
middle += small_lamp(m)
at, way = lamp_of(m)
lamps.append((tuple(at), tuple(way), 62, EMBER))
lamps += f.lamps
keel = Skin([hull])
middle += [t for z in (2.9, 3.7) for t in grip(one.skin["hood"].hit((20, 3.55, z), (-1, 0, 0), (0, 0, 1)), 0.34, 0.06)]
# the hinges: three barrels along the axis on which each blade turns, on brackets of the body
for y in (1.75, 0.1, -1.55):
    p = HINGE + AXIS * (y / AXIS.y)
    turn_ = AXIS.to_track_quat("Z", "Y").to_matrix().to_4x4()
    m = T(*p) @ turn_
    right += [moved(lathe([(0, -0.26), (0.085, -0.26), (0.100, -0.24), (0.100, 0.24), (0.085, 0.26), (0, 0.26)][::-1], 24, (0, 0, 0), STEEL), m), moved(lathe([(0, -0.31), (0.045, -0.31), (0.045, 0.31), (0, 0.31)][::-1], 12, (0, 0, 0), DARK), m), box(tuple(p + Vector((-0.19, 0, 0.16))), (0.30, 0.32, 0.30), LOWER, 0.03)]
# what the rams stand on: an eye at the side of the gun's beam
STAND = [(y, -3.72) for y, _ in PUSH]
for y, z in STAND:
    right += [box((0.21, y, z + LEAN * y), (0.12, 0.22, 0.34), STEEL, 0.015), box((0.29, y + 0.055, z + LEAN * y), (0.13, 0.030, 0.13), STEEL, 0.01), box((0.29, y - 0.055, z + LEAN * y), (0.13, 0.030, 0.13), STEEL, 0.01)]
# between body and hip: what feeds both
for dy, r, stuff in ((0.42, 0.065, STEEL), (0.22, 0.045, "copper"), (-0.50, 0.075, MACHINE)):
    right.append(pipe([(1.3, dy + 0.2, 4.15), (1.45, dy + 0.1, 4.7), (1.75, dy * 0.8, 5.25), (2.1, dy * 0.6, 5.5)], r, stuff, 12))

# ---- three engines above each other in an open frame: nothing covers them
MOUTHS = (1.85, 0.05, -1.75)
def mouth(y):
    o = lambda w, h, c: chamfered(w, h, c, 0, y)
    out = [tube_of(o, [(5.55, 0.80, 0.56, 0.22), (6.55, 0.80, 0.56, 0.22), (6.60, 0.90, 0.66, 0.26), (6.78, 0.90, 0.66, 0.26), (6.82, 0.82, 0.58, 0.23), (7.60, 0.94, 0.70, 0.28), (7.66, 0.93, 0.69, 0.28), (7.62, 0.89, 0.65, 0.26), (6.9, 0.74, 0.50, 0.20), (6.3, 0.60, 0.38, 0.15)], MACHINE), box((0, y, 6.34), (1.06, 0.66, 0.03), FIRE)]
    for z in np.arange(5.70, 6.50, 0.155):                            # ribs that carry heat away
        out.append(tube_of(o, [(z, 0.79, 0.55, 0.22), (z, 0.925, 0.685, 0.27), (z + 0.045, 0.925, 0.685, 0.27), (z + 0.045, 0.79, 0.55, 0.22)], "copper" if y == MOUTHS[1] else STEEL))
    # plates over the mouth, each with its own small ram; the corners stay open, so one sees the tube below them
    for a in (-0.46, 0.0, 0.46):
        for s_ in (1, -1):
            out += [box((a, y + s_ * 0.690, 7.22), (0.42, 0.045, 0.80), MACHINE, 0.012, Matrix.Rotation(-s_ * 0.150, 4, "X")), pipe([(a, y + s_ * 0.70, 6.70), (a, y + s_ * 0.755, 7.10)], 0.022, STEEL, 8)]
    for s_ in (1, -1):
        out += [box((s_ * 0.925, y, 7.22), (0.045, 0.74, 0.80), MACHINE, 0.012, Matrix.Rotation(s_ * 0.150, 4, "Y")), pipe([(s_ * 0.935, y + 0.18, 6.70), (s_ * 0.99, y + 0.18, 7.10)], 0.022, STEEL, 8), pipe([(s_ * 0.935, y - 0.18, 6.70), (s_ * 0.99, y - 0.18, 7.10)], 0.022, STEEL, 8)]
    out += [box((a, y, 7.05), (0.030, 0.94, 0.40), STEEL, 0.006) for a in (-0.36, 0.0, 0.36)]
    # a pump before it, with its wheel house and bolts
    out += [moved(lathe([(0, 4.45), (0.42, 4.45), (0.50, 4.55), (0.50, 4.85), (0.62, 4.95), (0.62, 5.25), (0.48, 5.38), (0.40, 5.60), (0, 5.60)], 32, (0, 0, 0), MACHINE), T(0, y, 0)), moved(lathe([(0.60, 5.00), (0.67, 5.02), (0.67, 5.18), (0.60, 5.20)], 32, (0, 0, 0), STEEL), T(0, y, 0))]
    out += [box((0.60 * math.cos(w), y + 0.60 * math.sin(w), 5.10), (0.07, 0.07, 0.30), DARK, 0.01) for w in np.linspace(0, 2 * math.pi, 10, endpoint=False)]
    return out
for y in MOUTHS:
    middle += [moved(t, T(0, 0, LEAN * y)) for t in mouth(y)]
bones = []
for i, y in enumerate(MOUTHS):
    bones += [moved(t, T(0, 0, LEAN * y)) for t in (pipe([(0.55, y + 0.20, 4.50), (0.98, y + 0.34, 4.75), (1.02, y + 0.36, 5.5), (0.86, y + 0.30, 5.95)], 0.075, STEEL, 12), pipe([(0.45, y - 0.30, 4.45), (0.88, y - 0.46, 4.80), (0.96, y - 0.50, 5.7), (0.84, y - 0.42, 6.55)], 0.050, "copper", 10), pipe([(0.60, y, 5.3), (1.00, y, 5.45), (1.02, y - 0.1, 6.3), (0.84, y - 0.05, 6.7)], 0.035, DARK, 8))]
bones += [moved(box((1.13, 0.05, z), (0.13, 5.25, 0.20), LOWER, 0.03), rake(LEAN)) for z in (4.62, 6.02)] + [box((1.13, y, 5.35 + LEAN * y), (0.11, 0.18, 1.9), LOWER, 0.03) for y in (2.55, 0.95, -0.85, -2.45)]
bones += [pipe([(1.13, y0, 4.7 + LEAN * y0), (1.13, y1, 5.95 + LEAN * y1)], 0.045, STEEL, 10) for y0, y1 in ((2.5, 1.0), (0.85, -0.75), (-0.95, -2.4))]
right += bones
middle += [box((0, y, z + LEAN * y), (2.3, 0.14, 0.18), LOWER, 0.03) for y in (2.62, -2.52) for z in (4.62, 6.02)] + [box((0, y, 4.42 + LEAN * y), (1.9, 1.5, 0.16), "bay") for y in MOUTHS]
right += [box((1.17, 2.62, 6.12 + LEAN * 2.62), (0.05, 0.10, 0.26), RED, 0.012), box((2.98, 0.12, 5.35), (0.04, 0.08, 0.34), RED, 0.012)]

# ---- the holes
f.cut({"hull": [seat_hole]})
one.cut()
hull_half = right_half(hull)
middle += [hood, crown, coaming]
right += [hull_half, hip]

# book-begin: blades-clear
# Nothing may be in the way of the blades, shut, open and on the way.
from mathutils.bvhtree import BVHTree
def tree_of(things, m=Matrix()):
    v, q = [], []
    for t in things:
        n = len(v)
        v += [m @ p.co for p in t.data.vertices]
        q += [[n + i for i in p.vertices] for p in t.data.polygons]
    return BVHTree.FromPolygons(v, q)
still = tree_of([t for t in [*gun, hip, hull_half, coaming, hood, crown]])
swing = lambda share: T(*HINGE) @ Matrix.Rotation(math.radians(-OPENS * share), 4, AXIS) @ T(*-HINGE)
hits = {share: len(tree_of([blade, *with_blade], swing(share)).overlap(still)) for share in (0, 0.1, 0.25, 0.5, 0.75, 1)}
print("BLADES", hits)
# book-end: blades-clear
for (y, z), p in zip(STAND, pushes):
    a = Vector((0.31, y, z + LEAN * y))
    print("RAM", " ".join(f"{x:.4f}" for x in a), "|", " ".join(f"{x:.4f}" for x in p), "| long", " ".join(f"{(swing(s) @ p - a).length:.3f}" for s in (0, 0.5, 1)))

# ---------------------------------------------------------------- its paint: old bone over soot, and red where it wants to be seen. Nobody has cleaned it
COLOURS = {SHELL: BONE[:2], SHADE: SOOT[:2], LINE: RED_[:2], LOWER: ((0.050, 0.050, 0.050), 0.48), SEAM: ((0.028, 0.028, 0.028), 0.62)}
BURNT = [((0, 0.05, 7.2), 2.6, 0.9), ((2.5, 0.0, 1.4), 0.6, 0.4), ((2.45, 1.1, 4.6), 0.5, 0.35), ((0, -0.3, -9.6), 1.5, 0.85), ((0.9, 0.0, -6.6), 1.0, 0.5)]
HANDS = [((1.0, 3.3, 1.2), 0.9), ((2.5, 0.5, 2.8), 1.2), ((1.3, 0, -1.5), 1.4)]


def drawn():
    d = skin.Plan()
    d.SCALE, d.WIDE, d.HIGH, d.LOW = 160.0, 11.0, 4.6, -3.6
    for view in ("right", "left"):
        for k in range(7):                                       # whom it has met
            plated.lettered(d, view, "words", "I" if k not in (3,) else "I", (-2.70 + 0.14 * k + (0.10 if k > 3 else 0), 1.75), 0.26, 0)
    return d


def its_paint(t):
    look = plated.Look(t)
    p, n = t.at, t.normal
    x, y, z = np.abs(p[:, 0]), p[:, 1], p[:, 2]
    along = z - LEAN * y                                         # along a blade, as it leans
    is_ = {k: t.tag == k for k in ("hull", "hip", "blade", "hood", "coaming")}
    A, X, Y, Z, F = (lambda q: np.abs(q[:, 0])), (lambda q: q[:, 0]), (lambda q: q[:, 1]), (lambda q: q[:, 2]), plated.field
    V = lambda q: q[:, 2] - LEAN * q[:, 1]
    size = (0.85, 2.5)
    for s_, seed in ((1, 11), (-1, 12)):
        F(look, is_["blade"] & (p[:, 0] * s_ > 0), Y, V, (-3.1, 3.4, -9.95, -1.35), seed, size, [("v", -8.3), ("v", -4.4), ("v", -2.55), ("u", 0.96), ("u", -1.02)], things=0.8)
    side = np.abs(n[:, 0]) > 0.6
    F(look, is_["hull"] & side, Y, V, (-3.0, 3.3, -2.3, 4.3), 13, size, [("v", 0.2), ("v", 2.3)]), F(look, is_["hull"] & ~side, A, V, (0, 1.7, -2.3, 4.3), 14, size, [("v", 0.2), ("v", 2.3)])
    for w, u, box_, seed in ((n[:, 1] > 0.5, A, (1.4, 3.5), 15), (n[:, 1] < -0.5, A, (1.4, 3.5), 16), (np.abs(n[:, 1]) <= 0.5, Y, (-1.2, 1.4), 17)):
        F(look, is_["hip"] & w, u, Z, (*box_, -1.1, 6.0), seed, (0.7, 2.0), [("v", 0.7), ("v", 4.1)])
    F(look, is_["hood"], lambda q: X(q) + 0.9 * np.maximum(3.7 - q[:, 1], 0) * np.sign(X(q)), Z, (-2.6, 2.6, CROWN, 6.2), 18, (0.7, 2.0), [("v", 2.38), ("v", 4.3), ("u", 0.60), ("u", -0.60)]), F(look, is_["coaming"], Y, Z, (1.4, 3.3, -0.34, 2.75), 19, (0.6, 1.6), things=0.4)
    coat, over = plated.Coat(len(p)), plated.over
    for s, paint in COLOURS.items():
        coat.put(t.is_stuff(s), (*paint, 0.15))
    shell_ = t.is_stuff(SHELL)
    coat.put(shell_, BONE), coat.put(shell_ & is_["coaming"], BLACK)
    blade_ = shell_ & is_["blade"]
    # The chin and the edge that meets others first are bare and burnt; a red band runs down before the hinge, and along the lower third of the blade
    coat.put(blade_ * (1 - over(along, -9.25)), BLACK), coat.put(blade_ * over(along, -2.50) * (1 - over(along, -1.95)), RED_), coat.put(blade_ * over(along, -1.95), SOOT)
    coat.put(blade_ * (1 - over(y, -1.62)) * (1 - over(along, -2.50)) * over(along, -9.25), SOOT)
    coat.put((shell_ & is_["hip"]) * over(z, 3.55) * (1 - over(z, 4.00)), RED_), coat.put((shell_ & is_["hip"]) * over(z, 4.00), SOOT), coat.put((shell_ & is_["hip"]) * (1 - over(y, -0.62)), SOOT)
    coat.put((shell_ & is_["hood"]) * over(z, 4.9), SOOT), coat.put((shell_ & is_["hood"]) * over(z, 4.5) * (1 - over(z, 4.75)), RED_)
    return plated.finished(look, coat.colour, coat.rough, coat.metal, np.ones(len(p), np.float32), drawn(), (0.44, 0.44), (RED_[0], RED_[0]), BURNT, HANDS, worn=1.75)


# ---------------------------------------------------------------- what moves
parts, hangs = {}, {}
for s, name in ((1, "right"), (-1, "left")):
    own = T(s * HINGE.x, HINGE.y, HINGE.z)
    parts[f"blade_{name}"] = [moved(copy(t) if s > 0 else mirrored(t), own.inverted()) for t in [blade, *with_blade]]
    hangs[f"blade_{name}"] = own
size = int(os.environ.get("VKPLAY_SHEET", "4096"))
whole = [*right, *(mirrored(t) for t in right), *middle]
block = moved(box((0, 0.05, 5.9), (2.0, 5.0, 3.0), SHELL), rake(LEAN))
finish("lancer", WHAT, whole, parts, [], ((SHELL, SHADE, LINE, LOWER, SEAM), COLOURS, its_paint, hangs), size, twins=(right, middle, None), glass=[glass], lamps=lamps, inside=seated,
       solid=[whole_hull, *two([copy(blade), hip]), hood, block], closed=two([copy(blade)]))
