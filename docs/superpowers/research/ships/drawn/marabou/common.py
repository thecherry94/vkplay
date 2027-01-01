"""What the three Marabous share: bodies out of flat planes, joined to one hull; fittings that are collected and cut once."""
import os
import sys
sys.path[:0] = ["tools/draw", "tools/space"]
from ship_drawing import *                                                         # noqa: F401,F403
import ship_drawing
import bmesh
from facets import thing, chamfered, cage                                          # noqa: F401
from flowing import louvres, slots, jets, outline, lip, well, rounded_creases      # noqa: F401
from detail import Skin, antenna                                                   # noqa: F401
from shapes import NUMBER, joined
from mathutils import Matrix, Vector


def planes_of(points, sym=False):
    """The planes around these points: [(normal, distance)]."""
    pts = [Vector(p) for p in points] + ([Vector((-p[0], p[1], p[2])) for p in points] if sym else [])
    b = bmesh.new()
    for p in pts:
        b.verts.new(p)
    bmesh.ops.remove_doubles(b, verts=b.verts, dist=1e-4)
    bmesh.ops.convex_hull(b, input=b.verts[:])
    b.normal_update()
    middle = sum(pts, Vector()) / len(pts)
    out = []
    for f in b.faces:
        if f.calc_area() < 1e-4:
            continue
        n = f.normal.copy()
        d = n.dot(f.calc_center_median())
        if n.dot(middle) > d:
            n, d = -n, -d
        for i, (m, e, a) in enumerate(out):
            if m.dot(n) > 0.9996 and abs(e - d) < 0.05:
                break
        else:
            out.append((n, d, f.calc_area()))
    b.free()
    return [(n, d) for n, d, _ in out]


def planes_at(given):
    """Planes said one by one: (point, normal outwards); those with a normal to the right are there on both sides."""
    out = []
    for p, n in given:
        n = Vector(n).normalized()
        out.append((n, n.dot(Vector(p))))
        if n.x > 1e-6:
            out.append((Vector((-n.x, n.y, n.z)), n.dot(Vector(p))))
    return out


def solid(planes, grow=0.0, stuff="metal", round_=0.0, more=()):
    """What lies within all these planes, moved outwards by `grow`. more: further cuts, (point, normal out)."""
    b = bmesh.new()
    bmesh.ops.create_cube(b, size=120)
    for n, d in [(n, d + grow) for n, d in planes] + [(Vector(n).normalized(), Vector(n).normalized().dot(Vector(p))) for p, n in more]:
        bmesh.ops.bisect_plane(b, geom=[*b.verts, *b.edges, *b.faces], dist=1e-5, plane_co=n * d, plane_no=n, clear_outer=True)
        edge = [e for e in b.edges if e.is_boundary]
        if edge:
            bmesh.ops.holes_fill(b, edges=edge, sides=0)
    bmesh.ops.dissolve_degenerate(b, edges=b.edges, dist=1e-4)
    bmesh.ops.recalc_face_normals(b, faces=b.faces)
    if b.calc_volume(signed=True) < 0:
        bmesh.ops.reverse_faces(b, faces=b.faces)
    b.normal_update()
    for f in b.faces:
        f.material_index = NUMBER[stuff if isinstance(stuff, str) else stuff(f.calc_center_median(), f.normal)]
    if round_:
        rounded_creases(b, round_, 8, 2)
    return thing(b)


def one(things):
    """All of them as one closed body."""
    return things[0] if len(things) == 1 else cut(things[0], list(things[1:]), "UNION")


def both(t):
    return [t, mirrored(t)]


def prism_y(points, lo=-30, hi=30, what="metal"):
    """points: (x, z) from above."""
    return loft([[(x, y, z) for x, z in points] for y in (lo, hi)], what)


def prism_x(points, lo=-30, hi=30, what="metal"):
    """points: (z, y) from the side."""
    return loft([[(x, y, z) for z, y in points] for x in (lo, hi)], what)


def prism_z(points, lo=-30, hi=30, what="metal"):
    """points: (x, y) from ahead."""
    return loft([[(x, y, z) for x, y in points] for z in (lo, hi)], what)


def upper(m, n):
    return "metal" if n.y < -0.25 else "paint"


