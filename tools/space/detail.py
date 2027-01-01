"""What lies on the plates of a ship out of flat planes (facets.py): the second and the third size of things. Philipp, 2026-12-31: "their 3D models are still extremely crude looking". The first two had a good outline, then
seams, and nothing between them. Everything here is a thing one could name: armour that is screwed on, radiators, hatches, thrusters, pipes. Metres; what one sees from the pilot's camera is 10 cm and more, the rest is for the hall."""
import math

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

from facets import chamfered, frame_at, thing
from shapes import NUMBER, body, box, lathe, loft, moved, pipe

SHELL, LINE, LOWER, DARK, STEEL, MACHINE, SHADE, SEAM = "paint", "orange", "metal", "dark", "steel", "duct", "rubber", "seat"


class Skin:
    """The hull as it is, to put things on it."""

    def __init__(self, things):
        v, f = [], []
        for t in things:
            n = len(v)
            v += [x.co.copy() for x in t.data.vertices]
            f += [[n + i for i in p.vertices] for p in t.data.polygons]
        self.tree = BVHTree.FromPolygons(v, f)

    def down(self, x, z, along=(0, 0, 1), sink=0.0):
        """The frame of the place that one hits from above: y out of the hull, z along."""
        return self.hit((x, 12, z), (0, -1, 0), along, sink)

    def up(self, x, z, along=(0, 0, 1), sink=0.0):
        return self.hit((x, -12, z), (0, 1, 0), along, sink)

    def side(self, y, z, along=(0, 0, 1), sink=0.0):
        return self.hit((20, y, z), (-1, 0, 0), along, sink)

    def hit(self, start, way, along, sink=0.0):
        at, n, _, _ = self.tree.ray_cast(Vector(start), Vector(way))
        if at is None:
            raise RuntimeError(f"nothing of the hull at {start}")
        if n.dot(Vector(way)) > 0:
            n = -n
        y = n.normalized()
        z = (Vector(along) - y * y.dot(Vector(along))).normalized()
        m = Matrix((y.cross(z), y, z)).transposed().to_4x4()
        m.translation = at - y * sink
        return m


# ---------------------------------------------------------------- on one plate

def faces_of(b, right=True):
    """The faces of a cage, to be chosen by where they lie: [(strip, its middle, normal, corners)]."""
    strip = b.faces.layers.int["strip"]
    out = []
    for f in b.faces:
        m = f.calc_center_median()
        if right and m.x < -1e-3:
            continue
        out.append((f[strip], m, f.normal.copy(), [v.co.copy() for v in f.verts]))
    return out


def plane_of(corners, normal, lift):
    """Corners in the plane of the plate: (frame, [(x, z), ...]). The frame's z runs back along the hull, its origin lies `lift` above the middle."""
    middle = sum(corners, Vector()) / len(corners)
    y = normal.normalized()
    z = Vector((0, 0, 1)) - y * y.z
    z = z.normalized() if z.length > 0.2 else Vector((0, 1, 0))
    m = Matrix((y.cross(z), y, z)).transposed().to_4x4()
    m.translation = middle + y * lift
    back = m.inverted()
    return m, [((back @ c).x, (back @ c).z) for c in corners]


def area(p):
    return 0.5 * sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(p, p[1:] + p[:1]))


def round_(p):
    return p if area(p) > 0 else p[::-1]


def within(p, by):
    """A convex outline, smaller by so much at each side; `by`: a number, or one for each side. None if nothing is left."""
    p = round_(p)
    n = len(p)
    out = p
    for i in range(n):
        a, b = p[i], p[(i + 1) % n]
        l = math.hypot(b[0] - a[0], b[1] - a[1])
        if l < 1e-6:
            continue
        q = ((a[1] - b[1]) / l, (b[0] - a[0]) / l)                             # inwards
        out = clip(out, q, a[0] * q[0] + a[1] * q[1] + (by if not hasattr(by, "__len__") else by[i]))
        if out is None:
            return None
    return out


def clip(p, n, d):
    """What of a convex outline lies where n.x >= d."""
    out = []
    for a, b in zip(p, p[1:] + p[:1]):
        da, db = a[0] * n[0] + a[1] * n[1] - d, b[0] * n[0] + b[1] * n[1] - d
        if da >= 0:
            out.append(a)
        if da * db < 0:
            k = da / (da - db)
            out.append((a[0] + k * (b[0] - a[0]), a[1] + k * (b[1] - a[1])))
    out = [q for i, q in enumerate(out) if math.hypot(q[0] - out[i - 1][0], q[1] - out[i - 1][1]) > 1e-4]
    return out if len(out) > 2 and abs(area(out)) > 1e-3 else None


