"""Hulls that flow: the same few rows of corners as in facets.py, but what lies between two rows is a curve through all of them, and creases are a little round. No plate is a body of its own: a hull is one skin, its seams are
engraved by plated.py, and whatever sits in it sits in a hole. Philipp, 2026-12-31, about hulls out of raised plates with dark gaps: "still looks too cartoonish"; black outlines around white shapes are what a cartoon is."""
import math

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

from facets import cage, chamfered, frame_at, thing
from shapes import NUMBER, SUBSTANCES, body, box, cut, lathe, loft, moved, pipe


# book-begin: flow
def slopes_of(z, p):
    """How fast a curve rises at each of its points so that it never swings over them (Fritsch and Carlson): straight stays straight."""
    h, d = np.diff(z), None
    d = np.diff(p, axis=0) / h.reshape((-1,) + (1,) * (p.ndim - 1))
    m = np.zeros_like(p)
    for i in range(1, len(z) - 1):
        a, b = 2 * h[i] + h[i - 1], h[i] + 2 * h[i - 1]
        same = d[i - 1] * d[i] > 0
        with np.errstate(divide="ignore", invalid="ignore"):
            m[i] = np.where(same, (a + b) / (a / d[i - 1] + b / d[i]), 0)
    m[0], m[-1] = d[0], d[-1]
    return m


class Curve:
    """Numbers along z, through given ones."""

    def __init__(self, z, p):
        self.z, self.p = np.array(z, float), np.array(p, float)
        self.m = slopes_of(self.z, self.p)

    def __call__(self, z):
        z = np.clip(np.asarray(z, float), self.z[0], self.z[-1])
        i = np.clip(np.searchsorted(self.z, z, "right") - 1, 0, len(self.z) - 2)
        h = self.z[i + 1] - self.z[i]
        t = (z - self.z[i]) / h
        put = (lambda x: x.reshape(x.shape + (1,) * (self.p.ndim - 1))) if self.p.ndim > 1 else (lambda x: x)
        t, h = put(t), put(h)
        return (2 * t**3 - 3 * t**2 + 1) * self.p[i] + (t**3 - 2 * t**2 + t) * h * self.m[i] + (3 * t**2 - 2 * t**3) * self.p[i + 1] + (t**3 - t**2) * h * self.m[i + 1]
# book-end: flow


def rows_through(rows, step=0.5):
    """rows as `cage` wants them, but more of them: a curve through each corner."""
    z = np.array([r[0] for r in rows], float)
    p = np.array([[(*q, 0)[:3] for q in r[1]] for r in rows], float)
    c = Curve(z, p)
    at = np.unique(np.concatenate([np.linspace(a, b, max(1, round((b - a) / step)) + 1) for a, b in zip(z, z[1:])]))
    return [(float(a), [tuple(map(float, q)) for q in c(a)]) for a in at], c


def bent(rows, soft=0.45):
    """Rows whose faces stay flat: a curve only close to each row, where one face turns into the next."""
    mixed = lambda a, e, z: [tuple(p + (q - p) * (z - a[0]) / (e[0] - a[0]) for p, q in zip((*u, 0)[:len(v)], (*v, 0)[:len(u)])) for u, v in zip(a[1], e[1])]
    out = [rows[0]]
    for before, here, behind in zip(rows, rows[1:], rows[2:]):
        s = min(soft, (here[0] - before[0]) / 5, (behind[0] - here[0]) / 5)
        out += [(z, mixed(before, here, z)) for z in (here[0] - 2 * s, here[0] - s)] + [(z, mixed(here, behind, z)) for z in (here[0] + s, here[0] + 2 * s)]
    return [*out, rows[-1]]


def rounded_creases(b, width, least=10.0, segments=3, only=None, material=-1):
    """Edges where two faces meet at an angle become round. only(edge) -> bool. material: a number of NUMBER; -1: of what lies beside them; without it Blender takes the first stuff, and dark things get edges in the light paint."""
    edges = [e for e in b.edges if len(e.link_faces) == 2 and e.calc_face_angle(0) > math.radians(least) and (only is None or only(e))]
    if edges:
        bmesh.ops.bevel(b, geom=edges + list({v for e in edges for v in e.verts}), offset=width, offset_type="OFFSET", segments=segments, profile=0.5, affect="EDGES", clamp_overlap=True, loop_slide=True, material=material)
    return b


