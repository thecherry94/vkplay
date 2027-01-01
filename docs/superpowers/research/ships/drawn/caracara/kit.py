"""What the variants of the Caracara share."""
import os
import sys
sys.path[:0] = ["tools/draw", "tools/space"]
import bmesh
import json
import math
from ship_drawing import *
from ship_drawing import box_mean
import ship_drawing
from facets import cage, thing, chamfered
from flowing import bent, rows_through, rounded_creases, painted_faces, louvres, outline, lip, well, Curve
from detail import Skin
from mathutils import Matrix, Vector

# bone, soot, the older paint of the freighter (`dark`), light behind windows (`helmet`), warm light in a hall (`red` is a lamp)
PAINT = {"dark": ((0.066, 0.083, 0.080), 0.2, 0.52, 0), "helmet": ((1.0, 0.74, 0.44), 0, 1, 3.2), "metal": ((0.040, 0.040, 0.041), 0.25, 0.48, 0), "bay": ((0.020, 0.020, 0.021), 0.1, 0.7, 0), "seat": ((0.085, 0.083, 0.080), 0.5, 0.5, 0), "edge": ((0.16, 0.155, 0.145), 0.6, 0.42, 0)}
METRES = 60.0
of_all = ship_drawing.material


def material(name, colour, metal, rough, shines):
    m = of_all(name, colour, metal, rough, shines)
    for n in m.node_tree.nodes:
        if n.type == "TEX_IMAGE":
            n.image = bpy.data.images.load(os.path.abspath("out/draw/caracara/plates.png"), check_existing=True)
            n.image.colorspace_settings.name = "Non-Color"
    if name == "paint":
        worn(m)
    return m


def worn(m):
    """At a few edges the bone colour is off, and the paint that the freighter had shows."""
    n, l = m.node_tree.nodes, m.node_tree.links
    p = next(q for q in n if q.type == "BSDF_PRINCIPLED")
    colour = p.inputs["Base Color"].links[0].from_socket
    edge, flat_, dot = n.new("ShaderNodeBevel"), n.new("ShaderNodeNewGeometry"), n.new("ShaderNodeVectorMath")
    edge.samples, edge.inputs["Radius"].default_value, dot.operation = 8, 0.9, "DOT_PRODUCT"
    l.new(edge.outputs[0], dot.inputs[0]), l.new(flat_.outputs["True Normal"], dot.inputs[1])
    near = n.new("ShaderNodeMapRange")
    for i, v in enumerate((0.998, 0.975, 0.0, 1.0)):
        near.inputs[i + 1].default_value = v
    l.new(dot.outputs["Value"], near.inputs[0])
    spots, some, both_ = n.new("ShaderNodeTexNoise"), n.new("ShaderNodeMapRange"), n.new("ShaderNodeMath")
    spots.inputs["Scale"].default_value, spots.inputs["Detail"].default_value = 0.22, 7
    for i, v in enumerate((0.53, 0.56, 0.0, 0.85)):
        some.inputs[i + 1].default_value = v
    l.new(flat_.outputs["Position"], spots.inputs["Vector"]), l.new(spots.outputs[0], some.inputs[0])
    both_.operation = "MULTIPLY"
    l.new(near.outputs[0], both_.inputs[0]), l.new(some.outputs[0], both_.inputs[1])
    mix = n.new("ShaderNodeMix")
    mix.data_type = "RGBA"
    rgb = [q for q in mix.inputs if q.type == "RGBA"]
    l.new(both_.outputs[0], mix.inputs[0]), l.new(colour, rgb[0])
    rgb[1].default_value = (*PAINT["dark"][0], 1)
    l.new([q for q in mix.outputs if q.type == "RGBA"][0], p.inputs["Base Color"])


ship_drawing.material = material


def rounded_creases(b, width, least=10.0, segments=2):
    """As in flowing.py, but what becomes round keeps the paint of the face beside it."""
    edges = [e for e in b.edges if len(e.link_faces) == 2 and e.calc_face_angle(0) > math.radians(least)]
    if edges:
        bmesh.ops.bevel(b, geom=edges + list({v for e in edges for v in e.verts}), offset=width, offset_type="OFFSET", segments=segments, profile=0.5, affect="EDGES", clamp_overlap=True, loop_slide=True, material=-1)
    return b


