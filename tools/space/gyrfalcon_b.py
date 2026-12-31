import math, os, sys
import bpy, bmesh, numpy as np
from mathutils import Matrix, Vector
sys.path.insert(0, os.path.join(os.getcwd(), "tools/space"))
from facets import *
from shapes import body, box, cut, lathe, loft, mirrored, moved, pipe
from tiled import File, Materials, primitives_of, write
SHELL, LINE, LOWER, DARK, STEEL, MACHINE, FIRE, LAMP, RED, GLASS = "paint", "orange", "metal", "dark", "steel", "duct", "glow", "light", "red", "glass"
STUFF = {SHELL: ("shell", (0.090, 0.118, 0.098), 0, 1.0, "lacquer", 5.0, None), "rubber": ("shell dark", (0.040, 0.050, 0.044), 0, 1.0, "lacquer", 5.0, None), LINE: ("line", (0.60, 0.50, 0.30), 0, 1.0, "lacquer", 5.0, None), LOWER: ("lower", (0.055, 0.057, 0.062), 0, 1.0, "lacquer", 4.0, None), DARK: ("composite", (0.020, 0.021, 0.023), 0, 0.75, None, 1, None),
         STEEL: ("gun steel", (0.33, 0.325, 0.32), 1, 0.62, "sheet", 2.6, None), MACHINE: ("machinery", (0.17, 0.17, 0.175), 1, 1.0, "machinery", 3.0, None), "bay": ("bay", (0.045, 0.047, 0.05), 0, 0.8, "sheet", 2.0, None),
         FIRE: ("fire", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (0.35, 0.62, 1.0, 26.0)), LAMP: ("lamp", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (1.0, 0.86, 0.66, 10.0)), RED: ("red lamp", (0.02, 0, 0), 0, 0.5, None, 1, (1.0, 0.07, 0.03, 14.0)), GLASS: ("canopy", (0.010, 0.013, 0.016), 0, 0.07, None, 1, None)}

things = []
add = things.extend
def both(new): add(new), add([mirrored(t) for t in new])

# ---- wings: slabs with clipped ends, bent down
def slab(root, tip, thick0, thick1, split_at=()):
    b = bmesh.new(); st = b.faces.layers.int.new("strip")
    ring = []
    for (x, y, line), t in ((root, thick0), (tip, thick1)):
        ring.append([b.verts.new((x, y + s * (t if 0 < i < len(line) - 1 else t * 0.25), z)) for s in (1, -1) for i, z in enumerate(line)])
    n = len(root[2])
    for s in (0, 1):
        for i in range(n - 1):
            f = b.faces.new([ring[0][s * n + i], ring[0][s * n + i + 1], ring[1][s * n + i + 1], ring[1][s * n + i]]); f[st] = s
    for i in (0, n - 1):
        b.faces.new([ring[0][i], ring[1][i], ring[1][n + i], ring[0][n + i]])[st] = 2
    for r in ring:
        b.faces.new(r[:n] + r[n:][::-1])[st] = 2
    bmesh.ops.recalc_face_normals(b, faces=b.faces)
    if b.calc_volume(signed=True) < 0: bmesh.ops.reverse_faces(b, faces=b.faces)
    for q in split_at:
        bmesh.ops.bisect_plane(b, geom=list(b.verts) + list(b.edges) + list(b.faces), dist=1e-4, plane_co=q[0], plane_no=Vector(q[1]).normalized())
    plates(b, lambda k, m, nn: SHELL if k == 0 and m.x < 10.2 else LINE if k == 0 else LOWER, 0.016, 0.022, "rubber")
    return thing(b)
# ---- the hull: high, with a sloped face
rows = []
for z, c, sh, ch, lo, bottom, d in ((-10.4, (2.3, -0.05), (3.3, -0.22), (3.8, -0.55), 3.0, -1.45, (0.35, 0.25, 0.1)), (-3.8, (2.55, 2.45), (4.3, 1.30), (5.3, -0.40), 4.3, -2.05, (0, 0, 0)), (3.2, (2.6, 2.75), (4.7, 1.55), (6.0, -0.42), 4.9, -2.35, (0, 0, 0)),
                                    (8.6, (2.3, 2.35), (4.3, 1.35), (5.5, -0.38), 4.5, -2.05, (0, 0, 0)), (11.6, (1.8, 1.30), (3.4, 0.75), (4.5, -0.35), 3.7, -1.45, (0, 0, 0))):
    x, y = ch
    rows.append((z, [(0, c[1], d[0]), (*c, d[0]), (*sh, d[1]), (x, y, d[2]), (x - 0.05, y - 0.26, d[2]), (x - 0.55, y - 0.30, d[2]), (x - 0.55, y - 0.52, d[2]), (x - 0.16, y - 0.56, d[2]), (x - 0.24, y - 0.80, d[2]), (lo, bottom, 0.6 if z < -10 else 0), (0, bottom, 0.6 if z < -10 else 0)]))
