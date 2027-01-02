"""What the two new drawings of Kestrel share beyond kit.py: decks with depth, frames, trenches, railings, gardens, a tail with weight, and the looks that are drawn.

LOOK=far|side|close|near|behind|mouth: which one; VKPLAY_DRAFT=1 small and quick. SEEN=... several drafts of one scene."""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, "..", "kestrel")]
import kit
from kit import *

kit.SHEET = ("out/draw/kestrel/plates_large.png", 160.0)
kit.PLATES = 1.0
STUFF.update({
    "white": ("plates", (0.205, 0.207, 0.208), 0.12, 0.50, 0), "grey": ("plates", (0.112, 0.116, 0.122), 0.15, 0.50, 0), "hull": ("plates", (0.046, 0.048, 0.052), 0.2, 0.5, 0), "blue": ("plates", (0.016, 0.050, 0.150), 0.15, 0.36, 0),
    "frame": ("plain", (0.150, 0.152, 0.156), 0.35, 0.42, 0), "dark": ("plain", (0.030, 0.031, 0.034), 0.2, 0.55, 0), "stone": ("plain", (0.23, 0.215, 0.19), 0, 0.8, 0), "deck": ("plain", (0.075, 0.077, 0.083), 0.1, 0.6, 0),
    "warm": ("shine", (1.0, 0.74, 0.46), 0, 0, 1.9), "dim": ("shine", (1.0, 0.64, 0.36), 0, 0, 0.40), "cool": ("shine", (0.74, 0.88, 1.0), 0, 0, 1.5), "street": ("shine", (1.0, 0.80, 0.54), 0, 0, 4.5), "room": ("shine", (1.0, 0.70, 0.42), 0, 0, 0.62), "low": ("shine", (1.0, 0.62, 0.34), 0, 0, 0.20), "off": ("plain", (0.016, 0.017, 0.020), 0.1, 0.3, 0),
    "cooler": ("plain", (0.085, 0.088, 0.094), 0.4, 0.42, 0), "grass": ("plain", (0.030, 0.050, 0.018), 0, 0.95, 0), "leaf": ("plain", (0.022, 0.052, 0.015), 0, 0.95, 0), "leaf light": ("plain", (0.046, 0.082, 0.022), 0, 0.95, 0), "lantern": ("shine", (1.0, 0.78, 0.50), 0, 0, 3.2), "ice": ("shine", (0.60, 0.82, 1.0), 0, 0, 7), "ice dim": ("shine", (0.45, 0.72, 1.0), 0, 0, 1.6), "people": ("plain", (0.10, 0.09, 0.09), 0, 0.8, 0), "rail": ("plain", (0.36, 0.36, 0.36), 0.6, 0.35, 0), "shade": ("plain", (0.055, 0.056, 0.060), 0.1, 0.7, 0)})
kit.NAMES[:] = list(STUFF)
kit.NUMBER.update({n: i for i, n in enumerate(kit.NAMES)})
FINE = os.environ.get("LOOK") == "near" and not os.environ.get("SEEN")          # people, doors, single leaves: only where one stands before them, or it takes more than the 2.5 GB that a drawing may have
FAR = (((-2480, 880, -3300), (60, -30, 300)), 50, (0.205, 0.01))


