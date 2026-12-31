"""Hulls out of flat planes: a cage of straight lines, cut into plates, each plate raised a little over the seams. For ships that look built (docs/superpowers/research/ships/elite_looks.md)."""
import math

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

from shapes import NUMBER, SUBSTANCES, _slots


def cage(rows, ends=(True, True)):
    """rows: (z, [(x, y) or (x, y, how much farther back), ...]) from the nose to the stern, each half a cross-section from the top in the middle outwards to the bottom in the middle, all with as many points. Returns a bmesh of the whole, with
    the number of the strip of each face in the layer `strip` (-1 ahead, -2 behind)."""
    b = bmesh.new()
    strip = b.faces.layers.int.new("strip")
    n = len(rows[0][1])
    sides = []
    for s in (1, -1):
        sides.append([[b.verts.new((s * p[0], p[1], z + (p[2] if len(p) > 2 else 0))) for p in line] for z, line in rows])
    for s, side in enumerate(sides):
        for i in range(len(rows) - 1):
            for k in range(n - 1):
                q = [side[i][k], side[i][k + 1], side[i + 1][k + 1], side[i + 1][k]]
                f = b.faces.new(q if s else q[::-1])
                f[strip] = k
    for e, i, mark in ((0, 0, -1), (1, -1, -2)):
        if ends[e]:
            for s, side in enumerate(sides):
                f = b.faces.new(side[i] if (s == 0) == (e == 0) else side[i][::-1])
                f[strip] = mark
    bmesh.ops.remove_doubles(b, verts=b.verts, dist=1e-4)
    bmesh.ops.dissolve_degenerate(b, edges=b.edges, dist=1e-4)
    # the two halves are one plate wherever they lie in one plane over the middle
    bmesh.ops.recalc_face_normals(b, faces=b.faces)
    if b.calc_volume(signed=True) < 0:
        bmesh.ops.reverse_faces(b, faces=b.faces)
    return b


# book-begin: seams
def join_flat(b, degrees=1.5):
    """Faces that lie in one plane become one, of the same strip only: plates do not follow the rows of the cage."""
    strip = b.faces.layers.int["strip"]
    edges = [e for e in b.edges if len(e.link_faces) == 2 and e.link_faces[0][strip] == e.link_faces[1][strip] and e.calc_face_angle(9) < math.radians(degrees)]
    bmesh.ops.dissolve_edges(b, edges=edges, use_verts=True)


def split(b, at, across, strips=None, where=None):
    """A seam: the plane through `at` with the normal `across`, in these strips, and mirrored on the left side."""
    strip = b.faces.layers.int["strip"]
    for s in (1, -1):
        faces = [f for f in b.faces if (strips is None or f[strip] in strips) and s * f.calc_center_median().x >= -1e-3 and (where is None or where(Vector((abs(f.calc_center_median().x), *f.calc_center_median()[1:]))))]
        geometry = list({v for f in faces for v in f.verts}) + list({e for f in faces for e in f.edges}) + faces
        bmesh.ops.bisect_plane(b, geom=geometry, dist=1e-4, plane_co=(s * at[0], at[1], at[2]), plane_no=(s * across[0], across[1], across[2]))


SOFT = [False]                     # whether the edges of plates are rounded; a ship says so before it makes the first of them


def plates(b, stuff, gap=0.022, high=0.030, rim="dark", raised=None):
    """Raises every face as a plate. stuff: substance, or function (strip, middle on the right side, normal) -> substance, or (substance, how high)."""
    strip = b.faces.layers.int["strip"]
    b.faces.ensure_lookup_table()
    chosen = {}
    for f in list(b.faces):
        m, n = f.calc_center_median(), f.normal
        what = stuff if isinstance(stuff, str) else stuff(f[strip], Vector((abs(m.x), m.y, m.z)), n)
        chosen.setdefault(what if isinstance(what, tuple) else (what, high), []).append(f)
    for (what, up), faces in chosen.items():
        for f in faces:
            f.material_index = NUMBER[what]
        for by, rise, own in ((0.42, 0.62, False), (0.28, 0.27, True), (0.55, 0.11, True)) if SOFT[0] and up > 0 else ((1, 1, False),):
            got = bmesh.ops.inset_individual(b, faces=faces, thickness=gap * by, depth=up * rise, use_even_offset=True)
            for f in got["faces"]:
                f.material_index = NUMBER[what if own else "dark" if what == "metal" and rim != what else rim]        # seams are darker than their plate, on the dark side too
    return b
# book-end: seams


def thing(b):
    mesh = bpy.data.meshes.new("hull")
    b.to_mesh(mesh)
    b.free()
    _slots(mesh)
    t = bpy.data.objects.new("hull", mesh)
    bpy.context.scene.collection.objects.link(t)
    return t


def nearest(b, at, normal=None):
    """The plate that lies closest to this place."""
    return min((f for f in b.faces if normal is None or f.normal.dot(Vector(normal)) > 0.6), key=lambda f: (f.calc_center_median() - Vector(at)).length)


def chamfered(w, h, c, x=0.0, y=0.0):
    """Eight corners of a block, clockwise from its top: half a width, half a height, how much of each corner is cut."""
    return [(x + a, y + b) for a, b in ((w - c, h), (w, h - c), (w, -h + c), (w - c, -h), (-w + c, -h), (-w, -h + c), (-w, h - c), (-w + c, h))]


