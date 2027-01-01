"""What the three variants of the Petrel share: hulls through cross-sections, slabs of armour that lie on them, compartments, turrets, windows, engines, the fighter beside her; and a way to look at a draft from many sides in one run.
Light grey is "paint", middle grey "dark", blue "orange", the orange line "heat", window light "red": only four paints of ship_drawing.py wear plates."""
import json
import math
import os
import random
import sys
sys.path[:0] = ["tools/draw", "tools/space"]
import bmesh
import numpy as np
from mathutils import Matrix, Vector
from ship_drawing import *
import ship_drawing
from facets import cage, thing, chamfered
from flowing import bent, rows_through, rounded_creases, painted_faces, louvres, slots, jets, outline, lip, well
from detail import Skin, antenna
from shapes import NUMBER, joined

LIGHT, MIDDLE, LOWER, BLUE, LINE, PANE = "paint", "dark", "metal", "orange", "heat", "red"
COLOURS = {"paint": ((0.285, 0.295, 0.305), 0.25, 0.42, 0), "dark": ((0.125, 0.133, 0.145), 0.25, 0.44, 0), "metal": ((0.046, 0.049, 0.055), 0.25, 0.48, 0), "orange": ((0.034, 0.066, 0.140), 0.28, 0.38, 0),
           "heat": ((0.34, 0.066, 0.010), 0.1, 0.45, 0), "red": ((1.0, 0.80, 0.56), 0, 1, 4.0), "glow": ((0.36, 0.62, 1.0), 0, 1, 9), "bay": ((0.030, 0.031, 0.034), 0.2, 0.7, 0), "rubber": ((0.022, 0.023, 0.026), 0.1, 0.6, 0),
           "duct": ((0.13, 0.13, 0.135), 0.7, 0.45, 0), "steel": ((0.30, 0.31, 0.32), 0.9, 0.38, 0), "copper": ((0.34, 0.17, 0.09), 0.9, 0.45, 0), "edge": ((0.40, 0.41, 0.42), 0.3, 0.40, 0), "blanket": ((0.90, 0.82, 0.68), 0, 1, 1.5)}


def both(things):
    return [q for t in things for q in (t, mirrored(t))]


def prism_y(points, lo=-40, hi=40, what="metal"):
    """points: (x, z) from above"""
    return loft([[(x, y, z) for x, z in points] for y in (lo, hi)], what)


def prism_x(points, lo=-60, hi=60, what="metal"):
    """points: (z, y) from the side"""
    return loft([[(x, y, z) for z, y in points] for x in (lo, hi)], what)


def grown(line, d):
    """Half a cross-section, d farther out everywhere."""
    p = [Vector(q[:2]) for q in line]
    n = []
    for a, b in zip(p, p[1:]):
        t = (b - a).normalized()
        n.append(Vector((-t.y, t.x)))                          # from the top outwards and down: left of the way is out
    out = [p[0] + n[0] * d]
    for i in range(1, len(p) - 1):
        m = (n[i - 1] + n[i]).normalized()
        out.append(p[i] + m * (d / max(m.dot(n[i]), 0.5)))
    out.append(p[-1] + n[-1] * d)
    out[0].x = out[-1].x = 0
    return [tuple(q) for q in out]


def hull(rows, stuff, out=0.0, soft=0.12, crease=0.0, caps=0.0):
    """rows: (z, half a cross-section from the top to the keel). caps: the first and last row that much farther out too."""
    r = [(z, grown(line, out) if out else line) for z, line in rows]
    if caps:
        r[0], r[-1] = (r[0][0] - caps, r[0][1]), (r[-1][0] + caps, r[-1][1])
    b = cage(rows_through(bent(r, soft), 12)[0])
    painted_faces(b, stuff)
    if crease:
        rounded_creases(b, crease, 8, 2)
    return thing(b)


def chamfer(t, width, tone=None, least=76):
    """The sharp edges of a slab are cut, in a tone of their own."""
    b = bmesh.new()
    b.from_mesh(t.data)
    bmesh.ops.remove_doubles(b, verts=b.verts, dist=2e-3)
    bmesh.ops.dissolve_limit(b, angle_limit=math.radians(0.6), verts=b.verts, edges=b.edges, delimit={"MATERIAL"})
    edges = [e for e in b.edges if len(e.link_faces) == 2 and e.calc_face_angle(0) > math.radians(least) and e.is_convex]
    bmesh.ops.bevel(b, geom=edges, offset=width, offset_type="OFFSET", segments=1, profile=0.5, affect="EDGES", clamp_overlap=True, material=NUMBER[tone] if tone else -1)
    b.to_mesh(t.data)
    b.free()
    return t


