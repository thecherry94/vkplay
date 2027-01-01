"""What the three drawings of Kestrel share: bodies out of many faces, bays that repeat around an axis as linked copies, its paints, the harbour drum with its mouth, ships for the size, and looks from many sides in one run.

The axis is z, the mouth looks along -z. A bay stands at an angle around it: x along the ring, y towards the axis (up, for who lives there), z as in the world; its foot is at the radius that is given."""
import json
import os
import random
import subprocess
import sys

sys.path[:0] = ["tools/draw", "tools/space"]
import ship_drawing
from ship_drawing import *                                                    # noqa: F401,F403

V = Vector
BARE = bool(os.environ.get("BARE"))
PLATES = 5.0                                                                   # plates of 6 to 17 m
SHEET = ("out/draw/kestrel/plates_calm.png", 16.0)                              # the picture of the plates, and how many metres it covers at plates = 1

# name: (kind, colour, metallic, rough, shines)
STUFF = {
    "white": ("plates", (0.285, 0.274, 0.252), 0.15, 0.42, 0), "grey": ("plates", (0.150, 0.152, 0.155), 0.25, 0.46, 0), "hull": ("plates", (0.045, 0.046, 0.048), 0.2, 0.5, 0), "blue": ("plates", (0.015, 0.037, 0.090), 0.15, 0.40, 0),
    "frame": ("plain", (0.235, 0.232, 0.222), 0.3, 0.45, 0), "black": ("plain", (0.008, 0.008, 0.009), 0, 0.9, 0), "dark": ("plain", (0.028, 0.029, 0.031), 0.2, 0.55, 0), "pipe": ("plain", (0.16, 0.155, 0.15), 0.7, 0.42, 0),
    "bare": ("plain", (0.30, 0.30, 0.30), 0.9, 0.40, 0), "amber": ("plain", (0.50, 0.20, 0.018), 0.1, 0.5, 0), "deck": ("plain", (0.085, 0.087, 0.092), 0.1, 0.7, 0), "cooler": ("plain", (0.27, 0.265, 0.25), 0.3, 0.5, 0),
    "grass": ("plain", (0.048, 0.098, 0.028), 0, 0.9, 0), "leaf": ("plain", (0.032, 0.080, 0.020), 0, 0.9, 0), "stone": ("plain", (0.26, 0.235, 0.20), 0, 0.8, 0), "water": ("plain", (0.02, 0.05, 0.06), 0, 0.08, 0),
    "red box": ("plain", (0.17, 0.040, 0.025), 0.1, 0.55, 0), "blue box": ("plain", (0.03, 0.06, 0.11), 0.1, 0.55, 0), "green box": ("plain", (0.05, 0.08, 0.06), 0.1, 0.55, 0), "sand box": ("plain", (0.25, 0.19, 0.10), 0.1, 0.55, 0),
    "warm": ("shine", (1.0, 0.74, 0.44), 0, 0, 2.3), "dim": ("shine", (1.0, 0.66, 0.36), 0, 0, 0.55), "cool": ("shine", (0.78, 0.90, 1.0), 0, 0, 1.9), "lamp": ("shine", (1.0, 0.93, 0.82), 0, 0, 9), "lamp amber": ("shine", (1.0, 0.50, 0.12), 0, 0, 7),
    "lamp blue": ("shine", (0.25, 0.55, 1.0), 0, 0, 2.6), "lamp red": ("shine", (1.0, 0.05, 0.03), 0, 0, 14), "band": ("shine", (0.88, 0.94, 1.0), 0, 0, 5), "line": ("shine", (1.0, 0.80, 0.55), 0, 0, 1.3), "fire": ("shine", (0.40, 0.66, 1.0), 0, 0, 9),
    "heat": ("shine", (1.0, 0.24, 0.05), 0, 0, 0.35), "glass": ("glass", (0.72, 0.80, 0.80), 0, 0, 0), "curtain": ("curtain", (0.10, 0.36, 1.0), 0, 0, 0.014), "pane": ("plain", (0.012, 0.014, 0.018), 0.3, 0.12, 0)}
NAMES = list(STUFF)
NUMBER = {n: i for i, n in enumerate(NAMES)}


def surface(name):
    return bpy.data.materials.get("k " + name) or bpy.data.materials.new("k " + name)


def paint_all(plates=PLATES, more=None):
    for name, what in {**STUFF, **(more or {})}.items():
        kind, colour, metal, rough, shines = what
        m = surface(name)
        m.use_nodes = True
        n, l = m.node_tree.nodes, m.node_tree.links
        n.clear()
        out = n.new("ShaderNodeOutputMaterial")
        new = lambda q, **how: [(q := n.new("ShaderNode" + q)), [setattr(q, a, b) for a, b in how.items()]][0]
        def sums(how, a, b, clamp=False):
            q = new("Math", operation=how, use_clamp=clamp)
            for i, x in enumerate((a, b)):
                if isinstance(x, (int, float)):
                    q.inputs[i].default_value = x
                else:
                    l.new(x, q.inputs[i])
            return q.outputs[0]
        if kind in ("shine", "curtain"):
            e = new("Emission")
            e.inputs[0].default_value, e.inputs[1].default_value = (*colour, 1), shines
            if kind == "shine":
                l.new(e.outputs[0], out.inputs[0])
            else:
                t, s = new("BsdfTransparent"), new("AddShader")
                t.inputs[0].default_value = (0.86, 0.93, 1.0, 1)
                l.new(e.outputs[0], s.inputs[0]), l.new(t.outputs[0], s.inputs[1]), l.new(s.outputs[0], out.inputs[0])
            m.cycles.emission_sampling = "NONE"                                # seen only: what lights the hull are lamps of their own
            continue
        # painted metal out of three parts, none of which asks what is the front of a face (Blender's own one goes black where a face looks inwards)
        flat_, tinted, clear, one, two, turn_ = new("BsdfDiffuse"), new("BsdfAnisotropic"), new("BsdfAnisotropic"), new("MixShader"), new("MixShader"), new("LayerWeight")
        turn_.inputs[0].default_value = 0.5
        flat_.inputs[0].default_value = tinted.inputs[0].default_value = (*colour, 1)
        clear.inputs[0].default_value = (1, 1, 1, 1)
        one.inputs[0].default_value = metal
        l.new(flat_.outputs[0], one.inputs[1]), l.new(tinted.outputs[0], one.inputs[2])
        l.new(sums("ADD", 0.035, sums("MULTIPLY", sums("POWER", turn_.outputs["Facing"], 5), 0.45 * (1 - rough))), two.inputs[0])
        l.new(one.outputs[0], two.inputs[1]), l.new(clear.outputs[0], two.inputs[2])
        for q in (tinted, clear):
            q.inputs["Roughness"].default_value = rough
        if kind == "glass":
            t, s, f, g = new("BsdfTransparent"), new("MixShader"), new("LayerWeight"), new("BsdfGlossy")
            t.inputs[0].default_value, g.inputs["Roughness"].default_value, f.inputs[0].default_value = (*colour, 1), 0.06, 0.25
            l.new(sums("MULTIPLY", f.outputs[0], 0.55), s.inputs[0]), l.new(t.outputs[0], s.inputs[1]), l.new(g.outputs[0], s.inputs[2])
            film, sheen, turned_ = new("BsdfDiffuse"), new("MixShader"), new("LayerWeight")      # a faint sheen where one looks along it, or nobody sees that there is glass
            film.inputs[0].default_value, turned_.inputs[0].default_value = (0.42, 0.48, 0.52, 1), 0.5
            l.new(sums("ADD", 0.025, sums("MULTIPLY", sums("POWER", turned_.outputs["Facing"], 3), 0.42)), sheen.inputs[0]), l.new(s.outputs[0], sheen.inputs[1]), l.new(film.outputs[0], sheen.inputs[2]), l.new(sheen.outputs[0], out.inputs[0])
            continue
        l.new(two.outputs[0], out.inputs[0])
        if kind != "plates":
            continue
        at, which = new("TexCoord").outputs["UV"], new("ObjectInfo").outputs["Random"]      # plates lie along each bay, and begin elsewhere in each
        apart, here = new("VectorMath", operation="SCALE"), new("VectorMath", operation="ADD")
        apart.inputs[0].default_value = (173.0, 91.0, 311.0)
        l.new(which, apart.inputs["Scale"]), l.new(at, here.inputs[0]), l.new(apart.outputs[0], here.inputs[1])
        where, sheet, parts = new("Mapping"), new("TexImage"), new("SeparateColor")
        sheet.image = bpy.data.images.load(os.path.abspath(SHEET[0]), check_existing=True)
        sheet.image.colorspace_settings.name = "Non-Color"
        where.inputs["Scale"].default_value = (1 / (SHEET[1] * plates),) * 3
        l.new(here.outputs[0], where.inputs[0]), l.new(where.outputs[0], sheet.inputs[0]), l.new(sheet.outputs[0], parts.inputs[0])
        def spots(scale, detail):
            q = new("TexNoise")
            q.inputs["Scale"].default_value, q.inputs["Detail"].default_value = scale, detail
            l.new(here.outputs[0], q.inputs["Vector"])
            return q.outputs[0]
        clouds, small = spots(0.02, 4), spots(0.12, 3)
        tone = sums("MULTIPLY", sums("DIVIDE", parts.outputs[0], 0.8), sums("SUBTRACT", 1.16, sums("ADD", sums("MULTIPLY", clouds, 0.20), sums("MULTIPLY", small, 0.12))))
        tone = sums("MULTIPLY", tone, sums("ADD", 0.88, sums("MULTIPLY", which, 0.22)))     # no two bays were painted in the same year
        shade = new("VectorMath", operation="SCALE")
        shade.inputs[0].default_value = colour
        l.new(tone, shade.inputs["Scale"]), l.new(shade.outputs[0], flat_.inputs[0]), l.new(shade.outputs[0], tinted.inputs[0])
        gloss = sums("ADD", rough - 0.56, sums("ADD", parts.outputs[2], sums("MULTIPLY", clouds, 0.12)), True)
        l.new(gloss, tinted.inputs["Roughness"]), l.new(gloss, clear.inputs["Roughness"])
        bump = new("Bump")
        bump.inputs["Strength"].default_value, bump.inputs["Distance"].default_value = 0.8, 0.012 * plates
        l.new(parts.outputs[1], bump.inputs["Height"]), [l.new(bump.outputs[0], q.inputs["Normal"]) for q in (flat_, tinted, clear)]


