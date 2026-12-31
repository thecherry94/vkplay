import math, os, sys
import bpy, bmesh, numpy as np
from mathutils import Matrix, Vector
sys.path.insert(0, os.path.join(os.getcwd(), "tools/space"))
from facets import *
from shapes import body, box, cut, lathe, loft, mirrored, moved, pipe
from tiled import File, Materials, primitives_of, write
SHELL, LINE, LOWER, DARK, STEEL, MACHINE, FIRE, LAMP, RED, GLASS = "paint", "orange", "metal", "dark", "steel", "duct", "glow", "light", "red", "glass"
STUFF = {SHELL: ("shell", (0.43, 0.375, 0.275), 0, 1.0, "lacquer", 5.0, None), "rubber": ("shell dark", (0.20, 0.172, 0.125), 0, 1.0, "lacquer", 5.0, None), LINE: ("line", (0.52, 0.12, 0.014), 0, 1.0, "lacquer", 5.0, None), LOWER: ("lower", (0.055, 0.057, 0.062), 0, 1.0, "lacquer", 4.0, None), DARK: ("composite", (0.020, 0.021, 0.023), 0, 0.75, None, 1, None),
         STEEL: ("gun steel", (0.33, 0.325, 0.32), 1, 0.62, "sheet", 2.6, None), MACHINE: ("machinery", (0.17, 0.17, 0.175), 1, 1.0, "machinery", 3.0, None), "bay": ("bay", (0.045, 0.047, 0.05), 0, 0.8, "sheet", 2.0, None),
         FIRE: ("fire", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (0.35, 0.62, 1.0, 26.0)), LAMP: ("lamp", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (1.0, 0.86, 0.66, 10.0)), RED: ("red lamp", (0.02, 0, 0), 0, 0.5, None, 1, (1.0, 0.07, 0.03, 14.0)), GLASS: ("canopy", (0.010, 0.013, 0.016), 0, 0.07, None, 1, None)}

things = []
add = things.extend
def both(new): add(new), add([mirrored(t) for t in new])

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
        return "rubber"
    if k in (0, 1, 2):
        if k == 2 and -4.4 < m.z < -2.0 and m.x < 6.6 or k == 1 and 7.0 < m.z:
            return "rubber"
        return LINE if k == 2 and 1.0 < m.z < 1.9 else SHELL
    return "rubber" if k == 3 else DARK if k in (4, 5, 6) else LOWER
plates(b, paint, 0.017, 0.024, "rubber")
hull = thing(b)
solid = lambda x0, x1, y0, y1, z0, z1, s0=0.0: body([(x, y, z) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)], [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)], "bay")
# the notch in the bow, wider ahead; and the open back, where the gun lies
notch = loft([[(x, y, z) for x, y in ((-w, -3), (w, -3), (w, 4), (-w, 4))] for z, w in ((-14, 2.15), (-9.0, 1.85), (-5.0, 1.62))], "bay")
back = loft([[(x, y, z) for x, y in ((-w + 0.35, 0.9), (w - 0.35, 0.9), (w, 3.4), (-w, 3.4))] for z, w in ((1.2, 1.35), (2.0, 1.65), (11, 1.65))], "bay")
stern = [loft([[(s * 4.35 + x, y, z) for x, y in chamfered(1.95, 0.98, 0.35, 0, -0.08)] for z in (8.6, 12)], "bay") for s in (1, -1)]
cut(hull, [notch, back, *stern])
add([hull])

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
both([slab((7.2, -0.42, (0.6, 2.4, 7.4, 9.4)), (11.3, -1.75, (6.0, 6.8, 9.6, 10.4)), 0.42, 0.16, (((9.0, 0, 6), (1, 0, 0.25)), ((10.35, 0, 8), (1, 0, 0))))])

