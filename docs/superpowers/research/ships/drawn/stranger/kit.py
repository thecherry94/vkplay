"""What the three Strangers share: many flat plates as one body, black that can be read, the storm behind, and a camera."""
import json
import math
import os
import random
import subprocess
import sys

sys.path[:0] = ["out/draw/stranger2", "tools/draw", "tools/space"]
import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector
import shapes
import ship_drawing
from ship_drawing import box_mean, pixels, shown, wait_for_a_place

OWN = ["shell", "shellb", "plain", "plainb", "bone", "core", "inner", "void", "trim"] + [f"r{i}" for i in range(10)] + [f"t{i}" for i in range(24)] + ["hot", "core_hot"]
for q in OWN:
    if q not in shapes.NUMBER:
        shapes.NUMBER[q] = len(shapes.SUBSTANCES)
        shapes.SUBSTANCES.append(q)
V = Vector
W, H = 1920, 1080
DRAFT = bool(os.environ.get("VKPLAY_DRAFT"))


# ---------------------------------------------------------------- bodies

def normal_of(p):
    """Newell: of any flat outline."""
    n = V((0, 0, 0))
    for a, b in zip(p, p[1:] + p[:1]):
        n += V(((a.y - b.y) * (a.z + b.z), (a.z - b.z) * (a.x + b.x), (a.x - b.x) * (a.y + b.y)))
    return n.normalized()


def inset(p, n, d):
    """Every edge of a flat outline moved inwards by d (a number, or one for each edge)."""
    k = len(p)
    d = d if isinstance(d, (list, tuple)) else [d] * k
    out = []
    for i in range(k):
        e0, e1 = (p[i] - p[i - 1]).normalized(), (p[(i + 1) % k] - p[i]).normalized()
        m0, m1 = n.cross(e0), n.cross(e1)
        c = m0.dot(m1)
        det = 1 - c * c
        if det < 1e-4:
            out.append(p[i] + m1 * d[i])
        else:
            a, b = d[i - 1], d[i]
            x, y = (a - b * c) / det, (b - a * c) / det
            out.append(p[i] + m0 * x + m1 * y)
    return out


class Bulk:
    """Many parts as one mesh."""

    def __init__(self):
        self.v, self.f, self.s = [], [], []

    def add(self, pts, faces, stuff):
        n = len(self.v)
        self.v += [tuple(p) for p in pts]
        self.f += [tuple(n + i for i in f) for f in faces]
        self.s += [stuff] * len(faces) if isinstance(stuff, str) else list(stuff)
        return self

    def face(self, pts, stuff):
        return self.add(pts, [tuple(range(len(pts)))], stuff)

    def rings(self, rings, stuff, caps=(True, True), capstuff=None):
        """Between outlines with as many points; the outlines counter-clockwise seen from behind the first (so that the sides look outwards)."""
        n = len(rings[0])
        pts = [p for r in rings for p in r]
        fs, ss = [], []
        for k in range(len(rings) - 1):
            for i in range(n):
                fs.append((k * n + i, k * n + (i + 1) % n, (k + 1) * n + (i + 1) % n, (k + 1) * n + i))
                ss.append(stuff)
        if caps[0]:
            fs.append(tuple(range(n))[::-1]), ss.append(capstuff or stuff)
        if caps[1]:
            fs.append(tuple((len(rings) - 1) * n + i for i in range(n))), ss.append(capstuff or stuff)
        return self.add(pts, fs, ss)

    def slab(self, p, thick, stuff="shell", c=0.8, out=None, side=None, back=True):
        """A plate: its outline p lies in its outer face, `thick` goes inwards; the outer edge is broken by c. out: about where outside is."""
        p = [V(q) for q in p]
        n = normal_of(p)
        if out is not None and n.dot(V(out)) < 0:
            p, n = p[::-1], -n
        k = len(p)
        low, mid = [q - n * thick for q in p], [q - n * min(c, thick * 0.5) for q in p]
        top = inset(p, n, c)
        side = side or stuff
        fs = [(k + i, k + (i + 1) % k, 2 * k + (i + 1) % k, 2 * k + i) for i in range(k)]
        sides = [(i, (i + 1) % k, k + (i + 1) % k, k + i) for i in range(k)]
        return self.add(low + mid + top, fs + sides + [tuple(range(2 * k, 3 * k))] + ([tuple(range(k))[::-1]] if back else []), [stuff] * k + [side] * k + [stuff] + ([side] if back else []))

    def bar(self, a, b, up, w, h, stuff="bone", c=0.4, to=None):
        """A beam from a to b, w wide across, h high along `up`; to: (w, h) at its end."""
        a, b = V(a), V(b)
        stuff = {"shell": "plain", "shellb": "plainb"}.get(stuff, stuff)           # a beam has no plates
        d = (b - a).normalized()
        u = (V(up) - d * V(up).dot(d)).normalized()
        s = d.cross(u)
        def ring(at, w, h):
            x, y = w / 2, h / 2
            k = min(c, x * 0.5, y * 0.5)
            return [at + s * p + u * q for p, q in ((x - k, -y), (x, -y + k), (x, y - k), (x - k, y), (-x + k, y), (-x, y - k), (-x, -y + k), (-x + k, -y))]
        return self.rings([ring(a, w, h), ring(b, *(to or (w, h)))], stuff)

    def block(self, a, b, stuff="bone", c=0.4):
        """Between two corners, along the axes."""
        lo, hi = [min(p, q) for p, q in zip(a, b)], [max(p, q) for p, q in zip(a, b)]
        m = [(p + q) / 2 for p, q in zip(lo, hi)]
        return self.bar((m[0], m[1], lo[2]), (m[0], m[1], hi[2]), (0, 1, 0), hi[0] - lo[0], hi[1] - lo[1], stuff, c)

    def merge(self, other, matrix=None):
        n = len(self.v)
        pts = other.v if matrix is None else [tuple(matrix @ V(p)) for p in other.v]
        turn = matrix is not None and matrix.determinant() < 0
        self.v += pts
        self.f += [tuple(n + i for i in (f[::-1] if turn else f)) for f in other.f]
        self.s += other.s
        return self

    def thing(self, outward=False):
        t = shapes.body(self.v, self.f, self.s, outward=outward)
        return t


