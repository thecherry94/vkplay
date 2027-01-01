"""What the variants of the Gnat share: a hull and its shell through few cross-sections, a canopy of flat panes, engines, doors; and ways to look at a draft from many sides in one run."""
import os
import sys
sys.path[:0] = ["tools/draw", "tools/space"]
import bmesh
import ship_drawing
from ship_drawing import *
from facets import cage, thing, chamfered
from flowing import bent, rows_through, painted_faces, louvres, slots, jets, outline, lip, well
from detail import Skin, antenna, shrunk, plane_of
from shapes import NUMBER
import cabin as room


def rounded_creases(b, width, least=10.0, segments=2):
    """As in flowing.py, but what is rounded keeps the paint of its neighbours."""
    edges = [e for e in b.edges if len(e.link_faces) == 2 and e.calc_face_angle(0) > math.radians(least)]
    if edges:
        bmesh.ops.bevel(b, geom=edges + list({v for e in edges for v in e.verts}), offset=width, offset_type="OFFSET", segments=segments, profile=0.5, affect="EDGES", clamp_overlap=True, loop_slide=True, material=-1)
    return b


_material = ship_drawing.material


def _clearer(name, *what):
    """Our glass is one surface, and a little clearer: one is to see who sits behind it."""
    m = _material(name, *what)
    if name == "glass":
        for q in m.node_tree.nodes:
            if q.type == "BSDF_TRANSPARENT":
                q.inputs[0].default_value = (0.62, 0.66, 0.70, 1)
            if q.type == "FRESNEL":
                n, l = m.node_tree.nodes, m.node_tree.links                      # the same from inside as from outside
                side, either = n.new("ShaderNodeNewGeometry"), n.new("ShaderNodeMapRange")
                either.inputs["To Min"].default_value, either.inputs["To Max"].default_value = 1.5, 1 / 1.5
                l.new(side.outputs["Backfacing"], either.inputs["Value"]), l.new(either.outputs[0], q.inputs["IOR"])
    return m


ship_drawing.material = _clearer

PAINT = {"blanket": ((0.16, 0.15, 0.11), 0, 0.9, 0), "helmet": ((0.62, 0.60, 0.54), 0, 0.35, 0), "edge": ((0.16, 0.62, 0.80), 0, 1, 4), "heat": ((1.0, 0.42, 0.08), 0, 1, 4), "gap": ((0.012, 0.012, 0.012), 0, 0.9, 0),
         "red": ((1.0, 0.05, 0.03), 0, 1, 14)}


def both(things):
    return [q for t in things for q in (t, mirrored(t))]


def prism_y(points, lo=-9, hi=9, what="metal"):
    """points: (x, z) from above"""
    return loft([[(x, y, z) for x, z in points] for y in (lo, hi)], what)


def prism_x(points, lo=-20, hi=20, what="metal"):
    """points: (z, y) from the side"""
    return loft([[(x, y, z) for z, y in points] for x in (lo, hi)], what)


def prism_z(points, lo=-20, hi=20, what="metal"):
    """points: (x, y) from ahead"""
    return loft([[(x, y, z) for x, y in points] for z in (lo, hi)], what)


def wider(rows, out):
    """The same half cross-sections (from the top in the middle outwards and down to the keel), every side moved outwards by this."""
    made = []
    for z, p in rows:
        q = [Vector(a) for a in p]
        n = [Vector((a.y - b.y, b.x - a.x)).normalized() for a, b in zip(q, q[1:])]
        new = [(0, q[0].y + out)]
        for i in range(1, len(q) - 1):
            m = (n[i - 1] + n[i]).normalized()
            v = q[i] + m * out / max(m.dot(n[i]), 0.45)
            new.append((v.x, v.y))
        made.append((z, [*new, (0, q[-1].y - out)]))
    return made