b = cage(rows)
for z, lean, k in ((-7.6, 0.30, {1, 2}), (-1.2, -0.30, {1, 2}), (-0.6, 0, {0}), (5.6, 0, {0}), (1.6, 0.30, {1, 2}), (6.0, -0.30, {1, 2}), (-6.6, 0, {7}), (0.2, 0, {7}), (6, 0, {7}), (-5, 0, {8, 9}), (1.0, 0, {8, 9}), (6.8, 0.2, {8, 9})):
    split(b, (4.0, 0, z), Vector((lean, 0, 1)).normalized(), k)
split(b, (0.9, 0, 0), Vector((1, 0, 0)), {0}, lambda m: m.z < -4 or m.z > 3)
def paint(k, m, n):
    if k == -1: return "rubber"
    if k in (0, 1, 2): return "rubber" if k == 0 and m.z > 5.6 and m.x < 0.9 or k == 1 and 3.0 < m.z < 6 else LINE if k == 2 and -1.2 < m.z < 1.6 and False else SHELL
    return "rubber" if k == 3 else DARK if k in (4, 5, 6) else LOWER
plates(b, paint, 0.018, 0.026, "rubber")
hull = thing(b)
cut(hull, [loft([[(x, y, z) for x, y in chamfered(3.0, 0.78, 0.35, 0, -0.35)] for z in (9.6, 13)], "bay"), loft([[(x - 2.75 if False else x, y, z) for x, y in ((-3.75, 0.6), (-1.75, 0.6), (-1.65, 4), (-3.85, 4))] for z in (-7.9, -2.0)], "bay")])
add([hull])
# ---- its nose: what sees and measures, in a slot below the sloped face
add([box((0, -0.93, -10.02), (3.0, 0.40, 0.10), DARK, 0.02), box((0, -0.93, -10.10), (0.70, 0.30, 0.12), STEEL, 0.05), box((0, -0.93, -10.17), (0.52, 0.18, 0.03), GLASS)])
both([box((0.62 + 0.24 * k, -0.93, -10.09), (0.12, 0.30, 0.10), STEEL, 0.02) for k in range(3)])
# the sloped face: armour laid on it in steps, a stripe, a grille
F = frame_at((0.10, 1.32, -6.75), (0, 0.930, -0.368))
for x, z, w, l, h, stuff in ((-0.62, -0.95, 1.08, 2.55, 0.13, SHELL), (0.62, -0.95, 1.08, 2.55, 0.13, SHELL), (0, 1.45, 2.32, 1.55, 0.20, SHELL), (0, 0.50, 2.32, 0.22, 0.135, LINE), (0, 2.60, 1.70, 0.55, 0.10, "rubber")):
    add([moved(block([(z - l / 2, [(x + a, b) for a, b in ((w / 2 - 0.07, h), (w / 2, h - 0.07), (w / 2, -0.12), (-w / 2, -0.12), (-w / 2, h - 0.07), (-w / 2 + 0.07, h))]), (z + l / 2, [(x + a, b) for a, b in ((w / 2 - 0.07, h), (w / 2, h - 0.07), (w / 2, -0.12), (-w / 2, -0.12), (-w / 2, h - 0.07), (-w / 2 + 0.07, h))])], stuff, 0.014, 0.012, "rubber"), F)])
