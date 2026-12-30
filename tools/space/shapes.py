"""Shapes for ships: closed bodies, cuts, grooves that follow a surface, pipes, boxes.

Everything is in the game's own axes: x to the right, y up, the nose along -z, metres. Blender does not mind.
What a face is made of stands in its material slot, by its number in SUBSTANCES; cuts keep it.
"""
import math

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

SUBSTANCES = ["paint", "metal", "dark", "heat", "gap", "rubber", "copper", "blanket", "orange", "red", "seat", "helmet", "visor", "bay", "steel", "duct", "glass", "glow", "light", "edge"]
NUMBER = {name: i for i, name in enumerate(SUBSTANCES)}


def _slots(mesh):
    for name in SUBSTANCES:
        mesh.materials.append(bpy.data.materials.get(name) or bpy.data.materials.new(name))


def body(vertices, faces, substance="paint", outward=True):
    """A closed body. Its faces are turned outwards, however they were given. `substance`: one for all or a list."""
    mesh = bpy.data.meshes.new("body")
    mesh.from_pydata([tuple(v) for v in vertices], [], [tuple(f) for f in faces])
    _slots(mesh)
    numbers = [NUMBER[substance]] * len(faces) if isinstance(substance, str) else [NUMBER[s] for s in substance]
    mesh.polygons.foreach_set("material_index", numbers)
    if outward:
        b = bmesh.new()
        b.from_mesh(mesh)
        bmesh.ops.recalc_face_normals(b, faces=b.faces)
        if b.calc_volume(signed=True) < 0:              # it guesses wrong for thin rings
            bmesh.ops.reverse_faces(b, faces=b.faces)
        b.to_mesh(mesh)
        b.free()
    thing = bpy.data.objects.new("body", mesh)
    bpy.context.scene.collection.objects.link(thing)
    return thing


def drop(thing):
    mesh = thing.data
    bpy.data.objects.remove(thing)
    if mesh.users == 0:
        bpy.data.meshes.remove(mesh)


def copy(thing):
    twin = thing.copy()
    twin.data = thing.data.copy()
    bpy.context.scene.collection.objects.link(twin)
    return twin


def moved(thing, matrix):
    thing.data.transform(matrix)
    if matrix.determinant() < 0:
        thing.data.flip_normals()
    return thing


def mirrored(thing):
    return moved(copy(thing), Matrix.Diagonal((-1, 1, 1, 1)))


def joined(things):
    """One object of many; nothing is cut."""
    b = bmesh.new()
    for t in things:
        b.from_mesh(t.data)
        drop(t)
    mesh = bpy.data.meshes.new("body")
    b.to_mesh(mesh)
    b.free()
    _slots(mesh)
    thing = bpy.data.objects.new("body", mesh)
    bpy.context.scene.collection.objects.link(thing)
    return thing


def volume(mesh):
    b = bmesh.new()
    b.from_mesh(mesh)
    v = b.calc_volume(signed=True)
    b.free()
    return v


def flat(thing):
    """Splits faces that are not flat: a cut puts the pieces of a face together again, and across a bent one its triangles would go astray."""
    b = bmesh.new()
    b.from_mesh(thing.data)
    b.normal_update()
    bent = [f for f in b.faces if len(f.verts) > 3 and max(abs((v.co - f.verts[0].co).dot(f.normal)) for v in f.verts) > 2e-6]
    if bent:
        bmesh.ops.triangulate(b, faces=bent)
        b.to_mesh(thing.data)
    b.free()
    return thing


