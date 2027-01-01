"""The heavy fighter, 28 m: two armoured prongs, the seat deep in the notch between them, and below it a gun that slides out as far as the prongs reach. Four engines, and between them an open back in which one sees what
feeds the gun.
  blender --background --factory-startup --python tools/space/shrike.py -- assets/models/space
writes shrike.gltf and .bin: `shrike`, `shrike_fire` in its engines, `shrike_glass`, and what moves: doors, shutters, plates, the gun. Its laser and the jacks below its weapons are in gyrfalcon.gltf. Where all that is stands once more in
src/scenes/space/mounts.cpp; its lamps: assets/game/hulls/lamps.txt. Philipp, 2026-12-31: "We can keep both of these ships", after "Hardpoints have to make sense"; and on the first Gyrfalcon that was one skin with things
sunk into it: "Much better". So it is made the same way (flowing.py, fittings.py, plated.py), with the shape it had.
Metres, nose along -z. Engines at (+-4.35 +- 0.78, -0.10, 12.95)."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hull_kit import *
from detail import Skin, antenna, channel, grip, lens, ram
from fittings import *
from joints import collar
from shapes import copy
import cabin
import plated
import skin

begin()
SOFT[0] = True
SAND, UMBER, SOOTY, RUST = ((0.300, 0.255, 0.182), 0.36, 0.35), ((0.125, 0.104, 0.076), 0.40, 0.35), ((0.036, 0.034, 0.032), 0.44, 0.25), ((0.40, 0.092, 0.012), 0.38, 0.05)
WHAT = stuffs(SAND[0], SOOTY[0], (0.070, 0.068, 0.064), **{SEAM: ("seam", (0.05, 0.05, 0.05), 0, 1.0, "lacquer", 5.0, None), "copper": ("copper", (0.42, 0.20, 0.10), 1, 0.42, None, 1, None), **cabin.STUFFS})
WHAT[LAMP] = ("lamp", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (1.0, 0.90, 0.74, 60.0))
WHAT[MACHINE] = ("machinery", (0.115, 0.108, 0.098), 0.7, 0.9, "sheet", 1.6, None)
WHAT["bay"] = ("bay", (0.040, 0.040, 0.041), 0, 0.8, "sheet", 2.0, None)
right, middle = [], []
two = lambda made: [q for a in made for q in (a, mirrored(a))]

# ---- the hull: roof, shoulder, outer slope, edge, gap, edge below, slope below, belly
rows = []
for z, c, sh, ch, lo, bottom, d in ((-12.4, (2.7, 0.30), (3.7, 0.12), (4.15, -0.12), 3.5, -0.95, (1.6, 1.6, 0.8)), (-7.0, (2.75, 1.05), (4.7, 0.52), (5.75, -0.12), 4.6, -1.35, (0, 0, 0)), (-1.2, (2.7, 2.05), (5.4, 1.10), (7.7, -0.20), 5.6, -1.85, (0, 0, 0)),
                                    (4.6, (2.5, 2.30), (5.6, 1.25), (8.4, -0.30), 6.0, -2.05, (0, 0, 0)), (10.2, (2.2, 1.70), (4.9, 0.95), (6.9, -0.20), 5.0, -1.55, (0, 0, -1.2))):
    x, y = ch
    rows.append((z, [(0, c[1], d[0]), (*c, d[0]), (*sh, d[1]), (x, y, d[2]), (x - 0.05, y - 0.26, d[2]), (x - 0.62, y - 0.30, d[2] * 0.7), (x - 0.62, y - 0.52, d[2] * 0.5), (x - 0.22, y - 0.56, d[2] * 0.5), (x - 0.30, y - 0.80, d[2] * 0.3), (lo, bottom, 0.3 if z < -12 else 0), (0, bottom, 0.3 if z < -12 else 0)]))
many, LINES = rows_through(rows, 0.45)
b = cage(many)
painted_faces(b, lambda k, m, n: DARK if k in (4, 5, 6) else SHADE if k == -2 else SHELL)
strip = b.faces.layers.int["strip"]
def between(*pairs):
    pairs = {frozenset(p) for p in pairs}
    return lambda e: len(e.link_faces) == 2 and frozenset(f[strip] for f in e.link_faces) in pairs
rounded_creases(b, 0.085, 3, 4, between((0, 1), (1, 2)))
rounded_creases(b, 0.085, 3, 4, between((8, 9), (7, 8)))
rounded_creases(b, 0.035, 3, 3, between((2, 3)))
rounded_creases(b, 0.025, 3, 2, between((3, 4), (6, 7), (-1, 0), (-1, 1), (-1, 2), (-1, 3), (-1, 7), (-1, 8), (-1, 9)))
hull = tagged(thing(b), "hull")
# the notch in the bow, wider ahead; and the open back, where the machinery of the gun lies
notch = loft([[(x, y, z) for x, y in ((-w, -3), (w, -3), (w, 4), (-w, 4))] for z, w in ((-14, 2.15), (-9.0, 1.85), (-5.0, 1.62))], SHADE)
back = loft([[(x, y, z) for x, y in ((-w + 0.35, 0.9), (w - 0.35, 0.9), (w, 3.4), (-w, 3.4))] for z, w in ((1.2, 1.35), (2.0, 1.65), (11, 1.65))], SHADE)
tunnel = loft([[(4.35 + x, y, z) for x, y in chamfered(1.95, 0.98, 0.35, 0, -0.08)] for z in (8.6, 12)], "bay")
whole_hull = copy(hull)
cut(whole_hull, [copy(notch), copy(back)])

# ---- wings: slabs with clipped ends, bent down
W0, W1 = (0.6, 2.4, 7.0, 8.6), (6.0, 6.8, 9.6, 10.4)
IN = 5.6                                          # it begins deep in the hull (joints.py)
into = lambda a, e: a + (e - a) * (IN - 7.2) / 4.1
wing_ = tagged(wing((IN, into(-0.42, -1.75), tuple(into(a, e) for a, e in zip(W0, W1))), (11.3, -1.75, W1), into(0.42, 0.16), 0.16, crease=0.045), "wing")
CHINE, LEAD = (lambda z: float(np.interp(z, [r[0] for r in rows], [r[1][3][0] for r in rows]))), (lambda z: 7.2 + (z - W0[0]) * 4.1 / (W1[0] - W0[0]))
root, straps = collar(Skin([whole_hull]), Skin([wing_]), CHINE, LEAD, (-1.6, -0.3, 1.0), (6.5, 8.3), (2.4, 4.1, 5.8), (3.0, 5.0, 7.4), reach=0.20, inside=0.34, rise=0.09)

# ---- the shoulders: a hump along each prong, in which a laser lies
A6, A2 = [(3.0, 1.42), (4.95, 0.88), (5.05, 0.30), (2.98, 0.60)], [(3.0, 2.12), (5.05, 1.552), (5.25, 0.85), (2.98, 1.2)]
straight = lambda z: (z, [tuple(a + (e - a) * (z + 6.2) / 3.8 for a, e in zip(p, q)) for p, q in zip(A6, A2)])       # flat where the laser lies
hump = tagged(shell([(-8.6, [(3.15, 0.98), (4.55, 0.62), (4.42, 0.35), (3.12, 0.35)]), straight(-6.2), straight(-5.85), straight(-2.75), straight(-2.4), (-0.9, [(3.05, 2.17), (5.05, 1.42), (5.25, 1.00), (3.03, 1.4)])], SHELL, 0.45, 0.045), "hump")
n = (Vector((4.95, 0.88, -6.2)) - Vector((3.0, 1.42, -6.2))).cross(Vector((3.0, 2.12, -2.4)) - Vector((3.0, 1.42, -6.2)))
n = n if n.y > 0 else -n
LASERS = frame_at(Vector((4.0, 1.503, -4.3)) + n.normalized() * 0.022, n)
MISSILES = frame_at((4.15, -1.60, -4.1), (0, -1, -0.09), (-1, 0, 0))
LW, LL, LD, MW, ML, MD = 1.10, 2.75, 1.05, 1.15, 3.2, 1.14

# ---- what covers the engines
cowl = tagged(shell([(0.4, [(5.35, 1.36), (5.55, 1.26), (5.6, 1.0), (5.5, 0.8), (3.2, 0.8), (3.1, 1.2), (3.15, 1.9), (3.3, 2.0)]), (2.0, [(5.5, 1.95), (5.85, 1.72), (5.95, 1.1), (5.7, 0.8), (3.1, 0.8), (2.95, 1.3), (3.0, 2.35), (3.2, 2.52)]), (6.6, [(5.45, 1.98), (5.80, 1.75), (5.9, 1.0), (5.6, 0.7), (3.0, 0.7), (2.85, 1.3), (2.9, 2.32), (3.1, 2.50)]), (11.6, [(5.55, 1.05), (5.9, 0.88), (6.0, 0.7), (5.9, 0.5), (2.8, 0.5), (2.7, 0.8), (2.75, 1.10), (2.95, 1.25)])], SHELL, 0.45, 0.055), "cowl")

# ---- the seat: a pod in the notch above the gun, glass over it
SKY_ROWS = [(-8.6, [(0, 0.02), (0.50, 0.01), (0.92, -0.18)]), (-7.0, [(0, 1.13), (0.70, 1.10), (1.28, 0.42)]), (-4.6, [(0, 2.30), (0.80, 2.25), (1.48, 1.35)]), (-2.4, [(0, 2.46), (0.82, 2.41), (1.44, 1.9)])]
more, SKY = rows_through(SKY_ROWS, 0.24)
g = cage(more, (False, False))
painted_faces(g, GLASS)
glass = thing(g)
pod_rows = [(-8.75, [(0, -0.20), (0.88, -0.22), (0.95, -0.42), (0.80, -0.70), (0, -0.74)]), (-7.0, [(0, 0.40), (1.28, 0.40), (1.40, -0.05), (1.12, -0.95), (0, -1.00)]), (-4.6, [(0, 1.33), (1.48, 1.33), (1.58, 0.55), (1.45, -1.05), (0, -1.10)]), (-1.9, [(0, 1.95), (1.44, 1.95), (1.58, 1.15), (1.50, -1.05), (0, -1.10)])]
b = cage(rows_through(pod_rows, 0.45)[0])
painted_faces(b, SHELL)
rounded_creases(b, 0.045, 8, 3)
pod = tagged(thing(b), "pod")
sill = lambda z: SKY(z)[2]
tub = loft([[(x, y, z) for x, y in ((-w, lo), (w, lo), (w, 3.5), (-w, 3.5))] for z, w, lo in ((-8.25, 0.70, -0.14), (-7.0, 1.12, -0.14), (-5.4, 1.30, -0.12), (-3.05, 1.30, 0.10))], "bay")
bore = loft([[(x, y, z) for x, y in chamfered(0.38, 0.36, 0.10, 0, -0.66)] for z in (-9.6, -2.0)], "bay")
collar = shell([(-9.12, chamfered(0.98, 0.50, 0.16, 0, -0.66)), (-8.55, chamfered(1.00, 0.52, 0.16, 0, -0.66))], LOWER, 0.3, 0.02)
seat_hole = copy(tub)
cut(pod, [tub, copy(bore)]), cut(collar, bore)
middle.append(collar)
def bar(points, r=0.034, stuff=STEEL, sides=10):
    return pipe([tuple(p) for p in points], r, stuff, sides)
def pane_line(k, z0, z1, many=14):
    return [Vector((*SKY(z)[k][:2], z)) for z in np.linspace(z0, z1, many)]
def pane_ring(z):
    p = SKY(z)
    return [Vector((0, p[0][1], z)), Vector((*p[1][:2], z)), Vector((*p[2][:2], z))]
right += [bar(pane_line(1, -8.58, -2.45), 0.032), bar(pane_line(2, -8.58, -2.45), 0.048, SHADE)] + [bar(pane_ring(z), 0.030) for z in (-7.65, -4.30)] + [bar(pane_ring(-8.57), 0.040, SHADE), bar(pane_ring(-3.02), 0.055, SHADE)]
EYES = Vector((0, 1.72, -4.50))                 # above the sill, or he would see nothing of his prongs; the same in cockpit_shrike.py and cockpit.cpp
seated = cabin.cabin(EYES - Vector((0, 0.735, -0.115)), 0.70, 0.9, 0.8)
seated += bulkhead([(x * 0.97, y - 0.03) for x, y, _ in SKY(-3.12)], 0.05, -3.15, 1.20)
deck = lambda z: float(np.interp(z, [-8.3, -7.0, -5.9], [0.66, 1.08, 1.24]))
seated.append(loft([[(x * deck(z), y + h, z) for x, y in ((1, 0.0), (0.55, 0.09), (-0.55, 0.09), (-1, 0.0), (-1, -0.10), (1, -0.10))] for z, h in ((-8.28, -0.10), (-7.0, 0.40), (-5.66, 1.02))], DARK))
seated += [box((x, 0.535 + 0.46 * (z + 6.9), z), (0.08, 0.012, 0.30), LOWER, 0.004, Matrix.Rotation(-0.43, 4, "X")) for x in (-0.42, -0.28, -0.14, 0, 0.14, 0.28, 0.42) for z in (-7.25, -6.85, -6.45)]
seated += [box((s_ * 1.27, 0.62, -4.4), (0.012, 0.018, 2.0), "edge") for s_ in (1, -1)]
lamps = [((0, 2.20, -3.62), (0, 0, 0), 0, (3.6, 3.1, 2.4)), ((0, 1.62, -5.42), (0, 0, 0), 0, (0.25, 0.9, 1.15))]

rows = [(-3.0, [(0, 2.52), (0.90, 2.50), (1.56, 1.95), (1.66, 0.9)]), (-0.6, [(0, 2.66), (1.0, 2.63), (1.78, 2.15), (2.1, 1.3)]), (1.75, [(0, 2.48), (0.95, 2.45), (1.72, 2.2), (2.1, 1.4)])]
b = cage(rows_through(rows, 0.45)[0])
painted_faces(b, lambda k, m, n: SHADE if k == -1 else SHELL)
rounded_creases(b, 0.06, 8, 4)
spine = tagged(thing(b), "spine")

# ---------------------------------------------------------------- what sits in its skin
f = Fitted(hull=hull, wing=wing_, hump=hump, cowl=cowl)
on = f.skin
f.sink("hull", jets(on["hull"].down(3.25, -9.75), 0.66)), f.sink("hull", jets(on["hull"].up(3.1, -9.6), 0.66)), f.sink("hull", jets(on["hull"].down(6.35, 8.1), 0.66)), f.sink("hull", jets(on["hull"].up(4.6, 7.0), 0.74))
f.sink("wing", jets(on["wing"].down(10.75, 8.55), 0.44))
f.sink("cowl", louvres(on["cowl"].down(4.36, 1.22), 1.55, 1.05, 0.115, 0.22, 0.6)), f.sink("cowl", louvres(on["cowl"].down(4.32, 5.1), 1.25, 2.1, 0.105, 0.16, 0.6)), f.sink("cowl", slots(on["cowl"].down(4.30, 9.0), 4, 0.11, 1.3, 0.27, 0.10, 0.0))
f.sink("hull", slots(on["hull"].down(6.75, 3.3), 3, 0.14, 1.9, 0.38, 0.13, -0.14)), f.sink("hull", workings(on["hull"].down(6.10, -2.6), 0.95, 1.05, 0.34, 4)), f.sink("hull", louvres(on["hull"].down(6.55, 6.0), 0.85, 1.0, 0.105, 0.16, 0.6, slant=-0.2))
f.sink("hull", louvres(on["hull"].up(3.0, 0.8), 1.3, 1.6, 0.115, 0.17, 0.6)), f.sink("hull", workings(on["hull"].up(4.9, 2.6), 0.9, 1.3, 0.30, 6)), f.sink("hull", louvres(on["hull"].up(1.2, 5.4), 1.4, 2.0, 0.115, 0.17, 0.6))
fore, aft = (lambda x: 2.4 + (x - 7.2) * 1.073), (lambda x: 7.0 + (x - 7.2) * 0.634)
for x0, x1 in ((8.68, 9.42), (9.58, 10.24)):
    f.fins("wing", [(x0, fore(x0) + 0.35), (x1, fore(x1) + 0.35), (x1, aft(x1) - 0.35), (x0, aft(x0) - 0.35)], bars=4)
for where, x, z, below, strong in (("hull", 2.35, -8.4, False, 1.0), ("hump", 3.35, -6.9, False, 0.9), ("hull", 5.35, -5.2, False, 1.1), ("hull", 6.95, -0.6, False, 1.2), ("hull", 7.35, 5.2, False, 1.1), ("cowl", 4.35, 2.75, False, 1.0), ("cowl", 4.35, 7.35, False, 1.0), ("wing", 7.75, 3.4, False, 0.0), ("wing", 10.6, 6.9, False, 1.0),
                                   ("hull", 2.4, 5.5, False, 1.0), ("hull", 2.6, -7.6, True, 1.0), ("hull", 2.0, -1.8, True, 1.2), ("hull", 5.0, 4.6, True, 1.2)):
    if strong:
        f.lamp(where, x, z, below, strong, (8.0, 7.2, 5.9))
right += f.things
lamps += f.lamps
# small things
right += [t for z in (-8.0, -7.3) for t in grip(on["hull"].down(2.3, z), 0.30, 0.06)] + lens(on["hull"].down(2.45, -10.35), 0.11) + lens(on["hull"].down(2.45, -9.95), 0.075) + lens(on["hull"].up(2.6, -11.2), 0.14)
top = Skin([spine])
middle += antenna(top.down(0.0, -1.4), 0.55)
right += antenna(on["cowl"].down(3.35, 7.9), 0.60)
# lamps in its prongs, and at the ends of its wings
right += [box((3.05, -0.36, -11.95), (0.70, 0.045, 0.06), LAMP, 0.01), box((3.05, -0.315, -11.92), (0.80, 0.035, 0.28), STEEL, 0.012), box((3.05, -0.405, -11.92), (0.80, 0.035, 0.28), STEEL, 0.012)] + [box((3.05 + s_ * 0.385, -0.36, -11.92), (0.035, 0.12, 0.28), STEEL, 0.01) for s_ in (1, -1)] + [box((11.33, -1.75, 8.4), (0.04, 0.07, 0.5), RED, 0.015)]
lamps += [((s_ * 3.05, -0.36, -12.5), (0, -0.25, -1), 42, (4, 3.7, 3.1)) for s_ in (1, -1)]
# in the groove along its side: pipes, brackets, boxes
at = [-10.9, -9.0, -7.0, -4.2, -1.2, 1.7, 4.6, 7.2, 9.0]
for i, (z0, z1) in enumerate(zip(at, at[1:])):
    (x0, y0, d0), (x1, y1, d1) = LINES(z0)[3], LINES(z1)[3]
    way = Vector((z1 - z0, 0, x0 - x1)).normalized()
    right += channel([(x0 - 0.62, y0 - 0.41, z0 + 0.10), (x1 - 0.62, y1 - 0.41, z1 - 0.10)], way, 40 + i)

# ---- in the open back: what feeds the gun. Coils in a row, clamps between them, leads and coolant along both walls
for q in range(6):
    z = 2.55 + 1.12 * q
    lie = Matrix.Translation((0, 1.12, z)) @ Matrix.Rotation(math.pi / 2, 4, "Y")
    middle.append(moved(lathe([(0, -0.98), (0.16, -0.98), (0.17, -0.90), (0.30, -0.90), (0.36, -0.84), (0.36, 0.84), (0.30, 0.90), (0.17, 0.90), (0.16, 0.98), (0, 0.98)], 32, (0, 0, 0), MACHINE), lie))
    middle += [moved(lathe([(0.355, x + 0.028), (0.392, x + 0.022), (0.392, x - 0.022), (0.355, x - 0.028)], 32, (0, 0, 0), "copper" if q % 2 else STEEL), lie) for x in np.linspace(-0.70, 0.70, 9)]
    middle += [moved(lathe([(0.365, x + 0.06), (0.425, x + 0.05), (0.425, x - 0.05), (0.365, x - 0.06)], 32, (0, 0, 0), DARK), lie) for x in (-0.80, 0.80)]
    middle += [box((0, 0.98, z + 0.56), (2.3, 0.30, 0.10), LOWER, 0.02), box((0, 1.14, z + 0.56), (1.7, 0.05, 0.14), STEEL, 0.01)] + [box((x, 1.18, z + 0.56), (0.05, 0.04, 0.05), DARK, 0.006) for x in (-0.7, -0.35, 0, 0.35, 0.7)]
    right += [pipe([(0.98, 1.12, z), (1.12, 1.16, z), (1.18, 1.30, z), (1.18, 1.52, z)], 0.035, "copper", 10), box((1.18, 1.56, z), (0.11, 0.10, 0.16), MACHINE, 0.015), box((1.12, 1.58, z), (0.012, 0.02, 0.06), "heat" if q % 2 else "edge")]
right += [pipe([(1.24, 1.70, 1.9), (1.24, 1.70, 5.6), (1.24, 1.55, 6.4), (1.24, 1.42, 9.8)], 0.095, STEEL, 16), pipe([(1.36, 1.36, 1.8), (1.36, 1.36, 9.9)], 0.055, DARK, 10), pipe([(1.38, 1.22, 1.8), (1.38, 1.22, 9.9)], 0.030, "copper", 10)]
right += [box((1.32, 1.62, z), (0.24, 0.34, 0.05), LOWER, 0.012) for z in (2.0, 3.1, 4.2, 5.3)] + [box((1.22, 1.12, 8.85), (0.40, 0.42, 1.5), MACHINE, 0.03), box((1.00, 1.18, 8.85), (0.02, 0.10, 1.2), STEEL), box((1.005, 1.02, 8.6), (0.015, 0.025, 0.30), "heat")]
lamps += [((0, 2.0, z), (0, -1, 0), 70, (3.4, 2.5, 1.5)) for z in (3.2, 6.8)]

# ---- engines, below the roof of the stern: a housing at each side with two mouths
EX, EY = 4.35, -0.10
house = octagons(EX, EY)
right.append(shell([(8.2, house(1.72, 0.80, 0.30)), (11.2, house(1.72, 0.80, 0.30)), (12.1, house(1.64, 0.74, 0.28)), (12.62, house(1.50, 0.64, 0.25))], LOWER, 0.35, 0.03, caps=False))
right += [tube_of(house, [(z - 0.06, w - 0.03, h - 0.03, 0.29), (z - 0.05, w + 0.05, h + 0.05, 0.31), (z + 0.05, w + 0.05, h + 0.05, 0.31), (z + 0.06, w - 0.03, h - 0.03, 0.29)]) for z, w, h in ((9.4, 1.72, 0.80), (10.6, 1.72, 0.80), (11.7, 1.68, 0.77))]
right += [box((EX, EY, 12.35), (2.8, 1.10, 0.10), LOWER, 0.02), box((EX, EY, 12.44), (0.16, 0.92, 0.16), MACHINE, 0.02)]
for dx in (-0.78, 0.78):
    mouth = octagons(EX + dx, EY)
    right.append(tube_of(mouth, [(12.38, 0.655, 0.505, 0.18), (12.78, 0.645, 0.495, 0.178), (12.94, 0.630, 0.480, 0.175), (12.96, 0.612, 0.462, 0.170), (12.92, 0.597, 0.447, 0.167), (12.45, 0.565, 0.415, 0.16), (11.75, 0.50, 0.36, 0.14), (11.2, 0.42, 0.29, 0.12)]))
    right += [box((EX + dx, EY, 11.21), (0.82, 0.56, 0.03), FIRE)] + [box((EX + dx, EY + y, 12.15), (1.10 - 0.25 * abs(y), 0.030, 0.62), STEEL, 0.008) for y in (-0.22, 0, 0.22)]
    for i in range(9):
        x = EX + dx - 0.44 + 0.11 * i
        right += [box((x, EY + s_ * 0.515, 12.70), (0.094, 0.022, 0.46), STEEL, 0.008, Matrix.Rotation(s_ * 0.055, 4, "X")) for s_ in (1, -1)]
    right += [box((EX + dx + s_ * 0.668, EY + y, 12.70), (0.022, 0.125, 0.46), STEEL, 0.008, Matrix.Rotation(-s_ * 0.055, 4, "Y")) for s_ in (1, -1) for y in (-0.28, -0.14, 0, 0.14, 0.28)]
    for x in (-0.32, 0.32):
        for s_ in (1, -1):
            right += ram((EX + dx + x, EY + s_ * 0.80, 11.5), (EX + dx + x, EY + s_ * 0.555, 12.62), 0.026)
right += [pipe([(EX + s_ * 1.76, 0.10, 8.6), (EX + s_ * 1.80, 0.08, 10.2), (EX + s_ * 1.74, 0.06, 11.6), (EX + s_ * 1.54, 0.02, 12.5)], 0.034, "copper", 10) for s_ in (1, -1)] + [pipe([(EX + s_ * 1.76, -0.22, 8.6), (EX + s_ * 1.79, -0.24, 10.6), (EX + s_ * 1.52, -0.22, 12.5)], 0.026, DARK, 8) for s_ in (1, -1)]

# ---- the wall between them, which its pilot sees all evening: a gate for cargo, what cools the gun, pipes to the engines
WALL = 10.22
middle += [box((0, -0.36, WALL + 0.03), (2.10, 1.56, 0.10), LOWER, 0.04), box((0, -0.36, WALL + 0.09), (1.86, 1.34, 0.06), SHELL, 0.03)] + [box((0, -0.36 + y, WALL + 0.125), (1.70, 0.022, 0.02), DARK) for y in (-0.42, -0.14, 0.14, 0.42)]
middle += [box((s_ * 0.55, -0.36, WALL + 0.135), (0.09, 1.20, 0.05), STEEL, 0.012) for s_ in (1, -1)] + [box((0, 0.66, WALL + 0.10), (2.3, 0.26, 0.20), MACHINE, 0.03)] + [box((x, 0.66, WALL + 0.21), (0.05, 0.20, 0.03), STEEL, 0.006) for x in np.linspace(-0.95, 0.95, 13)]
middle += [box((0, 0.47, WALL + 0.16), (0.70, 0.035, 0.03), LAMP), box((0, -1.26, WALL + 0.10), (2.1, 0.10, 0.22), STEEL, 0.02)]
lamps += [((0, 0.40, WALL + 0.45), (0, -0.75, -0.55), 72, (5.0, 4.4, 3.5))]
right += [box((1.45, 0.15, WALL + 0.10), (0.42, 0.66, 0.24), MACHINE, 0.03), box((1.45, -0.78, WALL + 0.08), (0.46, 0.80, 0.18), LOWER, 0.03), box((1.45, 0.28, WALL + 0.225), (0.26, 0.03, 0.02), "heat"), box((1.45, 0.20, WALL + 0.225), (0.26, 0.014, 0.02), DARK)] + [box((1.45, -0.78 + y, WALL + 0.18), (0.36, 0.03, 0.03), STEEL, 0.006) for y in (-0.28, -0.16, -0.04, 0.08, 0.20)]
right += [pipe([(1.75, y, WALL + 0.02), (1.85, y, WALL + 0.45), (2.25, y - 0.05, WALL + 0.72), (2.62, y - 0.08, WALL + 0.80)], r, stuff, 12) for y, r, stuff in ((0.42, 0.075, STEEL), (0.22, 0.050, "copper"), (0.06, 0.035, DARK), (-0.45, 0.060, MACHINE))]

# ---- the holes
f.cut({"hull": [notch, back, seat_hole, *two([tunnel, hole(LASERS, LW, LL, LD), hole(MISSILES, MW, ML, MD)])], "hump": [hole(LASERS, LW, LL, LD)]})
for t in (hull, spine, pod):
    right_half(t)
right += [hull, spine, pod, hump, cowl, wing_, root, *straps, *rim(LASERS, LW, LL), *rim(MISSILES, MW, ML)]

# ---------------------------------------------------------------- its paint
COLOURS = {SHELL: SAND[:2], SHADE: SOOTY[:2], LINE: RUST[:2], LOWER: ((0.058, 0.055, 0.050), 0.46), SEAM: ((0.030, 0.030, 0.030), 0.62)}
BURNT = [((3.57, -0.1, 13.0), 1.7, 0.9), ((5.13, -0.1, 13.0), 1.7, 0.9), ((4.3, 0.9, 11.8), 1.4, 0.5), ((3.25, 0.3, -9.6), 0.5, 0.35), ((3.1, -1.1, -9.5), 0.5, 0.3), ((6.35, 0.5, 8.3), 0.5, 0.35), ((0.0, -0.6, -9.2), 1.1, 0.6), ((1.9, -0.6, -11.2), 1.3, 0.5), ((10.75, -1.4, 8.65), 0.35, 0.3)]
HANDS = [((4.0, 1.5, -4.3), 1.7), ((4.15, -1.6, -4.1), 1.8), ((2.4, 1.0, -7.6), 0.8), ((4.32, 2.2, 5.1), 1.2), ((6.1, 0.9, -2.6), 0.9), ((1.5, 1.8, 5.0), 1.2)]
written = Written([("top", 4.62, 5.60, -8.10, -5.70), ("top", 6.10, 7.45, 0.35, 1.70), ("top", 5.62, 6.62, -3.62, -3.28), ("bottom", 3.55, 4.75, -2.25, -1.80), ("bottom", 3.55, 4.75, -6.55, -5.95)])
written.fenced(hull)


def drawn():
    d = skin.Plan()
    d.SCALE = 170.0
    w = lambda *a, **k: plated.lettered(d, *a, **k)
    for s_ in (1, -1):
        w("top", "words", "SHRIKE", (s_ * 5.10, -6.90), 0.36, s_ * 101)
        w("top", "words", "12", (s_ * 6.78, 1.02), 0.95, 0)
        w("top", "words", "SERVICE 2", (s_ * 6.10, -3.45), 0.085, 0)
        w("bottom", "warn", "DANGER", (s_ * 4.15, -6.25), 0.16, 0), w("bottom", "words", "MISSILE BAY", (s_ * 4.15, -2.03), 0.12, 0)
    return d


def its_paint(t):
    look = plated.Look(t)
    p, n = t.at, t.normal
    x, y, z = np.abs(p[:, 0]), p[:, 1], p[:, 2]
    knots = np.linspace(-12.4, 10.2, 160)
    row = LINES(knots)
    line = lambda k: (lambda q: np.interp(q, knots, row[:, k, 0]).astype(np.float32))
    c, sh, ch = line(1), line(2), line(3)
    is_ = {k: t.tag == k for k in ("hull", "wing", "hump", "cowl", "spine", "pod", "root")}
    inner = t.is_stuff(SHADE)                                       # the walls of the notch and of the open back
    hull_, up, down = is_["hull"] & ~inner, n[:, 1] > 0.22, n[:, 1] < -0.22
    A, Z, F = (lambda q: np.abs(q[:, 0])), (lambda q: q[:, 2]), plated.field
    first, second = x < c(z), x < sh(z)
    F(look, hull_ & up & first, lambda q: A(q) - 1.4, Z, (0, 1.4, -12.4, 10.2), 3, (0.9, 2.5), [("v", -6.2), ("v", 1.4), ("v", 6.9)])
    F(look, hull_ & up & ~first & second, lambda q: (A(q) - c(q[:, 2])) / (sh(q[:, 2]) - c(q[:, 2])) * 2.6, Z, (0, 2.6, -12.4, 10.2), 21, (0.95, 2.8), [("v", -10.7), ("v", -8.6), ("v", -0.6)])
    F(look, hull_ & up & ~second, lambda q: (A(q) - sh(q[:, 2])) / (ch(q[:, 2]) - sh(q[:, 2])) * 2.2, Z, (0, 2.2, -12.4, 10.2), 8, (0.95, 2.8), [("v", -10.7), ("v", -8.1), ("v", -5.7), ("v", -3.7), ("v", -1.6), ("v", 1.9), ("v", 4.9), ("v", 7.4)])
    F(look, hull_ & down, lambda q: A(q) / ch(q[:, 2]) * 6.0, Z, (0, 6.0, -12.4, 10.2), 5, (1.0, 3.0), [("v", -6.7), ("v", -1.7), ("v", 1.9), ("v", 6.6), ("u", 2.6)])
    F(look, hull_ & ~up & ~down, lambda q: q[:, 1] * 1.0, Z, (-1.2, 1.0, -12.4, 10.2), 9, (1.2, 4.0), things=0.0)
    F(look, is_["hull"] & inner & (z < 0), lambda q: q[:, 1], Z, (-1.4, 2.0, -12.4, -4.5), 31, (0.8, 2.2), [("v", -9.6), ("v", -7.2), ("u", -0.1)])
    F(look, is_["hull"] & inner & (z > 0) & (z < 10.1), lambda q: q[:, 1], Z, (0.9, 2.4, 1.2, 10.2), 32, (0.7, 1.9), things=0.4)
    F(look, is_["hull"] & inner & (z >= 10.1), A, lambda q: q[:, 1], (0, 6.0, -1.6, 1.8), 33, (0.7, 1.9), things=0.5)
    front, rear = (lambda q: W0[1] + (A(q) - 7.2) / 4.1 * (W1[1] - W0[1])), (lambda q: W0[2] + (A(q) - 7.2) / 4.1 * (W1[2] - W0[2]))
    along = lambda q: (q[:, 2] - front(q)) / np.maximum(rear(q) - front(q), 0.1) * 5
    for side, seed in ((up, 14), (down, 24)):
        F(look, is_["root"] & side, lambda q: A(q) - np.interp(q[:, 2], [r[0] for r in rows], [r[1][3][0] for r in rows]).astype(np.float32), lambda q: q[:, 2], (-0.6, 0.4, -0.7, 10.0), seed + 40, (0.7, 1.9), [("v", 2.2), ("v", 4.4), ("v", 6.4), ("v", 8.6)], things=0.3)
        F(look, is_["wing"] & side, along, A, (-2.2, 7.0, 7.2, 11.3), seed, (0.85, 2.4), [("u", 0.0), ("u", 5.0), ("v", 10.45)])
    F(look, is_["hump"], lambda q: A(q) + 0.8 * np.maximum(1.0 - q[:, 1], 0), Z, (2.9, 5.6, -8.6, -0.9), 17, (0.8, 2.3), [("v", -6.0), ("v", -2.6)], things=0.7)
    F(look, is_["cowl"], lambda q: A(q) + 0.8 * q[:, 1], Z, (2.4, 7.6, 0.4, 11.6), 19, (0.9, 2.5), [("v", 2.1), ("v", 6.8), ("v", 9.9)])
    F(look, is_["spine"], lambda q: A(q) + 0.9 * np.maximum(2.6 - q[:, 1], 0), Z, (0, 3.0, -3.0, 1.75), 18, (0.8, 2.2), [("v", -0.6)])
    F(look, is_["pod"], lambda q: q[:, 1], Z, (-1.1, 2.0, -8.75, -1.9), 20, (0.7, 1.9), [("v", -6.2), ("v", -3.4)], things=0.6)
    for k, name in enumerate(("plate_right", "plate_left")):
        F(look, t.is_part(name), lambda q: q[:, 1], lambda q, k=k: q[:, 2] - 60 * (k + 1), (-1.2, 0.5, 0, 2.0), 27, (0.5, 1.2), screws=0.9, things=0.0)
    coat, over = plated.Coat(len(p)), plated.over
    for s, paint in COLOURS.items():
        coat.put(t.is_stuff(s), (*paint, 0.15))
    shell_ = t.is_stuff(SHELL) | (is_["hull"] & t.is_stuff(LINE))
    coat.put(shell_, SAND)
    # A shrike has a dark mask over its eyes: here it runs over both prongs and around the seat. Its back is brown, its belly nearly black; a thin line of rust behind the mask.
    coat.put(shell_ & (is_["spine"] | is_["pod"]), UMBER), coat.put(shell_ & hull_ & up & first, UMBER)
    coat.put((shell_ & hull_) * (1 - plated.step(0.35, 0.75, n[:, 1])), SOOTY)
    q = z + 0.35 * (x - 2.7)
    prongs = shell_ & hull_ & up
    coat.put(prongs * (1 - over(q, -10.55)), SOOTY), coat.put(prongs * over(q, -10.55) * (1 - over(q, -10.42)), RUST)
    outer = prongs & ~second
    coat.put(outer * over(z - 0.3 * (x - 6), -3.75) * (1 - over(z - 0.3 * (x - 6), -1.65)), SOOTY)
    coat.put(shell_ & is_["root"], UMBER), coat.put((shell_ & is_["root"]) * down, SOOTY)
    coat.put((shell_ & is_["wing"]) * np.maximum(np.maximum(1 - over(along(p), 0.0), over(along(p), 5.0)), np.maximum(over(x, 10.45), down)), SOOTY)
    coat.put((shell_ & is_["wing"] & up) * over(x, 10.30) * (1 - over(x, 10.42)), RUST)
    coat.put((shell_ & is_["cowl"]) * np.maximum(over(z, 9.9), over(-n[:, 2], 0.45, 0.06)), SOOTY), coat.put((shell_ & is_["cowl"]) * over(z, 9.66) * (1 - over(z, 9.78)), RUST)
    coat.put((shell_ & is_["hump"]) * (1 - over(z, -8.0)), SOOTY)
    return plated.finished(look, coat.colour, coat.rough, coat.metal, np.ones(len(p), np.float32), drawn(), (0.026, 0.46), (RUST[0], (0.42, 0.040, 0.012)), BURNT, HANDS, worn=1.15)


# ---------------------------------------------------------------- what moves
takes("laser", LASER, 1.25, 0.47, -0.05, LW, LL, LD), takes("missiles", RACK, 1, 0.62, -0.02, MW, ML, MD)
GUN_LONG, SLIDES, GUN_AT = 3.2, 2.5, (0, -0.66, -5.47)
gun = big_gun(GUN_LONG, 0.19)
low, high = extent(gun, Matrix.Translation(GUN_AT))
print(f"FITS gun: from {low[2]:.2f} to {high[2]:.2f}, its port is at -9.12; out its muzzle is at {low[2] - SLIDES:.2f}, the prongs end at -12.4; {100 * (0.38 - max(abs(low[0]), high[0])):.0f} cm to each side")
assert low[2] > -9.10 and low[2] - SLIDES > -12.4 and max(abs(low[0]), high[0]) < 0.375
parts, hangs = {"gun": gun}, {}
hinge = lambda m, s_, w: m @ Matrix.Translation((s_ * w / 2, 0, 0))
arc = [(1.90 - 0.40 * math.cos(a), -0.66 + 0.40 * math.sin(a)) for a in np.linspace(-math.pi / 2, math.pi / 2, 9)]
for k, (s, name) in enumerate(((1, "right"), (-1, "left"))):
    parts[f"laser_door_{name}"], parts[f"missile_door_{name}"] = door(s, LW, LL), door(s, MW, ML, LOWER)
    hangs[f"laser_door_{name}"], hangs[f"missile_door_{name}"] = hinge(LASERS, s, LW), hinge(MISSILES, s, MW)
    face = [(s * 0.20 + a, -0.66 + b_) for a, b_ in ((0.194, 0.33), (0.194, -0.33), (-0.194, -0.33), (-0.194, 0.33))]
    parts[f"shutter_{name}"] = [block([(-9.20, face), (-9.13, face)], SHELL, 0.012, 0.006, SHADE)] + [box((s * 0.20, -0.66 + y, -9.21), (0.26, 0.035, 0.02), STEEL, 0.006) for y in (-0.18, 0, 0.18)]
    hangs[f"shutter_{name}"] = Matrix.Identity(4)
    # its hinge is the middle of the mesh, and it reaches back from there
    edge = [(0.02, -0.98), (1.90, -1.16), *arc, (1.90, 0.40), (0.02, 0.02)]
    m = len(edge)
    parts[f"plate_{name}"] = [body([(s * x_, y_, z_) for x_ in (0.0, -0.15) for z_, y_ in edge], [tuple(range(m)), tuple(range(2 * m - 1, m - 1, -1)), *[(i, (i + 1) % m, m + (i + 1) % m, m + i) for i in range(m)]], SHELL), box((s * -0.165, -0.02, 0.95), (0.03, 0.10, 1.5), LINE)]
    hangs[f"plate_{name}"] = Matrix.Translation((0, 0, 60 * (k + 1)))
size = int(os.environ.get("VKPLAY_SHEET", "4096"))
whole = [*right, *(mirrored(t) for t in right), *middle]
finish("shrike", WHAT, whole, parts, [(LASERS, LW, LL), (MISSILES, MW, ML)], ((SHELL, SHADE, LINE, LOWER, SEAM), COLOURS, its_paint, hangs), size, twins=(right, middle, written.alone), glass=[glass], lamps=lamps, inside=seated,
       solid=[whole_hull, *two([wing_, root, cowl, hump])])
