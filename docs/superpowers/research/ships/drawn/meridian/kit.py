"""The middle and the small of a ship of 700 m: decks with windows, promenades, hangars, collars, boats, batteries, radiators, a trench, masts, engines, all of true size. What a function builds lies in a frame of its own:
  on a wall   x along it, y up, z out of it
  on a deck   x across, y out of it, z along the ship (aft)
Right-hand side only; `both()` adds the left."""
import contextlib
import math
import os
import random
import sys

sys.path[:0] = ["out/draw/meridian2", "tools/draw", "tools/space"]
import shapes

for name in ("f grey", "f blue", "f dark", "f steel", "f mid", "pane", "pane lit", "leaf", "mark", "wall", "floor", "yellow", "warm", "cool", "amber", "pane dim", "pane low", "glow low"):
    shapes.NUMBER[name] = len(shapes.SUBSTANCES)
    shapes.SUBSTANCES.append(name)
import common
from common import *
from flowing import rounded_creases
from shapes import _slots, drop

SHOT, DRAFT, HERE = os.environ.get("SHOT", "ahead"), bool(os.environ.get("VKPLAY_DRAFT")), "out/draw/meridian2/"
P8 = math.pi / 4

# ---------------------------------------------------------------- paints
WATCH = {"paint": ((0.190, 0.199, 0.211), 0.10, 0.52, 0), "metal": ((0.090, 0.095, 0.102), 0.3, 0.44, 0), "dark": ((0.026, 0.027, 0.030), 0.25, 0.48, 0), "orange": ((0.019, 0.050, 0.125), 0.2, 0.40, 0), "edge": ((0.62, 0.15, 0.015), 0.1, 0.45, 0),
         "glow": ((0.28, 0.60, 1.0), 0, 1, 3.6), "glow low": ((0.03, 0.33, 0.78), 0, 1, 2.2), "helmet": ((1.0, 0.80, 0.55), 0, 1, 2.2), "seat": ((1.0, 0.86, 0.68), 0, 1, 9), "blanket": ((0.16, 0.13, 0.09), 0.5, 0.5, 0), "bay": ((0.050, 0.051, 0.054), 0.1, 0.6, 0), "light": ((1.0, 0.95, 0.88), 0, 1, 12), "red": ((1.0, 0.05, 0.03), 0, 1, 10),
         "steel": ((0.20, 0.20, 0.21), 0.9, 0.42, 0), "duct": ((0.095, 0.096, 0.10), 0.7, 0.45, 0), "copper": ((0.24, 0.12, 0.06), 0.9, 0.45, 0), "gap": ((0.008, 0.008, 0.009), 0, 0.9, 0), "visor": ((0.012, 0.013, 0.016), 0.3, 0.12, 0), "heat": ((0.030, 0.031, 0.035), 0.5, 0.42, 0), "glass": ((0.02, 0.025, 0.03), 0, 0.05, 0),
         "f grey": ((0.27, 0.28, 0.29), 0.2, 0.35, 0), "f blue": ((0.025, 0.065, 0.17), 0.2, 0.35, 0), "f dark": ((0.022, 0.022, 0.024), 0.2, 0.5, 0), "f steel": ((0.20, 0.20, 0.20), 0.8, 0.4, 0), "f mid": ((0.11, 0.11, 0.115), 0.4, 0.45, 0),
         "pane": ((1, 1, 1), 0, 1, 2.8), "pane dim": ((1, 1, 1), 0, 1, 1.3), "pane low": ((1, 1, 1), 0, 1, 0.5), "pane lit": ((1.0, 0.80, 0.55), 0, 1, 1.5), "leaf": ((0.035, 0.085, 0.018), 0, 0.8, 0), "mark": ((0.50, 0.51, 0.52), 0, 0.5, 0), "wall": ((0.21, 0.21, 0.205), 0.05, 0.6, 0), "floor": ((0.075, 0.077, 0.082), 0.2, 0.42, 0), "yellow": ((0.45, 0.24, 0.02), 0, 0.5, 0),
         "warm": ((1.0, 0.72, 0.42), 0, 1, 3.0), "cool": ((0.80, 0.90, 1.0), 0, 1, 5), "amber": ((1.0, 0.45, 0.10), 0, 1, 6)}
plated_before = common.as_before


def material(name, *what):
    m = plated_before(name, *what)
    n, l = m.node_tree.nodes, m.node_tree.links
    for q in n:
        if q.type == "TEX_IMAGE":
            q.image = bpy.data.images.load(os.path.abspath(HERE + "plates.png"), check_existing=True)
            q.image.colorspace_settings.name = "Non-Color"
    if name.startswith("f ") or name in ("leaf", "wall", "floor", "mark", "yellow"):          # thin things: no rounding of their edges, it costs much and hides them
        for q in [q for q in n if q.type == "BEVEL"]:
            n.remove(q)
    if what[3] and name != "glow":
        m.cycles.emission_sampling = "NONE"                                                    # seen, but what they light is said by real lamps
    if name in ("pane", "pane dim", "pane low"):                                                                       # rooms as in the game
        t, uv = n.new("ShaderNodeTexImage"), n.new("ShaderNodeUVMap")
        t.image = bpy.data.images.load(os.path.abspath("assets/models/space/hull/windows_glow.png"), check_existing=True)
        g = n.new("ShaderNodeGamma")                                                              # its numbers are those of a screen
        g.inputs["Gamma"].default_value = 1.7
        l.new(uv.outputs[0], t.inputs[0]), l.new(t.outputs[0], g.inputs[0]), l.new(g.outputs[0], next(q for q in n if q.type == "EMISSION").inputs["Color"])
    if name == "leaf":
        p, t, r = next(q for q in n if q.type == "BSDF_PRINCIPLED"), n.new("ShaderNodeTexNoise"), n.new("ShaderNodeValToRGB")
        t.inputs["Scale"].default_value, t.inputs["Detail"].default_value = 1.1, 3
        r.color_ramp.elements[0].color, r.color_ramp.elements[1].color = (0.016, 0.045, 0.009, 1), (0.10, 0.17, 0.035, 1)
        r.color_ramp.elements[0].position, r.color_ramp.elements[1].position = 0.35, 0.68
        g = n.new("ShaderNodeNewGeometry")
        l.new(g.outputs["Position"], t.inputs["Vector"]), l.new(t.outputs[0], r.inputs[0]), l.new(r.outputs[0], p.inputs["Base Color"])
    return m


ship_drawing.material = material

# ---------------------------------------------------------------- frames


def frame_of(at, along, up):
    """A wall: x along, y up as far as the wall allows, z out."""
    x = V(along).normalized()
    y = (V(up) - x * V(up).dot(x)).normalized()
    m = Matrix((x, y, x.cross(y))).transposed().to_4x4()
    m.translation = V(at)
    return m


def wall_of(bl, br, tl):
    """The frame of a wall from its corners below left, below right and above left as one sees them from outside; its length and its height."""
    bl, br, tl = V(bl), V(br), V(tl)
    m = frame_of(bl, br - bl, tl - bl)
    return m, (br - bl).length, m.to_3x3().col[1].dot(tl - bl)


def flank(h, z0, z1, s0, s1, off=0.0):
    """That part of a hull's right side as a wall: its left end is z1, towards the stern."""
    return wall_of(h.at(z1, s1, off), h.at(z0, s1, off), h.at(z1, s0, off))


def deck(h, z, s, off=0.0):
    """x outwards along the cross-section, y out of it, z aft."""
    k = min(int(s + 1e-9), h.n - 2)
    a = (h.at(z + 2, s) - h.at(z - 2, s)).normalized()
    x = h.corner(z, k + 1) - h.corner(z, k)
    x = (x - a * x.dot(a)).normalized()
    m = Matrix((x, a.cross(x), a)).transposed().to_4x4()
    m.translation = h.at(z, s, off)
    return m


