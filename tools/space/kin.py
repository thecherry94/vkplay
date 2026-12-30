"""Ships that are kin of others: the same hulls with other paint or other parts on them, and one that is new and tiny.

    python3 tools/space/kin.py assets/models/space [--check]

Reads fighter, skua and marabou, and writes kin.gltf, kin.bin and kin/*.png: `sparrow`, the worn fighter that everybody begins with; `lancer`, a Skua with a lamp in its bow and two more boosters; `bulwark`, a Marabou
behind a plate (what has been added to them are meshes of their own, `lancer_more` and `bulwark_more`, since all ships of a run have five materials); `gnat`, six metres. Afterwards: tools/space/hulls.py assets only=lancer only=gnat only=bulwark. Needs numpy and PIL. The same input gives the same files.
"""
import json
import math
import os
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT = sys.argv[1]
CHECK = "--check" in sys.argv
rng = np.random.default_rng(31)


def picture(path):
    return np.asarray(Image.open(os.path.join(ROOT, path)).convert("RGB"), np.float32) / 255


# ---------------------------------------------------------------- paint

def charts(base):
    """Numbers of the pieces of an atlas: what hangs together and is not its grey ground. Rows of runs, joined where they touch."""
    solid = np.abs(base - base[0, 0]).max(axis=2) > 0.004 if np.allclose(base[0, 0], base[0, 0].mean(), atol=0.01) else np.ones(base.shape[:2], bool)
    small = solid[::4, ::4]
    label = np.zeros(small.shape, np.int32)
    parent = [0]

    def root(i):
        while parent[i] != i:
            parent[i] = parent[parent[i]]
            i = parent[i]
        return i
    for y in range(small.shape[0]):
        row = small[y]
        edges = np.flatnonzero(np.diff(np.concatenate([[0], row.astype(np.int8), [0]])))
        for a, b in zip(edges[::2], edges[1::2]):
            above = np.unique(label[y - 1, a:b]) if y else np.array([0])
            above = [root(i) for i in above if i]
            if not above:
                parent.append(len(parent))
                above = [len(parent) - 1]
            keep = min(above)
            for i in above:
                parent[i] = keep
            label[y, a:b] = keep
    flat = np.array([root(i) for i in range(len(parent))])
    return np.repeat(np.repeat(flat[label], 4, 0), 4, 1)


def soft_noise(size, cells, seed):
    """Between 0 and 1, `cells` hills on each side."""
    r = np.random.default_rng(seed)
    grid = r.random((cells, cells)).astype(np.float32)
    return np.asarray(Image.fromarray(grid).resize((size, size), Image.BICUBIC), np.float32).clip(0, 1)


def worn():
    """The fighter's paint after twenty years and three owners: blue gone grey, white gone yellow, names and numbers painted over, one plate here and there from another ship."""
    base, orm = picture("fighter/hull_base.png"), picture("fighter/hull_orm.png")
    size = base.shape[0]
    light, r, g, b = base.mean(axis=2, keepdims=True), base[..., :1], base[..., 1:2], base[..., 2:]
    blue, orange = np.clip((b - r) * 5, 0, 1), np.clip((r - b) * 2.6 - 0.25, 0, 1)
    out = base.copy()
    out = out * (1 - blue) + blue * (light * np.array([0.86, 0.92, 0.80], np.float32) * 0.95 + 0.02)         # what was blue is a tired grey green
    out = out * (1 - 0.72 * orange) + 0.72 * orange * light * np.array([1.05, 0.72, 0.42], np.float32)      # and orange a dull ochre
    pale = np.clip((light - 0.45) * 3, 0, 1) * (1 - blue)
    out = out * (1 - pale) + pale * out * np.array([0.93, 0.87, 0.74], np.float32)
    number = charts(base)
    names = {}
    r2 = np.random.default_rng(5)
    many = np.bincount(number.ravel())
    for i in np.flatnonzero(many > 900):
        if i == 0:
            continue
        names[i] = r2.random()
    primer, olive, other = np.array([0.33, 0.135, 0.085], np.float32), np.array([0.24, 0.245, 0.15], np.float32), np.array([0.50, 0.40, 0.17], np.float32)
    share = np.zeros(number.max() + 1, np.float32)
    colour = np.zeros((number.max() + 1, 3), np.float32)
    for i, x in names.items():
        if x < 0.055:
            share[i], colour[i] = 0.92, primer
        elif x < 0.085:
            share[i], colour[i] = 0.90, olive
        elif x < 0.100:
            share[i], colour[i] = 0.88, other
    # The large pieces with letters on them: rolled over by hand, so that one still sees that there was something.
    for x, y in ((165, 370), (275, 370), (633, 420), (890, 370), (975, 370), (1220, 1560), (870, 1250), (950, 1240)):
        i = number[min(y, size - 1), min(x, size - 1)]
        if i:
            share[i], colour[i] = 0.90, np.array([0.40, 0.40, 0.36], np.float32)
    s, c = share[number][..., None], colour[number]
    shade = 0.55 + 0.75 * np.clip(light / 0.62, 0, 1.3)
    out = out * (1 - s) + s * c * shade
    # Dust and soot in clouds, and scars down to the metal.
    cloud = (0.5 * soft_noise(size, 24, 1) + 0.3 * soft_noise(size, 70, 2) + 0.2 * soft_noise(size, 190, 3))[..., None]
    out *= 0.62 + 0.55 * cloud
    scars = np.clip((soft_noise(size, 260, 4) * soft_noise(size, 40, 6) - 0.52) * 14, 0, 1)[..., None] * (number > 0)[..., None]
    out = out * (1 - 0.8 * scars) + 0.8 * scars * np.array([0.42, 0.40, 0.37], np.float32)
    orm = orm.copy()
    orm[..., 1:2] = np.clip(orm[..., 1:2] * 1.12 + 0.10 - 0.22 * scars + 0.10 * s, 0.2, 1)
    orm[..., 2:] = np.clip(orm[..., 2:] * (1 - 0.7 * s) + 0.7 * scars, 0, 1)
    ground = number == 0
    out[ground], orm[ground] = base[ground], orm[ground]
    return out, orm