def hull(rows, stuff, soft=0.0, step=9.0, crease=0.02, least=5):
    r = rows if not soft else rows_through(bent(rows, soft), step)[0]
    b = cage(r)
    painted_faces(b, stuff)
    if crease:
        rounded_creases(b, crease, least, 2)
    return thing(b)


def block(rings, stuff="paint", crease=0.02):
    """Whole rings [(z, [(x, y), ...])], flat faces, its edges a little round."""
    b = bmesh.new()
    b.faces.layers.int.new("strip")
    t = loft([[(*q, z) if len(q) == 2 else (q[0], q[1], z + q[2]) for q in ring] for z, ring in rings], stuff)
    return eased(t, crease)


def eased(t, crease=0.02, least=12):
    b = bmesh.new()
    b.from_mesh(t.data)
    rounded_creases(b, crease, least, 2)
    b.to_mesh(t.data)
    b.free()
    return t


def within(t, tools):
    return cut(t, tools, "INTERSECT")


# ---------------------------------------------------------------- the seat

def canopy(rows, w=0.045, thick=0.05, stuff="metal", glass=lambda i, k: True, front=True, back=False):
    """rows: (z, [(0, top), (a, top), ..., (c, low)]): flat panes in a frame. glass(i, k): whether the pane behind row i in strip k is one (k = -1: the one ahead). Returns its things."""
    out = []
    def pane(corners, is_glass):
        c = [Vector(q) for q in corners]
        n = sum(((c[i] - c[0]).cross(c[(i + 1) % len(c)] - c[0]) for i in range(len(c))), Vector()).normalized()
        m = sum(c, Vector()) / len(c)
        if n.dot(m - middle) < 0:
            n, c = -n, c[::-1]
        if not is_glass:
            out.append(loft([c, [q - n * thick for q in c]], stuff))
            return
        frame, p = plane_of(c, n, 0.0)
        area2 = sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(p, p[1:] + p[:1]))
        p = p if area2 > 0 else p[::-1]
        c = [frame @ Vector((x, 0, z)) for x, z in p]
        i_ = shrunk(p, w)
        ring = [c, [frame @ Vector((x, 0, z)) for x, z in i_], [frame @ Vector((x, -thick, z)) for x, z in i_], [q - n * thick for q in c]]
        k = len(c)
        v = [q for r in ring for q in r]
        f = [(r * k + i, r * k + (i + 1) % k, ((r + 1) % 4) * k + (i + 1) % k, ((r + 1) % 4) * k + i) for r in range(4) for i in range(k)]
        out.append(body(v, f, stuff))
        g = shrunk(p, w - 0.008)[::-1]                                          # it looks outwards
        out.append(body([frame @ Vector((x, -0.024, z)) for x, z in g], [tuple(range(len(g)))], "glass", outward=False))
    top, low = max(q[1] for _, p in rows for q in p), min(q[1] for _, p in rows for q in p)
    middle = Vector((0, low, (rows[0][0] + rows[-1][0]) / 2))
    for i, ((z0, p0), (z1, p1)) in enumerate(zip(rows, rows[1:])):
        pane([(-p0[1][0], p0[1][1], z0), (p0[1][0], p0[1][1], z0), (p1[1][0], p1[1][1], z1), (-p1[1][0], p1[1][1], z1)], glass(i, 0))
        for k in range(1, len(p0) - 1):
            for s in (1, -1):
                pane([(s * p0[k][0], p0[k][1], z0), (s * p0[k + 1][0], p0[k + 1][1], z0), (s * p1[k + 1][0], p1[k + 1][1], z1), (s * p1[k][0], p1[k][1], z1)], glass(i, k))
    for (z, p), want, k in ((rows[0], front, -1), (rows[-1], back, -2)):
        if want:
            ring = [(x, y, z) for x, y in p[1:]] + [(-x, y, z) for x, y in p[1:][::-1]]
            pane(ring, glass(0, k))
    return out