def moved_to(x=0, y=0, z=0):
    return Matrix.Translation((x, y, z))


def turn(axis, degrees):
    return Matrix.Rotation(math.radians(degrees), 4, axis)


class Kit(Many):
    def __init__(self):
        super().__init__()
        self.m, self.uv = None, {}

    @contextlib.contextmanager
    def at(self, m):
        before, self.m = self.m, (self.m @ m if self.m else m)
        yield self
        self.m = before

    def face(self, pts, stuff, uv=None):
        if self.m:
            m = self.m
            pts = [m @ V(p) for p in pts]
        if uv:
            self.uv[len(self.f)] = uv
        super().face(pts, stuff)

    def both(self):
        n, faces = len(self.v), len(self.f)
        self.v += [(-x, y, z) for x, y, z in self.v]
        self.f += [tuple(n + i for i in f[::-1]) for f in self.f]
        self.s += self.s
        self.uv.update({faces + i: q[::-1] for i, q in self.uv.items()})
        return self

    def thing(self):
        mesh = bpy.data.meshes.new("kit")
        mesh.from_pydata(self.v, [], self.f)
        _slots(mesh)
        mesh.polygons.foreach_set("material_index", [NUMBER[s] for s in self.s])
        if self.uv:
            u = np.zeros((len(mesh.loops), 2), np.float32)
            for i, q in self.uv.items():
                a = mesh.polygons[i].loop_start
                u[a:a + len(q)] = q
            mesh.uv_layers.new(name="UVMap").data.foreach_set("uv", u.ravel())
        t = bpy.data.objects.new("kit", mesh)
        bpy.context.scene.collection.objects.link(t)
        self.v, self.f, self.s, self.uv = [], [], [], {}
        return t

    # ---- plain shapes
    def tube(self, pts, r, stuff="steel", n=6, caps=False):
        p = [V(q) for q in pts]
        d = [(p[min(i + 1, len(p) - 1)] - p[max(i - 1, 0)]).normalized() for i in range(len(p))]
        ref = min(((1, 0, 0), (0, 1, 0), (0, 0, 1)), key=lambda a: max(abs(V(a).dot(q)) for q in d))
        rings = []
        for i, q in enumerate(p):
            own = (p[i + 1] - q).normalized() if i + 1 < len(p) else d[i]
            f = 1 / max(d[i].dot(own), 0.5)
            x = V(ref).cross(d[i]).normalized()
            y = d[i].cross(x)
            rings.append([q + r * f * (x * math.cos(2 * math.pi * (k + 0.5) / n) + y * math.sin(2 * math.pi * (k + 0.5) / n)) for k in range(n)])
        self.rings(rings, stuff, caps)

    def turned(self, profile, stuff, n=8, axis="y", spin=0.5, caps=True):
        """profile: (radius, height) along y (or z)."""
        def ring(r, h):
            q = [(r * math.cos(2 * math.pi * (k + spin) / n), r * math.sin(2 * math.pi * (k + spin) / n)) for k in range(n)]
            return [(a, h, -b) if axis == "y" else (a, b, h) for a, b in q]
        self.rings([ring(*p) for p in profile], stuff, caps)

    def quad(self, x0, y0, x1, y1, z, stuff, uv=None):
        self.face([(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)], stuff, uv)

    def pane(self, x, y, w, h, z, rng, lit=True, warm=0.8, how=None):
        """One room seen through its window."""
        while True:
            i, j = rng.randrange(8), rng.randrange(7)
            cool = (j, i) in {(0, 2), (0, 3), (0, 4), (1, 5), (2, 2), (2, 3), (3, 1), (3, 7), (4, 0), (4, 1), (5, 0), (5, 7), (6, 1), (6, 4), (6, 5)}
            if cool == (rng.random() > warm):
                break
        if not lit:
            j = 7
        u, v = i / 8, 1 - (j + 1) / 8
        self.quad(x, y, x + w, y + h, z, how or "pane", [(u, v), (u + 1 / 8, v), (u + 1 / 8, v + 1 / 8), (u, v + 1 / 8)])

    # ---- walls
    def homes(self, l, h, rng, lit=0.6, pitch=3.1, step=2.4, size=(1.5, 1.35), ledge=True, ribs=0, margin=1.2, empty=0.10, warm=0.8):
        """Decks of 3 m: a ledge at each floor, rooms of two to five panes, some dark, here and there none."""
        n = max(1, int(h / pitch + 0.05))
        y0 = (h - n * pitch) / 2
        for r in range(n):
            y = y0 + r * pitch
            if ledge:
                self.box((0.3, y - 0.16, -0.3), (l - 0.3, y + 0.16, 0.42), "metal")
            x = margin
            while x < l - margin - size[0]:
                many, on, none = rng.randint(3, 8), rng.random() < lit, rng.random() < empty
                how = rng.choice(("pane", "pane", "pane dim", "pane dim", "pane low"))
                for _ in range(many):
                    if x < l - margin - size[0] and not none:
                        self.pane(x, y + 0.95, size[0], size[1], 0.06, rng, on and rng.random() < 0.94, warm, how if rng.random() < 0.85 else None)
                    x += step
                x += rng.choice((0.0, 0.0, step))
        if ledge:
            self.box((0.3, y0 + n * pitch - 0.16, -0.3), (l - 0.3, y0 + n * pitch + 0.16, 0.42), "metal")
        for x in (np.arange(ribs / 2, l, ribs) if ribs else ()):
            self.box((x - 0.35, y0 - 0.3, -0.3), (x + 0.35, y0 + n * pitch + 0.3, 0.8), "metal")

    def pipes(self, l, h, rng, lamp=True):
        """What runs between the decks: upright pipes in clamps, a vessel, a box with valves, one lamp."""
        x = 0.9
        while x < l - 0.8:
            r = rng.choice((0.35, 0.5, 0.5, 0.8))
            s = rng.choice(("duct", "duct", "steel", "metal", "copper", "mark" if r < 0.6 else "duct"))
            if rng.random() < 0.16 and l - x > 4:
                self.box((x, h * 0.2, 0), (x + 3.0, h * 0.2 + 5, 2.0), "metal", 0.15), self.tube([(x + 1.5, h * 0.2 + 5, 0.9), (x + 1.5, h, 0.9)], 0.4, "steel", 8), self.tube([(x + 1.5, 0, 0.9), (x + 1.5, h * 0.2, 0.9)], 0.4, "steel", 8)
                x += 4.2
                continue
            self.tube([(x, 0, r + 0.25), (x, h, r + 0.25)], r, s, 8)
            x += 2 * r + rng.choice((0.25, 0.25, 0.9))
        for y in np.arange(h * 0.12, h, h * 0.25):
            self.box((0, y - 0.25, 0), (l, y + 0.25, 0.5), "metal"), self.box((0, y - 0.18, 1.9), (l, y + 0.18, 2.1), "metal")

    def railing(self, pts, post=2.4, high=1.1):
        for a, b in zip(pts, pts[1:]):
            a, b = V(a), V(b)
            n = max(1, round((b - a).length / post))
            for i in range(n + 1):
                q = a.lerp(b, i / n)
                self.box((q.x - 0.045, q.y, q.z - 0.045), (q.x + 0.045, q.y + high, q.z + 0.045), "mark")
            for y in (high, high * 0.52):
                self.tube([a + V((0, y, 0)), b + V((0, y, 0))], 0.045, "mark", 4)

    def person(self, at, rng, suit=None, high=1.78):
        x, y, z = at
        s = suit or rng.choice(("f blue", "f blue", "f mid", "wall", "yellow"))
        a = rng.uniform(0, 180)
        with self.at(moved_to(x, y, z) @ turn("Y", a)):
            self.box((-0.17, 0, -0.11), (0.17, 0.48 * high, 0.11), "f dark"), self.box((-0.24, 0.46 * high, -0.14), (0.24, 0.84 * high, 0.14), s, 0.03), self.box((-0.10, 0.86 * high, -0.11), (0.10, high, 0.11), "copper")

    def tree(self, at, high, rng):
        x, y, z = at
        self.tube([(x, y, z), (x + rng.uniform(-0.2, 0.2), y + 0.55 * high, z)], 0.12, "blanket", 5)
        for _ in range(5):
            r = high * rng.uniform(0.15, 0.24)
            c = V((x + rng.uniform(-0.2, 0.2) * high, y + high * rng.uniform(0.50, 0.84), z + rng.uniform(-0.2, 0.2) * high))
            q = [[c + V((r * f * math.cos(2 * math.pi * k / 7 + a), h * r, r * f * math.sin(2 * math.pi * k / 7 + a))) * 1.0 for k in range(7)] for h, f, a in ((-0.8, 0.45, 0), (-0.3, rng.uniform(0.8, 1.05), 0.4), (0.35, rng.uniform(0.75, 1.0), 0.1), (0.9, 0.35, 0.5))]
            self.rings(q, "leaf")

    def promenade(self, l, h, rng, deep=7.0, pane=3.0, people=0.5):
        """A walk behind tall glass: a back wall with doors and two rows of rooms, trees in beds, lamps along its ceiling. The opening has to be there already, its foot at y = 0, its glass at z = 0."""
        self.box((0, -0.05, -deep), (l, 0.05, 0), "floor"), self.quad(0, 0, l, h, -deep, "wall")
        self.face([(0, h, 0), (l, h, 0), (l, h, -deep), (0, h, -deep)], "wall")
        for x in (0, l):
            self.face([(x, 0, -deep), (x, 0, 0), (x, h, 0), (x, h, -deep)], "wall")
        with self.at(moved_to(0, 0, -deep)):
            self.homes(l, 3.1, rng, 0.85, ledge=False, warm=0.9)
        if h > 6.4:                                                                            # a gallery above
            self.box((0, 3.3, -deep), (l, 3.6, -deep + 2.2), "wall"), self.railing([(0, 3.6, -deep + 2.1), (l, 3.6, -deep + 2.1)])
            with self.at(moved_to(0, 3.5, -deep)):
                self.homes(l, 3.1, rng, 0.75, ledge=False, warm=0.9)
        self.box((0, h - 0.25, -deep + 2.6), (l, h - 0.05, -deep + 2.9), "warm"), self.box((0, h - 0.25, -1.2), (l, h - 0.05, -0.95), "warm")
        x = 3.0
        while x < l - 4:                                                                       # beds with trees between benches
            w = rng.uniform(4, 9)
            self.box((x, 0, -3.3), (min(x + w, l - 1), 0.6, -1.4), "blanket", 0.0, "leaf")
            for a in np.arange(x + 1.2, min(x + w, l - 1) - 0.8, 2.6):
                self.tree((a, 0.5, -2.3 + rng.uniform(-0.3, 0.3)), rng.uniform(3.2, 0.86 * h), rng)
            x += w + rng.uniform(4, 9)
        for _ in range(int(l * people / 2)):
            self.person((rng.uniform(1, l - 1), 0.05, rng.choice((-0.7, -4.4, -5.0)) + rng.uniform(-0.3, 0.3)), rng)
        for x in np.arange(0, l + 0.1, pane):                                                  # bars, one tall sheet between each two
            self.box((x - 0.11, 0, -0.2), (x + 0.11, h, 0.22), "mark")
        for y in (0, h * 0.5, h):
            self.box((0, y - 0.10, -0.15), (l, y + 0.10, 0.18), "mark")
        self.quad(0, 0, l, h, 0.0, "glass")

    def collar(self, rng, r=4.2):
        """Where a ship of ours lies alongside: a ring that reaches out, clamps, a door, lamps and a window for whoever watches over it."""
        self.turned([(r + 2.0, -0.5), (r + 2.0, 0.5), (r + 1.5, 0.8)], "metal", 8, "z")
        self.turned([(r, 0.6), (r, 2.6), (r - 0.5, 2.9), (r - 1.1, 2.9), (r - 1.1, 1.0)], "steel", 16, "z", caps=False), self.turned([(r - 1.1, 1.0), (0.01, 1.0)], "dark", 16, "z")
        for w, s in ((r * 0.52, "paint"), (r * 0.10, "gap")):
            self.box((-w, -r * 0.52, 0.9 if s == "paint" else 1.1), (w, r * 0.52, 1.16 if s == "paint" else 1.2), s)
        for k in range(8):
            a = 2 * math.pi * (k + 0.5) / 8
            with self.at(turn("Z", math.degrees(a))):
                self.box((r - 0.2, -0.5, 0.5), (r + 1.3, 0.5, 2.2), "yellow" if k % 4 == 0 else "duct", 0.1), self.box((r + 1.5, -0.25, 0.7), (r + 1.9, 0.25, 0.95), "light")
        self.box((r + 3.0, -1.4, -0.1), (r + 9.2, 1.6, 0.9), "metal", 0.2)
        for i in range(3):
            self.pane(r + 3.5 + 1.85 * i, -0.3, 1.5, 1.35, 0.94, rng, True, 0.3)

    def boat(self, l=9.0):
        """A life boat, its nose out of the wall (along z): 9 m, room for twenty."""
        o = lambda w, h, z, y=0.0: [(a, b + y, z) for a, b in chamfered(w, h, 0.38 * min(w, h))]
        self.rings([o(1.1, 0.7, 0.6, -0.3), o(1.75, 1.4, -1.2), o(1.9, 1.6, -3.0), o(1.9, 1.6, -l + 1), o(1.3, 1.2, -l)], "f grey")
        self.rings([o(1.93, 1.63, -3.2), o(1.93, 1.63, -4.0)], "edge"), self.box((-1.2, 0.35, -0.75), (1.2, 0.95, -0.35), "visor")

    def boats(self, many, rng, pitch=6.4, h=5.2, deep=10.5):
        """Niches side by side, each with a boat on its rail; what they are cut with is `boats_cut`."""
        for i in range(many):
            x = (i + 0.5) * pitch
            if i != many - 2:                                                                  # one of them is out
                with self.at(moved_to(x, h / 2 + 0.1, -0.6)):
                    self.boat()
            for s in (-1, 1):
                self.box((x + s * 1.3 - 0.15, 0.0, -deep), (x + s * 1.3 + 0.15, 0.5, 1.2), "steel")
            self.box((x - pitch / 2 + 0.5, h + 0.05, 0.0), (x + pitch / 2 - 0.5, h + 0.5, 0.7), "metal"), self.box((x - 1.0, h - 0.25, -1.4), (x + 1.0, h - 0.1, -1.0), "light")
            self.box((x - pitch / 2 + 0.5, -0.5, 0.0), (x + pitch / 2 - 0.5, -0.05, 0.9), "yellow" if i % 2 else "metal")
        for i in range(many + 1):
            self.box((i * pitch - 0.45, -0.5, 0.0), (i * pitch + 0.45, h + 0.5, 0.75), "metal")

    # ---- decks
    def turret(self, n=3, up=5.0, size=1.0, barrel=11.5):
        """Ten metres across; three barrels of half a metre. Its foot at y = 0, its mouths along -z."""
        with self.at(Matrix.Scale(size, 4)):
            self.turned([(5.3, -0.2), (5.3, 0.5), (4.7, 1.0)], "duct", 16)
            side = [(-4.6, 1.0), (-3.6, 2.9), (-1.4, 4.0), (3.4, 4.0), (5.0, 2.9), (5.0, 1.0)]
            self.rings([[(x, 1.0 + (y - 1.0) * f, z * g) for z, y in side] for x, f, g in ((-4.5, 0.45, 0.72), (-3.5, 1, 1), (3.5, 1, 1), (4.5, 0.45, 0.72))], "paint")
            self.box((-2.4, 3.9, 0.2), (-1.0, 4.9, 2.0), "metal", 0.15), self.box((1.2, 3.9, 1.4), (2.9, 4.5, 3.2), "dark", 0.1)
            self.box((-3.2, 1.5, -5.0), (3.2, 2.9, -2.6), "dark")
            for i in range(n):
                x = (i - (n - 1) / 2) * 1.9
                with self.at(moved_to(x, 2.2, -4.2) @ turn("X", up)):
                    self.tube([(0, 0, 0), (0, 0, -barrel)], 0.27, "duct", 8), self.tube([(0, 0, 0), (0, 0, -barrel * 0.4)], 0.44, "steel", 8), self.tube([(0, 0, -barrel), (0, 0, -barrel - 0.05 - 0.9)], 0.37, "dark", 8, True)

    def radiator(self, l, high, lean=14.0, bars=6):
        """One sheet that stands on the deck on a pipe as thick as a man: l along, its foot at y = 0."""
        with self.at(turn("Z", -lean)):
            self.tube([(0, 0.7, -l / 2 - 1), (0, 0.7, l / 2 + 1)], 0.75, "steel", 8, True)
            self.box((-0.16, 1.0, -l / 2), (0.16, high, l / 2), "heat")
            for z in np.linspace(-l / 2, l / 2, bars + 1):
                self.box((-0.34, 0.9, z - 0.16), (0.34, high + 0.15, z + 0.16), "duct")
            for y in (1.2, high * 0.5, high):
                self.box((-0.30, y - 0.13, -l / 2), (0.30, y + 0.13, l / 2), "duct")
            for z in (-l / 2 + 1, l / 2 - 1):
                self.box((-1.0, -2.5, z - 0.7), (1.0, 1.3, z + 0.7), "metal", 0.2)

    def comb(self, l, many, pitch=5.6, high=8.5, parts=4):
        """A field of long fins that stand upright beside each other, in frames: l along, its middle at 0, its foot on the armour."""
        w = (many - 1) * pitch
        for k in range(many):
            x = -w / 2 + k * pitch
            for i in range(parts):
                a, b = -l / 2 + l * i / parts + 0.5, -l / 2 + l * (i + 1) / parts - 0.5
                self.box((x - 0.13, 0.9, a), (x + 0.13, high, b), "heat"), self.tube([(x, 0.9, a - 0.2), (x, 0.9, b + 0.2)], 0.45, "steel", 6)
                for y in (high * 0.36, high * 0.68, high):
                    self.box((x - 0.24, y - 0.09, a), (x + 0.24, y + 0.09, b), "duct")
        for i in range(parts + 1):
            z = -l / 2 + l * i / parts
            self.box((-w / 2 - 1.6, -1, z - 0.45), (w / 2 + 1.6, 1.5, z + 0.45), "metal")
            for k in range(many):
                self.box((-w / 2 + k * pitch - 0.3, 1.0, z - 0.3), (-w / 2 + k * pitch + 0.3, high + 0.3, z + 0.3), "metal")

    def vent(self, w, l, step=1.5):
        """A field of slats in a frame, sunk into the armour: what the reactors below breathe out through."""
        for a, b in (((-w / 2 - 0.8, -0.5, -l / 2 - 0.8), (-w / 2, 0.4, l / 2 + 0.8)), ((w / 2, -0.5, -l / 2 - 0.8), (w / 2 + 0.8, 0.4, l / 2 + 0.8)), ((-w / 2, -0.5, -l / 2 - 0.8), (w / 2, 0.4, -l / 2)), ((-w / 2, -0.5, l / 2), (w / 2, 0.4, l / 2 + 0.8))): self.box(a, b, "metal")
        self.box((-w / 2, -0.3, -l / 2), (w / 2, 0.03, l / 2), "gap")
        for z in np.arange(-l / 2 + 0.5, l / 2 - 0.4, step):
            self.face([(-w / 2, 0.05, z), (w / 2, 0.05, z), (w / 2, 0.38, z + step * 0.62), (-w / 2, 0.38, z + step * 0.62)][::-1], "duct")
        for x in (-w / 6, w / 6): self.box((x - 0.3, 0, -l / 2), (x + 0.3, 0.45, l / 2), "metal")

    def lids(self, nx, nz, w=4.6, l=6.2, gap=1.1):
        """Flush lids in rows, each over a tube with a missile."""
        for i in range(nx):
            for j in range(nz):
                x, z = (i - (nx - 1) / 2) * (w + gap), (j - (nz - 1) / 2) * (l + gap)
                self.box((x - w / 2 - 0.25, -0.2, z - l / 2 - 0.25), (x + w / 2 + 0.25, 0.04, z + l / 2 + 0.25), "gap"), self.box((x - w / 2, 0, z - l / 2), (x + w / 2, 0.22, z + l / 2), "metal", 0.05)
                self.box((x - w / 2 + 0.4, 0.2, z + l / 2 - 0.9), (x - w / 2 + 1.4, 0.4, z + l / 2 - 0.5), "steel"), self.box((x + w / 2 - 1.4, 0.2, z + l / 2 - 0.9), (x + w / 2 - 0.4, 0.4, z + l / 2 - 0.5), "steel")

    def dish(self, r=4.0, tilt=50, spin=0.0):
        self.tube([(0, 0, 0), (0, r * 0.9, 0)], 0.35, "steel", 6), self.box((-0.8, 0, -0.8), (0.8, 0.7, 0.8), "metal", 0.1)
        with self.at(moved_to(0, r * 0.95, 0) @ turn("Y", spin) @ turn("X", tilt)):
            self.turned([(0.4, -0.3), (r * 0.6, 0.15 * r), (r, 0.42 * r), (r * 0.96, 0.44 * r), (r * 0.58, 0.20 * r), (0.01, 0.02)], "paint", 16, caps=False)
            for k in range(3):
                a = 2 * math.pi * k / 3
                self.tube([(r * 0.8 * math.cos(a), 0.3 * r, r * 0.8 * math.sin(a)), (0, 0.85 * r, 0)], 0.07, "steel", 4)
            self.box((-0.3, 0.8 * r, -0.3), (0.3, 0.95 * r, 0.3), "dark")

    def mast(self, high, w=2.6):
        """Four legs, braced, two yards with what listens on them."""
        leg = lambda sx, sz, y: V((sx * w * (1 - 0.62 * y / high), y, sz * w * (1 - 0.62 * y / high)))
        for sx, sz in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
            self.tube([leg(sx, sz, 0), leg(sx, sz, high)], 0.20, "steel", 5)
        n = max(3, round(high / 3.4))
        for i in range(n):
            a, b = high * i / n, high * (i + 1) / n
            for (p, q), (r, s) in (((-1, -1), (1, -1)), ((1, -1), (1, 1)), ((1, 1), (-1, 1)), ((-1, 1), (-1, -1))):
                self.tube([leg(p, q, a), leg(r, s, b)], 0.09, "steel", 4), self.tube([leg(p, q, b), leg(r, s, b)], 0.09, "steel", 4)
        for y, x in ((0.62 * high, 6.5), (0.86 * high, 4.2)):
            self.box((-x, y - 0.25, -0.35), (x, y + 0.25, 0.35), "metal")
            for s in (-1, 1):
                self.box((s * x - 0.7, y - 0.9, -0.7), (s * x + 0.7, y + 1.3, 0.7), "mark", 0.15), self.tube([(s * x * 0.6, y, 0), (s * x * 0.6, y + 3.4, 0)], 0.06, "steel", 4)
        self.tube([(0, high, 0), (0, high + 7, 0)], 0.10, "steel", 5), self.box((-0.25, high + 7, -0.25), (0.25, high + 7.5, 0.25), "red")

    def tank(self, l, r, stuff="mark", bands=3):
        """A vessel along z from 0 to l, lying on two saddles; its middle at y = 0."""
        self.turned([(0.25 * r, 0), (0.72 * r, 0.16 * r), (r, 0.55 * r), (r, l - 0.55 * r), (0.72 * r, l - 0.16 * r), (0.25 * r, l)], stuff, 14, "z")
        for i in range(bands):
            z = l * (i + 0.5) / bands
            self.turned([(r + 0.02, z - 0.35), (r + 0.22, z - 0.35), (r + 0.22, z + 0.35), (r + 0.02, z + 0.35)], "duct", 14, "z", caps=False)
            self.box((-r * 0.75, -r - 1.0, z - 0.4), (r * 0.75, -r * 0.55, z + 0.4), "metal")

    def machine(self, w, h, l, rng):
        """Something that hums, its foot at 0, its middle at x = 0: a pump house, a transformer with fins, a heat exchanger, or a switch room with a light in it."""
        kind = rng.randrange(4)
        if kind == 0:
            self.box((-w / 2, 0, 0), (w / 2, h * 0.7, l), "metal", 0.3)
            for z in np.arange(1.0, l - 1, 0.9):
                self.box((-w / 2 - 0.15, h * 0.15, z), (w / 2 + 0.15, h * 0.55, z + 0.3), "dark")
            self.turned([(w * 0.28, h * 0.7), (w * 0.28, h), (w * 0.22, h * 1.02)], "duct", 10) if l < 1 else None
            with self.at(moved_to(0, 0, l / 2)):
                self.turned([(w * 0.28, h * 0.68), (w * 0.28, h * 0.92), (w * 0.20, h * 0.92), (w * 0.20, h * 0.75)], "steel", 12, caps=False), self.turned([(w * 0.2, h * 0.8), (0.01, h * 0.8)], "gap", 12)
        elif kind == 1:
            self.box((-w * 0.32, 0, 0.3), (w * 0.32, h * 0.8, l - 0.3), "duct", 0.2)
            for z in np.arange(0.2, l, 0.7):
                self.box((-w / 2, 0.3, z), (w / 2, h * 0.72, z + 0.16), "metal")
            for z in (l * 0.25, l * 0.5, l * 0.75):
                with self.at(moved_to(0, h * 0.8, z)):
                    self.turned([(0.35, 0), (0.5, 0.3), (0.35, 0.6), (0.5, 0.9), (0.2, 1.4)], "blanket", 8)
        elif kind == 2:
            r = min(w, h) * 0.24
            for x in (-w * 0.26, w * 0.26):
                with self.at(moved_to(x, r + 0.9, 0)):
                    self.tank(l, r, "steel", 3)
            with self.at(moved_to(0, r * 2.6 + 0.9, 0)):
                self.tank(l * 0.8, r * 0.9, "copper", 2)
        else:
            self.box((-w / 2, 0, 0), (w / 2, h * 0.75, l), "paint", 0.25), self.box((-w / 2 + 0.6, h * 0.75, 0.8), (w / 2 - 0.6, h * 0.95, l * 0.6), "metal", 0.2)
            for s in (-1, 1):
                with self.at(frame_of((s * (w / 2 + 0.02), h * 0.3, l if s > 0 else 0), (0, 0, -s), (0, 1, 0))):
                    for i in range(int((l - 1) / 2.1)):
                        self.pane(0.7 + 2.1 * i, 0, 1.5, 1.2, 0.03, rng, True, 0.5)

    def trench(self, z0, z1, half, floor, high, rng, step=26.0, corridors=(1, 4, 7)):
        """Between the armour: two rows of machines, a bundle of pipes with clamps between them, a walk with a railing, and every 26 m something that holds both sides apart: a girder, or a corridor for people. floor(z), high(z): how deep it is there."""
        for side in (-1, 1):
            z = z0 + 2
            while z < z1 - 8:
                l = rng.uniform(6, 13)
                w = half * 0.52
                with self.at(moved_to(side * (half - w / 2 - 0.4), floor(z) - 0.5, z)):
                    self.machine(w * rng.uniform(0.8, 1.0), min(high(z) * 0.62, rng.uniform(5, 9.5)), min(l, z1 - z - 2), rng)
                z += l + rng.uniform(1.0, 2.4)
        run = [(-0.36, 1.5, 0.85, "duct"), (-0.16, 1.2, 0.6, "copper"), (0.02, 1.2, 0.6, "steel"), (0.20, 1.2, 0.6, "steel"), (0.38, 1.5, 0.85, "duct"), (-0.07, 2.6, 0.45, "blanket"), (0.11, 2.6, 0.45, "mark")]
        for x, y, r, s in run:
            n = max(2, round((z1 - z0) / 40))
            self.tube([(x * half, floor(z) + y, z) for z in np.linspace(z0, z1, n + 1)], r, s, 8)
        for z in np.arange(z0 + 5, z1 - 2, 6.5):
            self.box((-0.46 * half, floor(z) - 0.5, z), (0.46 * half, floor(z) + 0.5, z + 0.5), "metal"), self.box((-0.46 * half, floor(z) + 3.1, z), (0.46 * half, floor(z) + 3.35, z + 0.5), "metal")
            self.box((-0.3, floor(z) + 3.4, z + 2), (0.3, floor(z) + 3.55, z + 2.4), "amber" if int(z) % 2 else "light")
        for i, z in enumerate(np.arange(z0 + step * 0.6, z1 - 4, step)):
            y = floor(z) + high(z)
            if i in corridors:
                o = lambda x: [(x, y - 2.4 + b, z + 2 + a) for a, b in chamfered(2.2, 2.0, 0.7)]
                self.rings([o(-half - 1), o(half + 1)], "paint")
                for s in (-1, 1):
                    with self.at(frame_of((-s * half * 0.92, y - 2.9, z + 2 + s * 2.23), (s, 0, 0), (0, 1, 0))):
                        for k in range(int(half * 1.8 / 2.1)):
                            self.pane(0.3 + 2.1 * k, 0, 1.5, 1.2, 0, rng, True, 0.9)
            else:
                for a in (0.0, 2.8):
                    self.box((-half - 1, y - 0.9, z + a), (half + 1, y, z + a + 0.7), "metal"), self.box((-half - 1, y - 3.6, z + a + 0.1), (half + 1, y - 3.1, z + a + 0.6), "metal")
                    for k in range(8):
                        x = -half + half / 4 * k
                        self.tube([(x, y - 3.4 if k % 2 else y - 0.5, z + a + 0.35), (x + half / 4, y - 0.5 if k % 2 else y - 3.4, z + a + 0.35)], 0.16, "metal", 4)

    def engine(self, r, l, z, rng, petals=12, behind=0.0):
        """A main drive: a housing of l metres with ribs, a throat, vanes, a plug, its fire deep inside. Its axis z, its mouth at z."""
        n = 8
        self.turned([(0.01, z - l), (r * 0.90, z - l), (r * 1.0, z - l + 4), (r * 1.0, z - 9.5)], "metal", n, "z", caps=False)
        for a in np.arange(z - l + 7, z - 12, 6.5):                                            # ribs
            self.turned([(r * 0.98, a), (r * 1.07, a), (r * 1.07, a + 1.2), (r * 0.98, a + 1.2)], "paint" if behind and a < z - behind else "dark", n, "z", caps=False)
        d = 0.85 * r
        out = [(r * 0.96, z - 10), (r * 1.01, z - 8.5), (r * 0.95, z), (r * 0.875, z), (r * 0.82, z - d * 0.42), (r * 0.72, z - d * 0.85), (r * 0.68, z - d)]
        self.turned(out[:4], "duct", n, "z", caps=False), self.turned(out[3:6], "steel", n, "z", caps=False), self.turned(out[5:], "heat", n, "z", caps=False)
        self.turned([(r * 0.68, z - d), (r * 0.56, z - d - 0.1)], "glow low", n, "z", caps=False), self.turned([(r * 0.56, z - d - 0.1), (0.01, z - d - 0.1)], "glow", n, "z", caps=False)
        for k in range(n):                                                                     # the seams of its petals, and rams for each
            a = 2 * math.pi * k / n
            with self.at(turn("Z", math.degrees(a))):
                c = math.cos(math.pi / n)
                self.box((r * 0.90 * c, -0.35, z - 8), (r * 1.03 * c, 0.35, z + 0.3), "dark")
                if r > 10: self.box((r * 0.98 * c, -0.7, z - 24), (r * 1.34 * c, 0.7, z - 15), "metal", 0.1)           # what holds it
                for e in (-0.18, 0.18): self.tube([(r * 1.02 * c, r * e, z - 13), (r * 0.99 * c, r * e, z - 4)], r * 0.027, "steel", 6)
                self.box((r * 0.16, -0.016 * r, z - d * 0.86), (r * 0.74, 0.016 * r, z - d * 0.72), "dark")       # vanes
        self.turned([(r * 0.17, z - d), (r * 0.17, z - d * 0.72), (r * 0.05, z - d * 0.5)], "duct", 8, "z")

    def girder(self, a, b, up, high, wide, stuff="metal", bays=None, r=0.35):
        """Four chords and their braces from a to b."""
        a, b = V(a), V(b)
        d = (b - a).normalized()
        u = (V(up) - d * V(up).dot(d)).normalized()
        w = d.cross(u)
        c = lambda t, i: a.lerp(b, t) + u * high / 2 * (1, 1, -1, -1)[i] + w * wide / 2 * (1, -1, -1, 1)[i]
        n = bays or max(2, round((b - a).length / high))
        for i in range(4):
            self.tube([c(0, i), c(1, i)], r, stuff, 4)
        for k in range(n):
            for i in range(4):
                j = (i + 1) % 4
                self.tube([c(k / n, i), c((k + 1) / n, j)], r * 0.6, stuff, 4), self.tube([c(k / n, i), c(k / n, j)], r * 0.6, stuff, 4)

    def tunnel(self, w, h, deep, rng, frame=2.0, out=1.5, stuff="paint", back=True, walls=True):
        """A deck that one flies into along its length, seen from its mouth (a wall's frame, its foot below left at 0): a frame, ribs, lamps along the ceiling, a line on the floor, and at the end a wall with windows."""
        f = frame
        for a, b in (((-f, -f, -4), (w + f, 0, out)), ((-f, h, -4), (w + f, h + f, out)), ((-f, 0, -4), (0, h, out)), ((w, 0, -4), (w + f, h, out))): self.box(a, b, stuff)
        self.box((0, -0.02, -deep), (w, 0.04, 0), "floor"), self.box((w / 2 - 0.3, 0.02, -deep + 2), (w / 2 + 0.3, 0.08, -2), "yellow")
        if walls:
            self.face([(0.02, 0, -deep), (0.02, 0, 0), (0.02, h, 0), (0.02, h, -deep)], "wall"), self.face([(w - 0.02, 0, 0), (w - 0.02, 0, -deep), (w - 0.02, h, -deep), (w - 0.02, h, 0)], "wall"), self.face([(0, h - 0.02, 0), (w, h - 0.02, 0), (w, h - 0.02, -deep), (0, h - 0.02, -deep)], "wall")
        for a in np.arange(3, deep - 3, 9.0):
            for x0, x1 in ((0, 0.8), (w - 0.8, w)): self.box((x0, 0, -a - 1), (x1, h, -a), "metal")
            self.box((0, h - 1.2, -a - 1), (w, h, -a), "metal")
            for x in (w * 0.16, w * 0.84): self.box((x - 0.6, h - 0.4, -a - 7), (x + 0.6, h - 0.2, -a - 2), "cool")
            for x in (1.3, w - 1.8): self.box((x, 0.1, -a - 1), (x + 0.5, 0.35, -a - 0.5), "warm")
        for x in np.arange(1.0, w - 0.6, 2.2): self.box((x, -0.5, out), (x + 0.7, -0.25, out + 0.08), "warm")
        if back:
            self.quad(0, 0, w, h, -deep + 0.1, "wall")
            with self.at(moved_to(w * 0.1, h * 0.38, -deep + 0.2)): self.homes(w * 0.8, h * 0.5, rng, 0.9)

    def emblem(self, h, lift=0.15):
        """The Watch's: a star between two bars. On a wall, its middle at 0."""
        p = [(r * h * math.sin(P8 * k), r * h * math.cos(P8 * k), lift) for k, r in enumerate((0.48, 0.16) * 4)]
        for k in range(8):
            self.face([(0, 0, lift), p[(k + 1) % 8], p[k]], "mark")
        for s in (-1, 1):
            a, b = sorted((s * 0.52 * h, s * 1.25 * h))
            self.quad(a, -0.08 * h, b, 0.08 * h, lift, "mark")