def sym(points):
    """A plan across the middle: these points of its right side, from ahead to behind, and their mirror image."""
    return [*points, *[(-x, z) for x, z in reversed(points) if x > 1e-6]]


def slab(rows, out, plan, low=None, stuff=LIGHT, edge=0.30, tone=None, hi=40, caps=0.0):
    """A plate of armour on the right side: the hull `out` farther out, within `plan` (x, z) and above `low` (a height, or a line (z, y) from the side)."""
    t = hull(rows, stuff, out, caps=caps)
    lo = low if isinstance(low, (int, float)) else -40
    cut(t, prism_y(plan, lo, hi, stuff), "INTERSECT")
    if isinstance(low, (list, tuple)):
        z0, z1 = low[0][0] - 50, low[-1][0] + 50
        cut(t, prism_x([(z0, low[0][1]), *low, (z1, low[-1][1]), (z1, -60), (z0, -60)], what=stuff))
    return fronts(chamfer(t, edge, tone), tone) if edge else t


def fronts(t, tone):
    """The step ahead of a slab is of its second tone."""
    for p in t.data.polygons:
        if tone and p.normal.z < -0.6:
            p.material_index = NUMBER[tone]
    return t


def bow_plate(rows, stuff=MIDDLE, out=0.9, ahead=0.9, behind=1.6):
    """What closes the bow: one plate across all of its section, in which the mouth of the gun is."""
    z, line = rows[0]
    half = grown(line, out)
    ring = half + [(-x, y) for x, y in reversed(half) if x > 1e-6]
    small = [(x * 0.90, y * 0.84 - 0.1) for x, y in ring]
    return chamfer(loft([[(x, y, q) for x, y in r] for r, q in ((small, z - ahead), (ring, z - ahead + 1.1), (ring, z + behind))], stuff), 0.10, None, 25)


def swap(things, a, b):
    """What is of a becomes b."""
    for t in things:
        for p in t.data.polygons:
            if p.material_index == NUMBER[a]:
                p.material_index = NUMBER[b]
    return things


def looks(path, ship, ships_own=None, **more):
    """Draws it; with PETREL_VIEWS="-45,20;145,20;..." only from there, each a picture of its own. ships_own: what counts for the size that is written down."""
    own = ships_own or ship
    p = np.array([(t.matrix_world @ v.co)[:] for t in own for v in t.data.vertices])
    size = [round(float(x), 1) if x < 10 else round(float(x)) for x in p.max(axis=0) - p.min(axis=0)]
    real = json.dump
    def dump(o, f, **k):
        if isinstance(o, dict) and "size" in o:
            o["size"] = size
        real(o, f, **k)
    json.dump = dump
    print("SIZE", size, "width/length %.2f height/length %.2f" % (size[0] / size[2], size[1] / size[2]))
    more.setdefault("paints", COLOURS)
    more.setdefault("length", 150)
    more.setdefault("plates", 1.7)
    views = os.environ.get("PETREL_VIEWS")
    if os.environ.get("VKPLAY_VIEW") and not views:                     # from behind: the same ship, without words
        more["notes"], more["idea"] = (), ""
    if not views:
        return draw(path, ship, **more)
    for i, v in enumerate(views.split(";")):
        os.environ["VKPLAY_VIEW"] = v
        up = float(v.split(",")[1])
        q = dict(more, notes=(), idea="", title="")
        if up < -5:
            q["sun"] = (-28, -35)
        draw(f"{path}_v{i}", ship, **q)


# ---------------------------------------------------------------- what stands on her. Frames m: y out of the skin, z back along the ship (Skin.hit)
AHEAD = (0, 0, 1)


def down(skin, x, z):
    return skin.hit((x, 90, z), (0, -1, 0), AHEAD)


def up(skin, x, z):
    return skin.hit((x, -90, z), (0, 1, 0), AHEAD)


def beside(skin, s, y, z):
    return skin.hit((s * 90, y, z), (-s, 0, 0), AHEAD)