SIZE = []
dump = json.dump
json.dump = lambda d, f: dump({**d, "size": SIZE or d["size"]}, f)


sky_of_all = ship_drawing.sky


def sky(seed):
    """The game's sky, without the moon and the two rocks that would lie behind words and beside the fighter."""
    a = sky_of_all(seed)
    if seed == 2 and a.shape[:2] == (1080, 1920):
        for x0, x1, y0, y1, dx, dy in ((1560, 1760, 370, 530, 0, -215), (1195, 1430, 690, 990, -290, 0)):
            y, x = np.mgrid[y0:y1, x0:x1]
            k = np.clip(np.minimum(np.minimum(x - x0, x1 - 1 - x), np.minimum(y - y0, y1 - 1 - y)) / 22, 0, 1)[..., None]
            from_ = a[y0 + dy:y1 + dy, x0 + dx:x1 + dx]
            left, right = np.median(a[y0:y1, x0 - 10:x0], axis=(0, 1)), np.median(a[y0:y1, x1:x1 + 10], axis=(0, 1))
            w = ((x - x0) / (x1 - x0))[..., None]
            soft = box_mean(from_, 12)
            a[y0:y1, x0:x1] = a[y0:y1, x0:x1] * (1 - k) + np.maximum(left * (1 - w) + right * w + from_ - soft, 0) * k
    return a


ship_drawing.sky = sky


def measured(things):
    """What the ship measures, in whole metres, without what flies beside it."""
    v = np.array([(t.matrix_world @ p.co)[:] for t in things for p in t.data.vertices])
    v[:, 1] = np.minimum(v[:, 1], 14.5)                             # without the mast
    SIZE[:] = [round(float(q)) for q in v.max(axis=0) - v.min(axis=0)]
    print("MEASURES", SIZE, v.min(axis=0), v.max(axis=0))


def both(things):
    return [q for t in things for q in (t, mirrored(t))]


def grown(line, d):
    """Half a cross-section (from the top in the middle outwards to the bottom in the middle), thicker by d."""
    if not d:
        return list(line)
    p = [Vector((x, y)) for x, y in line]
    def off(a, b):
        t = (b - a).normalized()
        n = Vector((-t.y, t.x))                                     # outwards: the line runs clockwise on the right side
        return a + n * d, t
    sides = [off(a, b) for a, b in zip(p, p[1:]) if (b - a).length > 1e-6]
    out = [Vector((0, p[0].y + d))]
    for (a, t), (b, u) in zip(sides, sides[1:]):
        c = t.x * u.y - t.y * u.x
        out.append(a + t * (((b - a).x * u.y - (b - a).y * u.x) / c) if abs(c) > 1e-4 else b)
    return [(max(q.x, 0), q.y) for q in out] + [(0, p[-1].y - d)]


def section(a, t, s, u, w, m, n, c, b):
    """Half a section: deck to a at t, slope to (s, u), shoulder to (w, m), side down to n, belly in to (c, b)."""
    return [(0, t), (a, t), (s, u), (w, m), (w, n), (c, b), (0, b)]


def rows_of(table, d=0.0):
    return [(z, grown(section(*r), d)) for z, *r in table]


def hull(rows, stuff, soft=0.25, step=6.0, crease=0.16, least=7):
    b = cage(rows_through(bent(rows, soft), step)[0] if soft else rows)
    painted_faces(b, stuff)
    if crease:
        rounded_creases(b, crease, least, 2)
    return thing(b)


def ring_at(rows, z, d=0.0):
    """The whole outline at z, clockwise."""
    for (a, p), (e, q) in zip(rows, rows[1:]):
        if a <= z <= e:
            k = (z - a) / (e - a)
            line = grown([(x + (i - x) * k, y + (j - y) * k) for (x, y), (i, j) in zip(p, q)], d)
            return line + [(-x, y) for x, y in line[-2:0:-1]]
    raise ValueError(z)


def frame(rows, z, wide=0.8, d=0.5, stuff="metal"):
    """A frame of the ship that stands out of its skin."""
    return loft([[(x, y, z - wide / 2) for x, y in ring_at(rows, z, d)], [(x, y, z + wide / 2) for x, y in ring_at(rows, z, d)]], stuff)