LIGHTS = []


def lamp_at(kind, at, to, watts, colour=(1.0, 0.80, 0.58), size=1.0, wide=None, angle=70, mirror=True):
    """A real light: 'area' (size x wide), 'spot' or 'point'. Both sides of the ship, if it is not in the middle."""
    for s in (1, -1) if mirror and abs(at[0]) > 0.5 else (1,):
        q = bpy.data.lights.new("lamp", kind.upper())
        q.energy, q.color = watts, colour
        if kind == "area":
            q.shape, q.size, q.size_y = "RECTANGLE", size, wide or size
        elif kind == "spot":
            q.spot_size, q.spot_blend, q.shadow_soft_size = math.radians(angle), 0.7, size
        else:
            q.shadow_soft_size = size
        o = bpy.data.objects.new("lamp", q)
        d = V((s * (to[0] - at[0]), to[1] - at[1], to[2] - at[2]))
        o.matrix_world = Matrix.Translation((s * at[0], at[1], at[2])) @ (-d).to_track_quat("Z", "Y").to_matrix().to_4x4()
        bpy.context.scene.collection.objects.link(o)
        LIGHTS.append(o)


CRAFT, FLYING = {}, []


def craft(name, at, towards=(0, 0, -1), roll=0.0, mirror=False):
    """One of ours out of the game: "harrier" (26 m) or "osprey" (150 m)."""
    if name not in CRAFT:
        z = np.load(f"{HERE}ours_{name}.npz")
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(z["v"].tolist(), [], z["f"].tolist())
        _slots(mesh)
        kinds = [NUMBER[str(k)] for k in z["kinds"]]
        mesh.polygons.foreach_set("material_index", np.array(kinds)[z["s"]].astype(np.int32))
        CRAFT[name] = mesh
    for s in (1, -1) if mirror else (1,):
        o = bpy.data.objects.new(name, CRAFT[name])
        o.matrix_world = Matrix.Translation((s * at[0], at[1], at[2])) @ facing((s * towards[0], towards[1], towards[2])) @ turn("Z", roll)
        bpy.context.scene.collection.objects.link(o)
        FLYING.append(o)


