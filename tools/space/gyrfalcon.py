import math, os, sys
import bpy, bmesh, numpy as np
from mathutils import Matrix, Vector
sys.path.insert(0, os.path.join(os.getcwd(), "tools/space"))
from facets import *
from shapes import body, box, cut, lathe, loft, mirrored, moved, pipe
from tiled import File, Materials, primitives_of, write
SHELL, LINE, LOWER, DARK, STEEL, MACHINE, FIRE, LAMP, RED, GLASS = "paint", "orange", "metal", "dark", "steel", "duct", "glow", "light", "red", "glass"
STUFF = {SHELL: ("shell", (0.60, 0.60, 0.585), 0, 1.0, "lacquer", 5.0, None), "seat": ("seam", (0.21, 0.215, 0.22), 0, 1.0, "lacquer", 5.0, None), "rubber": ("shell dark", (0.070, 0.075, 0.083), 0, 1.0, "lacquer", 5.0, None), LINE: ("line", (0.62, 0.36, 0.015), 0, 1.0, "lacquer", 5.0, None), LOWER: ("lower", (0.055, 0.057, 0.062), 0, 1.0, "lacquer", 4.0, None), DARK: ("composite", (0.020, 0.021, 0.023), 0, 0.75, None, 1, None),
         STEEL: ("gun steel", (0.33, 0.325, 0.32), 1, 0.62, "sheet", 2.6, None), MACHINE: ("machinery", (0.17, 0.17, 0.175), 1, 1.0, "machinery", 3.0, None), "bay": ("bay", (0.045, 0.047, 0.05), 0, 0.8, "sheet", 2.0, None),
         FIRE: ("fire", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (0.35, 0.62, 1.0, 26.0)), LAMP: ("lamp", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (1.0, 0.86, 0.66, 10.0)), RED: ("red lamp", (0.02, 0, 0), 0, 0.5, None, 1, (1.0, 0.07, 0.03, 14.0)), GLASS: ("canopy", (0.010, 0.013, 0.016), 0, 0.07, None, 1, None)}

things = []
add = things.extend
def both(new): add(new), add([mirrored(t) for t in new])

# ---- wings: slabs with clipped ends, bent down
def slab(root, tip, thick0, thick1, split_at=(), paint=None):
    b = bmesh.new(); st = b.faces.layers.int.new("strip")
    ring = []
    for (x, y, line), t in ((root, thick0), (tip, thick1)):
        ring.append([b.verts.new((x, y + s * (t if 0 < i < len(line) - 1 else t * 0.25), z)) for s in (1, -1) for i, z in enumerate(line)])
    n = len(root[2])
    for s in (0, 1):
        for i in range(n - 1):
            f = b.faces.new([ring[0][s * n + i], ring[0][s * n + i + 1], ring[1][s * n + i + 1], ring[1][s * n + i]]); f[st] = 100 * s + i
    for i in (0, n - 1):
        b.faces.new([ring[0][i], ring[1][i], ring[1][n + i], ring[0][n + i]])[st] = 999
    for r in ring:
        b.faces.new(r[:n] + r[n:][::-1])[st] = 999
    bmesh.ops.recalc_face_normals(b, faces=b.faces)
    if b.calc_volume(signed=True) < 0: bmesh.ops.reverse_faces(b, faces=b.faces)
    for q in split_at:
        bmesh.ops.bisect_plane(b, geom=list(b.verts) + list(b.edges) + list(b.faces), dist=1e-4, plane_co=q[0], plane_no=Vector(q[1]).normalized())
    plates(b, paint or (lambda k, m, nn: SHELL if k == 0 and m.x < 10.2 else LINE if k == 0 else LOWER), 0.016, 0.022, "seat")
    return thing(b)