def prism_y(points, lo=-40, hi=15, what="metal"):
    """points: (x, z) or (x, z, how far back it leans for each metre up) from above"""
    return loft([[(q[0], y, q[1] + (q[2] * y if len(q) > 2 else 0)) for q in points] for y in (lo, hi)], what)


def prism_x(points, lo=-60, hi=60, what="metal"):
    return loft([[(x, y, z) for z, y in points] for x in (lo, hi)], what)


def prism_z(points, lo=-90, hi=90, what="metal"):
    return loft([[(x, y, z) for x, y in points] for z in (lo, hi)], what)


def only(t, tool):
    return cut(t, tool, "INTERSECT")


def solid(rings, stuff="metal", crease=0.16, least=7):
    """Between outlines [(x, y, z), ...], with edges that are a little round."""
    t = loft(rings, stuff)
    b = bmesh.new(); b.from_mesh(t.data); rounded_creases(b, crease, least, 2); b.to_mesh(t.data); b.free()
    return t


def block(x, y, rings, stuff="metal", crease=0.16):
    """rings: (z, half width, half height, corner, dx, dy)"""
    t = loft([[(x + (r[4] if len(r) > 4 else 0) + a, y + (r[5] if len(r) > 5 else 0) + c, r[0]) for a, c in chamfered(r[1], r[2], r[3])] for r in rings], stuff)
    if crease:
        b = bmesh.new(); b.from_mesh(t.data); rounded_creases(b, crease, 12, 2); b.to_mesh(t.data); b.free()
    return t


def looks(path, ship, size=None, **more):
    """Draws it; with LOOKS="-45,20;145,20;..." only from there, each a picture of its own."""
    global SIZE
    if size:
        SIZE[:] = size
    more["paints"] = {**PAINT, **more.get("paints", {})}
    more.setdefault("plates", METRES / 16)
    views = os.environ.get("LOOKS")
    if not views:
        return draw(path + ("_draft" if os.environ.get("VKPLAY_DRAFT") else ""), ship, **more)
    for i, v in enumerate(views.split(";")):
        os.environ["VKPLAY_VIEW"] = v
        up = float(v.split(",")[1])
        q = dict(more, notes=(), idea="", title="")
        if up < -5:
            q["sun"] = (-28, -35)
        draw(f"{path}_v{i}", ship, **q)


# ---------------------------------------------------------------- what is on it, all in true metres. A picture of the whole ship has about seven pixels for a metre
import random
DICE = random.Random(5)


def at(m, x=0.0, y=0.0, z=0.0):
    return m @ Matrix.Translation((x, y, z))


def lid(m, w, l, c=0.5, leaves=1, stuff="paint", rim="bay", gap=0.20, along=False):
    """A door that lies flush in a gap of its own. Returns (what is cut, what lies in it)."""
    out = []
    n = leaves
    for i in range(n):
        if along:                                                    # leaves one behind the other
            q = outline(w - 2 * gap, (l - (n + 1) * gap) / n, c, 0, (i - (n - 1) / 2) * (l - gap) / n)
        else:
            q = outline((w - (n + 1) * gap) / n, l - 2 * gap, c, (i - (n - 1) / 2) * (w - gap) / n, 0)
        out.append(moved(loft([[(x, y, z) for x, z in q] for y in (-0.7, -0.02)], stuff), m))
    return [well(m, outline(w, l, c + gap * 0.6), 0.6, stuff=rim)], out


def turret(m, w=7.0, l=7.8, stuff="paint"):
    """The compartment of a turret: an eight-cornered lid in two halves in a rim of steel."""
    p = outline(w, l, 0.26 * w)
    h = [well(m, p, 0.7, stuff="bay")]
    out = [lip(m, p, 0.22, 0.08, "metal")]
    for s in (1, -1):
        half = [(0.14, -l / 2 + 0.28), (w / 2 - 0.26 * w, -l / 2 + 0.28), (w / 2 - 0.28, -l / 2 + 0.26 * w), (w / 2 - 0.28, l / 2 - 0.26 * w), (w / 2 - 0.26 * w, l / 2 - 0.28), (0.14, l / 2 - 0.28)]
        out.append(moved(loft([[(s * x, y, z) for x, z in half] for y in (-0.9, -0.03)], stuff), m))
    return h, out


