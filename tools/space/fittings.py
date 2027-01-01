"""What several ships out of one skin (flowing.py) share while they are built: a list of holes for each of their bodies and what sits in them, lamps, plates with letters, a wall behind the seat."""
import numpy as np
from mathutils import Matrix, Vector

import bmesh

from detail import Skin, blunted, plane_of, radiator, round_
from flowing import *
from shapes import NUMBER, box, cut, lathe, loft, mirrored, moved, pipe

STEEL, DARK, MACHINE, LOWER, SHELL, LINE, LAMP = "steel", "dark", "duct", "metal", "paint", "orange", "light"


def tagged(t, tag):
    t["tag"] = tag
    return t


OPENINGS = []                                                     # what has been sunk into the ship that is being built


def noted(where, holes):
    for hole in holes:
        v = [q.co.copy() for q in hole.data.vertices]
        n = len(v) // 3
        OPENINGS.append((where, v[n:2 * n], (v[2 * n] - v[n]).normalized()))


def hidden(things):
    """Which openings lie half below something: a hand above each rim the sky has to be free. And which are still shut: now and then a cut is not made, and the skin lies over the hole as if nothing were there.
    The left side is the mirror image of the right one, but for a body whose sides differ (flowing.beyond): there something else may stand over the same opening."""
    everything, owner = Skin(things), [t for t in things for _ in t.data.polygons]
    unlike, left = {t.get("tag") for t in things if t.get("unlike")}, lambda p: Vector((-p.x, p.y, p.z))
    for where, rim, out in [*OPENINGS, *((where, [left(p) for p in rim], left(out)) for where, rim, out in OPENINGS if where in unlike)]:
        middle = sum(rim, Vector()) / len(rim)
        hits = [everything.tree.ray_cast(middle + 1.06 * (p - middle) + 0.05 * out, out, 0.35)[2] for p in rim]
        down = [everything.tree.ray_cast(middle + 0.45 * (p - middle) + 0.2 * out, -out, 0.5) for p in [middle, *rim[::2]]]
        if sum(h[2] is not None and owner[h[2]].get("tag") == where and h[3] < 0.215 for h in down) > 1:
            raise RuntimeError(f"the opening in {where} at " + " ".join(f"{x:.2f}" for x in middle) + " is still shut")
        by = sorted({owner[h].get("tag") or "something small" for h in hits if h is not None})
        if by:
            print("HIDDEN", where, " ".join(f"{x:.2f}" for x in middle), f"{sum(h is not None for h in hits)} of {len(rim)} corners, by", ", ".join(by))


def laid(skin, where, made, most=0.06):
    """Lets what is sunk into a skin lie on it all around. A grille wider than its plane hangs over a crease, and one on a curved back stands off at its corners. Up to `most` metres its frame and all that is in it bend with the
    hull, as sheet metal does; more than that is the wrong place. Philipp saw one 32 cm beside the Lancer on 2027-01-01: "The gills of the vent or whatever that is is not positioned correctly. See it?" """
    def high(p, out):                                    # how far the skin is above the plane there
        hit = skin.tree.ray_cast(p + 0.6 * out, -out, 1.6)
        return 0.6 - hit[3] if hit[0] is not None else None
    worst, frame = 0.0, None
    for hole in made[0]:                                 # flowing.well: three rings, the second one on the plane
        v = [q.co.copy() for q in hole.data.vertices]
        n = len(v) // 3
        rim, out = v[n:2 * n], (v[2 * n] - v[n]).normalized()
        frame = frame or (rim[0], out)
        for i, p in enumerate(rim):
            for q in (p, (p + rim[(i + 1) % n]) / 2):
                h = high(q, out)
                worst = max(worst, 9.0 if h is None else abs(h))
        if worst > most:
            middle = sum(rim, Vector()) / n
            raise RuntimeError(f"what is sunk into {where} at " + " ".join(f"{x:.2f}" for x in middle) + (" lies beside it" if worst > 1 else f" hangs {100 * worst:.0f} cm over an edge"))
    if worst > 0.006:
        at, out = frame
        for t in [*made[0], *made[1]]:
            for q in t.data.vertices:
                h = high(q.co - (q.co - at).dot(out) * out, out)
                if h is not None and abs(h) <= most + 0.03:
                    q.co += h * out
    noted(where, made[0])
    return made