def decks(b, o, a, u, n, width, storeys, rng, h=3.6, deep=2.8, lit=0.55, mullion=3.0, low="warm", fine=None):
    """Storeys on a wall, sunk into it: floors that one sees as lines, rooms behind them. Light comes in blocks, as people live and work: a block is lit or it sleeps.
    o: its lower left corner; a: along it, u: up, n: out of the wall."""
    o, a, u, n = V(o), V(a).normalized(), V(u).normalized(), V(n).normalized()
    fine = FINE if fine is None else fine
    ax = (a, u, n)
    sleeps = rng.random() > lit + 0.25                                           # a whole block where nobody is awake
    run, on = 0, False
    for r in range(storeys):
        y = r * h
        if run == 0:
            on = not on if r else rng.random() < lit + 0.15
            run = rng.choice((1, 1, 2) if on else (1, 2, 2, 3))
        run -= 1
        share = 0.05 if sleeps else 0.93 if on else 0.10
        b.box(o + a * width / 2 + u * (y + 0.25) + n * (0.45 - deep / 2), (width, 0.5, deep + 0.9), "frame", axes=ax)
        x = 0.0
        while x < width - 1:
            w = min(rng.choice((3, 6, 6, 9)), width - x)
            q = rng.random()
            s = (low if q < 0.82 else "dim" if q < 0.98 else "cool") if rng.random() < share else "off"
            p = o + a * x + u * (y + 0.5) - n * deep
            e = h - 0.5
            if fine and s == "warm":                                             # a lamp at the ceiling, a wall below it that gets less and less of its light, and somebody's things before it
                for lo, hi, m in ((0, 0.34, "low"), (0.34, 0.80, "room"), (0.80, 1, "warm")):
                    b.face([p + u * e * lo, p + a * w + u * e * lo, p + a * w + u * e * hi, p + u * e * hi], m)
                for _ in range(rng.randint(1, 3)):
                    t, g = rng.uniform(0.3, max(0.4, w - 1.6)), rng.uniform(0.7, 2.2)
                    b.box(p + a * (t + 0.5) + u * g / 2 + n * 0.5, (rng.uniform(0.5, 1.5), g, 0.6), rng.choice(("people", "stone", "dark", "shade")), axes=ax)
            else:
                b.face([p, p + a * w, p + a * w + u * e, p + u * e], s)
            x += w
            b.box(o + a * min(x, width - 0.15) + u * (y + h / 2 + 0.25) - n * deep / 2, (0.3, h - 0.5, deep), "shade", axes=ax)
        if fine:
            x = mullion
            while x < width - 0.5:
                b.box(o + a * x + u * (y + h / 2 + 0.25) - n * 0.2, (0.16, h - 0.5, 0.16), "frame", axes=ax)
                x += mullion / 2
    b.box(o + a * width / 2 + u * (storeys * h + 0.3) + n * (0.5 - deep / 2), (width, 0.7, deep + 1.2), "frame", axes=ax)


def railing(b, a, e, up=(0, 1, 0), high=1.15, step=2.5):
    """One metre ten, or nobody would dare to walk there."""
    a, e, up = V(a), V(e), V(up)
    k = max(1, round((e - a).length / step))
    for q in (0.45, 0.8, 1.0):
        b.beam(a + up * high * q, e + up * high * q, 0.07 if q < 1 else 0.12, 0.07, "rail", up)
    for i in range(k + 1):
        p = a.lerp(e, i / k)
        b.beam(p, p + up * high, 0.09, 0.09, "rail", (0, 0, 1) if abs((e - a).z) < abs((e - a).x) else (1, 0, 0))


def person(b, p, up=(0, 1, 0), rng=random):
    """One metre eighty, on two legs, turned anyhow."""
    p = V(p)
    a = rng.uniform(0, 6.28)
    x, z = V((math.cos(a), 0, math.sin(a))), V((-math.sin(a), 0, math.cos(a)))
    ax = (x, V((0, 1, 0)), z)
    coat = rng.choice(("people", "people", "stone", "hull", "blue box", "red box", "shade"))
    for s in (1, -1):
        b.box(p + V((0, 0.43, 0)) + x * 0.10 * s + z * 0.11 * s, (0.15, 0.86, 0.17), "shade", axes=ax), b.box(p + V((0, 1.10, 0)) + x * 0.27 * s, (0.10, 0.62, 0.13), coat, axes=ax)
    b.box(p + V((0, 1.14, 0)), (0.42, 0.62, 0.24), coat, 0.03, axes=ax), b.ball(p + V((0, 1.64, 0)), 0.125, "stone", 8)


def leafy(b, c, r, rng, stuff):
    """A ball of leaves: no two of its corners are as far from its middle as the others."""
    n, m = (7, 5) if FINE else (6, 4)
    at = lambda i, j: V(c) + V((math.sin(math.pi * j / m) * math.cos(2 * math.pi * i / n), 0.82 * math.cos(math.pi * j / m), math.sin(math.pi * j / m) * math.sin(2 * math.pi * i / n))) * r * k[i % n][j]
    k = [[rng.uniform(0.72, 1.22) for _ in range(m + 1)] for _ in range(n)]
    for q in k:
        q[0], q[m] = k[0][0], k[0][m]
    for i in range(n):
        for j in range(m):
            p = [at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)]
            b.face(p[1:] if j == 0 else p[:3] if j == m - 1 else p, stuff)