# ---- the seat: in the notch, behind the gun's jacket; flat panes in a frame
rows = [(-8.6, [(0, 0.02), (0.55, 0.02), (0.95, -0.18), (1.0, -0.45)]), (-7.0, [(0, 1.05), (0.72, 1.05), (1.30, 0.42), (1.36, -0.1)]), (-4.6, [(0, 2.12), (0.80, 2.12), (1.48, 1.35), (1.52, 0.6)]), (-2.4, [(0, 2.42), (0.82, 2.42), (1.42, 1.9), (1.52, 1.2)])]
c = cage(rows, (True, False))
plates(c, lambda k, m, n: (GLASS, -0.035) if k in (0, 1) else SHELL if k == 2 else (LOWER, 0.02), 0.075, 0.02, LOWER)
add([thing(c)])
rows = [(-2.5, [(0, 2.50), (0.90, 2.50), (1.56, 1.95), (1.62, 1.1)]), (-0.6, [(0, 2.62), (1.0, 2.62), (1.75, 2.15), (1.9, 1.5)]), (1.6, [(0, 2.45), (0.95, 2.45), (1.7, 2.2), (1.9, 1.6)])]
c = cage(rows); split(c, (0, 0, -0.2), Vector((0, 0, 1)), {0}); plates(c, SHELL, 0.016, 0.022, "rubber"); add([thing(c)])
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
both([pipe([(1.12, 1.62, 2.0), (1.12, 1.62, 5.6), (1.0, 1.4, 6.4)], 0.13, STEEL, 12), pipe([(1.32, 1.28, 1.9), (1.32, 1.28, 9.6)], 0.09, DARK, 10), box((1.28, 1.15, 8.6), (0.34, 0.5, 1.3), MACHINE, 0.05)])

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
both(engine(4.35))

both([block([(0.4, [(5.35, 1.36), (5.55, 1.26), (5.6, 1.0), (5.5, 0.8), (3.2, 0.8), (3.1, 1.2), (3.15, 1.9), (3.3, 2.0)]), (2.0, [(5.5, 1.95), (5.85, 1.72), (5.95, 1.1), (5.7, 0.8), (3.1, 0.8), (2.95, 1.3), (3.0, 2.35), (3.2, 2.52)]), (6.6, [(5.45, 1.98), (5.80, 1.75), (5.9, 1.0), (5.6, 0.7), (3.0, 0.7), (2.85, 1.3), (2.9, 2.32), (3.1, 2.50)]), (11.6, [(5.55, 1.05), (5.9, 0.88), (6.0, 0.7), (5.9, 0.5), (2.8, 0.5), (2.7, 0.8), (2.75, 1.10), (2.95, 1.25)])], SHELL, 0.017, 0.024, "rubber", names={1: "rubber", 2: "rubber"})])
def shoulder():
    b = cage([(-8.6, [(3.15, 0.98, 0.4), (4.55, 0.62), (4.35, 0.45), (3.2, 0.75)]), (-6.2, [(3.0, 1.42), (4.95, 0.88), (5.05, 0.40), (3.0, 0.90)]), (-2.4, [(3.0, 2.12), (5.05, 1.552), (5.25, 0.95), (3.0, 1.4)]), (-1.2, [(3.05, 2.14), (5.05, 1.46), (5.25, 1.00), (3.05, 1.6)])])
    return b
b = shoulder(); plates(b, lambda k, m, n: LINE if k == 0 and m.z > -2.2 else SHELL if k == 0 else "rubber", 0.016, 0.022, "rubber"); hump = thing(b)
n = (Vector((4.95, 0.88, -6.2)) - Vector((3.0, 1.42, -6.2))).cross(Vector((3.0, 2.12, -2.4)) - Vector((3.0, 1.42, -6.2)))
n = n if n.y > 0 else -n
LASERS = frame_at(Vector((4.0, 1.503, -4.3)) + n.normalized() * 0.022, n)
MISSILES = frame_at((4.15, -1.60, -4.1), (0, -1, -0.09), (-1, 0, 0))
LW, LL, LD, MW, ML, MD = 1.10, 2.75, 1.05, 1.25, 2.6, 0.62
tools = [hole(LASERS, LW, LL, LD)]
cut(hump, tools, keep=True)
for s in (1, -1):
    for q, *size in ((LASERS, LW, LL, LD), (MISSILES, MW, ML, MD)):
        c = hole(q, *size)
        cut(hull, c if s > 0 else moved(c, Matrix.Diagonal((-1, 1, 1, 1))))