def lerp(a, b, t):
    return a + (b - a) * t


class Quad:
    """A flat or hardly bent field with four corners: a, b along u (across), a, d along v (along the ship). Plates are laid on it in its own shares."""

    def __init__(self, a, b, c, d, out=None):
        self.p = [V(q) for q in (a, b, c, d)]
        n = (self.p[1] - self.p[0]).cross(self.p[3] - self.p[0]) + (self.p[2] - self.p[1]).cross(self.p[2] - self.p[3])
        self.n = n.normalized()
        if out is not None and self.n.dot(V(out)) < 0:
            self.n = -self.n
        self.w = ((self.p[1] - self.p[0]).length + (self.p[2] - self.p[3]).length) / 2
        self.l = ((self.p[3] - self.p[0]).length + (self.p[2] - self.p[1]).length) / 2

    def at(self, u, v, off=0.0):
        a, b, c, d = self.p
        return a.lerp(b, u).lerp(d.lerp(c, u), v) + self.n * off

    def plate(self, m, uv, off, thick, stuff="shell", c=0.6, side=None):
        """uv: its corners in shares; off: how high its outer face lies above the field."""
        m.slab([self.at(u, v, off) for u, v in uv], thick, stuff, c, self.n, side)

    def rows(self, m, bands, rng, off=1.0, thick=2.0, gap=0.7, long_=(30, 90), slant=0.5, stuff="shell", other="shellb", step=0.8, c=0.5, miss=0.0, share=0.25):
        """Armour in bands along v, of the widths `bands` (shares, any sum), each band cut into plates of these lengths by slanted joints."""
        total = sum(bands)
        u = 0.0
        g = gap / max(self.w, 1)
        for i, b in enumerate(bands):
            u1 = u + b / total
            v = -rng.random() * long_[0] / self.l
            sl = slant * (u1 - u) * self.w / self.l
            first = True
            while v < 1.0:
                l = rng.uniform(*long_) / self.l
                v1 = v + l
                if v1 > 1 - 0.35 * long_[0] / self.l:
                    v1 = 1.0 + sl
                a0, a1, b0, b1 = max(v, 0), max(v + sl, 0), min(v1, 1.0), min(v1 + sl, 1.0)
                h = gap / self.l
                if b0 - a0 > 2.5 * h and b1 - a1 > 2.5 * h and rng.random() >= miss:
                    o = off + step * rng.choice((0, 0, 1, 2)) * 0.5
                    self.plate(m, [(u + g / 2, a0 + (h if a0 > 0 else 0)), (u1 - g / 2, a1 + (h if a1 > 0 else 0)), (u1 - g / 2, b1), (u + g / 2, b0)], o, thick, other if rng.random() < share else stuff, c)
                v = v1
                first = False
            u = u1