def crown(b, c, h, rng, up=(0, 1, 0)):
    """A tree: a stem, and many small balls of leaves, darker below."""
    c = V(c)
    b.beam(c, c + V((0, h * 0.5, 0)), 0.06 * h if FINE else 0.4, 0.06 * h if FINE else 0.4, "shade", (1, 0, 0))
    for i in range(15 if FINE else 3):
        q = V((rng.gauss(0, 0.5), rng.uniform(-0.7, 0.9), rng.gauss(0, 0.5)))
        b_ = 1 - 0.35 * abs(q.y)
        leafy(b, c + V((0, h * 0.68, 0)) + V((q.x * b_, q.y * 0.8, q.z * b_)) * h * (0.28 if FINE else 0.16), h * (rng.uniform(0.07, 0.14) if FINE else rng.uniform(0.16, 0.25)), rng, "leaf light" if q.y > 0.35 and rng.random() < 0.7 else "leaf")


def grove(b, c, wide, deep, rng, many=6, high=(3, 9)):
    """Trees as they grow: a few tall ones, lower ones around them, bushes at the edge; in the middle of c, no farther off than wide and deep."""
    for i in range(many):
        t = (i + 0.5) / many
        x, z = rng.gauss(0, 0.33 + 0.15 * t) * wide, rng.gauss(0, 0.33 + 0.15 * t) * deep
        x, z = max(-wide, min(wide, x)), max(-deep, min(deep, z))
        h = high[1] - (high[1] - high[0]) * t ** 0.7 * rng.uniform(0.8, 1.15)
        if h > 2.2:
            crown(b, V(c) + V((x, 0, z)), h, rng)
        for _ in range(2):
            leafy(b, V(c) + V((x + rng.uniform(-2.5, 2.5), 0.4, max(-deep, min(deep, z + rng.uniform(-2, 2))))), rng.uniform(0.6, 1.3), rng, "leaf")


def door(b, c, n, rng=random):
    """As wide as two people, with a lamp over it. c: the middle of its sill; n: out of the wall."""
    n = V(n).normalized()
    a = V((0, 1, 0)).cross(n)
    ax = (a, V((0, 1, 0)), n)
    b.box(V(c) + V((0, 1.25, 0)), (2.3, 2.5, 0.5), "frame", axes=ax), b.box(V(c) + V((0, 1.12, 0)) + n * 0.15, (1.7, 2.2, 0.4), "room", axes=ax), b.box(V(c) + V((0, 1.12, 0)) + n * 0.2, (0.08, 2.2, 0.4), "frame", axes=ax), b.box(V(c) + V((0, 2.75, 0)) + n * 0.4, (1.9, 0.16, 0.4), "lantern", axes=ax)


def border(b, line, R, N, thick, wide, stuff, side):
    """A frame along a line of the profile, at both ends of a bay: two halves that meet."""
    slab(b, line, thick, stuff, R, N, side, -1, -1, 0, wide), slab(b, line, thick, stuff, R, N, side, 1, 1, -wide, 0)


def ring_rail(r, z, n=72, turn=0.0, post=None):
    """One thin line all around what turns, on posts."""
    b = Bits()
    w = r * math.tan(math.pi / n)
    b.beam((-w, 0, 0), (w, 0, 0), 1.5, 1.5, "rail")
    return around(b, n, r, z, turn)


def pool(at, to, strong=1.0, colour=(1.0, 0.80, 0.56), wide=90, m=None):
    return wash(at, to, strong, colour, wide, m)


SHIP = {}
HARRIER_SKIN = "assets/models/space/harrier/base.png"
IN_GAME = {"steel": "bare", "composite": "dark", "bay": "dark", "lamp": "lamp", "red lamp": "lamp red", "canopy": "pane", "glass": "pane", "copper": "pipe", "machinery": "pipe", "fire": "fire", "shell": "grey", "lower": "dark", "cushion": "shade", "flight suit": "stone", "helmet": "white", "visor": "pane", "cabin screen": "ice dim", "cabin amber": "amber",
           "dark": "dark", "hull": "white", "hull lit": "white", "paint": "amber", "light warm": "warm", "light blue": "fire", "light red": "lamp red", "light green": "cool", "cargo red": "red box", "cargo blue": "blue box", "cargo yellow": "sand box", "cargo green": "green box"}