def block(rings, stuff="paint", gap=0.02, high=0.025, rim="dark", caps=True, names=None):
    """Plates over rings of corners [(z, [(x, y), ...])], not mirrored. names: substance by side number."""
    b = bmesh.new()
    strip = b.faces.layers.int.new("strip")
    v = [[b.verts.new((x, y, z)) for x, y in ring] for z, ring in rings]
    n = len(v[0])
    for i in range(len(v) - 1):
        for k in range(n):
            f = b.faces.new([v[i][k], v[i][(k + 1) % n], v[i + 1][(k + 1) % n], v[i + 1][k]])
            f[strip] = k
    if caps:
        b.faces.new(v[0])[strip], b.faces.new(v[-1][::-1])[strip] = -1, -2
    bmesh.ops.recalc_face_normals(b, faces=b.faces)
    if caps and b.calc_volume(signed=True) < 0:
        bmesh.ops.reverse_faces(b, faces=b.faces)
    plates(b, stuff if names is None else (lambda k, m, q: names.get(k, stuff)), gap, high, rim)
    return thing(b)


# ---------------------------------------------------------------- places for weapons
# Philipp, 2026-12-31, about a gun of nine metres: "far too big [...] Where would it retract to? Hardpoints have to make sense." So a weapon lies in a hole in the hull, under two doors that are the hull again when they are shut, and it
# fits: `fits` says so in centimetres.

def frame_at(at, normal, right=(1, 0, 0)):
    """The frame of a bay: its middle on the skin, y out of the hull, z back, x to the right."""
    y = Vector(normal).normalized()
    z = Vector(right).cross(y).normalized()
    m = Matrix((y.cross(z), y, z)).transposed().to_4x4()
    m.translation = Vector(at)
    return m


def hole(m, wide, long_, deep, over=0.6):
    """What is cut out of the hull for it."""
    from shapes import body, moved
    v = [(x, y, z) for x in (-wide / 2, wide / 2) for y in (-deep, over) for z in (-long_ / 2, long_ / 2)]
    return moved(body(v, [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)], "bay"), m)


def rim(m, wide, long_, stuff="metal", w=0.055, high=0.030):
    """The frame around it, and in the hole lamps and ribs."""
    from shapes import box, moved
    x, z = wide / 2 + w / 2, long_ / 2 + w / 2
    out = [box((s * x, high / 2 - 0.02, 0), (w, high + 0.04, long_ + 2 * w), stuff) for s in (1, -1)] + [box((0, high / 2 - 0.02, s * z), (wide, high + 0.04, w), stuff) for s in (1, -1)]
    out += [box((s * (wide / 2 - 0.025), -0.26, 0), (0.03, 0.045, long_ * 0.72), "light") for s in (1, -1)]
    n = max(3, int(long_ / 0.55))
    out += [box((s * (wide / 2 - 0.03), -0.52, (k - (n - 1) / 2) * long_ / n), (0.05, 0.42, 0.07), "steel") for s in (1, -1) for k in range(n)]
    return [moved(t, m) for t in out]


def door(side, wide, long_, stuff="paint", inside="orange", thick=0.075):
    """One of its two doors, shut, in a frame whose origin is its hinge: at the edge of the hole, on the skin. side: 1 right, -1 left."""
    from shapes import box
    w = wide / 2 - 0.012
    x = -side * w / 2
    out = [block([(-long_ / 2 + 0.012, [(x + a, b) for a, b in ((w / 2, 0.022), (w / 2, -thick), (-w / 2, -thick), (-w / 2, 0.022))]), (long_ / 2 - 0.012, [(x + a, b) for a, b in ((w / 2, 0.022), (w / 2, -thick), (-w / 2, -thick), (-w / 2, 0.022))])], stuff, 0.014, 0.0, stuff)]
    n = max(2, int(long_ / 0.8))
    out += [box((x, -thick - 0.010, (k - (n - 1) / 2) * long_ / n), (w * 0.86, 0.022, long_ / n * 0.80), inside) for k in range(n)]
    out += [box((-side * 0.05, -thick * 0.5, (k - 1) * long_ * 0.38), (0.07, 0.09, 0.16), "steel") for k in range(3)]
    return out


def extent(things, m=None):
    """The corners of the box around these, as they lie there."""
    p = np.array([(m @ v.co if m else v.co)[:] for t in things for v in t.data.vertices])
    return p.min(axis=0), p.max(axis=0)


# book-begin: fits
def fits(name, things, m, wide, long_, deep, door_inside=0.10):
    """A weapon that lies in its hole with this matrix (seen from the frame of the hole): how much room is left at each side, in metres. Raises if it sticks out."""
    low, high = extent(things, m)
    room = {"side": wide / 2 - max(-low[0], high[0]), "end": long_ / 2 - max(-low[2], high[2]), "below": deep + low[1], "under the doors": -door_inside - high[1]}
    print("FITS" if min(room.values()) > 0.01 else "DOES NOT FIT", name, " ".join(f"{k} {100 * v:.0f} cm" for k, v in room.items()))
    if min(room.values()) <= 0.01:
        raise RuntimeError(f"{name} does not fit")
# book-end: fits
