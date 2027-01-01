"""What the three drawings of the Bulwark share: hulls through half sections with a shell over them, engines, doors, panes, and a look from several sides in one run.
  VIEWS="main;-40,18;150,20;0,89;-35,-28" bash out/draw/draft.sh out/draw/bulwark/b.py      BARE=1: only the hull"""
import os
import sys
sys.path[:0] = ["tools/draw", "tools/space"]
import bmesh
import numpy as np
from mathutils import Matrix, Vector
from ship_drawing import *                                                        # noqa: F401,F403
from facets import cage, thing, chamfered
from flowing import bent, rows_through, rounded_creases, painted_faces, louvres, slots, jets, outline, lip, well
from detail import Skin, antenna, shrunk, hatch                                   # noqa: F401

BARE = bool(os.environ.get("BARE"))


import ship_drawing
PLACE = []


def one_place(wait=ship_drawing.wait_for_a_place):
    """The same place for all pictures of a run, kept until the program ends: with many waiting, a second turn may never come."""
    if not PLACE:
        PLACE.append(wait())
    return PLACE[0]


ship_drawing.wait_for_a_place = one_place


def show(path, ship, **how):
    views = os.environ.get("VIEWS")
    if not views:
        return draw(path, ship, **how)
    for v in views.split(";"):
        if v == "main":
            os.environ.pop("VKPLAY_VIEW", None)
            draw(path, ship, **how)
            continue
        os.environ["VKPLAY_VIEW"] = v
        draw(path, ship, **{**how, "notes": [], "sun": (-28, -38) if float(v.split(",")[1]) < 0 else how.get("sun", (-28, 40))})


def prism_y(points, lo=-20, hi=20, what="metal"):
    """points: (x, z) from above"""
    return loft([[(x, y, z) for x, z in points] for y in (lo, hi)], what)


def prism_x(points, lo=-30, hi=30, what="metal"):
    """points: (z, y) from the side"""
    return loft([[(x, y, z) for z, y in points] for x in (lo, hi)], what)


def farther(p, out):
    """Half a section (from the top in the middle to the bottom in the middle), every side moved outwards by `out`."""
    p = [Vector(q) for q in p]
    n = [Vector((-(b - a).y, (b - a).x)).normalized() for a, b in zip(p, p[1:])]      # clockwise on the right side: outwards is to the left of the way
    n = [q if q.dot((a + b) / 2 - Vector((0, 0))) > 0 or abs(q.x) < 1e-6 else -q for q, a, b in zip(n, p, p[1:])]
    n = [Vector((q.x, 1 if k == 0 else -1)) if abs(q.x) < 1e-6 else q for k, q in enumerate(n)]
    r = [Vector((0, p[0].y + out))]
    for a, b, q in zip(n, n[1:], p[1:]):
        m = a + b
        r.append(q + m * (out / max(m.dot(a), 0.3)))
    return [tuple(q) for q in r] + [(0, p[-1].y - out)]


def hull(rows, out=0.0, ahead=0.0, behind=0.0, soft=0.05, step=1.5, stuff="metal", crease=0.0):
    """rows: (z, half a section). out: how much farther out on all sides, ahead: and at the bow."""
    r = [(z - (ahead if k == 0 else 0) + (behind if k == len(rows) - 1 else 0), farther(p, out) if out else list(p)) for k, (z, p) in enumerate(rows)]
    b = cage(rows_through(bent(r, soft), step)[0])
    painted_faces(b, stuff)
    if crease:
        rounded_creases(b, crease, 6, 2)
    return thing(b)


def rounded_edges(t, width=0.05, least=14):
    b = bmesh.new()
    b.from_mesh(t.data)
    bmesh.ops.dissolve_limit(b, angle_limit=0.004, verts=b.verts, edges=b.edges)
    rounded_creases(b, width, least, 2)
    b.to_mesh(t.data)
    b.free()
    return t