# ---------------------------------------------------------------- what it is made of

LIGHT = {}


FINE = [False]                                                                   # close by: its seams and combs too


def sheet_image():
    """Plates of an order that is not ours: lanes along the ship of four widths, cut at one slant only. Red: tone; green: height; blue: roughness."""
    first = os.path.abspath("out/draw/stranger2/order.png")
    path = first if FINE[0] else first.replace(".png", "_far.png")
    if not os.path.exists(path):
        subprocess.run(["python3", "out/draw/stranger2/order.py", first], check=True)
    im = bpy.data.images.load(path, check_existing=True)
    im.colorspace_settings.name = "Non-Color"
    return im


def black(name, colour, metal, rough, sheet=0.0, tone=0.5, varied=0.10, bump=0.05, scale=120.0):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.use_nodes = True
    n, l = m.node_tree.nodes, m.node_tree.links
    n.clear()
    out, p = n.new("ShaderNodeOutputMaterial"), n.new("ShaderNodeBsdfPrincipled")
    p.inputs["Metallic"].default_value, p.inputs["Roughness"].default_value, p.inputs["Base Color"].default_value = metal, rough, (*colour, 1)
    l.new(p.outputs[0], out.inputs[0])
    if not sheet:
        return m
    at = n.new("ShaderNodeNewGeometry").outputs["Position"]
    def math_(how, a, b):
        q = n.new("ShaderNodeMath")
        q.operation = how
        for i, x in enumerate((a, b)):
            if isinstance(x, (int, float)):
                q.inputs[i].default_value = x
            else:
                l.new(x, q.inputs[i])
        return q.outputs[0]
    def read(size, shift):
        where, pic, parts = n.new("ShaderNodeMapping"), n.new("ShaderNodeTexImage"), n.new("ShaderNodeSeparateColor")
        pic.image, pic.projection, pic.projection_blend = sheet_image(), "BOX", 0.0
        where.inputs["Scale"].default_value, where.inputs["Location"].default_value = (1 / size,) * 3, shift
        l.new(at, where.inputs[0]), l.new(where.outputs[0], pic.inputs[0]), l.new(pic.outputs[0], parts.inputs[0])
        return parts.outputs
    big = read(scale, (0.5, 0.13, 0.31))
    cloud, where = n.new("ShaderNodeTexNoise"), n.new("ShaderNodeMapping")
    where.inputs["Scale"].default_value = (0.03, 0.03, 0.009)
    cloud.inputs["Scale"].default_value, cloud.inputs["Detail"].default_value = 1.0, 3
    l.new(at, where.inputs[0]), l.new(where.outputs[0], cloud.inputs["Vector"])
    shade = n.new("ShaderNodeVectorMath")
    shade.operation, shade.inputs[0].default_value = "SCALE", colour
    l.new(math_("ADD", 1 - tone, math_("MULTIPLY", big[0], 2 * tone)), shade.inputs["Scale"]), l.new(shade.outputs[0], p.inputs["Base Color"])
    l.new(math_("ADD", rough - 1.1 * varied, math_("ADD", math_("MULTIPLY", big[2], varied * 1.6), math_("MULTIPLY", cloud.outputs[0], varied * 0.7))), p.inputs["Roughness"])
    if FINE[0]:
        b = n.new("ShaderNodeBump")
        b.inputs["Strength"].default_value, b.inputs["Distance"].default_value = 1.0, bump * 3
        l.new(big[1], b.inputs["Height"]), l.new(b.outputs[0], p.inputs["Normal"])
    return m


def shining(name, colour, strength):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.use_nodes = True
    n, l = m.node_tree.nodes, m.node_tree.links
    n.clear()
    out, e = n.new("ShaderNodeOutputMaterial"), n.new("ShaderNodeEmission")
    e.inputs["Color"].default_value, e.inputs["Strength"].default_value = (*colour, 1), strength
    l.new(e.outputs[0], out.inputs[0])


RED = (1.0, 0.020, 0.008)