def shut(m, w, l, stuff=LIGHT, corner=0.9, leaves=True):
    """A compartment that is shut: (hole, what lies in it). Its doors are flush."""
    p = outline(w, l, corner)
    m = m @ Matrix.Translation((0, 0.05, 0))                             # no facet is quite flat over ten metres
    out = [lip(m, p, 0.16, 0.03, MIDDLE if stuff != MIDDLE else LOWER), moved(loft([[(x * (1 - 0.14 / w), y, z * (1 - 0.14 / l)) for x, z in p] for y in (-0.30, 0.0)], stuff), m)]
    if leaves:
        out.append(moved(box((0, 0.004, 0), (0.09, 0.02, l - 0.2), "gap"), m))
    for z in (-l * 0.36, l * 0.36):                                      # what locks them
        out.append(moved(box((0, 0.01, z), (0.55, 0.03, 0.34), MIDDLE, 0.01), m))
    return [well(m, p, 0.35, 0.3)], out


def turret(m, turn=0.0, stuff=LIGHT):
    """A housing with two barrels, 4.4 m wide, on a ring: what rides in the compartments."""
    flat = lambda w, l, c, y, z=0.0: [(x, y, q + z) for x, q in outline(w, l, c)]
    rise = Matrix.Rotation(-math.pi / 2, 4, "X")
    t = [moved(lathe([(0, -0.6), (2.15, -0.6), (2.15, 0.25), (2.3, 0.30), (2.3, 0.62), (0, 0.62)], 40, (0, 0, 0), "duct"), rise)]
    house = loft([flat(4.0, 5.2, 1.1, 0.62), flat(4.4, 5.8, 1.2, 1.0), flat(4.4, 5.8, 1.2, 1.55), flat(3.0, 4.0, 0.8, 2.65, 0.5)], stuff)
    cut(house, box((0, 1.65, -2.6), (2.6, 0.95, 1.8), "gap"))
    t.append(chamfer(house, 0.08, None, 30))
    for s in (1, -1):
        t.append(lathe([(0, -2.2), (0.30, -2.2), (0.34, -2.3), (0.34, -4.0), (0.22, -4.15), (0.17, -4.2), (0.16, -7.6), (0.21, -7.65), (0.21, -8.5), (0.12, -8.5), (0.12, -8.2), (0, -8.2)], 20, (s * 0.72, 1.68, 0), "duct"))
        t.append(box((s * 1.72, 1.35, 0.6), (0.9, 0.5, 2.2), MIDDLE, 0.08))
    t.append(box((0, 2.72, 1.1), (0.9, 0.22, 1.1), MIDDLE, 0.06))
    return [moved(q, m @ Matrix.Rotation(math.radians(turn), 4, "Y")) for q in t]


def opened(m, turn=0.0, w=7.0, l=10.0, stuff=LIGHT, deep=3.4):
    """The same compartment with its turret risen out of it, and light inside."""
    p = outline(w, l, 0.9)
    out = [lip(m, p, 0.18, 0.04, MIDDLE), *turret(m @ Matrix.Translation((0, 0.35, 0)), turn, stuff)]
    out.append(moved(lathe([(0, -deep), (1.5, -deep), (1.5, 0.2), (0, 0.2)], 32, (0, 0, 0), "duct"), m @ Matrix.Rotation(-math.pi / 2, 4, "X")))
    for s in (1, -1):
        out += [moved(box((s * (w / 2 - 0.08), -1.0, 0), (0.06, 0.12, l * 0.62), PANE), m)]
        out += [moved(box((s * (w / 2 - 0.12), -1.9, z), (0.24, 2.6, 0.3), "duct"), m) for z in np.linspace(-l * 0.4, l * 0.4, 6)]
        out += [moved(box((s * (w / 2 - 0.45), 0.02, 0), (0.55, 0.10, l * 0.80), MIDDLE, 0.03), m)]        # the edge of a door that has slid under the skin
    return [well(m, p, deep, 0.4)], out