# ---- the hull: a head, broad shoulders ahead, and from there it only gets narrower
rows = []
for z, c, sh, ch, lo, bottom, d in ((-15.0, (0.42, -0.42), (0.70, -0.55), (0.92, -0.74), 0.7, -1.05, (0.9, 0.7, 0.3)), (-11.8, (0.80, 0.42), (1.55, 0.10), (2.05, -0.45), 1.5, -1.25, (0, 0, 0)), (-7.4, (1.15, 1.45), (2.55, 0.82), (3.4, -0.32), 2.5, -1.60, (0, 0, 0)),
                                    (-2.6, (1.45, 2.02), (3.85, 1.25), (6.2, -0.10), 4.2, -1.85, (0, 0, 0)), (4.0, (1.45, 2.00), (3.9, 1.22), (6.0, -0.20), 4.2, -1.80, (0, 0, 0)), (10.0, (1.25, 1.55), (3.1, 0.95), (4.3, -0.18), 3.1, -1.30, (0, 0, 0)), (13.2, (1.0, 1.05), (2.3, 0.62), (3.2, -0.14), 2.3, -0.92, (0, 0, 0))):
    x, y = ch
    g = min(1.0, x / 3.0)
    rows.append((z, [(0, c[1], d[0]), (*c, d[0]), (*sh, d[1]), (x, y, d[2]), (x - 0.04, y - 0.22 * g, d[2]), (x - 0.50 * g, y - 0.25 * g, d[2]), (x - 0.50 * g, y - 0.44 * g, d[2]), (x - 0.18 * g, y - 0.48 * g, d[2]), (x - 0.26 * g, y - 0.68 * g, d[2]), (lo, bottom, d[2]), (0, bottom, d[2])]))
b = cage(rows)
for z, lean, k in ((-10.9 + 0.55 * 1.6, -0.55, {1, 2}), (-9.5 + 0.55 * 1.6, -0.55, {1, 2}), (11.6, 0, {1, 2}), (-4.9, -0.5, {1, 2}), (-0.4, -0.5, {1, 2}), (1.8, 0.4, {1, 2}), (6.8, -0.4, {1, 2}), (-4.6, 0, {0}), (0.8, 0, {0}), (7.0, 0, {0}), (-5, 0, {7}), (0.8, 0, {7}), (6.8, 0, {7}), (-9, 0, {8, 9}), (-4.4, 0, {8, 9}), (1.6, 0.2, {8, 9}), (7.4, 0, {8, 9})):
    split(b, (3.0, 0, z), Vector((lean, 0, 1)).normalized(), k)
split(b, (1.95, 0, 0), Vector((1, 0, 0)), {9})
split(b, (2.55, 0, -6), Vector((1, 0, -0.26)).normalized(), {1}, lambda m: -4.9 < m.z < 1.8)
def paint(k, m, n):
    if k == -1: return "rubber"
    if k in (0, 1, 2):
        q = m.z - 0.55 * (m.x - 1.4)
        if k in (1, 2) and -10.9 < q < -9.5: return "rubber"                    # the line below its eye
        return "rubber" if m.z > 11.6 and k > 0 else SHELL
    return "rubber" if k == 3 else DARK if k in (4, 5, 6) else LOWER