def in_game(file, names, prefix, skin=None):
    """A ship as it flies in the game: its shape out of our own file, its skin with its own picture, everything else in the paints of these drawings. The true size in the picture."""
    import json
    folder = "assets/models/space/"
    g = json.load(open(folder + file))
    data = [open(folder + b["uri"], "rb").read() for b in g["buffers"]]
    def read(i):
        a = g["accessors"][i]
        v = g["bufferViews"][a["bufferView"]]
        kind = {5126: np.float32, 5125: np.uint32, 5123: np.uint16}[a["componentType"]]
        n = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}[a["type"]]
        return np.frombuffer(data[v.get("buffer", 0)], kind, a["count"] * n, v.get("byteOffset", 0) + a.get("byteOffset", 0)).reshape(-1, n)
    at, tri, uv, stuff, mats, n = [], [], [], [], [], 0
    for p in [p for m in g["meshes"] if m["name"] in names for p in m["primitives"]]:
        v = read(p["attributes"]["POSITION"])
        t = read(p["indices"]).reshape(-1, 3).astype(np.int64)
        name = g["materials"][p["material"]]["name"].replace(prefix + " ", "")
        if name not in mats:
            mats.append(name)
        at.append(v), tri.append(t + n), uv.append(read(p["attributes"]["TEXCOORD_0"])[t.ravel()] if g["accessors"][p["attributes"]["TEXCOORD_0"]]["componentType"] == 5126 else np.zeros((t.size, 2), np.float32)), stuff.append(np.full(len(t), mats.index(name)))
        n += len(v)
    at, tri, uv, stuff = np.concatenate(at), np.concatenate(tri), np.concatenate(uv), np.concatenate(stuff)
    mesh = bpy.data.meshes.new("k")
    mesh.vertices.add(len(at)), mesh.loops.add(3 * len(tri)), mesh.polygons.add(len(tri))
    mesh.vertices.foreach_set("co", at.ravel()), mesh.loops.foreach_set("vertex_index", tri.ravel())
    mesh.polygons.foreach_set("loop_start", np.arange(0, 3 * len(tri), 3)), mesh.polygons.foreach_set("material_index", stuff)
    uv[:, 1] = 1 - uv[:, 1]
    mesh.uv_layers.new(name="m").data.foreach_set("uv", uv.ravel())
    for name in mats:
        mesh.materials.append(skin_of(skin) if name == "skin" else surface(IN_GAME[name]))
    mesh.update(), mesh.validate()
    return mesh


def skin_of(path):
    m = bpy.data.materials.new("k skin")
    m.use_nodes = True
    n, l = m.node_tree.nodes, m.node_tree.links
    n.clear()
    sheet, curve_, flat_, shiny, both, out = (n.new("ShaderNode" + q) for q in ("TexImage", "Gamma", "BsdfDiffuse", "BsdfAnisotropic", "MixShader", "OutputMaterial"))
    sheet.image = bpy.data.images.load(os.path.abspath(path))
    sheet.image.colorspace_settings.name = "Non-Color"
    curve_.inputs[1].default_value, shiny.inputs["Roughness"].default_value, both.inputs[0].default_value = 2.2, 0.34, 0.22
    l.new(sheet.outputs[0], curve_.inputs[0]), l.new(curve_.outputs[0], flat_.inputs[0]), l.new(curve_.outputs[0], shiny.inputs[0])
    l.new(flat_.outputs[0], both.inputs[1]), l.new(shiny.outputs[0], both.inputs[2]), l.new(both.outputs[0], out.inputs[0])
    return m


def place(mesh, m):
    t = bpy.data.objects.new("k", mesh)
    t.matrix_world = m
    bpy.context.scene.collection.objects.link(t)
    return t


def place_fighter(at, towards, up=(0, 1, 0)):
    """The Harrier, 26 m."""
    if "f" not in SHIP:
        SHIP["f"] = in_game("harrier.gltf", ("harrier", "harrier_fire", "harrier_glass", "harrier_covers"), "harrier", HARRIER_SKIN)
    return [place(SHIP["f"], facing(at, towards, up))]


def freighter_at(m):
    """A freighter of 157 m."""
    if "g" not in SHIP:
        SHIP["g"] = in_game("craft.gltf", ("freighter_craft",), "craft")
    return place(SHIP["g"], m)