def windows(skin, way, y, z0, z1, lit=0.72, pitch=1.5, seed=1, high=0.5, step=None):
    """One deck's row of windows, each a metre long, in a dark strip. way: +1 right, -1 left."""
    rng = random.Random(seed)
    out, n = [], int((z1 - z0) / pitch)
    for i in range(n):
        z = z0 + (i + 0.5) * pitch
        try:
            m = beside(skin, way, y, z)
        except RuntimeError:
            continue
        if abs(m.to_3x3() @ Vector((0, 1, 0)) @ Vector((0, 1, 0))) > 0.93:
            continue
        out.append(moved(box((0, 0.0, 0), (high + 0.30, 0.05, pitch + 0.01), "rubber"), m))
        out.append(moved(box((0, 0.02, 0), (high, 0.05, 0.78), PANE if rng.random() < lit else "gap"), m))
    return [joined(out)] if out else []


def ports(m, many=4, size=0.85, across=False):
    """Thrusters side by side in one dark pocket; each as large as a fighter's."""
    l, w = many * (size + 0.35) + 0.5, size + 0.75
    p = outline(l, w, 0.3) if across else outline(w, l, 0.3)
    holes, out = [well(m, p, 0.45, 0.3, stuff="rubber")], [lip(m, p, 0.10, 0.02, MIDDLE)]
    for i in range(many):
        d = (i - (many - 1) / 2) * (size + 0.35)
        q = m @ Matrix.Translation((d, -0.40, 0) if across else (0, -0.40, d))
        _, inside = jets(q @ Matrix.Translation((0, 0.20, 0)), size)
        for h in _:
            bpy.data.objects.remove(h)
        out.append(joined(swap(inside, "dark", "rubber")))
    return holes, out


def grilles(m, w, l, step=0.50, slant=0.0):
    holes, inside = louvres(m, w, l, step, 0.55, 0.45, slant, True, False, MIDDLE)
    return holes, [joined(inside)]


def hatch(m, w=1.1, l=2.0, stuff=MIDDLE):
    """A door for people, with a step of light beside it."""
    p = outline(w, l, 0.2)
    return [well(m, p, 0.14, 0.2)], [lip(m, p, 0.07, 0.02, MIDDLE), moved(box((0, -0.06, 0), (w - 0.08, 0.08, l - 0.08), stuff, 0.02), m), moved(box((w * 0.5 + 0.25, 0.02, 0), (0.07, 0.05, 0.5), PANE), m)]


def dock(m, r=1.5):
    """Where others dock: a round collar, as wide at all ships."""
    turned = m @ Matrix.Rotation(-math.pi / 2, 4, "X")
    return [moved(lathe([(0, -0.8), (r, -0.8), (r, 0.5), (0, 0.5)], 40, (0, 0, 0), "rubber"), turned)], \
        [moved(lathe([(r * 0.78, -0.7), (r * 1.14, -0.7), (r * 1.14, 0.05), (r * 1.06, 0.11), (r * 0.94, 0.11), (r * 0.78, -0.15)], 40, (0, 0, 0), "steel"), turned),
         moved(lathe([(0, -0.45), (r * 0.78, -0.45), (r * 0.78, -0.40), (0, -0.36)], 32, (0, 0, 0), MIDDLE), turned)]


def railing(points, high=1.1):
    """Along a line of places; a post every two metres."""
    out = [pipe([(x, y + h, z) for x, y, z in points], 0.035, "steel", 6) for h in (high, high * 0.55)]
    for a, b in zip(points, points[1:]):
        a, b = Vector(a), Vector(b)
        n = max(1, round((b - a).length / 2))
        out += [box(tuple(a.lerp(b, i / n) + Vector((0, high / 2, 0))), (0.06, high, 0.06), "steel") for i in range(n)]
    return [joined(out)]


def words(text, m, high, stuff=LIGHT, side=1, lift=0.03):
    """Letters on a skin. They run back on the left side and ahead on the right one, so that they can be read from there; on a deck (side 0) they run across."""
    import glob
    f = sorted(glob.glob("build/fonts-*/Rajdhani-Bold.ttf")) + sorted(glob.glob("../../../build/fonts-*/Rajdhani-Bold.ttf"))
    c = bpy.data.curves.new("words", "FONT")
    c.body, c.size, c.align_x, c.align_y, c.extrude = text, high * 1.45, "CENTER", "CENTER", 0.012
    if f:
        c.font = bpy.data.fonts.load(os.path.abspath(f[0]), check_existing=True)
    o = bpy.data.objects.new("words", c)
    bpy.context.scene.collection.objects.link(o)
    mesh = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    bpy.data.objects.remove(o)
    t = body([v.co[:] for v in mesh.vertices], [tuple(p.vertices) for p in mesh.polygons], stuff, outward=False)
    # letters: x along the line, y up, z to the reader
    y = Vector((0, 1, 0))
    along = {1: Vector((0, 0, -1)), -1: Vector((0, 0, 1)), 0: Vector((1, 0, 0))}[side]
    r = m.to_3x3()
    reader, x = (r @ y).normalized(), along
    x = (x - reader * reader.dot(x)).normalized()
    q = Matrix((x, reader.cross(x), reader)).transposed().to_4x4()
    q.translation = m.translation + reader * lift
    return [moved(t, q)]