def striped(ship, tint, dark):
    """A raider's hull in another gang's colours."""
    base = picture(f"{ship}/hull_base.png")
    light = base.mean(axis=2, keepdims=True)
    loud = np.clip((base.max(axis=2, keepdims=True) - base.min(axis=2, keepdims=True)) * 4 - 0.35, 0, 1)
    return (base * (1 - loud) * dark + loud * (light * 1.9) * np.array(tint, np.float32)).clip(0, 1)


WIDE, HIGH = 22.4, 11.2                      # metres of the picture of a Bulwark's front


def shot_at():
    """The front of a Bulwark, as one picture: bare armour, a band of old red across it, seams, streaks of rust, and all that has hit it."""
    w, h = 2048, 1024
    tile = lambda name: np.tile(np.asarray(Image.fromarray(np.round(picture(f"hull/armour_{name}.png") * 255).astype(np.uint8)).resize((512, 512), Image.LANCZOS), np.float32) / 255, (2, 4, 1))
    base, orm, normal = tile("base"), tile("orm"), tile("normal")
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    mx, my = (x / w - 0.5) * WIDE, (0.5 - y / h) * HIGH
    noise = lambda cells, seed: np.concatenate([soft_noise(h, cells, seed), soft_noise(h, cells, seed + 1)], axis=1)
    dirt = 0.5 * noise(9, 61) + 0.3 * noise(34, 63) + 0.2 * noise(120, 65)
    light = base.mean(axis=2, keepdims=True)
    light = light / light.mean()
    out = light * np.array([0.150, 0.145, 0.138], np.float32) * (0.55 + 0.95 * dirt[..., None])
    metal, rough = np.full((h, w), 0.85, np.float32), np.clip(0.48 + 0.34 * dirt, 0, 1)
    # Paint: a red band on a slant and two teeth, put on with a roller and mostly gone where edges are.
    slant = np.abs(np.abs(mx) - 3.7 + 0.42 * my)
    left = np.clip((noise(150, 71) * 0.6 + noise(28, 73) * 0.7 - 0.44) * 9, 0, 1)
    paint = np.where(slant < 0.62, 1.0, 0.0) * left
    pale = np.where((slant > 0.80) & (slant < 0.98), 1.0, 0.0) * left
    for amount, colour in ((paint, (0.30, 0.030, 0.018)), (pale, (0.42, 0.39, 0.33))):
        out = out * (1 - amount[..., None]) + amount[..., None] * np.array(colour, np.float32) * (0.6 + 0.7 * dirt[..., None])
        metal, rough = metal * (1 - amount), rough * (1 - amount) + amount * 0.72
    # Rust runs down from where water has never been, but coolant has.
    r = np.random.default_rng(83)
    height = np.zeros((h, w), np.float32)
    for _ in range(70):
        cx, top, long_, wide = r.integers(0, w), r.integers(0, h - 80), r.integers(60, 330), r.uniform(2, 9)
        a, b = max(0, int(cx - 4 * wide)), min(w, int(cx + 4 * wide) + 1)
        yy, xx = np.mgrid[top:min(h, top + long_), a:b].astype(np.float32)
        s = (np.exp(-((xx - cx) / wide) ** 2) * (1 - (yy - top) / long_) * 0.65)[..., None]
        part = np.s_[top:min(h, top + long_), a:b]
        out[part] = out[part] * (1 - s) + s * np.array([0.13, 0.055, 0.022], np.float32)
        rough[part] = rough[part] * (1 - s[..., 0]) + s[..., 0] * 0.9
        metal[part] *= 1 - 0.8 * s[..., 0]
    # Hits: soot around, a rim of clean metal, a dent in the middle.
    for i in range(46):
        cx, cy, size = r.integers(0, w), r.integers(0, h), r.uniform(9, 26) if i > 7 else r.uniform(34, 62)
        reach = int(size * 4)
        a, b, c, d = max(0, cx - reach), min(w, cx + reach), max(0, cy - reach), min(h, cy + reach)
        yy, xx = np.mgrid[c:d, a:b].astype(np.float32)
        angle = np.arctan2(yy - cy, xx - cx)
        torn = sum(r.uniform(0.05, 0.16) * np.sin(k * angle + r.uniform(0, 6.3)) for k in (2, 3, 5, 8, 13))
        far = np.hypot((xx - cx) * r.uniform(0.7, 1.3), yy - cy) / size * (1 + torn) * (0.8 + 0.5 * dirt[c:d, a:b])
        rays = 1 + 0.35 * np.sin(17 * angle + 5 * torn) * np.sin(7 * angle + r.uniform(0, 6.3))
        soot, rim = np.exp(-(far / (1.9 * rays)) ** 2) * 0.9, np.exp(-((far - 0.42) / 0.11) ** 2) * np.clip(0.3 + 0.7 * np.sin(angle + r.uniform(0, 6.3)), 0, 1) * 0.8
        out[c:d, a:b] = out[c:d, a:b] * (1 - soot[..., None]) + soot[..., None] * 0.012
        out[c:d, a:b] = out[c:d, a:b] * (1 - rim[..., None]) + rim[..., None] * np.array([0.50, 0.47, 0.43], np.float32)
        metal[c:d, a:b] = np.maximum(metal[c:d, a:b] * (1 - soot), rim)
        rough[c:d, a:b] = rough[c:d, a:b] * (1 - rim) + rim * 0.33
        height[c:d, a:b] -= size * 0.32 * np.exp(-(far / 0.62) ** 2)
    # Scratches of all that did not get through.
    lines = Image.new("L", (w, h))
    pen = ImageDraw.Draw(lines)
    for _ in range(420):
        cx, cy, long_, way = r.integers(0, w), r.integers(0, h), r.uniform(8, 90) * r.uniform(0.3, 1), r.normal(0.5, 0.5)
        pen.line((cx, cy, cx + long_ * math.cos(way), cy + long_ * math.sin(way)), fill=int(r.integers(60, 255)), width=int(r.integers(1, 3)))
    scratch = np.asarray(lines.filter(ImageFilter.GaussianBlur(0.7)), np.float32) / 255
    out = out * (1 - 0.7 * scratch[..., None]) + 0.7 * scratch[..., None] * 0.36
    slope_y, slope_x = np.gradient(height)
    n = normal * 2 - 1
    n[..., 0] -= slope_x * 0.9
    n[..., 1] += slope_y * 0.9
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    srgb = np.where(out <= 0.0031308, out * 12.92, 1.055 * np.maximum(out, 1e-6) ** (1 / 2.4) - 0.055)
    return srgb.clip(0, 1), np.stack([orm[..., 0], rough.clip(0.2, 1), metal.clip(0, 1)], axis=2), n * 0.5 + 0.5