def park(R, n, half, floor, seed):
    """What lies under a vault in one bay: a lawn, a pond, ways with lanterns, and groves in which one could get lost."""
    b, rng = Bits(), random.Random(seed)
    w = (R - floor) * math.tan(math.pi / n)
    b.sweep([(floor - 0.5, -half), (floor - 0.5, half), (floor + 0.3, half), (floor + 0.3, -half)], R, n, "grass")
    y = floor + 0.3
    b.turned([(0.1, 0.25), (13, 0.25)], 28, "water", (-0.25 * w, y, 0.1 * half), (0, 1, 0)), b.turned([(13, 0.3), (15, 0.3), (15, 0)], 28, "stone", (-0.25 * w, y, 0.1 * half), (0, 1, 0))
    for z0, z1, x0, x1 in ((-half, -0.3 * half, 0.5, -0.4), (-0.3 * half, 0.45 * half, -0.4 + 0.95, 0.55), (0.45 * half, half, 0.55, -0.2)):
        b.beam((x0 * w, y + 0.1, z0), (x1 * w, y + 0.1, z1), 3.4, 0.25, "stone", (0, 1, 0))
        for t in (0.2, 0.5, 0.8):
            p = V((x0 * w, y, z0)).lerp(V((x1 * w, y, z1)), t) + V((3, 0, 0))
            b.beam(p, p + V((0, 3.4, 0)), 0.14, 0.14, "frame", (1, 0, 0)), b.box(p + V((0, 3.5, 0)), (0.6, 0.4, 0.6), "lantern")
    for x, z, a, d, many, high in ((-0.62, -0.62, 11, 20, 9, (5, 14)), (0.10, -0.80, 9, 11, 5, (4, 10)), (0.78, -0.25, 6, 24, 8, (5, 13)), (-0.80, 0.42, 6, 17, 6, (4, 11)), (0.15, 0.62, 12, 13, 7, (6, 15)), (0.80, 0.80, 6, 11, 4, (4, 9)), (-0.15, -0.35, 7, 10, 6, (4, 12)), (0.42, 0.12, 7, 9, 5, (5, 14)), (-0.35, 0.82, 9, 9, 6, (4, 12)), (0.45, -0.62, 6, 9, 5, (4, 11))):
        grove(b, (x * w, y, z * half), a, d, rng, many, high)
    return b


# ------------------------------------------------------------ behind the harbour

def waist(b, z, r, l):
    """A short neck in which everything runs that connects two masses: dark, with pipes outside and lamps at both ends."""
    b.turned([(r, z), (r, z + l)], 24, "hull")
    for k in range(12):
        a = 2 * math.pi * k / 12
        o = V((math.cos(a), math.sin(a), 0))
        b.tube(o * (r + 2) + V((0, 0, z)), o * (r + 2) + V((0, 0, z + l)), 2.4 if k % 3 else 4, "pipe" if k % 2 else "frame", 8, caps=False)
    for q in np.arange(z + 14, z + l - 4, 28):
        b.turned([(r, q - 2), (r + 9, q - 1.5), (r + 9, q + 1.5), (r, q + 2)], 24, "frame")


def pier_side(s, l, seed):
    """One storey-pair of the quay at one side: a deck above and its mirror image below, offices at its edge between them. x from 0 outwards, its middle at y = 0, l long."""
    b = Bits()
    w = 150
    b.box((s * w / 2, 0, 0), (w, 22, l), "hull"), b.box((s * (w / 2), 0, 0), (w + 3, 7, l + 3), "white")
    for t in (1, -1):
        rng = random.Random(seed + t)
        b.box((s * w / 2, t * 11.4, 0), (w - 4, 0.8, l - 4), "deck")
        for z in (-l / 2 + 2, l / 2 - 2):
            b.lights((s * 6, t * 12.4, z), (s * (w - 4), t * 12.4, z), 14, (1.0, 0.9, 1.0), "lamp")
        b.box((s * (w - 6), t * 11.9, 0), (1.0, 0.2, l - 8), "amber"), b.box((s * (w - 34), t * 11.9, 0), (1.0, 0.2, l - 8), "amber")
        for i in range(4):                                                       # blocks of goods with lanes between them
            for k in range(3):
                if rng.random() < 0.9:
                    hi = rng.randint(1, 4)
                    for j in range(hi):
                        for q in range(4):
                            for e in range(2):
                                if rng.random() < 0.93:
                                    b.box((s * (20 + i * 25 + q * 5.4), t * (11.8 + 2.7 + 5.3 * j), (k - 1) * l / 3.3 + (e - 0.5) * 13), (5.0, 5.0, 12.4), rng.choice(("red box", "blue box", "blue box", "green box", "sand box", "grey", "grey", "shade", "dark", "blue box")))
        for z in (-l * 0.26, l * 0.26):                                          # a crane that runs along the edge
            for x in (w - 36, w - 4):
                for q in (-9, 9):
                    b.beam((s * x, t * 12, z + q), (s * x, t * 44, z + q * 0.5), 1.6, 1.6, "frame")
            b.box((s * (w - 2), t * 45, z), (86, 3.2, 3.0), "frame"), b.box((s * (w - 2), t * 48.5, z), (82, 1.0, 1.0), "frame"), b.box((s * (w + 20), t * 42, z), (7, 4, 7), "amber"), b.beam((s * (w + 20), t * 41, z), (s * (w + 20), t * 24, z), 0.5, 0.5, "dark")
            b.box((s * (w - 2), t * 43, z), (3, 0.8, 1.6), "lamp")
    rng = random.Random(seed + 7)
    for t in (1, -1):
        decks(b, (s * w - s * 0.2, t * 7.4 - 1.7, -l / 2 + 4 if s < 0 else l / 2 - 4), (0, 0, 1 if s < 0 else -1), (0, 1, 0), (s, 0, 0), l - 8, 1, rng, 3.4, 2.4, 0.7)
    return b