plates(b, paint, 0.017, 0.024, "seat")
hull = thing(b)
cut(hull, [loft([[(s * 2.02 + x, y, z) for x, y in chamfered(1.12, 0.72, 0.28, 0, -0.10)] for z in (11.6, 15)], "bay") for s in (1, -1)])
# ---- the wings of a falcon that dives: out from the shoulder, a bend, and then far back to a point
bars = lambda k, m, n: LOWER if k >= 100 else "rubber" if k in (2, 4) else SHELL
tips = lambda k, m, n: LOWER if k >= 100 else "rubber" if k in (2, 4) or m.x > 12.0 else SHELL
R0, R1, R2 = (-2.75, 0.6, 5.3, 5.9, 7.7, 9.9), (0.55, 2.4, 6.7, 7.3, 8.9, 10.6), (13.6, 13.9, 14.5, 14.8, 15.3, 15.9)
both([slab((5.7, -0.08, R0), (9.9, 0.92, R1), 0.42, 0.27, (((7.7, 0, 2), (1, 0, 0.10)),), bars)])
both([slab((9.9, 0.92, R1), (13.1, -0.55, R2), 0.27, 0.04, (((11.0, 0, 5), (1, 0, 0.22)), ((12.2, 0, 9), (1, 0, 0.22))), tips)])
# ---- a tail: one flat fan between and over the engines, with a notch
T0, T1, T2 = (9.0, 11.0, 13.8, 14.3, 15.2, 16.4), (9.4, 11.2, 14.4, 14.9, 15.9, 17.4), (12.4, 13.2, 14.9, 15.4, 16.3, 17.7)
both([slab((0.0, 1.16, T0), (1.35, 1.08, T1), 0.12, 0.10, (), bars), slab((1.35, 1.08, T1), (3.3, 0.80, T2), 0.10, 0.04, (), bars)])
# ---- where he sits: high in the head, below a brow
rows = [(-11.9, [(0, 0.50), (0.32, 0.50), (0.68, 0.32), (0.74, 0.05)]), (-10.3, [(0, 1.42), (0.46, 1.42), (0.92, 0.95), (0.98, 0.5)]), (-8.2, [(0, 2.18), (0.54, 2.18), (1.05, 1.55), (1.10, 1.0)]), (-6.4, [(0, 2.42), (0.56, 2.42), (1.05, 1.95), (1.14, 1.3)])]
c = cage(rows, (True, False)); plates(c, lambda k, m, n: (GLASS, -0.03) if k in (0, 1) else "rubber", 0.062, 0.02, LOWER); add([thing(c)])
rows = [(-6.9, [(0, 2.56), (0.66, 2.56), (1.20, 2.05), (1.28, 1.3)]), (-4.6, [(0, 2.68), (0.72, 2.68), (1.30, 2.18), (1.42, 1.5)]), (0.6, [(0, 2.62), (0.66, 2.62), (1.15, 2.25), (1.3, 1.8)]), (6.4, [(0, 2.25), (0.46, 2.25), (0.85, 2.05), (0.95, 1.7)])]
c = cage(rows); split(c, (0, 0, -2.2), Vector((0, 0, 1)), {0, 1}); split(c, (0, 0, 3.4), Vector((0, 0, 1)), {0, 1})
plates(c, lambda k, m, n: LINE if k == 0 and m.z < -5 else "rubber" if k == 0 and m.z > 3.4 else SHELL, 0.016, 0.022, "seat"); add([thing(c)])
both([block([(-9.6, [(1.02, 1.30), (1.16, 1.22), (1.16, 1.10), (0.98, 1.12)]), (-6.6, [(1.02, 2.24), (1.46, 2.02), (1.50, 1.82), (1.06, 1.95)])], SHELL, 0.012, 0.014, "seat")])        # the brow
# ---- engines, below the roof of the stern: long and slim, two mouths each
def engine(x0, y0=-0.10):
    out = [block([(10.6, chamfered(1.02, 0.62, 0.24, x0, y0)), (14.4, chamfered(0.98, 0.58, 0.22, x0, y0)), (15.6, chamfered(0.82, 0.46, 0.18, x0, y0))], LOWER, 0.014, 0.018, names={7: STEEL}, caps=False)]
    out += [loft([[(x, y, z) for x, y in chamfered(w, h, 0.15, x0, y0)] for z, w, h in ((15.5, 0.76, 0.40), (16.1, 0.70, 0.36))], STEEL, caps=False), loft([[(x, y, z) for x, y in chamfered(w, h, 0.14, x0, y0)][::-1] for z, w, h in ((14.2, 0.52, 0.22), (16.1, 0.66, 0.32))], DARK, caps=False)]
    r = [chamfered(0.70, 0.36, 0.15, x0, y0), chamfered(0.66, 0.32, 0.14, x0, y0)]
    out += [body([(x, y, 16.1) for q in r for x, y in q], [(i, (i + 1) % 8, 8 + (i + 1) % 8, 8 + i) for i in range(8)], STEEL, outward=False), box((x0, y0, 14.3), (1.0, 0.42, 0.06), FIRE), box((x0, y0, 15.55), (1.5, 0.8, 0.05), DARK)]
    return out + [box((x0 + dx, y0, 15.2), (0.045, 0.58, 0.8), STEEL) for dx in (-0.36, -0.12, 0.12, 0.36)]