# ---------------------------------------------------------------- shapes

def plate(corners, thick, scale=0.10):
    """A flat piece with bevelled edges: `corners` go round it, seen from outside, which is where it is thick towards."""
    c = np.array(corners, float)
    n = np.cross(c[1] - c[0], c[2] - c[0])
    n /= np.linalg.norm(n)
    middle = c.mean(axis=0)
    bevel = min(0.35 * thick, 0.12)
    inner = middle + (c - middle) * (1 - bevel / np.linalg.norm(c - middle, axis=1, keepdims=True))
    rings = [(c - n * thick, None), (c - n * bevel, None), (inner, None)]
    faces = []
    k = len(c)
    for (low, _), (high, _) in zip(rings, rings[1:]):
        for i in range(k):
            j = (i + 1) % k
            faces.append([low[i], low[j], high[j], high[i]])
    faces.append(list(inner))
    faces.append(list((c - n * thick)[::-1]))
    return faces


def box(lo, hi):
    (a, b, c), (d, e, f) = lo, hi
    return [[(a, b, f), (d, b, f), (d, e, f), (a, e, f)], [(d, b, c), (a, b, c), (a, e, c), (d, e, c)], [(d, b, f), (d, b, c), (d, e, c), (d, e, f)], [(a, b, c), (a, b, f), (a, e, f), (a, e, c)],
            [(a, e, f), (d, e, f), (d, e, c), (a, e, c)], [(a, b, c), (d, b, c), (d, b, f), (a, b, f)]]