def quays(z, lengths=(150, 150, 150), gap=18, tanks="long"):
    """Three pairs of piers on a spine, freighters alongside; tanks above and below it."""
    out = []
    b = Bits()
    total = sum(lengths) + gap * (len(lengths) + 1)
    b.box((0, 0, z + total / 2), (92, 56, total), "hull", 0)
    for s in (1, -1):
        for y in (-18, 0, 18):
            b.beam((s * 48, y, z), (s * 48, y, z + total), 5, 3, "pipe" if y else "amber", (1, 0, 0))
    q = z + gap
    for k, l in enumerate(lengths):
        for s in (1, -1):
            out.append(pier_side(s, l, 10 * k + (s > 0)).thing(Matrix.Translation((s * 46, 0, q + l / 2))))
            for t, e in ((1, -0.02), (-1, 0.05)):
                if (k + (s > 0) + (t > 0)) % 3:
                    out.append(freighter_at(facing((s * (46 + 150 + 25), t * 19, q + l / 2 + e * l), (0, 0, -1), (0, t, 0))))
        q += l + gap
    for k in range(len(lengths) + 1):                                            # bulkheads: what the piers hang on
        zz = z + gap / 2 + sum(lengths[:k]) + gap * k
        b.rings([[(x, y, zz + d) for x, y in oct_(64, 66, 20)] for d in (-5, 5)], "white")
        b.rings([[(x, y, zz + d) for x, y in oct_(67, 69, 21)] for d in (-1.5, 1.5)], "frame")
        for s in (1, -1):
            b.beam((s * 60, 0, zz), (s * 190, 0, zz), 10, 24, "grey", (0, 1, 0)), b.box((s * 60, 0, zz - 5.3), (2, 60, 0.6), "warm")
    out.append(b.thing())
    if tanks == "long":
        l = total / 2 - 8
        t = tank(31, l)
        places = [Matrix.Translation((x, y, z + 4 + l / 2 + k * (l + 8))) for k in range(2) for x in (-36, 36) for y in (-66, 66)]
        out += copies(t, places)
        b = Bits()
        for k in range(2):
            for e in (-0.3, 0.3):
                zz = z + 4 + l / 2 + k * (l + 8) + e * l
                for y in (1, -1):
                    b.rings([[(x, y * yy, zz + d) for x, yy in ((-72, 30), (-74, 78), (-58, 102), (58, 102), (74, 78), (72, 30), (66, 30), (67, 76), (54, 95), (-54, 95), (-67, 76), (-66, 30))] for d in (-3, 3)], "frame")
                    b.box((0, y * 103, zz), (3, 1.6, 3), "lamp red" if k else "lamp")
        for y in (1, -1):                                                            # a walk along the top with a rail, pipes from tank to tank
            b.box((0, y * 92, z + total / 2), (5, 1.0, total - 24), "deck"), b.tube((-8, y * 90, z + 12), (-8, y * 90, z + total - 12), 1.6, "amber", 8), b.tube((8, y * 90, z + 12), (8, y * 90, z + total - 12), 1.6, "pipe", 8)
    else:                                                                        # three balls above and three below, each in a cradle
        q = Bits()
        q.ball((0, 0, 0), 56, "white", 40)
        for k in range(8):
            q.turned([(56.4, -1.2), (57.6, -1.2), (57.6, 1.2), (56.4, 1.2)], 40, "frame", axis=(math.cos(k * math.pi / 8), 0, math.sin(k * math.pi / 8))) if k % 2 == 0 else None
        q.turned([(56.3, -4), (56.3, 4)], 40, "amber", axis=(0, 1, 0)), q.turned([(20, 53), (16, 60), (0.1, 60)], 20, "grey", axis=(0, 1, 0))
        places = [Matrix.Translation((0, y * 88, z + total * (k + 0.5) / 3)) for k in range(3) for y in (1, -1)]
        out += copies(q, places)
        b = Bits()
        for k in range(3):
            zz = z + total * (k + 0.5) / 3
            for y in (1, -1):
                b.turned([(40, 30), (50, 44), (54, 62), (46, 62), (40, 46), (34, 30)], 24, "grey", (0, 0, zz), (0, y, 0))
                b.box((0, y * 151, zz), (3, 2, 3), "lamp red")
                if k < 2:
                    b.tube((-10, y * 88, zz + 50), (-10, y * 88, zz + total / 3 - 50), 3, "amber", 10), b.tube((10, y * 88, zz + 50), (10, y * 88, zz + total / 3 - 50), 3, "pipe", 10), b.box((0, y * 78, zz + total / 6), (40, 3, 70), "frame")
    out.append(b.thing())
    for k in range(3):
        zz = z + gap + 75 + 168 * k
        for s in (1, -1):
            for e in (-45, 45):
                pool((s * 62, 40, zz + e), (s * 110, 12, zz + e), 1.3), pool((s * 62, -40, zz + e), (s * 110, -12, zz + e), 1.3)
    for y in (1, -1):
        for k in range(4):
            pool((0, y * 130, z + 60 + k * 125), (0, y * 92, z + 60 + k * 125), 0.7)
    return out, z + total