def stuffs(load=1.0, bare=False, scale=120.0, steps=None):
    """Three blacks: armour with a sheen, bones that are dull, and the polished inside that carries the light. r0 (faint) to r9 (burning): the light."""
    s = 0.0 if bare else 1.0
    black("shell", (0.038, 0.038, 0.041), 0.92, 0.41, s, 0.30 if FINE[0] else 0.14, 0.055 if FINE[0] else 0.04, 0.025, scale)
    black("shellb", (0.020, 0.020, 0.022), 0.92, 0.48, s, 0.30 if FINE[0] else 0.14, 0.055 if FINE[0] else 0.04, 0.025, scale)
    black("plain", (0.036, 0.036, 0.039), 0.92, 0.38), black("plainb", (0.019, 0.019, 0.021), 0.92, 0.46)
    black("bone", (0.014, 0.014, 0.015), 0.6, 0.50)
    black("core", (0.075, 0.070, 0.072), 1.0, 0.24)
    black("inner", (0.050, 0.047, 0.047), 0.25, 0.42)                            # what stands around the fire: it takes its colour
    black("trim", (0.095, 0.093, 0.098), 1.0, 0.27)
    black("void", (0.002, 0.002, 0.002), 0, 1.0)
    for i in range(10):
        shining(f"r{i}", RED, (steps or [0.012, 0.022, 0.04, 0.075, 0.14, 0.26, 0.5, 1.0, 2.2, 5.0])[i] * load)
    for i in range(24):                                                          # one thread, from hardly there to burning
        shining(f"t{i}", (1.0, 0.020 + 0.012 * i / 23, 0.008 + 0.006 * i / 23), 0.16 * 60 ** (i / 23) * load)
    shining("hot", (1.0, 0.028, 0.012), 9 * load), shining("core_hot", (1.0, 0.045, 0.022), 22 * load)


# ---------------------------------------------------------------- the storm behind it, and the picture

def storm(seed=3, centre=(0.58, 0.42), size=(0.52, 0.60), strong=1.0, teal=1.0, warm=(0.30, 0.092, 0.058), pale=(0.52, 0.27, 0.19)):
    """Clouds with edges, lit from within, dark at the borders of the picture: a black thing before them has an outline."""
    y, x = np.mgrid[0:H, 0:W]
    u, v = x / H, y / H
    def soft(a, b, n, s):
        g = np.random.default_rng(s).random((n * 3 + 9, n * 3 + 9))
        a, b = (a % 1.9) * n, (b % 1.9) * n
        i, j = a.astype(int), b.astype(int)
        p, q = a - i, b - j
        w = lambda t: ((1 - t) ** 2 / 2, 0.5 + t - t * t, t * t / 2)
        return sum(u_ * v_ * g[i + m, j + n_] for m, u_ in enumerate(w(p)) for n_, v_ in enumerate(w(q)))
    def cloud(a, b, s, n0=2, many=6):
        return sum(soft(a, b, n0 * 2 ** k + k, s + 7 * k) * 0.5 ** k for k in range(many)) / sum(0.5 ** k for k in range(many))
    wx, wy = cloud(v + 0.05, u + 0.05, seed, 2, 4) - 0.5, cloud(v + 0.05, u + 0.05, seed + 90, 2, 4) - 0.5
    d = cloud(v + 0.05 + 0.55 * wx, u + 0.05 + 0.55 * wy, seed + 30)
    e = cloud(v + 0.05 + 0.8 * wy, u + 0.05 - 0.6 * wx, seed + 60)
    far = np.exp(-(((u / (W / H) - centre[0]) / size[0]) ** 2 + ((v - centre[1]) / size[1]) ** 2) * 1.6)
    thick = np.clip((d - 0.40) * 4.2, 0, 1)
    inner = np.clip((e - 0.47) * 5.0, 0, 1) ** 1.5 * np.clip((d - 0.44) * 4, 0, 1)
    edge = np.exp(-(((u / (W / H) - centre[0]) / (size[0] * 0.55)) ** 2 + ((v - centre[1]) / (size[1] * 0.55)) ** 2) * 1.6)
    a = np.full((H, W, 3), 0.008)
    a += strong * (thick * far * 0.62)[..., None] * np.array(warm) + strong * (inner * edge * 0.42)[..., None] * np.array(pale)
    t = np.clip((cloud(v + 0.3, u + 0.6, seed + 150) - 0.46) * 3, 0, 1) * np.exp(-(((u / (W / H) - 0.10) / 0.35) ** 2 + ((v - 0.45) / 0.6) ** 2))
    a += teal * t[..., None] * np.array((0.012, 0.050, 0.062))
    rng = np.random.default_rng(seed)
    for _ in range(620):
        i, j, s = rng.integers(2, H - 3), rng.integers(2, W - 3), rng.random() ** 9
        q = (0.07 + 0.7 * s) * (1 - 0.85 * thick[i, j] * far[i, j])
        a[i, j] += q
        if s > 0.35:
            a[i, j + 1] += 0.4 * q
            a[i + 1, j] += 0.4 * q
    return np.clip(a + (rng.random(a.shape) - 0.5) / 255, 0, 1)