def tube(a, b, ra, rb, sides=14, caps=True):
    a, b = np.array(a, float), np.array(b, float)
    way = (b - a) / np.linalg.norm(b - a)
    side = np.cross(way, (0, 1, 0) if abs(way[1]) < 0.9 else (1, 0, 0))
    side /= np.linalg.norm(side)
    up = np.cross(side, way)
    ring = [math.cos(t) * side + math.sin(t) * up for t in np.linspace(0, 2 * math.pi, sides, endpoint=False)]
    low, high = [a + ra * r for r in ring], [b + rb * r for r in ring]
    faces = [[low[(i + 1) % sides], low[i], high[i], high[(i + 1) % sides]] for i in range(sides)]
    if caps:
        faces += [list(low), list(high[::-1])]
    return faces


def lofted(sections):
    """A hull through cross-sections (z, [(x, y) ...]) of as many corners each, closed at both ends. Corners go against the clock, seen from ahead (-z looks at one)."""
    rings = [[np.array([x, y, z], float) for x, y in pts] for z, pts in sections]
    k = len(rings[0])
    faces = [[a[i], a[(i + 1) % k], b[(i + 1) % k], b[i]] for a, b in zip(rings, rings[1:]) for i in range(k)]
    return faces + [rings[0][::-1], rings[-1]]


def outward(faces, middle):
    """Turns each face so that it looks away from there."""
    out = []
    for f in faces:
        f = np.array(f, float)
        n = np.cross(f[1] - f[0], f[2] - f[0])
        out.append(f if np.dot(n, f.mean(axis=0) - middle) >= 0 else f[::-1])
    return out


def mirrored(faces):
    return [np.array(f, float)[::-1] * (-1, 1, 1) for f in faces]


class Mesh:
    def __init__(self):
        self.of = {}

    def add(self, material, faces, scale=0.125, flat=False):
        """flat: the picture lies before the ship like a photograph of it (shot_at)."""
        p, n, t, uv, idx = self.of.setdefault(material, ([], [], [], [], []))
        for f in faces:
            f = np.array(f, float)
            normal = np.cross(f[1] - f[0], f[2] - f[0])
            if np.linalg.norm(normal) < 1e-9:
                normal = np.cross(f[2] - f[0], f[3 % len(f)] - f[0])
            if np.linalg.norm(normal) < 1e-9:
                continue
            normal /= np.linalg.norm(normal)
            along = np.cross((0, 1, 0) if abs(normal[1]) < 0.8 else (0, 0, 1), normal)
            along /= np.linalg.norm(along)
            across = np.cross(normal, along)
            first = len(p)
            for q in f:
                p.append(q), n.append(normal), t.append((*along, 1.0)), uv.append((0.5 - q[0] / WIDE, 0.5 - q[1] / HIGH) if flat else (float(np.dot(q, along)) * scale + 0.13, -float(np.dot(q, across)) * scale + 0.37))
            for i in range(1, len(f) - 1):
                idx.extend((first, first + i, first + i + 1))


def slabs(corners, across, up, out, r):
    """Smaller plates on a large one, each with bolts at its corners; now and then one is missing. Gives plates and bolts."""
    c = np.array(corners, float)
    at = lambda u, v: (1 - v) * ((1 - u) * c[0] + u * c[1]) + v * ((1 - u) * c[3] + u * c[2])
    n = np.cross(c[1] - c[0], c[2] - c[0])
    n /= np.linalg.norm(n)
    plates, bolts = [], []
    us, vs = np.linspace(0.035, 0.965, across + 1), np.linspace(0.05, 0.95, up + 1)
    for i in range(across):
        for j in range(up):
            if r.random() < 0.14:
                continue
            thick = out * r.choice((0.7, 1.0, 1.5))
            u0, u1, v0, v1 = us[i] + 0.008, us[i + 1] - 0.008, vs[j] + 0.012, vs[j + 1] - 0.012
            quad = [at(u0, v0) + n * thick, at(u1, v0) + n * thick, at(u1, v1) + n * thick, at(u0, v1) + n * thick]
            plates.append(plate(quad, thick + 0.02))
            for u, v in ((0.09, 0.11), (0.91, 0.11), (0.91, 0.89), (0.09, 0.89), (0.5, 0.11), (0.5, 0.89)):
                p = at(u0 + (u1 - u0) * u, v0 + (v1 - v0) * v) + n * thick
                bolts.append(tube(p - n * 0.01, p + n * 0.06, 0.085, 0.07, 6))
    return plates, bolts