def hangar_cut(x, z, l, y0, h, deep, out=14):
    return box((x + (out - deep) / 2, y0 + h / 2, z), (out + deep, h, l), "wall")


def hangar(k, x, z, l, y0, h, deep, rng, ships=3, number=1, mirror=True, power=1.0):
    """What is in a hangar of the right flank, l along, its deck at y0, its mouth at x: a deck with marked places and fighters on them, a crane below the ceiling, rooms at the back, people, lamps, and a frame with a shutter around the mouth."""
    w = frame_of((x, y0, z + l / 2), (0, 0, -1), (0, 1, 0))                                     # x along (towards the bow), y up, z out
    with k.at(w):
        k.box((0, -0.03, -deep), (l, 0.04, 0.0), "floor")
        # ---- the mouth: a collar with a shutter's slot, lamps, stripes
        e = 1.3
        for a, b in (((-e, -e, -1.6), (l + e, 0, 1.0)), ((-e, h, -1.6), (l + e, h + e, 1.0)), ((-e, 0, -1.6), (0, h, 1.0)), ((l, 0, -1.6), (l + e, h, 1.0))):
            k.box(a, b, "metal")
        k.box((0.3, h - 2.0, -1.2), (l - 0.3, h, -0.5), "paint")                               # the shutter, drawn up
        for a in np.arange(0.5, l - 1, 2.0):
            k.box((a, h - 1.98, -0.5), (a + 1.0, h - 1.5, -0.42), "yellow")
            k.box((a + 0.3, -0.45, 1.0), (a + 0.9, -0.2, 1.08), "warm")
        # ---- walls with frames, a ceiling with beams and lamps
        for a in np.arange(l / 12, l, l / 6):
            k.box((a - 0.5, h - 1.5, -deep + 0.2), (a + 0.5, h, -1.8), "metal"), k.box((a - 0.5, 0, -deep), (a + 0.5, h, -deep + 1.0), "metal")
        for i in range(6):
            a = l * (i + 0.5) / 6 + l / 24
            for b in (-deep * 0.22, -deep * 0.5, -deep * 0.78):
                k.box((a + 1.2, h - 0.5, b - 3), (a + 1.9, h - 0.3, b + 3), "cool")
        for b in np.arange(-deep + 4, -2, 7.0):
            for a, c in ((0, 0.7), (l - 0.7, l)):
                k.box((a, 0, b), (c, h, b + 0.9), "metal")
        # ---- the back: doors of three heights, a control room along it, a walk below its panes
        k.box((l * 0.22, h * 0.52, -deep), (l * 0.78, h * 0.52 + 4.2, -deep + 3.4), "paint", 0.0)
        for i in range(int(l * 0.52 / 2.4)):
            k.pane(l * 0.23 + 2.4 * i, h * 0.52 + 1.0, 2.1, 1.9, -deep + 3.45, rng, True, 0.35)
        k.railing([(0.8, h * 0.52, -deep + 4.6), (l - 0.8, h * 0.52, -deep + 4.6)], 2.4), k.box((0.6, h * 0.52 - 0.3, -deep), (l - 0.6, h * 0.52, -deep + 4.7), "metal")
        for i, a in enumerate((0.12, 0.5, 0.88)):
            k.box((l * a - 3.2, 0, -deep + 0.05), (l * a + 3.2, h * 0.46, -deep + 0.35), "orange" if i == 1 else "f mid")
            k.box((l * a - 3.6, 0, -deep + 0.05), (l * a - 3.2, h * 0.46, -deep + 0.6), "yellow"), k.box((l * a + 3.2, 0, -deep + 0.05), (l * a + 3.6, h * 0.46, -deep + 0.6), "yellow")
        # ---- places for ships
        for i in range(ships):
            a = l * (i + 0.5) / ships
            for s in (-1, 1):
                k.box((a + s * 10.5 - 0.2, 0.04, -deep * 0.86), (a + s * 10.5 + 0.2, 0.07, -3), "mark")
            k.box((a - 0.2, 0.04, -6.5), (a + 0.2, 0.07, -0.8), "yellow")
            for s in (-1, 1):
                k.box((a + s * 3 - 1.2, 0.04, -deep * 0.5 - 4), (a + s * 3 + 1.2, 1.9, -deep * 0.5 + 4), "f mid", 0.5)          # a cradle
        # ---- a crane on rails
        c = l * (1.5 / ships) + 8 if ships > 1 else l * 0.3
        for b in (-5.0, -deep + 6.5):
            k.box((0.7, h - 2.6, b - 0.4), (l - 0.7, h - 1.5, b + 0.4), "metal")
        for s in (-1.5, 1.5):
            k.box((c + s - 0.35, h - 3.9, -deep + 5.5), (c + s + 0.35, h - 2.6, -4.0), "yellow")
        k.box((c - 1.9, h - 4.6, -deep * 0.45 - 1.6), (c + 1.9, h - 3.6, -deep * 0.45 + 1.6), "f mid", 0.2)
        for s in (-1, 1):
            k.tube([(c + s, h - 4.6, -deep * 0.45), (c + s, 4.2, -deep * 0.45)], 0.07, "steel", 4)
        k.box((c - 1.6, 2.2, -deep * 0.45 - 1.6), (c + 1.6, 4.2, -deep * 0.45 + 1.6), "mark", 0.1)
        # ---- what lies about, and who works there
        for _ in range(int(l / 2.6)):
            a, b, s = rng.uniform(2, l - 4), -deep + rng.uniform(2.0, 7.0), rng.choice(("f blue", "f mid", "mark", "blanket", "yellow"))
            q, r = rng.choice(((1.2, 1.2), (2.4, 1.3), (2.4, 2.6))), rng.randint(1, 2)
            k.box((a, 0.05, b), (a + q[0], 0.05 + 1.3 * r, b + q[1]), s, 0.04)
        for _ in range(int(l / 3)):
            k.person((rng.uniform(2, l - 2), 0.05, -rng.uniform(1.5, deep - 8)), rng, rng.choice(("yellow", "f blue", "mark")))
    for i in range(ships):
        if not (number == 2 and i == 1):
            a = z + l / 2 - l * (i + 0.5) / ships
            craft("harrier", (x - deep * 0.5, y0 + 4.9, a), (1, 0, 0), mirror=mirror)
    lamp_at("area", (x - deep * 0.5, y0 + h - 0.9, z), (x - deep * 0.5, y0, z), 2.6 * l * deep * power, (1.0, 0.90, 0.76), deep * 0.8, l * 0.9, mirror=mirror)
    lamp_at("area", (x - deep + 5, y0 + h * 0.52 + 2, z), (x, y0 + 2, z), 0.35 * l * deep * power, (0.85, 0.93, 1.0), 3, l * 0.5, mirror=mirror)