add([moved(box((0.62 + 0.17 * k - 0.34, 0.215, 1.45), (0.07, 0.05, 0.9), DARK, 0.01), F) for k in range(5)])
add([moved(lathe([(0.10, 0), (0.17, 0.02), (0.17, 0.05), (0.06, 0.05)], 16, (0, 0, 0), STEEL), F @ Matrix.Translation((x, 0.20, 1.95)) @ Matrix.Rotation(-math.pi / 2, 4, "X")) for x in (-0.9, -0.5)])
# ---- he sits left of the gun, high in the sloped face
rows = [(-8.0, [(0, 0.95), (0.50, 0.95), (0.88, 0.70), (0.92, 0.45)]), (-6.6, [(0, 2.05), (0.62, 2.05), (1.02, 1.35), (1.06, 0.8)]), (-4.4, [(0, 3.02), (0.66, 3.02), (1.10, 2.25), (1.12, 1.5)]), (-2.9, [(0, 3.10), (0.66, 3.10), (1.06, 2.5), (1.12, 1.9)])]
c = cage(rows, (True, False)); plates(c, lambda k, m, n: (GLASS, -0.035) if k in (0, 1) else "rubber", 0.075, 0.02, LOWER); add([moved(thing(c), Matrix.Translation((-2.75, 0, 0)))])
rows = [(-3.0, [(0, 3.20), (0.76, 3.20), (1.20, 2.55), (1.24, 1.8)]), (-1.0, [(0, 3.28), (0.82, 3.28), (1.30, 2.6), (1.4, 1.8)]), (3.4, [(0, 2.80), (0.70, 2.80), (1.15, 2.6), (1.3, 1.9)])]
c = cage(rows); split(c, (0, 0, 0.6), Vector((0, 0, 1)), {0, 1}); plates(c, lambda k, m, n: LINE if k == 0 and m.z < -1 else SHELL, 0.016, 0.022, "rubber"); add([moved(thing(c), Matrix.Translation((-2.75, 0, 0)))])
# at the right, what loads the gun: a drum under armour
hump = block([(-6.2, chamfered(0.80, 0.30, 0.15, 2.55, 1.62)), (-4.5, chamfered(1.10, 0.62, 0.28, 2.55, 2.43)), (1.6, chamfered(1.10, 0.62, 0.28, 2.55, 2.43)), (3.4, chamfered(0.8, 0.35, 0.2, 2.55, 2.45))], SHELL, 0.017, 0.024, "rubber", names={1: "rubber", 5: "rubber"})
LW, LL, LD, MW, ML, MD, GW, GL, GD = 1.10, 2.75, 1.05, 1.25, 2.6, 0.62, 1.10, 5.45, 1.05
GUN = frame_at((2.55, 3.072, -1.45), (0, 1, 0))
for q in (hump, hull): cut(q, hole(GUN, GW, GL, GD))
add([hump, *rim(GUN, GW, GL)])
# ---- engines: pods as large as cars, on thick arms
def pod(x0, y0):
    out = [block([(0.6, chamfered(0.95, 0.75, 0.35, x0, y0 - 0.15)), (2.6, chamfered(1.35, 1.25, 0.45, x0, y0)), (9.6, chamfered(1.35, 1.25, 0.45, x0, y0)), (11.4, chamfered(1.18, 1.02, 0.40, x0, y0))], SHELL, 0.017, 0.026, "rubber", names={3: LOWER, 4: LOWER, 2: LOWER, 5: LOWER, 1: "rubber"})]
    L, M = frame_at((x0, 1.02, 4.3), (0, 1, 0)), frame_at((x0, -1.52, 6.4), (0, -1, 0), (-1, 0, 0))
    cut(out[0], [hole(L, LW, LL, LD), hole(M, MW, ML, MD)])
    out += [*rim(L, LW, LL), *rim(M, MW, ML)]
    for dy in (-0.48, 0.48):
        out += [loft([[(x, y, z) for x, y in chamfered(w, h, 0.14, x0, y0 + dy)] for z, w, h in ((11.35, 1.02, 0.40), (12.1, 0.96, 0.36))], STEEL, caps=False), loft([[(x, y, z) for x, y in chamfered(w, h, 0.13, x0, y0 + dy)][::-1] for z, w, h in ((10.6, 0.80, 0.24), (12.1, 0.92, 0.32))], DARK, caps=False)]
        ring = [chamfered(0.96, 0.36, 0.14, x0, y0 + dy), chamfered(0.92, 0.32, 0.13, x0, y0 + dy)]
        out += [body([(x, y, 12.1) for r in ring for x, y in r], [(i, (i + 1) % 8, 8 + (i + 1) % 8, 8 + i) for i in range(8)], STEEL, outward=False), box((x0, y0 + dy, 10.7), (1.6, 0.44, 0.06), FIRE)]
        out += [box((x0 + dx, y0 + dy, 11.3), (0.05, 0.60, 0.8), STEEL) for dx in (-0.55, -0.18, 0.18, 0.55)]
    return out + [box((x0, y0, 11.36), (2.1, 1.8, 0.06), DARK)]