def bulwark():
    """What stands before a Marabou: a plate in four pieces, like the bow of an icebreaker, on struts, with a slit through which the pilot sees and the guns shoot."""
    m = Mesh()
    for s in (1, -1):
        turn = (lambda f: f) if s == 1 else mirrored
        # From the middle outwards and back; above and below the slit.
        upper = [(0.25, 0.75, -20.6), (6.4, 0.95, -18.2), (5.6, 4.6, -16.4), (0.25, 5.3, -18.4)]
        lower = [(0.25, -5.2, -18.6), (5.8, -4.7, -16.6), (6.6, -0.85, -18.2), (0.25, -0.75, -20.6)]
        wing = [(6.9, -3.6, -17.4), (10.6, -2.4, -13.4), (10.6, 2.2, -13.4), (6.7, 3.6, -17.2)]
        for corners, thick in ((upper[::-1], 0.55), (lower[::-1], 0.55), (wing[::-1], 0.45)):            # seen from ahead
            faces = plate(corners, thick) if s == 1 else mirrored(plate(corners, thick))
            faces = outward(faces, np.mean([np.mean(f, axis=0) for f in faces], axis=0))
            m.add("plate", faces[:4] + faces[9:], 0.2)
            m.add("shot at", faces[4:9], flat=True)
            r = np.random.default_rng(int(1000 * abs(corners[0][1])) + (0 if s == 1 else 7))              # the two sides were not mended on the same day
            on, bolts = slabs(corners, 4 if thick > 0.5 else 2, 3, 0.11, r)
            for p in on:
                p = outward(p if s == 1 else mirrored(p), np.mean([np.mean(f, axis=0) for f in (p if s == 1 else mirrored(p))], axis=0))
                m.add("shot at", p[:9], flat=True)
            for b in bolts:
                m.add("steel", turn(b), 0.5)
        for a, b in (((2.6, 3.0, -17.9), (2.2, 1.9, -11.5)), ((2.8, -3.2, -18.0), (2.2, -2.0, -11.5)), ((8.6, 0.8, -15.2), (6.8, 0.2, -8.0)), ((5.4, 2.6, -17.0), (4.6, 1.2, -10.0)), ((5.4, -2.6, -17.0), (4.6, -1.4, -10.0))):
            m.add("steel", turn(tube(a, b, 0.22, 0.22, 10)), 0.5)
        m.add("steel", turn(box((0.7, 1.4, -19.2), (1.4, 4.4, -18.4))), 0.5)
        m.add("dark glass", turn(outward(box((0.4, -0.35, -19.0), (4.6, 0.35, -18.6)), np.array([2.5, 0, -18.8]))), 0.4)       # behind the slit
        m.add("lamp", turn(outward(tube((9.6, 2.55, -13.9), (9.6, 2.55, -14.5), 0.30, 0.42, 14), np.array([9.6, 2.55, -14.2]))), 0.4)
        m.add("fire", turn(outward(box((10.45, -0.25, -13.62), (10.68, 0.25, -13.40)), np.array([10.55, 0, -13.5]))), 0.4)
    return m


def lancer():
    """What makes a Lancer of a Skua: a lamp as wide as a man in the bow, in a ring with a hood; a booster above each engine; a keel for the straight run."""
    m = Mesh()
    m.add("steel", tube((0, 0.0, -9.0), (0, 0.0, -9.75), 0.78, 0.92, 24, caps=False), 0.4)
    m.add("steel", [f[::-1] for f in tube((0, 0.0, -9.2), (0, 0.0, -9.75), 0.62, 0.80, 24, caps=False)], 0.4)
    ring = [np.array([math.cos(t), math.sin(t), 0]) for t in np.linspace(0, 2 * math.pi, 24, endpoint=False)]
    m.add("steel", [[0.92 * a + (0, 0, -9.75), 0.80 * a + (0, 0, -9.75), 0.80 * b + (0, 0, -9.75), 0.92 * b + (0, 0, -9.75)] for a, b in zip(ring, ring[1:] + ring[:1])], 0.4)
    m.add("lamp", outward([[0.62 * r + (0, 0, -9.3) for r in ring]], np.array([0, 0, 0.0])), 0.4)
    m.add("plate", outward(lofted([(-9.4, [(-0.7, 0.80), (0.7, 0.80), (0.55, 1.15), (-0.55, 1.15)]), (-6.4, [(-0.45, 0.85), (0.45, 0.85), (0.3, 1.45), (-0.3, 1.45)]), (-5.6, [(-0.3, 0.9), (0.3, 0.9), (0.2, 1.2), (-0.2, 1.2)])]), np.array([0, 1.0, -7.4])), 0.2)
    for s in (1, -1):
        turn = (lambda f: f) if s == 1 else mirrored
        x = 2.3
        m.add("plate", turn(outward(lofted([(z, [(x - w, 1.25 - 0.5 * h), (x + w, 1.25 - 0.5 * h), (x + 0.75 * w, 1.25 + 0.8 * h), (x - 0.75 * w, 1.25 + 0.8 * h)]) for z, w, h in ((-0.6, 0.18, 0.2), (0.6, 0.48, 0.6), (5.4, 0.52, 0.66), (6.6, 0.42, 0.52))]), np.array([x, 1.3, 3.0]))), 0.2)
        m.add("steel", turn(tube((x, 1.32, 6.5), (x, 1.32, 7.6), 0.36, 0.46, 18, caps=False)), 0.5)
        m.add("steel", turn([f[::-1] for f in tube((x, 1.32, 6.6), (x, 1.32, 7.6), 0.30, 0.42, 18, caps=False)]), 0.5)
        m.add("fire", turn(outward([[np.array([x + 0.33 * math.cos(t), 1.32 + 0.33 * math.sin(t), 6.9]) for t in np.linspace(0, 2 * math.pi, 18, endpoint=False)]], np.array([x, 1.3, 0.0]))), 0.5)
        m.add("accent", turn(plate([(x - 0.40, 1.79, 1.2), (x - 0.40, 1.79, 4.8), (x + 0.40, 1.79, 4.8), (x + 0.40, 1.79, 1.2)], 0.03)), 0.2)
    m.add("dark glass", outward(box((-0.22, -0.98, -7.9), (0.22, -0.72, -7.3)), np.array([0, -0.85, -7.6])), 0.4)           # an eye below the chin
    m.add("plate", outward(lofted([(-5.0, [(-0.05, -1.1), (0.05, -1.1), (0.05, -0.8), (-0.05, -0.8)]), (1.0, [(-0.07, -2.3), (0.07, -2.3), (0.12, -0.9), (-0.12, -0.9)]), (5.0, [(-0.05, -2.5), (0.05, -2.5), (0.10, -0.9), (-0.10, -0.9)])]), np.array([0, -1.5, 0.5])), 0.2)
    return m


