"""The heavy fighter, 28 m: two armoured prongs, the seat deep in the notch between them, and below it a gun that slides out as far as the prongs reach.
  blender --background --factory-startup --python tools/space/shrike.py -- assets/models/space
writes shrike.gltf and .bin: `shrike`, `shrike_dead`, and what moves: doors, shutters, the lift below a laser, the gun. Where all that is stands once more in src/scenes/space/mounts.cpp. Philipp, 2026-12-31: "We can keep both of these ships", after "Hardpoints have to make sense".
Metres, nose along -z. Engines at (+-4.35 +- 0.78, -0.10, 12.95)."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hull_kit import *

begin()
WHAT = stuffs((0.43, 0.375, 0.275), (0.20, 0.172, 0.125), (0.52, 0.12, 0.014), **{MACHINE: ("machinery", (0.17, 0.17, 0.175), 1, 1.0, "machinery", 3.0, None)})
things = []
add = things.extend

# ---- the hull
rows = []
for z, c, sh, ch, lo, bottom, d in ((-12.4, (2.7, 0.30), (3.7, 0.12), (4.15, -0.12), 3.5, -0.95, (1.6, 1.6, 0.8)), (-7.0, (2.75, 1.05), (4.7, 0.52), (5.75, -0.12), 4.6, -1.35, (0, 0, 0)), (-1.2, (2.7, 2.05), (5.4, 1.10), (7.7, -0.20), 5.6, -1.85, (0, 0, 0)),
                                    (4.6, (2.5, 2.30), (5.6, 1.25), (8.4, -0.30), 6.0, -2.05, (0, 0, 0)), (10.2, (2.2, 1.70), (4.9, 0.95), (6.9, -0.20), 5.0, -1.55, (0, 0, -1.2))):
    x, y = ch                                   # roof, shoulder, outer slope, edge, gap, edge below, slope below, belly
    rows.append((z, [(0, c[1], d[0]), (*c, d[0]), (*sh, d[1]), (x, y, d[2]), (x - 0.05, y - 0.26, d[2]), (x - 0.62, y - 0.30, d[2] * 0.7), (x - 0.62, y - 0.52, d[2] * 0.5), (x - 0.22, y - 0.56, d[2] * 0.5), (x - 0.30, y - 0.80, d[2] * 0.3), (lo, bottom, 0.3 if z < -12 else 0), (0, bottom, 0.3 if z < -12 else 0)]))
b = cage(rows)
for z, lean, k in ((-9.6, 0.30, {0, 1, 2}), (-4.2, -0.28, {1, 2}), (-2.6, 0, {0}), (0.9, 0.35, {1, 2}), (7.3, -0.30, {1, 2}), (2.2, 0.35, {0}), (-8.2, 0, {3}), (-3.4, 0, {3}), (1.6, 0, {3}), (6.4, 0, {3}), (-5.4, 0, {7}), (0.4, 0, {7}), (5.2, 0, {7}), (-6, 0, {8, 9}), (1.5, 0, {8, 9}), (6.5, 0.2, {8, 9})):
    split(b, (4.0, 0, z), Vector((lean, 0, 1)).normalized(), k)
split(b, (6.55, 0, 0), Vector((1, 0, -0.10)).normalized(), {2}, lambda m: m.z > -4)
split(b, (3.9, 0, -8), Vector((1, 0, -0.12)).normalized(), {1}, lambda m: -4 < m.z < 1)
split(b, (3.0, 0, 0), Vector((1, 0, 0)), {9})
def paint(k, m, n):
    if k == -1:
        return SHADE
    if k in (0, 1, 2):
        if k == 2 and -4.4 < m.z < -2.0 and m.x < 6.6 or k == 1 and 7.0 < m.z:
            return SHADE
        return LINE if k == 2 and 1.0 < m.z < 1.9 else SHELL
    return SHADE if k == 3 else DARK if k in (4, 5, 6) else LOWER
plates(b, paint, 0.017, 0.024, SHADE)
hull = thing(b)
solid = lambda x0, x1, y0, y1, z0, z1, s0=0.0: body([(x, y, z) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)], [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)], "bay")
# the notch in the bow, wider ahead; and the open back, where the gun lies
notch = loft([[(x, y, z) for x, y in ((-w, -3), (w, -3), (w, 4), (-w, 4))] for z, w in ((-14, 2.15), (-9.0, 1.85), (-5.0, 1.62))], "bay")
back = loft([[(x, y, z) for x, y in ((-w + 0.35, 0.9), (w - 0.35, 0.9), (w, 3.4), (-w, 3.4))] for z, w in ((1.2, 1.35), (2.0, 1.65), (11, 1.65))], "bay")
stern = [loft([[(s * 4.35 + x, y, z) for x, y in chamfered(1.95, 0.98, 0.35, 0, -0.08)] for z in (8.6, 12)], "bay") for s in (1, -1)]
cut(hull, [notch, back, *stern])
add([hull])

# ---- wings: slabs with clipped ends, bent down
add(both([slab((7.2, -0.42, (0.6, 2.4, 7.4, 9.4)), (11.3, -1.75, (6.0, 6.8, 9.6, 10.4)), 0.42, 0.16, (((9.0, 0, 6), (1, 0, 0.25)), ((10.35, 0, 8), (1, 0, 0))))]))

# ---- the seat: in the notch, behind the gun's jacket; flat panes in a frame
rows = [(-8.6, [(0, 0.02), (0.55, 0.02), (0.95, -0.18), (1.0, -0.45)]), (-7.0, [(0, 1.05), (0.72, 1.05), (1.30, 0.42), (1.36, -0.1)]), (-4.6, [(0, 2.12), (0.80, 2.12), (1.48, 1.35), (1.52, 0.6)]), (-2.4, [(0, 2.42), (0.82, 2.42), (1.42, 1.9), (1.52, 1.2)])]
c = cage(rows, (True, False))
plates(c, lambda k, m, n: (GLASS, -0.035) if k in (0, 1) else SHELL if k == 2 else (LOWER, 0.02), 0.075, 0.02, LOWER)
add([thing(c)])
rows = [(-2.5, [(0, 2.50), (0.90, 2.50), (1.56, 1.95), (1.62, 1.1)]), (-0.6, [(0, 2.62), (1.0, 2.62), (1.75, 2.15), (1.9, 1.5)]), (1.6, [(0, 2.45), (0.95, 2.45), (1.7, 2.2), (1.9, 1.6)])]
c = cage(rows); split(c, (0, 0, -0.2), Vector((0, 0, 1)), {0}); plates(c, SHELL, 0.016, 0.022, SHADE); add([thing(c)])
CARRIES = block([(-9.0, chamfered(0.95, 0.42, 0.18, 0, -0.62)), (-3.5, chamfered(1.50, 0.75, 0.25, 0, -0.85))], LOWER)        # what carries it

# ---- its port under the seat: a frame, and two shutters that slide aside
PORT = [block([(-9.12, chamfered(0.98, 0.50, 0.16, 0, -0.66)), (-8.6, chamfered(0.98, 0.50, 0.16, 0, -0.66))], LOWER, 0.012, 0.012), CARRIES]
for q in PORT: cut(q, loft([[(x, y, z) for x, y in chamfered(0.38, 0.36, 0.10, 0, -0.66)] for z in (-9.6, -1.5)], "bay"))
add(PORT)
# ---- in the open back: what feeds the weapons, coils in a row
new = []
for q in range(6):
    z = 2.5 + 1.12 * q
    new += [moved(lathe([(0, -1.0), (0.30, -1.0), (0.38, -0.92), (0.38, 0.92), (0.30, 1.0), (0, 1.0)], 24, (0, 0, 0), STEEL if q % 3 else "bay"), Matrix.Translation((0, 1.12, z)) @ Matrix.Rotation(math.pi / 2, 4, "Y"))]
    new += [moved(lathe([(0.385, x + 0.05), (0.42, x + 0.03), (0.42, x - 0.03), (0.385, x - 0.05)], 24, (0, 0, 0), LINE if q == 1 else DARK), Matrix.Translation((0, 1.12, z)) @ Matrix.Rotation(math.pi / 2, 4, "Y")) for x in (-0.6, 0, 0.6)]
    new += [box((0, 0.95, z + 0.56), (2.3, 0.35, 0.14), MACHINE, 0.03)]
add(new)
add(both([pipe([(1.12, 1.62, 2.0), (1.12, 1.62, 5.6), (1.0, 1.4, 6.4)], 0.13, STEEL, 12), pipe([(1.32, 1.28, 1.9), (1.32, 1.28, 9.6)], 0.09, DARK, 10), box((1.28, 1.15, 8.6), (0.34, 0.5, 1.3), MACHINE, 0.05)]))

# ---- engines: blocks under the roof of the stern
def engine(x0):
    out = [block([(8.2, chamfered(1.72, 0.80, 0.30, x0, -0.10)), (11.3, chamfered(1.72, 0.80, 0.30, x0, -0.10)), (12.6, chamfered(1.52, 0.66, 0.26, x0, -0.10))], LOWER, names={7: STEEL, 3: STEEL}, caps=False)]
    for dx in (-0.78, 0.78):
        out += [loft([[(x, y, z) for x, y in chamfered(w, h, 0.18, x0 + dx, -0.10)] for z, w, h in ((12.62, 0.68, 0.52), (12.95, 0.64, 0.49))], STEEL, caps=False), loft([[(x, y, z) for x, y in chamfered(w, h, 0.17, x0 + dx, -0.10)][::-1] for z, w, h in ((11.4, 0.45, 0.33), (12.95, 0.60, 0.45))], DARK, caps=False)]
        ring = [chamfered(0.64, 0.49, 0.18, x0 + dx, -0.10), chamfered(0.60, 0.45, 0.17, x0 + dx, -0.10)]
        out += [body([(x, y, 12.95) for r in ring for x, y in r], [(i, (i + 1) % 8, 8 + (i + 1) % 8, 8 + i) for i in range(8)], STEEL, outward=False), box((x0 + dx, -0.10, 11.45), (0.86, 0.62, 0.06), FIRE)]
        out += [box((x0 + dx, -0.10 + y, 12.1), (1.0, 0.045, 0.7), STEEL) for y in (-0.22, 0, 0.22)]
    out += [box((x0, -0.10, 12.55), (3.0, 1.25, 0.05), DARK)]
    return out
add(both(engine(4.35)))

add(both([block([(0.4, [(5.35, 1.36), (5.55, 1.26), (5.6, 1.0), (5.5, 0.8), (3.2, 0.8), (3.1, 1.2), (3.15, 1.9), (3.3, 2.0)]), (2.0, [(5.5, 1.95), (5.85, 1.72), (5.95, 1.1), (5.7, 0.8), (3.1, 0.8), (2.95, 1.3), (3.0, 2.35), (3.2, 2.52)]), (6.6, [(5.45, 1.98), (5.80, 1.75), (5.9, 1.0), (5.6, 0.7), (3.0, 0.7), (2.85, 1.3), (2.9, 2.32), (3.1, 2.50)]), (11.6, [(5.55, 1.05), (5.9, 0.88), (6.0, 0.7), (5.9, 0.5), (2.8, 0.5), (2.7, 0.8), (2.75, 1.10), (2.95, 1.25)])], SHELL, 0.017, 0.024, SHADE, names={1: SHADE, 2: SHADE})]))
def shoulder():
    b = cage([(-8.6, [(3.15, 0.98, 0.4), (4.55, 0.62), (4.35, 0.45), (3.2, 0.75)]), (-6.2, [(3.0, 1.42), (4.95, 0.88), (5.05, 0.40), (3.0, 0.90)]), (-2.4, [(3.0, 2.12), (5.05, 1.552), (5.25, 0.95), (3.0, 1.4)]), (-1.2, [(3.05, 2.14), (5.05, 1.46), (5.25, 1.00), (3.05, 1.6)])])
    return b
b = shoulder(); plates(b, lambda k, m, n: LINE if k == 0 and m.z > -2.2 else SHELL if k == 0 else SHADE, 0.016, 0.022, SHADE); hump = thing(b)
n = (Vector((4.95, 0.88, -6.2)) - Vector((3.0, 1.42, -6.2))).cross(Vector((3.0, 2.12, -2.4)) - Vector((3.0, 1.42, -6.2)))
n = n if n.y > 0 else -n
LASERS = frame_at(Vector((4.0, 1.503, -4.3)) + n.normalized() * 0.022, n)
MISSILES = frame_at((4.15, -1.60, -4.1), (0, -1, -0.09), (-1, 0, 0))
LW, LL, LD, MW, ML, MD = 1.10, 2.75, 1.05, 1.15, 3.2, 1.14
for s in (1, -1):                      # a cage has both sides already
    c = hole(LASERS, LW, LL, LD)
    cut(hump, c if s > 0 else moved(c, Matrix.Diagonal((-1, 1, 1, 1))))
for s in (1, -1):
    for q, *size in ((LASERS, LW, LL, LD), (MISSILES, MW, ML, MD)):
        c = hole(q, *size)
        cut(hull, c if s > 0 else moved(c, Matrix.Diagonal((-1, 1, 1, 1))))
add([hump])
add(both([*rim(LASERS, LW, LL), *rim(MISSILES, MW, ML)]))
# ---- small things, in few places
def on(k, x, z):
    """A place on strip k of the hull and which way it looks there."""
    R = [(-12.4, [(2.7, 0.30), (3.7, 0.12), (4.15, -0.12)]), (-7.0, [(2.75, 1.05), (4.7, 0.52), (5.75, -0.12)]), (-1.2, [(2.7, 2.05), (5.4, 1.10), (7.7, -0.20)]), (4.6, [(2.5, 2.30), (5.6, 1.25), (8.4, -0.30)]), (10.2, [(2.2, 1.70), (4.9, 0.95), (6.9, -0.20)])]
    def h(x, z):
        i = max(j for j in range(len(R) - 1) if R[j][0] <= z)
        t = (z - R[i][0]) / (R[i + 1][0] - R[i][0])
        l = [(p[0] + t * (q[0] - p[0]), p[1] + t * (q[1] - p[1])) for p, q in zip(R[i][1], R[i + 1][1])]
        return float(np.interp(x, [p[0] for p in l], [p[1] for p in l]))
    e = 0.05
    n = Vector(((h(x - e, z) - h(x + e, z)) / (2 * e), 1, (h(x, z - e) - h(x, z + e)) / (2 * e))).normalized()
    return Vector((x, h(x, z), z)) + n * 0.04, n
new = []
for x, z in ((3.55, -10.3), (6.9, 7.2), (7.2, 3.4)): new += port(*on(1, x, z))
new += slats((4.38, 2.02, 1.22), (0.255, 0.912, -0.322), (0, 0.333, 0.943), 5, 1.55, 0.22)
new += slats((4.35, 2.27, 5.0), (0.225, 0.974, 0), (0, 0, 1), 8, 1.1, 0.22)
new += [box((4.18, -0.36, -9.9), (0.06, 0.12, 0.9), LAMP, 0.02), box((3.0, -0.35, -12.0), (1.3, 0.14, 0.2), LAMP, 0.02), box((11.32, -1.75, 8.4), (0.06, 0.12, 0.6), RED, 0.02)]
add(both(new))



# ---------------------------------------------------------------- what moves
takes("laser", LASER, 1.25, 0.47, -0.05, LW, LL, LD), takes("missiles", RACK, 1, 0.62, -0.02, MW, ML, MD)
GUN_LONG, SLIDES, GUN_AT = 3.2, 2.5, (0, -0.66, -5.47)
gun = big_gun(GUN_LONG, 0.19)
low, high = extent(gun, Matrix.Translation(GUN_AT))
print(f"FITS gun: from {low[2]:.2f} to {high[2]:.2f}, its port is at -9.12; out its muzzle is at {low[2] - SLIDES:.2f}, the prongs end at -12.4; {100 * (0.38 - max(abs(low[0]), high[0])):.0f} cm to each side")
assert low[2] > -9.10 and low[2] - SLIDES > -12.4 and max(abs(low[0]), high[0]) < 0.375
parts = {"gun": gun, "lift": lift(0.6)}
for s, n in ((1, "right"), (-1, "left")):
    parts[f"laser_door_{n}"], parts[f"missile_door_{n}"] = door(s, LW, LL), door(s, MW, ML, LOWER)
    face = [(s * 0.20 + a, -0.66 + b) for a, b in ((0.194, 0.33), (0.194, -0.33), (-0.194, -0.33), (-0.194, 0.33))]
    parts[f"shutter_{n}"] = [block([(-9.20, face), (-9.13, face)], SHELL, 0.012, 0.006, SHADE)]
arc = [(1.90 - 0.40 * math.cos(a), -0.66 + 0.40 * math.sin(a)) for a in np.linspace(-math.pi / 2, math.pi / 2, 9)]
for s, n in ((1, "right"), (-1, "left")):                       # its hinge is the middle of the mesh, and it reaches back from there
    line = [(0.02, -0.98), (1.90, -1.16), *arc, (1.90, 0.40), (0.02, 0.02)]
    k = len(line)
    parts[f"plate_{n}"] = [body([(s * x, y, z) for x in (0.0, -0.15) for z, y in line], [tuple(range(k)), tuple(range(2 * k - 1, k - 1, -1)), *[(i, (i + 1) % k, k + (i + 1) % k, k + i) for i in range(k)]], SHELL), box((s * -0.165, -0.02, 0.95), (0.03, 0.10, 1.5), LINE)]
finish("shrike", WHAT, things, parts, [(LASERS, LW, LL), (MISSILES, MW, ML)])