class Planes:
    """A body of nothing but flat faces: what lies behind all of these planes. Each is said by three places on it, or by (place, normal); those that lean to a side are there on both sides. `inside`: a place in it."""

    def __init__(self, inside, **named):
        self.inside, self.sides = Vector(inside), []
        for name, p in named.items():
            p = [Vector(q) for q in p]
            n = (p[1] - p[0]).cross(p[2] - p[0]).normalized() if len(p) == 3 else p[1].normalized()
            if n.dot(self.inside - p[0]) > 0:
                n = -n
            for s in (1, -1) if abs(n.x) > 1e-6 else (1,):
                self.sides.append((name, Vector((s * n.x, n.y, n.z)), n.dot(p[0])))

    def solid(self, out=0.0, stuff="metal", crease=0.0, other=None, **more):
        """out: how much farther out every plane is, more: for some by name; other: {name: substance}."""
        from itertools import combinations
        n = np.array([q[1][:] for q in self.sides])
        d = np.array([q[2] + more.get(q[0], out) for q in self.sides])
        points = []
        for i, j, k in combinations(range(len(n)), 3):
            m = n[[i, j, k]]
            if abs(np.linalg.det(m)) < 1e-5:
                continue
            q = np.linalg.solve(m, d[[i, j, k]])
            if (n @ q - d < 1e-5).all() and not any(np.abs(q - r).max() < 1e-4 for r in points):
                points.append(q)
        b = bmesh.new()
        verts = [b.verts.new(q) for q in points]
        made = bmesh.ops.convex_hull(b, input=verts)
        bmesh.ops.delete(b, geom=[v for v in {*made["geom_interior"], *made["geom_unused"]} if isinstance(v, bmesh.types.BMVert)], context="VERTS")
        bmesh.ops.recalc_face_normals(b, faces=b.faces)
        bmesh.ops.dissolve_limit(b, angle_limit=0.002, verts=b.verts, edges=b.edges)
        b.normal_update()
        from shapes import NUMBER
        for f in b.faces:
            name = self.sides[int(np.argmax(n @ np.array(f.normal[:])))][0]
            f.material_index = NUMBER[(other or {}).get(name, stuff)]
        if crease:
            rounded_creases(b, crease, 6, 2)
        return thing(b)


def level(z0, y0, z1, y1):
    """Three places of a plane that runs straight across the ship, from (z0, y0) to (z1, y1) seen from the side."""
    return ((0, y0, z0), (1, y0, z0), (0, y1, z1))


def upright(x0, z0, x1, z1):
    """The same seen from above: a wall from (x0, z0) to (x1, z1)."""
    return ((x0, 0, z0), (x0, 1, z0), (x1, 0, z1))


def both(make):
    return [q for s in (1, -1) for q in make(s)]


def put(things, m):
    return [moved(t, m) for t in things]


# ---------------------------------------------------------------- engines
def engine(x, y, w, h, z0, z1, stuff="metal", corner=0.55, root=0.60, drop=0.0, ribs=(), deep=2.4, lean=0.45, vanes=(-0.42, 0.0, 0.42)):
    """A block that grows out of the hull at z0 and ends at z1; w, h: half of it. Its mouth is hollow and glows."""
    c = corner * min(w, h)
    ring = lambda k, z, up=0.0, back=0.0: [(x + a * k, y + up + q * k, z - back * q * k / h) for a, q in chamfered(w, h, c)]
    l = z1 - z0
    e = loft([ring(root, z0, drop), ring(0.97, z0 + 0.28 * l, 0.3 * drop), ring(1.0, z0 + 0.45 * l), ring(0.96, z1 - 2.0), ring(0.80, z1, 0, lean)], stuff)
    hollow = lambda: loft([ring(0.56, z1 - deep), ring(0.70, z1 - 0.5, 0, 0.3), ring(0.74, z1 + 1.6, 0, lean)], "duct")
    cut(e, hollow())
    out = [e, loft([ring(0.54, z1 - deep + 0.04), ring(0.54, z1 - deep + 0.12)], "glow")]
    for k in vanes:
        out.append(box((x, y + k * 0.62 * h, z1 - 1.25), (1.18 * w, 0.05, 0.9), "duct"))
    for z in ribs:                                                               # rings around the bare end, open inside
        k = np.interp(z, [z1 - 2.0, z1], [0.96, 0.80]) if z > z1 - 2.0 else np.interp(z, [z0 + 0.45 * l, z1 - 2.0], [1.0, 0.96])
        r = loft([ring(k + 0.028, z), ring(k + 0.018, z + 0.15)], "steel")
        cut(r, loft([ring(k - 0.06, z - 0.5), ring(k - 0.06, z + 0.6)], "steel"))
        out.append(r)
    return out