def sails(z, r0, r1, many, turn, long_=230, slant=120):
    """Radiators in a star: each out of three panels with folds, in a frame that carries them, hot along its root."""
    b = Bits()
    R = 1000.0
    L = r1 - r0
    at = lambda r: z + slant * (r - r0) / L
    for j in range(3):
        a, e = r0 + L * j / 3 + 3, r0 + L * (j + 1) / 3 - 3
        end = z + slant + long_ - 30 * j
        b.rings([[(x, R - a, at(a)), (x, R - e, at(e)), (x, R - e, end), (x, R - a, end)] for x in (-1.1, 1.1)], "cooler")
        for i in range(round((e - a) / 9) + 1):
            r = a + (e - a) * i / round((e - a) / 9)
            b.beam((0, R - r, at(r)), (0, R - r, end), 3.4, 0.9, "frame", (0, 1, 0))
        for zz in (at(a) + 2, end - 2):
            b.beam((0, R - a, zz), (0, R - e, zz if zz > at(a) + 5 else at(e) + 2), 5, 5, "white", (0, 0, 1))
        for s in (1, -1):
            b.box((s * 1.5, R - a - 2, (at(a) + end) / 2), (0.5, 3.0, end - at(a) - 8), "heat")
    zz = z + slant + long_ * 0.38
    b.rings([[(x, R - r, zz + d) for x, d in ((-w, -h), (w, -h), (w, h), (-w, h))] for r, w, h in ((r0 - 36, 9, 20), (r0 + 20, 6, 13), (r1 + 4, 2.6, 5))], "grey")
    b.tube((6, R - r0 + 30, zz - 12), (3.5, R - r1 + 20, zz - 6), 1.5, "amber", 8), b.box((0, R - r1 - 6, zz), (3, 3, 3), "lamp red")
    return around(b, many, R, 0, turn)


