"""The fast hunter, 32 m: broad shoulders ahead, wings half folded as those of a falcon that dives, pale with dark ends to its feathers. Two guns come out of its breast, where the bird has its claws.
  blender --background --factory-startup --python tools/space/gyrfalcon.py -- assets/models/space
writes gyrfalcon.gltf and .bin: `gyrfalcon`, `gyrfalcon_fire` in its engines, `gyrfalcon_glass`, and what moves: doors, a laser (arm_beam), and the jacks that carry the weapons out of their holes (jack.py), for the Shrike as well. Where all that is stands once more in src/scenes/space/mounts.cpp; its lamps: assets/game/hulls/lamps.txt.
Philipp, 2026-12-31: "the Gyrfalcon should be something entirely separate that fits its name better", "That shape actually looks like the role you described", and of its first two skins, raised plates and then armour on them:
"extremely crude", "too cartoonish and not real enough [...] go all out". So its hull is one skin that flows (flowing.py), engraved and painted by plated.py, and what sits in it is sunk into it.
Metres, nose along -z. Engines at (+-2.02, -0.10, 16.1)."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hull_kit import *
from detail import Skin, antenna, channel, grip, lens, plane_of, radiator, ram, screws, shrunk
from fittings import *
from joints import collar, lofted
from shapes import copy
import cabin
import plated
import skin

begin()
SOFT[0] = True
WHAT = stuffs((0.30, 0.31, 0.32), (0.040, 0.043, 0.048), (0.075, 0.078, 0.083), **{SEAM: ("seam", (0.05, 0.05, 0.052), 0, 1.0, "lacquer", 5.0, None), "copper": ("copper", (0.42, 0.20, 0.10), 1, 0.42, None, 1, None), **cabin.STUFFS})
WHAT[LAMP] = ("lamp", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (1.0, 0.95, 0.88, 60.0))
WHAT[MACHINE] = ("machinery", (0.115, 0.112, 0.108), 0.7, 0.9, "sheet", 1.6, None)
WHAT["bay"] = ("bay", (0.040, 0.042, 0.045), 0, 0.8, "sheet", 2.0, None)
right, middle, wells, lamps = [], [], [], []


# ---- the hull: a head, broad shoulders ahead, and from there it only gets narrower
rows = []
for z, c, sh, ch, lo, bottom, d in ((-15.0, (0.42, -0.42), (0.70, -0.55), (0.92, -0.74), 0.7, -1.05, (0.9, 0.7, 0.3)), (-11.8, (0.80, 0.42), (1.55, 0.10), (2.05, -0.45), 1.5, -1.25, (0, 0, 0)), (-7.4, (1.15, 1.45), (2.55, 0.82), (3.4, -0.32), 2.5, -1.60, (0, 0, 0)),
                                    (-2.6, (1.45, 2.02), (3.85, 1.25), (6.2, -0.10), 4.2, -1.85, (0, 0, 0)), (4.0, (1.45, 2.00), (3.9, 1.22), (6.0, -0.20), 4.2, -1.80, (0, 0, 0)), (10.0, (1.25, 1.55), (3.1, 0.95), (4.3, -0.18), 3.1, -1.30, (0, 0, 0)), (13.2, (1.0, 1.05), (2.3, 0.62), (3.2, -0.14), 2.3, -0.92, (0, 0, 0))):
    x, y = ch
    g = min(1.0, x / 3.0) * (0.85 if z > 13 else 1)
    rows.append((z, [(0, c[1], d[0]), (*c, d[0]), (*sh, d[1]), (x, y, d[2]), (x - 0.04, y - 0.22 * g, d[2]), (x - 0.50 * g, y - 0.25 * g, d[2]), (x - 0.50 * g, y - 0.60 * g, d[2]), (x - 0.18 * g, y - 0.64 * g, d[2]), (x - 0.28 * g, y - 0.80 * g, d[2]), (lo, bottom, d[2]), (0, bottom, d[2])]))
many, LINES = rows_through(rows, 0.45)
b = cage(many)
painted_faces(b, lambda k, m, n: DARK if k in (4, 5, 6, -2) else SHELL)
strip = b.faces.layers.int["strip"]
def between(*pairs):
    pairs = {frozenset(p) for p in pairs}
    return lambda e: len(e.link_faces) == 2 and frozenset(f[strip] for f in e.link_faces) in pairs
rounded_creases(b, 0.085, 3, 4, between((0, 1), (1, 2)))
rounded_creases(b, 0.085, 3, 4, between((8, 9), (7, 8)))
rounded_creases(b, 0.035, 3, 3, between((2, 3)))
rounded_creases(b, 0.022, 3, 2, between((3, 4), (6, 7), (-1, 0), (-1, 1), (-1, 2), (-1, 3), (-1, 7), (-1, 8), (-1, 9)))
hull = tagged(thing(b), "hull")
solid = copy(hull)

LW, LL, LD, MW, ML, MD, GW, GL, GD = 1.0, 2.75, 0.92, 1.15, 3.2, 1.14, 0.92, 4.15, 0.90
def top_at(x, z):
    """The place on the shoulder there, and which way it looks."""
    def h(x, z):
        t = (z + 2.6) / 6.6
        a, e = (3.85 + 0.05 * t, 1.25 - 0.03 * t), (1.45, 2.02 - 0.02 * t)
        return e[1] + (x - e[0]) / (a[0] - e[0]) * (a[1] - e[1])
    n = Vector((h(x - 0.05, z) - h(x + 0.05, z), 0.1, h(x, z - 0.05) - h(x, z + 0.05))).normalized()
    return Vector((x, h(x, z), z)) + n * 0.024, n
LASERS = frame_at(*top_at(2.75, 0.55))
GUNS = frame_at((3.05, -1.86, -1.6), (0, -1, 0), (-1, 0, 0))
MISSILES = frame_at((0, -1.84, 2.4), (0, -1, 0), (-1, 0, 0))
flip = Matrix.Diagonal((-1, 1, 1, 1))
bays = [hole(LASERS, LW, LL, LD), hole(GUNS, GW, GL, GD)]
tunnel = loft([[(2.02 + x, y, z) for x, y in chamfered(1.12, 0.72, 0.28, 0, -0.10)] for z in (11.6, 15)], "bay")

# ---- the wings of a falcon that dives: out from the shoulder, a bend, and then far back to a point
R0, R1, R2 = (-2.75, -1.2, 7.9, 9.9), (0.55, 1.7, 9.0, 10.6), (13.6, 13.85, 15.4, 15.9)
# It begins deep in the hull, which gets narrower to both ends: a chord that lay along its side had a corner hanging free behind it.
IN = 3.9
into = lambda a, e: a + (e - a) * (IN - 5.7) / 4.2
inner, outer = tagged(wing((IN, into(-0.08, 0.92), tuple(into(a, e) for a, e in zip(R0, R1))), (9.9, 0.92, R1), into(0.42, 0.27), 0.27, crease=0.045), "wing"), tagged(wing((9.9, 0.92, R1), (13.1, -0.55, R2), 0.27, 0.05, crease=0.030), "tip")
# ---- what holds them: a collar around each root, from the hull over the spar onto the wing, and below it back again
CHINE = lambda z: float(np.interp(z, [r[0] for r in rows], [r[1][3][0] for r in rows]))
LEAD = lambda z: 5.7 + (z - R0[0]) * 4.2 / (R1[0] - R0[0])               # where the front edge of the wing is there
root, straps = collar(Skin([solid]), Skin([inner]), CHINE, LEAD, (-4.3, -3.0, -1.6), (8.8, 11.2), (0.15, 2.95, 5.75), (-3.6, -2.3, 0.2, 1.4, 3.2, 5.4, 7.4, 9.7, 10.4))
# ---- where the wing bends: a hinge along all of it, thicker than both of them
thick = lambda z: float(np.interp(z, R1, [0.075, 0.27, 0.27, 0.075]))
def knuckle(z):
    t = thick(z)
    far = 9.9 + min(0.17, max(0.015, (z - R1[0]) * 3.2 / (R2[0] - R1[0]) - 0.015))           # ahead, the outer wing falls back: the hinge ends where that does
    mid = 9.9 + 0.55 * (far - 9.9)
    return [(9.72, 0.872 + t), (9.80, 0.938 + t), (mid, 0.945 + t - 0.46 * (mid - 9.9)), (far, 0.926 + t - 0.46 * (far - 9.9)), (far, 0.914 - t - 0.46 * (far - 9.9)), (mid, 0.885 - t - 0.3 * (mid - 9.9)), (9.80, 0.865 - t), (9.72, 0.872 - t)]
bend = lofted([(z, knuckle(z)) for z in (R1[0] - 0.02, 0.85, 1.15, 1.45, R1[1], 4.0, 6.5, R1[2], R1[3] + 0.04)], "knee", 0.018, SHADE)
for z in np.arange(1.9, 9.0, 0.88):                                     # its pins
    for y, way in ((0.938 + thick(z), 1), (0.872 - thick(z), -1)):
        m = Matrix.Translation((9.87, y, float(z))) @ Vector((0, way, 0)).to_track_quat("Z", "Y").to_matrix().to_4x4()
        straps.append(moved(lathe([(0, 0.012), (0.036, 0.012), (0.046, 0.004), (0.046, -0.01), (0, -0.01)][::-1], 16, (0, 0, 0), STEEL), m))
# ---- a tail: one flat fan between and over the engines, with a notch
T0, T1, T2 = (9.0, 10.2, 15.6, 16.4), (9.4, 10.6, 16.6, 17.4), (12.4, 13.0, 17.1, 17.7)
fan0, fan1 = tagged(wing((0.0, 1.16, T0), (1.35, 1.08, T1), 0.12, 0.10, crease=0.016), "tail"), tagged(wing((1.35, 1.08, T1), (3.3, 0.80, T2), 0.10, 0.045, crease=0.016), "tail")

# ---- where he sits: high in the head, below a brow, behind glass
CANOPY = [(-12.0, [(0, 0.33), (0.26, 0.32), (0.52, 0.16), (0.62, -0.10)]), (-10.3, [(0, 1.56), (0.44, 1.52), (0.92, 1.00), (0.99, 0.5)]), (-8.2, [(0, 2.40), (0.52, 2.35), (1.05, 1.64), (1.11, 1.0)]), (-6.4, [(0, 2.50), (0.56, 2.48), (1.06, 1.98), (1.14, 1.3)])]
more, SKY = rows_through(CANOPY, 0.22)
g = cage(more, (False, False))
painted_faces(g, GLASS)
glass = thing(g)
def bar(points, r=0.034, stuff=STEEL, sides=10):
    return pipe([tuple(p) for p in points], r, stuff, sides)
def pane_line(k, z0, z1, n=14):
    return [Vector((*SKY(z)[k][:2], z)) for z in np.linspace(z0, z1, n)]
def pane_ring(z, half=True):
    p = SKY(z)
    return [Vector((0, p[0][1], z)), Vector((*p[1][:2], z)), Vector((*p[2][:2], z)), Vector((*p[3][:2], z))]
right += [bar(pane_line(1, -7.98, -6.45), 0.026), bar(pane_line(3, -11.95, -6.45), 0.05, SHADE)]
right.append(bar(pane_ring(-7.98), 0.030))            # ahead of his head there is no bar at all: one bubble of glass
right.append(bar(pane_ring(-6.98), 0.055, SHADE))
tub = [(-11.45, 0.42), (-10.3, 0.80), (-9.0, 0.95), (-7.6, 1.00), (-6.55, 1.00)]
wide_at = [(x, z) for z, x in tub] + [(-x, z) for z, x in reversed(tub)]
b = loft([[(x, y, z) for x, z in wide_at] for y in (-0.42, 3.2)], "bay")
seat_hole = b
EYES = Vector((0, 1.92, -8.30))                 # over the edge of the hull beside him; the same in cockpit_gyrfalcon.py and cockpit.cpp
seated = cabin.cabin(EYES - Vector((0, 0.735, -0.115)), 0.66, 0.82, 0.78)
# the wall behind him as wide as the glass, and before his desk a deck that runs out into the nose
section = lambda z, by: [(x * by, y - 0.03) for x, y, _ in SKY(z)]
wall = section(-7.05, 0.97)
seated.append(loft([[(x, y, z) for x, y in [(0.95, -0.42), *reversed(wall[1:]), *[(-x, y) for x, y in wall[1:]], (-0.95, -0.42)]] for z in (-7.08, -6.98)], "bay"))
seated += [box((0, 1.10, -7.13), (0.74, 1.52, 0.06), LOWER, 0.03), box((0, 1.10, -7.17), (0.62, 1.38, 0.03), MACHINE, 0.05), box((0.24, 1.05, -7.20), (0.03, 0.26, 0.04), STEEL, 0.008)]        # a door, to the rest of the ship
seated += [box((s_ * 0.68, y, -7.20), (0.36, h, 0.18), MACHINE if i % 2 else LOWER, 0.015) for s_ in (1, -1) for i, (y, h) in enumerate(((0.45, 0.42), (0.92, 0.34), (1.30, 0.26)))]
seated += [box((s_ * 0.68, 1.02, -7.30), (0.20, 0.012, 0.012), "edge") for s_ in (1, -1)] + [box((0, 2.02, -7.16), (0.40, 0.025, 0.03), LAMP)]
seated.append(box((0, 2.50, -6.98), (0.70, 0.16, 0.08), LOWER, 0.02))
deck = lambda z: np.interp(z, [-11.45, -10.3, -9.4], [0.36, 0.74, 0.90])
seated.append(loft([[(x * deck(z), y + h, z) for x, y in ((1, 0.0), (0.55, 0.10), (-0.55, 0.10), (-1, 0.0), (-1, -0.10), (1, -0.10))] for z, h in ((-11.42, 0.12), (-10.3, 0.70), (-9.42, 1.22))], DARK))
seated += [box((x, 0.825 + 0.55 * (z + 10.3) , z), (0.07, 0.012, 0.34), LOWER, 0.004, Matrix.Rotation(-0.50, 4, "X")) for x in (-0.24, -0.12, 0, 0.12, 0.24) for z in (-10.55, -10.1)]
seated += [box((s_ * 0.93, 0.50, -8.3), (0.012, 0.018, 1.9), "edge") for s_ in (1, -1)]

rows = [(-6.95, [(0, 2.56), (0.64, 2.54), (1.18, 2.05), (1.28, 1.3)]), (-4.6, [(0, 2.68), (0.70, 2.64), (1.32, 2.16), (1.60, 1.5)]), (0.6, [(0, 2.62), (0.64, 2.58), (1.20, 2.25), (1.62, 1.75)]), (6.4, [(0, 2.25), (0.46, 2.22), (0.92, 2.03), (1.30, 1.5)]), (9.6, [(0, 1.72), (0.30, 1.70), (0.55, 1.55), (0.62, 1.2)])]
c = cage(rows_through(rows, 0.5)[0])
painted_faces(c, lambda k, m, n: SHADE if k == -1 else SHELL)
rounded_creases(c, 0.06, 8, 4)
spine = tagged(thing(c), "spine")
# a ridge beside the glass, as over the eyes of a falcon: whoever sits there sees that much of his own ship wherever he looks, and over it the wings
right.append(tagged(shell([(-10.4, [(0.95, 0.88), (1.08, 0.84), (1.12, 0.60), (0.94, 0.60)]), (-9.2, [(1.03, 1.34), (1.22, 1.27), (1.28, 0.86), (1.01, 0.90)]), (-8.2, [(1.085, 1.60), (1.34, 1.49), (1.40, 1.00), (1.05, 1.06)]), (-7.2, [(1.11, 1.73), (1.43, 1.58), (1.49, 1.14), (1.06, 1.28)]), (-6.4, [(1.13, 1.87), (1.47, 1.71), (1.53, 1.38), (1.07, 1.52)]), (-4.6, [(1.22, 2.08), (1.57, 1.90), (1.63, 1.60), (1.18, 1.78)])], SHELL, 0.3, 0.030), "brow"))
# ---- engines, below the roof of the stern: long and slim, two mouths each
EX, EY = 2.02, -0.10
octagon = lambda w, h, c: chamfered(w, h, c, EX, EY)
right.append(shell([(10.6, octagon(1.02, 0.62, 0.24)), (13.6, octagon(1.02, 0.62, 0.24)), (14.6, octagon(0.97, 0.575, 0.22)), (15.55, octagon(0.80, 0.445, 0.18))], LOWER, 0.35, 0.028, caps=False))
right += [tube_of(octagon, [(15.50, 0.77, 0.415, 0.16), (15.95, 0.735, 0.385, 0.155), (16.10, 0.715, 0.365, 0.15), (16.12, 0.700, 0.350, 0.148), (16.08, 0.685, 0.335, 0.145), (15.60, 0.655, 0.305, 0.14), (14.9, 0.60, 0.26, 0.13), (14.35, 0.52, 0.21, 0.12)]), box((EX, EY, 14.36), (1.02, 0.40, 0.03), FIRE)]
right += [box((EX + dx, EY, 15.25), (0.030, 0.60 - 0.10 * abs(dx), 0.62), STEEL, 0.008) for dx in (-0.36, -0.12, 0.12, 0.36)]
# petals around the mouth, each with a ram
for i in range(9):
    x = EX - 0.52 + 0.13 * i
    for s_ in (1, -1):
        right.append(box((x, EY + s_ * 0.405, 15.86), (0.112, 0.022, 0.46), STEEL, 0.008, Matrix.Rotation(s_ * 0.075, 4, "X")))
for s_ in (1, -1):
    for y in (-0.16, 0.0, 0.16):
        right.append(box((EX + s_ * 0.765, EY + y, 15.86), (0.022, 0.135, 0.46), STEEL, 0.008, Matrix.Rotation(-s_ * 0.075, 4, "Y")))
    for x in (-0.42, 0, 0.42):
        right += ram((EX + x, EY + s_ * 0.555, 14.75), (EX + x, EY + s_ * 0.43, 15.72), 0.022)
# cowls over them, from a mouth behind the shoulder to the stern
cowl = tagged(shell([(2.9, [(3.10, 1.68), (3.22, 1.58), (3.28, 1.2), (3.2, 1.0), (1.75, 1.0), (1.66, 1.3), (1.70, 2.08), (1.85, 2.14)]), (4.3, [(3.18, 1.90), (3.36, 1.74), (3.42, 1.2), (3.3, 1.0), (1.7, 1.0), (1.55, 1.4), (1.60, 2.26), (1.78, 2.36)]),
             (8.6, [(3.0, 1.70), (3.18, 1.55), (3.24, 1.0), (3.1, 0.8), (1.6, 0.8), (1.45, 1.2), (1.50, 2.02), (1.68, 2.12)]), (13.6, [(2.70, 1.04), (2.85, 0.94), (2.90, 0.7), (2.8, 0.5), (1.4, 0.5), (1.30, 0.7), (1.32, 1.10), (1.45, 1.18)])], SHELL, 0.45, 0.055), "cowl")

# ---------------------------------------------------------------- what sits in the skin
on_hull, on_wing_, on_tip, on_fan, on_cowl, on_spine = Skin([hull]), Skin([inner]), Skin([outer]), Skin([fan0, fan1]), Skin([cowl]), Skin([spine])
holes = {"hull": bays, "wing": [], "tip": [], "cowl": [], "spine": []}
def sink(where, made):
    laid({"hull": on_hull, "wing": on_wing_, "tip": on_tip, "cowl": on_cowl, "spine": on_spine}[where], where, made)
    holes[where] += made[0]
    right.extend(made[1])


def fins(where, corners, below=False, high=0.07, **how):
    """A radiator that ends level with the skin, over these places (x, z)."""
    s = {"wing": on_wing_, "tip": on_tip, "hull": on_hull, "cowl": on_cowl}[where]
    p = [(s.up if below else s.down)(x, z).translation.copy() for x, z in corners]
    n = (p[1] - p[0]).cross(p[2] - p[0]).normalized()
    n = n if (n.y > 0) != below else -n
    m, flat_ = plane_of(p, n, 0.0)
    from detail import clipped, round_
    q = clipped(round_(flat_), 0.10)
    holes[where].append(well(m, q, high + 0.004))
    noted(where, holes[where][-1:])
    right.extend(radiator(p, n, margin=0.0, step=0.062, high=high, lift=-high + 0.002, bars=how.pop("bars", 3), frame=STEEL, fin=MACHINE, **how))


fore, aft = (lambda x: 0.2 + (x - 5.7) * 0.4286), (lambda x: 5.6 + (x - 5.7) * 0.3333)
fins("wing", [(6.55, fore(6.55)), (7.60, fore(7.60)), (7.60, aft(7.60)), (6.55, aft(6.55))], bars=5)
fins("wing", [(7.85, fore(7.85)), (8.90, fore(8.90)), (8.90, aft(8.90)), (7.85, aft(7.85))], bars=5)
sink("hull", louvres(on_hull.down(4.55, -3.20), 1.35, 1.00, 0.115, 0.17, 0.6, slant=0.35))
sink("hull", slots(on_hull.down(4.28, 4.45), 3, 0.13, 1.7, 0.36, 0.13, 0.16))
sink("hull", jets(on_hull.down(1.36, -11.35), 0.62)), sink("hull", jets(on_hull.up(1.27, -11.3), 0.62)), sink("hull", jets(on_hull.down(3.35, 11.1), 0.62)), sink("hull", jets(on_hull.up(2.7, 9.6), 0.72))
sink("tip", jets(on_tip.down(11.75, 10.9), 0.42))
sink("hull", louvres(on_hull.up(2.15, -5.6), 1.2, 1.5, 0.115, 0.17, 0.6)), sink("hull", louvres(on_hull.up(1.1, 6.4), 1.1, 1.8, 0.115, 0.15, 0.6))
sink("cowl", louvres(on_cowl.down(2.45, 5.9), 0.92, 1.6, 0.105, 0.14, 0.6)), sink("cowl", slots(on_cowl.down(2.28, 10.3), 3, 0.10, 1.1, 0.24, 0.10, 0.0))


sink("hull", workings(on_hull.down(4.95, 0.35), 0.92, 1.0, 0.34, 4)), sink("hull", workings(on_hull.up(4.6, 3.6), 0.8, 1.2, 0.30, 6))
# lamps that lie on the skin and light it
for s, x, z, below, strong in ((on_hull, 1.26, -10.55, False, 0.9), (on_hull, 1.95, -6.9, False, 1.0), (on_hull, 5.15, -2.35, False, 1.2), (on_hull, 2.15, -3.6, False, 1.0), (on_hull, 5.15, 2.55, False, 1.0), (on_hull, 3.75, 7.3, False, 1.0), (on_wing_, 9.15, 2.0, False, 1.2), (on_tip, 11.0, 7.0, False, 0.8), (on_cowl, 2.45, 4.45, False, 0.9),
                               (on_fan, 0.75, 11.4, False, 0.9), (on_fan, 2.3, 13.1, False, 0.9), (on_hull, 2.0, -9.0, True, 1.0), (on_hull, 1.6, -2.0, True, 1.2), (on_hull, 3.2, 5.6, True, 1.2), (on_wing_, 7.4, 1.4, True, 1.0)):
    m = s.up(x, z) if below else s.down(x, z)
    right += small_lamp(m)
    at, way = lamp_of(m)
    lamps += [(tuple(at), tuple(way), 62, tuple(strong * 8.0 * c for c in (1.0, 0.96, 0.90))), ((-at[0], at[1], at[2]), (-way[0], way[1], way[2]), 62, tuple(strong * 8.0 * c for c in (1.0, 0.96, 0.90)))]
lamps += [((0, 2.24, -7.45), (0, 0, 0), 0, (3.4, 3.1, 2.7)), ((0, 1.80, -9.22), (0, 0, 0), 0, (0.25, 0.9, 1.15))]
# small things
right += [t for z in (-7.35, -6.5) for t in grip(on_hull.down(2.45, z), 0.30, 0.06)]
right += lens(on_hull.down(0.85, -13.1), 0.10) + lens(on_hull.down(1.12, -12.72), 0.07)
middle += antenna(on_spine.down(0, 4.6), 0.75) + antenna(on_spine.down(0, 7.6), 0.50) + antenna(on_hull.up(0, -4.4), 0.45) + lens(on_hull.up(0, -12.6), 0.20)
# lamps at its bow, and at the ends of its wings
right += [box((0.60, -0.80, -14.72), (0.34, 0.07, 0.2), LAMP, 0.02), box((0.60, -0.735, -14.70), (0.42, 0.035, 0.32), STEEL, 0.012), box((0.60, -0.865, -14.70), (0.42, 0.035, 0.32), STEEL, 0.012)]
right += [box((13.12, -0.55, 14.8), (0.04, 0.06, 0.5), RED, 0.015)]
lamps += [((s_ * 0.60, -0.80, -15.10), (0, -0.25, -1), 45, (5, 4.8, 4.5)) for s_ in (1, -1)]
# in the groove along its side: pipes, brackets, boxes
sides = [(z, x, y) for z, x, y in ((-11.8, 2.05, -0.45), (-9.6, *LINES(-9.6)[3][:2]), (-7.4, 3.4, -0.32), (-5.0, *LINES(-5.0)[3][:2]), (-2.6, 6.2, -0.10), (4.0, 6.0, -0.20), (7.0, *LINES(7.0)[3][:2]), (10.0, 4.3, -0.18), (13.0, 3.25, -0.142))]
for i, ((z0, x0, y0), (z1, x1, y1)) in enumerate(zip(sides, sides[1:])):
    g0, g1 = min(1, x0 / 3), min(1, x1 / 3)
    way = Vector((z1 - z0, 0, x0 - x1)).normalized()
    right += channel([(x0 - 0.50 * g0, y0 - 0.425 * g0, z0 + 0.10), (x1 - 0.50 * g1, y1 - 0.425 * g1, z1 - 0.10)], way, 20 + i)
# the joint in the wing, where it is laid back
right.append(tagged(shell([(z, [(9.9 + a * w, y + b_ * h) for a, b_ in ((-1, 0.10), (-0.55, 1), (0.55, 0.9), (1, -0.15), (1, -0.9), (0.5, -2.0), (-0.5, -2.0), (-1, -0.7))]) for z, w, h, y in ((1.2, 0.04, 0.03, 0.90), (2.7, 0.20, 0.17, 1.06), (6.7, 0.22, 0.17, 1.06), (9.4, 0.06, 0.04, 0.93))], SHADE, 0.35, 0.030), "joint"))
# the wall between the engines, which its pilot sees
WALL = 13.2
right += [box((0.38, -0.05, WALL + 0.05), (0.60, 0.62, 0.10), LOWER, 0.03), box((0.38, 0.62, WALL + 0.10), (0.66, 0.30, 0.20), MACHINE, 0.03), box((0.36, -0.60, WALL + 0.06), (0.60, 0.22, 0.14), DARK, 0.02)]
right += [box((0.38, y, WALL + 0.12), (0.50, 0.035, 0.05), STEEL, 0.006) for y in (-0.26, -0.14, -0.02, 0.10, 0.22)]
right += [pipe([(0.12, 0.45, WALL + 0.05), (0.12, 0.45, WALL + 0.32), (0.12, -0.5, WALL + 0.32), (0.12, -0.75, WALL + 0.05)], 0.045, STEEL, 10), pipe([(0.62, 0.70, WALL), (0.62, 0.70, WALL + 0.55), (0.95, 0.35, WALL + 1.1)], 0.055, "copper", 10), pipe([(0.70, -0.45, WALL), (0.75, -0.45, WALL + 0.6), (1.00, -0.30, WALL + 1.2)], 0.05, STEEL, 10)]
for s_ in (1, -1):
    right += [pipe([(EX + s_ * 1.05, 0.05, 11.7), (EX + s_ * 1.09, 0.02, 13.0), (EX + s_ * 1.03, 0.0, 14.5), (EX + s_ * 0.86, -0.02, 15.5)], 0.030, "copper", 8), pipe([(EX + s_ * 1.05, -0.22, 11.7), (EX + s_ * 1.08, -0.24, 13.4), (EX + s_ * 0.88, -0.22, 15.4)], 0.024, DARK, 8)]

# ---- the holes
two = lambda made: [t for a in made for t in (a, mirrored(a))]
cut(hull, two(holes["hull"]) + [hole(MISSILES, MW, ML, MD), seat_hole] + two([tunnel]))
for t, k in ((inner, "wing"), (outer, "tip"), (cowl, "cowl")):
    if holes[k]:
        cut(t, holes[k])
for t in (hull, spine):
    right_half(t)
right += [hull, spine, inner, root, bend, *straps, outer, fan0, fan1, cowl, *rim(LASERS, LW, LL), *rim(GUNS, GW, GL)]
middle += rim(MISSILES, MW, ML)
# ---- in the bays: rams of the doors, a loom, a rail
for q, w, l, d in ((LASERS, LW, LL, LD), (GUNS, GW, GL, GD)):
    inside = []
    for s_ in (1, -1):
        inside += ram((s_ * (w / 2 - 0.06), -0.55, l / 2 - 0.16), (s_ * (w / 2 - 0.05), -0.10, l / 2 - 0.10), 0.03) + ram((s_ * (w / 2 - 0.06), -0.55, -l / 2 + 0.16), (s_ * (w / 2 - 0.05), -0.10, -l / 2 + 0.10), 0.03)
        inside += [pipe([(s_ * (w / 2 - 0.04), -0.66, -l / 2 + 0.05), (s_ * (w / 2 - 0.04), -0.66, l / 2 - 0.05)], 0.022, "copper", 8), pipe([(s_ * (w / 2 - 0.04), -0.74, -l / 2 + 0.05), (s_ * (w / 2 - 0.04), -0.74, l / 2 - 0.05)], 0.028, DARK, 8)]
    right += [moved(t, q) for t in inside]

# ---------------------------------------------------------------- its paint
PALE, GREY, COAL, OCHRE = ((0.330, 0.338, 0.345), 0.33, 0.45), ((0.150, 0.156, 0.163), 0.36, 0.45), ((0.036, 0.039, 0.044), 0.42, 0.25), ((0.46, 0.235, 0.012), 0.36, 0.0)
COLOURS = {SHELL: PALE[:2], SHADE: COAL[:2], LINE: OCHRE[:2], LOWER: ((0.060, 0.063, 0.068), 0.44), SEAM: ((0.030, 0.031, 0.033), 0.62)}
BURNT = [((2.02, -0.1, 16.2), 2.0, 0.9), ((2.6, 0.9, 14.2), 1.3, 0.45), ((1.52, 0.3, -11.2), 0.45, 0.35), ((1.4, -1.2, -11.1), 0.45, 0.3), ((3.35, 0.4, 11.3), 0.5, 0.35), ((3.05, -2.0, -4.4), 0.7, 0.5), ((11.75, 0, 11.0), 0.35, 0.3)]
HANDS = [((2.75, 1.7, 0.55), 1.6), ((3.05, -1.9, -1.6), 1.7), ((2.45, 1.0, -6.9), 0.7), ((2.45, 2.2, 5.9), 1.0), ((0, -1.8, 2.4), 1.4), ((4.95, 0.7, 0.35), 0.9)]
written = Written([("top", 1.40, 3.35, -10.75, -8.85), ("top", 3.20, 4.15, 7.95, 8.95), ("top", 2.2, 3.3, -1.32, -0.95), ("top", 4.55, 5.35, -0.55, -0.28), ("bottom", 2.45, 3.65, 0.55, 1.1), ("bottom", 2.45, 3.65, -4.4, -3.75)])
written.fenced(hull)


def drawn():
    d = skin.Plan()
    d.SCALE = 170.0
    w = lambda *a, **k: plated.lettered(d, *a, **k)
    for s_ in (1, -1):
        w("top", "words", "GYRFALCON", (s_ * 2.36, -9.66), 0.24, s_ * 113)
        w("top", "words", "07", (s_ * 3.68, 8.45), 0.74, 0)
        w("top", "warn", "DANGER", (s_ * 2.75, -1.12), 0.15, 180)
        w("top", "words", "SERVICE 4", (s_ * 4.95, -0.42), 0.085, 0)
        w("bottom", "words", "GUN BAY", (s_ * 3.05, 0.83), 0.15, 0), w("bottom", "warn", "DANGER", (s_ * 3.05, -4.05), 0.16, 0)
        # a thin line along the hind edge of its wing
        for v in ("top", "bottom"):
            d.line(v, "line", [(s_ * 6.35, 7.62), (s_ * 9.62, 8.52)], 0.045)
            d.line(v, "line", [(s_ * 10.2, 9.35), (s_ * 12.35, 13.55)], 0.040)
    return d


def pilots_paint(t):
    look = plated.Look(t)
    p, n = t.at, t.normal
    x, y, z = np.abs(p[:, 0]), p[:, 1], p[:, 2]
    knots = np.linspace(-15.0, 13.2, 160)
    row = LINES(knots)
    def line(k, axis=0):
        return lambda q: np.interp(q, knots, row[:, k, axis]).astype(np.float32)
    c, sh, ch, lo = line(1), line(2), line(3), line(9)
    hull_ = t.tag == "hull"
    up, down = n[:, 1] > 0.22, n[:, 1] < -0.22
    A = lambda q: np.abs(q[:, 0])
    Z = lambda q: q[:, 2]
    first, second = x < c(z), x < sh(z)
    F = plated.field
    F(look, hull_ & up & first, lambda q: A(q) / c(q[:, 2]) * 1.3, Z, (0, 1.3, -15, 13.2), 3, (0.9, 2.6), [("v", 7.0), ("v", 10.4), ("v", -12.7)])
    F(look, hull_ & up & ~first & second, lambda q: (A(q) - c(q[:, 2])) / (sh(q[:, 2]) - c(q[:, 2])) * 2.2, Z, (0, 2.2, -15, 13.2), 21, (0.95, 2.8), [("v", -10.75), ("v", -8.85), ("v", -5.2), ("v", -1.45), ("v", 2.5), ("v", 6.6), ("v", 11.6)])
    F(look, hull_ & up & ~second, lambda q: (A(q) - sh(q[:, 2])) / (ch(q[:, 2]) - sh(q[:, 2])) * 2.2, Z, (0, 2.2, -15, 13.2), 8, (0.95, 2.8), [("v", -10.75), ("v", -8.85), ("v", -4.7), ("v", -1.9), ("v", 2.9), ("v", 6.6), ("v", 11.6)])
    F(look, hull_ & down, lambda q: A(q) / ch(q[:, 2]) * 4.5, Z, (0, 4.5, -15, 13.2), 5, (1.0, 3.0), [("v", -9.0), ("v", -4.6), ("v", 1.6), ("v", 7.4), ("u", 2.9)])
    F(look, hull_ & ~up & ~down, lambda q: q[:, 1], Z, (-1.2, 1.0, -15, 13.2), 9, (1.2, 4.0), things=0.0)
    chord = lambda a, e, x0, x1: (lambda q, i: a[i] + (A(q) - x0) / (x1 - x0) * (e[i] - a[i]))
    for tag, a, e, x0, x1, seed, size in (("wing", R0, R1, 5.7, 9.9, 14, (0.9, 2.6)), ("tip", R1, R2, 9.9, 13.1, 15, (0.8, 2.2))):
        g = chord(a, e, x0, x1)
        u = lambda q, g=g: (q[:, 2] - g(q, 1)) / np.maximum(g(q, 2) - g(q, 1), 0.1) * 5
        F(look, (t.tag == tag) & up, u, A, (-1.5, 6.5, x0, x1), seed, size, [("u", 0.0), ("u", 5.0), ("u", 4.0)]), F(look, (t.tag == tag) & down, u, A, (-1.5, 6.5, x0, x1), seed + 10, size, [("u", 0.0), ("u", 5.0)])
    F(look, t.tag == "tail", A, lambda q: q[:, 2] - 0.55 * np.maximum(A(q) - 0.4, 0), (0, 3.3, 9, 17.7), 17, (0.7, 1.9), [("u", 1.35), ("v", 12.4), ("v", 14.9)], calm=0.25)
    F(look, t.tag == "spine", lambda q: A(q) + 0.9 * np.maximum(2.6 - q[:, 1], 0), Z, (0, 2.4, -6.95, 9.6), 18, (0.8, 2.4), [("v", -4.6), ("v", -0.6), ("v", 3.4)])
    F(look, t.tag == "cowl", lambda q: A(q) + q[:, 1] * 0.8, Z, (0.5, 5.6, 2.9, 13.6), 19, (0.8, 2.2), [("v", 4.6), ("v", 7.3), ("v", 11.6)])
    along = np.array([r[0] for r in rows]), np.array([r[1][3][0] for r in rows])
    beside = lambda q: A(q) - np.interp(q[:, 2], *along).astype(np.float32)            # how far from the edge of the hull
    for w, seed in ((up, 31), (down, 32)):
        F(look, (t.tag == "root") & w, beside, Z, (-0.7, 0.5, -4.4, 11.3), seed, (0.7, 1.9), [("v", -1.5), ("v", 1.9), ("v", 4.5), ("v", 7.4), ("v", 9.7)], things=0.3)
    for w, seed in ((up, 33), (down, 34)):
        F(look, (t.tag == "knee") & w, A, Z, (9.5, 10.3, 0.4, 10.8), seed, (2, 9), [("v", float(z)) for z in np.arange(1.46, 9.6, 0.88)], things=0.0)
    F(look, t.tag == "brow", lambda q: A(q), Z, (0.9, 1.7, -9.9, -5.0), 20, (0.7, 1.6), things=0.2)
    coat = plated.Coat(len(p))
    for s, paint in COLOURS.items():
        coat.put(t.is_stuff(s), (*paint, 0.15))
    shell_, over = t.is_stuff(SHELL) | (hull_ & t.is_stuff(LINE)), plated.over
    coat.put(shell_, PALE)
    # Dark: its belly and the edge between, the band below its eye, the stern, and the ends of its feathers. Between the two: its back, so that one sees what lies on what.
    q = z - 0.55 * (x - 1.4)
    tail_, brow_, cowl_, spine_ = (t.tag == k for k in ("tail", "brow", "cowl", "spine"))
    coat.put(shell_ & spine_, GREY), coat.put(shell_ & hull_ & up & first, GREY)
    coat.put((shell_ & hull_) * (1 - plated.step(0.35, 0.75, n[:, 1])), COAL)
    coat.put((shell_ & hull_ & up & ~first) * over(q, -10.85) * (1 - over(q, -9.45)), COAL)
    coat.put((shell_ & hull_ & up & ~first) * over(z, 11.6), COAL)
    for tag, a, e, x0, x1 in (("wing", R0, R1, 5.7, 9.9), ("tip", R1, R2, 9.9, 13.1)):
        g = chord(a, e, x0, x1)
        u = (z - g(p, 1)) / np.maximum(g(p, 2) - g(p, 1), 0.1) * 5
        w = shell_ & (t.tag == tag)
        coat.put(w * np.maximum(np.maximum(over(u, 4.0), 1 - over(u, 0.0)), down), COAL)
    coat.put(shell_ & (t.tag == "root"), GREY), coat.put((shell_ & (t.tag == "root")) * (1 - plated.step(0.10, 0.40, n[:, 1])), COAL)
    coat.put((shell_ & tail_) * np.maximum(over(z - 0.55 * np.maximum(x - 0.4, 0), 14.9), down), COAL)
    coat.put(shell_ & brow_, COAL), coat.put((shell_ & cowl_) * np.maximum(over(z, 11.6), over(-n[:, 2], 0.45, 0.05)), COAL), coat.put((shell_ & spine_) * over(z, 7.0), COAL)
    colour, rough, metal = coat.colour, coat.rough, coat.metal
    # a joint between two paints
    return plated.finished(look, colour, rough, metal, np.ones(len(p), np.float32), drawn(), (0.030, 0.50), ((0.46, 0.235, 0.012), (0.40, 0.030, 0.012)), BURNT, HANDS)


# ---------------------------------------------------------------- what moves
takes("laser", LASER, 1.15, 0.46, -0.05, LW, LL, LD), takes("gun", CANNON, 1.05, 0.40, 0.27, GW, GL, GD), takes("missiles", RACK, 1, 0.62, -0.02, MW, ML, MD)
parts = {}
for s, n in ((1, "right"), (-1, "left")):
    parts[f"laser_door_{n}"], parts[f"missile_door_{n}"], parts[f"gun_door_{n}"] = door(s, LW, LL), door(s, MW, ML, LOWER), door(s, GW, GL, LOWER)
parts["arm_beam"] = beam_weapon((SHADE, STEEL, DARK, "copper", MACHINE, "edge"))
import jack
parts.update(jack.parts())
hinge = lambda m, s_, w: m @ Matrix.Translation((s_ * w / 2, 0, 0))
hangs = {}
for s_, n in ((1, "right"), (-1, "left")):
    hangs[f"laser_door_{n}"], hangs[f"gun_door_{n}"], hangs[f"missile_door_{n}"] = hinge(LASERS, s_, LW), hinge(GUNS, s_, GW), hinge(MISSILES, s_, MW)
hangs["arm_beam"] = Matrix.Translation((0, 40, 0))             # it only shares the sheet
size = int(os.environ.get("VKPLAY_SHEET", "4096"))
whole = [*right, *(mirrored(t) for t in right), *middle]
finish("gyrfalcon", WHAT, whole, parts, [(LASERS, LW, LL), (GUNS, GW, GL), (MISSILES, MW, ML)], ((SHELL, SHADE, LINE, LOWER, SEAM), COLOURS, pilots_paint, hangs), size, twins=(right, middle, written.alone), glass=[glass], lamps=lamps, inside=seated,
       solid=[solid, inner, mirrored(inner), root, mirrored(root), bend, mirrored(bend), outer, mirrored(outer), cowl, mirrored(cowl)])
