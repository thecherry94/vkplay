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
cut(hull, [loft([[(x, y, z) for x, y in chamfered(1.35, 1.25, 0.45, 0, 0.50)] for z in (-13, -3.2)], "bay"), loft([[(x, y, z) for x, y in chamfered(3.0, 0.78, 0.35, 0, -0.35)] for z in (9.6, 13)], "bay"), loft([[(x - 2.75 if False else x, y, z) for x, y in ((-3.75, 0.6), (-1.75, 0.6), (-1.65, 4), (-3.85, 4))] for z in (-7.9, -2.0)], "bay")])
add([hull])
# ---- the gun: a mantlet in the sloped face, a thick jacket, the barrel
gun = [block([(-8.9, chamfered(0.80, 0.78, 0.30)), (-7.2, chamfered(1.18, 1.12, 0.42)), (-3.6, chamfered(1.18, 1.12, 0.42))], SHELL, 0.017, 0.026, "rubber", names={0: "rubber", 4: "rubber"})]
gun += [lathe([(0.66, -8.7), (0.66, -11.3), (0.74, -11.4), (0.74, -11.9), (0.60, -12.0), (0.46, -12.0), (0.46, -8.7)], 40, (0, 0, 0), STEEL), lathe([(0.42, -11.6), (0.42, -14.6), (0.28, -14.6), (0.28, -11.6)], 36, (0, 0, 0), STEEL), lathe([(0, -12.6), (0.29, -12.6)], 24, (0, 0, 0), DARK)]
gun += [lathe([(0.67, z), (0.78, z - 0.05), (0.78, z - 0.30), (0.67, z - 0.35)], 40, (0, 0, 0), DARK) for z in (-9.3, -9.9, -10.5)]
gun += [block([(-14.75, chamfered(0.62, 0.50, 0.2)), (-14.55, chamfered(0.72, 0.58, 0.22)), (-13.4, chamfered(0.72, 0.58, 0.22)), (-13.2, chamfered(0.50, 0.46, 0.18))], STEEL, 0.02, 0.02)]
gun += [box((x, 0, z), (0.14, 0.62, 0.26), DARK, 0.03) for x in (0.72, -0.72) for z in (-14.2, -13.75)] + [lathe([(0, -14.80), (0.30, -14.80)], 24, (0, 0, 0), DARK), lathe([(0.30, -14.78), (0.44, -14.86), (0.46, -14.78)], 28, (0, 0, 0), STEEL)]
add([moved(t, Matrix.Translation((0, 0.50, 0))) for t in gun])
both([pipe([(1.22, 1.35, -3.6), (0.98, 1.10, -7.0), (0.62, 0.98, -10.9)], 0.13, STEEL, 12, 0.5)])
# ---- he sits left of the gun, high in the sloped face
rows = [(-8.0, [(0, 0.95), (0.50, 0.95), (0.88, 0.70), (0.92, 0.45)]), (-6.6, [(0, 2.05), (0.62, 2.05), (1.02, 1.35), (1.06, 0.8)]), (-4.4, [(0, 3.02), (0.66, 3.02), (1.10, 2.25), (1.12, 1.5)]), (-2.9, [(0, 3.10), (0.66, 3.10), (1.06, 2.5), (1.12, 1.9)])]
c = cage(rows, (True, False)); plates(c, lambda k, m, n: (GLASS, -0.035) if k in (0, 1) else "rubber", 0.075, 0.02, LOWER); add([moved(thing(c), Matrix.Translation((-2.75, 0, 0)))])
rows = [(-3.0, [(0, 3.20), (0.76, 3.20), (1.20, 2.55), (1.24, 1.8)]), (-1.0, [(0, 3.28), (0.82, 3.28), (1.30, 2.6), (1.4, 1.8)]), (3.4, [(0, 2.80), (0.70, 2.80), (1.15, 2.6), (1.3, 1.9)])]
c = cage(rows); split(c, (0, 0, 0.6), Vector((0, 0, 1)), {0, 1}); plates(c, lambda k, m, n: LINE if k == 0 and m.z < -1 else SHELL, 0.016, 0.022, "rubber"); add([moved(thing(c), Matrix.Translation((-2.75, 0, 0)))])
# at the right, what loads the gun: a drum under armour
add([block([(-6.0, chamfered(0.75, 0.30, 0.15, 2.85, 1.55)), (-4.2, chamfered(1.12, 0.62, 0.28, 2.85, 2.15)), (0.6, chamfered(1.12, 0.62, 0.28, 2.85, 2.45)), (2.0, chamfered(0.8, 0.35, 0.2, 2.85, 2.45))], SHELL, 0.017, 0.024, "rubber", names={1: "rubber", 5: "rubber"})])
# ---- engines: pods as large as cars, on thick arms
def pod(x0, y0):
    out = [block([(0.6, chamfered(0.95, 0.75, 0.35, x0, y0 - 0.15)), (2.6, chamfered(1.35, 1.25, 0.45, x0, y0)), (9.6, chamfered(1.35, 1.25, 0.45, x0, y0)), (11.4, chamfered(1.18, 1.02, 0.40, x0, y0))], SHELL, 0.017, 0.026, "rubber", names={3: LOWER, 4: LOWER, 2: LOWER, 5: LOWER, 1: "rubber"})]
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
both([slab((8.9, 0.95, (4.4, 5.4, 8.6, 9.6)), (10.7, 3.0, (7.4, 7.9, 9.6, 10.2)), 0.16, 0.07, (((10.2, 0, 8), (1, 0.6, 0)),))])
# ---- small things, in few places
def port(p, n, r=0.17):
    m = Vector(n).to_track_quat("Z", "Y").to_matrix().to_4x4(); m.translation = Vector(p)
    return [moved(lathe([(0.30 * r, -0.06), (0.62 * r, 0.0), (0.72 * r, 0.05), (r, 0.05), (1.12 * r, 0.0), (1.12 * r, -0.08)], 20, (0, 0, 0), STEEL), m), moved(lathe([(0, -0.05), (0.32 * r, -0.05)], 12, (0, 0, 0), DARK), m)]