both(engine(2.02))
# cowls over them, from a mouth behind the shoulder to the stern
both([block([(2.9, [(3.10, 1.50), (3.22, 1.42), (3.28, 1.2), (3.2, 1.0), (1.75, 1.0), (1.66, 1.3), (1.70, 1.92), (1.85, 1.98)]), (4.3, [(3.18, 1.90), (3.36, 1.74), (3.42, 1.2), (3.3, 1.0), (1.7, 1.0), (1.55, 1.4), (1.60, 2.26), (1.78, 2.36)]),
             (8.6, [(3.0, 1.70), (3.18, 1.55), (3.24, 1.0), (3.1, 0.8), (1.6, 0.8), (1.45, 1.2), (1.50, 2.02), (1.68, 2.12)]), (13.6, [(2.70, 1.04), (2.85, 0.94), (2.90, 0.7), (2.8, 0.5), (1.4, 0.5), (1.30, 0.7), (1.32, 1.10), (1.45, 1.18)])], SHELL, 0.015, 0.022, "seat", names={1: "rubber", 2: "rubber"})])
# mouths for air below the shoulders, and their light: slots in the edge
# ---- small things, in few places
def port(p, n, r=0.17):
    m = Vector(n).to_track_quat("Z", "Y").to_matrix().to_4x4(); m.translation = Vector(p)
    return [moved(lathe([(0.30 * r, -0.06), (0.62 * r, 0.0), (0.72 * r, 0.05), (r, 0.05), (1.12 * r, 0.0), (1.12 * r, -0.08)], 20, (0, 0, 0), STEEL), m), moved(lathe([(0, -0.05), (0.32 * r, -0.05)], 12, (0, 0, 0), DARK), m)]
def slats(p, n, along, many, long_, step):
    z = Vector(n).normalized(); x = Vector(along).normalized(); y = z.cross(x).normalized(); x = y.cross(z)
    m = Matrix((x, y, z)).transposed().to_4x4(); m.translation = Vector(p)
    return [moved(box((0, 0, 0.0), (many * step + 0.16, long_ + 0.16, 0.05), DARK, 0.01), m)] + [moved(box(((k - (many - 1) / 2) * step, 0, 0.03), (step * 0.45, long_, 0.07), STEEL, 0.01), m) for k in range(many)]

# ---- bays: two guns in its breast, where a falcon has its claws; a laser in each shoulder; missiles between the guns
LW, LL, LD, MW, ML, MD, GW, GL, GD = 1.0, 2.75, 0.92, 1.25, 2.6, 0.62, 0.92, 4.15, 0.98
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
add([hull]); both([*rim(LASERS, LW, LL), *rim(GUNS, GW, GL)]); add(rim(MISSILES, MW, ML))
new = []
new += port((1.28, 0.02, -12.6), (0.45, 0.85, -0.3), 0.12) + port((4.7, 0.80, -2.2), (0.45, 0.88, -0.1), 0.15) + port((3.9, 0.62, 8.6), (0.35, 0.93, 0.1), 0.14)
new += slats((2.46, 1.95, 3.6), (0.30, 0.91, -0.28), (0, 0.29, 0.957), 4, 1.05, 0.21) + slats((2.42, 2.02, 6.2), (0.31, 0.95, 0.055), (0, -0.057, 1), 8, 0.95, 0.24)
new += slats((1.12, 2.38, -3.4), (0.62, 0.78, 0), (0, 0, 1), 5, 0.36, 0.17)
new += [box((0.60, -0.80, -14.72), (0.34, 0.09, 0.2), LAMP, 0.02), box((13.13, -0.55, 14.8), (0.05, 0.08, 0.7), RED, 0.02), moved(box((0, 0, 0), (0.12, 0.08, 0.9), LAMP, 0.02), Matrix.Translation((9.93, 0.92, 0.75)) @ Matrix.Rotation(math.radians(-20), 4, 'Y'))]
both(new)