def terrace(z0, z1, w, y0, y1, stuff="paint", nose=8.0, tail=4.0, lean=(3.0, 2.0, 1.5), crease=0.25):
    """A storey: from above an oblong whose corners ahead and behind are cut; its faces lean inwards: ahead, behind, at the sides. Returns its thing and its walls from below left, below right, above left: 0 the front, then along the right side to the stern."""
    def plan(a, b, v, y):
        return [(-v + nose, y, a), (v - nose, y, a), (v, y, a + nose * 1.25), (v, y, b - tail), (v - tail, y, b), (-v + tail, y, b), (-v, y, b - tail), (-v, y, a + nose * 1.25)]
    lo, hi = plan(z0, z1, w, y0), plan(z0 + lean[0], z1 - lean[1], w - lean[2], y1)
    m = Many()
    m.rings([lo, hi], stuff)
    walls = [wall_of(lo[(i + 1) % 8], lo[i], hi[(i + 1) % 8]) for i in range(8)]
    return solid(m, crease), walls


def edge_of(z0, z1, w, y, nose=8.0, tail=4.0, thick=1.0, stuff="paint"):
    """The slab a storey stands on, or its roof: thin, a little wider."""
    t, _ = terrace(z0, z1, w, y, y + thick, stuff, nose, tail, (0.15, 0.15, 0.15), 0.12)
    return t