def engine(x, y, w, h, z0, z1, cells=(4, 3), deep=3.2, stuff=LOWER, rim=MIDDLE, flat=0.17):
    """A block at the stern, half a width and half a height; its mouth is a grid of small hot cells far inside."""
    c = flat * min(w, h) * 2
    ring = lambda k, z, lean=0.0: [(x + a * k, y + b * k, z - lean * b / h) for a, b in chamfered(w, h, c)]
    e = loft([ring(0.94, z0), ring(1.0, z0 + 1.5), ring(1.0, z1 - 1.8), ring(0.93, z1)], stuff)
    for p in e.data.polygons:                                                   # the last metres are a collar
        if p.center.z > z1 - 1.85 and p.normal.z < 0.9:
            p.material_index = NUMBER[rim]
    cut(e, loft([ring(0.70, z1 - deep), ring(0.80, z1 - 0.6), ring(0.84, z1 + 1.0)], "duct"))
    out = [chamfer(e, 0.10, None, 50)]
    n, k = cells
    iw, ih = 0.66 * w * 2, 0.66 * h * 2
    hot = []
    for i in range(n):
        for j in range(k):
            a, b = (i + 0.5) / n - 0.5, (j + 0.5) / k - 0.5
            if abs(a) * iw + abs(b) * ih > 0.5 * (iw + ih) - 0.72 * c:
                continue
            hot.append(box((x + a * iw, y + b * ih, z1 - deep + 0.10), (0.70 * iw / n, 0.70 * ih / k, 0.14), "glow", 0.05))
    out.append(joined(hot))
    bars = [box((x + (i / n - 0.5) * iw, y, z1 - deep + 0.6), (0.16, ih * 1.06, 1.1), "duct") for i in range(1, n)] + [box((x, y + (j / k - 0.5) * ih, z1 - deep + 0.5), (iw * 1.06, 0.16, 0.9), "duct") for j in range(1, k)]
    out.append(joined(bars))
    return out


def machinery(z0, z1, half, floor, seed=3, rib=4.5, x0=0.0):
    """What fills the long trench: pipes along it, frames across, boxes, here and there a small lamp. floor: height at a place z; half: half its width there."""
    rng = random.Random(seed)
    f, h = (floor if callable(floor) else lambda z: floor), (half if callable(half) else lambda z: half)
    zs = list(np.linspace(z0, z1, max(3, int((z1 - z0) / 8))))
    out = []
    for k, r, lift, what in ((-0.72, 0.34, 0.42, "duct"), (-0.50, 0.16, 0.26, "copper"), (-0.18, 0.24, 0.34, "steel"), (0.10, 0.16, 0.26, "duct"), (0.42, 0.34, 0.42, "duct"), (0.70, 0.18, 0.28, "steel")):
        out.append(pipe([(k * h(z), f(z) + lift, z) for z in zs], r, what, 10))
    z = z0 + 1
    while z < z1 - 1:
        out.append(box((0, f(z) + 0.55, z), (2 * h(z) + 0.1, 1.1, 0.45), LOWER, 0.12))
        for s in (1, -1):
            out.append(box((s * (h(z) - 0.15), f(z) + 1.2, z), (0.5, 2.6, 0.6), LOWER, 0.1))
        if rng.random() < 0.75:                                                 # a box of machines between two frames
            l, w, t = rng.uniform(1.6, 3.0), rng.uniform(1.2, 2.4), rng.uniform(0.8, 1.7)
            x = rng.choice((-1, 1)) * rng.uniform(0.0, 0.55) * h(z)
            out.append(box((x, f(z) + 0.3 + t / 2, z + rib / 2), (w, t, l), rng.choice((MIDDLE, LOWER, "duct")), 0.14))
            out.append(box((x, f(z) + 0.34 + t, z + rib / 2), (w * 0.5, 0.12, l * 0.5), "duct", 0.03))
        if rng.random() < 0.55:
            s = rng.choice((1, -1))
            out.append(box((s * (h(z) - 0.28), f(z) + 1.9, z + 0.42), (0.10, 0.16, 0.34), "light"))
        z += rib * rng.uniform(0.85, 1.15)
    return [moved(t, Matrix.Translation((x0, 0, 0))) for t in out] if x0 else out