def way(around, up):
    """0 is before its bow, negative at its left (that is where x is negative); up in degrees."""
    a, e = math.radians(around), math.radians(up)
    return V((math.sin(a) * math.cos(e), math.sin(e), -math.cos(a) * math.cos(e)))


class Stage:
    """Lights and camera around what stands in the scene."""

    def __init__(self):
        self.scene = bpy.context.scene
        for o in list(self.scene.objects):
            if o.type != "MESH" or (o.name == "Cube" and len(o.data.vertices) == 8):
                bpy.data.objects.remove(o)
        self.world = bpy.data.worlds.new("storm")
        self.scene.world, self.world.use_nodes = self.world, True
        self.lit = []
        self.cam = bpy.data.objects.new("camera", bpy.data.cameras.new("camera"))
        self.scene.collection.objects.link(self.cam)
        self.scene.camera = self.cam
        r = self.scene.render
        r.engine, r.threads_mode, r.threads = "CYCLES", "FIXED", 3
        c = self.scene.cycles
        c.device, c.use_denoising, c.max_bounces, c.diffuse_bounces, c.glossy_bounces = "CPU", True, 6, 3, 5
        c.sample_clamp_indirect, c.sample_clamp_direct = 6, 0
        c.use_light_tree = True
        r.film_transparent = True
        r.image_settings.file_format, r.image_settings.color_mode, r.image_settings.color_depth = "OPEN_EXR", "RGBA", "16"

    def glow(self, lobes, base):
        """The light of the sky: lobes [(direction, colour, strength, how narrow)] over a base colour."""
        n, l = self.world.node_tree.nodes, self.world.node_tree.links
        n.clear()
        out, back, at = n.new("ShaderNodeOutputWorld"), n.new("ShaderNodeBackground"), n.new("ShaderNodeTexCoord")
        total = None
        for d, colour, strength, narrow in [(V((0, 1, 0)), base, 1.0, 0)] + list(lobes):
            dot, half, power, by = n.new("ShaderNodeVectorMath"), n.new("ShaderNodeMath"), n.new("ShaderNodeMath"), n.new("ShaderNodeVectorMath")
            dot.operation = "DOT_PRODUCT"
            dot.inputs[1].default_value = d.normalized()
            l.new(at.outputs["Generated"], dot.inputs[0])
            half.operation, half.inputs[1].default_value, half.inputs[2].default_value = "MULTIPLY_ADD", 0.5, 0.5
            l.new(dot.outputs["Value"], half.inputs[0])
            power.operation, power.inputs[1].default_value = "POWER", narrow
            l.new(half.outputs[0], power.inputs[0])
            by.operation, by.inputs[0].default_value = "SCALE", tuple(strength * q for q in colour)
            l.new(power.outputs[0], by.inputs["Scale"])
            if total is None:
                total = by.outputs[0]
            else:
                s = n.new("ShaderNodeVectorMath")
                s.operation = "ADD"
                l.new(total, s.inputs[0]), l.new(by.outputs[0], s.inputs[1])
                total = s.outputs[0]
        l.new(total, back.inputs[0])
        back.inputs[1].default_value = 1.0
        l.new(back.outputs[0], out.inputs[0])

    def suns(self, *what):
        """(direction from where it shines, strength, colour, softness)"""
        for o in self.lit:
            bpy.data.objects.remove(o)
        self.lit = []
        for d, strong, colour, soft in what:
            q = bpy.data.lights.new("sun", "SUN")
            q.energy, q.color, q.angle = strong, colour, soft
            o = bpy.data.objects.new("sun", q)
            o.rotation_euler = d.to_track_quat("Z", "Y").to_euler()
            self.scene.collection.objects.link(o)
            self.lit.append(o)

    def shoot(self, name, eye, to, fov=30, size=(W, H), samples=96, ortho=None, shift=(0, 0), roll=0.0):
        r, cam = self.scene.render, self.cam
        r.resolution_x, r.resolution_y, r.resolution_percentage = *size, 100
        cam.data.type = "ORTHO" if ortho else "PERSP"
        if ortho:
            cam.data.ortho_scale = ortho
        cam.data.angle, cam.data.shift_x, cam.data.shift_y = math.radians(fov), -shift[0], -shift[1]
        cam.data.clip_start, cam.data.clip_end = 0.5, 20000
        z = (V(eye) - V(to)).normalized()
        above = V((0, 1, 0)) if abs(z.y) < 0.98 else V((-1, 0, 0))
        above = Matrix.Rotation(math.radians(roll), 3, z) @ above
        x = above.cross(z).normalized()
        cam.matrix_world = Matrix.Translation(V(eye)) @ Matrix((x, z.cross(x), z)).transposed().to_4x4()
        self.scene.cycles.samples = samples
        r.filepath = os.path.abspath(f"out/draw/stranger2/_{name}_{os.getpid()}.exr")
        bpy.ops.render.render(write_still=True)
        out = pixels(r.filepath)
        os.remove(r.filepath)
        return np.maximum(out[..., :3], 0), np.clip(out[..., 3:], 0, 1)