def show(name, ship, **more):
    """VIEWS="-38,22;140,20": drafts from there, into try/; without it the picture."""
    if os.environ.get("CHECK"):                                                    # does it build at all?
        for t in ship:
            if t.data.polygons and t.data.polygons[0].material_index == NUMBER["glow"]:
                v = [x.co for x in t.data.vertices]
                print("WARN glow", [round(c, 2) for c in (*map(min, zip(*v)), *map(max, zip(*v)))])
        return print("BUILT", name, len(ship), "things", sum(len(t.data.polygons) for t in ship), "faces")
    views = os.environ.get("VIEWS")
    if os.environ.get("VKPLAY_VIEW"):                                              # from there the notes would point through the hull
        more["notes"] = ()
    if not views:
        return draw(f"out/draw/marabou/{name}", ship, **more)
    for v in views.split(";"):
        os.environ["VKPLAY_VIEW"] = v
        draw(f"out/draw/marabou/try/{name}", ship, **more)


# ---------------------------------------------------------------- fittings: what is cut is collected, and cut once (Hull.done)
from detail import clip, pieces, plane_of, round_, shrunk, within                  # noqa: E402


class Hull:
    """The shell of a ship: where things lie on it, what is cut out of it, and what stands there."""

    def __init__(self, shell):
        self.shell, self.skin, self.holes, self.things = shell, Skin([shell]), [], []

    def at(self, x, z, along=(0, 0, 1)):
        return self.skin.hit((x, 30, z), (0, -1, 0), along)

    def below(self, x, z, along=(0, 0, 1)):
        return self.skin.hit((x, -30, z), (0, 1, 0), along)

    def side(self, s, y, z, along=(0, 0, 1)):
        return self.skin.hit((s * 30, y, z), (-s, 0, 0), along)

    def ahead(self, x, y, along=(0, 1, 0)):
        return self.skin.hit((x, y, -40), (0, 0, 1), along)

    def put(self, made):
        """What the functions of flowing.py return: (holes, things in them)."""
        holes, inside = made
        self.holes += holes
        self.things += inside

    def door(self, m, w, l, seam="long", stuff="paint", corner=0.18):
        """A compartment that is shut: a rim, a lid level with the hull, a seam where it opens, its hinges."""
        p = outline(w, l, corner)
        self.holes.append(well(m, p, 0.16))
        self.things += [lip(m, p, 0.05, 0.014, "metal"), moved(loft([[(x * (1 - 0.02 / w), y, z * (1 - 0.02 / l)) for x, z in p] for y in (-0.10, 0.004)], stuff), m)]
        if seam == "long":
            self.things.append(moved(box((0, 0.002, 0), (0.030, 0.012, l - 0.08), "gap"), m))
        elif seam == "across":
            self.things.append(moved(box((0, 0.002, 0), (w - 0.08, 0.012, 0.030), "gap"), m))

    def rack(self, m, w, l, nx, nz):
        """Missiles: one compartment, closed by so many small lids, each as large as one missile needs."""
        p = outline(w, l, 0.16)
        self.holes.append(well(m, p, 0.20))
        self.things += [lip(m, p, 0.06, 0.016, "metal")]
        a, b = (w - 0.10) / nx, (l - 0.10) / nz
        for i in range(nx):
            for k in range(nz):
                q = outline(a - 0.05, b - 0.05, 0.07, (i + 0.5) * a - w / 2 + 0.05, (k + 0.5) * b - l / 2 + 0.05)
                self.things.append(moved(loft([[(x, y, z) for x, z in q] for y in (-0.12, 0.002)], "paint"), m))

    def lamp(self, m, size=0.12, reach=3.2):
        self.things += lamp(m, size, reach)

    def done(self):
        for h in self.holes:
            cut(self.shell, h)
        return [self.shell, *self.things]


def nozzle(planes, z1, deep=2.4, wall=0.30, lean=0.0, vanes=3, glow="glow"):
    """An engine whose mouth is as wide as itself. planes: its body; z1: its rear end."""
    e = solid(planes, 0, "metal", 0.05)
    inside = [(n, d) for n, d in planes if n.z < 0.8]
    cut(e, solid(inside, -wall, "duct", more=[((0, 0, z1 - deep), (0, 0, -1)), ((0, 0, z1 + 2), (0, 0, 1))]))
    out = [e, solid(inside, -wall - 0.16, glow, more=[((0, 0, z1 - deep + 0.02), (0, 0, -1)), ((0, 0, z1 - deep + 0.12), (0, 0, 1))])]
    v = [x.co for x in e.data.vertices if x.co.z > z1 - 0.5]
    lo, hi = Vector(map(min, zip(*v))), Vector(map(max, zip(*v)))
    for k in range(vanes):
        y = lo.y + (hi.y - lo.y) * (k + 1) / (vanes + 1)
        t = box(((lo.x + hi.x) / 2, y, z1 - 1.15), (hi.x - lo.x, 0.07, 1.1), "duct")
        out.append(cut(t, solid(inside, -wall + 0.02, "duct", more=[((0, 0, z1 - deep), (0, 0, -1)), ((0, 0, z1 + 2), (0, 0, 1))]), "INTERSECT"))
    return out