def fins_in(skin, where, corners, below=False, high=0.07, bars=3, **how):
    """A radiator that ends level with the skin, over these places (x, z)."""
    p = [(skin.up if below else skin.down)(x, z).translation.copy() for x, z in corners]
    n = (p[1] - p[0]).cross(p[2] - p[0]).normalized()
    n = n if (n.y > 0) != below else -n
    m, flat = plane_of(p, n, 0.0)
    return laid(skin, where, ([well(m, blunted(round_(flat)), high + 0.004)], radiator(p, n, margin=0.0, step=0.062, high=high, lift=-high + 0.002, bars=bars, frame=STEEL, fin=MACHINE, **how)))


class Fitted:
    """The right side of a ship: its bodies by name, what is sunk into each, and all things that lie on them."""

    def __init__(self, **bodies):
        self.bodies = bodies
        self.skin = {k: Skin([t]) for k, t in bodies.items()}
        self.holes, self.things, self.lamps = {k: [] for k in bodies}, [], []

    def sink(self, where, made):
        laid(self.skin[where], where, made)
        self.holes[where] += made[0]
        self.things.extend(made[1])

    def fins(self, where, corners, **how):
        made = fins_in(self.skin[where], where, corners, **how)
        self.holes[where] += made[0]
        self.things.extend(made[1])

    def lamp(self, where, x, z, below=False, strong=1.0, light=(8.0, 7.7, 7.2), cone=62):
        """One on the skin that shines back along it, and its twin on the left."""
        m = (self.skin[where].up if below else self.skin[where].down)(x, z)
        self.things += small_lamp(m)
        at, way = lamp_of(m)
        for s in (1, -1):
            self.lamps.append(((s * at[0], at[1], at[2]), (s * way[0], way[1], way[2]), cone, tuple(strong * c for c in light)))

    def cut(self, more=()):
        """All holes, and more = {body: tools that lie in its middle or on both sides already}."""
        for k, t in self.bodies.items():
            tools = list(self.holes[k])
            if min(v.co.x for v in t.data.vertices) < -0.01:
                tools = [q for a in tools for q in (a, mirrored(a))]
            tools += list(dict(more).get(k, []))
            if tools:
                cut(t, tools)


def workings(m, w, l, deep, seed):
    """An open hole with what makes a ship work in it."""
    rng = np.random.default_rng(seed)
    p = outline(w, l, 0.10)
    inside = [lip(m, p, 0.030, 0.010)]
    for i in range(6):
        a, e = float(rng.uniform(0.14, 0.30)), float(rng.uniform(0.14, 0.38))
        x, z, h = float(rng.uniform(-w / 2 + a / 2, w / 2 - a / 2)), float(rng.uniform(-l / 2 + e / 2, l / 2 - e / 2)), float(rng.uniform(0.08, 0.18))
        inside.append(moved(box((x, -deep + h / 2, z), (a * 0.9, h, e * 0.9), MACHINE if i % 2 else LOWER, 0.012), m))
    for i in range(6):
        x = -w / 2 + (i + 0.7) * w / 6.4
        y = -deep + float(rng.uniform(0.12, 0.24))
        inside.append(moved(pipe([(x, y - 0.1, -l / 2 + 0.01), (x, y, -l / 2 + 0.10), (x + float(rng.uniform(-0.1, 0.1)), y, 0), (x, y, l / 2 - 0.10), (x, y - 0.1, l / 2 - 0.01)], float(rng.choice([0.014, 0.020, 0.028])), "copper" if i % 3 == 0 else STEEL if i % 3 == 1 else DARK, 8), m))
    for z in (-0.25, 0.25):
        inside.append(moved(box((0, -deep * 0.38, z * l), (w, 0.035, 0.045), STEEL, 0.006), m))
    return [well(m, p, deep)], inside