def pilot(at, lamp_up=0.9):
    """Somebody in a seat with a narrow desk; at: where his hips are."""
    m = Matrix.Translation(Vector(at))
    narrow = Matrix.Diagonal((0.74, 1, 1, 1))
    things = [moved(t, m) for t in [*room.seat(), *room.pilot()]] + [moved(t, m @ narrow) for t in room.desk(0.60)]
    x, y, z = at
    ship_drawing.LAMPS.append((Vector((x, y + lamp_up, z - 0.75)), (Vector((0, -0.25, 1))).normalized(), 1.3))
    return things


def tub(x, w, y0, y1, z0, z1):
    return loft([[(x + a, y, z) for a, z in ((-w / 2, z0), (w / 2, z0), (w / 2, z1), (-w / 2, z1))] for y in (y0, y1)], "bay")


# ---------------------------------------------------------------- engines

def engine(x, y, w, h, c, z0, z1, casing="metal", vanes=2, flare=0.9, upright=False):
    """An eight-sided engine; half a width, half a height, how much of each corner is cut; its mouth at z1. Returns its things."""
    ring = lambda k, z: [(a, b, z) for a, b in chamfered(w * k, h * k, c * k, x, y)]
    t = loft([ring(1.0, z0), ring(1.0, z1 - 0.55), ring(flare, z1)], casing)
    deep = min(0.85, z1 - z0 - 0.3)
    cut(t, loft([ring(0.60, z1 - deep), ring(0.70, z1 - 0.35), ring(flare - 0.07, z1 + 0.02), ring(flare - 0.07, z1 + 0.3)], "duct"))
    out = [eased(t, 0.018)]
    out.append(loft([ring(0.58, z1 - deep + 0.02), ring(0.58, z1 - deep + 0.05)], "glow"))
    for i in range(vanes):                                                       # vanes that steer its fire
        k = (i - (vanes - 1) / 2) * 0.44
        size = (0.030, 1.26 * h, 0.50) if upright else (1.26 * w, 0.030, 0.50)
        out.append(box((x + (k * w * 1.2 if upright else 0), y + (0 if upright else k * h * 1.2), z1 - 0.42), size, "duct"))
    return out


def hoop(x, y, w, h, c, z, l, high, stuff="steel", deep=0.03, soft=0.0):
    """A band around an engine; nothing inside it."""
    ring = lambda k, q: [(a, b, q) for a, b in chamfered(w + k, h + k, c + 0.6 * k, x, y)]
    r = [ring(-deep, z), ring(high, z), ring(high, z + l), ring(-deep, z + l)]
    n = 8
    t = body([p for q in r for p in q], [(i * n + k, i * n + (k + 1) % n, ((i + 1) % 4) * n + (k + 1) % n, ((i + 1) % 4) * n + k) for i in range(4) for k in range(n)], stuff)
    return eased(t, soft) if soft else t


def ribs(x, y, w, h, c, zs, stuff="steel", high=0.022, l=0.05):
    return [hoop(x, y, w, h, c, z, l, high, stuff) for z in zs]


# ---------------------------------------------------------------- what lies flush in the shell

def door(m, w, l, stuff="paint", leaves=True, c=0.07, slant=0.0):
    """A compartment that is shut: (what is cut out, its things)."""
    p = outline(w, l, c)
    p = [(x + slant * z, z) for x, z in p]
    out = [lip(m, p, 0.022, 0.006, "metal"), moved(loft([[(x * 0.975, y, z * 0.990) for x, z in p] for y in (-0.06, 0.003)], stuff), m)]
    if leaves:
        out.append(moved(box((0, 0.002, 0), (0.014, 0.006, l - 0.06), "gap"), m))
    return [well(m, p, 0.09)], out