def ring_out(p, d):
    """A closed outline, d farther out everywhere."""
    p = [Vector(q) for q in p]
    n = len(p)
    turn = sum(p[i].x * p[(i + 1) % n].y - p[(i + 1) % n].x * p[i].y for i in range(n))
    out = []
    for i in range(n):
        a, b = (p[i] - p[i - 1]).normalized(), (p[(i + 1) % n] - p[i]).normalized()
        u, v = (Vector((a.y, -a.x)), Vector((b.y, -b.x))) if turn > 0 else (Vector((-a.y, a.x)), Vector((-b.y, b.x)))
        q = (u + v).normalized()
        out.append(tuple(p[i] + q * (d / max(q.dot(u), 0.5))))
    return out


def block(rings, out=0.0, stuff=LOWER):
    """A body beside the middle, through closed cross-sections [(z, [(x, y), ...])], `out` farther out."""
    return loft([[(x, y, z) for x, y in (ring_out(r, out) if out else r)] for z, r in rings], stuff)


def block_slab(rings, out, plan, low=None, stuff=LIGHT, edge=0.28, tone=MIDDLE, hi=40):
    t = block(rings, out, stuff)
    lo = low if isinstance(low, (int, float)) else -40
    cut(t, prism_y(plan, lo, hi, stuff), "INTERSECT")
    if isinstance(low, (list, tuple)):
        cut(t, prism_x([(low[0][0] - 50, low[0][1]), *low, (low[-1][0] + 50, low[-1][1]), (low[-1][0] + 50, -60), (low[0][0] - 50, -60)], what=stuff))
    return fronts(chamfer(t, edge, tone), tone) if edge else t


def fighter(at, turn=0.0, lean=0.0, scale=1.0):
    """26 m long, flat and dark: only there to compare."""
    R = ((-13, 0.8, 0.5, 1.7, 0.0, -0.4, 1.0, -0.8), (-7, 1.1, 1.5, 3.0, 0.3, -0.5, 1.8, -1.3), (1, 1.3, 1.9, 6.4, 0.4, -0.4, 2.4, -1.5), (8, 1.2, 1.7, 7.4, 0.4, -0.3, 2.4, -1.4), (11.5, 1.1, 1.4, 5.0, 0.3, -0.3, 2.2, -1.1))
    g = hull([(z, [(0, t), (a, t), (w, m), (w, n), (c, b), (0, b)]) for z, a, t, w, m, n, c, b in R], LOWER, soft=0.05)
    out = [g, box((0, 1.62, -5.4), (1.5, 0.75, 3.2), "glass", 0.3)]
    for s in (1, -1):
        out.append(loft([[(s * 2.6 + a, 0.3 + b, z) for a, b in chamfered(1.25 * k, 0.95 * k, 0.4)] for z, k in ((6, 0.8), (8, 1.0), (13, 0.9))], LOWER))
        out.append(loft([[(s * 2.6 + a, 0.3 + b, z) for a, b in chamfered(0.9, 0.65, 0.3)] for z in (12.9, 13.06)], "glow"))
    m = Matrix.Translation(at) @ Matrix.Rotation(math.radians(turn), 4, "Y") @ Matrix.Rotation(math.radians(lean), 4, "Z") @ Matrix.Scale(scale, 4)
    return [moved(t, m) for t in out]