def cut(thing, tools, how="DIFFERENCE", keep=False):
    """`thing` without (or with, or only within) each of the tools, one after the other. The faces that a tool leaves behind are of the tool's substance."""
    tools = tools if isinstance(tools, (list, tuple)) else [tools]
    for t in [thing, *tools]:
        flat(t)
    size = volume(thing.data)
    tool = tools[0] if len(tools) == 1 else joined([copy(t) for t in tools])
    room = sum(volume(t.data) for t in tools)
    best = None
    for solver, nudge in (("EXACT", 0), ("EXACT", 0.0007), ("EXACT", 0.0012), ("MANIFOLD", 0)):     # seldom one fails; how much has gone tells
        tool.data.transform(Matrix.Translation((0.4 * nudge, 0.6 * nudge, 1.3 * nudge)))
        m = thing.modifiers.new("cut", "BOOLEAN")
        m.operation, m.solver, m.object = how, solver, tool
        m.use_self = len(tools) > 1
        mesh = bpy.data.meshes.new_from_object(thing.evaluated_get(bpy.context.evaluated_depsgraph_get()))
        thing.modifiers.clear()
        now = volume(mesh) if len(mesh.polygons) else -1
        fits = now > 0 and (size - room * 1.02 - 1e-5 <= now < size - 1e-7 if how == "DIFFERENCE" else now <= min(size, room) * 1.001 + 1e-5 if how == "INTERSECT" else now >= size - 1e-5)
        if fits:
            best = mesh
            break
        bpy.data.meshes.remove(mesh)
    if best is None:
        if len(tools) == 1:
            raise RuntimeError(f"a cut failed at {tuple(round(x, 2) for x in tools[0].data.vertices[0].co)}")
        drop(tool)
        half = len(tools) // 2
        cut(thing, tools[:half], how, keep)
        return cut(thing, tools[half:], how, keep)
    before, thing.data = thing.data, best
    bpy.data.meshes.remove(before)
    if len(tools) > 1:
        drop(tool)
    if not keep:
        for t in tools:
            drop(t)
    return thing


# ---------------------------------------------------------------- bodies

def loft(rings, substance="paint", caps=True):
    """Between outlines with the same number of points."""
    n = len(rings[0])
    vertices = [p for r in rings for p in r]
    faces = [(k * n + i, k * n + (i + 1) % n, (k + 1) * n + (i + 1) % n, (k + 1) * n + i) for k in range(len(rings) - 1) for i in range(n)]
    if caps:
        faces += [tuple(range(n)), tuple((len(rings) - 1) * n + i for i in range(n))]
    return body(vertices, faces, substance)


def lathe(profile, sides=24, at=(0, 0, 0), substance="metal", turn=0.0):
    """A closed outline (radius, z) turned around an axis along z. Radius 0 at both ends closes it there; otherwise the outline runs back to its beginning."""
    solid = profile[0][0] < 1e-6 and profile[-1][0] < 1e-6
    vertices, faces, first = [], [], []
    for r, z in profile:
        first.append(len(vertices))
        if r < 1e-6:
            vertices.append((at[0], at[1], at[2] + z))
        else:
            for i in range(sides):
                a = turn + 2 * math.pi * i / sides
                vertices.append((at[0] + r * math.cos(a), at[1] + r * math.sin(a), at[2] + z))
    many = len(profile)
    kinds = []
    for k in range(many - 1 if solid else many):
        a, b = k, (k + 1) % many
        for i in range(sides):
            j = (i + 1) % sides
            pa = [first[a]] if profile[a][0] < 1e-6 else [first[a] + i, first[a] + j]
            pb = [first[b]] if profile[b][0] < 1e-6 else [first[b] + j, first[b] + i]
            if len(pa) + len(pb) >= 3:
                faces.append(tuple(pa + pb))
                kinds.append(substance if isinstance(substance, str) else substance[k])
    return body(vertices, faces, kinds)


def tube(radius, length, sides=16, at=(0, 0, 0), substance="metal", chamfer=0.0, to_radius=None):
    """A solid cylinder along z from at.z on."""
    r2 = radius if to_radius is None else to_radius
    c = chamfer
    profile = [(0, 0), (radius - c, 0), (radius, c), (r2, length - c), (r2 - c, length), (0, length)] if c > 0 else [(0, 0), (radius, 0), (r2, length), (0, length)]
    return lathe(profile, sides, at, substance)