def pieces(p, cuts, gap=0.03):
    """The outline cut along lines, each (point, which way the line runs), with a gap between the pieces."""
    done = [round_(p)]
    for at, way in cuts:
        l = math.hypot(*way)
        n = (-way[1] / l, way[0] / l)
        d = at[0] * n[0] + at[1] * n[1]
        done = [q for one in done for q in (clip(one, n, d + gap / 2), clip(one, (-n[0], -n[1]), -d + gap / 2)) if q]
    return done


def clipped(p, c):
    """Its corners cut off by c."""
    out = []
    n = len(p)
    for i in range(n):
        a, b, d = p[i - 1], p[i], p[(i + 1) % n]
        for q in (a, d):
            l = math.hypot(q[0] - b[0], q[1] - b[1])
            k = min(c / l, 0.33)
            out.append((b[0] + k * (q[0] - b[0]), b[1] + k * (q[1] - b[1])))
    return out


def blunted(p, c=0.10, frame=0.075):
    """The same for what gets a frame inside: sharp corners lose as much more as that needs, or its inner edge would cross itself there, and a floor in it lies beside it."""
    n, out = len(p), []
    for i in range(n):
        b = p[i]
        ways = [(q[0] - b[0], q[1] - b[1]) for q in (p[i - 1], p[(i + 1) % n])]
        l = [math.hypot(*w) for w in ways]
        angle = math.acos(max(-1.0, min(1.0, (ways[0][0] * ways[1][0] + ways[0][1] * ways[1][1]) / (l[0] * l[1]))))
        cut = max(c, (frame * math.tan((math.pi - angle) / 4) + 0.005) / math.sin(angle / 2))
        out += [(b[0] + min(cut / k, 0.33) * w[0], b[1] + min(cut / k, 0.33) * w[1]) for w, k in zip(ways, l)]
    return out


def slab_on(m, p, high, stuff=SHELL, edge=None, low=-0.012):
    """A plate with this outline (x, z) and a rounded edge, as high as this above the frame."""
    p = round_(p)
    e = min(high * 0.55, 0.022) if edge is None else edge
    rings = [(low, 0.0), (high - e, 0.0), (high - 0.42 * e, 0.24 * e), (high, e)]
    v, f, s = [], [], []
    n = len(p)
    for y, by in rings:
        q = p if by == 0 else shrunk(p, by)
        v += [(a, y, b) for a, b in q]
    for r in range(len(rings) - 1):
        for i in range(n):
            f.append((r * n + i, r * n + (i + 1) % n, (r + 1) * n + (i + 1) % n, (r + 1) * n + i)), s.append(stuff)
    f += [tuple(range(n)), tuple(3 * n + i for i in range(n))]
    s += [stuff, stuff]
    return moved(body(v, f, s), m)


def shrunk(p, by):
    """Each corner moved inwards; as many corners as before."""
    n, out = len(p), []
    for i in range(n):
        a, b, c = p[i - 1], p[i], p[(i + 1) % n]
        u, w = (b[0] - a[0], b[1] - a[1]), (c[0] - b[0], c[1] - b[1])
        lu, lw = max(math.hypot(*u), 1e-9), max(math.hypot(*w), 1e-9)
        nu, nw = (-u[1] / lu, u[0] / lu), (-w[1] / lw, w[0] / lw)
        s = (nu[0] + nw[0], nu[1] + nw[1])
        k = by * 2 / max(s[0] ** 2 + s[1] ** 2, 0.5)
        out.append((b[0] + s[0] * k, b[1] + s[1] * k))
    return out


def screws(m, p, inset, high, pitch=0.42, r=0.017):
    """Heads along the inside of an outline."""
    q = within(p, inset)
    out = []
    if q is None:
        return out
    for a, b in zip(q, q[1:] + q[:1]):
        l = math.hypot(b[0] - a[0], b[1] - a[1])
        many = max(1, round(l / pitch))
        for i in range(many):
            k = i / many
            out.append(moved(lathe([(0, 0.006), (r * 0.8, 0.006), (r, 0.0), (r, -0.006)], 6, (0, 0, 0), STEEL), m @ Matrix.Translation((a[0] + k * (b[0] - a[0]), high, a[1] + k * (b[1] - a[1]))) @ Matrix.Rotation(-math.pi / 2, 4, "X")))
    return out