def take_out(t, tools):
    """t without the tools, one after the other. A thing of 50,000 cubic metres is not measured to the litre, so its volume is asked less strictly than in `cut`."""
    from shapes import flat, volume
    for h in tools:
        flat(t), flat(h)
        size, room = volume(t.data), volume(h.data)
        for nudge in (0, 0.004, 0.011):
            h.data.transform(Matrix.Translation((0.5 * nudge, 0.7 * nudge, nudge)))
            m = t.modifiers.new("cut", "BOOLEAN")
            m.operation, m.solver, m.object, m.use_self = "DIFFERENCE", "EXACT", h, True
            mesh = bpy.data.meshes.new_from_object(t.evaluated_get(bpy.context.evaluated_depsgraph_get()))
            t.modifiers.clear()
            now = volume(mesh) if len(mesh.polygons) else -1
            if size - 1.1 * room - 2e-4 * size <= now <= size + 2e-4 * size:
                t.data = mesh
                break
        else:
            print("NOTE not cut", tuple(round(x, 1) for x in h.data.vertices[0].co), round(size), round(room, 1), round(now))


class Ship:
    """Collects what is there and what is to be cut, and cuts once."""

    def __init__(self):
        self.things, self.holes = [], []

    def add(self, *things):
        for t in things:
            self.things += t if isinstance(t, (list, tuple)) else [t]
        return self

    def sink(self, pair):
        """(holes, what lies in them)"""
        self.holes += pair[0]
        self.things += pair[1]
        return self

    def cut_into(self, bodies):
        """Every hole out of each body whose box it touches."""
        box_of = lambda t: (np.array([v.co[:] for v in t.data.vertices]).min(axis=0), np.array([v.co[:] for v in t.data.vertices]).max(axis=0))
        for b in bodies:
            lo, hi = box_of(b)
            mine = []
            for h in self.holes:
                a, e = box_of(h)
                if (a < hi).all() and (e > lo).all():
                    mine.append(h)
            take_out(b, mine)
        for h in self.holes:
            bpy.data.objects.remove(h)
        self.holes = []
        return self


def bridge(y, z, w=11.0, l=20.0, h=4.9, nose=4.6, run=6.5, stuff=LIGHT, roof=LIGHT, lit="blanket"):
    """The front of the raised back: a low house of two decks, narrow ahead, with one band of panes a metre high below the edge of its roof. y, z: its foot and its front there; w, l: as large as it is below; nose: how wide it is ahead; run: how
    long its slanted cheeks are."""
    def at(g, y_, back=0.0):                                                     # g: so much larger on all sides
        n, v = nose / 2 + 0.55 * g, w / 2 + g
        return [(-n, y_, z - g + back), (n, y_, z - g + back), (v, y_, z + run - 0.3 * g + back), (v, y_, z + l), (-v, y_, z + l), (-v, y_, z + run - 0.3 * g + back)]
    low = loft([at(1.9, y - 1.6), at(0, y + 0.52 * h)], stuff)
    band = loft([at(-0.35, y + 0.5 * h), at(-0.60, y + 0.52 * h + 1.2)], "rubber")
    top = loft([at(0.30, y + 0.52 * h + 1.02), at(0.30, y + 0.52 * h + 1.34), at(-1.5, y + h, 1.6)], roof)
    out = [chamfer(low, 0.12, None, 40), band, chamfer(top, 0.10, None, 40)]
    p = [Vector((q[0], q[2])) for q in at(-0.475, 0)]
    glass = []
    for a, b, m in ((p[0], p[1], 0.1), (p[1], p[2], 0.1), (p[5], p[0], 0.1), (p[2], p[2] + Vector((0, 6)), 0.1), (p[5], p[5] + Vector((0, 6)), 0.1)):
        e = b - a
        out_ = Vector((e.y, -e.x)).normalized()
        if out_.dot((a + b) / 2 - Vector((0, z + l / 2))) < 0:
            out_ = -out_
        n = max(1, int((e.length - m) / 1.18))
        for k in range(n):
            q = a + e * ((k + 0.5) / n)
            r = Matrix.Rotation(-math.atan2(e.y, e.x), 4, "Y")
            glass.append(moved(box((0, 0, 0), (0.96, 0.72, 0.10), lit), Matrix.Translation((q.x + out_.x * 0.03, y + 0.52 * h + 0.52, q.y + out_.y * 0.03)) @ r))
    return out + [joined(glass)]


def stripe(rows, out, plan, low=None, stuff=LINE):
    """A line of paint on a slab: the same slab a few centimetres farther out, and only within `plan`."""
    return slab(rows, out + 0.035, plan, low, stuff, 0)


