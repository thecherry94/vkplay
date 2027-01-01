"""Where two bodies of a ship meet: a collar around the root of a wing, with straps over its spars. Philipp, 2027-01-01, about the Gyrfalcon: "The wings on the Gyrfalcon don't look like they are properly attached to the rest of the
chassis." They were slabs that ended in its side; the hull gets narrower to both ends, so their corners hung free beside it. Therefore a wing begins deep in the hull, and a collar lies over the crease all around it."""
import math

import bmesh
import numpy as np
from mathutils import Matrix, Vector

from facets import thing
from fittings import SHELL, STEEL, tagged
from flowing import painted_faces, rounded_creases
from detail import SHADE
from shapes import NUMBER, lathe, moved


def lofted(sections, tag, crease=0.045, stuff=SHELL):
    """A closed body through sections [(z, [(x, y), ...])] of equally many corners."""
    b = bmesh.new()
    strip = b.faces.layers.int.new("strip")
    ring = [[b.verts.new((x, y, z)) for x, y in pts] for z, pts in sections]
    n = len(ring[0])
    for a, e in zip(ring, ring[1:]):
        for k in range(n):
            b.faces.new([a[k], a[(k + 1) % n], e[(k + 1) % n], e[k]])[strip] = k
    for r in (ring[0], ring[-1]):
        b.faces.new(r)[strip] = 999
    bmesh.ops.recalc_face_normals(b, faces=b.faces)
    if b.calc_volume(signed=True) < 0:
        bmesh.ops.reverse_faces(b, faces=b.faces)
    painted_faces(b, stuff)
    rounded_creases(b, crease, 12.0, 3)
    return tagged(thing(b), tag)


def off(points, by):
    """An open line, moved to its left by so much."""
    q = [Vector((*p, 0)) for p in points]
    n = [Vector((-(b - a).y, (b - a).x, 0)).normalized() for a, b in zip(q, q[1:])]
    m = [n[0]] + [(a + b).normalized() / max(0.5, (a + b).normalized().dot(a)) for a, b in zip(n, n[1:])] + [n[-1]]
    return [tuple((p + by * d)[:2]) for p, d in zip(q, m)]


def bolt(at, out, r=0.050, stuff=STEEL):
    return moved(lathe([(0, 0.44 * r), (0.60 * r, 0.44 * r), (0.74 * r, 0.24 * r), (r, 0.16 * r), (r, -0.12 * r), (0, -0.12 * r)][::-1], 6, (0, 0, 0), stuff), Matrix.Translation(at) @ out.to_track_quat("Z", "Y").to_matrix().to_4x4())


def collar(hull, slab, edge, lead, begins, ends, spars, more=(), reach=0.42, inside=0.52, rise=0.13, low=0.30, tag="root"):
    """hull, slab: skins (detail.Skin). edge(z): how far out the edge of the hull is there; lead(z): where the front edge of the wing is. begins: where the collar starts, where it is half as large, and where it is whole; ends: where it
    gets smaller, and its end. spars: where a strap lies. reach, inside: how far it lies on the wing and on the hull. Returns the collar, and its straps with their bolts."""
    def around(z):
        """Its corners there: four above, from the hull onto the wing, and five below on the way back."""
        def level(x, top):
            for back in (0.0, 0.06, 0.15, 0.30):           # the edge of the hull is a little inside what was asked for where it is round
                found = [s.tree.ray_cast(Vector((x - back, 9 if top else -9, z)), Vector((0, -1 if top else 1, 0))) for s in (hull, slab)]
                if any(h[0] is not None for h in found):
                    return [h[0].y for h in found if h[0] is not None]
            return []
        full = min(np.interp(z, begins, [0.0, 0.45, 1.0]), np.interp(z, ends, [1.0, 0.0]))
        x = edge(z)
        x0, x3 = x - 0.10 - inside * full, min(x + 0.03 + reach * full, max(lead(z) + 0.06, x + 0.03))
        t0, t3 = max(level(x0, True)), max(level(x3, True) or level(x - 0.02, True))
        b0, b3 = min(level(x0, False)), min(level(x3, False) or [t3 - 0.18])
        x1, x2, up = x - 0.05 - 0.10 * full, x + 0.01 + 0.45 * (x3 - x - 0.01), 0.03 + rise * full
        line = lambda q: max(t0 + (t3 - t0) * (q - x0) / (x3 - x0) + up, max(level(q, True) or [-9]) + 0.045)            # straight from the hull to the wing, and above whatever lies there: the crease, or the front edge of the wing
        under = min(t3 - 0.20 - low * full, b3 - 0.06 - 0.22 * full)
        return [(x0, t0 + 0.022), (x1, line(x1)), (x2, line(x2)), (x3, t3 + 0.024)], [(x3, b3 - 0.024), (x2, under), (x0 + 0.06, under - 0.22 * full), (x0 - 0.06, min(t0 - 0.16, max(b0 + 0.25, under - 0.3))), (x0 - 0.06, t0 - 0.12)]
    body = lofted([(z, sum(around(z), [])) for z in sorted({*begins, *ends, *more, *(round(float(q), 2) for q in np.arange(begins[0] + 0.4, begins[2] + 1.0, 0.4))})], tag)
    straps = []
    for z in spars:
        for side in (0, 1):
            line = lambda q: around(q)[side][:4 if side == 0 else 3]
            t = lofted([(z + dz, off(line(z + dz), 0.050) + off(line(z + dz), -0.03)[::-1]) for dz in (-0.21, 0.21)], tag, 0.014)
            for q in t.data.polygons:
                q.material_index = NUMBER[SHADE]
            straps.append(t)
            for a, e in zip(line(z), line(z)[1:]):
                a, e = Vector((*a, z)), Vector((*e, z))
                out = Vector((-(e - a).y, (e - a).x, 0)).normalized()
                straps += [bolt((a + e) / 2 + 0.050 * out + Vector((0, 0, dz)), out) for dz in (-0.11, 0.11)]
    return body, straps
