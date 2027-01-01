"""The raider that comes from far away, straight and fast, shoots once and is gone: 18 m, high and narrow. Ahead it is one closed hull of armour that ends in a solid beak with a forged edge. Every weapon lies flush in it, in a compartment of its
own: on the crest a long one with two doors, out of which the lance rises; in each flank one whose single door swings up, for a gun. Behind, it is all engine, and bare: who has let it pass has its weak side before him.
  blender --background --factory-startup --python tools/space/lancer.py -- assets/models/space
writes lancer.gltf and .bin: `lancer`, `lancer_fire` in its engines, `lancer_glass`, `lancer_cabin` with its pilot, `lancer_lance` and its doors. Where these are stands once more in mounts.cpp. Made as our own ships are (flowing.py,
fittings.py, plated.py), its lamps are in assets/game/hulls/lamps.txt. Metres, nose along -z. Engines at (0, 1.85, 8.2), (0, 0.05, 7.6) and (0, -1.75, 7.0).
Philipp, 2027-01-01, about its first bow, two blades that swung apart: "It looks like a pistachio that won't open properly"; about a lance in a house on top of the hull: "Remember, retractable weapon compartments just like in ED"."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hull_kit import *
from detail import Skin, antenna, clipped, grip, lens, ram, round_, screws, slab_on
from facets import hole, rim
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

# ---- one closed hull, from the tip of its beak to the engines. All of it leans: its chin is ahead of its crown
LEAN = 0.34                                     # metres back for each metre up
rake = lambda k: Matrix(((1, 0, 0, 0), (0, 1, 0, 0), (0, k, 1, 0), (0, 0, 0, 1)))
hard = lambda rows, step=0.6: rows_through(bent(rows, 0.03), step)[0]
# z, half of its crest, half of its width, and how high: crest, upper edge, lower edge, keel
ROWS = ((-8.95, 0.15, 0.20, -1.25, -1.42, -1.72, -2.20), (-7.60, 0.40, 0.98, 1.20, 0.02, -1.44, -2.90), (-5.0, 0.64, 1.53, 1.94, 0.72, -1.30, -3.04), (-1.2, 0.74, 1.70, 3.02, 1.38, -1.26, -3.06), (1.6, 0.80, 1.70, 3.20, 1.52, -1.25, -3.02), (4.3, 0.68, 1.30, 2.76, 1.30, -1.10, -2.56))
b = cage(hard([(z, [(0, t), (a, t), (w, m), (w, n), (0.60 * a + 0.05, bo), (0, bo)]) for z, a, w, t, m, n, bo in ROWS], 0.5))
painted_faces(b, lambda k, m, n: LOWER if k >= 3 else SHELL)
rounded_creases(b, 0.045, 6, 3)
hull = tagged(moved(thing(b), rake(LEAN)), "hull")
whole_hull = copy(hull)
RIDGE = [Vector((0, t, z + LEAN * t)) for z, t in ((-6.75, 1.44), (-7.60, 1.20), (-8.28, -0.02), (-8.95, -1.25), (-9.02, -1.75), (-8.90, -2.26), (-8.1, -2.66), (-7.2, -2.94))]
def edge_bar():
    """What meets others first: a forged bar over the ridge of the beak, from its brow to its chin."""
    e, rings = bmesh.new(), []
    for i, p in enumerate(RIDGE):
        out, w = (p - Vector((0, -1.0, -6.4))).normalized(), 0.20 if i in (0, len(RIDGE) - 1) else 0.30
        rings.append([e.verts.new(p + Vector((s * w, 0, 0)) + h * out) for s, h in ((-1, -0.30), (-0.84, 0.085), (0.84, 0.085), (1, -0.30))])
    for q, r in zip(rings, rings[1:]):
        for k in range(4):
            e.faces.new((q[k], q[(k + 1) % 4], r[(k + 1) % 4], r[k]))
    e.faces.new(rings[0]), e.faces.new(rings[-1][::-1])
    bmesh.ops.recalc_face_normals(e, faces=e.faces)
    bmesh.ops.bevel(e, geom=[q for q in e.edges if q.calc_face_angle(0) > math.radians(30)], offset=0.030, segments=2, profile=0.5, affect="EDGES")
    t = thing(e)
    for q in t.data.polygons:
        q.material_index = NUMBER[SHADE]
    return tagged(t, "bar")
bar_ = edge_bar()
middle.append(bar_)
skin_of_bar = Skin([bar_])
for y in (-1.45, -0.95, -0.45, 0.05, 0.55):                              # what holds it
    for x in (-0.14, 0.14):
        m = skin_of_bar.hit((x, y, -20), (0, 0, 1), (0, 1, 0))
        middle.append(moved(lathe([(0, 0.022), (0.030, 0.022), (0.038, 0.012), (0.052, 0.008), (0.052, -0.006), (0, -0.006)][::-1], 6, (0, 0, 0), STEEL), m @ Matrix.Rotation(-math.pi / 2, 4, "X")))
# ---- the compartments: where each lies on the skin (x across, y out, z back), how wide, long and deep
def lying(m, out=0.010):
    y = Vector(m.col[1][:3])
    return frame_at(m.translation + out * y, y)
skin_of_hull = Skin([whole_hull])
LW, LL, LD, GW, GL, GD = 0.84, 3.55, 0.98, 0.86, 3.20, 0.82
LANCE = lying(skin_of_hull.hit((0, 20, -2.30), (0, -1, 0), (0, 0, 1)))
m = skin_of_hull.hit((20, -0.22, -3.20), (-1, 0, 0), (0, 0, 1))
out = Vector(m.col[1][:3])
back = Vector((0, -1, 0)).cross(out).normalized()
down = out.cross(back)
GUNS = Matrix.Translation(m.translation + 0.010 * out) @ Matrix((down, out, back)).transposed().to_4x4()          # x down, y out, z back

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
c = cage(rows_through(bent([(2.35, [(0, 4.15), (0.56, 4.11), (1.13, 3.20), (1.23, 2.4), (0, 2.4)]), (4.3, [(0, 3.98), (0.54, 3.94), (1.05, 3.08), (1.14, 2.4), (0, 2.4)]), (6.2, [(0, 3.20), (0.40, 3.17), (0.66, 2.84), (0.74, 2.5), (0, 2.5)])], 0.14), 0.5)[0])
painted_faces(c, lambda k, m, n: SHADE if k == -1 else SHELL)
rounded_creases(c, 0.055, 8, 3)
hood = tagged(thing(c), "hood")

# ---------------------------------------------------------------- what sits in its skin
f = Fitted(hull=hull, hip=hip)
on = f.skin
low_side = lambda z: on["hull"].hit((1.17 + 6 * 0.853, -2.08 - 6 * 0.522, z - 0.7), (-0.853, 0.522, 0), (0, 0, 1))         # the slopes of the body, below and above
high_side = lambda z: on["hull"].hit((1.46 + 6 * 0.912, 2.00 + 6 * 0.41, z + 0.7), (-0.912, -0.41, 0), (0, 0, 1))
f.sink("hip", louvres(on["hip"].down(3.06, 2.05), 0.66, 1.5, 0.110, 0.20, 0.5)), f.sink("hip", jets(on["hip"].hit((20, 0.0, 1.30), (-1, 0, 0), (0, 0, 1)), 0.62)), f.sink("hip", jets(on["hip"].down(2.45, 4.55), 0.52)), f.sink("hip", jets(on["hip"].up(2.45, 1.0), 0.56))
f.sink("hip", louvres(on["hip"].hit((20, -0.05, 2.95), (-1, 0, 0), (0, 0, 1)), 0.78, 1.7, 0.110, 0.17, 0.6)), f.sink("hip", slots(on["hip"].down(2.5, 2.7), 2, 0.11, 1.3, 0.28, 0.11, 0.0)), f.sink("hip", workings(on["hip"].up(2.30, 2.9), 0.75, 1.5, 0.28, 5))
f.sink("hull", louvres(low_side(0.35), 0.90, 1.7, 0.110, 0.17, 0.6)), f.sink("hull", workings(low_side(3.3), 0.8, 1.0, 0.28, 8))
f.sink("hull", slots(high_side(2.6), 2, 0.12, 1.5, 0.30, 0.11, 0.1))
EMBER = (7.6, 5.2, 3.0)
for where, x, z, below, strong in (("hip", 2.35, -0.55, False, 0.9), ("hip", 2.45, 1.75, False, 1.0), ("hip", 2.4, 0.1, True, 1.0), ("hull", 0.35, -0.2, True, 1.0), ("hull", 0.35, 2.4, True, 1.0)):
    f.lamp(where, x, z, below, strong, EMBER)
one = Fitted(hood=hood)
one.sink("hood", louvres(one.skin["hood"].down(0, 3.55), 0.74, 1.3, 0.105, 0.17, 0.6)), one.sink("hood", louvres(one.skin["hood"].down(0, 5.25), 0.55, 0.9, 0.105, 0.17, 0.6))
middle += one.things + antenna(one.skin["hood"].down(-0.34, 4.45), 0.7) + antenna(one.skin["hood"].down(0.30, 4.55), 0.45)
m = one.skin["hood"].down(0, 2.62)
middle += small_lamp(m)
at, way = lamp_of(m)
lamps.append((tuple(at), tuple(way), 62, EMBER))
middle += [t for z in (2.9, 3.7) for t in grip(one.skin["hood"].hit((20, 3.55, z), (-1, 0, 0), (0, 0, 1)), 0.34, 0.06)]
flank = lambda y, z: on["hull"].hit((20, y, z + LEAN * y), (-1, 0, 0), (0, 0, 1))
f.sink("hull", jets(flank(-0.95, -6.75), 0.44)), f.sink("hull", slots(flank(-0.55, -5.62), 3, 0.10, 0.80, 0.25, 0.11, 0.0)), f.sink("hull", workings(flank(-2.10, -4.1), 0.62, 1.45, 0.26, 11)), f.sink("hull", louvres(flank(-2.15, -6.2), 0.50, 1.0, 0.100, 0.15, 0.6))
f.lamp("hull", 0.50, -5.05, False, 0.8, EMBER)
right += f.things
lamps += f.lamps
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
f.cut({"hull": [seat_hole, hole(LANCE, LW, LL, LD), hole(GUNS, GW, GL, GD), mirrored(hole(GUNS, GW, GL, GD))]})
one.cut()
hull_half = right_half(hull)
middle += [hood, crown, coaming, *rim(LANCE, LW, LL)]
right += [hull_half, hip, *rim(GUNS, GW, GL)]

# ---------------------------------------------------------------- what moves, each around a place of its own
def lance():
    """Two prongs with the light between them, and eight coils behind: 3.2 m. It turns on a fork close to its rear end, which so stays clear of its compartment."""
    out = [box((0, s_ * 0.125, -1.12), (0.19, 0.065, 1.05), STEEL, 0.018) for s_ in (1, -1)] + [box((0, s_ * 0.140, -1.54), (0.24, 0.070, 0.18), DARK, 0.015) for s_ in (1, -1)]
    out += [box((0, 0, -0.60), (0.34, 0.34, 0.14), STEEL, 0.03), box((0, 0, 0.45), (0.24, 0.24, 2.0), DARK, 0.03), box((0, 0, 1.35), (0.40, 0.36, 0.44), STEEL, 0.04)]
    for i in range(8):
        out.append(moved(loft([[(x, y, z) for x, y in chamfered(0.215 * k, 0.195 * k, 0.07)] for z, k in ((0, 0.9), (0.02, 1), (0.14, 1), (0.16, 0.9))], "copper" if i % 2 == 0 else DARK), T(0, 0, -0.48 + 0.205 * i)))
    out += [pipe([(s_ * 0.18, 0.15, -0.55), (s_ * 0.222, 0.16, -0.35), (s_ * 0.222, 0.16, 1.2)], 0.015, DARK, 6) for s_ in (1, -1)]
    return [moved(t, T(0, 0, -0.80)) for t in out]
def leaf(wide, long_, ways, clasps=True):
    """A door, shut, in a frame on its hinge; it lies along x towards ways. Outside it is the hull, inside ribs."""
    w, l = wide - 0.020, long_ - 0.024
    out = [tagged(moved(box((0, 0, 0), (w, 0.046, l), SHELL, 0.010), T(ways * (w / 2 + 0.010), -0.014, 0)), "door")]
    many = max(3, round(l / 0.55))
    out += [box((ways * (w / 2 + 0.01), -0.054, z), (w * 0.84, 0.036, 0.06), STEEL, 0.008) for z in np.linspace(-l / 2 + 0.18, l / 2 - 0.18, many)] + [box((ways * x, -0.054, 0), (0.045, 0.030, l * 0.92), STEEL, 0.006) for x in (0.16 * w + 0.05, 0.86 * w)]
    return out + [moved(lathe([(0, -0.13), (0.032, -0.13), (0.032, 0.13), (0, 0.13)][::-1], 12, (0, 0, 0), DARK), T(0, -0.040, z)) for z in np.linspace(-l / 2 + 0.35, l / 2 - 0.35, 4)]
takes("gun", CANNON, 0.80, 0.34, 0.21, GW, GL, GD), takes("lance", (0.25, 0.22, 0.22, 2.44, 0.78), 1, 0.42, 0.83, LW, LL, LD)
parts, hangs = {"lance": lance()}, {}
for s_, n in ((1, "right"), (-1, "left")):
    parts[f"lance_door_{n}"], hangs[f"lance_door_{n}"] = leaf(LW / 2, LL, -s_), LANCE @ T(s_ * LW / 2, 0, 0)
GUN_DOOR = GUNS @ T(-GW / 2, 0, 0)               # on its upper edge
MIRROR = Matrix.Scale(-1, 4, (1, 0, 0))
parts["gun_door_right"], hangs["gun_door_right"] = leaf(GW, GL, 1), GUN_DOOR
parts["gun_door_left"], hangs["gun_door_left"] = [moved(t, Matrix.Rotation(math.pi, 4, "Y")) for t in leaf(GW, GL, -1)], MIRROR @ GUN_DOOR @ Matrix.Scale(-1, 4, (0, 0, 1))

# book-begin: lancer-clear
# Nothing that moves may go through the ship, in, out and on the way.
from mathutils.bvhtree import BVHTree
def tree_of(things, m=Matrix()):
    v, q = [], []
    for t in things:
        n = len(v)
        v += [m @ p.co for p in t.data.vertices]
        q += [[n + i for i in p.vertices] for p in t.data.polygons]
    return BVHTree.FromPolygons(v, q)
around = tree_of([hull, hip, hood, coaming, bar_, *rim(LANCE, LW, LL)[:0]])
def goes(n, share):
    """Where it is while its compartment opens: a share from 0 to 1."""
    if n == "lance":                            # along its compartment until it is out of it, then level
        up = -0.42 + 0.90 * share
        at, level = LANCE @ Vector((0, up, 0.83)), Matrix.Translation(LANCE.translation).inverted() @ LANCE
        q = level.to_quaternion().slerp(Matrix().to_quaternion(), min(1, max(0, (share - 0.6) / 0.4)))
        return Matrix.Translation(at) @ q.to_matrix().to_4x4()
    return hangs[n] @ Matrix.Rotation(math.radians({"lance_door_right": -165, "lance_door_left": 165, "gun_door_right": 112}[n] * share), 4, "Z")
for n in ("lance", "lance_door_right", "lance_door_left", "gun_door_right"):
    print("CLEAR", n, {share: len(tree_of(parts[n] if n == "lance" else parts[n][:-4], goes(n, share)).overlap(around)) for share in (0, 0.1, 0.25, 0.5, 0.75, 1)})
for n, m, size_ in (("lance", LANCE, (LW, LL, LD)), ("guns", GUNS, (GW, GL, GD))):
    print("PLACE", n, " ".join(f"{x:.4f}" for x in m.translation), "| x", " ".join(f"{x:.5f}" for x in m.col[0][:3]), "| out", " ".join(f"{x:.5f}" for x in m.col[1][:3]), "|", size_)
# book-end: lancer-clear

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
    along = z - LEAN * y                                         # along the ship, as it leans
    is_ = {k: t.tag == k for k in ("hull", "hip", "hood", "coaming", "bar", "door")}
    A, X, Y, Z, F = (lambda q: np.abs(q[:, 0])), (lambda q: q[:, 0]), (lambda q: q[:, 1]), (lambda q: q[:, 2]), plated.field
    V = lambda q: q[:, 2] - LEAN * q[:, 1]
    size = (0.85, 2.5)
    side = np.abs(n[:, 0]) > 0.6
    lines = [("v", -7.0), ("v", -5.0), ("v", -1.2), ("v", 1.6)]
    for s_, seed in ((1, 11), (-1, 12)):
        F(look, is_["hull"] & side & (p[:, 0] * s_ > 0), Y, V, (-3.1, 3.2, -9.0, 4.3), seed, size, lines, things=0.8)
    F(look, is_["hull"] & ~side & (n[:, 1] > 0), X, V, (-1.7, 1.7, -9.0, 4.3), 13, size, lines), F(look, is_["hull"] & ~side & (n[:, 1] <= 0), X, V, (-1.7, 1.7, -9.0, 4.3), 14, size, [*lines, ("u", 0.0)])
    F(look, is_["bar"], Y, X, (-3.0, 1.6, -0.4, 0.4), 20, (1.2, 2.0), things=0.0)
    for w, u, box_, seed in ((n[:, 1] > 0.5, A, (1.4, 3.5), 15), (n[:, 1] < -0.5, A, (1.4, 3.5), 16), (np.abs(n[:, 1]) <= 0.5, Y, (-1.2, 1.4), 17)):
        F(look, is_["hip"] & w, u, Z, (*box_, -1.1, 6.0), seed, (0.7, 2.0), [("v", 0.7), ("v", 4.1)])
    F(look, is_["hood"], lambda q: X(q) + 0.9 * np.maximum(3.7 - q[:, 1], 0) * np.sign(X(q)), Z, (-2.6, 2.6, CROWN, 6.2), 18, (0.7, 2.0), [("v", 2.38), ("v", 4.3), ("u", 0.60), ("u", -0.60)]), F(look, is_["coaming"], Y, Z, (1.4, 3.3, -0.34, 2.75), 19, (0.6, 1.6), things=0.4)
    coat, over = plated.Coat(len(p)), plated.over
    for s, paint in COLOURS.items():
        coat.put(t.is_stuff(s), (*paint, 0.15))
    shell_ = t.is_stuff(SHELL)
    coat.put(shell_, BONE), coat.put(shell_ & is_["coaming"], BLACK)
    body_ = shell_ & (is_["hull"] | is_["door"])
    # Bone as far as the seat, a red band, and behind it soot; the beak is burnt by what it has flown through, and its edge is bare. The doors are dark: one sees where each weapon lies
    coat.put(body_ * (1 - over(along, -7.35)), SOOT), coat.put(body_ * over(along, -1.12) * (1 - over(along, -0.62)), RED_), coat.put(body_ * over(along, -0.62), SOOT)
    coat.put(shell_ & is_["door"], SOOT)
    coat.put((shell_ & is_["hip"]) * over(z, 3.55) * (1 - over(z, 4.00)), RED_), coat.put((shell_ & is_["hip"]) * over(z, 4.00), SOOT), coat.put((shell_ & is_["hip"]) * (1 - over(y, -0.62)), SOOT)
    coat.put((shell_ & is_["hood"]) * over(z, 4.9), SOOT), coat.put((shell_ & is_["hood"]) * over(z, 4.5) * (1 - over(z, 4.75)), RED_)
    return plated.finished(look, coat.colour, coat.rough, coat.metal, np.ones(len(p), np.float32), drawn(), (0.44, 0.44), (RED_[0], RED_[0]), BURNT, HANDS, worn=1.75)


size = int(os.environ.get("VKPLAY_SHEET", "4096"))
whole = [*right, *(mirrored(t) for t in right), *middle]
block = moved(box((0, 0.05, 5.9), (2.0, 5.0, 3.0), SHELL), rake(LEAN))
finish("lancer", WHAT, whole, parts, [(GUNS, GW, GL)], ((SHELL, SHADE, LINE, LOWER, SEAM), COLOURS, its_paint, hangs), size, twins=(right, middle, None), glass=[glass], lamps=lamps, inside=seated,
       solid=[whole_hull, *two([hip]), hood, block], single=[(LANCE, LW, LL)])