both(pod(8.3, -0.25))
# the stern: radiators in a dark mouth, a third engine between them
add([box((s * (1.25 + 0.27 * k), -0.35, 10.7), (0.06, 1.25, 1.6), STEEL) for s in (1, -1) for k in range(6)])
add([loft([[(x, y, z) for x, y in chamfered(w, h, 0.18, 0, -0.35)] for z, w, h in ((9.6, 0.95, 0.66), (12.0, 0.86, 0.58))], STEEL, caps=False), loft([[(x, y, z) for x, y in chamfered(w, h, 0.16, 0, -0.35)][::-1] for z, w, h in ((10.4, 0.70, 0.42), (12.0, 0.82, 0.54))], DARK, caps=False), box((0, -0.35, 10.5), (1.35, 0.8, 0.06), FIRE)])
add([box((dx, -0.35, 11.2), (0.05, 1.0, 0.8), STEEL) for dx in (-0.45, 0, 0.45)])
b = cage([(6.2, [(0, 2.66), (1.5, 2.66), (1.7, 2.45), (1.7, 2.0)]), (8.8, [(0, 2.78), (1.45, 2.78), (1.7, 2.5), (1.7, 1.8)]), (12.3, [(0, 1.42), (1.2, 1.42), (1.45, 1.2), (1.45, 0.7)])])
plates(b, lambda k, m, n: LINE if k == 0 and m.z > 10 and False else "rubber" if k < 1 and m.z < 8 else SHELL, 0.017, 0.024, "rubber"); add([thing(b)])
both([slab((4.6, 0.05, (0.4, 2.0, 7.0, 8.8)), (7.2, -0.15, (2.4, 3.4, 7.4, 8.4)), 0.55, 0.42)])
both([slab((9.15, 0.85, (6.2, 7.0, 9.4, 10.2)), (10.8, 2.9, (8.6, 9.0, 10.4, 10.9)), 0.16, 0.07, (((10.2, 0, 8), (1, 0.6, 0)),))])
# ---- small things, in few places
def port(p, n, r=0.17):
    m = Vector(n).to_track_quat("Z", "Y").to_matrix().to_4x4(); m.translation = Vector(p)
    return [moved(lathe([(0.30 * r, -0.06), (0.62 * r, 0.0), (0.72 * r, 0.05), (r, 0.05), (1.12 * r, 0.0), (1.12 * r, -0.08)], 20, (0, 0, 0), STEEL), m), moved(lathe([(0, -0.05), (0.32 * r, -0.05)], 12, (0, 0, 0), DARK), m)]
def slats(p, n, along, many, long_, step):
    z = Vector(n).normalized(); x = Vector(along).normalized(); y = z.cross(x).normalized(); x = y.cross(z)
    m = Matrix((x, y, z)).transposed().to_4x4(); m.translation = Vector(p)
    return [moved(box((0, 0, 0.0), (many * step + 0.16, long_ + 0.16, 0.05), DARK, 0.01), m)] + [moved(box(((k - (many - 1) / 2) * step, 0, 0.03), (step * 0.45, long_, 0.07), STEEL, 0.01), m) for k in range(many)]