def prism(outline, low, high, substance="paint", chamfer=0.0, taper=1.0):
    """An outline (a, b) drawn out along the third axis: local x = a, y = b, z = from low to high; the upper edge may be chamfered."""
    n = len(outline)
    middle = np.mean(np.array(outline), axis=0)

    def inset(by):
        pts = [Vector((*p,)) for p in outline]
        area = sum(pts[i].x * pts[(i + 1) % n].y - pts[(i + 1) % n].x * pts[i].y for i in range(n))
        sign = 1 if area > 0 else -1
        out = []
        for i in range(n):
            d1 = (pts[i] - pts[i - 1]).normalized()
            d2 = (pts[(i + 1) % n] - pts[i]).normalized()
            n1, n2 = Vector((-d1.y, d1.x)) * sign, Vector((-d2.y, d2.x)) * sign
            m = (n1 + n2)
            m = m / max(m.dot(n1), 0.3)
            out.append(pts[i] + m * by)
        return out

    levels = [(outline, low)]
    if chamfer > 0:
        levels += [(outline, high - chamfer), (inset(chamfer), high)]
    else:
        levels += [([middle + (np.array(p) - middle) * taper for p in outline], high)]
    rings = [[(p[0], p[1], z) for p in o] for o, z in levels]
    return loft(rings, substance)


def rectangle(w, l, corner=0.0):
    """Centred, w along a, l along b, with cut corners."""
    x, y, c = w / 2, l / 2, corner
    if c <= 0:
        return [(-x, -y), (x, -y), (x, y), (-x, y)]
    return [(-x + c, -y), (x - c, -y), (x, -y + c), (x, y - c), (x - c, y), (-x + c, y), (-x, y - c), (-x, -y + c)]


def box(middle, size, substance="metal", chamfer=0.0, turn=None):
    """With edges cut on all sides if chamfer > 0."""
    sx, sy, sz = (s / 2 for s in size)
    c = min(chamfer, sx * 0.9, sy * 0.9, sz * 0.9)
    if c <= 0:
        v = [(x, y, z) for x in (-sx, sx) for y in (-sy, sy) for z in (-sz, sz)]
        thing = body(v, [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)], substance)
    else:
        o, i = rectangle(2 * sx, 2 * sy, c), rectangle(2 * sx - 2 * c, 2 * sy - 2 * c, c * 0.5)
        thing = loft([[(a, b, z) for a, b in r] for r, z in ((i, -sz), (o, -sz + c), (o, sz - c), (i, sz))], substance)
    if turn is not None:
        moved(thing, turn.to_4x4())
    return moved(thing, Matrix.Translation(middle))


def pipe(points, radius, substance="metal", sides=8, bend=None):
    """Along a line whose corners are rounded by `bend`."""
    pts = [Vector(p) for p in points]
    bend = 2.2 * radius if bend is None else bend
    line = [pts[0]]
    for i in range(1, len(pts) - 1):
        a, b, c = pts[i - 1], pts[i], pts[i + 1]
        r = min(bend, (a - b).length * 0.45, (c - b).length * 0.45)
        p, q = b + (a - b).normalized() * r, b + (c - b).normalized() * r
        for t in (0, 0.33, 0.67, 1):
            line.append(p.lerp(b, t).lerp(b.lerp(q, t), t))
    line.append(pts[-1])
    rings, up = [], None
    for i, p in enumerate(line):
        d = ((line[i + 1] - p) if i == 0 else (p - line[i - 1]) if i == len(line) - 1 else (line[i + 1] - line[i - 1])).normalized()
        if up is None:
            up = d.cross(Vector((0.31, 0.9, 0.22))).normalized()
        up = (up - d * up.dot(d)).normalized()
        side = d.cross(up)
        rings.append([p + (up * math.cos(2 * math.pi * k / sides) + side * math.sin(2 * math.pi * k / sides)) * radius for k in range(sides)])
    return loft(rings, substance)


def beam(a, b, normal, width, thick, substance="metal", taper=0.6):
    """A bar from a to b that lies on a surface: broad below, narrower above."""
    a, b, n = Vector(a), Vector(b), Vector(normal).normalized()
    d = (b - a).normalized()
    n = (n - d * n.dot(d)).normalized()
    s = d.cross(n)
    ring = [s * width / 2 - n * thick / 2, s * width / 2 + n * thick * 0.1, s * width / 2 * taper + n * thick / 2, -s * width / 2 * taper + n * thick / 2, -s * width / 2 + n * thick * 0.1, -s * width / 2 - n * thick / 2]
    return loft([[a + r for r in ring], [b + r for r in ring]], substance)


# ---------------------------------------------------------------- surfaces