def cells(m, across=2, along=4, size=2.2, pitch=2.7):
    """The lids of a launcher: one tube below each."""
    w, l = across * pitch + 0.5, along * pitch + 0.5
    m = at(m, 0, 0.25, 0)
    h = [well(m, outline(w, l, 0.5), 0.5, stuff="bay")]
    out = [lip(m, outline(w, l, 0.5), 0.3, 0.10, "metal")]
    for i in range(across):
        for k in range(along):
            x, z = (i - (across - 1) / 2) * pitch, (k - (along - 1) / 2) * pitch
            out.append(moved(loft([[(a, y, b) for a, b in outline(size, size, 0.4, x, z)] for y in (-0.7, -0.10)], "edge"), m))
            out.append(moved(box((x + 0.75, -0.06, z - 0.75), (0.25, 0.10, 0.25), "orange"), m))
    return h, out


def windows(m, n, pitch=1.9, w=0.85, h=0.42, dark=0.4):
    n = round(n * 1.25)
    """A row of them along z of the frame, as high as a man can look out; some are dark."""
    out, holes = [], [well(m, outline(h + 0.24, n * pitch + 0.1, 0.10), 0.25, stuff="bay")]
    for i in range(n):
        if DICE.random() > dark:
            out.append(moved(box((0, -0.18, (i - (n - 1) / 2) * pitch), (h, 0.06, w), "helmet"), m))
    return holes, out


def ports(m, n=3, size=0.9, pitch=1.5, along=True):
    """Small thrusters, always of the same size; only how many differs."""
    h, out = [], []
    for i in range(n):
        d = (i - (n - 1) / 2) * pitch
        q = at(m, 0 if along else d, 0, d if along else 0)
        p = outline(size, size, 0.28 * size)
        h.append(well(q, p, 0.35, stuff="bay"))
        out.append(lip(q, p, 0.13, 0.05, "duct"))
        out.append(moved(lathe([(0.0, -0.30), (0.10, -0.30), (0.26, -0.06), (0.21, -0.06), (0.0, -0.22)][::-1], 14, (0, 0, 0), "steel"), q @ Matrix.Rotation(-math.pi / 2, 4, "X")))
    return h, out


def slats(m, w, l, step=0.6, deep=0.7):
    """Where heat goes out."""
    p = outline(w, l, 0.3)
    out = [lip(m, p, 0.22, 0.06, "metal")]
    n = max(2, round(l / step))
    for i in range(n):
        out.append(moved(box((0, 0, 0), (w - 0.1, 0.07, step * 0.9), "duct"), at(m, 0, -0.28, (i + 0.5) / n * l - l / 2) @ Matrix.Rotation(0.6, 4, "X")))
    return [well(m, p, deep, stuff="bay")], out


def tank(x, y, z0, z1, r, stuff="duct", straps=3, strap="metal", sides=28):
    """A tank as freighters have them, with domed ends, and the straps that hold it."""
    d = 0.55 * r
    line = [(0.0, z0), (0.45 * r, z0 + 0.07 * r), (0.80 * r, z0 + 0.24 * r), (r, z0 + d), (r, z1 - d), (0.80 * r, z1 - 0.24 * r), (0.45 * r, z1 - 0.07 * r), (0.0, z1)]
    out = [lathe(line, sides, (x, y, 0), stuff)]
    for i in range(straps):
        z = z0 + d + (i + 0.5) / straps * (z1 - z0 - 2 * d)
        out.append(lathe([(r - 0.1, z - 0.28), (r + 0.16, z - 0.28), (r + 0.16, z + 0.28), (r - 0.1, z + 0.28)], sides, (x, y, 0), strap))
    return out