def wash(h, zs, k, y=None, out=5.0, watts=1500, colour=(1.0, 0.78, 0.52), s=2.0, mirror=True):
    """Lamps below the edge of the armour that wash down over the decks of hull h."""
    for z in zs:
        p = h.at(z, s)
        q = V((p.x + out, (y(z) if callable(y) else y) if y is not None else p.y, z))
        k.box((q.x - 0.35, q.y - 0.05, q.z - 0.9), (q.x + 0.35, q.y + 0.35, q.z + 0.9), "warm")
        lamp_at("spot", q + V((0, -0.3, 0)), q + V((-out * 1.1, -12, 0)), watts, colour, 0.5, angle=125, mirror=mirror)


def name_on(h, z, s, high, off, text="MERIDIAN", stuff="orange"):
    """Her name on a part of hull h that stands upright, on both sides."""
    made = []
    for side in (1, -1):
        p, on = h.at(z, s, off), (h.at(z + 20, s) - h.at(z - 20, s)).normalized()
        made.append(words(text, high, (side * p.x, p.y - high / 2, p.z), (-on.x, -side * on.y, -side * on.z), (0, 1, 0), stuff))
    return made


class Yard(list):
    """The ship while it is built: its things, `r` for what both sides have, `mid` for what stands in the middle."""

    def __init__(self):
        super().__init__()
        self.r, self.mid = Kit(), Kit()

    def plate(self, h, z0, z1, s0, s1, thick, stuff="paint", holes=(), off=0.0, both=True, **how):
        t, = h.slab(z0, z1, s0, s1, off, thick, stuff, both=False, whole=not both, **how)
        if holes:
            cut(t, list(holes))
        self.append(t)
        if both:
            self.append(mirrored(t))

    def well(self, f, w=15.0, l=19.0, deep=4.4, n=3):
        """A compartment in the armour with a battery in it, where f is its deck; returns what it is cut with."""
        t = moved(box((0, 3 - deep / 2 - 0.5, 0), (w, 7 + deep, l), "bay"), f)
        r = self.r
        with r.at(f):
            for a, b in (((-w / 2 - 0.7, -0.4, -l / 2 - 0.7), (-w / 2, 0.45, l / 2 + 0.7)), ((w / 2, -0.4, -l / 2 - 0.7), (w / 2 + 0.7, 0.45, l / 2 + 0.7)), ((-w / 2, -0.4, -l / 2 - 0.7), (w / 2, 0.45, -l / 2)), ((-w / 2, -0.4, l / 2), (w / 2, 0.45, l / 2 + 0.7))):
                r.box(a, b, "metal")
        with r.at(f @ moved_to(0, -deep, 3.2)):
            r.turret(n)
            for s in (-1, 1):
                r.box((s * (w / 2 - 1) - 0.5, -0.3, -11), (s * (w / 2 - 1) + 0.5, 1.4, 5), "duct", 0.1), r.box((s * (w / 2 - 0.9) - 0.15, 2.2, -2.3), (s * (w / 2 - 0.9) + 0.15, 2.5, -1.7), "warm")
        return t

    def gap(self, h, z, s0, s1, slant, wide, below):
        """Between two slabs: ribs over the gap and pipes that run down in it, on the dark hull h."""
        frac, r = (lambda s: (s - s0) / (s1 - s0)), self.r
        line = lambda dz, off, a, b: [h.at(z + dz + slant * frac(s), s, off) for s in np.linspace(a, b, 5)]
        for dz, off, q, stuff in ((-wide * 0.30, 1.0, 0.7, "duct"), (-wide * 0.05, 0.9, 0.5, "copper"), (wide * 0.13, 0.9, 0.5, "steel"), (wide * 0.34, 1.0, 0.6, "duct")):
            r.tube(line(dz, off, s0 + 0.03, s1 - 0.02), q, stuff, 8)
        for s in np.linspace(s0 + 0.08, s1 - 0.06, 8):
            with r.at(deck(h, z + slant * frac(s), s)):
                r.box((-0.7, -0.5, -wide * 0.8), (0.7, below * 0.55, wide * 0.8), "metal", 0.15), r.box((-0.25, below * 0.56, -0.25), (0.25, below * 0.62, 0.25), "light")

    def lamps_over(self, h, zs, s, drop=5.5, watts=2200):
        """Lamps on arms that reach over an edge of the armour and shine down on it."""
        r = self.r
        for z in zs:
            p = h.at(z, s, 0)
            r.tube([p + V((-2.5, 0.2, 0)), p + V((-1, 2.2, 0)), p + V((3.2, 2.0, 0))], 0.14, "steel", 5), r.box((p.x + 2.8, p.y + 1.6, z - 1.0), (p.x + 3.6, p.y + 2.1, z + 1.0), "metal"), r.box((p.x + 2.9, p.y + 1.5, z - 0.9), (p.x + 3.5, p.y + 1.6, z + 0.9), "light")
            lamp_at("spot", p + V((3.2, 1.4, 0)), p + V((0, -drop, 0)), watts, (1.0, 0.90, 0.75), 0.4, angle=125)