def painted_faces(b, stuff):
    """stuff: a substance, or function (strip, middle, normal) -> substance."""
    strip = b.faces.layers.int["strip"]
    b.normal_update()
    for f in b.faces:
        m = f.calc_center_median()
        f.material_index = NUMBER[stuff if isinstance(stuff, str) else stuff(f[strip], Vector((abs(m.x), m.y, m.z)), f.normal)]
    return b


def shell(rings, stuff="paint", step=0.5, crease=0.03, least=10.0, caps=True):
    """Over rings of corners [(z, [(x, y), ...])], not mirrored, a curve through each corner."""
    z = np.array([r[0] for r in rings], float)
    c = Curve(z, np.array([r[1] for r in rings], float))
    at = np.unique(np.concatenate([np.linspace(a, e, max(1, round((e - a) / step)) + 1) for a, e in zip(z, z[1:])]))
    b = bmesh.new()
    strip = b.faces.layers.int.new("strip")
    v = [[b.verts.new((x, y, float(a))) for x, y in c(a)] for a in at]
    n = len(v[0])
    for i in range(len(v) - 1):
        for k in range(n):
            b.faces.new([v[i][k], v[i][(k + 1) % n], v[i + 1][(k + 1) % n], v[i + 1][k]])[strip] = k
    if caps:
        b.faces.new(v[0])[strip], b.faces.new(v[-1][::-1])[strip] = -1, -2
    bmesh.ops.recalc_face_normals(b, faces=b.faces)
    if caps and b.calc_volume(signed=True) < 0:
        bmesh.ops.reverse_faces(b, faces=b.faces)
    painted_faces(b, stuff)
    if crease:
        rounded_creases(b, crease, least)
    return thing(b)


def wing(root, tip, thick0, thick1, stuff="paint", crease=0.03, parts=6):
    """A thick slab with sharp ends between two chords (x, y, [z, ...]); its first and last strips fall off to the edges."""
    b = bmesh.new()
    strip = b.faces.layers.int.new("strip")
    n = len(root[2])
    ring = []
    for i in range(parts + 1):
        k = i / parts
        t = thick0 + (thick1 - thick0) * k
        x, y = root[0] + (tip[0] - root[0]) * k, root[1] + (tip[1] - root[1]) * k
        z = [a + (c - a) * k for a, c in zip(root[2], tip[2])]
        ring.append([b.verts.new((x, y + s * (t if 0 < j < n - 1 else 0.16 * t), z[j])) for s in (1, -1) for j in (range(n) if s > 0 else reversed(range(n)))])
    m = 2 * n
    for a, c in zip(ring, ring[1:]):
        for k in range(m):
            b.faces.new([a[k], a[(k + 1) % m], c[(k + 1) % m], c[k]])[strip] = k
    for r in (ring[0], ring[-1]):
        b.faces.new(r)[strip] = 999
    bmesh.ops.recalc_face_normals(b, faces=b.faces)
    if b.calc_volume(signed=True) < 0:
        bmesh.ops.reverse_faces(b, faces=b.faces)
    painted_faces(b, stuff)
    rounded_creases(b, crease, 6.0)
    return thing(b)


def right_half(t, keep=1e-5):
    """Only what lies right of the middle; the other half is its mirror image, and both share their pictures."""
    b = bmesh.new()
    b.from_mesh(t.data)
    bmesh.ops.bisect_plane(b, geom=[*b.verts, *b.edges, *b.faces], dist=1e-5, plane_co=(0, 0, 0), plane_no=(-1, 0, 0), clear_outer=True)
    b.to_mesh(t.data)
    b.free()
    return t


def beyond(t, x):
    """(what lies between -x and x, what lies right of x): for a ship whose two sides differ in the middle only."""
    out = []
    for planes in (((x, 1), (-x, -1)), ((x, -1),)):
        b = bmesh.new()
        b.from_mesh(t.data)
        for at, keeps in planes:
            bmesh.ops.bisect_plane(b, geom=[*b.verts, *b.edges, *b.faces], dist=1e-5, plane_co=(at, 0, 0), plane_no=(keeps, 0, 0), clear_outer=True)
        out.append(thing(b))
        out[-1]["unlike"] = True                                  # fittings.hidden looks at both sides of it
        if "tag" in t:
            out[-1]["tag"] = t["tag"]
    return out