def port(m, r=0.06, l=0.55, w=0.20):
    """Where a gun looks out: a trough that is cut into the skin, its barrel deep in it. m: z back along the ship, y out of the skin."""
    hole = moved(loft([[(a, b, z) for a, b in ((-w * k, 0.2), (w * k, 0.2), (w * k, -d), (-w * k, -d))] for z, d, k in ((-l, 0.16, 0.62), (l * 0.1, 0.16, 0.55), (l * 0.5, 0.02, 0.5))], "bay"), m)
    return hole


# ---------------------------------------------------------------- looking at it

def looks(path, ship, **more):
    """Draws it; with GNAT_QUICK=1 writes only its triangles (quick.py shows them), with GNAT_VIEWS="-45,20;145,20;..." draws it from there, each a picture of its own."""
    if os.environ.get("GNAT_QUICK"):
        v, s, n = [], [], 0
        for t in ship:
            t.data.calc_loop_triangles()
            p = np.array([(t.matrix_world @ q.co)[:] for q in t.data.vertices], np.float32)
            tri = np.array([q.vertices[:] for q in t.data.loop_triangles])
            if len(tri):
                v.append(p[tri])
                s.append(np.array([t.data.polygons[q.polygon_index].material_index for q in t.data.loop_triangles]))
        v, s = np.concatenate(v), np.concatenate(s)
        np.savez(path + "_quick.npz", v=v, s=s)
        low, high = v.reshape(-1, 3).min(0), v.reshape(-1, 3).max(0)
        print("MEASURES", np.round(high - low, 2), "from", np.round(low, 2), "to", np.round(high, 2), len(v), "triangles")
        return
    views = os.environ.get("GNAT_VIEWS")
    more = {**dict(paints=PAINT), **more}
    if not views:
        if os.environ.get("VKPLAY_VIEW"):                                      # from behind, say: no words but its name
            more.update(notes=(), idea="", shift=(0, 0))
        return draw(path, ship, **more)
    for i, v in enumerate(views.split(";")):
        os.environ["VKPLAY_VIEW"] = v
        q = dict(more, notes=(), idea="", title="")
        if float(v.split(",")[1]) < -5:
            q["sun"] = (-28, -35)
        draw(f"{path}_v{i}", ship, **q)


def six(rows):
    """Half cross-sections of a flat lens: z, crest half, top, edge half, edge up, edge low, keel half, keel."""
    return [(z, [(0, t), (a, t), (w, m), (w, n), (c, b), (0, b)]) for z, a, t, w, m, n, c, b in rows]


def strap(x, y, w, h, c, z, l=0.16, high=0.05, stuff="metal"):
    """A collar around an engine, thick enough to hold it."""
    return hoop(x, y, w, h, c, z, l, high, stuff, 0.03, 0.010)


def fit(t, made):
    """Cuts the holes of a fitting (holes, things) into t and gives back the things."""
    for q in made[0]:
        cut(t, q)
    return list(made[1])


def lamps(skin, places, way=(0, -1, 0), size=0.062, reach=1.5):
    return [q for p in places for q in lamp(skin.hit(p, way, (0, 0, 1)), size, reach)]


def longer(rows, z0, z1):
    """Two cross-sections, moved along the straight lines between them: the same flat faces, from z0 to z1."""
    (a, p), (b, q) = rows
    at = lambda z: (z, [tuple(u + (v - u) * (z - a) / (b - a) for u, v in zip(s, t)) for s, t in zip(p, q)])
    return [at(z0), at(z1)]


def eye(x, y, z, r):
    """A lens that looks ahead."""
    m = Matrix.Translation((x, y, z)) @ Matrix.Rotation(math.pi, 4, "X")
    return [moved(lathe([(0, -.05), (r, -.05), (r, .10), (r * .82, .115), (r * .78, .05), (0, .05)][::-1], 20, (0, 0, 0), "steel"), m), moved(lathe([(0, 0), (r * .78, 0), (r * .6, .07), (0, .09)][::-1], 20, (0, 0, 0), "visor"), m)]
