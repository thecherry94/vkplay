"""The fast hunter, 32 m: broad shoulders ahead, wings half folded as those of a falcon that dives, white with bars along its hind edges. Two guns come out of its breast, where the bird has its claws.
  blender --background --factory-startup --python tools/space/gyrfalcon.py -- assets/models/space
writes gyrfalcon.gltf and .bin: `gyrfalcon`, `gyrfalcon_dead`, and what moves: doors and lifts. Where all that is stands once more in src/scenes/space/mounts.cpp. Philipp, 2026-12-31: "the Gyrfalcon should be something entirely separate that fits its name better", and then "That shape actually looks like the role you described".
Metres, nose along -z. Engines at (+-2.02, -0.10, 16.1)."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hull_kit import *
from detail import *
import skin

begin()
SOFT[0] = True
WHAT = stuffs((0.50, 0.50, 0.49), (0.070, 0.075, 0.083), (0.62, 0.36, 0.015), **{SEAM: ("seam", (0.085, 0.087, 0.09), 0, 1.0, "lacquer", 5.0, None), "copper": ("copper", (0.42, 0.20, 0.10), 1, 0.42, None, 1, None)})
things = []
add = things.extend

# ---- the hull: a head, broad shoulders ahead, and from there it only gets narrower
rows = []
for z, c, sh, ch, lo, bottom, d in ((-15.0, (0.42, -0.42), (0.70, -0.55), (0.92, -0.74), 0.7, -1.05, (0.9, 0.7, 0.3)), (-11.8, (0.80, 0.42), (1.55, 0.10), (2.05, -0.45), 1.5, -1.25, (0, 0, 0)), (-7.4, (1.15, 1.45), (2.55, 0.82), (3.4, -0.32), 2.5, -1.60, (0, 0, 0)),
                                    (-2.6, (1.45, 2.02), (3.85, 1.25), (6.2, -0.10), 4.2, -1.85, (0, 0, 0)), (4.0, (1.45, 2.00), (3.9, 1.22), (6.0, -0.20), 4.2, -1.80, (0, 0, 0)), (10.0, (1.25, 1.55), (3.1, 0.95), (4.3, -0.18), 3.1, -1.30, (0, 0, 0)), (13.2, (1.0, 1.05), (2.3, 0.62), (3.2, -0.14), 2.3, -0.92, (0, 0, 0))):
    x, y = ch
    g = min(1.0, x / 3.0) * (0.85 if z > 13 else 1)
    rows.append((z, [(0, c[1], d[0]), (*c, d[0]), (*sh, d[1]), (x, y, d[2]), (x - 0.04, y - 0.22 * g, d[2]), (x - 0.50 * g, y - 0.25 * g, d[2]), (x - 0.50 * g, y - 0.60 * g, d[2]), (x - 0.18 * g, y - 0.64 * g, d[2]), (x - 0.28 * g, y - 0.80 * g, d[2]), (lo, bottom, d[2]), (0, bottom, d[2])]))
b = cage(rows)
for z, lean, k in ((-10.9 + 0.55 * 1.6, -0.55, {1, 2}), (-9.5 + 0.55 * 1.6, -0.55, {1, 2}), (11.6, 0, {1, 2}), (-5.2, 0, {1, 2}), (-1.35, 0, {1, 2}), (2.45, 0, {1, 2}), (6.8, 0, {1, 2}), (-4.6, 0, {0}), (0.8, 0, {0}), (7.0, 0, {0}), (-5, 0, {7}), (0.8, 0, {7}), (6.8, 0, {7}), (-9, 0, {8, 9}), (-4.4, 0, {8, 9}), (1.6, 0.2, {8, 9}), (7.4, 0, {8, 9})):
    split(b, (3.0, 0, z), Vector((lean, 0, 1)).normalized(), k)
split(b, (1.95, 0, 0), Vector((1, 0, 0)), {9})
PLATES = faces_of(b)


def plate(k, x, z):
    """The plate of this strip that lies there: its corners and which way it looks."""
    f = min((q for q in PLATES if q[0] == k), key=lambda q: abs(q[1].x - x) + 2 * abs(q[1].z - z))
    return f[3], f[2]


def paint(k, m, n):
    if k == -1: return SHADE
    if k in (0, 1, 2):
        q = m.z - 0.55 * (m.x - 1.4)
        if k in (1, 2) and -10.9 < q < -9.5: return SHADE                    # the line below its eye
        return SHADE if m.z > 11.6 and k > 0 else SHELL
    return SHADE if k == 3 else DARK if k in (4, 5, 6) else LOWER
plates(b, paint, 0.017, 0.024, SEAM)
hull = thing(b)
cut(hull, [loft([[(s * 2.02 + x, y, z) for x, y in chamfered(1.12, 0.72, 0.28, 0, -0.10)] for z in (11.6, 15)], "bay") for s in (1, -1)])
# ---- the wings of a falcon that dives: out from the shoulder, a bend, and then far back to a point
bars = lambda k, m, n: LOWER if k >= 100 else SHADE if k in (2, 4) else SHELL
tips = lambda k, m, n: LOWER if k >= 100 else SHADE if k in (2, 4) or m.x > 12.0 else SHELL
R0, R1, R2 = (-2.75, 0.6, 5.3, 5.9, 7.7, 9.9), (0.55, 2.4, 6.7, 7.3, 8.9, 10.6), (13.6, 13.9, 14.5, 14.8, 15.3, 15.9)
add(both([slab((5.7, -0.08, R0), (9.9, 0.92, R1), 0.42, 0.27, (((7.7, 0, 2), (1, 0, 0.10)),), bars)]))
add(both([slab((9.9, 0.92, R1), (13.1, -0.55, R2), 0.27, 0.04, (((11.0, 0, 5), (1, 0, 0.22)), ((12.2, 0, 9), (1, 0, 0.22))), tips)]))
# ---- a tail: one flat fan between and over the engines, with a notch
T0, T1, T2 = (9.0, 11.0, 13.8, 14.3, 15.2, 16.4), (9.4, 11.2, 14.4, 14.9, 15.9, 17.4), (12.4, 13.2, 14.9, 15.4, 16.3, 17.7)
TAIL = [slab((0.0, 1.16, T0), (1.35, 1.08, T1), 0.12, 0.10, (), bars), slab((1.35, 1.08, T1), (3.3, 0.80, T2), 0.10, 0.04, (), bars)]
fan = Skin(TAIL)
add(both(TAIL))
# ---- where he sits: high in the head, below a brow
rows = [(-11.9, [(0, 0.50), (0.32, 0.50), (0.68, 0.32), (0.74, 0.05)]), (-10.3, [(0, 1.42), (0.46, 1.42), (0.92, 0.95), (0.98, 0.5)]), (-8.2, [(0, 2.18), (0.54, 2.18), (1.05, 1.55), (1.10, 1.0)]), (-6.4, [(0, 2.42), (0.56, 2.42), (1.05, 1.95), (1.14, 1.3)])]
c = cage(rows, (True, False)); plates(c, lambda k, m, n: (GLASS, -0.03) if k in (0, 1) else SHADE, 0.062, 0.02, LOWER); add([thing(c)])
rows = [(-6.9, [(0, 2.56), (0.66, 2.56), (1.20, 2.05), (1.28, 1.3)]), (-4.6, [(0, 2.68), (0.72, 2.68), (1.30, 2.18), (1.42, 1.5)]), (0.6, [(0, 2.62), (0.66, 2.62), (1.15, 2.25), (1.3, 1.8)]), (6.4, [(0, 2.25), (0.46, 2.25), (0.85, 2.05), (0.95, 1.7)])]
c = cage(rows); split(c, (0, 0, -2.2), Vector((0, 0, 1)), {0, 1}); split(c, (0, 0, 3.4), Vector((0, 0, 1)), {0, 1})
plates(c, lambda k, m, n: LINE if k == 0 and m.z < -5 else SHADE if k == 0 and m.z > 3.4 else SHELL, 0.016, 0.022, SEAM); add([thing(c)])
add(both([block([(-9.6, [(1.02, 1.30), (1.16, 1.22), (1.16, 1.10), (0.98, 1.12)]), (-6.6, [(1.02, 2.24), (1.46, 2.02), (1.50, 1.82), (1.06, 1.95)])], SHELL, 0.012, 0.014, SEAM)]))        # the brow
# ---- engines, below the roof of the stern: long and slim, two mouths each
def engine(x0, y0=-0.10):
    out = [block([(10.6, chamfered(1.02, 0.62, 0.24, x0, y0)), (14.4, chamfered(0.98, 0.58, 0.22, x0, y0)), (15.6, chamfered(0.82, 0.46, 0.18, x0, y0))], LOWER, 0.014, 0.018, names={7: STEEL}, caps=False)]
    out += [loft([[(x, y, z) for x, y in chamfered(w, h, 0.15, x0, y0)] for z, w, h in ((15.5, 0.76, 0.40), (16.1, 0.70, 0.36))], STEEL, caps=False), loft([[(x, y, z) for x, y in chamfered(w, h, 0.14, x0, y0)][::-1] for z, w, h in ((14.2, 0.52, 0.22), (16.1, 0.66, 0.32))], DARK, caps=False)]
    r = [chamfered(0.70, 0.36, 0.15, x0, y0), chamfered(0.66, 0.32, 0.14, x0, y0)]
    out += [body([(x, y, 16.1) for q in r for x, y in q], [(i, (i + 1) % 8, 8 + (i + 1) % 8, 8 + i) for i in range(8)], STEEL, outward=False), box((x0, y0, 14.3), (1.0, 0.42, 0.06), FIRE), box((x0, y0, 15.55), (1.5, 0.8, 0.05), DARK)]
    return out + [box((x0 + dx, y0, 15.2), (0.045, 0.58, 0.8), STEEL) for dx in (-0.36, -0.12, 0.12, 0.36)]
add(both(engine(2.02)))
# cowls over them, from a mouth behind the shoulder to the stern
add(both([block([(2.9, [(3.10, 1.50), (3.22, 1.42), (3.28, 1.2), (3.2, 1.0), (1.75, 1.0), (1.66, 1.3), (1.70, 1.92), (1.85, 1.98)]), (4.3, [(3.18, 1.90), (3.36, 1.74), (3.42, 1.2), (3.3, 1.0), (1.7, 1.0), (1.55, 1.4), (1.60, 2.26), (1.78, 2.36)]),
             (8.6, [(3.0, 1.70), (3.18, 1.55), (3.24, 1.0), (3.1, 0.8), (1.6, 0.8), (1.45, 1.2), (1.50, 2.02), (1.68, 2.12)]), (13.6, [(2.70, 1.04), (2.85, 0.94), (2.90, 0.7), (2.8, 0.5), (1.4, 0.5), (1.30, 0.7), (1.32, 1.10), (1.45, 1.18)])], SHELL, 0.015, 0.022, SEAM, names={1: SHADE, 2: SHADE})]))
# mouths for air below the shoulders, and their light: slots in the edge
# ---- small things, in few places
# ---- bays: two guns in its breast, where a falcon has its claws; a laser in each shoulder; missiles between the guns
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
for s in (1, -1):
    for q, *size in ((LASERS, LW, LL, LD), (GUNS, GW, GL, GD)):
        c = hole(q, *size); cut(hull, c if s > 0 else moved(c, Matrix.Diagonal((-1, 1, 1, 1))))
cut(hull, hole(MISSILES, MW, ML, MD))
body_ = Skin([hull, *things])
add([hull]); add(both([*rim(LASERS, LW, LL), *rim(GUNS, GW, GL)])); add(rim(MISSILES, MW, ML))
new = []
# ---- the second size of things: armour that is screwed on, where it is hit; radiators, where it is not
for k, x, z, how in ((2, 2.8, -8.1, {}), (2, 4.9, 0.6, dict(cuts=(((0, 0.2), (1, 0)), ((0.1, 0), (0, 1))), some=(0, 1, 2))), (2, 4.6, 4.7, dict(cuts=(((0, -0.4), (1, 0)),))), (2, 4.0, 8.4, dict(cuts=(((0, 0.3), (1, 0)),))),
                     (1, 1.7, -8.4, dict(cuts=(((0, 0.35), (1, 0)),))), (1, 2.4, -3.9, dict(cuts=(((0.25, 0), (0, 1)), ((0, 0.3), (1, 0))), some=(0, 1, 3))),
                     (8, 5.2, -0.4, dict(cuts=(((0, -0.8), (1, 0)), ((0, 0.9), (1, 0))), stuff=LOWER)), (8, 4.6, 5.9, dict(cuts=(((0, 0), (1, 0)),), stuff=LOWER)), (8, 2.6, -8.2, dict(stuff=LOWER)),
                     (9, 1.0, -10.3, dict(cuts=(((0, 0.3), (1, 0)),), stuff=LOWER)), (9, 2.9, 5.7, dict(cuts=(((0, 0), (0, 1)),), stuff=LOWER)), (9, 1.0, 8.7, dict(cuts=(((0, 0.2), (1, 0)),), stuff=LOWER))):
    new += armour(*plate(k, x, z), **how)
new += radiator(*plate(9, 3.0, -4.0), step=0.10, frame=LOWER) + radiator(*plate(9, 0.98, 5.7), step=0.10, frame=LOWER)
new += radiator(*plate(2, 4.7, -3.6), margin=0.34, step=0.09, high=0.075, lift=0.04)
# ---- in the groove along its side: pipes, brackets, boxes
sides = [(z, x, y) for z, x, y in ((-11.8, 2.05, -0.45), (-7.4, 3.4, -0.32), (-2.6, 6.2, -0.10), (4.0, 6.0, -0.20), (10.0, 4.3, -0.18), (13.0, 3.25, -0.142))]
for i, ((z0, x0, y0), (z1, x1, y1)) in enumerate(zip(sides, sides[1:])):
    g0, g1 = min(1, x0 / 3), min(1, x1 / 3)
    way = Vector((z1 - z0, 0, x0 - x1)).normalized()
    new += channel([(x0 - 0.50 * g0, y0 - 0.425 * g0, z0 + 0.10), (x1 - 0.50 * g1, y1 - 0.425 * g1, z1 - 0.10)], way, 20 + i)
# ---- wings: heat goes out of their inner halves; the joint in the middle, where they are laid back
wing = Skin(things)
def on_wing(outline, below=False):
    c = [(wing.up if below else wing.down)(x, z) for x, z in outline]
    p = [m.translation.copy() for m in c]
    n = (p[1] - p[0]).cross(p[2] - p[0]).normalized()
    n = n if (n.y > 0) != below else -n
    return [q - n * 0.026 for q in p], n              # `armour` counts from below a raised plate
fore, aft = (lambda x: 0.6 + (x - 5.7) * 0.4286), (lambda x: 5.3 + (x - 5.7) * 0.3333)
new += radiator(*on_wing([(6.35, fore(6.35)), (7.55, fore(7.55)), (7.55, aft(7.55)), (6.35, aft(6.35))]), margin=0.16, step=0.09, high=0.06, bars=4)
new += radiator(*on_wing([(7.80, fore(7.80)), (9.35, fore(9.35)), (9.35, aft(9.35)), (7.80, aft(7.80))]), margin=0.16, step=0.09, high=0.06, bars=4)
new += armour(*on_wing([(6.35, fore(6.35)), (7.55, fore(7.55)), (7.55, aft(7.55)), (6.35, aft(6.35))], True), stuff=LOWER) + armour(*on_wing([(7.80, fore(7.80)), (9.35, fore(9.35)), (9.35, aft(9.35)), (7.80, aft(7.80))], True), stuff=LOWER)
q0, q1 = (lambda x: 2.4 + (x - 9.9) * 3.6), (lambda x: 6.7 + (x - 9.9) * 2.44)
new += armour(*on_wing([(10.25, q0(10.25)), (10.95, q0(10.95)), (10.95, q1(10.95)), (10.25, q1(10.25))]), margin=0.10, cuts=(((0, 0.2), (1, 0)),))
JOINT = [(9.9, 0.92 + 0.27, 2.55), (9.9, 0.92 + 0.27, 6.55)]
new += [block([(z, [(9.9 + a * w, y + b * h) for a, b in ((-1, 0.10), (-0.55, 1), (0.55, 0.9), (1, -0.15), (1, -0.9), (0.5, -2.0), (-0.5, -2.0), (-1, -0.7))]) for z, w, h, y in ((1.75, 0.05, 0.04, 0.93), (2.7, 0.22, 0.20, 1.06), (6.7, 0.24, 0.20, 1.06), (8.6, 0.10, 0.06, 0.95))], SHADE, 0.012, 0.016, SEAM)]
for z in (3.2, 4.4, 5.6):
    new += [pipe([(9.60, 1.10, z), (9.75, 1.30, z), (10.05, 1.29, z), (10.20, 1.02, z)], 0.045, STEEL, 10)]
# ---- thrusters at its ends
new += thruster(body_.down(1.55, -11.35), 0.85) + thruster(body_.up(1.5, -11.6), 0.85, stuff=LOWER) + thruster(body_.down(3.05, 12.3), 0.8) + thruster(body_.up(2.9, 10.3), 0.95, stuff=LOWER)
new += thruster(wing.down(12.0, 11.4), 0.55)
# ---- what a crew opens
new += hatch(body_.down(1.85, -6.35), 0.62, 0.95) + hatch(body_.down(3.05, -6.75), 0.55, 0.80) + hatch(body_.down(5.35, -2.0), 0.42, 0.62)
new += hatch(body_.up(1.2, -7.6), 0.95, 1.9, LOWER) + hatch(body_.up(3.15, 2.9), 1.0, 0.9, LOWER) + hatch(body_.up(3.1, 8.6), 0.8, 1.3, LOWER)
new += grip(body_.down(1.55, -7.35)) + grip(body_.down(1.80, -7.35)) + grip(body_.down(2.35, -5.45))
# ---- over the engines: where air of the bays goes out, and a row of covers
cowl = Skin(things)
new += grille(cowl.down(2.45, 3.62), 1.20, 0.92, 0.13, 0.06, 0.75) + grille(cowl.down(2.45, 6.15), 1.10, 1.7, 0.10, 0.045)
new += hatch(cowl.down(2.42, 9.3), 1.0, 1.2) + hatch(cowl.down(2.30, 11.2), 0.85, 1.1) + grille(cowl.down(2.17, 12.75), 0.80, 0.7, 0.09, 0.04)
# ---- the stern, which its pilot sees all evening: a fan of armour with fins that cool it, what turns it, and the wall between the engines
def on_fan(outline):
    p = [fan.down(x, z).translation.copy() for x, z in outline]
    n = (p[1] - p[0]).cross(p[2] - p[0]).normalized()
    n = n if n.y > 0 else -n
    return [q - n * 0.026 for q in p], n
new += armour(*on_fan([(0.08, 11.3), (1.22, 11.45), (1.22, 13.75), (0.08, 13.25)]), margin=0.05, high=0.04, corner=0.10, cuts=(((0, 0.1), (1, 0)),))
new += radiator(*on_fan([(1.45, 13.80), (3.05, 13.80), (3.05, 14.70), (1.45, 14.40)]), margin=0.05, step=0.085, high=0.045, bars=1)
new += armour(*on_fan([(1.45, 16.02), (3.10, 16.32), (3.10, 17.45), (1.45, 17.20)]), margin=0.09, high=0.035, corner=0.08, cuts=(((0, 0), (0, 1)),), stuff=SHADE)
new += armour(*on_fan([(0.10, 15.32), (1.25, 15.95), (1.25, 17.05), (0.10, 16.15)]), margin=0.07, high=0.035, corner=0.08, stuff=SHADE)
for x in (0.62, 1.80, 2.70):
    m = fan.down(x, 14.98 + 0.28 * x)
    new += [moved(box((0, 0.025, 0), (0.12, 0.06, 0.34), STEEL, 0.02), m), moved(lathe([(0, 0.10), (0.04, 0.10), (0.04, -0.10), (0, -0.10)], 10, (0, 0, 0), DARK), m @ Matrix.Translation((0, 0.05, 0.12)) @ Matrix.Rotation(math.pi / 2, 4, "Y"))]
WALL = 13.2
new += [box((0.38, -0.05, WALL + 0.05), (0.60, 0.62, 0.10), LOWER, 0.03), box((0.38, 0.62, WALL + 0.10), (0.66, 0.30, 0.20), MACHINE, 0.03), box((0.36, -0.60, WALL + 0.06), (0.60, 0.22, 0.14), DARK, 0.02)]
new += [box((0.38, y, WALL + 0.12), (0.50, 0.035, 0.05), STEEL, 0.006) for y in (-0.26, -0.14, -0.02, 0.10, 0.22)]
new += [pipe([(0.12, 0.45, WALL + 0.05), (0.12, 0.45, WALL + 0.32), (0.12, -0.5, WALL + 0.32), (0.12, -0.75, WALL + 0.05)], 0.045, STEEL, 10), pipe([(0.62, 0.70, WALL), (0.62, 0.70, WALL + 0.55), (0.95, 0.35, WALL + 1.1)], 0.055, "copper", 10), pipe([(0.70, -0.45, WALL), (0.75, -0.45, WALL + 0.6), (1.00, -0.30, WALL + 1.2)], 0.05, STEEL, 10)]
# around each engine: rings, braces, leads; in its mouth a second lip and the vanes that steer the jet
for z, w, h in ((11.9, 1.06, 0.66), (13.0, 1.045, 0.645), (14.1, 1.03, 0.63)):
    outer, inner_ = chamfered(w + 0.045, h + 0.045, 0.25, 2.02, -0.10), chamfered(w - 0.03, h - 0.03, 0.23, 2.02, -0.10)
    new += [body([(x, y, z + a) for a in (-0.05, 0.05) for ring in (outer, inner_) for x, y in ring], [(8 * a + i, 8 * a + (i + 1) % 8, 8 * b_ + (i + 1) % 8, 8 * b_ + i) for a, b_ in ((0, 2), (0, 1), (2, 3)) for i in range(8)], STEEL, outward=False)]
for s_ in (1, -1):
    new += [pipe([(2.02 + s_ * 1.05, 0.05, 11.7), (2.02 + s_ * 1.09, 0.02, 13.0), (2.02 + s_ * 1.03, 0.0, 14.5), (2.02 + s_ * 0.86, -0.02, 15.5)], 0.035, "copper", 8), pipe([(2.02 + s_ * 1.05, -0.22, 11.7), (2.02 + s_ * 1.08, -0.24, 13.4), (2.02 + s_ * 0.88, -0.22, 15.4)], 0.028, DARK, 8)]
    new += ram((2.02 + s_ * 0.55, -0.74, 13.4), (2.02 + s_ * 0.42, -0.58, 15.7), 0.045)
for i in range(7):
    x = 2.02 - 0.60 + 0.20 * i
    new += [box((x, 0.265, 15.86), (0.165, 0.035, 0.50), STEEL, 0.01, Matrix.Rotation(0.06, 4, "X")), box((x, -0.465, 15.86), (0.165, 0.035, 0.50), STEEL, 0.01, Matrix.Rotation(-0.06, 4, "X"))]
# ---- its back
new += hatch(cowl.down(0.33, 3.0), 0.40, 0.9, SHADE, hinge=False) + grille(cowl.down(1.0, -3.2), 0.50, 1.5, 0.11, 0.04) + port(tuple((cowl.down(1.0, -1.35)).translation), tuple(cowl.down(1.0, -1.35).col[1][:3]), 0.10)
new += lens(body_.down(0.85, -13.1), 0.10) + lens(body_.down(1.12, -12.75), 0.07) + lens(cowl.down(0.40, -6.35), 0.075)
new += port((3.9, 0.62, 8.6), (0.35, 0.93, 0.1), 0.10)
# ---- the seat's frame: heads along it, a seal, the latch of the hood
for x0, y0, z0, x1, y1, z1 in ((0.98, 0.52, -10.3, 1.10, 1.02, -8.2), (1.10, 1.02, -8.2, 1.14, 1.32, -6.5)):
    new += [pipe([(x0 + 0.03, y0 + 0.10, z0), (x1 + 0.03, y1 + 0.10, z1)], 0.028, DARK, 8)]
    for i in range(6):
        k = (i + 0.5) / 6
        new += [moved(lathe([(0, 0.012), (0.018, 0.010), (0.022, 0)], 8, (0, 0, 0), STEEL), Matrix.Translation((x0 + 0.03 + k * (x1 - x0), y0 + 0.24 + k * (y1 - y0), z0 + k * (z1 - z0))) @ Matrix.Rotation(math.pi / 2, 4, "Y"))]
# ---- lamps that sit in something
new += [box((0.60, -0.80, -14.72), (0.34, 0.09, 0.2), LAMP, 0.02), box((0.60, -0.725, -14.70), (0.46, 0.05, 0.34), STEEL, 0.015), box((0.60, -0.885, -14.70), (0.46, 0.05, 0.34), STEEL, 0.015)] + [box((0.60 + s_ * 0.21, -0.80, -14.70), (0.05, 0.12, 0.34), STEEL, 0.01) for s_ in (1, -1)]
new += [box((13.13, -0.55, 14.8), (0.05, 0.08, 0.7), RED, 0.02), box((9.9, 0.93, 1.70), (0.10, 0.08, 0.16), LAMP, 0.02)]
# ---- in the bays: rams of the doors, a loom, a rail
for q, w, l, d in ((LASERS, LW, LL, LD), (GUNS, GW, GL, GD)):
    inside = []
    for s_ in (1, -1):
        inside += ram((s_ * (w / 2 - 0.06), -0.55, l / 2 - 0.16), (s_ * (w / 2 - 0.05), -0.10, l / 2 - 0.10), 0.03) + ram((s_ * (w / 2 - 0.06), -0.55, -l / 2 + 0.16), (s_ * (w / 2 - 0.05), -0.10, -l / 2 + 0.10), 0.03)
        inside += [pipe([(s_ * (w / 2 - 0.04), -0.66, -l / 2 + 0.05), (s_ * (w / 2 - 0.04), -0.66, l / 2 - 0.05)], 0.022, "copper", 8), pipe([(s_ * (w / 2 - 0.04), -0.74, -l / 2 + 0.05), (s_ * (w / 2 - 0.04), -0.74, l / 2 - 0.05)], 0.028, DARK, 8)]
    new += [moved(t, q) for t in inside]
    e = [(-w / 2 - 0.055, -l / 2 - 0.055), (w / 2 + 0.055, -l / 2 - 0.055), (w / 2 + 0.055, l / 2 + 0.055), (-w / 2 - 0.055, l / 2 + 0.055)]
    new += screws(q, e, 0.028, 0.030, 0.30, 0.012)
add(both(new))
# ---- in the middle: antennas, an eye below its chin
middle = Skin(things)
add(antenna(middle.down(0, 4.6), 0.75) + antenna(middle.down(0, 7.6), 0.50) + antenna(middle.up(0, -4.4), 0.45) + lens(middle.up(0, -12.6), 0.20))


# ---------------------------------------------------------------- its paint
def drawn():
    d = skin.Plan()
    for v, s_ in (("top", 1), ("top", -1), ("bottom", 1), ("bottom", -1)):
        up = v == "top"
        d.line(v, "line", [(s_ * 1.42, -10.95), (s_ * 2.4, -10.40)], 0.0)
        for z in (-12.6, -8.6, -6.6, -3.9, 0.55, 3.2, 5.6, 9.0, 12.3) if up else (-11, -7, -4, -1, 2.5, 6.5, 10):             # joints that no plate has
            d.line(v, "joint", [(s_ * 0.0, z), (s_ * 1.35, z)], 0.012)
        for x0, z0, x1, z1 in ((2.0, -4.6, 2.0, -1.4), (4.6, -5.0, 5.4, -2.6), (4.0, 2.5, 5.5, 2.5), (3.4, 6.8, 3.4, 9.9), (6.05, 0.9, 6.05, 5.2), (9.55, 2.6, 9.55, 6.4), (11.4, 8.1, 11.4, 10.2), (10.3, 3.9, 12.6, 12.2)):
            d.line(v, "joint", [(s_ * x0, z0), (s_ * x1, z1)], 0.012)
        for x0, z0, x1, z1 in ((3.95, 2.62, 5.95, 2.62), (6.25, 0.55, 6.25, 5.4)):
            d.line(v, "line", [(s_ * x0, z0), (s_ * x1, z1)], 0.05)
    for s_ in (1, -1):
        d.text("top", "words", "07", (s_ * 4.75, 5.55), 1.15, 0, 0.17)
        d.text("top", "words", "GYRFALCON", (s_ * 2.28, -9.62), 0.20, s_ * 114, 0.17)
        d.text("top", "words", "NO STEP", (s_ * 9.1, 6.72), 0.13, s_ * 72, 0.18)
        d.text("top", "warn", "DANGER", (s_ * 2.75, -1.10), 0.15, 180, 0.18)
        d.text("bottom", "words", "GUN BAY", (s_ * 3.05, 0.85), 0.12, 0, 0.18), d.text("bottom", "warn", "DANGER", (s_ * 3.05, -4.05), 0.14, 0, 0.18)
        d.text("top", "warn", "RESCUE", (s_ * 1.42, -7.86), 0.11, s_ * 90, 0.18)
        d.text("top", "words", "FUEL", (s_ * 3.05, -6.18), 0.09, 0, 0.18), d.text("top", "words", "O2", (s_ * 5.35, -1.55), 0.09, 0, 0.18)
        d.text("top", "words", "07", (s_ * 11.15, 8.6), 0.55, 0, 0.17)
        for i in range(9):                                       # little blocks of writing, as they stand beside each cover
            z = -5.75 + 0.07 * i
            d.line("top", "words", [(s_ * 3.35, z), (s_ * (3.35 + 0.18 + 0.11 * (i * 7 % 4) / 3), z)], 0.018)
        d.area("top", "warn", [(s_ * 3.62, 1.9), (s_ * 3.80, 1.9), (s_ * 3.71, 1.70)])
    return d


COLOURS = {SHELL: ((0.435, 0.432, 0.418), 0.27), SHADE: ((0.050, 0.055, 0.063), 0.33), LINE: ((0.62, 0.34, 0.014), 0.30), LOWER: ((0.085, 0.089, 0.096), 0.36), SEAM: ((0.045, 0.046, 0.048), 0.62)}
BURNT = [((2.02, -0.1, 16.2), 2.0, 0.9), ((2.9, 0.4, 14.0), 1.2, 0.5), ((1.55, 0.3, -11.35), 0.55, 0.45), ((1.5, -1.2, -11.6), 0.55, 0.4), ((3.05, 0.4, 12.3), 0.6, 0.45), ((3.05, -2.0, -4.4), 0.7, 0.5), ((12.0, 0, 11.4), 0.4, 0.4)]
HANDS = [((2.75, 1.7, 0.55), 1.9), ((3.05, -1.9, -1.6), 2.0), ((1.85, 1.2, -6.35), 0.9), ((3.05, 0.6, -6.75), 0.7), ((2.45, 2.2, 3.6), 1.2), ((0, -1.8, 2.4), 1.6)]


# ---------------------------------------------------------------- what moves
takes("laser", LASER, 1.15, 0.46, -0.05, LW, LL, LD), takes("gun", CANNON, 1.05, 0.40, 0.27, GW, GL, GD), takes("missiles", RACK, 1, 0.62, -0.02, MW, ML, MD)
parts = {"lift": lift(0.6)}
for s, n in ((1, "right"), (-1, "left")):
    parts[f"laser_door_{n}"], parts[f"missile_door_{n}"], parts[f"gun_door_{n}"] = door(s, LW, LL), door(s, MW, ML, LOWER), door(s, GW, GL, LOWER)
hinge = lambda m, s_, w: m @ Matrix.Translation((s_ * w / 2, 0, 0))
flip = Matrix.Diagonal((-1, 1, 1, 1))
hangs = {}
for s_, n in ((1, "right"), (-1, "left")):
    hangs[f"laser_door_{n}"], hangs[f"gun_door_{n}"], hangs[f"missile_door_{n}"] = hinge(LASERS, s_, LW), hinge(GUNS, s_, GW), hinge(MISSILES, s_, MW)
size = int(os.environ.get("VKPLAY_SHEET", "4096"))
finish("gyrfalcon", WHAT, things, parts, [(LASERS, LW, LL), (GUNS, GW, GL), (MISSILES, MW, ML)], ((SHELL, SHADE, LINE, LOWER, SEAM), COLOURS, lambda t: skin.painted(t, COLOURS, drawn(), HANDS, BURNT), hangs), size)