def roof(line, rings, stuff="paint", ends=None, soft=0.05):
    """Armour over something: its outline (x, y), closed and as thick as armour is; rings: (z, size, up). ends: prisms that cut it to length."""
    t = loft([[(a * k, b * k + up, z) for a, b in line] for z, k, up in rings], stuff)
    for e in ends or ():
        cut(t, e)
    return rounded_edges(t, soft)


# ---------------------------------------------------------------- what lies in a skin. All return (what is cut out, what is put in)
def door(m, w, l, leaf="paint", halves=True, corner=0.16, rim="metal"):
    p = outline(w, l, corner)
    out = [lip(m, p, 0.055, 0.016, rim), moved(loft([[(x * 0.985, y, z * 0.992) for x, z in p] for y in (-0.10, 0.006)], leaf), m)]
    if halves:
        out.append(moved(box((0, 0.004, 0), (0.030, 0.012, l - 0.10), "gap"), m))
    return [well(m, p, 0.16)], out


def lids(m, across, along, size=0.72, gap=0.07, leaf="paint"):
    """A launcher that is shut: small lids in rows in one sunken field."""
    w, l = across * size + (across + 1) * gap, along * size + (along + 1) * gap
    p = outline(w, l, 0.14)
    out = [lip(m, p, 0.05, 0.014, "metal")]
    for i in range(across):
        for k in range(along):
            x, z = (i - (across - 1) / 2) * (size + gap), (k - (along - 1) / 2) * (size + gap)
            out.append(moved(loft([[(x + a, y, z + b) for a, b in outline(size * q, size * q, 0.12)] for y, q in ((-0.14, 1.0), (-0.004, 1.0))], leaf), m))
            out.append(moved(box((x, 0.0, z - 0.3 * size), (0.20, 0.012, 0.030), "metal"), m))
    return [well(m, p, 0.15, stuff="dark")], out


def pane(m, p, frame=0.03, deep=0.07):
    """A flat pane in a frame; p: its corners (x, z) in the frame m."""
    low, high = shrunk(p, 0.006), 0.0
    return [well(m, p, deep)], [lip(m, p, frame, 0.012, "metal"), moved(loft([[(x, y, z) for x, z in low] for y in (-0.055, -0.045)], "glass"), m), moved(loft([[(x, y, z) for x, z in low] for y in (-0.069, -0.061)], "bay"), m)]


def eye(x, y, z, r=0.3):
    """A lens that looks ahead."""
    m = Matrix.Translation((x, y, z)) @ Matrix.Rotation(math.pi, 4, "X")
    return [moved(lathe([(0, 0.0), (r, 0.0), (r, 0.22), (r * 0.82, 0.24), (r * 0.78, 0.10), (0, 0.10)][::-1], 24, (0, 0, 0), "steel"), m), moved(lathe([(0, 0.0), (r * 0.77, 0.0), (r * 0.6, 0.12), (0, 0.16)][::-1], 24, (0, 0, 0), "visor"), m.copy())]


class Fitted:
    """Collects what is cut into one body, and cuts it once."""

    def __init__(self, t):
        self.t, self.holes, self.inside = t, [], []

    def add(self, made):
        self.holes += made[0]
        self.inside += made[1]

    def done(self):
        for h in self.holes:
            cut(self.t, h)
        return [self.t] + self.inside