def slats(p, n, along, many, long_, step):
    z = Vector(n).normalized(); x = Vector(along).normalized(); y = z.cross(x).normalized(); x = y.cross(z)
    m = Matrix((x, y, z)).transposed().to_4x4(); m.translation = Vector(p)
    return [moved(box((0, 0, 0.0), (many * step + 0.16, long_ + 0.16, 0.05), DARK, 0.01), m)] + [moved(box(((k - (many - 1) / 2) * step, 0, 0.03), (step * 0.45, long_, 0.07), STEEL, 0.01), m) for k in range(many)]
new = []
new += slats((8.3, 0.66, 1.55), (0, 0.913, -0.408), (0, 0.408, 0.913), 6, 1.35, 0.21) + slats((8.3, 1.04, 6.4), (0, 1, 0), (0, 0, 1), 8, 1.2, 0.24)
new += port((3.75, 1.72, 4.6), (0.5, 0.86, 0)) + port((9.68, -0.25, 4.0), (1, 0, 0), 0.22) + port((3.0, 0.42, -9.0), (0.2, 0.9, -0.36))
new += [box((3.05, -0.80, -10.25), (0.9, 0.16, 0.2), LAMP, 0.02), box((10.72, 3.0, 9.0), (0.05, 0.12, 0.5), RED, 0.02)]
both(new)

for o in things: o.data.validate()
file, out = File(), Materials()
for k, what in STUFF.items(): out.stuff(k, (f"gyrfalcon {what[0]}", *what[1:]), "hull", "hull")
file.mesh("gyrfalcon", primitives_of(file, things, [], out.numbers, STUFF, limit=20))
write(file, out, "out/gyr", "bodyB", "bodyB.py")