def mast(x, y, z, high=3.2):
    """Ears of the ship: two blades and a low dome behind the bridge."""
    m = Matrix.Translation((x, y, z))
    return [moved(lathe([(0, 0), (1.3, 0), (1.3, 0.5), (1.15, 0.9), (0.7, 1.25), (0, 1.4)], 28, (0, 0, 0), MIDDLE), m @ Matrix.Rotation(-math.pi / 2, 4, "X"))] + \
        [q for dx, dz, k in ((-0.9, 2.4, 1.0), (0.9, 2.4, 1.0), (0, 3.6, 0.7)) for q in swap(antenna(m @ Matrix.Translation((dx, 0, dz)), high * k, high * k * 0.35), "rubber", LOWER)]


def bay(s, x, y, z, w=12.0, h=4.2, deep=9.0):
    """The boat bay: a lit room in the side, and a boat of eight metres in it. x: how far out the skin lies there."""
    inner = lambda d: [(s * (x + d), y + b, z + a) for a, b in chamfered(w / 2, h / 2, 0.7)]
    hole = [loft([inner(-deep), inner(3.0)], "bay")]
    back = loft([inner(-deep - 0.2), inner(-deep + 0.02)], MIDDLE)
    out = [back]
    frame_ = loft([[(s * (x + d), y + b, z + a) for a, b in chamfered(w / 2 + 0.5, h / 2 + 0.5, 0.9)] for d in (-5.0, 0.10)], MIDDLE)
    cut(frame_, loft([[(s * (x + d), y + b, z + a) for a, b in chamfered(w / 2, h / 2, 0.7)] for d in (-6, 3)], MIDDLE))
    out.append(frame_)
    for q in (-0.30, 0.0, 0.30):
        out.append(box((s * (x - deep * 0.45), y + h / 2 - 0.10, z + q * w), (deep * 0.7, 0.10, 0.22), PANE))
        LAMPS.append((Vector((s * (x - deep * 0.45), y + h / 2 - 0.3, z + q * w)), Vector((s * 0.15, -1, 0)), 7.5))
    for q in np.linspace(-0.44, 0.44, 6):
        out.append(box((s * (x - deep + 0.25), y, z + q * w), (0.3, h, 0.35), "duct"))
    # the boat: a blunt box with a slanted face, its bow to the door
    B = ((-3.8, 0.7, 0.75), (-2.9, 1.15, 1.05), (2.6, 1.2, 1.1), (3.4, 0.95, 0.9))
    b = loft([[(a, c, q) for a, c in chamfered(u, v, 0.4)] for q, u, v in B], LIGHT)
    m = Matrix.Translation((s * (x - 4.6), y - h / 2 + 1.45, z)) @ Matrix.Rotation(-s * math.pi / 2, 4, "Y")
    out += [moved(b, m), moved(box((0, 0.52, -3.2), (1.5, 0.5, 0.9), "glass", 0.1), m), moved(box((0, 0.0, 0.4), (2.46, 0.36, 2.2), LINE, 0.02), m), moved(box((0, -1.25, 0), (1.7, 0.4, 5.0), "duct"), m)]
    return hole, out


def slot_bow(z, y, w=6.4, h=0.85, face=None, lamps=True):
    """The mouth of the long gun: a slot in the bow, a lip of steel, darkness. At both its ends a white lamp, as on the Harrier. z: where the bow ends."""
    p = chamfered(w / 2, h / 2, 0.16, 0, y)
    hole = [loft([[(a * k, y + (b - y) * k, zz) for a, b in p] for zz, k in ((z + 7, 0.9), (z - 2, 1.0))], "gap")]
    lip_ = loft([[(a, b, zz) for a, b in chamfered(w / 2 + 0.28, h / 2 + 0.28, 0.3, 0, y)] for zz in (z + 0.4, z - 0.16)], "duct")
    cut(lip_, loft([[(a, b, zz) for a, b in p] for zz in (z + 2, z - 2)], "gap"))
    out = [lip_]
    if lamps:
        for s in (1, -1):
            out.append(box((s * (w / 2 + 1.0), y, z - 0.04), (0.9, 0.26, 0.16), "light", 0.04))
            LAMPS.append((Vector((s * (w / 2 + 1.0), y, z - 0.6)), Vector((0, -0.25, 1)), 4.0))
    return hole, out