# ------------------------------------------------------------ many faces as one thing

class Bits:
    """Faces, collected, then one thing. Whatever has R and n in its name is a wedge of a ring with n bays whose foot is at R: neighbours meet without a gap."""

    def __init__(self):
        self.v, self.f, self.s = [], [], []

    def face(self, pts, stuff):
        n = len(self.v)
        self.v += [tuple(p) for p in pts]
        self.f.append(tuple(range(n, n + len(pts))))
        self.s.append(stuff)

    def rings(self, rings, stuff, caps=True, closed=True):
        n = len(rings[0])
        of = stuff if callable(stuff) else (lambda k: stuff) if isinstance(stuff, str) else (lambda k: stuff[k])
        for a, b in zip(rings, rings[1:]):
            for k in range(n if closed else n - 1):
                self.face([a[k], a[(k + 1) % n], b[(k + 1) % n], b[k]], of(k))
        if caps:
            self.face(rings[0][::-1], of(0)), self.face(rings[-1], of(0))

    def box(self, c, size, stuff, lean=0.0, top=None, axes=None):
        """c: its middle; size: whole; its +y face narrower by lean at each side."""
        x, y, z = (V(a) for a in axes) if axes else (V((1, 0, 0)), V((0, 1, 0)), V((0, 0, 1)))
        a, b, h = size[0] / 2, size[2] / 2, size[1] / 2
        q = lambda i, j, k: V(c) + x * i + y * j + z * k
        lo = [q(i, -h, k) for i, k in ((-a, -b), (a, -b), (a, b), (-a, b))]
        a, b = a - lean, b - lean
        hi = [q(i, h, k) for i, k in ((-a, -b), (a, -b), (a, b), (-a, b))]
        for k in range(4):
            self.face([lo[k], lo[(k + 1) % 4], hi[(k + 1) % 4], hi[k]], stuff)
        self.face(hi, top or stuff), self.face(lo, stuff)

    def beam(self, a, b, w, h, stuff, up=(0, 0, 1)):
        a, b = V(a), V(b)
        d = (b - a)
        x = d.normalized()
        y = V(up) - x * x.dot(V(up))
        y = y.normalized() if y.length > 1e-3 else x.orthogonal().normalized()
        self.box((a + b) / 2, (d.length, h, w), stuff, axes=(x, y, x.cross(y)))

    def tube(self, a, b, r, stuff, n=10, r1=None, caps=True):
        a, b = V(a), V(b)
        d = (b - a).normalized()
        x = d.orthogonal().normalized()
        y = d.cross(x)
        ring = lambda p, q: [p + (x * math.cos(2 * math.pi * k / n) + y * math.sin(2 * math.pi * k / n)) * q for k in range(n)]
        self.rings([ring(a, r), ring(b, r if r1 is None else r1)], stuff, caps)

    def turned(self, profile, n, stuff, at=(0, 0, 0), axis=(0, 0, 1), turn=0.0):
        """(radius, along) around an axis, with n sides."""
        d = V(axis).normalized()
        x = V((0, 1, 0)) if abs(d.y) < 0.9 else V((1, 0, 0))
        x = (x - d * d.dot(x)).normalized()
        y = d.cross(x)
        pts = [[V(at) + d * z + (x * math.cos(turn + 2 * math.pi * k / n) + y * math.sin(turn + 2 * math.pi * k / n)) * r for k in range(n)] for r, z in profile]
        of = (lambda i: stuff) if isinstance(stuff, str) else (lambda i: stuff[i])
        for i, (a, b) in enumerate(zip(pts, pts[1:])):
            for k in range(n):
                self.face([a[k], a[(k + 1) % n], b[(k + 1) % n], b[k]], of(i))

    def ball(self, c, r, stuff, n=20):
        self.turned([(max(r * math.sin(math.pi * k / (n // 2)), 0.001 * r), -r * math.cos(math.pi * k / (n // 2))) for k in range(n // 2 + 1)], n, stuff, c)

    def sweep(self, profile, R, n, stuff, u0=-1.0, u1=1.0, closed=True, x0=0.0, x1=0.0):
        """profile: (y, z); between two planes through the axis. x0, x1: metres off them. Ends are closed if it is closed."""
        t = math.tan(math.pi / n)
        end = lambda u, x: [(u * (R - y) * t + x, y, z) for y, z in profile]
        self.rings([end(u0, x0), end(u1, x1)], stuff, False, closed)
        if closed:
            of = stuff if isinstance(stuff, str) else stuff(0) if callable(stuff) else stuff[0]
            self.face(end(u0, x0), of), self.face(end(u1, x1), of)

    def hoop(self, profile, R, n, stuff, wide, closed=True):
        """A frame in the plane between two bays: put it at their border. wide: how wide along the ring."""
        self.rings([[(x, y, z) for y, z in profile] for x in (-wide / 2, wide / 2)], stuff, closed, closed)

    def panes(self, R, n, y0, y1, z0, z1, off, rng, u0=-0.94, u1=0.94, pitch=3.1, step=3.0, size=(1.7, 1.35), lit=0.62, stuff="warm", rows=None, other=(("cool", 0.06), ("dim", 0.25))):
        """Decks on a wall that runs from (y0, z0) to (y1, z1): rows along the ring, in groups as rooms have them."""
        a, b = V((0, y0, z0)), V((0, y1, z1))
        d = (b - a)
        long_ = d.length
        d.normalize()
        out = V((0, -d.z, d.y)) * off
        t = math.tan(math.pi / n)
        many = rows or max(1, int(long_ / pitch))
        for r in range(many):
            m = a + d * ((r + 0.5) / many * long_)
            w = (R - m.y) * t
            x, end = u0 * w, u1 * w - size[0]
            while x < end:
                group, on, q = rng.randint(3, 11), rng.random() < lit, rng.random()
                s = stuff
                for name, share in other:
                    if q < share:
                        s = name
                        break
                    q -= share
                for _ in range(group):
                    if x < end and on and rng.random() < 0.94:
                        lo, hi = m - d * size[1] / 2 + out, m + d * size[1] / 2 + out
                        self.face([(x, lo.y, lo.z), (x + size[0], lo.y, lo.z), (x + size[0], hi.y, hi.z), (x, hi.y, hi.z)], s)
                    x += step
                x += step * rng.choice((0, 0, 1, 2))

    def lights(self, a, b, step, size, stuff="lamp", axes=None):
        """Lamps in a line."""
        a, b = V(a), V(b)
        k = max(1, round((b - a).length / step))
        for i in range(k + 1):
            self.box(a.lerp(b, i / k), size, stuff, axes=axes)

    def truss(self, a, b, w, cells, r, stuff="frame", up=(0, 1, 0), h=None, n=5):
        """Four chords, posts and diagonals."""
        a, b = V(a), V(b)
        d = (b - a).normalized()
        y = (V(up) - d * d.dot(V(up))).normalized()
        x = d.cross(y)
        h = h or w
        c = [(x * i * w + y * j * h) / 2 for i, j in ((1, 1), (1, -1), (-1, -1), (-1, 1))]
        for q in c:
            self.tube(a + q, b + q, r, stuff, n, caps=False)
        for i in range(cells + 1):
            p, e = a.lerp(b, i / cells), a.lerp(b, min(i + 1, cells) / cells)
            for k in range(4):
                self.tube(p + c[k], p + c[(k + 1) % 4], r * 0.7, stuff, n, caps=False)
                if i < cells:
                    f, g = (k, (k + 1) % 4) if (i + k) % 2 else ((k + 1) % 4, k)
                    self.tube(p + c[f], e + c[g], r * 0.55, stuff, n, caps=False)

    def turn(self, m):
        self.v = [tuple(m @ V(p)) for p in self.v]
        return self

    def add(self, other, m=None):
        n = len(self.v)
        self.v += [tuple(m @ V(p)) for p in other.v] if m else other.v
        self.f += [tuple(n + i for i in f) for f in other.f]
        self.s += other.s
        return self

    def thing(self, m=None):
        mesh = bpy.data.meshes.new("k")
        mesh.from_pydata(self.v, [], self.f)
        for name in NAMES:
            mesh.materials.append(surface(name))
        mesh.polygons.foreach_set("material_index", [NUMBER[s] for s in self.s])
        # where plates lie: metres in each face, along x if it has that direction (that is along a ring), else along z
        v, loop, first, many = np.array(self.v, float), np.concatenate([np.array(f) for f in self.f]), np.cumsum([0] + [len(f) for f in self.f]), np.array([len(f) for f in self.f])
        d0, d1 = v[loop[first[:-1] + 1]] - v[loop[first[:-1]]], v[loop[first[:-1] + 2]] - v[loop[first[:-1]]]
        n = np.cross(d0, d1)
        n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
        x = np.where(np.abs(n[:, :1]) < 0.9, np.array([[1.0, 0, 0]]), np.array([[0, 0, 1.0]]))
        x = x - n * (x * n).sum(1, keepdims=True)
        x /= np.maximum(np.linalg.norm(x, axis=1, keepdims=True), 1e-9)
        y = np.cross(n, x)
        f = np.repeat(np.arange(len(many)), many)
        uv = np.stack(((v[loop] * x[f]).sum(1), (v[loop] * y[f]).sum(1)), 1)
        mesh.uv_layers.new(name="m").data.foreach_set("uv", uv.ravel())
        t = bpy.data.objects.new("k", mesh)
        if m:
            t.matrix_world = m
        bpy.context.scene.collection.objects.link(t)
        return t


def bay(a, R, z=0.0):
    """Where a bay stands: a in degrees from above, clockwise for who looks along +z."""
    a = math.radians(a)
    o = V((math.sin(a), math.cos(a), 0))
    m = Matrix((V((-o.y, o.x, 0)), -o, V((0, 0, 1)))).transposed().to_4x4()
    m.translation = o * R + V((0, 0, z))
    return m


def copies(bits, places):
    """One mesh, many times."""
    first = bits.thing(places[0]) if isinstance(bits, Bits) else bits
    out = [first]
    for m in places[1:]:
        t = bpy.data.objects.new("k", first.data)
        t.matrix_world = m
        bpy.context.scene.collection.objects.link(t)
        out.append(t)
    return out


def around(bits, n, R, z=0.0, turn=0.0, only=None):
    return copies(bits, [bay(turn + 360 * i / n, R, z) for i in range(n) if only is None or only(i)])


mirror = lambda l: [(y, -z) for y, z in l]
oct_ = lambda w, h, c: [(-w, -h + c), (-w + c, -h), (w - c, -h), (w, -h + c), (w, h - c), (w - c, h), (-w + c, h), (-w, h - c)]


def slab(b, line, thick, stuff, R, N, side=1, u0=-1, u1=1, x0=0.0, x1=0.0):
    """Armour along a line of a profile, thick metres to one side of it."""
    p = [V((0, *q)) for q in line]
    n = []
    for i in range(len(p)):
        d = [(p[j + 1] - p[j]).normalized() for j in (i - 1, i) if 0 <= j < len(p) - 1]
        q = [V((0, e.z, -e.y)) * side for e in d]
        m = sum(q, V())
        n.append(m / max(m.dot(q[0]), 0.3))
    o = [a + c * thick for a, c in zip(p, n)]
    b.sweep([(a.y, a.z) for a in p] + [(a.y, a.z) for a in o[::-1]], R, N, stuff, u0, u1, x0=x0, x1=x1)


def strip(b, c, along, out, many, stuff, size=(1.5, 1.7), step=2.1):
    """A few panes beside each other, as wide as a door; c: their middle on the wall, out: away from it."""
    a, o = V(along).normalized(), V(out).normalized()
    u = o.cross(a)
    for i in range(many):
        b.box(V(c) + a * (i - (many - 1) / 2) * step, (size[0], 0.3, size[1]), stuff, axes=(a, o, u))


LIT = []


def spot(at, to, power, colour=(1.0, 0.80, 0.56), wide=80, size=1.0, m=None):
    at, to = V(at), V(to)
    if m:
        at, to = m @ at, m @ to
    q = bpy.data.lights.new("k", "SPOT")
    q.energy, q.color, q.spot_size, q.spot_blend, q.shadow_soft_size = power, colour, math.radians(wide), 0.7, size
    o = bpy.data.objects.new("k", q)
    o.matrix_world = Matrix.Translation(at) @ (at - to).to_track_quat("Z", "Y").to_matrix().to_4x4()
    o.visible_glossy = False                                                    # no lamp is seen in the glass
    bpy.context.scene.collection.objects.link(o)
    LIT.append(o)
    return o


def glow(at, power, colour=(1.0, 0.80, 0.56), size=3.0, m=None):
    q = bpy.data.lights.new("k", "POINT")
    q.energy, q.color, q.shadow_soft_size = power, colour, size
    o = bpy.data.objects.new("k", q)
    o.matrix_world = Matrix.Translation(m @ V(at) if m else V(at))
    o.visible_glossy = False                                                    # no lamp is seen in the glass
    bpy.context.scene.collection.objects.link(o)
    LIT.append(o)
    return o


def words(text, high, m, stuff="blue", deep=0.3):
    """Painted letters; m: where the middle of their foot is, x along them, y up, z out of the wall."""
    import glob
    c = bpy.data.curves.new("words", "FONT")
    found = sorted(glob.glob("build/fonts-*/Rajdhani-Bold.ttf"))
    if found:
        c.font = bpy.data.fonts.load(os.path.abspath(found[0]), check_existing=True)
    c.body, c.align_x, c.size = text, "CENTER", high / 0.68
    o = bpy.data.objects.new("words", c)
    bpy.context.scene.collection.objects.link(o)
    mesh = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    bpy.data.objects.remove(o)
    b = Bits()
    for p in mesh.polygons:
        b.face([mesh.vertices[i].co + V((0, 0, deep)) for i in p.vertices], stuff)
    bpy.data.meshes.remove(mesh)
    return b.thing(m)


def on_wall(at, right, up):
    r = V(right).normalized()
    u = (V(up) - r * V(up).dot(r)).normalized()
    m = Matrix((r, u, r.cross(u))).transposed().to_4x4()
    m.translation = V(at)
    return m


def facing(at, towards, up=(0, 1, 0)):
    """What has its nose along -z, at a place, towards somewhere."""
    z = -V(towards).normalized()
    x = V(up).cross(z).normalized()
    m = Matrix((x, z.cross(x), z)).transposed().to_4x4()
    m.translation = V(at)
    return m


def seen_at(eye, fov, shift, pixel, away):
    """The place that stands at this pixel of a picture of 1920 x 1080, so far from the camera."""
    e, t = V(eye[0]), V(eye[1])
    z = (e - t).normalized()
    x = V((0, 1, 0)).cross(z).normalized()
    f = 960 / math.tan(math.radians(fov) / 2)
    a, b = (pixel[0] - 960 - shift[0] * 1920) / f, (540 - shift[1] * 1920 - pixel[1]) / f
    return e + (x * a + z.cross(x) * b - z).normalized() * away


# ------------------------------------------------------------ ships, for the size

def fighter():
    """Ours, 26 m."""
    b = Bits()
    rows = [(-13, 0.6, 1.4, 0.5, 1.9, -0.3, -0.8), (-3, 2.6, 1.6, 2.5, 4.2, 0.2, -1.6), (11, 2.2, 2.2, 2.1, 6.5, 0.1, -1.5)]
    ring = lambda q: [(0, q[1], q[0]), (q[2], q[3], q[0]), (q[4], q[5], q[0]), (0, q[6], q[0]), (-q[4], q[5], q[0]), (-q[2], q[3], q[0])]
    b.rings([ring(q) for q in rows], "white")
    for s in (1, -1):
        b.box((s * 7.5, 0.1, 4.7), (3.8, 3.0, 15.4), "blue", 0.7), b.box((s * 7.5, 0.1, 12.6), (2.2, 1.8, 0.4), "fire")
    b.box((0, 2.7, -2), (2.0, 1.1, 5), "pane", 0.5)
    return b


def freighter(seed=1, cargo=True):
    """90 m: a house for the crew ahead, containers on a spine, engines."""
    rng = random.Random(seed)
    b = Bits()
    ring = lambda w, h, z, c=0.3: [(x * w, y * h + 0.0, z) for x, y in ((-1, -1 + c), (-1 + c, -1), (1 - c, -1), (1, -1 + c), (1, 1 - c), (1 - c, 1), (-1 + c, 1), (-1, 1 - c))]
    b.rings([ring(5, 3.5, -45), ring(8, 6.5, -39), ring(8, 7, -27), ring(6, 5, -25)], "white")
    for y in (1.2, 4.0):
        for x in range(-6, 7, 3):
            b.box((x, y, -40.3 - (0.9 if y < 2 else 0)), (1.8, 1.0, 1.2), "warm")
    b.box((0, 0, 4), (3.5, 3.5, 60), "dark")
    for k in range(5):
        z = -19 + 10.8 * k
        b.box((0, 0, z - 5.4), (13.5, 11.5, 0.9), "frame")
        for x in (-1, 1):
            for y in (-1, 1):
                if rng.random() < (0.94 if cargo else 0.2):
                    b.box((x * 4.2, y * 3.9, z), (6.6, 6.0, 9.6), rng.choice(("red box", "blue box", "green box", "sand box", "frame", "frame", "blue box")), 0.15)
    b.rings([ring(6, 5, 33), ring(8.5, 7, 36), ring(8.5, 7, 43), ring(7, 5.6, 45)], "grey")
    for x in (-3.9, 3.9):
        for y in (-3, 3):
            b.box((x, y, 45.1), (4.4, 3.2, 0.5), "fire")
    return b


# ------------------------------------------------------------ the harbour: a drum that stands still

SLOT = (95.0, 50.0)                                                            # half of its mouth, as in the game


def slot(a, w, h, c):
    """Where a ray at angle a leaves a rectangle with cut corners."""
    x, y = math.cos(a), math.sin(a)
    t = min(w / max(abs(x), 1e-9), h / max(abs(y), 1e-9), (w + h - c) / max(abs(x) + abs(y), 1e-9))
    return x * t, y * t


def plate_with_hole(b, outer, w, h, c, z, stuff, n=96):
    """outer: a function of the angle, or a radius."""
    of = outer if callable(outer) else (lambda a: (outer * math.cos(a), outer * math.sin(a)))
    for k in range(n):
        a0, a1 = 2 * math.pi * k / n, 2 * math.pi * (k + 1) / n
        p, q, r, s = of(a0), of(a1), slot(a1, w, h, c), slot(a0, w, h, c)
        b.face([(*p, z), (*q, z), (*r, z), (*s, z)], stuff)


def tunnel(b, w, h, c, z0, z1, stuff, w1=None, h1=None, n=96):
    w1, h1 = w1 or w, h1 or h
    p = lambda k: (*slot(2 * math.pi * k / n, w, h, c), z0)
    q = lambda k: (*slot(2 * math.pi * k / n, w1, h1, c), z1)
    for k in range(n):
        b.face([p(k), p(k + 1), q(k + 1), q(k)], stuff)


def hall(z0, deep=540.0, R=140.0):
    """What one sees through the mouth: bands of light, ribs, pads with ships, and the far wall in rings."""
    b = Bits()
    z1 = z0 + deep
    b.turned([(R, z0), (R, z1)], 48, "deck")
    for z in np.arange(z0 + 30, z1, 54):
        b.turned([(R, z - 2), (R - 7, z - 1.4), (R - 7, z + 1.4), (R, z + 2)], 48, "frame")
    for d in (70, 110, 250, 290):
        m = bay(d, R)
        for z in np.arange(z0 + 36, z1 - 40, 27):
            q = Bits()
            q.box((0, 11, z + 12), (2.4, 0.8, 22), "band"), q.box((0, 10, z + 12), (3.6, 1.0, 24), "frame")
            b.add(q, m)
    for k, z in enumerate(np.arange(z0 + 84, z1 - 60, 84)):
        for i, d in enumerate((90, 50, 130, 230, 270, 310)):
            q = Bits()
            q.box((0, 2, z), (46, 4, 60), "dark", 1)
            for s in (1, -1):
                q.box((s * 21, 4.2, z), (0.8, 0.4, 54), "lamp blue" if (k + i) % 3 else "lamp amber")
            q.box((0, 4.2, z + 27), (42, 0.4, 0.8), "lamp blue" if (k + i) % 3 else "lamp amber")
            if (3 * k + i) % 5 < 3:                                             # somebody stands there
                q.add(fighter(), Matrix.Translation((0, 8, z)) @ Matrix.Scale(1.25, 4))
            q.box((0, 9, z + 34), (40, 14, 5), "frame")
            for x in range(-17, 18, 4):
                for y in (5.5, 9, 12.5):
                    q.box((x, y, z + 31.3), (2.6, 1.5, 0.4), "warm" if (x * y + k) % 3 else "dim")
            b.add(q, bay(d, R))
    for i, (o, r, d) in enumerate(((140, 112, 0), (112, 86, 12), (86, 58, 24), (58, 28, 36), (28, 0.5, 48))):
        z = z1 + d
        b.turned([(o, z), (r, z), (r, z + 12)], 48, "deck" if i % 2 else "frame")
        b.turned([(r + 2.5, z - 0.5), (r + 1, z - 0.5)], 48, "line")
        for k in range(36):
            a = 2 * math.pi * k / 36
            if (k * 7 + i) % 5 < 3:
                b.box(((o + r) / 2 * math.cos(a), (o + r) / 2 * math.sin(a), z - 0.5), (4, 3, 0.4), "warm")
    return b


def light_hall(z0, deep=540.0, strong=1.0):
    for z in np.linspace(z0 + 70, z0 + deep - 60, 4):
        for d in (90, 270):
            glow((0, 30, 0), 4.5e4 * strong, (0.90, 0.94, 1.0), 12, bay(d, 140, z))


def wash(at, to, strong=1.0, colour=(1.0, 0.80, 0.56), wide=90, m=None):
    """A lamp on the hull that washes over the plates beside it, as bright as the distance needs."""
    d = (V(at) - V(to)).length
    return spot(at, to, 55 * strong * d * d, colour, wide, 0.6, m)


def boxes(b, c, count, rng, size=(6.2, 5.2, 12.4), gap=0.5, full=0.85):
    """Containers in stacks: c the middle of their foot; count: across, high, along."""
    for i in range(count[0]):
        for k in range(count[2]):
            high = 0
            for j in range(count[1]):
                if rng.random() < full:
                    b.box((c[0] + (i - (count[0] - 1) / 2) * (size[0] + gap), c[1] + (high + 0.5) * (size[1] + 0.15), c[2] + (k - (count[2] - 1) / 2) * (size[2] + 1.2)), size, rng.choice(("red box", "blue box", "green box", "sand box", "frame", "frame", "blue box", "grey")))
                    high += 1


def small(b, x0, x1, z0, z1, y, rng, many, high=(1, 5), stuff=("grey", "dark", "frame", "pipe"), long_=(3, 14)):
    """What stands on a deck: boxes of the size of a house, a few pipes between them."""
    for _ in range(many):
        w, l, h = rng.uniform(*long_), rng.uniform(*long_), rng.uniform(*high)
        x, z = rng.uniform(x0 + w / 2, max(x1 - w / 2, x0 + w / 2)), rng.uniform(z0 + l / 2, max(z1 - l / 2, z0 + l / 2))
        b.box((x, y + h / 2, z), (w, h, l), rng.choice(stuff), 0.3)


def tree(b, c, h, rng):
    b.tube(c, V(c) + V((0, h * 0.5, 0)), 0.3, "stone", 4, caps=False)
    b.ball(V(c) + V((0, h * 0.72, 0)), h * rng.uniform(0.30, 0.42), rng.choice(("leaf", "leaf", "grass")), 6)


def rim_lamps(R, n, z, size, stuff, turn=0.0):
    b = Bits()
    b.box((0, 0, 0), size, stuff)
    return around(b, n, R, z, turn)


def tread(b, R, n, y, gap, half, rng, open_side=0, stuff="white"):
    """The outer side of a ring, which nobody walks on: two bands of armour, each with a second plate on it; between them an open trench with pipes and machines. open_side: one band is missing there, and tanks lie in its place.
    y: how high the hull below is, gap: half the trench, half: where the bands end."""
    w = (R - y) * math.tan(math.pi / n)
    for s in (1, -1):
        m, l = s * (gap + half) / 2, half - gap
        if s == open_side:
            r = min(0.30 * l, 11)
            for z in (m - 0.27 * l, m + 0.27 * l):
                b.turned([(0.1, -w + 8), (r * 0.6, -w + 9), (r, -w + 14), (r, w - 14), (r * 0.6, w - 9), (0.1, w - 8)], 20, "white", (0, y + 2, z), (1, 0, 0))
                for x in (-w * 0.45, 0, w * 0.45):
                    b.box((x, y - 2, z), (2.4, 2 * r - 1, 2 * r + 2), "frame")
            continue
        slab(b, [(y, s * gap), (y, s * half)], 7, stuff, R, n, -s)
        b.box((0, y - 7.6, m), (1.56 * w, 1.6, 0.60 * l), stuff, 0.5)
        if not BARE:
            x = rng.choice((-0.5, 0.45)) * w
            b.box((x, y - 8.6, m), (11, 0.7, 0.36 * l), "dark"), b.box((x, y - 8.8, m), (9.6, 0.7, 0.36 * l - 1.4), "grey")
            if s < 0:
                b.box((-x * 0.8, y - 8.9, m), (1.8, 1.0, 1.8), "lamp amber")
    if not BARE:
        for z, r, stuff in ((-0.72, 0.13, "pipe"), (-0.40, 0.07, "bare"), (-0.22, 0.07, "pipe"), (0.15, 0.16, "pipe"), (0.62, 0.10, "amber")):
            b.tube((-w, y - gap * r - 0.5, z * gap), (w, y - gap * r - 0.5, z * gap), gap * r, stuff, 8, caps=False)
        for x in (-0.66, 0, 0.66):
            b.box((x * w, y - 4.5, 0), (2.6, 3, 2 * gap), "frame")
        small(b, -w + 3, w - 3, -gap + 1, gap - 1, y, rng, 7, (-5.5, -2), long_=(3, min(9, gap * 0.8)))
        b.lights((-0.33 * w, y - 6.6, 0), (0.33 * w, y - 6.6, 0), 0.66 * w, (2.0, 0.8, 0.8), "lamp amber")


# The drum's wall: a part of one of its 24 sides, STEP long. What lies between two frames is one of a few kinds.
SIDES, STEP, WALL = 24, 74.0, 160.0


def drum_part(kind, seed=0):
    b, rng = Bits(), random.Random(seed)
    R, n, L = WALL, SIDES, STEP
    b.sweep([(0, 0), (0, L), (20, L), (20, 0)], R, n, "hull")
    plate = lambda z0, z1, u0=-1, u1=1, t=7, stuff="white": slab(b, [(0, z0), (0, z1)], t, stuff, R, n, -1, u0, u1)
    if kind == "plain":
        plate(6, L - 1)
    elif kind == "blue":
        plate(6, L - 1, stuff="blue")
    elif kind == "windows":                                                     # two decks of offices behind a gap in the armour
        plate(6, 27), plate(42, L - 1)
        b.panes(R, n, 0, 0, 29, 40, -0.3, rng, -0.95, 0.95, 3.6, rows=3)
    elif kind == "trench":                                                      # pipes and machines lie open between two plates
        plate(6, L - 1, -1, -0.45), plate(6, L - 1, 0.45, 1)
        for x, r in ((-6, 1.5), (-2, 0.8), (1, 0.8), (5.5, 1.9)):
            b.tube((x, -2.2 - r, 6), (x, -2.2 - r, L), r, "pipe", 8, caps=False)
        for z in (18, 40, 62):
            b.box((0, -4.5, z), (21, 2.2, 3), "frame", 0.3)
        small(b, -9, 9, 8, L - 4, -3.5, rng, 5, (-5, -2), long_=(3, 7))
    elif kind == "lid":                                                         # a hatch for cargo, shut, with lamps at its edge
        plate(6, L - 1)
        for s in (1, -1):
            b.box((s * 13.5, -7.4, 40), (1.2, 0.9, 44), "dark")
        for z in (18.5, 61.5):
            b.box((0, -7.4, z), (28, 0.9, 1.2), "dark")
        b.box((0, -7.3, 40), (0.6, 0.8, 42), "dark")
        b.lights((-10, -8, 65), (10, -8, 65), 5, (0.9, 0.5, 0.7), "lamp amber")
    return b


def drum(z0, parts_, pattern, frames=True, thick=6.0):
    """parts_: how many steps long. pattern(side, step): which kind. Returns (what is measured, the rest)."""
    kinds = {}
    for i in range(SIDES):
        for k in range(parts_):
            kinds.setdefault(pattern(i, k), []).append(bay(360 * i / SIDES, WALL, z0 + k * STEP))
    out = []
    for j, (kind, places) in enumerate(sorted(kinds.items())):
        out += copies(drum_part(kind, j), places)
    b = Bits()
    for k in range(parts_ + 1):
        z = z0 + k * STEP
        b.turned([(WALL - 2, z - 1), (WALL + 11, z), (WALL + 11, z + thick), (WALL - 2, z + thick + 1)], SIDES, "frame", turn=math.pi / SIDES)
    out.append(b.thing())
    return out


def mouth(z0, rng=None, calm=False):
    """The wall before the hall, with the opening in it, its curtain and its lamps; what is behind it. z0: the plane of the wall. calm: no lamps in two colours around it."""
    rng = rng or random.Random(5)
    w, h = SLOT
    c = 24
    b = Bits()
    b.turned([(WALL - 4, z0 - 4), (143, z0 - 4), (139, z0 + 6), (126, z0 + 6)], 48, ("white", "frame", "grey"))
    b.turned([(126, z0 + 6), (122, z0 - 1)], 48, "frame")
    plate_with_hole(b, 122, w + 16, h + 16, c + 7, z0 - 1, "white")
    for k in range(24):
        a = math.radians(7.5 + 15 * k)
        o = V((math.cos(a), math.sin(a), 0))
        b.beam(o * 124 + V((0, 0, z0 + 2)), o * 145 + V((0, 0, z0 + 2)), 3, 8, "frame", (0, 0, 1))
        if not BARE:
            b.box(o * 139 + V((0, 0, z0 + 3)), (1.5, 5, 1.5), "line" if calm else "lamp" if k % 2 else "lamp amber", axes=(o, V((0, 0, 1)).cross(o), V((0, 0, 1))))
    tunnel(b, w + 16, h + 16, c + 7, z0 - 1, z0 + 4, "dark"), plate_with_hole(b, lambda a: slot(a, w + 16, h + 16, c + 7), w + 4, h + 4, c + 2, z0 + 4, "dark")
    tunnel(b, w + 4, h + 4, c + 2, z0 - 7, z0 + 4, "frame"), tunnel(b, w, h, c, z0 - 7, z0 + 34, "frame"), plate_with_hole(b, lambda a: slot(a, w + 4, h + 4, c + 2), w, h, c, z0 - 7, "frame")
    b.turned([(WALL - 4, z0 - 4), (WALL + 8, z0 + 5), (WALL + 14, z0 + 18), (WALL + 14, z0 + 34), (WALL + 2, z0 + 40)], 48, ("blue", "blue", "blue", "frame"))
    if not BARE:
        tunnel(b, w - 0.4, h - 0.4, c, z0 + 1, z0 + 3.0, "band"), tunnel(b, w - 0.4, h - 0.4, c, z0 + 20, z0 + 21.2, "lamp blue")
        for s in (1, -1):                                                       # who watches the traffic sits beside the opening
            b.box((s * 133, 0, z0 - 4), (26, 58, 15), "grey")
            for y in (-20, -12, -4, 4, 12, 20):
                for x in range(-3, 4):
                    if rng.random() < 0.85:
                        b.box((s * 133 + x * 2.9, y, z0 - 11.7), (2.1, 1.5, 0.5), "warm" if rng.random() < 0.7 else "cool")
            for x in range(-4, 5):                                              # lamps along its upper and lower edge, stripes at the corners
                b.box((x * 19, s * (h + 9), z0 + 2.4), (5, 1.4, 1.2), "lamp")
            for t in (1, -1):
                for k in range(4):
                    a = V((t * (w - 12 - k * 7), s * (h + 20), z0 - 1.4))
                    b.beam(a, a + V((t * 9, 0, 0)) * 0.45 + V((0, s * 9, 0)), 0.4, 3.0, "amber", (0, 0, 1))
                b.box((t * 93, s * 72, z0 - 2), (2.4, 2.4, 2), "lamp red")
    out = [b.thing(), hall(z0 + 34).thing()]
    light_hall(z0 + 34)
    b = Bits()
    plate_with_hole(b, lambda a: (0, 0), w, h, c, z0 + 12, "curtain")
    out.append(b.thing())
    if not BARE:
        out.append(words("KESTREL", 23, on_wall((0, h + 30, z0 - 1), (-1, 0, 0), (0, 1, 0)), "blue", 0.5))
        for x in (-60, 0, 60):
            wash((x, h + 19, z0 - 15), (x, h + 44, z0 - 1), 1.2)
            wash((x, -h - 19, z0 - 15), (x, -h - 44, z0 - 1), 0.7)
    return out


def board(text, place, long_, high):
    """A name on a board of its own, before the frames of a wall, and the lamps that light it. place: its foot's middle, x along the letters, y up, z out."""
    b = Bits()
    b.box((0, high / 2, 0), (long_, high, 3), "white"), b.box((0, high / 2, -1), (long_ + 4, high + 4, 2), "frame")
    for x in np.arange(-long_ / 2 + 8, long_ / 2, 26):
        b.box((x, high / 2, -5), (3, high, 8), "dark"), b.beam((x + 5, -3, 0), (x + 5, -7, 12), 1, 1, "frame"), b.box((x + 5, -7, 12), (3, 1.4, 1.4), "lamp")
        wash((x + 5, -7, 14), (x + 5, high * 0.6, 1.5), 0.5, m=place)
    return [b.thing(place), words(text, high * 0.68, place @ Matrix.Translation((0, high * 0.16, 1.6)), "blue", 0.4)]


def boom(z0, z1, w=44, tanks=(), rng=None):
    """An open frame that holds the reactor far from everybody; what flows there and back runs inside."""
    b = Bits()
    b.truss((0, 0, z0), (0, 0, z1), w, round((z1 - z0) / w), 2.2)
    if not BARE:
        for x, y, r, stuff in ((-7, 5, 4.2, "pipe"), (7, 5, 4.2, "pipe"), (0, -8, 3.0, "bare"), (9, -9, 1.6, "amber")):
            b.tube((x, y, z0), (x, y, z1), r, stuff, 10, caps=False)
        for z in np.arange(z0 + w, z1 - 5, w * 2):
            b.box((0, w / 2 + 1, z), (2, 1.4, 2), "lamp red"), b.box((0, -w / 2 - 1, z), (2, 1.4, 2), "lamp red")
    return b


def tank(r, l, stuff="white"):
    """Lying along z, its middle at 0."""
    b = Bits()
    e = l / 2 - r * 0.7
    b.turned([(0.05, -l / 2), (r * 0.45, -l / 2 + r * 0.08), (r * 0.80, -l / 2 + r * 0.30), (r, -e), (r, e), (r * 0.80, l / 2 - r * 0.30), (r * 0.45, l / 2 - r * 0.08), (0.05, l / 2)], 24, stuff)
    if not BARE:
        for z in (-e * 0.6, e * 0.6):
            b.turned([(r, z - 1.6), (r + 0.9, z - 1.4), (r + 0.9, z + 1.4), (r, z + 1.6)], 24, "frame")
        b.turned([(r + 0.15, -2.5), (r + 0.15, 2.5)], 24, "amber")
        b.tube((0, r + 1.2, -e), (0, r + 1.2, e), 0.8, "pipe", 6)
    return b


def reactor(z, r=46, l=110):
    """A shield towards the people, then the vessel in its cage."""
    b = Bits()
    b.turned([(r * 0.5, z - 34), (r * 1.9, z - 30), (r * 1.95, z - 22), (r * 0.6, z - 16)], 32, "white")
    b.turned([(0.1, z), (r * 0.72, z + 4), (r, z + 16), (r, z + l - 16), (r * 0.72, z + l - 4), (0.1, z + l)], 32, "grey")
    b.turned([(r * 0.5, z - 20), (r * 0.5, z + 6)], 16, "dark")
    if not BARE:
        for k in range(8):
            a = 2 * math.pi * k / 8
            o = V((math.cos(a), math.sin(a), 0))
            b.beam(o * (r + 5) + V((0, 0, z - 20)), o * (r + 5) + V((0, 0, z + l)), 4, 5, "frame", o)
            b.box(o * (r + 8) + V((0, 0, z + l)), (2.4, 2.4, 2.4), "lamp red")
        for q in (0.25, 0.5, 0.75):
            b.turned([(r + 1, z + q * l - 2), (r + 6, z + q * l - 1.6), (r + 6, z + q * l + 1.6), (r + 1, z + q * l + 2)], 32, "frame")
        b.turned([(r + 0.2, z + 0.34 * l), (r + 0.2, z + 0.42 * l)], 32, "amber")
    return b


def fin(y0, y1, z0, z1, slant=0.0, panels=4):
    """A radiator in the plane of y and z: a pipe along its root, panels with folds, hot where the pipe is."""
    b = Bits()
    w = (y1 - y0) / panels
    for j in range(panels):
        a, e = y0 + w * j + 2.5, y0 + w * (j + 1) - 2.5
        pts = [V((0, a, z0 + slant * (a - y0))), V((0, e, z0 + slant * (e - y0))), V((0, e, z1)), V((0, a, z1))]
        b.rings([[p + V((-0.9, 0, 0)) for p in pts], [p + V((0.9, 0, 0)) for p in pts]], "cooler")
        if not BARE:
            m = max(2, round((e - a) / 9))
            for i in range(m + 1):
                y = a + (e - a) * i / m
                b.beam((0, y, z0 + slant * (y - y0)), (0, y, z1), 2.6, 0.7, "frame", (0, 1, 0))
            for s in (1, -1):
                b.box((s * 1.0, a + 1.5, (z0 + z1) / 2 + slant * (a - y0) / 2), (0.3, 1.6, (z1 - z0) - slant * (a - y0) - 6), "heat")
    for z in ((z0 + slant * 0 + z1) / 2, z1 - 4):
        b.beam((0, y0 - 14, z), (0, y1, max(z, z0 + slant * (y1 - y0) + 3) if z < z1 - 5 else z), 5, 4, "frame", (0, 0, 1))
    if not BARE:
        b.box((0, y1 + 1, z1 - 4), (2.2, 2.2, 2.2), "lamp red")
    return b


def house(b, c, w, h, l, rng, stuff="stone", lit=0.5, roof=None):
    """c: the middle of its foot; floors of 3.2 m, panes as wide as a door."""
    b.box((c[0], c[1] + h / 2, c[2]), (w, h, l), stuff, 0.0, roof)
    for f in range(int(h / 3.2)):
        y = c[1] + 3.2 * f + 1.8
        for s in (1, -1):
            for x in np.arange(-w / 2 + 1.0, w / 2 - 2.2, 2.9):
                if rng.random() < lit:
                    z = c[2] + s * (l / 2 + 0.15)
                    b.face([(c[0] + x, y - 0.7, z), (c[0] + x + 1.6, y - 0.7, z), (c[0] + x + 1.6, y + 0.7, z), (c[0] + x, y + 0.7, z)], "warm" if rng.random() < 0.8 else "dim")
            for z in np.arange(-l / 2 + 1.0, l / 2 - 2.2, 2.9):
                if rng.random() < lit:
                    x = c[0] + s * (w / 2 + 0.15)
                    b.face([(x, y - 0.7, c[2] + z), (x, y - 0.7, c[2] + z + 1.6), (x, y + 0.7, c[2] + z + 1.6), (x, y + 0.7, c[2] + z)], "warm" if rng.random() < 0.8 else "dim")


def garden(R, n, half, floor, seed, kind):
    """What lies on the floor of a valley under glass, in one bay: a park with water, or a quarter with streets."""
    b, rng = Bits(), random.Random(seed)
    w = (R - floor) * math.tan(math.pi / n)
    b.sweep([(floor - 0.5, -half), (floor - 0.5, half), (floor + 0.3, half), (floor + 0.3, -half)], R, n, "grass" if kind == "park" else "deck")
    y = floor + 0.3
    for s in (1, -1):                                                           # a way along each side, with lamps
        b.box((0, y + 0.15, s * (half - 7)), (2 * w, 0.3, 5), "stone")
        b.lights((-w + 6, y + 4.5, s * (half - 7)), (w - 6, y + 4.5, s * (half - 7)), 13, (0.9, 0.7, 0.9), "lamp")
    if kind == "park":
        x0, z0, r = rng.uniform(-0.4, 0.4) * w, rng.uniform(-0.25, 0.25) * half, rng.uniform(0.20, 0.30) * half
        b.turned([(0.1, 0.4), (r, 0.4)], 20, "water", (x0, y, z0), (0, 1, 0)), b.turned([(r, 0.5), (r + 2.5, 0.5), (r + 2.5, 0)], 20, "stone", (x0, y, z0), (0, 1, 0))
        for _ in range(46):
            x, z = rng.uniform(-0.95, 0.95) * w, rng.uniform(-0.80, 0.80) * half
            if math.hypot(x - x0, z - z0) > r + 5:
                tree(b, (x, y, z), rng.uniform(8, 15), rng)
        for _ in range(3):
            x, z = rng.uniform(-0.7, 0.7) * w, rng.uniform(-0.7, 0.7) * half
            if math.hypot(x - x0, z - z0) > r + 10:
                house(b, (x, y, z), rng.uniform(9, 16), 4, rng.uniform(8, 12), rng, lit=0.9, roof="frame")
    else:
        k = max(2, int(2 * w / 19))
        for i in range(k):
            for z in np.arange(-half + 20, half - 19, 21):
                if rng.random() < 0.86:
                    house(b, (-w + (i + 0.5) * 2 * w / k, y, z + rng.uniform(-1, 1)), rng.uniform(11, 15), rng.choice((7, 10, 10, 13, 16)), rng.uniform(12, 16), rng, rng.choice(("stone", "stone", "frame", "white")), 0.45, rng.choice(("grass", "deck", "stone")))
                else:
                    for _ in range(6):
                        tree(b, (-w + (i + 0.5) * 2 * w / k + rng.uniform(-6, 6), y, z + rng.uniform(-7, 7)), rng.uniform(7, 12), rng)
    return b


def quay(l, w, seed=0, ships=(0,), high=14.0, side=1):
    """A deck where freighters lie: its top at y = 0, x from 0 (at the station) to w, z along it. ships: where along its edge one lies."""
    b, rng = Bits(), random.Random(seed)
    b.box((side * w / 2, -high / 2, 0), (w, high, l), "grey", 0, "deck")
    b.box((side * w / 2, -2.2, 0), (w + 3, 3.4, l + 3), "white")
    if BARE:
        return b
    for z in np.arange(-l / 2 + 12, l / 2 - 5, 24):                             # frames below it
        b.box((side * w / 2, -high / 2 - 1, z), (w - 1, high, 2.4), "frame")
    for s in (1, -1):
        b.lights((side * 3, 0.5, s * (l / 2 - 1)), (side * (w - 2), 0.5, s * (l / 2 - 1)), 12, (1.4, 0.8, 0.8), "lamp")
    b.lights((side * (w + 1.6), -1.0, -l / 2 + 3), (side * (w + 1.6), -1.0, l / 2 - 3), 12, (0.7, 0.9, 2.2), "lamp amber")
    b.box((side * (w - 5), 0.1, 0), (1.0, 0.2, l - 6), "amber"), b.box((side * (w - 18), 0.1, 0), (1.0, 0.2, l - 6), "amber")
    for z in np.arange(-l / 2 + 22, l / 2 - 15, 33):
        boxes(b, (side * (w * 0.40), 0, z), (max(1, int(w * 0.5 / 7)), 3, 2), rng, full=0.72)
    for z in ships:                                                             # a crane, two clamps and a way for people to each ship
        for a in (-15, 15):
            for x in (w - 19, w - 2):
                b.box((side * x, 11, z + a), (1.8, 22, 1.8), "amber")
            b.box((side * (w - 1), 22.5, z + a), (44, 2.6, 2.2), "amber")
        b.box((side * (w - 4), 24.5, z), (6, 3, 30), "frame"), b.box((side * (w + 9), 20, z), (4, 2.5, 6), "dark")
        for a in (-32, 28):
            b.beam((side * w, -5, z + a), (side * (w + 11), -5, z + a), 3.5, 3.5, "frame"), b.box((side * (w + 12), -4, z + a), (3, 9, 6), "dark")
        b.tube((side * w, -6, z - 39), (side * (w + 11), -3, z - 39), 1.9, "white", 10)
    for y in (-5.8, -9.4):                                                      # offices below the deck
        z = -l / 2 + 3
        while z < l / 2 - 4:
            if rng.random() < 0.6:
                b.box((side * (w + 0.2), y, z), (0.5, 1.5, 1.8), "warm" if rng.random() < 0.8 else "cool")
            z += 3.0 if rng.random() < 0.8 else 9
    return b


# ------------------------------------------------------------ the sky and how it is looked at

def game_sky(strength=1.0, centre=(0.62, 0.45), red=1.0, teal=1.0, seed=3):
    """Like the game's: black, a few stars, a breath of teal on one side and of dark red on the other."""
    def sky(_):
        W, H = ship_drawing.W, ship_drawing.H
        rng = np.random.default_rng(seed)
        y, x = np.mgrid[0:H, 0:W]
        u, v = x / W, y / H
        def soft(n, s):
            g = np.random.default_rng(s).random((n + 3, 2 * n + 3))
            a, b = v * n, u * 2 * n
            i, j = a.astype(int), b.astype(int)
            p, q = a - i, b - j
            w = lambda t: ((1 - t) ** 2 / 2, 0.5 + t - t * t, t * t / 2)
            return sum(u_ * v_ * g[i + m, j + n_] for m, u_ in enumerate(w(p)) for n_, v_ in enumerate(w(q)))
        cloud = lambda s: sum(soft(n, s + n) * w for n, w in ((2, 0.5), (4, 0.27), (9, 0.14), (20, 0.06), (45, 0.03)))
        far = np.exp(-(((u - centre[0]) / 0.42) ** 2 + ((v - centre[1]) / 0.55) ** 2))
        r = np.clip(cloud(seed) - 0.40, 0, 1) * far * 1.5 * red
        t = np.clip(cloud(seed + 50) - 0.38, 0, 1) * np.exp(-(((u - 0.15) / 0.40) ** 2 + ((v - 0.40) / 0.6) ** 2)) * 1.3 * teal
        a = np.full((H, W, 3), 0.010) + strength * (r[..., None] * np.array((0.30, 0.045, 0.030)) + t[..., None] * np.array((0.02, 0.10, 0.13)))
        for _ in range(900):
            i, j, s = rng.integers(2, H - 3), rng.integers(2, W - 3), rng.random() ** 9
            a[i, j] += 0.08 + 0.75 * s
            if s > 0.35:
                a[i, j + 1] += 0.35 * s
                a[i + 1, j] += 0.35 * s
        return np.clip(a + (rng.random(a.shape) - 0.5) / 255, 0, 1)
    ship_drawing.sky = sky


class Fleet(list):
    """What is measured, and everything else that is in the picture."""

    def __init__(self, ship, others):
        super().__init__(ship)
        self.names = {t.name for t in ship} | {t.name for t in others}

    def __contains__(self, t):
        return t.name in self.names


def picture(path, measured, others, **more):
    """draw(...). VIEWS="-45,20;145,20;eye;..." makes one small picture of each instead, put together into <path>_look.jpg."""
    paint_all()
    counted = {}
    for t in [*measured, *others]:
        if t.type == "MESH":
            k = counted.setdefault(t.data.name, [len(t.data.polygons), 0])
            k[1] += 1
    print(f"KESTREL {path}: {len(counted)} kinds of parts, {sum(k for _, k in counted.values())} placed, {sum(a for a, _ in counted.values())} faces once, {sum(a * k for a, k in counted.values())} placed, {len(LIT)} lamps", flush=True)
    ship = Fleet(measured, [*others, *LIT])
    views = os.environ.get("VIEWS")
    run = subprocess.run
    def lettered(words_, **how):                                                # darker where the title stands, if the station itself lies behind it
        f = str(words_[-1]) + ".npz"
        if os.path.exists(f):
            z = dict(np.load(f))
            h, w = z["a"].shape[:2]
            y, x = np.mgrid[0:h, 0:w]
            soft = lambda t: np.clip(t, 0, 1) ** 2 * (3 - 2 * np.clip(t, 0, 1))
            shade = soft((1040 * w / 1920 - x) / (420 * w / 1920)) * soft((300 * h / 1080 - y) / (170 * h / 1080)) * 0.78
            z["a"] = (z["a"] * (1 - np.maximum(shade, soft((x - 1400 * w / 1920) / (250 * w / 1920)) * soft((170 * h / 1080 - y) / (100 * h / 1080)) * 0.78))[..., None]).astype(np.uint8)
            np.savez_compressed(f, **z)
        return run(words_, **how)
    subprocess.run = lettered
    if not views:
        return draw(path, ship, **more)
    ship_drawing.W, ship_drawing.H = (1280, 720) if os.environ.get("LARGER") else (1024, 576)
    made = []
    for i, v in enumerate(views.split(";")):
        q = dict(more, notes=(), idea="", title="", measures=" ", side=False)
        if v == "eye":
            os.environ.pop("VKPLAY_VIEW", None)
            draw(f"{path}_v{i}", ship, **q)
            made.append(f"{path}_v{i}.png")
        else:
            os.environ["VKPLAY_VIEW"] = v
            q.update(shift=(0, 0), fov=28)
            draw(f"{path}_v{i}", ship, **q)
            made.append(f"{path}_v{i}_{float(v.split(',')[0]):g}.png")
    run(["python3", "out/draw/kestrel/together.py", f"{path}_look.jpg", *made], check=True)