def gnat():
    """Six metres: a seat before an engine, two guns beside the knees, four stubs with jets. Welded from what was there."""
    m = Mesh()
    six = lambda w, h, y=0.0: [(-w, y - 0.35 * h), (-0.55 * w, y - h), (0.55 * w, y - h), (w, y - 0.35 * h), (0.62 * w, y + h), (-0.62 * w, y + h)]
    m.add("plate", outward(lofted([(-2.9, six(0.22, 0.16, -0.18)), (-2.2, six(0.55, 0.42, -0.10)), (-1.0, six(0.82, 0.66)), (0.5, six(0.86, 0.72)), (1.3, six(0.70, 0.62))]), np.array([0, 0, -0.6])), 0.35)
    m.add("dark glass", outward(lofted([(-1.85, [(-0.34, 0.30), (0.34, 0.30), (0.24, 0.46), (-0.24, 0.46)]), (-1.1, [(-0.44, 0.52), (0.44, 0.52), (0.30, 0.98), (-0.30, 0.98)]), (-0.1, [(-0.42, 0.60), (0.42, 0.60), (0.26, 0.96), (-0.26, 0.96)])]), np.array([0, 0.6, -0.9])), 0.4)
    m.add("steel", tube((0, 0, 1.2), (0, 0, 2.7), 0.62, 0.50, 18), 0.5)
    m.add("steel", tube((0, 0, 2.6), (0, 0, 3.05), 0.46, 0.60, 18, caps=False), 0.5)
    m.add("steel", [f[::-1] for f in tube((0, 0, 2.62), (0, 0, 3.05), 0.40, 0.55, 18, caps=False)], 0.5)
    m.add("fire", outward([[np.array([0.42 * math.cos(t), 0.42 * math.sin(t), 2.74]) for t in np.linspace(0, 2 * math.pi, 18, endpoint=False)]], np.array([0, 0, 0.0])), 0.5)
    for s in (1, -1):
        turn = (lambda f: f) if s == 1 else mirrored
        m.add("steel", turn(tube((0.72, -0.24, -0.6), (0.72, -0.24, -3.05), 0.075, 0.06, 10)), 0.5)
        m.add("plate", turn(outward(box((0.56, -0.46, -1.2), (0.92, -0.06, 0.5)), np.array([0.74, -0.26, -0.35]))), 0.35)
        for y, up in ((0.35, 1.35), (-0.45, -1.25)):
            faces = [np.array(f, float) for f in box((0.6, -0.06, 0.4), (2.35, 0.06, 1.35))]
            faces = [f * (1, 1, 1) + np.stack([0 * f[:, 0], y + (f[:, 0] - 0.6) / 1.75 * (up - y), 0.5 * (f[:, 0] - 0.6) / 1.75], axis=1) for f in faces]
            m.add("accent" if y > 0 else "plate", turn(faces), 0.35)
            m.add("steel", turn(tube((2.35, up, 0.7), (2.35, up, 2.3), 0.15, 0.17, 12)), 0.5)
            m.add("fire", turn(outward([[np.array([2.35 + 0.12 * math.cos(t), up + 0.12 * math.sin(t), 2.31]) for t in np.linspace(0, 2 * math.pi, 12, endpoint=False)]], np.array([2.35, up, 0.0]))), 0.5)
        for a, b in (((0.70, 0.3, -1.6), (0.85, 0.3, 0.4)), ((0.60, -0.5, -1.4), (0.76, -0.55, 0.9))):
            m.add("steel", turn(tube(a, b, 0.05, 0.05, 8)), 0.5)
    m.add("steel", tube((0.25, 0.7, 0.4), (0.25, 1.75, 0.9), 0.02, 0.012, 6), 0.5)
    return m