class Skin:
    """The surface of a body before anything is cut into it: where it is and which way it looks. Lines and things are laid on it."""

    def __init__(self, thing):
        b = bmesh.new()
        b.from_mesh(thing.data)
        bmesh.ops.triangulate(b, faces=b.faces)
        self.tree = BVHTree.FromBMesh(b)
        b.free()

    def hit(self, origin, way):
        p, n, _, _ = self.tree.ray_cast(Vector(origin), Vector(way).normalized())
        return None if p is None else (p, n if n.dot(Vector(way)) < 0 else -n)

    def top(self, x, z):
        return self.hit((x, 20, z), (0, -1, 0))

    def bottom(self, x, z):
        return self.hit((x, -20, z), (0, 1, 0))

    def side(self, y, z):
        return self.hit((20, y, z), (-1, 0, 0))

    def inner(self, y, z, x=0.0):
        return self.hit((x, y, z), (1, 0, 0))

    def around(self, angle, z, middle=(0, 0)):
        """Angle 0 is to the right, 90 degrees up."""
        d = Vector((math.cos(angle), math.sin(angle), 0))
        return self.hit(Vector((*middle, z)) + d * 20, -d)

    def line(self, view, points, step=0.07, closed=False, **more):
        """A line through points of a view, laid on the surface: [(place, normal)], with no more points than it needs."""
        look = getattr(self, view)
        pts = [np.array(p, float) for p in points] + ([np.array(points[0], float)] if closed else [])
        out = []
        for a, b in zip(pts, pts[1:]):
            many = max(1, int(np.linalg.norm((b - a) * (np.array((1.0, 1.0)) if view != "around" else np.array((1.2, 1.0)))) / step))
            for i in range(many):
                out.append(look(*(a + (b - a) * i / many), **more))
        if not closed:
            out.append(look(*pts[-1], **more))
        return thin([o for o in out if o is not None], 0.0025)


def thin(line, error):
    """Leaves out points that the straight line between their neighbours meets anyway."""
    if len(line) < 3:
        return line
    keep = [0]
    i = 0
    while i < len(line) - 1:
        j = i + 1
        while j + 1 < len(line):
            a, b = line[i][0], line[j + 1][0]
            d = b - a
            if d.length < 1e-6 or (b - a).length > 1.5:
                break
            if any((line[k][0] - a - d * ((line[k][0] - a).dot(d) / d.length_squared)).length > error for k in range(i + 1, j + 1)):
                break
            j += 1
        keep.append(j)
        i = j
    return [line[k] for k in keep]


LINES = []      # every groove that was asked for: dirt gathers there, and paint knows it


THIN = [1.0]                                 # times as wide and as deep as they say: black lines of 3 cm all over a ship look drawn (paint_sparrow.py)


# book-begin: groove-tool
def groove(line, width=0.03, depth=0.035, closed=False, substance="gap"):
    """The tool that cuts a groove along a line on a surface."""
    width, depth = width * THIN[0], depth * THIN[0]
    LINES.append(([(tuple(p), tuple(n)) for p, n in line] + ([(tuple(line[0][0]), tuple(line[0][1]))] if closed else []), width))
    if closed and (line[0][0] - line[-1][0]).length < 1e-4:
        line = line[:-1]
    n = len(line)
    rings = []
    for i, (p, normal) in enumerate(line):
        before = line[i - 1][0] if i > 0 or closed else None
        after = line[(i + 1) % n][0] if i < n - 1 or closed else None
        d1 = (p - before).normalized() if before is not None else None
        d2 = (after - p).normalized() if after is not None else None
        d1, d2 = d1 or d2, d2 or d1
        normals = [line[i][1]] + ([line[i - 1][1]] if before is not None else []) + ([line[(i + 1) % n][1]] if after is not None else [])
        up = sum(normals, Vector()).normalized()
        d = (d1 + d2)
        d = d.normalized() if d.length > 1e-3 else d1
        up = (up - d * up.dot(d)).normalized()
        side = d.cross(up)
        flat = d1.cross(up)
        wide = 1 / max(0.35, abs(side.dot(flat.normalized())))
        q = p if closed or 0 < i < n - 1 else p - d * width / 2 if i == 0 else p + d * width / 2
        rings.append([q + side * s * width / 2 * wide + up * h for s, h in ((-1, -depth), (1, -depth), (1, 0.06), (-1, 0.06))])
    m = 4
    vertices = [v for r in rings for v in r]
    faces = [(k * m + i, k * m + (i + 1) % m, ((k + 1) % n) * m + (i + 1) % m, ((k + 1) % n) * m + i) for k in range(n if closed else n - 1) for i in range(m)]
    if not closed:
        faces += [(0, 1, 2, 3), tuple((n - 1) * m + i for i in range(m))]
    return body(vertices, faces, substance)