def ribs(planes, at, stuff="steel", high=0.05, wide=0.16):
    """Bands around an engine."""
    out = []
    for z in at:
        t = solid([p for p in planes if abs(p[0].z) < 0.8], high, stuff, more=[((0, 0, z), (0, 0, -1)), ((0, 0, z + wide), (0, 0, 1))])
        out.append(cut(t, solid([p for p in planes if abs(p[0].z) < 0.8], -0.15, stuff, more=[((0, 0, z - 1), (0, 0, -1)), ((0, 0, z + 1), (0, 0, 1))])))
    return out


def eyes(ship, across, y, z, r=0.24):
    """What the ship sees with: a row of lenses that look ahead."""
    for x in across:
        m = Matrix.Translation((x, y, z)) @ Matrix.Rotation(math.pi, 4, "X")
        ship.append(moved(lathe([(0, -0.6), (r, -0.6), (r, 0.20), (r - 0.04, 0.22), (r - 0.05, 0.10), (0, 0.10)][::-1], 24, (0, 0, 0), "steel"), m))
        ship.append(moved(lathe([(0, 0.0), (r - 0.055, 0.0), (r - 0.09, 0.13), (0, 0.17)][::-1], 24, (0, 0, 0), "visor"), m))


def cabin(planes, panes, crew, frame="metal", wall=0.10, edge=0.12):
    """A house of flat planes with real windows. panes: function (middle, normal) -> None, or the cuts of this face [(point, direction), ...] in its own plane, metres from its middle, z along the ship.
    crew: where their heads are."""
    plain = solid(planes, 0, frame)
    faces = [([plain.data.vertices[i].co.copy() for i in f.vertices], f.normal.copy()) for f in plain.data.polygons]
    house = solid(planes, 0, frame, 0.03)
    low = min(v.co.y for v in plain.data.vertices)
    cut(house, solid([(n, d) for n, d in planes if n.y > -0.8], -wall, "bay", more=[((0, low - 1, 0), (0, -1, 0))]))       # open below: there the hull is
    out = []
    bpy.data.objects.remove(plain)
    for corners, n in faces:
        middle = sum(corners, Vector()) / len(corners)
        cuts = panes(middle, n)
        if cuts is None:
            continue
        m, p = plane_of(corners, n, 0)
        for one in pieces(within(p, edge), cuts, 0.09):
            one = round_(one)
            cut(house, well(m, one, 0.4, 0.2, stuff=frame))
            out.append(moved(body([(x, -0.05, z) for x, z in shrunk(one, 0.004)], [tuple(reversed(range(len(one))))], "glass", outward=False), m))      # one sheet: each more would take half of the light
    out.append(house)
    for x, y, z in crew:
        out += [moved(lathe([(0, -0.15), (0.09, -0.14), (0.145, -0.05), (0.15, 0.03), (0.10, 0.13), (0, 0.16)], 20, (0, 0, 0), "helmet"), Matrix.Translation((x, y, z))), box((x, y + 0.01, z - 0.115), (0.19, 0.11, 0.08), "visor", 0.03)]
        out += [box((x, y - 0.42, z + 0.05), (0.48, 0.50, 0.26), "rubber", 0.08), box((x, y - 0.25, z + 0.32), (0.56, 1.10, 0.16), "seat", 0.06), box((x, y - 0.80, z - 0.15), (0.56, 0.20, 0.70), "seat", 0.06)]
        LAMPS.append((Vector((x, y + 0.22, z - 0.80)), Vector((0, -0.42, 1)).normalized(), 1.5))
        out += [box((x, y - 0.55, z - 0.95), (0.95, 0.30, 0.30), "dark", 0.08), box((x, y - 0.36, z - 0.86), (0.62, 0.03, 0.18), "screen", 0.01, Matrix.Rotation(0.6, 3, "X"))]
    return out


if "screen" not in SUBSTANCES:                                                     # the light of instruments on the faces of the crew
    SUBSTANCES.append("screen")
    NUMBER["screen"] = len(SUBSTANCES) - 1
ship_drawing.PAINTS["screen"] = ((0.25, 0.75, 0.9), 0, 1, 5)
ship_drawing.PAINTS["glow"] = ((1.0, 0.40, 0.11), 0, 1, 9)