# ---------------------------------------------------------------- the file

def build():
    pictures = {}
    base, orm = worn()
    pictures["kin/sparrow_base.png"], pictures["kin/sparrow_orm.png"] = base, orm
    pictures["kin/lancer_base.png"] = striped("skua", (0.95, 0.62, 0.10), 0.80)
    pictures["kin/front_base.png"], pictures["kin/front_orm.png"], pictures["kin/front_normal.png"] = shot_at()
    pictures["kin/bulwark_base.png"] = striped("marabou", (0.62, 0.10, 0.06), 0.62)
    g = {"asset": {"version": "2.0", "generator": "tools/space/kin.py"}, "scene": 0, "scenes": [{"nodes": []}], "nodes": [], "meshes": [], "materials": [], "samplers": [{"magFilter": 9729, "minFilter": 9987, "wrapS": 10497, "wrapT": 10497}],
         "textures": [], "images": [], "buffers": [], "bufferViews": [], "accessors": []}
    used = set()

    def texture(uri):
        for i, im in enumerate(g["images"]):
            if im["uri"] == uri:
                return i
        g["images"].append({"uri": uri, "name": uri[:-4].replace("/", " ")})
        g["textures"].append({"sampler": 0, "source": len(g["images"]) - 1})
        return len(g["images"]) - 1

    def material(name, **kind):
        g["materials"].append({"name": name, **kind})
        return len(g["materials"]) - 1

    def tiled(name, what, colour, metal, rough):
        return material(name, pbrMetallicRoughness={"baseColorFactor": [*colour, 1], "metallicFactor": metal, "roughnessFactor": rough, "baseColorTexture": {"index": texture(f"hull/{what}_base.png")},
                                                    "metallicRoughnessTexture": {"index": texture(f"hull/{what}_orm.png")}}, normalTexture={"index": texture(f"hull/{what}_normal.png")}, occlusionTexture={"index": texture(f"hull/{what}_orm.png")})

    def shines(name, colour, strength):
        return material(name, pbrMetallicRoughness={"baseColorFactor": [0.02, 0.02, 0.02, 1], "metallicFactor": 0, "roughnessFactor": 0.5}, emissiveFactor=colour, extensions={"KHR_materials_emissive_strength": {"emissiveStrength": strength}})
    raw = bytearray()
    g["buffers"].append({"uri": "kin.bin", "byteLength": 0})
    extra = {"plate": tiled("kin plate", "armour", (0.17, 0.165, 0.16), 1.0, 1.0), "steel": tiled("kin steel", "sheet", (0.42, 0.41, 0.40), 1.0, 1.0), "accent": tiled("kin accent", "armour", (0.52, 0.30, 0.05), 1.0, 1.0),
             "lamp": material("kin lamp", pbrMetallicRoughness={"baseColorFactor": [0.75, 0.72, 0.65, 1], "metallicFactor": 1.0, "roughnessFactor": 0.12}), "fire": shines("kin fire", [1.0, 0.36, 0.10], 7.0),
             "dark glass": material("kin dark glass", pbrMetallicRoughness={"baseColorFactor": [0.012, 0.014, 0.016, 1], "metallicFactor": 0, "roughnessFactor": 0.08})}
    extra["shot at"] = material("kin front", pbrMetallicRoughness={"baseColorTexture": {"index": texture("kin/front_base.png")}, "metallicRoughnessTexture": {"index": texture("kin/front_orm.png")}},
                                normalTexture={"index": texture("kin/front_normal.png")}, occlusionTexture={"index": texture("kin/front_orm.png")})

    def accessor(array, kind, target):
        array = np.asarray(array)
        while len(raw) % 4:
            raw.append(0)
        g["bufferViews"].append({"buffer": 0, "byteOffset": len(raw), "byteLength": array.nbytes, "target": target})
        raw.extend(array.tobytes())
        a = {"bufferView": len(g["bufferViews"]) - 1, "componentType": 5126 if array.dtype == np.float32 else 5125, "count": len(array), "type": kind}
        if kind == "VEC3" and target == 34962:
            a["min"], a["max"] = [float(x) for x in array.min(axis=0)], [float(x) for x in array.max(axis=0)]
        g["accessors"].append(a)
        return len(g["accessors"]) - 1

    def parts_of(ship, base_uri, orm_uri):
        """The primitives of a ship that there is, out of its own file, with other paint on its hull."""
        with open(os.path.join(ROOT, ship, f"{ship}.gltf")) as f:
            old = json.load(f)
        buffer = len(g["buffers"])
        g["buffers"].append({"uri": f"{ship}/{old['buffers'][0]['uri']}", "byteLength": old["buffers"][0]["byteLength"]})
        mesh, out = old["meshes"][0], []
        mats = {}
        for p in mesh["primitives"]:
            m = json.loads(json.dumps(old["materials"][p["material"]]))

            def fresh(slot):
                if slot:
                    slot["index"] = texture(f"{ship}/" + old["images"][old["textures"][slot["index"]]["source"]]["uri"])
            pbr = m.get("pbrMetallicRoughness", {})
            for slot in (pbr.get("baseColorTexture"), pbr.get("metallicRoughnessTexture"), m.get("normalTexture"), m.get("occlusionTexture"), m.get("emissiveTexture")):
                fresh(slot)
            if m["name"] == "hull":
                pbr["baseColorTexture"]["index"] = texture(base_uri)
                if orm_uri:
                    pbr["metallicRoughnessTexture"]["index"] = m["occlusionTexture"]["index"] = texture(orm_uri)
            if m["name"] == "frame" and ship == "fighter":
                pbr["baseColorFactor"] = [0.72, 0.66, 0.56, 1]
            m["name"] = f"{os.path.basename(base_uri).split('_')[0]} {m['name']}"
            if p["material"] not in mats:
                g["materials"].append(m)
                mats[p["material"]] = len(g["materials"]) - 1
            used.update(old.get("extensionsUsed", []))

            def take(i):
                a = json.loads(json.dumps(old["accessors"][i]))
                view = json.loads(json.dumps(old["bufferViews"][a["bufferView"]]))
                view["buffer"] = buffer
                g["bufferViews"].append(view)
                a["bufferView"] = len(g["bufferViews"]) - 1
                g["accessors"].append(a)
                return len(g["accessors"]) - 1
            out.append({"attributes": {k: take(i) for k, i in p["attributes"].items()}, "indices": take(p["indices"]), "material": mats[p["material"]]})
        if old.get("extensionsRequired"):
            g["extensionsRequired"] = old["extensionsRequired"]
        return out

    def primitives(mesh, materials):
        out = []
        for name, (p, n, t, uv, idx) in mesh.of.items():
            out.append({"attributes": {"POSITION": accessor(np.array(p, np.float32), "VEC3", 34962), "NORMAL": accessor(np.array(n, np.float32), "VEC3", 34962), "TANGENT": accessor(np.array(t, np.float32), "VEC4", 34962),
                                       "TEXCOORD_0": accessor(np.array(uv, np.float32), "VEC2", 34962)}, "indices": accessor(np.array(idx, np.uint32), "SCALAR", 34963), "material": materials[name]})
        return out

    for name, prims in (("sparrow", lambda: parts_of("fighter", "kin/sparrow_base.png", "kin/sparrow_orm.png")), ("lancer", lambda: parts_of("skua", "kin/lancer_base.png", None)), ("lancer_more", lambda: primitives(lancer(), extra)),
                        ("bulwark", lambda: parts_of("marabou", "kin/bulwark_base.png", None)), ("bulwark_more", lambda: primitives(bulwark(), extra)), ("gnat", lambda: primitives(gnat(), extra))):
        g["meshes"].append({"name": name, "primitives": prims()})
        g["nodes"].append({"name": name, "mesh": len(g["meshes"]) - 1})
        g["scenes"][0]["nodes"].append(len(g["nodes"]) - 1)
        print(f"{name}: {sum(g['accessors'][p['indices']]['count'] for p in g['meshes'][-1]['primitives']) // 3} triangles, {len(g['meshes'][-1]['primitives'])} materials")
    g["buffers"][0]["byteLength"] = len(raw)
    g["extensionsUsed"] = sorted(used | {"KHR_materials_emissive_strength"})
    return g, bytes(raw), pictures


g, raw, pictures = build()
files = {"kin.gltf": (json.dumps(g, indent=1) + "\n").encode(), "kin.bin": raw}
if CHECK:
    wrong = [n for n, d in files.items() if open(os.path.join(ROOT, n), "rb").read() != d]
    for n, p in pictures.items():
        old = np.asarray(Image.open(os.path.join(ROOT, n)).convert("RGB"), np.int16)
        if old.shape != p.shape or np.abs(old - np.round(p.clip(0, 1) * 255)).max() > 2:
            wrong.append(n)
    print("\n".join(f"{n}: not what tools/space/kin.py writes" for n in wrong) or "as written")
    sys.exit(bool(wrong))
os.makedirs(os.path.join(ROOT, "kin"), exist_ok=True)
for n, d in files.items():
    with open(os.path.join(ROOT, n), "wb") as f:
        f.write(d)
for n, p in pictures.items():
    Image.fromarray(np.round(p.clip(0, 1) * 255).astype(np.uint8)).save(os.path.join(ROOT, n), optimize=True)