def power(z, r=100, l=190):
    """The shield, then the vessel in its cage."""
    b = Bits()
    b.turned([(r * 0.36, z - 50), (r * 1.10, z - 44), (r * 1.36, z - 34), (r * 1.40, z - 22), (r * 0.5, z - 12)], 48, ("grey", "white", "blue", "hull"))
    b.turned([(r * 0.5, z - 20), (r * 0.5, z + 6)], 24, "dark")
    b.turned([(0.1, z), (r * 0.66, z + 3), (r * 0.94, z + 20), (r, z + 40), (r, z + l - 50), (r * 0.90, z + l - 24), (r * 0.60, z + l - 4), (0.1, z + l)], 48, ("grey", "grey", "white", "white", "white", "grey", "hull"))
    b.turned([(r + 0.4, z + l * 0.46), (r + 0.4, z + l * 0.54)], 48, "amber")
    for k in range(12):
        a = 2 * math.pi * k / 12
        o = V((math.cos(a), math.sin(a), 0))
        b.beam(o * (r * 1.14) + V((0, 0, z - 24)), o * (r * 1.10) + V((0, 0, z + l + 8)), 7, 10, "frame", o)
        if k % 2:
            b.box(o * (r * 1.14) + V((0, 0, z + l + 10)), (3, 3, 3), "lamp red")
        b.beam(o * (r * 1.10) + V((0, 0, z + l + 6)), o * (r * 0.62) + V((0, 0, z + l + 2)), 5, 6, "frame", (0, 0, 1))
        b.tube(o.cross(V((0, 0, 1))) * 9 + o * (r + 4) + V((0, 0, z + 14)), o.cross(V((0, 0, 1))) * 9 + o * (r + 4) + V((0, 0, z + l - 40)), 2.6, "pipe", 8)
    for q in (0.22, 0.42, 0.60, 0.78):
        b.turned([(r + 1, z + q * l - 3), (r + 9, z + q * l - 2.4), (r + 9, z + q * l + 2.4), (r + 1, z + q * l + 3)], 48, "frame")
    for k in range(6):
        o = V((math.cos(k * math.pi / 3 + 0.3), math.sin(k * math.pi / 3 + 0.3), 0))
        pool(o * (r * 1.3) + V((0, 0, z - 10)), o * r * 0.98 + V((0, 0, z + 60)), 0.9)
    return [b.thing()]


# ------------------------------------------------------------ the looks

def clear_away(ship, rest, at, far):
    """What stands farther off than that is not in a picture from close by, and takes the memory that it needs."""
    import ctypes, gc, resource
    at = V(at)
    def near_(t):
        c = [t.matrix_world @ V(p) for p in t.bound_box]
        m = (c[0] + c[6]) / 2
        return (m - at).length - (c[0] - c[6]).length / 2 < far
    kept = [[t for t in all_ if near_(t)] for all_ in (ship, rest)]
    names = {t.name for all_ in kept for t in all_}
    for t in {t.name: t for t in [*ship, *rest]}.values():
        if t.name not in names:
            bpy.data.objects.remove(t)
    for o in [o for o in LIT if (o.matrix_world.translation - at).length > far]:
        LIT.remove(o), bpy.data.objects.remove(o)
    for m in [m for m in bpy.data.meshes if not m.users]:
        bpy.data.meshes.remove(m)
    gc.collect(), ctypes.CDLL("libc.so.6").malloc_trim(0)
    with open("/proc/self/statm") as f:
        print(f"KESTREL kept {len(names)} things and {len(LIT)} lamps; {int(f.read().split()[1]) * 4096 / 2 ** 20:.0f} MB in use, {resource.getrusage(resource.RUSAGE_SELF).ru_maxrss / 1024:.0f} at most so far", flush=True)
    return kept


def in_line():
    """One final at a time over all who draw, as wait_for_a_place has it; but whoever only looks every two seconds whether the place is free can wait for an hour."""
    import fcntl, time
    while True:
        f = open("out/draw/slot0", "w")
        fcntl.flock(f, fcntl.LOCK_EX)
        if not os.path.exists("out/draw/pause"):
            return f
        f.close()
        time.sleep(3)


def shows(name, title, idea, ship, rest, looks, measures):
    """looks: {name: dict for picture()}. LOOK says which one; SEEN="far;side;..." as drafts beside each other."""
    import ship_drawing
    ship_drawing.wait_for_a_place = in_line
    game_sky(0.9)
    for which in (os.environ.get("SEEN") or os.environ.get("LOOK") or "far").split(";"):
        q = dict(side=False, title=title, idea=idea, length=2000, measures=measures, samples=64, sun=(-36, 32))
        q.update(looks[which])
        within = q.pop("within", None)
        if within and not os.environ.get("SEEN"):
            ship, rest = clear_away(ship, rest, *within)
        if os.environ.get("SEEN"):
            q.update(notes=(), idea="", title="", measures=" ")
        kit.picture(f"out/draw/kestrel/{name}_{which}", ship, rest, **q)