def armour(corners, normal, margin=0.16, cuts=(), high=0.045, stuff=SHELL, corner=0.12, lift=0.028, holes=0.42, some=None):
    """Panels that are screwed onto a plate. cuts: in the plane of the plate, metres from its middle, z along the hull. some: numbers of the pieces that are there; the others show what is below."""
    m, p = plane_of(corners, normal, lift)
    q = within(p, margin)
    out = []
    if q is None:
        return out
    for i, one in enumerate(pieces(q, cuts)):
        if some is not None and i not in some or abs(area(one)) < 0.05:
            continue
        one = clipped(one, corner)
        out.append(slab_on(m, one, high, stuff))
        if holes:
            out += screws(m, one, 0.07, high, holes)
    return out


def radiator(corners, normal, margin=0.18, step=0.085, high=0.05, lift=0.028, along=True, frame=SHADE, fin=STEEL, floor=DARK, part=None, bars=3):
    """Fins in a frame: how a ship gets rid of its heat out here. part: (from, to) of its length along the hull, 0 to 1."""
    m, p = plane_of(corners, normal, lift)
    q = within(p, margin)
    if q is None:
        return []
    if part:
        lo, hi = min(z for _, z in q), max(z for _, z in q)
        q = clip(clip(q, (0, 1), lo + part[0] * (hi - lo)), (0, -1), -(lo + part[1] * (hi - lo)))
    q = blunted(round_(q))
    inner = shrunk(q, 0.075)
    n = len(q)
    v = [(a, y, b) for ring, y in ((q, -0.01), (q, high - 0.012), (shrunk(q, 0.012), high), (shrunk(q, 0.063), high), (inner, high - 0.012), (inner, 0.004)) for a, b in ring]
    f = [(r * n + i, r * n + (i + 1) % n, (r + 1) * n + (i + 1) % n, (r + 1) * n + i) for r in range(5) for i in range(n)]
    out = [moved(body(v + [(a, 0.004, b) for a, b in inner], f + [tuple(6 * n + i for i in range(n))], [frame] * len(f) + [floor], outward=False), m)]
    axis = 0 if along else 1
    values = [c[axis] for c in inner]
    lo, hi = min(values) + 0.05, max(values) - 0.04
    for c in np.arange(lo, hi, step):
        cross = []
        for a, b in zip(inner, inner[1:] + inner[:1]):
            if (a[axis] - c) * (b[axis] - c) < 0:
                k = (c - a[axis]) / (b[axis] - a[axis])
                cross.append(a[1 - axis] + k * (b[1 - axis] - a[1 - axis]))
        if len(cross) == 2 and abs(cross[0] - cross[1]) > 0.12:
            mid, long_ = sum(cross) / 2, abs(cross[0] - cross[1]) - 0.03
            size = (0.016, high - 0.012, long_) if along else (long_, high - 0.012, 0.016)
            out.append(moved(box((c, (high - 0.012) / 2 + 0.002, mid) if along else (mid, (high - 0.012) / 2 + 0.002, c), size, fin), m))
    other = [c[1 - axis] for c in inner]
    for k in range(1, bars + 1):                                                 # bars across them
        d = min(other) + (max(other) - min(other)) * k / (bars + 1)
        cross = [a[axis] + (d - a[1 - axis]) / (b[1 - axis] - a[1 - axis]) * (b[axis] - a[axis]) for a, b in zip(inner, inner[1:] + inner[:1]) if (a[1 - axis] - d) * (b[1 - axis] - d) < 0]
        if len(cross) == 2:
            mid, long_ = sum(cross) / 2, abs(cross[0] - cross[1])
            out.append(moved(box((mid, high - 0.012, d) if along else (d, high - 0.012, mid), (long_, 0.02, 0.05) if along else (0.05, 0.02, long_), frame), m))
    return out


# ---------------------------------------------------------------- things with a name; m: where, y out of the hull, z back