def trench(x0, y, z0, z1, seed=3, lit=True):
    """What lies between the slabs: ducts and lines that run from the bridge to the engines, boxes, beams across. x0: half its width; y(z): the deck in it."""
    d = random.Random(seed)
    out = []
    steps = [z0 + (z1 - z0) * i / 6 for i in range(7)]
    for x, r, what in ((0.0, 0.85, "duct"), (0.36 * x0, 0.34, "copper"), (0.55 * x0, 0.55, "metal"), (0.80 * x0, 0.40, "duct")):
        for s in ((1, -1) if x else (1,)):
            out.append(pipe([(s * x, y(z) + r + 0.15, z) for z in steps], r, what, 10))
    z = z0 + 3
    while z < z1 - 2:
        out.append(box((0, y(z) + 0.9, z), (2 * x0 + 0.4, 1.5, 0.9), "metal", 0.2))
        if d.random() < 0.65:
            w, l = d.uniform(1.6, 3.4), d.uniform(2.0, 4.0)
            x = d.uniform(-0.45, 0.45) * x0
            out.append(box((x, y(z) + 1.1, z + 3.6), (w, 2.2, l), "seat" if d.random() < 0.5 else "metal", 0.2))
            if lit:
                out.append(box((x + 0.2 * w, y(z) + 2.0, z + 3.6 - l / 2 - 0.02), (0.7, 0.3, 0.1), "helmet"))
        z += d.uniform(6.0, 8.5)
    return out


def engine(x, y, w, h, z, deep=5.0, vanes=3, ring=0.7, stuff="metal"):
    """One nozzle of a block: what is cut out of the block (its rear face at z), and what lies in it."""
    c = 0.5 * min(w, h)
    r = lambda k, q: [(x + a * k, y + b * k, q) for a, b in chamfered(w, h, c)]
    holes = [loft([r(0.70, z - deep), r(0.92, z - 0.25 * deep), r(1.0, z + 2)], "duct")]
    out = [loft([r(0.69, z - deep + 0.05), r(0.70, z - deep + 0.5)], "glow")]
    for i in range(vanes):
        out.append(box((x, y + ((i + 0.5) / vanes - 0.5) * 1.7 * h, z - 0.55 * deep), (1.75 * w, 0.22, 0.5 * deep), "metal"))
    return holes, out


def bridge_band(block_, skin, z_from, y, half, n, tall=1.0, pane=1.25, gap=0.22):
    """A single band of panes under the edge of a slanted face that looks ahead."""
    m = skin.hit((0, y, z_from), (0, 0, 1), (1, 0, 0))
    wide = n * (pane + gap) + gap
    cut(block_, well(m, outline(tall + 0.5, wide, 0.2), 0.4, stuff="bay"))
    out = []
    for i in range(n):
        q = at(m, 0, -0.25, (i - (n - 1) / 2) * (pane + gap))
        out.append(moved(box((0, 0, 0), (tall, 0.08, pane), "visor"), q))
        if DICE.random() < 0.55:
            out.append(moved(box((0.12 * tall, 0.06, 0), (0.30 * tall, 0.05, 0.8 * pane), "helmet"), q))
    return out


def fighter(m, k=1.0):
    """A raider of 26 m, only to compare with: a flat dark hull."""
    row = lambda z, a, t, w, e, b: (z, [(0, t), (a, t), (w, e), (w, e - 0.7), (a * 1.2, b), (0, b)])
    b = cage(bent([row(-13, 0.8, 0.5, 2.2, 0.1, -0.9), row(-4, 1.7, 2.1, 5.2, 0.4, -1.6), (4.0, [(0, 2.3), (2.0, 2.3), (8.6, 0.4), (8.6, -0.4), (2.6, -1.8), (0, -1.8)]), (11, [(0, 1.7), (2.0, 1.7), (7.6, 0.3), (7.6, -0.5), (2.6, -1.5), (0, -1.5)])], 0.2))
    painted_faces(b, "metal")
    rounded_creases(b, 0.08, 8, 2)
    t = [thing(b), box((0, 2.0, -3.2), (1.8, 1.0, 3.6), "visor", 0.35)]
    for s in (1, -1):
        t += [block(s * 4.6, 0.0, ((3, 1.2, 0.9, 0.4), (6, 1.7, 1.4, 0.6), (13, 1.5, 1.2, 0.5)), "metal", 0.08), block(s * 4.6, 0.0, ((13.02, 1.1, 0.8, 0.35), (13.08, 1.1, 0.8, 0.35)), "glow", 0)]
        t.append(box((s * 5.6, 0.85, 1.0), (1.0, 0.5, 6.0), "paint", 0.1))
    return [moved(q, m) for q in t]


