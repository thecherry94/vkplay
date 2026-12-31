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
        got = bmesh.ops.inset_individual(b, faces=faces, thickness=gap, depth=up, use_even_offset=True)
        for f in got["faces"]:
            f.material_index = NUMBER[rim]
    return b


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