# ---------------------------------------------------------------- on bodies out of planes
def slats(m, w, l):
    """Where heat goes out: dark slats, so that the sun does not make a white window of them."""
    return louvres(m, w, l, 0.20, 0.22, fin="metal")


def slit(body_, P, tool, out, deep=0.30):
    """A narrow gap in the shell wherever `tool` crosses its skin, so deep."""
    cut(tool, P.solid(out - deep, "gap"))
    return cut(body_, tool)


def band(P, tool, out, stuff="orange"):
    """Paint: what of the skin lies within `tool`, a hair above it."""
    t = P.solid(out + 0.008, stuff, 0.06)
    cut(t, tool, "INTERSECT")
    return cut(t, P.solid(out - 0.10, stuff))                                    # only a skin: what lies under a hood has to be seen


def strip(p, q, width):
    """The side view of a strip from p to q (z, y), so wide along z."""
    return [(p[0] - width / 2, p[1]), (p[0] + width / 2, p[1]), (q[0] + width / 2, q[1]), (q[0] - width / 2, q[1])]


def cap(x, y, w, h, z0, z1, corner=0.32, low=0.1, thick=0.30, slant=1.4, stuff="paint"):
    """Armour over the upper half of an engine, cut in a slant behind."""
    c = corner * min(w, h)
    o, i = thick, 0.03
    half = [(w - c + 0.41 * o, h + o), (w + o, h - c + 0.41 * o), (w + o, low)], [(w + i, low), (w + i, h - c), (w - c, h + i)]
    line = [*half[0], *half[1], *[(-a, b) for a, b in reversed(half[1])], *[(-a, b) for a, b in reversed(half[0])]]
    t = loft([[(x + a, y + b, z) for a, b in line] for z in (z0, z1)], stuff)
    cut(t, prism_x([(z1 - slant, y - 9), (z1 + 9, y - 9), (z1 + 9, y + h + 1), (z1, y + h + 1)]))
    return rounded_edges(t, 0.05)


def cab(P, panes, stuff="paint"):
    """A small house with flat panes. panes: (from where a ray comes, which way, along, width, length)."""
    t = P.solid(0, stuff, 0.04)
    G, F = Skin([t]), Fitted(t)
    for start, way, along, w, l in panes:
        m = G.hit(start, way, along)
        F.add(pane(m, outline(w, l, 0.09)))
    return F.done()


def tank(a, r, l, stuff="duct"):
    """A pressure tank that lies along the ship, with two straps."""
    k = r * 0.55
    out = [lathe([(0, 0), (0.55 * r, 0.03), (0.86 * r, 0.3 * k), (r, k), (r, l - k), (0.86 * r, l - 0.3 * k), (0.55 * r, l - 0.03), (0, l)], 24, a, stuff)]
    for z in (0.28 * l, 0.72 * l):
        out.append(lathe([(r * 0.9, z - 0.07), (r + 0.03, z - 0.07), (r + 0.03, z + 0.07), (r * 0.9, z + 0.07)], 24, a, "steel"))
    return out


def collar(P, H, out, until, wide=0.13, high=0.17):
    """What holds a small house on a hull: a rim of metal all around its foot."""
    t = P.solid(wide, "metal", 0.03)
    cut(t, H.solid(out + high, "metal"), "INTERSECT")
    return cut(t, box((0, 0, until + 20), (40, 40, 40), "metal"))                 # only as far as the house stands above the hull


def belly(S, legs, lamps=()):
    """What a dark belly shows: the doors of its landing gear and a few lamps. legs: (x, z, width, length). Returns holes, things."""
    holes, things = [], []
    for x, z, w, l in legs:
        h, i = door(S.hit((x, -20, z), (0, 1, 0), (0, 0, 1)), w, l, "metal", rim="duct")
        holes += h
        things += i
    for x, z in lamps:
        things += lamp(S.hit((x, -20, z), (0, 1, 0), (0, 0, 1)), 0.13, 3.4)
    return holes, things