def hatch(m, w, l, stuff=SHELL, handle=True, hinge=True, high=0.032):
    p = [(-w / 2, -l / 2), (w / 2, -l / 2), (w / 2, l / 2), (-w / 2, l / 2)]
    c = min(w, l) * 0.16
    out = [slab_on(m, clipped(round_([(a * 1.0 + math.copysign(0.05, a), b + math.copysign(0.05, b)) for a, b in p]), c + 0.02), high * 0.45, SEAM), slab_on(m, clipped(round_(p), c), high, stuff)]
    out += screws(m, p, 0.055, high, 0.30, 0.013)
    if hinge:
        out += [moved(box((s * w * 0.28, high + 0.005, -l / 2 - 0.01), (w * 0.20, 0.035, 0.07), STEEL, 0.008), m) for s in (1, -1)]
    if handle:
        out += [moved(box((0, high * 0.6, l * 0.27), (w * 0.34, 0.03, 0.10), DARK, 0.01), m), moved(box((0, high + 0.012, l * 0.27), (w * 0.26, 0.016, 0.028), STEEL, 0.005), m)]
    return out


def thruster(m, size=1.0, ways=((0, 1), (0, -1), (1, 0)), stuff=SHADE):
    """A block with small nozzles: how a ship turns where there is no air."""
    s = size
    q = clipped(round_([(-0.30 * s, -0.42 * s), (0.30 * s, -0.42 * s), (0.30 * s, 0.42 * s), (-0.30 * s, 0.42 * s)]), 0.12 * s)
    out = [slab_on(m, clipped(round_([(-0.38 * s, -0.52 * s), (0.38 * s, -0.52 * s), (0.38 * s, 0.52 * s), (-0.38 * s, 0.52 * s)]), 0.13 * s), 0.03 * s + 0.01, SEAM), slab_on(m, q, 0.17 * s, stuff, 0.05 * s)]
    out += screws(m, [(-0.36 * s, -0.50 * s), (0.36 * s, -0.50 * s), (0.36 * s, 0.50 * s), (-0.36 * s, 0.50 * s)], 0.03 * s, 0.03 * s + 0.01, 0.32 * s, 0.012 * s)
    bell = lambda r: [(0.42 * r, -0.10 * r), (0.55 * r, 0.05 * r), (0.80 * r, 0.55 * r), (1.0 * r, 1.15 * r), (0.90 * r, 1.15 * r), (0.62 * r, 0.55 * r), (0.34 * r, 0.02 * r), (0, 0.0)]
    for x, z in ways:                                                            # to the sides, a little outwards
        w = Vector((x, 0.42, z)).normalized()
        q = w.to_track_quat("Z", "Y").to_matrix().to_4x4()
        q.translation = Vector((x * 0.20 * s, 0.10 * s, z * 0.32 * s))
        out.append(moved(lathe(bell(0.095 * s), 16, (0, 0, 0), STEEL), m @ q))
    q = Vector((0, 1, 0)).to_track_quat("Z", "Y").to_matrix().to_4x4()
    q.translation = Vector((0, 0.15 * s, 0))
    out.append(moved(lathe(bell(0.10 * s), 16, (0, 0, 0), STEEL), m @ q))
    return out


def lens(m, r=0.11, stuff="glass"):
    """An eye of the ship: a collar and dark glass in it."""
    q = m @ Vector((0, 1, 0)).to_track_quat("Z", "Y").to_matrix().to_4x4()
    return [moved(lathe([(1.45 * r, -0.03), (1.45 * r, 0.25 * r), (1.30 * r, 0.42 * r), (1.05 * r, 0.42 * r), (0.98 * r, 0.20 * r)], 24, (0, 0, 0), STEEL), q),
            moved(lathe([(1.0 * r, 0.18 * r), (0.8 * r, 0.42 * r), (0.45 * r, 0.56 * r), (0, 0.60 * r)], 24, (0, 0, 0), stuff), q)]


def antenna(m, high=0.55, lean=0.35):
    """A blade, laid back."""
    out = [slab_on(m, clipped([(-0.06, -0.20), (0.06, -0.20), (0.06, 0.20), (-0.06, 0.20)], 0.04), 0.028, SEAM)]
    a = [(-0.022, 0.02, -0.15), (0.022, 0.02, -0.15), (0.022, 0.02, 0.15), (-0.022, 0.02, 0.15)]
    b = [(-0.008, high, -0.05 + lean), (0.008, high, -0.05 + lean), (0.008, high, 0.05 + lean), (-0.008, high, 0.05 + lean)]
    return out + [moved(loft([a, b], SHADE), m)]