# ---------------------------------------------------------------- what is sunk into a skin: (what is cut out of it, what stands in the hole). Frame m: y out of the skin, z back

def outline(w, l, c, x=0.0, z=0.0):
    return [(x + a, z + b) for a, b in ((-w / 2 + c, -l / 2), (w / 2 - c, -l / 2), (w / 2, -l / 2 + c), (w / 2, l / 2 - c), (w / 2 - c, l / 2), (-w / 2 + c, l / 2), (-w / 2, l / 2 - c), (-w / 2, -l / 2 + c))]


def leaning(p, lean):
    """An outline whose rear end is pushed aside: slots that lie at a slant look fast."""
    return [(x + lean * z, z) for x, z in p]


def well(m, p, deep, over=0.12, narrower=0.0, stuff="bay"):
    """The hole itself."""
    from detail import shrunk
    low = shrunk(p, narrower) if narrower else p
    up = [(x, z) for x, z in p]
    return moved(loft([[(x, -deep, z) for x, z in low], [(x, 0.0, z) for x, z in up], [(x, over, z) for x, z in up]], stuff), m)


def lip(m, p, w=0.022, high=0.007, stuff="steel"):
    """A thin ring of metal around a hole, almost level with the skin."""
    from detail import shrunk
    out, in_ = shrunk(p, -w), p
    n = len(p)
    rings = [[(x, -0.03, z) for x, z in out], [(x, high - 0.004, z) for x, z in out], [(x, high, z) for x, z in shrunk(p, -w + 0.004)], [(x, high, z) for x, z in shrunk(p, -0.004)], [(x, high - 0.004, z) for x, z in in_], [(x, -0.05, z) for x, z in in_]]
    v = [q for r in rings for q in r]
    f = [(r * n + i, r * n + (i + 1) % n, (r + 1) * n + (i + 1) % n, (r + 1) * n + i) for r in range(len(rings) - 1) for i in range(n)]
    t = body(v, f, stuff, outward=False)
    b = bmesh.new()
    b.from_mesh(t.data)
    b.normal_update()
    top = max(b.faces, key=lambda q: q.calc_center_median().y * 10 + abs(q.normal.y))
    if top.normal.y < 0:
        bmesh.ops.reverse_faces(b, faces=b.faces)
    b.to_mesh(t.data)
    b.free()
    return moved(t, m)


def louvres(m, w, l, step=0.11, deep=0.16, lean=0.6, slant=0.0, rimmed=True, along=False, fin="steel"):
    """Slats in a hole: where air or heat goes out. along: they run back along the ship."""
    p = leaning(outline(w, l, min(w, l) * 0.12), slant)
    inside = [lip(m, p)] if rimmed else []
    if along:
        n = max(2, round(w / step))
        for i in range(n):
            x = (i + 0.5) / n * w - w / 2
            inside.append(moved(box((x, -0.055, 0), (0.012, 0.10, l - 0.03), fin), m @ Matrix.Shear("XZ", 4, (0, 0)) if not slant else m @ Matrix(((1, 0, slant, 0), (0, 1, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1)))))
    else:
        n = max(2, round(l / step))
        for i in range(n):
            z = (i + 0.5) / n * l - l / 2
            inside.append(moved(box((0, 0, 0), (w - 0.015, 0.012, step * 0.95), fin), m @ Matrix.Translation((slant * z, -0.050, z)) @ Matrix.Rotation(lean, 4, "X")))
    return [well(m, p, deep)], inside


