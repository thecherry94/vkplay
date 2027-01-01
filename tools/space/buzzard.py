"""The flying tank, 28 m and nearly as wide: the slowest of all fighters, and the one that stays. A high hull with a sloped face, the seat at its left, and at its right a gun that folds out of the roof; engines in two pods as
large as cars, on thick arms, each with a laser on its back and missiles in its belly. Around it launchers for splinters, as tanks have them for smoke.
  blender --background --factory-startup --python tools/space/buzzard.py -- assets/models/space
writes buzzard.gltf and .bin: `buzzard`, `buzzard_fire` in its engines, `buzzard_glass`, and its doors. `buzzard_cabin` is who sits there. Its laser and the jacks below its weapons are in gyrfalcon.gltf; its lamps: assets/game/hulls/lamps.txt. Philipp, 2026-12-31, about the
first draft of this shape: "Yes yes much better. We can keep both of these ships". Made as the other two are (flowing.py, fittings.py, plated.py).
Its middle is not alike on both sides, everything farther out than SAME is. Metres, nose along -z. Engines at (+-9.96, 0.45 +- 0.56, 12.95) and (0, -0.42, 14.6)."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hull_kit import *
from detail import Skin, antenna, channel, clipped, grip, lens, ram, round_, slab_on
from fittings import *
from joints import collar
from shapes import copy
import cabin
import plated
import skin

begin()
SOFT[0] = True
GREEN, MOSS, SOOTY, BONE = ((0.128, 0.150, 0.096), 0.37, 0.35), ((0.064, 0.076, 0.050), 0.41, 0.35), ((0.032, 0.034, 0.031), 0.45, 0.25), ((0.40, 0.355, 0.235), 0.42, 0.05)
WHAT = stuffs(GREEN[0], SOOTY[0], (0.066, 0.068, 0.064), **{SEAM: ("seam", (0.05, 0.05, 0.05), 0, 1.0, "lacquer", 5.0, None), "copper": ("copper", (0.42, 0.20, 0.10), 1, 0.42, None, 1, None), **cabin.STUFFS})
WHAT[LAMP] = ("lamp", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (1.0, 0.92, 0.78, 60.0))
WHAT[MACHINE] = ("machinery", (0.108, 0.110, 0.102), 0.7, 0.9, "sheet", 1.6, None)
WHAT["bay"] = ("bay", (0.040, 0.041, 0.040), 0, 0.8, "sheet", 2.0, None)
right, middle = [], []
two = lambda made: [q for a in made for q in (a, mirrored(a))]
SAME, SEAT, GUN_X = 4.75, -3.30, 3.06                                 # where the sides begin to be alike; where he sits; where the gun lies

# ---- the hull: roof, shoulder, outer slope, edge, gap, edge below, slope below, belly
rows = []
for z, c, sh, ch, lo, bottom, d in ((-12.5, (2.76, -0.06), (3.96, -0.26), (4.56, -0.66), 3.6, -1.74, (0.42, 0.30, 0.12)), (-4.6, (3.06, 2.94), (5.16, 1.56), (6.36, -0.48), 5.16, -2.46, (0, 0, 0)), (3.8, (3.12, 3.30), (5.64, 1.86), (7.2, -0.50), 5.88, -2.82, (0, 0, 0)),
                                    (10.3, (2.76, 2.82), (5.16, 1.62), (6.6, -0.46), 5.4, -2.46, (0, 0, 0)), (13.9, (2.16, 1.56), (4.08, 0.90), (5.4, -0.42), 4.44, -1.74, (0, 0, 0))):
    x, y = ch
    f_ = 0.7 if z < -12 else 0
    rows.append((z, [(0, c[1], d[0]), (*c, d[0]), (*sh, d[1]), (x, y, d[2]), (x - 0.05, y - 0.30, d[2]), (x - 0.64, y - 0.34, d[2]), (x - 0.64, y - 0.60, d[2]), (x - 0.20, y - 0.64, d[2]), (x - 0.28, y - 0.92, d[2]), (lo, bottom, f_), (0, bottom, f_)]))
many, LINES = rows_through(bent(rows, 0.42), 0.5)
b = cage(many)
painted_faces(b, lambda k, m, n: DARK if k in (4, 5, 6) else SHELL)
strip = b.faces.layers.int["strip"]
def between(*pairs):
    pairs = {frozenset(p) for p in pairs}
    return lambda e: len(e.link_faces) == 2 and frozenset(f[strip] for f in e.link_faces) in pairs
rounded_creases(b, 0.10, 3, 4, between((0, 1), (1, 2)))
rounded_creases(b, 0.10, 3, 4, between((8, 9), (7, 8)))
rounded_creases(b, 0.045, 3, 3, between((2, 3)))
rounded_creases(b, 0.030, 3, 2, between((3, 4), (6, 7), (-1, 0), (-1, 1), (-1, 2), (-1, 3), (-1, 7), (-1, 8), (-1, 9)))
hull = tagged(thing(b), "hull")
whole_hull = copy(hull)

# ---- arms and pods
# far enough ahead, and high enough, that he sees them when he looks over his shoulder
PX, PY, PZ = 9.96, 0.45, -1.6
arm = tagged(wing((5.6, 0.16, (-1.1, 0.8, 6.8, 9.0)), (8.75, PY + 0.02, (1.3, 2.5, 7.3, 8.5)), 0.66, 0.50, crease=0.06), "arm")
CHINE, LEAD = (lambda z: float(np.interp(z, [r[0] for r in rows], [r[1][3][0] for r in rows]))), (lambda z: 5.6 + (z + 1.1) * 3.15 / 2.4)
root, straps = collar(Skin([whole_hull]), Skin([arm]), CHINE, LEAD, (-3.2, -1.9, -0.9), (8.2, 9.7), (1.2, 3.8, 6.6), (2.4, 5.2, 7.4, 9.0), reach=0.12, inside=0.46, rise=0.11)
pod = tagged(shell(bent([(PZ + 0.7, chamfered(1.14, 0.92, 0.42, PX, PY - 0.18)), (PZ + 3.1, chamfered(1.62, 1.50, 0.54, PX, PY)), (PZ + 11.5, chamfered(1.62, 1.50, 0.54, PX, PY)), (PZ + 13.7, chamfered(1.42, 1.22, 0.48, PX, PY))], 0.35), SHELL, 0.5, 0.070), "pod")
F0, F1 = tuple(PZ + q for q in (7.4, 8.5, 11.2, 12.2)), tuple(PZ + q for q in (10.3, 10.9, 12.4, 13.0))
fin = tagged(wing((11.10, PY + 1.32, F0), (12.95, PY + 3.70, F1), 0.20, 0.10, crease=0.030), "fin")
LW, LL, LD, MW, ML, MD, GW, GL, GD = 1.10, 2.75, 1.05, 1.15, 3.2, 1.14, 1.10, 5.65, 1.05
LASERS, MISSILES = frame_at((PX, PY + 1.50 + 0.012, PZ + 5.2), (0, 1, 0)), frame_at((PX, PY - 1.50 - 0.012, PZ + 7.9), (0, -1, 0), (-1, 0, 0))

# ---- at the right of the roof, what loads the gun and hides it
TOP = 3.90
hump = tagged(shell(bent([(-7.7, chamfered(0.86, 0.34, 0.18, GUN_X, 1.72)), (-5.35, chamfered(1.24, 0.72, 0.32, GUN_X, TOP - 0.72)), (2.1, chamfered(1.24, 0.72, 0.32, GUN_X, TOP - 0.72)), (4.9, chamfered(0.95, 0.42, 0.22, GUN_X, 3.02))], 0.30), SHELL, 0.45, 0.060), "hump")
GUN = frame_at((GUN_X, TOP + 0.012, -1.70), (0, 1, 0))

# ---- the seat at its left, high in the sloped face: glass over a coaming
SKY_ROWS = [(-9.75, [(0, 1.10), (0.52, 1.08), (0.98, 0.80)]), (-7.9, [(0, 2.50), (0.74, 2.45), (1.26, 1.72)]), (-5.5, [(0, 3.62), (0.80, 3.56), (1.36, 2.70)]), (-3.5, [(0, 3.80), (0.80, 3.74), (1.32, 3.02)])]
more, SKY = rows_through(SKY_ROWS, 0.24)
g = cage(more, (False, False))
painted_faces(g, GLASS)
glass = moved(thing(g), Matrix.Translation((SEAT, 0, 0)))
at_seat = lambda made: [moved(t, Matrix.Translation((SEAT, 0, 0))) for t in made]
CO = []
for z, dy in ((-9.95, 0.06), (-7.9, 0), (-5.5, 0), (-3.0, 0)):
    sx, sy = SKY(max(z, -9.75))[2][:2]
    CO.append((z, [(0, sy - dy - 0.02), (sx, sy - dy - 0.02), (sx + 0.13, sy - dy - 0.34), (sx + 0.06, sy - 1.7), (0, sy - 1.7)]))
c = cage(rows_through(CO, 0.45)[0])
painted_faces(c, SHELL)
rounded_creases(c, 0.045, 8, 3)
coaming = tagged(thing(c), "coaming")
tub = loft([[(x, y, z) for x, y in ((-w, lo), (w, lo), (w, 5.0), (-w, 5.0))] for z, w, lo in ((-9.45, 0.72, 0.35), (-7.9, 1.10, 0.95), (-6.7, 1.20, 1.62), (-4.0, 1.20, 1.72))], "bay")
seat_hole = moved(copy(tub), Matrix.Translation((SEAT, 0, 0)))
cut(coaming, tub)
at_seat([coaming])
def bar(points, r=0.034, stuff=STEEL, sides=10):
    return pipe([tuple(p) for p in points], r, stuff, sides)
def pane_line(k, z0, z1, s, many=14):
    return [Vector((s * SKY(z)[k][0], SKY(z)[k][1], z)) for z in np.linspace(z0, z1, many)]
def pane_ring(z):
    p = SKY(z)
    return [Vector((-p[2][0], p[2][1], z)), Vector((-p[1][0], p[1][1], z)), Vector((p[1][0], p[1][1], z)), Vector((p[2][0], p[2][1], z))]
seat = [bar(pane_line(k, -9.72, -3.55, s), r, stuff) for s in (1, -1) for k, r, stuff in ((1, 0.034, STEEL), (2, 0.050, SHADE))] + [bar(pane_ring(z), 0.032) for z in (-8.05, -5.91)] + [bar(pane_ring(-9.72), 0.042, SHADE), bar(pane_ring(-4.02), 0.058, SHADE)]
# who sits behind the glass, seen from outside; from his own seat one sees the room of cockpit_buzzard.py in its place
EYES = Vector((0, 2.97, -6.07))
seated = cabin.cabin(EYES - Vector((0, 0.735, -0.115)), 0.66, 0.86, 0.8) + bulkhead([(x * 0.97, y - 0.03) for x, y, _ in SKY(-4.0)], 1.74, -4.08, 1.05)
deck = lambda z: float(np.interp(z, [-9.4, -7.9, -7.0], [0.62, 1.04, 1.14]))
seated.append(loft([[(x * deck(z), y + h, z) for x, y in ((1, 0.0), (0.55, 0.09), (-0.55, 0.09), (-1, 0.0), (-1, -0.10), (1, -0.10))] for z, h in ((-9.38, 0.52), (-8.3, 1.36), (-7.22, 2.24))], DARK))
seated += [box((x, 1.455 + 0.80 * (z + 8.3), z), (0.08, 0.012, 0.26), LOWER, 0.004, Matrix.Rotation(-0.67, 4, "X")) for x in (-0.42, -0.28, -0.14, 0, 0.14, 0.28, 0.42) for z in (-8.7, -8.3, -7.9)]
seated = at_seat(seated)
middle += at_seat(seat)
lamps = [((SEAT, 3.42, -4.75), (0, 0, 0), 0, (2.6, 2.2, 1.6)), ((SEAT, 2.71, -6.86), (0, -0.88, 0.47), 78, (0.40, 0.25, 0.11))]
c = cage(rows_through([(-4.0, [(0, 3.90), (0.92, 3.87), (1.46, 3.10), (1.62, 2.0)]), (-1.3, [(0, 3.96), (0.98, 3.93), (1.60, 3.12), (1.82, 2.2)]), (4.4, [(0, 3.46), (0.84, 3.44), (1.36, 3.12), (1.60, 2.4)])], 0.5)[0])
painted_faces(c, lambda k, m, n: SHADE if k == -1 else SHELL)
rounded_creases(c, 0.065, 8, 4)
spine = moved(tagged(thing(c), "spine"), Matrix.Translation((SEAT, 0, 0)))

# ---- a cover over the middle engine, out to the stern
c = cage(rows_through(bent([(6.0, [(0, 3.22), (1.62, 3.20), (1.90, 2.95), (1.95, 2.2)]), (10.6, [(0, 3.36), (1.60, 3.34), (1.98, 3.02), (2.04, 2.2)]), (14.7, [(0, 1.72), (1.42, 1.70), (1.74, 1.44), (1.78, 0.75)])], 0.35), 0.5)[0])
painted_faces(c, SHELL)
rounded_creases(c, 0.065, 6, 4)
tail = tagged(thing(c), "tail")
MOUTH = loft([[(x, y, z) for x, y in chamfered(3.55, 0.94, 0.42, 0, -0.42)] for z in (11.4, 15.5)], "bay")
tunnel = loft([[(x, y, z) for x, y in chamfered(1.24, 1.06, 0.40, PX, PY)] for z in (PZ + 12.3, PZ + 15.5)], "bay")

# ---------------------------------------------------------------- what sits in its skin, alike on both sides
f = Fitted(hull=hull, pod=pod, arm=arm, fin=fin, tail=tail)
on = f.skin
f.sink("hull", jets(on["hull"].down(3.45, -10.7), 0.70)), f.sink("hull", jets(on["hull"].up(3.0, -10.4), 0.70)), f.sink("hull", jets(on["hull"].down(4.35, 11.9), 0.70)), f.sink("hull", jets(on["hull"].up(4.2, 11.0), 0.76))
f.sink("pod", louvres(on["pod"].hit((PX, PY - 0.16, -6), (0, 0, 1), (0, -1, 0)), 1.55, 1.20, 0.13, 0.24, 0.55))
f.sink("pod", louvres(on["pod"].down(PX, PZ + 9.35), 1.25, 2.3, 0.115, 0.18, 0.6)), f.sink("pod", jets(on["pod"].hit((20, PY, PZ + 2.55), (-1, 0, 0), (0, 0, 1)), 0.74)), f.sink("pod", jets(on["pod"].up(PX, PZ + 11.0), 0.62))
f.sink("pod", slots(on["pod"].hit((20, PY - 0.35, PZ + 10.6), (-1, 0, 0), (0, 0, 1)), 3, 0.13, 1.5, 0.33, 0.12, 0.0))
f.sink("arm", louvres(on["arm"].down(7.75, PZ + 5.9), 0.95, 2.2, 0.115, 0.17, 0.6)), f.sink("arm", workings(on["arm"].up(7.86, PZ + 6.1), 0.90, 1.6, 0.30, 9))
f.sink("hull", louvres(on["hull"].down(4.96, 6.6), 0.0 + 1.0, 1.5, 0.115, 0.17, 0.6)), f.sink("hull", slots(on["hull"].hit((20, 0.78, -3.25), (-1, 0, 0), (0, 0, 1)), 3, 0.14, 1.9, 0.38, 0.13, 0.14))
f.sink("hull", louvres(on["hull"].up(2.4, -6.4), 1.4, 1.6, 0.115, 0.17, 0.6)), f.sink("hull", workings(on["hull"].up(4.2, -1.2), 1.0, 1.4, 0.32, 6)), f.sink("hull", louvres(on["hull"].up(1.8, 5.6), 1.7, 2.4, 0.115, 0.18, 0.6)), f.sink("hull", workings(on["hull"].up(4.6, 4.6), 0.9, 1.2, 0.30, 12))
f.sink("tail", louvres(on["tail"].down(0.86, 8.6), 1.1, 2.6, 0.115, 0.18, 0.6)), f.sink("tail", slots(on["tail"].down(0.80, 12.4), 3, 0.12, 1.4, 0.32, 0.11, 0.0))
fore, aft = (lambda x: F0[1] + (x - 11.1) / 1.85 * (F1[1] - F0[1])), (lambda x: F0[2] + (x - 11.1) / 1.85 * (F1[2] - F0[2]))
f.fins("fin", [(11.42, fore(11.42) + 0.15), (12.55, fore(12.55) + 0.15), (12.55, aft(12.55) - 0.15), (11.42, aft(11.42) - 0.15)], high=0.05, bars=4)
# what throws splinters: two blocks beside its face, one on each pod, one at the stern
f.sink("hull", launchers(on["hull"].hit((6.05, 6, -5.9), (-0.35, -1, 0.0), (0, 0, 1)), 2, 3)), f.sink("hull", launchers(on["hull"].hit((20, 1.34, 2.4), (-1, 0, 0), (0, 0, 1)), 2, 4)), f.sink("pod", launchers(on["pod"].hit((20, PY + 0.02, PZ + 5.2), (-1, 0, 0), (0, 0, 1)), 2, 4)), f.sink("hull", launchers(on["hull"].down(4.55, 9.5), 2, 3, lean=0.35))
WARM = (8.0, 7.4, 6.3)
for where, x, z, below, strong in (("hull", 4.30, -8.6, False, 1.0), ("hull", 5.05, -3.6, False, 1.1), ("hull", 5.35, 1.4, False, 1.1), ("hull", 5.0, 4.9, False, 1.0), ("pod", 9.35, PZ + 3.5, False, 1.0), ("pod", 10.55, PZ + 7.4, False, 1.0), ("arm", 7.3, PZ + 3.5, False, 1.0), ("tail", 0.95, 6.6, False, 0.9), ("tail", 0.95, 10.9, False, 0.9),
                                   ("hull", 2.4, -8.6, True, 1.0), ("hull", 2.6, 1.6, True, 1.2), ("pod", 9.96, PZ + 5.4, True, 1.0), ("hull", 3.6, 8.2, True, 1.1)):
    f.lamp(where, x, z, below, strong, WARM)
right += f.things
# armour on its face, in front of the gun: three slabs as thick as a hand, each with its own bolts; and on the pods
face = Skin([hull])
def slab(x, z, w, l, high=0.11, corner=0.16, s=face, tag="armour", to=middle):
    m = s.down(x, z)
    t = tagged(slab_on(m, clipped(round_([(-w / 2, -l / 2), (w / 2, -l / 2), (w / 2, l / 2), (-w / 2, l / 2)]), corner), high, SHELL, 0.035), tag)
    to.append(t)
    for a, b_ in ((-1, -1), (1, -1), (1, 1), (-1, 1), (-1, 0), (1, 0)):
        q = m @ Matrix.Translation((a * (w / 2 - 0.13), high, b_ * (l / 2 - 0.19))) @ Matrix.Rotation(-math.pi / 2, 4, "X")
        to.append(moved(lathe([(0, 0.022), (0.034, 0.022), (0.040, 0.010), (0.052, 0.008), (0.052, -0.004), (0, -0.004)][::-1], 6, (0, 0, 0), STEEL), q))
    return m
for x, z, w, l in ((-0.62, -9.15, 1.86, 3.7), (1.34, -9.15, 1.86, 3.7), (0.36, -6.10, 3.0, 1.75)):
    slab(x, z, w, l)

# ---------------------------------------------------------------- and on one side only
one = Fitted(hump=hump, spine=spine)
one.sink("hump", louvres(one.skin["hump"].down(GUN_X, 2.95), 1.15, 1.0, 0.105, 0.16, 0.6)), one.sink("hump", slots(one.skin["hump"].hit((20, TOP - 0.75, -3.4), (-1, 0, 0), (0, 0, 1)), 2, 0.12, 1.5, 0.30, 0.11, 0.0))
one.sink("hump", louvres(one.skin["hump"].down(GUN_X, -6.45), 1.25, 1.15, 0.13, 0.22, 0.5))
one.sink("spine", louvres(one.skin["spine"].down(SEAT, 1.0), 1.0, 1.7, 0.105, 0.16, 0.6))
middle += one.things
roof = Skin([hull])
only = []
for made in (workings(roof.down(-0.15, 0.4), 1.5, 2.2, 0.36, 3), louvres(roof.down(-0.15, 3.3), 1.6, 1.7, 0.115, 0.18, 0.6), jets(roof.down(-0.15, -2.9), 0.74)):
    only += made[0]
    middle += made[1]
for s_, x, z in ((one.skin["hump"], GUN_X, 1.35), (one.skin["spine"], SEAT, -2.6), (roof, -0.75, -4.0), (roof, -0.15, 1.75)):
    m = s_.down(x, z)
    middle += small_lamp(m)
    at, way = lamp_of(m)
    lamps.append((tuple(at), tuple(way), 62, WARM))
for x, z in ((0.95, -3.9), (1.05, -1.0)):                         # two that light the cover of the gun, or he has a black wall at his right
    m = roof.down(x, z, (1, 0, 0.12))
    middle += small_lamp(m)
    at, way = lamp_of(m, down=-0.35)
    lamps.append((tuple(at), tuple(way), 62, tuple(0.8 * c for c in WARM)))
lamps += f.lamps
middle += antenna(one.skin["spine"].down(SEAT, 2.9), 0.85) + antenna(one.skin["spine"].down(SEAT - 0.35, 3.5), 0.55) + [t for z in (-3.1, -2.3) for t in grip(roof.down(-1.35, z), 0.34, 0.06)]
right += antenna(on["pod"].down(PX + 0.75, PZ + 10.9), 0.6)

# ---- the sight: a small turret beside his left shoulder, as tanks have one for whoever commands them; what he sees when he looks to that side
QX, QZ = -5.02, -5.25
foot = roof.down(QX, QZ).translation.y
middle += [lathe([(0.0, 0), (0.42, 0), (0.42, 0.10), (0.36, 0.16), (0.36, 0.22), (0.27, 0.26), (0.24, 1.20), (0.0, 1.20)], 40, (0, 0, 0), LOWER), lathe([(0.25, 0.86), (0.30, 0.87), (0.30, 0.97), (0.25, 0.98)], 40, (0, 0, 0), STEEL)]
for t in middle[-2:]:
    moved(t, Matrix.Translation((QX, foot - 0.12, QZ)) @ Matrix.Rotation(-math.pi / 2, 4, "X"))
QY = foot + 1.44
sight = tagged(shell(bent([(QZ - 0.52, chamfered(0.31, 0.25, 0.09, QX, QY)), (QZ - 0.38, chamfered(0.37, 0.31, 0.11, QX, QY)), (QZ + 0.34, chamfered(0.37, 0.31, 0.11, QX, QY)), (QZ + 0.60, chamfered(0.26, 0.22, 0.08, QX, QY))], 0.05), SHELL, 0.2, 0.030), "sight")
middle += [sight, box((QX - 0.10, QY + 0.02, QZ - 0.525), (0.34, 0.30, 0.03), STEEL, 0.02), box((QX - 0.10, QY + 0.02, QZ - 0.545), (0.27, 0.23, 0.02), GLASS), box((QX, QY + 0.30, QZ - 0.52), (0.74, 0.035, 0.28), LOWER, 0.012)]
middle += lens(Matrix.Translation((QX + 0.20, QY + 0.02, QZ - 0.52)) @ Matrix.Rotation(-math.pi / 2, 4, "X"), 0.075) + [box((QX + s_ * 0.385, QY, QZ + 0.02 + 0.13 * k), (0.03, 0.34, 0.05), STEEL, 0.008) for s_ in (1, -1) for k in range(3)]
middle += [pipe([(QX - 0.16, foot + 0.02, QZ + 0.55), (QX - 0.12, foot + 0.60, QZ + 0.36), (QX - 0.12, QY - 0.34, QZ + 0.36), (QX - 0.12, QY - 0.10, QZ + 0.52)], 0.030, DARK, 10), pipe([(QX + 0.02, foot + 0.02, QZ + 0.58), (QX + 0.04, foot + 0.60, QZ + 0.36), (QX + 0.04, QY - 0.34, QZ + 0.36), (QX + 0.04, QY - 0.08, QZ + 0.54)], 0.022, "copper", 10)] + antenna(Matrix.Translation((QX + 0.18, QY + 0.30, QZ + 0.22)), 0.5)

# ---- its nose: a slot below the sloped face, with what sees and measures; lamps at both ends
NZ = -12.02
middle += [box((0, -1.13, NZ), (4.1, 0.50, 0.30), DARK, 0.03), box((0, -0.86, NZ - 0.13), (4.3, 0.06, 0.34), LOWER, 0.015), box((0, -1.40, NZ - 0.13), (4.3, 0.06, 0.34), LOWER, 0.015)]
for x, r in ((-1.45, 0.17), (-1.02, 0.11), (1.30, 0.20)):
    middle += lens(Matrix.Translation((x, -1.13, NZ - 0.17)) @ Matrix.Rotation(-math.pi / 2, 4, "X"), r)
middle += [box((0.10, -1.13, NZ - 0.16), (1.30, 0.34, 0.08), STEEL, 0.03), box((0.10, -1.13, NZ - 0.21), (1.12, 0.22, 0.03), GLASS)] + [box((0.10 + x, -1.13, NZ - 0.225), (0.012, 0.22, 0.02), STEEL) for x in (-0.28, 0, 0.28)]
right += [box((3.05, -1.04, -12.13), (0.86, 0.055, 0.06), LAMP, 0.012), box((3.05, -0.985, -12.08), (0.98, 0.045, 0.30), STEEL, 0.014), box((3.05, -1.095, -12.08), (0.98, 0.045, 0.30), STEEL, 0.014)] + [box((3.05 + s_ * 0.47, -1.04, -12.08), (0.04, 0.15, 0.30), STEEL, 0.01) for s_ in (1, -1)]
lamps += [((s_ * 3.05, -1.04, -12.7), (0, -0.25, -1), 42, (4.5, 4.2, 3.6)) for s_ in (1, -1)]
right += [box((12.96, PY + 3.72, PZ + 11.7), (0.04, 0.08, 0.45), RED, 0.015)]
right += lens(on["hull"].down(2.3, -11.7), 0.11)
# in the groove along its side: pipes, brackets, boxes
at = [-11.9, -9.6, -7.2, -4.6, -2.0, 0.6]
for i, (z0, z1) in enumerate(zip(at, at[1:])):
    (x0, y0, _), (x1, y1, _) = LINES(z0)[3], LINES(z1)[3]
    way = Vector((z1 - z0, 0, x0 - x1)).normalized()
    right += channel([(x0 - 0.64, y0 - 0.47, z0 + 0.10), (x1 - 0.64, y1 - 0.47, z1 - 0.10)], way, 60 + i)
# what feeds the pods: along the hind edges of the arms, from hull to pod
for dy, r, stuff in ((0.24, 0.10, STEEL), (0.02, 0.065, "copper"), (-0.20, 0.085, MACHINE)):
    right.append(pipe([(6.35, 0.20 + dy, 8.75), (6.9, 0.24 + dy, 9.02), (8.0, 0.40 + dy, 8.82), (8.75, 0.47 + dy, 8.65)], r, stuff, 14))
right += [box((7.35, 0.32, 8.92), (0.10, 0.70, 0.34), LOWER, 0.02), box((8.05, 0.42, 8.76), (0.10, 0.70, 0.34), LOWER, 0.02)]

# ---- engines: two mouths above each other in each pod
def mouth(x, y, w, h, z, bars=(-0.6, -0.2, 0.2, 0.6)):
    o = octagons(x, y)
    c = min(w, h) * 0.36
    out = [tube_of(o, [(z - 0.60, w + 0.045, h + 0.045, c), (z - 0.18, w + 0.030, h + 0.030, c), (z - 0.02, w + 0.012, h + 0.012, c), (z, w - 0.008, h - 0.008, c), (z - 0.04, w - 0.025, h - 0.025, c), (z - 0.55, w - 0.06, h - 0.06, c * 0.9), (z - 1.35, w - 0.16, h - 0.14, c * 0.8), (z - 1.95, w - 0.28, h - 0.22, c * 0.7)])]
    out += [box((x, y, z - 1.94), (2 * w - 0.55, 2 * h - 0.42, 0.03), FIRE)] + [box((x + k * w, y, z - 0.85), (0.034, 2 * h - 0.16, 0.66), STEEL, 0.008) for k in bars]
    many_ = max(5, round(2 * w / 0.17))
    for i in range(many_):
        q = x - w + (i + 0.5) * 2 * w / many_
        if abs(q - x) < w - c * 0.7:
            out += [box((q, y + s_ * (h + 0.045), z - 0.28), (2 * w / many_ - 0.018, 0.024, 0.50), STEEL, 0.008, Matrix.Rotation(s_ * 0.05, 4, "X")) for s_ in (1, -1)]
    return out
right += mouth(PX, PY + 0.56, 1.16, 0.455, PZ + 14.55) + mouth(PX, PY - 0.56, 1.16, 0.455, PZ + 14.55)
right += [box((PX, PY, PZ + 13.35), (2.4, 2.02, 0.10), LOWER, 0.02), box((PX, PY, PZ + 13.75), (2.2, 0.10, 0.70), MACHINE, 0.02)]
for s_ in (1, -1):
    right += ram((PX + s_ * 0.55, PY + 1.17, PZ + 12.9), (PX + s_ * 0.55, PY + 1.06, PZ + 14.15), 0.030) + ram((PX + s_ * 0.55, PY - 1.17, PZ + 12.9), (PX + s_ * 0.55, PY - 1.06, PZ + 14.15), 0.030)
    right += [pipe([(PX + s_ * 1.30, PY + 0.25, PZ + 13.0), (PX + s_ * 1.33, PY + 0.25, PZ + 13.8), (PX + s_ * 1.22, PY + 0.40, PZ + 14.2)], 0.032, "copper", 10), pipe([(PX + s_ * 1.30, PY - 0.25, PZ + 13.0), (PX + s_ * 1.33, PY - 0.25, PZ + 13.8), (PX + s_ * 1.22, PY - 0.40, PZ + 14.2)], 0.028, DARK, 8)]
# the middle one, between radiators in a dark mouth
middle += mouth(0, -0.42, 1.10, 0.70, 14.6, (-0.5, 0, 0.5))
right += [box((1.52 + 0.145 * k, -0.42, 12.75), (0.018, 1.50, 1.9), MACHINE) for k in range(13)] + [box((2.40, -0.42 + y, 13.62), (1.90, 0.045, 0.07), STEEL, 0.01) for y in (-0.55, -0.18, 0.18, 0.55)] + [box((1.36, -0.42, 13.2), (0.10, 1.75, 1.2), LOWER, 0.02)]
right += [pipe([(1.25, 0.32, 13.6), (1.55, 0.36, 13.9), (2.6, 0.36, 13.92), (3.35, 0.30, 13.6)], 0.055, "copper", 12), pipe([(1.25, -1.16, 13.6), (1.55, -1.20, 13.9), (2.6, -1.20, 13.92), (3.35, -1.14, 13.6)], 0.055, STEEL, 12)]
lamps += [((s_ * 2.45, 0.42, 14.35), (0, -0.7, -0.7), 70, (3.6, 3.2, 2.5)) for s_ in (1, -1)]

# ---- the holes
f.cut({"hull": [MOUTH, seat_hole, hole(GUN, GW, GL, GD), *only], "pod": [hole(LASERS, LW, LL, LD), hole(MISSILES, MW, ML, MD), tunnel]})
one.cut({"hump": [hole(GUN, GW, GL, GD)]})
right_half(tail)
hull_middle, hull_side = beyond(hull, SAME)
middle += [hull_middle, hump, spine, coaming, *rim(GUN, GW, GL)]
right += [hull_side, pod, arm, root, *straps, fin, tail, *rim(LASERS, LW, LL), *rim(MISSILES, MW, ML)]

# ---------------------------------------------------------------- its paint
COLOURS = {SHELL: GREEN[:2], SHADE: SOOTY[:2], LINE: BONE[:2], LOWER: ((0.054, 0.056, 0.051), 0.46), SEAM: ((0.030, 0.030, 0.030), 0.62)}
BURNT = [((PX, PY, PZ + 14.6), 2.2, 0.9), ((0, 0.2, 14.8), 1.9, 0.8), ((3.45, 0.4, -10.5), 0.5, 0.35), ((4.35, 1.3, 12.1), 0.5, 0.35), ((PX + 1.6, PY, PZ + 2.8), 0.55, 0.35), ((4.6, 1.9, -6.2), 0.8, 0.45), ((PX + 1.6, PY, PZ + 4.9), 0.9, 0.45), ((GUN_X, 3.6, -5.2), 1.1, 0.5)]
HANDS = [((PX, PY + 1.5, PZ + 5.2), 1.7), ((PX, PY - 1.5, PZ + 7.9), 1.8), ((3.06, 3.9, -1.75), 2.6), ((3.3, 2.4, -3.0), 1.2), ((PX, PY + 1.5, PZ + 9.3), 1.2), ((0.15, 3.2, 0.4), 1.4), ((7.75, 0.9, PZ + 5.9), 1.2)]
written = Written([("side", PY - 0.62, PY + 0.62, PZ + 6.35, PZ + 9.55), ("top", 9.05, 10.87, PZ + 11.62, PZ + 12.9), ("top", 9.25, 10.67, PZ + 3.30, PZ + 3.72)])
written.fenced(pod)


def drawn():
    d = skin.Plan()
    d.SCALE, d.WIDE, d.HIGH, d.LOW = 160.0, 14.5, 4.6, -3.4
    w = lambda *a, **k: plated.lettered(d, *a, **k)
    w("right", "words", "BUZZARD", (PZ + 7.95, PY), 0.62), w("left", "words", "BUZZARD", (PZ + 7.95, PY), 0.62)
    for s_ in (1, -1):
        w("top", "words", "5", (s_ * PX, PZ + 12.2), 0.80, 0), w("top", "warn", "DANGER", (s_ * PX, PZ + 3.53), 0.16, 180)
    w("top", "warn", "DANGER", (GUN_X, -4.72), 0.16, 180), w("top", "words", "RESCUE", (SEAT + 1.72, -5.2), 0.13, 90)
    return d


def its_paint(t):
    look = plated.Look(t)
    p, n = t.at, t.normal
    x, y, z = np.abs(p[:, 0]), p[:, 1], p[:, 2]
    knots = np.linspace(-12.5, 13.9, 180)
    row = LINES(knots)
    line = lambda k: (lambda q: np.interp(q, knots, row[:, k, 0]).astype(np.float32))
    c, sh, ch = line(1), line(2), line(3)
    is_ = {k: t.tag == k for k in ("hull", "pod", "arm", "fin", "hump", "spine", "tail", "coaming", "armour", "sight", "root")}
    hull_, up, down = is_["hull"], n[:, 1] > 0.22, n[:, 1] < -0.22
    A, X, Y, Z, F = (lambda q: np.abs(q[:, 0])), (lambda q: q[:, 0]), (lambda q: q[:, 1]), (lambda q: q[:, 2]), plated.field
    first, second = x < c(z), x < sh(z)
    big = (1.1, 3.1)                                                 # larger plates than on the others: it is the thickest of them
    F(look, hull_ & up & first, lambda q: X(q) / c(q[:, 2]) * 3.0, Z, (-3.0, 3.0, -12.5, 13.9), 3, big, [("v", -4.7), ("v", 1.6), ("v", 6.0), ("u", 0.95), ("u", -1.45)])
    F(look, hull_ & up & ~first & second, lambda q: (A(q) - c(q[:, 2])) / (sh(q[:, 2]) - c(q[:, 2])) * 2.6, Z, (0, 2.6, -12.5, 13.9), 21, big, [("v", -9.6), ("v", -4.7), ("v", 0.4), ("v", 4.0), ("v", 8.4)])
    F(look, hull_ & (n[:, 1] > -0.05) & ~second, lambda q: q[:, 1], Z, (-0.9, 2.0, -12.5, 13.9), 8, big, [("v", -9.6), ("v", -4.7), ("v", 0.4), ("v", 4.0), ("v", 8.4)])
    F(look, hull_ & down, lambda q: A(q) / ch(q[:, 2]) * 6.0, Z, (0, 6.0, -12.5, 13.9), 5, (1.2, 3.4), [("v", -8.0), ("v", -3.2), ("v", 2.8), ("v", 7.6), ("u", 2.9)])
    turn = lambda q: np.where(np.abs(q[:, 1] - PY) > 1.0, A(q) - PX, np.sign(A(q) - PX) * (1.62 + 1.0 - (q[:, 1] - PY) * np.sign(q[:, 1] - PY + 1e-6)))
    for w, u, box_, seed in ((up, lambda q: A(q) - PX, (-1.7, 1.7), 14), (down, lambda q: A(q) - PX, (-1.7, 1.7), 15), (~up & ~down, Y, (PY - 1.5, PY + 1.5), 16)):
        F(look, is_["pod"] & w, u, Z, (*box_, PZ + 0.7, PZ + 13.7), seed, (0.95, 2.7), [("v", PZ + 3.1), ("v", PZ + 7.1), ("v", PZ + 11.4)])
    for w, seed in ((up, 41), (~up, 42)):
        F(look, is_["root"] & w, lambda q: A(q) - np.interp(q[:, 2], [r[0] for r in rows], [r[1][3][0] for r in rows]).astype(np.float32), Z, (-0.7, 0.5, -2.0, 9.8), seed, (0.7, 1.9), [("v", -0.4), ("v", 2.8), ("v", 5.2), ("v", 8.0)], things=0.3)
    F(look, is_["arm"] & up, A, Z, (5.6, 8.75, -1.1, 9.0), 17, (0.9, 2.4), [("v", 2.0), ("v", 6.9)]), F(look, is_["arm"] & ~up, A, Z, (5.6, 8.75, -1.1, 9.0), 18, (0.9, 2.4), [("v", 2.0), ("v", 6.9)])
    F(look, is_["fin"], lambda q: q[:, 1], lambda q: q[:, 2] - PZ - 1.35 * (q[:, 1] - PY - 1.3), (PY + 1.2, PY + 3.9, 6.5, 12.5), 19, (0.6, 1.6), things=0.3)
    F(look, is_["hump"], lambda q: X(q) + 0.9 * np.maximum(TOP - 0.2 - q[:, 1], 0) * np.sign(X(q) - GUN_X), Z, (0.4, 5.6, -7.7, 4.9), 20, (0.9, 2.6), [("v", -5.0), ("v", 1.6)])
    F(look, is_["spine"], lambda q: X(q) + 0.9 * np.maximum(3.6 - q[:, 1], 0) * np.sign(X(q) - SEAT), Z, (-6.2, -0.4, -4.0, 4.4), 22, (0.9, 2.5), [("v", -1.4), ("v", 2.2)])
    F(look, is_["coaming"], Y, Z, (0, 3.2, -9.95, -3.0), 23, (0.7, 1.9), [("v", -7.0), ("v", -4.9)], things=0.6)
    F(look, is_["tail"], lambda q: A(q) + 0.9 * np.maximum(2.9 - q[:, 1] - np.maximum(q[:, 2] - 10.6, 0) * 0.4, 0), Z, (0, 3.2, 6.0, 14.7), 24, (0.9, 2.6), [("v", 7.1), ("v", 10.6), ("v", 13.5)])
    F(look, is_["sight"], Y, Z, (0.5, 4.0, -5.9, -4.5), 26, (0.35, 0.8), things=0.0)
    F(look, is_["armour"], X, Z, (-2.0, 3.0, -11.4, -5.0), 25, (1.5, 3.6), things=0.35, screws=0.0)
    coat, over = plated.Coat(len(p)), plated.over
    for s, paint in COLOURS.items():
        coat.put(t.is_stuff(s), (*paint, 0.15))
    shell_ = t.is_stuff(SHELL) | (is_["pod"] & t.is_stuff(LINE))
    coat.put(shell_, GREEN)
    # Two greens, one of them for what carries and covers; its belly is nearly black. A band the colour of bone around each pod and across the cover of the gun.
    under = 1 - plated.step(-0.10, 0.30, n[:, 1])
    coat.put(shell_ & (is_["arm"] | is_["root"] | is_["spine"] | is_["tail"] | is_["coaming"]), MOSS), coat.put(shell_ & hull_ & up & first, MOSS)
    coat.put((shell_ & hull_) * np.where(z > 11.6, 1.0, 1 - plated.step(-0.95, -0.55, y + 0.0 * z) * (n[:, 1] > -0.3)), SOOTY)
    coat.put((shell_ & (is_["arm"] | is_["root"] | is_["fin"])) * under, SOOTY)
    pod_ = shell_ & is_["pod"]
    coat.put(pod_ * (1 - over(y, PY - 0.98)), SOOTY), coat.put(pod_ * over(z, PZ + 11.45), MOSS), coat.put(pod_ * (1 - over(z, PZ + 1.55)), SOOTY)
    coat.put(pod_ * over(z, PZ + 11.18) * (1 - over(z, PZ + 11.32)) * over(y, PY - 0.98), BONE)
    hump_ = shell_ & is_["hump"]
    coat.put(hump_ * (1 - over(z, -5.35)), SOOTY), coat.put(hump_ * over(z, -5.35) * (1 - over(z, -5.21)), BONE)
    coat.put((shell_ & is_["fin"]) * over(y, PY + 3.35), SOOTY), coat.put((shell_ & is_["fin"]) * over(y, PY + 3.23) * (1 - over(y, PY + 3.35)), BONE)
    coat.put((shell_ & is_["tail"]) * over(z, 13.5), SOOTY)
    return plated.finished(look, coat.colour, coat.rough, coat.metal, np.ones(len(p), np.float32), drawn(), (0.44, 0.44), (BONE[0], (0.42, 0.040, 0.012)), BURNT, HANDS, worn=1.35)


# ---------------------------------------------------------------- what moves
takes("laser", LASER, 1.25, 0.47, -0.05, LW, LL, LD), takes("missiles", RACK, 1, 0.62, -0.02, MW, ML, MD), takes("gun", CANNON, 1.4, 0.45, 0.37, GW, GL, GD)
parts, hangs = {}, {}
hinge = lambda m, s_, w: m @ Matrix.Translation((s_ * w / 2, 0, 0))
for s, name in ((1, "right"), (-1, "left")):
    parts[f"laser_door_{name}"], parts[f"missile_door_{name}"], parts[f"gun_door_{name}"] = door(s, LW, LL), door(s, MW, ML, LOWER), door(s, GW, GL)
    hangs[f"laser_door_{name}"], hangs[f"missile_door_{name}"], hangs[f"gun_door_{name}"] = hinge(LASERS, s, LW), hinge(MISSILES, s, MW), hinge(GUN, s, GW)
size = int(os.environ.get("VKPLAY_SHEET", "4096"))
whole = [*right, *(mirrored(t) for t in right), *middle]
finish("buzzard", WHAT, whole, parts, [(LASERS, LW, LL), (MISSILES, MW, ML)], ((SHELL, SHADE, LINE, LOWER, SEAM), COLOURS, its_paint, hangs), size, twins=(right, middle, written.alone), glass=[glass], lamps=lamps, inside=seated,
       solid=[whole_hull, *two([pod, arm, root, fin]), hump, spine], single=[(GUN, GW, GL)])