both([hump, *rim(LASERS, LW, LL), *rim(MISSILES, MW, ML)])
# ---- small things, in few places
def port(p, n, r=0.17):
    m = Vector(n).to_track_quat("Z", "Y").to_matrix().to_4x4(); m.translation = Vector(p)
    return [moved(lathe([(0.30 * r, -0.06), (0.62 * r, 0.0), (0.72 * r, 0.05), (r, 0.05), (1.12 * r, 0.0), (1.12 * r, -0.08)], 20, (0, 0, 0), STEEL), m), moved(lathe([(0, -0.05), (0.32 * r, -0.05)], 12, (0, 0, 0), DARK), m)]
def slats(p, n, along, many, long_, step):
    z = Vector(n).normalized(); x = Vector(along).normalized(); y = z.cross(x).normalized(); x = y.cross(z)
    m = Matrix((x, y, z)).transposed().to_4x4(); m.translation = Vector(p)
    return [moved(box((0, 0, 0.0), (many * step + 0.16, long_ + 0.16, 0.05), DARK, 0.01), m)] + [moved(box(((k - (many - 1) / 2) * step, 0, 0.03), (step * 0.45, long_, 0.07), STEEL, 0.01), m) for k in range(many)]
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
    L = LASERS if s > 0 else frame_at(SIDE @ LASERS.translation, SIDE @ LASERS.col[1].to_3d())
    M = MISSILES if s > 0 else frame_at(SIDE @ MISSILES.translation, SIDE @ MISSILES.col[1].to_3d(), (-1, 0, 0))
    doors("laser_door", L, LW, LL, 118), doors("missile_door", M, MW, ML, 100, LOWER)
    lies("laser", laser, L, T(0, -0.42, 0.05), T(0, 0.62, 0.05) @ (L.to_3x3().inverted() @ Matrix.Identity(3)).to_4x4())
    lies("laser_lift", lambda: lift(0.6), L, T(0, -0.42 - 0.02, 0) @ Matrix.Diagonal((1, 0.75, 1, 1)), T(0, 0.55, 0) @ Matrix.Diagonal((1, 1.75, 1, 1)))
    lies("rack", rack, M, T(0, -0.32, 0) @ R(180, "Z"), T(0, 0.42, 0) @ R(180, "Z"))
fits("laser", parts["laser"], T(0, -0.42, 0.05), LW, LL, LD), fits("missiles", parts["rack"], T(0, -0.32, 0) @ R(180, "Z"), MW, ML, MD)
# the big one: straight back into the ship, under the seat
GUN_LONG, SLIDES = 3.2, 2.5
gun = Matrix.Translation((0, -0.66, -8.75 + GUN_LONG + 0.08))
lies("gun", lambda: big_gun(GUN_LONG, 0.19), gun, T(0, 0, 0), T(0, 0, -SLIDES))
low, high = extent(parts["gun"], gun)
print(f"FITS gun: from z {low[2]:.2f} to {high[2]:.2f} while it is in, its port is at -9.12; out its muzzle is at {low[2] - SLIDES:.2f}, the prongs end at -12.4; {100 * (0.38 - max(abs(low[0]), high[0])):.0f} cm to each side")
assert low[2] > -9.10 and low[2] - SLIDES > -12.4
for s, n in ((1, "right"), (-1, "left")):
    parts[f"shutter_{n}"] = [block([(-9.20, [(s * 0.20 + a, -0.66 + b) for a, b in ((0.194, 0.33), (0.194, -0.33), (-0.194, -0.33), (-0.194, 0.33))]), (-9.13, [(s * 0.20 + a, -0.66 + b) for a, b in ((0.194, 0.33), (0.194, -0.33), (-0.194, -0.33), (-0.194, 0.33))])], SHELL, 0.012, 0.006, "rubber")]
    for how, x in (("shut", 0), ("open", 0.40), ("armed", 0.40)): nodes[how].append((f"shutter_{n}", T(s * x, 0, 0)))

for n, t in parts.items():
    for o in t: o.data.validate()
    file.mesh(n, primitives_of(file, t, [], out.numbers, STUFF, limit=20))
names = [m["name"] for m in file.meshes]
import json
for how, all_ in nodes.items():
    file.nodes = [{"name": n, "mesh": names.index(n), "matrix": [round(m[r][c], 6) for c in range(4) for r in range(4)]} for n, m in all_]
    write(file, out, "out/gyr", "bodyA_" + how, "facets.py")