def slots(m, many=3, w=0.13, l=1.5, gap=0.32, deep=0.12, lean=0.18):
    """Long narrow cuts beside each other, with a ribbed tube in each."""
    holes, inside = [], []
    for i in range(many):
        x = (i - (many - 1) / 2) * gap
        p = [(a + x, b + 0.25 * (i - (many - 1) / 2) * gap) for a, b in leaning(outline(w, l, w * 0.42), lean)]
        holes.append(well(m, p, deep, narrower=0.012))
        inside.append(lip(m, p, 0.014, 0.005))
        z0 = 0.25 * (i - (many - 1) / 2) * gap
        a, e = Vector((x - lean * (l / 2 - 0.12), -0.07, z0 - l / 2 + 0.12)), Vector((x + lean * (l / 2 - 0.12), -0.07, z0 + l / 2 - 0.12))
        inside.append(moved(pipe([tuple(a), tuple(e)], w * 0.26, "duct", 10), m))
        for k in np.linspace(0.04, 0.96, max(3, round(l / 0.11))):
            q = a.lerp(e, k)
            inside.append(moved(box(tuple(q), (w * 0.72, w * 0.72, 0.022), "steel", 0.006), m))
    return holes, inside


def jets(m, size=0.62, stuff="steel"):
    """What turns a ship where there is no air: a dish sunk into the skin, in it a ring and four nozzles that look aside, and one that looks out."""
    s = size
    p = outline(s, s, 0.24 * s)
    inside = [lip(m, p, 0.045 * s + 0.01, 0.012)]
    from detail import shrunk
    n = len(p)
    rings = [[(x, 0.004, z) for x, z in p], [(x, -0.05 * s, z) for x, z in shrunk(p, 0.05 * s)], [(x, -0.20 * s, z) for x, z in shrunk(p, 0.13 * s)]]
    v = [q for r in rings for q in r]
    f = [((r + 1) * n + i, (r + 1) * n + (i + 1) % n, r * n + (i + 1) % n, r * n + i) for r in range(2) for i in range(n)] + [tuple(2 * n + i for i in reversed(range(n)))]
    dish = body(v, f, "dark", outward=False)
    b = bmesh.new(); b.from_mesh(dish.data); b.normal_update()
    if sum(q.normal.y for q in b.faces) < 0:
        bmesh.ops.reverse_faces(b, faces=b.faces)
    b.to_mesh(dish.data); b.free()
    inside.append(moved(dish, m))
    up = Matrix.Rotation(-math.pi / 2, 4, "X")                                # a lathe's axis, out of the skin
    inside.append(moved(lathe([(0.30 * s, -0.19 * s), (0.30 * s, -0.10 * s), (0.27 * s, -0.075 * s), (0.215 * s, -0.075 * s), (0.20 * s, -0.10 * s), (0.20 * s, -0.19 * s)], 32, (0, 0, 0), stuff), m @ up))
    bell = lambda r: [(0.30 * r, 0.0), (0.46 * r, 0.25 * r), (0.78 * r, 0.75 * r), (1.0 * r, 1.45 * r), (0.93 * r, 1.45 * r), (0.70 * r, 0.75 * r), (0.36 * r, 0.25 * r), (0.0, 0.18 * r)]
    inside.append(moved(lathe(bell(0.125 * s), 28, (0, 0, -0.19 * s), stuff), m @ up))
    for i in range(4):
        a = math.pi / 4 + i * math.pi / 2
        w = Vector((math.cos(a), 0.55, math.sin(a))).normalized()
        q = w.to_track_quat("Z", "Y").to_matrix().to_4x4()
        q.translation = Vector((0.235 * s * math.cos(a), -0.115 * s, 0.235 * s * math.sin(a)))
        inside.append(moved(lathe(bell(0.060 * s), 16, (0, 0, 0), "heat" if False else stuff), m @ q))
        q = Vector((0.40 * s * math.cos(i * math.pi / 2 + 0.0), 0.012, 0.0))
    return [well(m, p, 0.22 * s, narrower=0.02 * s)], inside