# book-end: groove-tool


def frame(place, normal, forward=(0, 0, -1)):
    """Local x to the right, y forward, z away from the surface."""
    n = Vector(normal).normalized()
    f = Vector(forward)
    f = (f - n * f.dot(n)).normalized()
    r = f.cross(n)
    m = Matrix((r, f, n)).transposed().to_4x4()
    m.translation = Vector(place)
    return m


def laid(thing, where, forward=(0, 0, -1), lift=0.0):
    """Puts something built around the origin, z up, on a place of a skin."""
    m = frame(where[0] + where[1] * lift, where[1], forward)
    return moved(thing, m)


def grown(thing, by):
    """A copy whose surface lies `by` farther out."""
    twin = copy(thing)
    b = bmesh.new()
    b.from_mesh(twin.data)
    b.normal_update()
    moves = []
    for v in b.verts:
        n = v.normal
        k = min((abs(n.dot(f.normal)) for f in v.link_faces), default=1)
        moves.append(n * (by / max(k, 0.5)))
    for v, m in zip(b.verts, moves):
        v.co += m
    b.to_mesh(twin.data)
    b.free()
    return twin


def armour(thicker, outline, view, substance="paint", low=None, high=None, core=None):
    """A plate that lies on a skin: what a prism cuts out of the same body grown thicker, without its `core`. `outline` in the view's two numbers."""
    if view in ("top", "bottom"):
        lo, hi = (0.0, 6.0) if view == "top" else (-6.0, 0.0)
        lo, hi = lo if low is None else low, hi if high is None else high
        tool = loft([[(a, h, b) for a, b in outline] for h in (lo, hi)], substance)
    else:
        lo, hi = 0.3 if low is None else low, 9.0 if high is None else high
        tool = loft([[(h, a, b) for a, b in outline] for h in (lo, hi)], substance)
    cut(tool, thicker, "INTERSECT", keep=True)
    return cut(tool, core, keep=True) if core else tool


def rounded(corners, radii, steps=3):
    """An open line whose inner corners are rounded: always (inner corners) * (steps + 1) + 2 points."""
    p = [np.array(c, float) for c in corners]
    out = [p[0]]
    for i in range(1, len(p) - 1):
        a, b, c = p[i - 1], p[i], p[i + 1]
        la, lc = np.linalg.norm(a - b), np.linalg.norm(c - b)
        r = min(radii[i - 1], la * 0.48, lc * 0.48)
        s, e = b + (a - b) / max(la, 1e-9) * r, b + (c - b) / max(lc, 1e-9) * r
        for k in range(steps + 1):
            t = k / steps
            out.append((1 - t) ** 2 * s + 2 * t * (1 - t) * b + t * t * e)
    out.append(p[-1])
    return out


def between(keys, z):
    """Rows of numbers at places along z, run through smoothly without overshooting (monotone cubic)."""
    k = np.array(keys, float)
    x, y = k[:, 0], k[:, 1:]
    h = np.diff(x)
    d = np.diff(y, axis=0) / h[:, None]
    m = np.zeros_like(y)
    m[0], m[-1] = d[0], d[-1]
    for i in range(1, len(x) - 1):
        w1, w2 = 2 * h[i] + h[i - 1], h[i] + 2 * h[i - 1]
        same = d[i - 1] * d[i] > 0
        with np.errstate(divide="ignore", invalid="ignore"):
            m[i] = np.where(same, (w1 + w2) / (w1 / d[i - 1] + w2 / d[i]), 0)
    i = int(np.clip(np.searchsorted(x, z) - 1, 0, len(x) - 2))
    t = (z - x[i]) / h[i]
    return (2 * t**3 - 3 * t**2 + 1) * y[i] + (t**3 - 2 * t**2 + t) * h[i] * m[i] + (-2 * t**3 + 3 * t**2) * y[i + 1] + (t**3 - t**2) * h[i] * m[i + 1]