def grip(m, long_=0.34, high=0.075):
    """A bar for hands."""
    return [moved(pipe([(0, -0.01, -long_ / 2), (0, high, -long_ / 2), (0, high, long_ / 2), (0, -0.01, long_ / 2)], 0.013, STEEL, 8), m)] + [moved(box((0, 0.008, s * long_ / 2), (0.06, 0.018, 0.06), STEEL, 0.005), m) for s in (1, -1)]


def grille(m, w, l, step=0.075, high=0.035, lean=0.5, frame=SHADE):
    """Slats in a frame, laid over like those of a shutter."""
    p = clipped(round_([(-w / 2, -l / 2), (w / 2, -l / 2), (w / 2, l / 2), (-w / 2, l / 2)]), 0.06)
    inner = shrunk(p, 0.055)
    n = len(p)
    v = [(a, y, b) for ring, y in ((p, -0.01), (p, high - 0.01), (shrunk(p, 0.010), high), (shrunk(p, 0.045), high), (inner, high - 0.012), (inner, 0.003)) for a, b in ring] + [(a, 0.003, b) for a, b in inner]
    f = [(r * n + i, r * n + (i + 1) % n, (r + 1) * n + (i + 1) % n, (r + 1) * n + i) for r in range(5) for i in range(n)]
    out = [moved(body(v, f + [tuple(6 * n + i for i in range(n))], [frame] * len(f) + [DARK], outward=False), m)]
    for z in np.arange(-l / 2 + 0.055 + step * 0.6, l / 2 - 0.055 - step * 0.3, step):
        out.append(moved(box((0, 0, 0), (w - 0.12, 0.010, step * 0.85), STEEL), m @ Matrix.Translation((0, high * 0.55, z)) @ Matrix.Rotation(lean, 4, "X")))
    return out


def channel(line, way, seed, ribs=0.62, r=0.035, stuff=STEEL):
    """Machinery in a groove along the hull. line: points on its floor from the front to the back; way(z): which way it opens. Pipes, brackets, and now and then a box."""
    rng = np.random.default_rng(seed)
    p = [Vector(q) for q in line]
    out = []
    at = [0.0]
    for a, b in zip(p, p[1:]):
        at.append(at[-1] + (b - a).length)
    def place(s):
        i = max(j for j in range(len(p) - 1) if at[j] <= s + 1e-9)
        k = (s - at[i]) / (at[i + 1] - at[i])
        return p[i].lerp(p[i + 1], k), (p[i + 1] - p[i]).normalized()
    up = lambda s: way.cross(place(s)[1]).normalized()
    for high, thick, what in ((0.055, r, stuff), (-0.045, r * 0.72, DARK), (0.0, r * 0.5, "copper")):
        out.append(pipe([tuple(place(s)[0] + up(s) * high + way * (thick + 0.015)) for s in np.linspace(0.05, at[-1] - 0.05, len(p) * 3)], thick, what, 8))
    s = 0.25
    while s < at[-1] - 0.3:
        c, t = place(s)
        m = Matrix((up(s), way, t)).transposed().to_4x4()
        m.translation = c
        if rng.random() < 0.26 and s < at[-1] - 1.2:                              # a box between two brackets
            l = float(rng.uniform(0.34, 0.62))
            out += [moved(box((0, 0.07, l / 2), (0.17, 0.13, l), MACHINE, 0.02), m), moved(box((0.0, 0.14, l * 0.35), (0.09, 0.02, 0.09), STEEL, 0.006), m), moved(box((0.0, 0.14, l * 0.65), (0.05, 0.025, 0.05), LINE, 0.006), m)]
            s += l + 0.12
        else:
            out.append(moved(box((0, 0.045, 0), (0.20, 0.10, 0.035), LOWER, 0.008), m))
            s += ribs * float(rng.uniform(0.75, 1.2))
    return out


def ram(a, b, r=0.035):
    """A hydraulic cylinder from a to b."""
    a, b = Vector(a), Vector(b)
    c = a.lerp(b, 0.58)
    return [pipe([tuple(a), tuple(c)], r, LOWER, 12), pipe([tuple(c), tuple(b)], r * 0.55, STEEL, 10), pipe([tuple(a.lerp(b, 0.54)), tuple(a.lerp(b, 0.60))], r * 1.25, STEEL, 12)]