def small_lamp(m, size=0.10):
    """A lamp that lies on the skin and shines back along it: a wedge with a lens at its rear end. Where its light begins: `lamp_of`."""
    s = size
    wedge = [(-0.9 * s, -0.01, -2.2 * s), (0.9 * s, -0.01, -2.2 * s), (1.15 * s, -0.01, 0.9 * s), (-1.15 * s, -0.01, 0.9 * s), (-0.55 * s, 0.25 * s, -1.7 * s), (0.55 * s, 0.25 * s, -1.7 * s), (0.85 * s, 1.0 * s, 0.55 * s), (-0.85 * s, 1.0 * s, 0.55 * s)]
    f = [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (3, 0, 4, 7), (2, 3, 7, 6)]
    q = m @ Matrix.Translation((0, 0.46 * s, 0.80 * s))
    return [moved(body(wedge, f, "steel"), m), moved(box((0, 0, 0), (1.35 * s, 0.62 * s, 0.10 * s), "light", 0.02 * s), q)]


def lamp_of(m, size=0.10, down=0.10):
    """Where the light of such a lamp begins, and where it goes: along the skin and a little into it."""
    at = m @ Vector((0, 2.2 * size, 1.2 * size))
    return at, (m.to_3x3() @ Vector((0, -down, 1))).normalized()


def beam_weapon(stuffs):
    """A laser that lies in a hole and stands on a lift, 0.27 to each side, from -0.95 to 1.02; its lens is at -0.93. A housing out of flat planes with a sleeve, cooling ribs and leads. stuffs: names for (housing, steel, black, copper, machine, lit)."""
    shell_, steel, black, copper, machine, lit = stuffs
    oct_ = lambda w, h, c, y=0.0: chamfered(w, h, c, 0, y)
    out = [shell([(-0.34, oct_(0.150, 0.150, 0.055)), (-0.22, oct_(0.225, 0.195, 0.085)), (0.42, oct_(0.235, 0.200, 0.085)), (0.80, oct_(0.205, 0.170, 0.075, -0.01)), (0.98, oct_(0.150, 0.120, 0.05, -0.02))], shell_, 0.3, 0.012)]
    out += [lathe([(0.0, -0.40), (0.105, -0.40), (0.105, -0.60), (0.120, -0.61), (0.120, -0.66), (0.105, -0.67), (0.105, -0.78), (0.132, -0.80), (0.140, -0.84), (0.140, -0.93), (0.128, -0.945), (0.108, -0.945), (0.100, -0.90), (0.0, -0.89)][::-1], 40, (0, 0, 0), steel)]
    out += [lathe([(0.0, -0.900), (0.05, -0.912), (0.098, -0.905), (0.0, -0.880)], 32, (0, 0, 0), machine)]
    out += [lathe([(0.110, z), (0.138, z - 0.004), (0.138, z - 0.014), (0.110, z - 0.018)], 32, (0, 0, 0), black) for z in np.arange(-0.42, -0.58, -0.030)]
    out += [box((0, 0.198, 0.02 + 0.055 * i), (0.26, 0.030, 0.018), steel, 0.004) for i in range(7)] + [box((0, 0.190, 0.185), (0.30, 0.012, 0.43), black, 0.004)]
    for s in (1, -1):
        out += [box((s * 0.236, 0.0, 0.10), (0.018, 0.17, 0.46), machine, 0.008), box((s * 0.246, 0.045, 0.10), (0.010, 0.012, 0.40), steel), box((s * 0.246, -0.045, 0.10), (0.010, 0.012, 0.40), steel)]
        out += [pipe([(s * 0.12, 0.10, -0.24), (s * 0.150, 0.115, -0.42), (s * 0.125, 0.085, -0.66), (s * 0.100, 0.070, -0.74)], 0.015, copper, 10), pipe([(s * 0.16, -0.06, -0.24), (s * 0.165, -0.07, -0.44), (s * 0.11, -0.05, -0.72)], 0.011, black, 8)]
        out += [box((s * 0.13, 0.170, 0.62), (0.05, 0.012, 0.10), black, 0.003)]
        out.append(lathe([(0.0, 0.0), (0.040, 0.0), (0.040, 0.02), (0.0, 0.02)], 16, (0, 0, 0), steel))
        moved(out[-1], Matrix.Translation((s * 0.232, -0.02, 0.56)) @ Matrix.Rotation(s * math.pi / 2, 4, "Y"))
    out += [box((0.0, 0.176, 0.60), (0.075, 0.010, 0.030), lit, 0.003)]
    out += [box((0, -0.205, 0.08), (0.20, 0.05, 0.42), steel, 0.012)]
    return out
