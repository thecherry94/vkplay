"""The Watch's fighter, 27 m: a high hull between four blocks. Each of the two ahead holds a drum that turns in a fork and throws the bow around, each of the two behind an engine, and a girder one can look through carries both. That
is what it is for: point the nose first, then shoot everything at once. Its large gun lies in the belly and looks where the bow does, a laser lies on each shoulder, missiles lie below the engines.
  blender --background --factory-startup --python tools/space/harrier.py -- assets/models/space
writes harrier.gltf and .bin: `harrier`, `harrier_fire` in its engines, `harrier_glass`, its doors, and `harrier_turner`, one of the drums. `harrier_cabin` is who sits there. Its laser and the jacks below its weapons are in gyrfalcon.gltf; its lamps: assets/game/hulls/lamps.txt.
Made as the Shrike, the Gyrfalcon and the Buzzard are (flowing.py, fittings.py, plated.py). Both sides are alike. Metres, nose along -z. Engines at (+-7.50, -1.40, 14.1), drums at (+-4.28, -0.22, -9.62), rolled by 14 degrees."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hull_kit import *
from detail import Skin, antenna, channel, clipped, grip, lens, ram, round_, slab_on
from fittings import *
from shapes import copy
import cabin
import plated
import skin

begin()
SOFT[0] = True
BLUE, GREY, SLATE, SOOTY, CHALK = ((0.040, 0.074, 0.150), 0.34, 0.35), ((0.138, 0.148, 0.160), 0.36, 0.35), ((0.066, 0.072, 0.082), 0.40, 0.3), ((0.030, 0.032, 0.036), 0.45, 0.25), ((0.50, 0.51, 0.50), 0.42, 0.05)
WHAT = stuffs(GREY[0], SOOTY[0], (0.066, 0.068, 0.072), **{SEAM: ("seam", (0.05, 0.05, 0.052), 0, 1.0, "lacquer", 5.0, None), "copper": ("copper", (0.42, 0.20, 0.10), 1, 0.42, None, 1, None), **cabin.STUFFS})
WHAT[LAMP] = ("lamp", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (0.92, 0.96, 1.0, 60.0))
WHAT[MACHINE] = ("machinery", (0.110, 0.112, 0.114), 0.7, 0.9, "sheet", 1.6, None)
WHAT["bay"] = ("bay", (0.040, 0.041, 0.044), 0, 0.8, "sheet", 2.0, None)
right, middle = [], []
two = lambda made: [q for a in made for q in (a, mirrored(a))]
T = lambda *p: Matrix.Translation(p)

# ---- the hull: roof, shoulder, outer slope, edge, gap, edge below, slope below, belly. Widest where he sits, and narrow at the stern
rows = []
for z, c, sh, ch, lo, bottom, d in ((-12.4, (1.10, 0.10), (1.95, -0.25), (2.35, -0.95), 1.65, -1.75, (0.50, 0.34, 0.0)), (-9.4, (1.50, 1.44), (2.85, 0.98), (3.32, -0.66), 2.35, -2.52, (0, 0, 0)), (-4.2, (1.66, 2.50), (3.55, 1.92), (4.15, -0.38), 2.85, -2.60, (0, 0, 0)),
                                    (3.0, (1.45, 2.54), (2.72, 1.82), (3.10, -0.25), 2.15, -2.12, (0, 0, 0)), (9.2, (1.10, 1.90), (1.80, 1.25), (2.05, -0.12), 1.38, -1.28, (0, 0, 0)), (12.2, (0.78, 1.25), (1.20, 0.84), (1.40, -0.08), 0.92, -0.80, (0, 0, 0))):
    x, y = ch
    f_, g = 0.62 if z < -12 else 0, min(1.0, x / 3.0)
    rows.append((z, [(0, c[1], d[0]), (*c, d[0]), (*sh, d[1]), (x, y, d[2]), (x - 0.05, y - 0.28 * g, d[2]), (x - 0.56 * g, y - 0.32 * g, d[2]), (x - 0.56 * g, y - 0.56 * g, d[2]), (x - 0.18 * g, y - 0.60 * g, d[2]), (x - 0.28 * g, y - 0.86 * g, d[2]), (lo, bottom, f_), (0, bottom, f_)]))
many, LINES = rows_through(bent(rows, 0.42), 0.5)
b = cage(many)
painted_faces(b, lambda k, m, n: DARK if k in (4, 5, 6) else SHELL)
strip = b.faces.layers.int["strip"]
def between(*pairs):
    pairs = {frozenset(p) for p in pairs}
    return lambda e: len(e.link_faces) == 2 and frozenset(f[strip] for f in e.link_faces) in pairs
rounded_creases(b, 0.09, 3, 4, between((0, 1), (1, 2)))
rounded_creases(b, 0.09, 3, 4, between((8, 9), (7, 8)))
rounded_creases(b, 0.040, 3, 3, between((2, 3)))
rounded_creases(b, 0.028, 3, 2, between((3, 4), (6, 7), (-1, 0), (-1, 1), (-1, 2), (-1, 3), (-1, 7), (-1, 8), (-1, 9)))
hull = tagged(thing(b), "hull")
whole_hull = copy(hull)

# ---- four blocks, rolled outwards so that they stand like legs
ROLL = math.radians(-14)
R = Matrix.Rotation(ROLL, 4, "Z")
def turned(p, x, y, a=ROLL):
    return [(x + q * math.cos(a) - r * math.sin(a), y + q * math.sin(a) + r * math.cos(a)) for q, r in p]
def section(w, h, c=0):
    return [(0.50 * w, h), (w, 0.24 * h), (w, -0.27 * h), (0.55 * w, -h), (-0.66 * w, -h), (-w, -0.45 * h), (-w, 0.55 * h), (-0.66 * w, h)]
SHOULDER = ((-9.15, 4.34, -0.20, 1.24, 0.96), (-7.85, 4.62, -0.12, 1.66, 1.40), (-4.2, 5.07, -0.20, 1.66, 1.40), (-1.9, 5.36, -0.80, 1.30, 0.84))
HAUNCH = ((1.9, 6.66, -1.94, 1.34, 0.68), (4.6, 7.30, -1.36, 2.08, 1.84), (10.5, 7.50, -1.40, 2.08, 1.84), (13.0, 7.50, -1.40, 1.62, 1.42))
def rolled(rings, soft=0.16, crease=0.060):
    return shell(bent([(z, turned(section(w, h), x, y)) for z, x, y, w, h in rings], soft), SHELL, 0.5, crease)
shoulder, haunch = tagged(rolled(SHOULDER), "shoulder"), tagged(rolled(HAUNCH), "haunch")
middle_of = lambda rings, z: Vector([float(np.interp(z, [r[0] for r in rings], [r[i] for r in rings])) for i in (1, 2)] + [z])
# what joins them to the hull
neck = tagged(wing((2.9, -0.30, (-8.3, -7.4, -3.7, -2.5)), (4.7, -0.32, (-7.9, -7.1, -3.5, -2.3)), 0.56, 0.56, crease=0.05), "neck")
bridge = tagged(wing((1.7, 0.42, (3.2, 4.7, 9.9, 11.1)), (6.0, -0.72, (5.0, 6.1, 10.3, 11.4)), 0.54, 0.50, crease=0.05), "bridge")

LW, LL, LD, MW, ML, MD, GW, GL, GD = 1.10, 2.75, 1.05, 1.15, 3.2, 1.14, 1.10, 5.65, 1.05
def on_block(t, rings, a, z, top):
    """The place on the upper or lower face of a block, a metres from its middle line, and which way it looks."""
    c, u, v = middle_of(rings, z), R @ Vector((1, 0, 0)), R @ Vector((0, 1 if top else -1, 0))
    return Skin([t]).hit(c + a * u + 6 * v, -v, (0, 0, 1))
def lying(m, out=0.012):
    y = Vector(m.col[1][:3])
    return frame_at(m.translation + out * y, y, (1 if y.y > 0 else -1, 0, 0))
LASERS, MISSILES = lying(on_block(shoulder, SHOULDER, -0.13, -6.0, True)), lying(on_block(haunch, HAUNCH, -0.11, 7.5, False))
GUN = lying(Skin([hull]).up(0, -6.55))

# ---- where he sits: in the widest place, behind a broad visor; over and behind his head the roof is armour
SKY_ROWS = [(-10.75, [(0, 0.90), (0.62, 0.88), (1.10, 0.60)]), (-9.0, [(0, 2.52), (0.94, 2.46), (1.52, 1.46)]), (-7.2, [(0, 3.42), (0.92, 3.36), (1.58, 2.14)]), (-5.4, [(0, 3.57), (0.84, 3.52), (1.48, 2.52)])]
more, SKY = rows_through(SKY_ROWS, 0.24)
BROW = -6.95
g = cage(more, (False, False))
bmesh.ops.bisect_plane(g, geom=[*g.verts, *g.edges, *g.faces], dist=1e-5, plane_co=(0, 0, BROW + 0.05), plane_no=(0, 0, 1))
layer = g.faces.layers.int["strip"]
bmesh.ops.delete(g, geom=[f for f in g.faces if f[layer] == 0 and f.calc_center_median().z > BROW + 0.05], context="FACES")
painted_faces(g, GLASS)
glass = thing(g)
c = cage(rows_through([(z, [(0, SKY(z)[0][1] + 0.05), (SKY(z)[1][0] - 0.02, SKY(z)[1][1] + 0.05), (SKY(z)[1][0] + 0.07, SKY(z)[1][1] - 0.05), (SKY(z)[1][0] - 0.02, SKY(z)[1][1] - 0.07), (0, SKY(z)[0][1] - 0.07)]) for z in (BROW, -6.1, -5.3)], 0.4)[0])
painted_faces(c, SHELL)
rounded_creases(c, 0.022, 8, 3)
brow = tagged(thing(c), "brow")
CO = []
for z, dy in ((-10.98, 0.06), (-9.0, 0), (-7.2, 0), (-4.9, 0)):
    sx, sy = SKY(max(z, -10.75))[2][:2]
    CO.append((z, [(0, sy - dy - 0.02), (sx, sy - dy - 0.02), (sx + 0.13, sy - dy - 0.30), (sx + 0.06, sy - 1.7), (0, sy - 1.7)]))
c = cage(rows_through(CO, 0.45)[0])
painted_faces(c, SHELL)
rounded_creases(c, 0.045, 8, 3)
coaming = tagged(thing(c), "coaming")
seat_hole = loft([[(x, y, z) for x, y in ((-w, lo), (w, lo), (w, 5.0), (-w, 5.0))] for z, w, lo in ((-10.5, 0.74, 0.18), (-9.1, 1.14, 0.72), (-8.1, 1.24, 1.36), (-5.55, 1.24, 1.42))], "bay")
cut(coaming, copy(seat_hole))
def bar(points, r=0.034, stuff=STEEL, sides=10):
    return pipe([tuple(p) for p in points], r, stuff, sides)
def pane_line(k, z0, z1, s, n=14):
    return [Vector((s * SKY(z)[k][0], SKY(z)[k][1], z)) for z in np.linspace(z0, z1, n)]
def pane_ring(z, low=0):
    p = SKY(z)
    r = [Vector((-p[2][0], p[2][1], z)), Vector((-p[1][0], p[1][1], z)), Vector((p[1][0], p[1][1], z)), Vector((p[2][0], p[2][1], z))]
    return r
middle += [bar(pane_line(k, -10.72, -5.45, s), r, stuff) for s in (1, -1) for k, r, stuff in ((1, 0.034, STEEL), (2, 0.050, SHADE))] + [bar(pane_ring(-9.12), 0.032), bar(pane_ring(-10.72), 0.042, SHADE), bar(pane_ring(-5.45), 0.055, SHADE)]
middle += [bar(pane_ring(BROW)[q:q + 2], 0.034) for q in (0, 2)]
# who sits behind the glass, seen from outside; from his own seat one sees the room of cockpit_harrier.py in its place
EYES = Vector((0, 2.80, -7.60))
seated = cabin.cabin(EYES - Vector((0, 0.735, -0.115)), 0.66, 0.90, 0.82) + bulkhead([(x * 0.97, y - 0.03) for x, y, _ in SKY(-5.6)], 1.44, -5.68, 1.0)
deck = lambda z: float(np.interp(z, [-10.5, -9.1, -8.5], [0.64, 1.06, 1.16]))
seated.append(loft([[(x * deck(z), y + h, z) for x, y in ((1, 0.0), (0.55, 0.09), (-0.55, 0.09), (-1, 0.0), (-1, -0.10), (1, -0.10))] for z, h in ((-10.46, 0.58), (-9.5, 1.28), (-8.72, 1.90))], DARK))
seated += [box((x, 1.12 + 0.80 * (z + 9.9), z), (0.08, 0.012, 0.24), LOWER, 0.004, Matrix.Rotation(-0.64, 4, "X")) for x in (-0.42, -0.28, -0.14, 0, 0.14, 0.28, 0.42) for z in (-9.9, -9.5, -9.1)]
lamps = [((0, 3.15, -6.35), (0, 0, 0), 0, (1.9, 2.1, 2.5)), ((0, 2.54, -8.42), (0, -0.88, 0.47), 78, (0.14, 0.24, 0.42))]

c = cage(rows_through([(-5.45, [(0, 3.63), (0.90, 3.59), (1.60, 2.66), (1.76, 1.7), (0, 1.7)]), (-1.2, [(0, 3.70), (0.96, 3.66), (1.68, 2.92), (1.84, 1.9), (0, 1.9)]), (4.6, [(0, 3.20), (0.74, 3.17), (1.26, 2.72), (1.40, 1.9), (0, 1.9)])], 0.5)[0])
painted_faces(c, lambda k, m, n: SHADE if k == -1 else SHELL)
rounded_creases(c, 0.065, 8, 4)
spine = tagged(thing(c), "spine")

# an armoured collar beside the glass: what comes from aside meets this before it meets him, and it is what he sees of his ship when he turns his head
COLLAR = [(-10.5, [(1.48, 0.94), (1.90, 0.78), (2.10, 0.50), (1.42, 0.50)]), (-9.1, [(1.74, 1.98), (2.26, 1.84), (2.52, 1.05), (1.68, 1.10)]), (-7.2, [(1.86, 2.46), (2.46, 2.30), (2.76, 1.30), (1.76, 1.50)]), (-5.2, [(1.80, 2.78), (2.44, 2.60), (2.78, 1.60), (1.70, 1.90)]), (-3.1, [(1.72, 2.50), (2.20, 2.32), (2.50, 1.90), (1.66, 2.00)])]
collar = tagged(shell(bent(COLLAR, 0.16), SHELL, 0.5, 0.050), "collar")

# ---------------------------------------------------------------- what sits in its skin
f = Fitted(hull=hull, shoulder=shoulder, haunch=haunch, neck=neck, bridge=bridge, collar=collar)
on = f.skin
def at_block(where, rings, a, z, top=True):
    return on_block(f.bodies[where], rings, a, z, top)
def beside(where, rings, b_, z, s=1):
    """On its outer face, or with s = -1 on the one that looks to the hull."""
    c, u, v = middle_of(rings, z), R @ Vector((s, 0, 0)), R @ Vector((0, 1, 0))
    return on[where].hit(c + b_ * v + 6 * u, -u, (0, 0, 1))
f.sink("hull", jets(on["hull"].down(2.10, -10.85), 0.60)), f.sink("hull", jets(on["hull"].up(1.65, -10.45), 0.66)), f.sink("hull", jets(on["hull"].hit((20, 0.80, 10.3), (-1, 0, 0), (0, 0, 1)), 0.58))
f.sink("hull", louvres(on["hull"].down(2.50, -1.55), 1.20, 1.6, 0.115, 0.17, 0.6)), f.sink("hull", slots(on["hull"].hit((20, 0.62, 0.9), (-1, 0, 0), (0, 0, 1)), 3, 0.13, 1.9, 0.34, 0.13, 0.14))
f.sink("hull", workings(on["hull"].down(2.18, 1.7), 0.72, 1.7, 0.30, 4)), f.sink("hull", louvres(on["hull"].up(1.58, 1.4), 1.20, 2.2, 0.115, 0.18, 0.6)), f.sink("hull", workings(on["hull"].up(1.55, -1.9), 1.0, 1.2, 0.30, 15))
f.sink("hull", louvres(on["hull"].hit((20, 1.10, 6.2), (-1, 0, 0), (0, 0, 1)), 0.44, 1.9, 0.115, 0.17, 0.6))
f.sink("shoulder", jets(beside("shoulder", SHOULDER, 0.0, -5.9), 0.60)), f.sink("shoulder", slots(at_block("shoulder", SHOULDER, -0.1, -3.15), 3, 0.12, 1.1, 0.34, 0.11, 0.0)), f.sink("shoulder", louvres(at_block("shoulder", SHOULDER, -0.1, -4.9, False), 1.4, 1.3, 0.115, 0.18, 0.6))
f.sink("haunch", louvres(at_block("haunch", HAUNCH, -0.20, 3.25), 1.7, 1.8, 0.145, 0.30, 0.5)), f.sink("haunch", louvres(at_block("haunch", HAUNCH, -0.11, 9.15), 1.5, 1.9, 0.115, 0.18, 0.6)), f.sink("haunch", jets(beside("haunch", HAUNCH, 0.0, 9.9), 0.66))
f.sink("haunch", slots(at_block("haunch", HAUNCH, -0.11, 11.8), 4, 0.12, 1.3, 0.32, 0.12, 0.0))
f.sink("bridge", louvres(on["bridge"].down(4.0, 7.3), 1.9, 2.5, 0.115, 0.18, 0.6)), f.sink("bridge", workings(on["bridge"].up(4.0, 7.3), 1.5, 2.0, 0.30, 9))
inside = lambda y, z: on["collar"].hit((0.3, y, z), (1, 0, 0), (0, 0, 1))                       # its face to him
f.sink("collar", slots(inside(2.06, -6.05), 2, 0.10, 1.15, 0.22, 0.09, 0.0)), f.sink("collar", louvres(inside(1.62, -8.25), 0.34, 0.62, 0.075, 0.10, 0.6))
f.things += grip(inside(2.10, -7.55), 0.42, 0.06)
# ---- it stands on four feet, one below each block: pads that lie in wells, each on a ball and three rams
def foot(m, r=0.50):
    lie = m @ Matrix.Rotation(-math.pi / 2, 4, "X")
    p = outline(2.5 * r, 2.5 * r, 0.70 * r)
    out = [lip(m, p, 0.040, 0.012), moved(lathe([(0, -0.26), (0.86 * r, -0.26), (r, -0.20), (r, -0.10), (0.93 * r, -0.055), (0.62 * r, -0.055), (0.58 * r, -0.10), (0.24 * r, -0.10), (0.20 * r, -0.035), (0, -0.030)][::-1], 40, (0, 0, 0), LOWER), lie)]
    for k in range(8):
        q = m @ Matrix.Rotation(math.pi / 4 * k, 4, "Y")
        out += [moved(box((0, -0.052, 0.775 * r), (0.20 * r, 0.030, 0.26 * r), DARK, 0.008), q), moved(box((0, -0.10, 0.40 * r), (0.045, 0.060, 0.34 * r), STEEL, 0.008), q @ Matrix.Rotation(math.pi / 8, 4, "Y"))]
    for k in range(3):
        q = m @ Matrix.Rotation(2 * math.pi / 3 * k + 0.5, 4, "Y")
        out += ram(tuple(q @ Vector((0, -0.16, 1.16 * r))), tuple(q @ Vector((0, -0.13, 0.66 * r))), 0.030)
    return [well(m, p, 0.34)], out
f.sink("shoulder", foot(at_block("shoulder", SHOULDER, -0.15, -6.85, False))), f.sink("haunch", foot(at_block("haunch", HAUNCH, -0.13, 11.24, False), 0.56))

# ---- armour bolted onto the slopes of the blocks that look up and out
def on_slope(where, rings, z):
    w, h = (float(np.interp(z, [r[0] for r in rings], [r[i] for r in rings])) for i in (3, 4))
    n = R @ Vector((0.76 * h, 0.50 * w, 0)).normalized()
    return on[where].hit(middle_of(rings, z) + R @ Vector((0.75 * w, 0.62 * h, 0)) + 4 * n, -n, (0, 0, 1))
def bolted(m, w, l, high=0.055, corner=0.13):
    out = [tagged(slab_on(m, clipped(round_([(-w / 2, -l / 2), (w / 2, -l / 2), (w / 2, l / 2), (-w / 2, l / 2)]), corner), high, SHELL, 0.022), "armour")]
    for a in (-1, 1):
        for b_ in np.linspace(-l / 2 + 0.17, l / 2 - 0.17, max(2, round(l / 0.62))):
            out.append(moved(lathe([(0, 0.020), (0.030, 0.020), (0.036, 0.009), (0.047, 0.007), (0.047, -0.004), (0, -0.004)][::-1], 6, (0, 0, 0), STEEL), m @ T(a * (w / 2 - 0.12), high, float(b_)) @ Matrix.Rotation(-math.pi / 2, 4, "X")))
    return out
for where, rings, z, l in (("shoulder", SHOULDER, -6.0, 2.9), ("haunch", HAUNCH, 6.1, 2.3), ("haunch", HAUNCH, 8.85, 2.5)):
    f.things += bolted(on_slope(where, rings, z), 1.05 if where == "haunch" else 0.78, l)

# ---- how one climbs in: three steps in its side, and a rail
for y in (-0.42, -0.02, 0.36):
    m = on["hull"].hit((20, y, -9.72), (-1, 0, 0), (0, 0, 1))
    f.sink("hull", ([well(m, outline(0.17, 0.42, 0.04), 0.16)], [lip(m, outline(0.17, 0.42, 0.04), 0.022, 0.008), moved(pipe([(0.02, -0.035, -0.20), (0.02, -0.035, 0.20)], 0.018, STEEL, 10), m)]))
# where fuel goes in: a round lid with a cross of bolts
m = on["hull"].hit((20, 0.62, 3.55), (-1, 0, 0), (0, 0, 1))
f.things += [moved(lathe([(0, 0.030), (0.150, 0.030), (0.165, 0.022), (0.165, 0.008), (0.230, 0.006), (0.240, -0.01), (0, -0.01)][::-1], 36, (0, 0, 0), STEEL), m @ Matrix.Rotation(-math.pi / 2, 4, "X"))] + [moved(box((0.10 * a, 0.034, 0.10 * b_), (0.045, 0.012, 0.045), DARK, 0.004), m) for a, b_ in ((1, 0), (-1, 0), (0, 1), (0, -1))]

COLD = (7.2, 7.6, 8.2)
for where, x, z, below, strong in (("collar", 2.02, -8.7, False, 1.0), ("collar", 2.14, -6.1, False, 0.9), ("hull", 2.1, -0.4, False, 1.0), ("hull", 1.85, 4.3, False, 1.0), ("hull", 1.2, 9.4, False, 0.9), ("shoulder", 5.55, -8.3, False, 0.9), ("haunch", 6.5, 5.1, False, 1.1), ("haunch", 8.0, 7.6, False, 1.0), ("bridge", 3.1, 5.0, False, 0.9),
                                   ("hull", 1.25, -9.9, True, 1.0), ("hull", 1.55, -3.2, True, 1.1), ("hull", 1.2, 4.2, True, 1.0), ("haunch", 6.6, 4.9, True, 1.0), ("shoulder", 4.8, -7.9, True, 0.9)):
    f.lamp(where, x, z, below, strong, COLD)
right += f.things

one = Fitted(spine=spine, brow=brow)
one.sink("spine", louvres(one.skin["spine"].down(0, 2.7), 1.15, 2.3, 0.110, 0.17, 0.6)), one.sink("spine", jets(one.skin["spine"].down(0, -3.9), 0.62))
one.sink("spine", louvres(one.skin["spine"].hit((0.01, 2.78, 20), (0, 0, -1), (0, 1, 0)), 1.35, 0.50, 0.10, 0.25, 0.5))
middle += one.things
# the open back: between the end of the spine and the stern there is no skin over the machinery
roof, only = Skin([hull]), []
for made in (workings(roof.down(0, 6.35), 1.75, 2.5, 0.46, 3), workings(roof.down(0, 9.3), 1.45, 2.7, 0.42, 21), louvres(roof.hit((0.01, 0.25, 20), (0, 0, -1), (0, 1, 0)), 1.5, 1.25, 0.115, 0.30, 0.5, fin="dark")):
    only += made[0]
    middle += made[1]
middle += [pipe([(x, 2.62, 4.55), (x, 2.50, 5.2), (x * 0.95, 2.34, 6.4), (x * 0.85, 2.12, 7.75), (x * 0.8, 1.86, 9.4), (x * 0.7, 1.36, 11.4)], r, stuff, 14) for x, r, stuff in ((-0.52, 0.11, STEEL), (-0.24, 0.07, "copper"), (0.02, 0.09, MACHINE), (0.30, 0.07, "copper"), (0.56, 0.11, STEEL))]
middle += [box((0, y, z), (1.5 - 0.04 * (z - 5), 0.09, 0.14), LOWER, 0.02) for y, z in ((2.44, 5.6), (2.26, 7.1), (1.98, 8.7), (1.62, 10.4))]
for s_, x, z in ((one.skin["spine"], 0.45, -2.3), (one.skin["spine"], -0.45, -2.3)):
    m = s_.down(x, z)
    middle += small_lamp(m)
    at, way = lamp_of(m)
    lamps.append((tuple(at), tuple(way), 62, COLD))
for z, tilt_ in ((-7.05, -0.35), (-4.75, 0.30)):                    # out to the shoulders: what he sees when he looks aside
    for s_ in (1, -1):
        m = on["hull"].hit((s_ * 2.90, 12, z), (0, -1, 0), (s_, 0, tilt_))
        if s_ > 0:
            right += small_lamp(m)
        at, way = lamp_of(m, down=-0.22)
        lamps.append((tuple(at), tuple(way), 58, tuple(1.25 * c for c in COLD)))
for s_ in (1, -1):                                                # and back, onto the face of each engine
    m = at_block("shoulder", SHOULDER, 0.25, -4.45)
    if s_ > 0:
        right += small_lamp(m)
    at, way = lamp_of(m, down=-0.02)
    lamps.append(((s_ * at[0], at[1], at[2]), (s_ * way[0], way[1], way[2]), 50, tuple(2.0 * c for c in COLD)))
# ---- its belly: a keel that carries all of it, pipes along that, a hatch for the hold, and an eye in a ball
belly = Skin([hull])
low = lambda z: belly.up(0.01, z).translation.y
keel = tagged(shell([(z, [(w, low(z) + 0.05), (w * 0.62, low(z) - d), (-w * 0.62, low(z) - d), (-w, low(z) + 0.05)]) for z, w, d in ((-3.45, 0.30, 0.06), (-3.0, 0.46, 0.26), (0.6, 0.46, 0.26), (3.1, 0.42, 0.24), (3.75, 0.28, 0.05))], SHELL, 0.6, 0.035), "keel")
middle += [keel] + [box((0, low(z) - 0.15, z), (1.16, 0.20, 0.16), LOWER, 0.03) for z in (-2.5, -1.1, 0.3, 1.7, 2.8)]
for s_ in (1, -1):
    for dx, r, stuff in ((0.60, 0.060, STEEL), (0.74, 0.040, "copper")):
        middle.append(pipe([(s_ * (dx - 0.16), low(-3.6) + 0.10, -3.75), (s_ * dx, low(-3.3) - 0.075, -3.3), *[(s_ * dx, low(z) - 0.075, z) for z in (-2.0, 0.0, 2.0)], (s_ * (dx - 0.04), low(3.2) - 0.07, 3.3), (s_ * (dx - 0.16), low(3.8) + 0.10, 3.85)], r, stuff, 12))
m = belly.up(0.01, 5.75)
HATCH_W, HATCH_L = 2.10, 2.50
p = outline(HATCH_W, HATCH_L, 0.22)
only.append(well(m, p, 0.13))
middle += [lip(m, p, 0.050, 0.014), tagged(moved(loft([[(x * k, y, z * k) for x, z in p] for y, k in ((-0.125, 0.985), (-0.022, 0.985), (-0.008, 0.972))], SHELL), m), "hatch")]
middle += [moved(pipe([(x - 0.17, 0.018, -HATCH_L / 2 - 0.02), (x + 0.17, 0.018, -HATCH_L / 2 - 0.02)], 0.042, STEEL, 12), m) for x in (-0.68, 0.0, 0.68)] + [moved(box((x, 0.004, HATCH_L / 2 - 0.20), (0.24, 0.028, 0.10), STEEL, 0.01), m) for x in (-0.55, 0.55)]
m = belly.up(0.01, -10.85)
up_ = m @ Matrix.Rotation(-math.pi / 2, 4, "X")
middle += [moved(lathe([(0.0, 0.0), (0.44, 0.0), (0.44, 0.05), (0.38, 0.09), (0.34, 0.09), (0.34, 0.03), (0, 0.03)][::-1], 44, (0, 0, 0), STEEL), up_), moved(lathe([(0.325, 0.02), (0.325, 0.12), (0.30, 0.22), (0.235, 0.315), (0.13, 0.375), (0, 0.392)][::-1], 40, (0, 0, 0), DARK), up_)]
eye = m @ T(0, 0.235, -0.235) @ Matrix.Rotation(math.radians(-62), 4, "X")
middle += lens(eye, 0.135) + lens(eye @ T(0.20, -0.055, 0.02), 0.055)

# ---- its stern: small mouths for the last metres to a berth, a ring to tow it by, red lamps
for s_ in (1, -1):
    for y in (0.72, -0.28):
        middle.append(moved(lathe([(0.055, 0.0), (0.075, 0.05), (0.125, 0.16), (0.140, 0.24), (0.128, 0.24), (0.100, 0.14), (0.055, 0.06), (0, 0.05)], 24, (0, 0, 0), STEEL), T(s_ * 0.985, y, 12.19)))
        middle.append(box((s_ * 0.985, y, 12.20), (0.32, 0.32, 0.05), LOWER, 0.03))
    middle.append(box((s_ * 0.985, 0.22, 12.215), (0.055, 0.34, 0.045), RED, 0.012))
middle += [moved(lathe([(0.10, -0.028), (0.155, -0.028), (0.155, 0.028), (0.10, 0.028), (0.10, -0.028)], 28, (0, 0, 0), STEEL), T(0, -0.60, 12.30) @ Matrix.Rotation(math.pi / 2, 4, "Y")), box((0, -0.60, 12.19), (0.12, 0.22, 0.06), LOWER, 0.015)]

# ---- behind each bridge a comb that gives off heat, and below it what takes the push of the engine
A_, B_ = Vector((2.55, 0.20, 11.02)), Vector((5.55, -0.60, 11.24))
slope = Matrix.Rotation(math.atan2(B_.y - A_.y, B_.x - A_.x), 4, "Z")
for k in np.linspace(0, 1, 19):
    right.append(moved(box((0, 0, 0.36), (0.022, 0.52, 0.92), MACHINE, 0.006), T(*A_.lerp(B_, float(k))) @ slope))
for y, z in ((0.19, 0.30), (-0.19, 0.30), (0.19, 0.66), (-0.19, 0.66), (0.0, 0.48)):
    q = [T(*e) @ slope @ Vector((x, y, z)) for e, x in ((A_, -0.10), (B_, 0.10))]
    right.append(pipe([tuple(c) for c in q], 0.030, "copper" if y == 0 else STEEL, 10))
for z in (5.7, 9.3):
    right += ram((1.72, -0.72, z), (5.75, -2.02, z + 0.25), 0.085)
    right += [box((1.70, -0.70, z), (0.34, 0.36, 0.42), LOWER, 0.04, Matrix.Rotation(-0.3, 3, "Z")), box((5.72, -2.00, z + 0.25), (0.34, 0.36, 0.42), LOWER, 0.04, Matrix.Rotation(-0.3, 3, "Z"))]
right.append(pipe([(1.9, -0.55, 7.2), (2.8, -0.95, 7.3), (4.3, -1.35, 7.5), (5.9, -1.72, 7.6)], 0.075, "copper", 12)), right.append(pipe([(1.9, -0.55, 7.6), (2.8, -1.02, 7.7), (4.3, -1.42, 7.9), (5.9, -1.80, 8.0)], 0.055, DARK, 12))

lamps += f.lamps
middle += antenna(one.skin["spine"].down(-0.28, 3.95), 0.85) + antenna(one.skin["spine"].down(0.30, 4.15), 0.5)
right += [t for z in (-7.4, -5.0) for t in grip(on["collar"].down(2.13, z), 0.34, 0.06)] + antenna(at_block("haunch", HAUNCH, 0.7, 10.2), 0.55)

# ---- the girder between shoulder and haunch: two chords above, two below, frames, what feeds the drum
AXIS = [middle_of(((-3.0, 5.20, -0.68), (3.2, 6.80, -1.72)), z) for z in (-3.0, 3.2)]
def chord(a, b_, r, stuff, sides=14):
    return pipe([tuple(q + R @ Vector((a, b_, 0))) for q in AXIS], r, stuff, sides)
right += [chord(a, b_, 0.105, STEEL) for a in (-0.58, 0.58) for b_ in (-0.36, 0.36)]
right += [chord(-0.16, 0.06, 0.17, MACHINE, 18), chord(0.20, 0.12, 0.085, "copper"), chord(0.24, -0.14, 0.085, DARK), chord(-0.10, -0.26, 0.06, "copper"), chord(0.02, 0.33, 0.045, STEEL)]
way = (AXIS[1] - AXIS[0]).normalized()
tilt = Matrix.Rotation(math.atan2(way.x, way.z), 4, "Y")
for k in np.linspace(0.16, 0.84, 5):
    q = AXIS[0].lerp(AXIS[1], float(k))
    frame_ = T(*q) @ R @ tilt
    right += [moved(box((0, s_ * 0.36, 0), (1.34, 0.10, 0.16), LOWER, 0.02), frame_) for s_ in (1, -1)] + [moved(box((s_ * 0.58, 0, 0), (0.12, 0.84, 0.16), LOWER, 0.02), frame_) for s_ in (1, -1)]
for i, k in enumerate(np.linspace(0.16, 0.67, 4)):
    a, e = AXIS[0].lerp(AXIS[1], float(k)), AXIS[0].lerp(AXIS[1], float(k) + 0.17)
    up, down = (0.36, -0.36) if i % 2 else (-0.36, 0.36)
    right += [pipe([tuple(a + R @ Vector((s_ * 0.58, up, 0))), tuple(e + R @ Vector((s_ * 0.58, down, 0)))], 0.055, STEEL, 10) for s_ in (1, -1)]

# ---- what throws its bow around: a fork ahead of each shoulder, in it a drum with four mouths
DRUM = Vector((4.28, -0.22, -9.62))
fork = T(*DRUM) @ R
for s_ in (1, -1):
    cheek = loft([[(s_ * x, y, z) for y, z in ((-0.30, -0.62), (0.30, -0.62), (0.62, -0.20), (0.74, 0.95), (-0.74, 0.95), (-0.62, -0.20))] for x in (0.70, 0.94)], SHELL)
    b = bmesh.new()
    b.from_mesh(cheek.data)
    bmesh.ops.recalc_face_normals(b, faces=b.faces)
    b.faces.layers.int.new("strip")
    rounded_creases(b, 0.035, 20, 3)
    b.to_mesh(cheek.data)
    b.free()
    right.append(tagged(moved(cheek, fork), "fork"))
    right += [moved(lathe([(0, 0), (0.30, 0), (0.30, 0.05), (0.24, 0.08), (0.12, 0.08), (0.10, 0.05), (0, 0.05)][::-1], 28, (0, 0, 0), STEEL), fork @ T(s_ * 0.935, 0, 0) @ Matrix.Rotation(s_ * math.pi / 2, 4, "Y"))]
    right += [moved(pipe([(s_ * 1.0, 0.18, 0.12), (s_ * 1.08, 0.30, 0.55), (s_ * 1.06, 0.34, 1.35)], 0.040, "copper", 10), fork), moved(pipe([(s_ * 1.0, -0.14, 0.14), (s_ * 1.07, -0.24, 0.55), (s_ * 1.05, -0.28, 1.35)], 0.030, DARK, 10), fork)]
right.append(moved(box((0, 0, 0.66), (1.42, 1.15, 0.20), LOWER, 0.03), fork))
def turner():
    """The drum, lying along x, its middle at the origin: two mouths that look up, two that look down."""
    lie = Matrix.Rotation(math.pi / 2, 4, "Y")
    out = [moved(lathe([(0, -0.66), (0.44, -0.66), (0.52, -0.60), (0.56, -0.56), (0.56, -0.44), (0.535, -0.42), (0.535, 0.42), (0.56, 0.44), (0.56, 0.56), (0.52, 0.60), (0.44, 0.66), (0, 0.66)][::-1], 48, (0, 0, 0), MACHINE), lie)]
    out += [moved(lathe([(0.535, z - 0.03), (0.575, z - 0.022), (0.575, z + 0.022), (0.535, z + 0.03)][::-1], 48, (0, 0, 0), STEEL), lie) for z in (-0.02, 0.02)]
    bell = [(0.10, 0.0), (0.13, 0.06), (0.205, 0.20), (0.225, 0.22), (0.205, 0.225), (0.185, 0.20), (0.10, 0.05), (0, 0.04)]
    for up in (1, -1):
        for x in (-0.24, 0.24):
            m = T(x, 0, 0) @ Matrix.Rotation(-up * math.pi / 2, 4, "X") @ T(0, 0, 0.46)
            out += [moved(lathe([(0.29, 0.0), (0.29, 0.085), (0.25, 0.105), (0.235, 0.105), (0.235, 0.0)][::-1], 32, (0, 0, 0), DARK), m), moved(lathe(bell[::-1], 32, (0, 0, 0), STEEL), m)]
    out += [box((x, 0, s_ * 0.545), (0.30, 0.22, 0.04), DARK, 0.01) for x in (-0.22, 0.22) for s_ in (1, -1)] + [box((x, 0.06 * k, s_ * 0.568), (0.22, 0.018, 0.012), STEEL) for x in (-0.22, 0.22) for s_ in (1, -1) for k in (-1, 0, 1)]
    return out

# ---- its face: a slot across the bow, with what sees and measures in it, and a lamp at each end
FACE = -12.4
slot = box((0, -0.86, FACE), (3.5, 0.60, 1.5), "bay")
middle += [box((0, -0.86, FACE + 0.72), (3.45, 0.56, 0.06), DARK), box((0, -0.585, FACE + 0.35), (3.5, 0.05, 0.70), LOWER, 0.012), box((0, -1.135, FACE + 0.35), (3.5, 0.05, 0.70), LOWER, 0.012)]
for x, r in ((-0.98, 0.20), (-0.50, 0.13), (1.00, 0.17)):
    middle += lens(T(x, -0.86, FACE + 0.38) @ Matrix.Rotation(-math.pi / 2, 4, "X"), r) + [box((x, -0.86, FACE + 0.56), (2.5 * r, 0.46, 0.26), LOWER, 0.02)]
middle += [box((0.26, -0.86, FACE + 0.48), (0.84, 0.36, 0.36), STEEL, 0.03), box((0.26, -0.86, FACE + 0.295), (0.70, 0.24, 0.02), GLASS)] + [box((0.26 + x, -0.86, FACE + 0.28), (0.012, 0.24, 0.02), STEEL) for x in (-0.175, 0, 0.175)]
right += [box((1.52, -0.86, FACE + 0.26), (0.30, 0.34, 0.06), LAMP, 0.03), box((1.52, -0.86, FACE + 0.36), (0.38, 0.44, 0.16), STEEL, 0.03)] + [box((1.52, -0.86 + y, FACE + 0.20), (0.34, 0.016, 0.10), STEEL) for y in (-0.09, 0, 0.09)]
lamps += [((s_ * 1.52, -0.86, FACE - 0.25), (0, -0.25, -1), 42, (4.0, 4.3, 4.8)) for s_ in (1, -1)]
right += lens(on["hull"].down(1.55, -11.45), 0.10) + [box((9.62, -1.92, 11.1), (0.05, 0.09, 0.42), RED, 0.015)]
# in the groove along its side: pipes, brackets, boxes
at = [-11.9, -9.7, -7.4, -5.0, -2.4, 0.2, 2.8, 5.4, 8.0, 10.6]
for i, (z0, z1) in enumerate(zip(at, at[1:])):
    (x0, y0, _), (x1, y1, _) = LINES(z0)[3], LINES(z1)[3]
    g0, g1 = min(1, x0 / 3), min(1, x1 / 3)
    way = Vector((z1 - z0, 0, x0 - x1)).normalized()
    right += channel([(x0 - 0.56 * g0, y0 - 0.44 * g0, z0 + 0.10), (x1 - 0.56 * g1, y1 - 0.44 * g1, z1 - 0.10)], way, 60 + i)
for dy, r, stuff in ((0.24, 0.10, STEEL), (0.02, 0.065, "copper"), (-0.20, 0.085, MACHINE)):       # before the bridge, from hull to engine
    right.append(pipe([(2.75, 0.10 + dy, 3.55), (3.5, 0.02 + dy, 3.72), (4.7, -0.34 + dy, 4.22), (5.6, -0.62 + dy, 4.75)], r, stuff, 14))
right += [box((3.45, 0.02, 3.78), (0.10, 0.70, 0.34), LOWER, 0.02), box((4.65, -0.30, 4.28), (0.10, 0.70, 0.34), LOWER, 0.02)]

# ---- an engine in each haunch: a collar, plates that narrow the mouth, lattice and fire deep in it
END = T(7.50, -1.40, 0) @ R
def flaps(rings, gap, thick, stuff, wide=0.52, skip=()):
    """Plates over the faces between two outlines (z, w, h), each a body of its own; what is below them closes the seams."""
    (z0, w0, h0), (z1, w1, h1) = rings
    p, q = section(w0, h0), section(w1, h1)
    out = []
    for i in range(8):
        a0, a1, e0, e1 = (Vector((*c, z)) for c, z in ((p[i], z0), (p[(i + 1) % 8], z0), (q[i], z1), (q[(i + 1) % 8], z1)))
        n_ = (a1 - a0).cross(e0 - a0).normalized()
        n_ = n_ if n_.dot(Vector((a0.x + a1.x, a0.y + a1.y, 0))) > 0 else -n_
        many_ = max(1, round((a1 - a0).length / wide))
        for k in range(many_):
            g0, g1 = gap / (a1 - a0).length, gap / (e1 - e0).length
            c = [a0.lerp(a1, k / many_ + g0), a0.lerp(a1, (k + 1) / many_ - g0), e0.lerp(e1, (k + 1) / many_ - g1), e0.lerp(e1, k / many_ + g1)]
            v = [tuple(x - 0.02 * n_) for x in c] + [tuple(x + thick * n_) for x in c]
            out.append(body(v, [(0, 1, 2, 3), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)], stuff))
            if (i + k) % 2 == 0:                               # what moves it
                m = (c[0] + c[1]) / 2
                e = (c[2] + c[3]) / 2
                out.append(pipe([tuple(m + (thick + 0.015) * n_ + 0.06 * (e - m)), tuple(m + (thick + 0.030) * n_ + 0.62 * (e - m))], 0.022, STEEL, 8))
    return out
mouth = [tube_of(section, [(z, w, h, 0) for z, w, h in ((12.50, 1.60, 1.40), (13.05, 1.58, 1.38), (13.10, 1.53, 1.33), (14.10, 1.25, 1.05), (14.13, 1.22, 1.02), (14.10, 1.19, 0.99), (13.3, 1.16, 0.96), (12.5, 1.02, 0.84), (11.8, 0.84, 0.68))], MACHINE)]
mouth += [tube_of(section, [(z, w, h, 0) for z, w, h in ((12.60, 1.66, 1.46), (13.02, 1.655, 1.455), (13.06, 1.62, 1.42), (13.06, 1.50, 1.30))], LOWER)]
mouth += flaps(((13.13, 1.535, 1.335), (14.16, 1.245, 1.045)), 0.010, 0.030, MACHINE) + [box((0, 0, 11.82), (1.45, 1.20, 0.03), FIRE)]
for b_ in (-0.46, 0.0, 0.46):                                   # a lattice: thin ahead, thicker behind, and not one flat shelf
    mouth.append(loft([[(-1.08 + 0.2 * abs(b_), b_ - t_, z), (1.08 - 0.2 * abs(b_), b_ - t_, z), (1.08 - 0.2 * abs(b_), b_ + t_, z), (-1.08 + 0.2 * abs(b_), b_ + t_, z)] for z, t_ in ((12.55, 0.012), (12.85, 0.035), (13.15, 0.010))], STEEL))
for a in (-0.72, -0.24, 0.24, 0.72):
    mouth.append(loft([[(a - t_, -0.92, z), (a + t_, -0.92, z), (a + t_, 0.92, z), (a - t_, 0.92, z)] for z, t_ in ((12.50, 0.010), (12.75, 0.026), (13.05, 0.008))], MACHINE))
right += [moved(t, END) for t in mouth]
tunnel = moved(loft([[(x, y, z) for x, y in section(1.55, 1.35)] for z in (11.4, 13.6)], "bay"), END)

# ---- the holes
f.cut({"hull": [slot, seat_hole, hole(GUN, GW, GL, GD), *only], "shoulder": [hole(LASERS, LW, LL, LD)], "haunch": [hole(MISSILES, MW, ML, MD), tunnel]})
one.cut()
hull_half = right_half(hull)
middle += [spine, brow, coaming, *rim(GUN, GW, GL)]
right += [hull_half, collar, shoulder, haunch, neck, bridge, *rim(LASERS, LW, LL), *rim(MISSILES, MW, ML)]

# ---------------------------------------------------------------- its paint
COLOURS = {SHELL: GREY[:2], SHADE: SOOTY[:2], LINE: CHALK[:2], LOWER: ((0.054, 0.056, 0.060), 0.46), SEAM: ((0.030, 0.030, 0.032), 0.62)}
BURNT = [((7.5, -1.4, 13.7), 2.1, 0.9), ((0, 0.2, 12.4), 1.3, 0.6), ((2.35, 0.6, -10.3), 0.5, 0.35), ((6.3, -0.8, -5.9), 0.55, 0.4), ((9.5, -1.9, 9.9), 0.6, 0.4), ((4.3, -0.45, -9.3), 1.0, 0.75)]
HANDS = [(tuple(LASERS.translation), 1.6), (tuple(MISSILES.translation), 1.8), ((0, -2.6, -6.5), 2.6), ((2.1, 2.5, -6.2), 0.9), ((0, 2.3, 6.4), 1.5), ((4.0, 0.3, 7.3), 1.3), ((1.7, 1.9, -8.0), 1.2)]
written = Written([("side", 0.47, 0.77, 3.62, 4.46), ("side", -2.26, -1.50, 5.35, 9.15), ("top", 6.35, 8.15, 6.45, 7.75), ("top", 4.10, 5.45, -7.80, -7.47)])
written.fenced(haunch), written.fenced(shoulder), written.fenced(hull)


def drawn():
    d = skin.Plan()
    d.SCALE, d.WIDE, d.HIGH, d.LOW = 160.0, 14.5, 4.6, -3.6
    w = lambda *a, **k: plated.lettered(d, *a, **k)
    w("right", "words", "HARRIER", (7.2, -1.88), 0.54), w("left", "words", "HARRIER", (7.2, -1.88), 0.54)
    for s_ in (1, -1):
        w("top", "words", "2", (s_ * 7.25, 7.08), 0.86, 0), w("top", "warn", "DANGER", (s_ * 4.72, -7.64), 0.16, 180), w("top", "words", "RESCUE", (s_ * 2.12, -6.72), 0.13, 90 * s_), w("right" if s_ > 0 else "left", "words", "FUEL", (4.05, 0.62), 0.15)
    return d


def in_block(rings):
    """The place in the frame of a block: across, and up."""
    z_, xs, ys = (np.array([r[i] for r in rings]) for i in (0, 1, 2))
    c_, s_ = math.cos(ROLL), math.sin(ROLL)
    return lambda q: (lambda dx, dy: (c_ * dx + s_ * dy, -s_ * dx + c_ * dy))(np.abs(q[:, 0]) - np.interp(q[:, 2], z_, xs), q[:, 1] - np.interp(q[:, 2], z_, ys))


def its_paint(t):
    look = plated.Look(t)
    p, n = t.at, t.normal
    x, y, z = np.abs(p[:, 0]), p[:, 1], p[:, 2]
    knots = np.linspace(-12.4, 12.2, 180)
    row = LINES(knots)
    line = lambda k: (lambda q: np.interp(q, knots, row[:, k, 0]).astype(np.float32))
    c, sh, ch = line(1), line(2), line(3)
    is_ = {k: t.tag == k for k in ("hull", "shoulder", "haunch", "neck", "bridge", "spine", "brow", "coaming", "fork", "collar", "armour", "keel", "hatch")}
    hull_, up, down = is_["hull"], n[:, 1] > 0.22, n[:, 1] < -0.22
    A, X, Y, Z, F = (lambda q: np.abs(q[:, 0])), (lambda q: q[:, 0]), (lambda q: q[:, 1]), (lambda q: q[:, 2]), plated.field
    first, second = x < c(z), x < sh(z)
    size = (0.95, 2.7)
    F(look, hull_ & up & first, lambda q: X(q) / c(q[:, 2]) * 2.9, Z, (-2.9, 2.9, -12.4, 12.2), 31, size, [("v", -11.2), ("v", 4.9), ("v", 11.3), ("u", 1.1), ("u", -1.1)])
    F(look, hull_ & up & ~first & second, lambda q: (A(q) - c(q[:, 2])) / (sh(q[:, 2]) - c(q[:, 2])) * 2.2, Z, (0, 2.2, -12.4, 12.2), 32, size, [("v", -9.4), ("v", -4.2), ("v", 0.3), ("v", 3.0), ("v", 7.4)])
    F(look, hull_ & (n[:, 1] > -0.05) & ~second, Y, Z, (-0.9, 1.7, -12.4, 12.2), 33, size, [("v", -9.4), ("v", -4.2), ("v", 0.3), ("v", 3.0), ("v", 7.4)])
    F(look, hull_ & down, lambda q: A(q) / ch(q[:, 2]) * 4.0, Z, (0, 4.0, -12.4, 12.2), 34, (1.1, 3.0), [("v", -9.5), ("v", -3.6), ("v", 2.9), ("v", 7.0)])
    for k, rings, seed, lines in (("shoulder", SHOULDER, 40, [("v", -7.85), ("v", -4.2)]), ("haunch", HAUNCH, 60, [("v", 4.6), ("v", 10.5), ("v", 6.35)])):
        own = in_block(rings)
        w0, h0 = max(r[3] for r in rings), max(r[4] for r in rings)
        corners = np.array(section(w0, h0))
        ends = [(corners[i], corners[(i + 1) % 8]) for i in range(8)]
        out_ = np.array([(a[1] - e[1], e[0] - a[0]) if np.dot((a[1] - e[1], e[0] - a[0]), a + e) > 0 else (e[1] - a[1], a[0] - e[0]) for a, e in ends], float)
        out_ /= np.linalg.norm(out_, axis=1)[:, None]
        sx, c_, s_ = np.sign(p[:, 0]), math.cos(ROLL), math.sin(ROLL)
        na, nb = c_ * n[:, 0] * sx + s_ * n[:, 1], -s_ * n[:, 0] * sx + c_ * n[:, 1]
        face = np.argmax(na[:, None] * out_[:, 0] + nb[:, None] * out_[:, 1], axis=1)
        for i, (a, e) in enumerate(ends):
            way = (e - a) / np.linalg.norm(e - a)
            u = lambda q, way=way: (lambda o: (o[0] * way[0] + o[1] * way[1]).astype(np.float32))(own(q))
            lo, hi = sorted((float(a @ way), float(e @ way)))
            F(look, is_[k] & (face == i), u, Z, (lo - 0.1, hi + 0.1, rings[0][0], rings[-1][0]), seed + i, (0.8, 2.3), lines)
    for k, box_, seed in (("neck", (2.9, 4.8, -8.3, -2.3), 80), ("bridge", (1.7, 6.0, 3.2, 11.4), 82)):
        F(look, is_[k] & up, A, Z, box_, seed, (0.8, 2.2)), F(look, is_[k] & ~up, A, Z, box_, seed + 1, (0.8, 2.2))
    F(look, is_["spine"], lambda q: X(q) + 0.9 * np.maximum(3.3 - q[:, 1], 0) * np.sign(X(q)), Z, (-3.3, 3.3, -5.45, 4.6), 85, (0.9, 2.5), [("v", -2.9), ("v", 1.3), ("u", 0.97), ("u", -0.97)])
    F(look, is_["brow"], X, Z, (-1.0, 1.0, BROW, -5.3), 86, (0.5, 1.2), [("u", 0.0)], things=0.5)
    F(look, is_["coaming"], Y, Z, (-0.6, 2.9, -11.0, -4.9), 87, (0.7, 1.9), [("v", -9.0), ("v", -6.9)], things=0.6)
    F(look, is_["collar"], lambda q: A(q) + 0.8 * np.maximum(2.35 - q[:, 1], 0), Z, (1.4, 4.0, -10.5, -3.1), 89, (0.8, 2.1), [("v", -9.1), ("v", -7.2), ("v", -5.2)], things=0.6)
    F(look, is_["armour"], Y, Z, (-3.0, 2.0, -7.6, 10.4), 91, (1.5, 3.6), things=0.2, screws=0.0), F(look, is_["keel"], X, Z, (-0.5, 0.5, -3.45, 3.75), 92, (0.8, 1.9), [("v", -0.4), ("v", 1.0)], things=0.3)
    F(look, is_["hatch"], X, Z, (-1.1, 1.1, 4.4, 7.1), 93, (1.0, 2.0), [("u", 0.0)], things=0.5)
    F(look, is_["fork"], Y, Z, (-1.8, 0.3, -10.4, -8.6), 88, (0.5, 1.2), things=0.2)
    coat, over = plated.Coat(len(p)), plated.over
    for s, paint in COLOURS.items():
        coat.put(t.is_stuff(s), (*paint, 0.15))
    shell_ = t.is_stuff(SHELL) | ((is_["haunch"] | is_["shoulder"] | is_["hull"]) & t.is_stuff(LINE))
    coat.put(shell_, GREY)
    # The hull is grey, all four blocks are blue, whatever joins them is black, and so are the bellies; before the glass black as well, or the sun would blind him. A band of chalk around each engine.
    under = 1 - plated.step(-0.10, 0.30, n[:, 1])
    coat.put(shell_ & (is_["neck"] | is_["bridge"] | is_["fork"]), SOOTY)
    coat.put((shell_ & hull_) * np.where(z > 11.3, 1.0, 1 - plated.step(-0.95, -0.55, y + 0.0 * z) * (n[:, 1] > -0.3)), SOOTY)
    coat.put(shell_ & hull_ & (n[:, 1] < -0.6), SLATE), coat.put(shell_ & is_["keel"], SOOTY), coat.put(shell_ & is_["hatch"], GREY), coat.put(shell_ & is_["armour"], BLUE)
    coat.put((shell_ & hull_ & up & first) * over(z, -11.2) * (1 - over(z, 4.9)), SOOTY), coat.put(shell_ & is_["coaming"], SOOTY)
    coat.put((shell_ & is_["spine"]) * over(x, 0.97) * (n[:, 1] < 0.9), GREY), coat.put((shell_ & is_["spine"]) * (n[:, 1] >= 0.9), BLUE), coat.put(shell_ & is_["brow"], BLUE)
    for k, rings in (("shoulder", SHOULDER), ("haunch", HAUNCH)):
        own = in_block(rings)(p)[1]
        block = shell_ & is_[k]
        h0 = max(r[4] for r in rings)
        coat.put(block, BLUE), coat.put(block * (1 - over(own, -0.60 * h0)), SOOTY)
        if k == "haunch":
            coat.put(block * over(z, 10.5), SOOTY), coat.put(block * over(z, 10.22) * (1 - over(z, 10.38)) * over(own, -0.60 * h0), CHALK), coat.put(block * (1 - over(z, 4.5)) * over(own, -0.60 * h0), GREY)
        else:
            coat.put(block * (1 - over(z, -7.85)), SOOTY), coat.put(block * over(z, -4.10) * over(own, -0.60 * h0), GREY)
    return plated.finished(look, coat.colour, coat.rough, coat.metal, np.ones(len(p), np.float32), drawn(), (0.44, 0.44), (CHALK[0], (0.42, 0.040, 0.012)), BURNT, HANDS, worn=1.1)


# ---------------------------------------------------------------- what moves
takes("laser", LASER, 1.25, 0.47, -0.05, LW, LL, LD), takes("missiles", RACK, 1, 0.62, -0.02, MW, ML, MD), takes("gun", CANNON, 1.4, 0.45, 0.37, GW, GL, GD)
parts, hangs = {"turner": turner()}, {}
hinge = lambda m, s_, w: m @ Matrix.Translation((s_ * w / 2, 0, 0))
for s, name in ((1, "right"), (-1, "left")):
    parts[f"laser_door_{name}"], parts[f"missile_door_{name}"], parts[f"gun_door_{name}"] = door(s, LW, LL), door(s, MW, ML, LOWER), door(s, GW, GL, LOWER)
    hangs[f"laser_door_{name}"], hangs[f"missile_door_{name}"], hangs[f"gun_door_{name}"] = hinge(LASERS, s, LW), hinge(MISSILES, s, MW), hinge(GUN, s, GW)
size = int(os.environ.get("VKPLAY_SHEET", "4096"))
whole = [*right, *(mirrored(t) for t in right), *middle]
finish("harrier", WHAT, whole, parts, [(LASERS, LW, LL), (MISSILES, MW, ML)], ((SHELL, SHADE, LINE, LOWER, SEAM), COLOURS, its_paint, hangs), size, twins=(right, middle, written.alone), glass=[glass], lamps=lamps, inside=seated,
       solid=[whole_hull, *two([shoulder, haunch, bridge, collar]), spine], single=[(GUN, GW, GL)])