# ---------------------------------------------------------------- weapons, each in its own frame: the bore along -z
def laser():
    """A heavy laser on a gimbal, 2.1 m. The middle is what it turns around."""
    out = [block([(-1.05, chamfered(0.13, 0.13, 0.05)), (-0.80, chamfered(0.19, 0.18, 0.06)), (0.35, chamfered(0.22, 0.20, 0.07)), (0.80, chamfered(0.16, 0.15, 0.05))], LOWER, 0.012, 0.014)]
    out += [lathe([(0.09, -1.02), (0.12, -1.13), (0.10, -1.13), (0.07, -1.06), (0, -1.06)], 20, (0, 0, 0), STEEL), lathe([(0, -1.075), (0.07, -1.075)], 16, (0, 0, 0), GLASS)]
    out += [box((0, 0.20, -0.45 + 0.13 * k), (0.26, 0.05, 0.06), STEEL, 0.01) for k in range(6)]
    out += [box((s * 0.26, -0.02, 0.05), (0.07, 0.24, 0.34), STEEL, 0.02) for s in (1, -1)]
    return out
def lift(high):
    """What it stands on: a plate, a column with a ram at each side."""
    return [box((0, -high + 0.03, 0.05), (0.66, 0.06, 0.70), LOWER, 0.01), lathe([(0, -0.02), (0.10, -0.02), (0.10, high * 0.5), (0.14, high * 0.5), (0.14, high - 0.05)], 16, (0, 0, 0), STEEL)]
def big_gun(long_, r=0.25, house=1.9):
    """The heavy gun: a housing, a jacket, a barrel. Its origin is the front of the housing; the muzzle is long_ ahead."""
    out = [block([(0.0, chamfered(0.24, 0.24, 0.08)), (0.20, chamfered(0.33, 0.30, 0.11)), (house - 0.25, chamfered(0.33, 0.30, 0.11)), (house, chamfered(0.24, 0.22, 0.08))], LOWER, 0.014, 0.018)]
    out += [lathe([(r + 0.07, 0.05), (r + 0.07, -0.42 * long_), (r + 0.02, -0.44 * long_), (r - 0.05, -0.44 * long_)], 32, (0, 0, 0), STEEL)]
    out += [lathe([(r + 0.075, z), (r + 0.115, z - 0.03), (r + 0.115, z - 0.13), (r + 0.075, z - 0.16)], 32, (0, 0, 0), DARK) for z in np.arange(-0.16, -0.40 * long_, -0.24)]
    out += [lathe([(r - 0.045, -0.40 * long_), (r - 0.06, -long_ + 0.55), (0.12, -long_ + 0.55), (0.12, -long_ + 1.2), (0, -long_ + 1.2)], 32, (0, 0, 0), STEEL)]
    out += [lathe([(r - 0.055, -long_ + 0.62), (r + 0.03, -long_ + 0.56), (r + 0.03, -long_ + 0.02), (r, -long_), (0.12, -long_), (0.12, -long_ + 0.7)], 32, (0, 0, 0), STEEL)]
    out += [box((s * (r + 0.02), 0, -long_ + z), (0.05, 0.20, 0.11), DARK, 0.01) for s in (1, -1) for z in (0.17, 0.36)]
    out += [box((s * 0.335, 0.02, house / 2), (0.05, 0.12, house * 0.6), STEEL, 0.01) for s in (1, -1)]
    return out
def rack():
    """Four missiles side by side, 2.3 m, that come down out of the hull."""
    out = [box((0, 0.10, 0), (1.02, 0.07, 1.9), LOWER, 0.01)]
    for x in (-0.375, -0.125, 0.125, 0.375):
        out += [lathe([(0, -1.12), (0.05, -1.04), (0.085, -0.88), (0.085, 0.95), (0.06, 1.05), (0, 1.05)], 16, (x, -0.04, 0), SHELL), lathe([(0.087, -0.55), (0.087, -0.45)], 16, (x, -0.04, 0), LINE)]
    return out