def developed(a, cover, back):
    """Light on film: what is very bright spills over, then the game's curve, before the storm."""
    hot = np.clip(a - 0.9, 0, 10)
    k = a.shape[1] / 1920
    spill = sum(box_mean(box_mean(hot, max(1, int(r * k))), max(1, int(r * k))) * f for r, f in ((4, 0.10), (20, 0.10), (70, 0.07), (160, 0.03)))
    if back.shape[:2] != a.shape[:2]:
        i, j = (np.linspace(0, back.shape[q] - 1, a.shape[q]).astype(int) for q in (0, 1))
        back = back[i][:, j]
    s = np.clip(4 * spill.max(axis=2, keepdims=True), 0, 1) * (1 - cover)
    screen = shown(spill)
    return np.clip(np.where(cover > 0, back * (1 - cover) + shown(a + spill * cover) * cover, back) + screen * (1 - cover) * (1 - back), 0, 1)


def small_views(st, reach, middle, draft):
    """From the side, above and ahead, in soft light in which a black shape can be read."""
    strip = []
    for (around, up), name in (((90, 0), "side"), ((0, 90), "above"), ((0, 0), "ahead")):
        d = way(around, up)
        side = way(around - 60, 40) if name != "above" else V((-0.6, 0.6, -0.5))
        st.glow([(d, (1.0, 0.98, 0.95), 0.65, 3)], (0.26, 0.26, 0.26))
        st.suns((side, 10.0, (1.0, 0.96, 0.9), 0.3))
        p, c = st.shoot(name, middle + d * 3.4 * reach, middle, size=(728, 364), samples=10 if draft else 32, ortho=2.5 * reach)
        strip.append((shown(p * 2.0), c))
    return strip


def written(path, a, title, idea, measures, strip=(), notes=()):
    """notes: ((x, y) in pixels, words)"""
    byte = lambda q: (255 * np.clip(q, 0, 1) + 0.5).astype(np.uint8)
    np.savez_compressed(path + ".npz", a=byte(a), **{f"s{i}": byte(p) for i, (p, c) in enumerate(strip)}, **{f"c{i}": byte(c[..., 0]) for i, (p, c) in enumerate(strip)}, where=np.array([w for w, _ in notes]).reshape(-1, 2))
    with open(path + ".json", "w") as f:
        json.dump({"title": title, "idea": idea, "length": 700, "size": [0, 0, 0], "size_of": "", "measures": measures, "notes": [w for _, w in notes]}, f)
    subprocess.run(["python3", "tools/draw/lettering.py", path], check=True)


def extent(things):
    low, high = np.full(3, 1e9), np.full(3, -1e9)
    for t in things:
        v = np.empty(3 * len(t.data.vertices))
        t.data.vertices.foreach_get("co", v)
        v = v.reshape(-1, 3) @ np.array(t.matrix_world.to_3x3()).T + np.array(t.matrix_world.translation)
        low, high = np.minimum(low, v.min(axis=0)), np.maximum(high, v.max(axis=0))
    return low, high


def save_raw(path, a):
    """A picture without words, for looking."""
    byte = (255 * np.clip(a, 0, 1) + 0.5).astype(np.uint8)
    np.save(path, byte)