class Written:
    """Places with letters: (from above or below, x0, x1, z0, z1), or ("side", y0, y1, z0, z1) on whatever looks to the right. There the two sides of a ship have pictures of their own, or one would read them in a mirror."""

    def __init__(self, places):
        self.places = places

    def alone(self, m, n):
        out = np.zeros(len(m), bool)
        for view, x0, x1, z0, z1 in self.places:
            a = m[:, 1 if view == "side" else 0]
            out |= (a > x0) & (a < x1) & (m[:, 2] > z0) & (m[:, 2] < z1) & (n[:, 0] > 0.7 if view == "side" else n[:, 1] > 0.3 if view == "top" else n[:, 1] < -0.3)
        return out

    def fenced(self, t):
        """Edges around them, and a stuff of their own, which keeps these plates apart when whatever lies in one plane is joined again (triangles_of)."""
        b = bmesh.new()
        b.from_mesh(t.data)
        for view, x0, x1, z0, z1 in self.places:
            axis = 1 if view == "side" else 0
            place, across_ = (lambda c: (0, c, 0) if axis else (c, 0, 0)), ((0, 1, 0) if axis else (1, 0, 0))
            for at, across in ((place(x0), across_), (place(x1), across_), ((0, 0, z0), (0, 0, 1)), ((0, 0, z1), (0, 0, 1))):
                b.normal_update()
                f = [f for f in b.faces if (f.normal.x > 0.7 if axis else f.normal.y > 0.3 if view == "top" else f.normal.y < -0.3) and min(v.co[axis] for v in f.verts) < x1 and max(v.co[axis] for v in f.verts) > x0 and min(v.co.z for v in f.verts) < z1 and max(v.co.z for v in f.verts) > z0]
                bmesh.ops.bisect_plane(b, geom=list({v for q in f for v in q.verts}) + list({e for q in f for e in q.edges}) + f, dist=1e-5, plane_co=at, plane_no=across)
        b.normal_update()
        f = [f for f in b.faces if f.material_index == NUMBER[SHELL]]
        for q, own in zip(f, self.alone(np.array([q.calc_center_median()[:] for q in f]), np.array([q.normal[:] for q in f]))):
            if own:
                q.material_index = NUMBER[LINE]
        b.to_mesh(t.data)
        b.free()


def leaf(wide, long_, ways, stuff=SHELL):
    """A door, shut, in a frame on its hinge; it lies along x towards ways. Outside it is the hull, inside ribs."""
    w, l = wide - 0.020, long_ - 0.024
    out = [tagged(moved(box((0, 0, 0), (w, 0.046, l), stuff, 0.010), Matrix.Translation((ways * (w / 2 + 0.010), -0.014, 0))), "door")]
    many = max(3, round(l / 0.55))
    out += [box((ways * (w / 2 + 0.01), -0.054, z), (w * 0.84, 0.036, 0.06), STEEL, 0.008) for z in np.linspace(-l / 2 + 0.18, l / 2 - 0.18, many)] + [box((ways * x, -0.054, 0), (0.045, 0.030, l * 0.92), STEEL, 0.006) for x in (0.16 * w + 0.05, 0.86 * w)]
    return out + [moved(lathe([(0, -0.13), (0.032, -0.13), (0.032, 0.13), (0, 0.13)][::-1], 12, (0, 0, 0), DARK), Matrix.Translation((0, -0.040, z))) for z in np.linspace(-l / 2 + 0.35, l / 2 - 0.35, 4)]


def octagons(x, y):
    return lambda w, h, c: chamfered(w, h, c, x, y)