# ---------------------------------------------------------------- written: every part a mesh, and where it is in three states
for o in things: o.data.validate()
file, out = File(), Materials()
for k, what in STUFF.items(): out.stuff(k, (f"gyrfalcon {what[0]}", *what[1:]), "hull", "hull")
parts = {"hull": things}
nodes = {"shut": [("hull", Matrix())], "open": [("hull", Matrix())], "armed": [("hull", Matrix())]}
R = lambda a, axis: Matrix.Rotation(math.radians(a), 4, axis)
T = lambda x, y, z: Matrix.Translation((x, y, z))
def doors(name, m, wide, long_, opens, stuff=SHELL):
    for side, n in ((1, "right"), (-1, "left")):
        parts[f"{name}_{n}"] = parts.get(f"{name}_{n}") or door(side, wide, long_, stuff)
        for how, a in (("shut", 0), ("open", opens), ("armed", opens)):
            nodes[how].append((f"{name}_{n}", m @ T(side * wide / 2, 0.0, 0) @ R(-side * a, "Z")))
def lies(name, make, m, shut, armed):
    """A part: how to make it, the frame it belongs to, where it is there while the doors are shut and when it is out."""
    if name not in parts: parts[name] = make()
    for how in ("shut", "open"): nodes[how].append((name, m @ shut))
    nodes["armed"].append((name, m @ armed))

SIDE = Matrix.Diagonal((-1, 1, 1, 1))
GUN_LONG = 2.3
for s, name in ((1, "right"), (-1, "left")):
    L = LASERS if s > 0 else frame_at(SIDE @ LASERS.translation, SIDE @ LASERS.col[1].to_3d())
    G = frame_at((s * 3.05, -1.86, -1.6), (0, -1, 0), (-1, 0, 0))
    doors("laser_door", L, LW, LL, 118), doors("gun_door", G, GW, GL, 100, LOWER)
    lies("laser", laser, L, T(0, -0.42, 0.05), T(0, 0.60, 0.05) @ (L.to_3x3().inverted() @ Matrix.Identity(3)).to_4x4())
    lies("laser_lift", lambda: lift(0.6), L, T(0, -0.44, 0) @ Matrix.Diagonal((0.9, 0.7, 1, 1)), T(0, 0.55, 0) @ Matrix.Diagonal((0.9, 1.7, 1, 1)))
    lies("gun", lambda: big_gun(GUN_LONG, 0.135, 1.45), G, T(0, -0.51, 0.42) @ R(180, "Z"), T(0, 0.46, -0.35) @ R(180, "Z"))
    lies("gun_lift", lambda: lift(0.6), G, T(0, -0.52, 0.9) @ Matrix.Diagonal((0.8, 0.6, 0.7, 1)), T(0, 0.44, 0.35) @ Matrix.Diagonal((0.8, 1.5, 0.7, 1)))
M = frame_at((0, -1.84, 2.4), (0, -1, 0), (-1, 0, 0))
doors("missile_door", M, MW, ML, 100, LOWER)
lies("rack", rack, M, T(0, -0.32, 0) @ R(180, "Z"), T(0, 0.42, 0) @ R(180, "Z"))
fits("laser", parts["laser"], T(0, -0.42, 0.05), LW, LL, LD), fits("gun", parts["gun"], T(0, -0.51, 0.42) @ R(180, "Z"), GW, GL, GD), fits("missiles", parts["rack"], T(0, -0.32, 0) @ R(180, "Z"), MW, ML, MD)
for n, t in parts.items():
    for o in t: o.data.validate()
    file.mesh(n, primitives_of(file, t, [], out.numbers, STUFF, limit=20))
names = [m["name"] for m in file.meshes]
import json
for how, all_ in nodes.items():
    file.nodes = [{"name": n, "mesh": names.index(n), "matrix": [round(m[r][c], 6) for c in range(4) for r in range(4)]} for n, m in all_]
    write(file, out, "out/gyr", "bodyG_" + how, "facets.py")