class Holes:
    """What is cut into each slab, collected and cut once."""

    def __init__(self):
        self.of = {}

    def put(self, slab, both_):
        h, inside = both_
        self.of.setdefault(slab.name, (slab, []))[1].extend(h)
        return inside

    def cut(self):
        for slab, tools in self.of.values():
            cut(slab, tools)


def deck(table):
    """How high the deck in the middle is at z."""
    return lambda z: float(np.interp(z, [r[0] for r in table], [r[2] for r in table]))


def rib(outer, inner, z, wide=1.0, stuff="metal"):
    """An open frame across the ship: its outline without what lies within. outer, inner: closed outlines [(x, y), ...]"""
    t = loft([[(x, y, q) for x, y in outer] for q in (z - wide / 2, z + wide / 2)], stuff)
    return cut(t, loft([[(x, y, q) for x, y in inner] for q in (z - wide, z + wide)], stuff))


def boxed(x0, x1, y0, y1, z0, z1, stuff="bay"):
    return box(((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), (x1 - x0, y1 - y0, z1 - z0), stuff)


def hall_lamp(p, way, reach):
    """Light in a hall, without a thing that shines."""
    ship_drawing.LAMPS.append((Vector(p), Vector(way).normalized(), 4.6 * reach))


def red_edge(shell_, tool):
    """One line of red on a slab: a skin a hand thick, cut out of a copy that is a little larger."""
    return only(shell_, tool)


def parts(table, d, stuff, soft=0.25):
    return hull(rows_of(table, d), stuff, soft)


def belly(table, d, z0, z1, x0=1.4, top=-4.4, lean=0.0):
    """Armour below: dark, in two halves beside the keel."""
    return only(parts(table, d, "metal"), prism_y([(x0, z0, -lean), (60, z0, -lean), (60, z1), (x0, z1)], -20, top))


def raked(things, z0, y0, z1, y1, what="metal"):
    """The bow is cut, and leans back from (z0, y0) below to (z1, y1) above."""
    k = (z1 - z0) / (y1 - y0)
    for t in things:
        cut(t, prism_x([(-120, -20), (z0 + k * (-20 - y0), -20), (z0 + k * (20 - y0), 20), (-120, 20)], what=what))


def house_of(half, low, top, z0, z1, rise, fall, foot=5.0):
    """A low deckhouse out of flat planes: one section along the ship, cut in a slant ahead and behind. half: its roof, low: at the height 0.72 of it."""
    edge_ = foot + 0.50 * (top - foot)
    t = prism_z([(-half, top), (half, top), (low, edge_), (low, foot), (-low, foot), (-low, edge_)], z0, z1, "paint")
    cut(t, prism_x([(z0 - 9, foot), (z0, foot), (z0 + rise, top + 0.01), (z0 + rise + 0.2 * rise, top + 1.5), (z0 - 9, top + 1.5)], what="paint"))
    cut(t, prism_x([(z1 + 9, foot), (z1, foot), (z1 - fall, top + 0.01), (z1 - 1.3 * fall, top + 1.5), (z1 + 9, top + 1.5)], what="paint"))
    b = bmesh.new(); b.from_mesh(t.data); rounded_creases(b, 0.14, 7, 2); b.to_mesh(t.data); b.free()
    return t


def eyes(x, y, z, n=3, r=0.45, pitch=1.5, what="visor"):
    """Lenses in a dark slot in the bow."""
    out = [box((x, y, z), (n * pitch + 0.9, 1.5, 0.5), "bay", 0.15)]
    for i in range(n):
        q = Matrix.Translation((x + (i - (n - 1) / 2) * pitch, y, z - 0.2)) @ Matrix.Rotation(math.pi, 4, "X")
        out += [moved(lathe([(0, 0), (r, 0), (r, 0.22), (0.8 * r, 0.24), (0.76 * r, 0.1), (0, 0.1)][::-1], 20, (0, 0, 0), "duct"), q), moved(lathe([(0, 0), (0.75 * r, 0), (0.55 * r, 0.14), (0, 0.2)][::-1], 20, (0, 0, 0), what), q)]
    return out