def tube_of(octagon, line, stuff=STEEL):
    """An eight-sided tube, open at both ends, whose outline is (z, half a width, half a height, corner), out and in again: what it runs along on its way back along the ship is the outside."""
    r = [[(x, y, z) for x, y in octagon(w, h, c)] for z, w, h, c in line]
    flat = octagon(*max(line, key=lambda q: q[1])[1:])
    clockwise = sum(x0 * y1 - x1 * y0 for (x0, y0), (x1, y1) in zip(flat, flat[1:] + flat[:1])) < 0          # seen from behind, where z comes from
    f = [(8 * a + i, 8 * a + (i + 1) % 8, 8 * (a + 1) + (i + 1) % 8, 8 * (a + 1) + i) for a in range(len(r) - 1) for i in range(8)]
    return body([p for q in r for p in q], [q[::-1] for q in f] if clockwise else f, stuff, outward=False)


def bulkhead(section, floor, z, door=0.0):
    """The wall behind a seat, as wide as the glass over it: section: (x, y) from its top in the middle outwards. A door in it, boxes beside that, a lamp above. door: how high its middle is."""
    wide = max(x for x, _ in section)
    ring = [(wide, floor), *reversed(section[1:]), *[(-x, y) for x, y in section[1:]], (-wide, floor)]
    out = [loft([[(x, y, q) for x, y in ring] for q in (z, z + 0.10)], "bay")]
    top = section[0][1]
    middle, high = door or (floor + top) / 2 - 0.05, min(1.52, top - floor - 0.45)
    out += [box((0, middle, z - 0.05), (0.74, high, 0.06), LOWER, 0.03), box((0, middle, z - 0.09), (0.62, high - 0.14, 0.03), MACHINE, 0.05), box((0.24, middle - 0.05, z - 0.12), (0.03, 0.26, 0.04), STEEL, 0.008)]
    at = floor + 0.55
    for i, h in enumerate((0.42, 0.34, 0.26)):
        reach = float(np.interp(at + h, [q for _, q in reversed(section)], [x for x, _ in reversed(section)])) if at + h > section[-1][1] else wide
        if at + h > top - 0.25 or reach < 0.75:
            break
        w = min(0.36, reach - 0.42)
        out += [box((s * (0.42 + w / 2), at, z - 0.12), (w, h, 0.18), MACHINE if i % 2 else LOWER, 0.015) for s in (1, -1)]
        if i == 1:
            out += [box((s * (0.42 + w / 2), at + 0.10, z - 0.22), (w * 0.55, 0.012, 0.012), "edge") for s in (1, -1)]
        at += h / 2 + 0.24
    return out + [box((0, top - 0.42, z - 0.08), (0.40, 0.025, 0.03), LAMP)]


def launchers(m, rows=2, many=3, r=0.088, lean=0.62, stuff=LOWER):
    """Short tubes in a block that is half sunk into the skin, as tanks have them for smoke: each looks out and a little ahead. m: y out of the skin, z back."""
    w, l = many * 0.25 + 0.10, rows * 0.27 + 0.14
    p = outline(w, l, 0.06)
    inside = [lip(m, p, 0.030, 0.012)]
    up = Matrix.Rotation(-np.pi / 2 - lean, 4, "X")                 # a tube's axis: out of the skin and ahead
    inside.append(moved(box((0, -0.16, 0), (w - 0.02, 0.05, l - 0.02), DARK), m))
    for i in range(many):
        for k in range(rows):
            q = m @ Matrix.Translation(((i - (many - 1) / 2) * 0.25, -0.10, (k - (rows - 1) / 2) * 0.27 + 0.06)) @ up
            inside.append(moved(lathe([(r, 0.0), (r, 0.30), (r + 0.012, 0.305), (r + 0.012, 0.335), (r - 0.012, 0.335), (r - 0.012, 0.05), (0, 0.05), (0, 0)][::-1], 24, (0, 0, 0), stuff), q))
            inside.append(moved(lathe([(0, 0.24), (r - 0.014, 0.24), (r - 0.014, 0.262), (0.02, 0.280), (0, 0.280)][::-1], 24, (0, 0, 0), STEEL if (i + k) % 3 else DARK), q))
    return [well(m, p, 0.20)], inside