new = []
new += slats((8.3, 0.66, 1.55), (0, 0.913, -0.408), (0, 0.408, 0.913), 6, 1.35, 0.21) + slats((8.3, 1.04, 7.6), (0, 1, 0), (0, 0, 1), 7, 1.2, 0.24)
new += port((3.75, 1.72, 4.6), (0.5, 0.86, 0)) + port((9.68, -0.25, 4.0), (1, 0, 0), 0.22) + port((3.0, 0.42, -9.0), (0.2, 0.9, -0.36))
new += [box((3.05, -0.80, -10.25), (0.9, 0.16, 0.2), LAMP, 0.02), box((10.82, 2.9, 9.8), (0.05, 0.12, 0.5), RED, 0.02)]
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
def big_gun(long_, r=0.25, brake=True):
    """The heavy gun: a housing, a jacket, a barrel. Its origin is the front of the housing; the muzzle is long_ ahead."""
    out = [block([(0.0, chamfered(0.24, 0.24, 0.08)), (0.20, chamfered(0.33, 0.30, 0.11)), (1.65, chamfered(0.33, 0.30, 0.11)), (1.90, chamfered(0.24, 0.22, 0.08))], LOWER, 0.014, 0.018)]
    out += [lathe([(r + 0.07, 0.05), (r + 0.07, -0.42 * long_), (r + 0.02, -0.44 * long_), (r - 0.05, -0.44 * long_)], 32, (0, 0, 0), STEEL)]
    out += [lathe([(r + 0.075, z), (r + 0.115, z - 0.03), (r + 0.115, z - 0.13), (r + 0.075, z - 0.16)], 32, (0, 0, 0), DARK) for z in np.arange(-0.16, -0.40 * long_, -0.24)]
    out += [lathe([(r - 0.045, -0.40 * long_), (r - 0.06, -long_ + 0.55), (0.12, -long_ + 0.55), (0.12, -long_ + 1.2), (0, -long_ + 1.2)], 32, (0, 0, 0), STEEL)]
    out += [lathe([(r - 0.055, -long_ + 0.62), (r + 0.03, -long_ + 0.56), (r + 0.03, -long_ + 0.02), (r, -long_), (0.12, -long_), (0.12, -long_ + 0.7)], 32, (0, 0, 0), STEEL)]
    out += [box((s * (r + 0.02), 0, -long_ + z), (0.05, 0.20, 0.11), DARK, 0.01) for s in (1, -1) for z in (0.17, 0.36)]
    out += [box((s * 0.335, 0.02, 0.9), (0.05, 0.12, 1.2), STEEL, 0.01) for s in (1, -1)]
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
for s, name in ((1, "right"), (-1, "left")):
    L = frame_at((s * 8.3, 1.02, 4.3), (0, 1, 0))
    M = frame_at((s * 8.3, -1.52, 6.4), (0, -1, 0), (-1, 0, 0))
    doors("laser_door", L, LW, LL, 118), doors("missile_door", M, MW, ML, 100, LOWER)
    lies("laser", laser, L, T(0, -0.42, 0.05), T(0, 0.62, 0.05))
    lies("laser_lift", lambda: lift(0.6), L, T(0, -0.44, 0) @ Matrix.Diagonal((1, 0.75, 1, 1)), T(0, 0.55, 0) @ Matrix.Diagonal((1, 1.75, 1, 1)))
    lies("rack", rack, M, T(0, -0.32, 0) @ R(180, "Z"), T(0, 0.42, 0) @ R(180, "Z"))
fits("laser", parts["laser"], T(0, -0.42, 0.05), LW, LL, LD), fits("missiles", parts["rack"], T(0, -0.32, 0) @ R(180, "Z"), MW, ML, MD)
# the big one lies on the roof, beside him: it comes up, slides ahead a little and locks
GUN_LONG = 3.2
doors("gun_door", GUN, GW, GL, 112)
lies("gun", lambda: big_gun(GUN_LONG, 0.19), GUN, T(0, -0.50, 0.65), T(0, 0.52, -0.35))
fits("gun", parts["gun"], T(0, -0.50, 0.65), GW, GL, GD)
for k, z in enumerate((-0.2, 0.9)):
    lies(f"gun_lift{k}", lambda: lift(0.6), GUN, T(0, -0.52, z) @ Matrix.Diagonal((0.9, 0.7, 0.6, 1)), T(0, 0.46, z) @ Matrix.Diagonal((0.9, 1.65, 0.6, 1)))
for n, t in parts.items():
    for o in t: o.data.validate()
    file.mesh(n, primitives_of(file, t, [], out.numbers, STUFF, limit=20))
names = [m["name"] for m in file.meshes]
import json
for how, all_ in nodes.items():
    file.nodes = [{"name": n, "mesh": names.index(n), "matrix": [round(m[r][c], 6) for c in range(4) for r in range(4)]} for n, m in all_]
    write(file, out, "out/gyr", "bodyB_" + how, "facets.py")