def under(h, z0, z1, t=1.4, stuff="metal"):
    """What closes a roof of armour from below: a flat ceiling at the height of its edge."""
    rows = []
    for z in [z0 + 1.2] + [z for z in h.z if z0 + 2 < z < z1 - 2] + [z1 - 1.2]:
        p = h.line(z)
        rows.append((z, [(0, p[0].y - t), (p[1].x, p[1].y - t), (p[2].x - t, p[2].y - 0.8 * t), (p[3].x - t, p[3].y + 0.5), (0, p[3].y + 0.5)]))
    return Hull(rows).body(stuff, (stuff, stuff))


def seen_from(around, up, away, at=(0, 0, 0)):
    a, e = math.radians(around), math.radians(up)
    return (tuple(V(at) + away * V((math.sin(a) * math.cos(e), math.sin(e), -math.cos(a) * math.cos(e)))), tuple(at))


def rail_around(k, z0, z1, w, y, nose=8.0, tail=4.0, inset=0.5):
    a, b, v = z0 + inset, z1 - inset, w - inset
    for s in (1, -1):
        k.railing([(0, y, a), (s * (v - nose), y, a), (s * v, y, a + nose * 1.25), (s * v, y, b - tail), (s * (v - tail), y, b), (0, y, b)])


def finish(name, ship, kits, title, idea, shots, sky_seed=3):
    """Draws the picture that SHOT names. shots: {shot: dict of what `draw` takes, and ships=[(name, at, towards, roll)]}."""
    how = dict(shots[SHOT if SHOT in shots else "ahead"])
    if os.environ.get("AT"):                                                                   # AT="-40,12": looked at from elsewhere, AT="x,y,z;x,y,z": from a place
        q = [tuple(float(x) for x in p.split(",")) for p in os.environ["AT"].split(";")]
        how.pop("eye", None), how.update(dict(view=q[0], ships=how.get("ships", ())) if len(q) == 1 else dict(eye=q)), how.update(notes=())
    for c in how.pop("ships", ()):
        craft(*c)
    others = FLYING + LIGHTS
    game_sky(0.9, seed=sky_seed)
    path = f"{HERE}{name}_{SHOT}" + ("_draft" if DRAFT else "")
    run = subprocess.run

    def lettered(words_, **more):
        f = str(words_[-1]) + ".json"
        q = json.load(open(f))
        q["size"] = [round(x) for x in q["size"]]
        json.dump(q, open(f, "w"))
        return run(words_, **more)
    subprocess.run = lettered
    def neutral(*_):                                                                          # what is in shadow is dark, not blue
        for w in bpy.data.worlds:
            for q in (w.node_tree.nodes if w.use_nodes else ()):
                if q.type == "BACKGROUND": q.inputs[0].default_value = (0.42, 0.46, 0.52, 1)
    bpy.app.handlers.render_pre.append(neutral)
    print("faces", sum(len(t.data.polygons) for t in ship if t.type == "MESH"), "lights", len(LIGHTS))
    draw(path, Fleet(ship, others), title=title, length=700, plates=6, samples=int(os.environ.get("SAMPLES", "72")), paints=WATCH, **{"idea": idea, "fill": (0.60, 0.66, 0.78), "notes": (), "side": SHOT == "ahead", **how})
