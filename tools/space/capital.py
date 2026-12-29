"""How large ships and stations are put together: a core of machinery, and plates over it that are bodies of their own, thick, with cut edges and gaps between them. Where a plate is left out one sees what is
below: pipes, boxes, fins. Detail comes in clumps and calm surfaces lie between, windows and lamps tell the size. Sizes in metres; the pictures are those of paint_hull.py. Runs inside Blender.
"""
import math
import random

import numpy as np
from mathutils import Matrix, Vector

import hull_words as words
from shapes import between, body, box, frame, lathe, loft, moved, pipe, prism, rectangle, tube
from tiled import primitives_of

# Our own names for the substances that shapes.py knows.
ARMOUR, SHEET, DARK, STEEL, MACHINE, FINS, ACCENT, SECOND, FIRE, LAMP, RED, COIL = "paint", "metal", "dark", "steel", "bay", "duct", "orange", "edge", "glow", "light", "red", "copper"
MARKS, WINDOWS = "marks", "windows"


def stuff(armour, sheet, accent, second, coil=(1.0, 0.25, 0.05, 6.0)):
    """The materials of a people: what is painted has its colours, everything else is the same on all ships."""
    return {
        ARMOUR: ("armour", armour, 0, 1.0, "armour", 24, None),
        SHEET: ("sheet", sheet, 0, 1.0, "sheet", 12, None),
        DARK: ("composite", (0.030, 0.032, 0.036), 0, 0.95, "sheet", 9, None),
        STEEL: ("steel", (0.46, 0.45, 0.44), 1, 0.75, "sheet", 7, None),
        MACHINE: ("machinery", (0.20, 0.20, 0.205), 1, 1.0, "machinery", 14, None),
        FINS: ("fins", (0.34, 0.33, 0.32), 1, 1.0, "ribs", 4, None),
        ACCENT: ("accent", accent, 0, 0.95, "armour", 18, None),
        SECOND: ("second", second, 0, 1.0, "sheet", 15, None),
        FIRE: ("fire", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (0.35, 0.62, 1.0, 26.0)),
        LAMP: ("lamp", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (1.0, 0.86, 0.66, 14.0)),
        RED: ("red lamp", (0.02, 0.0, 0.0), 0, 0.5, None, 1, (1.0, 0.07, 0.03, 14.0)),
        COIL: ("coil", (0.02, 0.02, 0.02), 0, 0.5, None, 1, coil),
    }


class Ship:
    def __init__(self, seed):
        self.things, self.marks, self.windows, self.cores, self.chance = [], [], [], [], random.Random(seed)

    def add(self, *things):
        for t in things:
            self.things.extend(t if isinstance(t, (list, tuple)) else [t])

    # book-begin: big-pieces
    def pieces(self, rows, aside, reach):
        """What the ship breaks into: for each row along z two pieces, left and right, around their own middle (big_piece in world.h). Whatever is small enough stays whole; the core is torn."""
        from shapes import copy
        cuts = [-1e9, *((a + b) / 2 for a, b in zip(rows, rows[1:])), 1e9]
        c = random.Random(77)
        out = []
        inner = [t for t in self.things if t not in self.core_things()]
        where = []
        for t in inner:
            p = np.array([v.co for v in t.data.vertices])
            where.append((p.mean(axis=0), np.ptp(p[:, 2])))
        for i, z in enumerate(rows):
            for side in (-1, 1):
                mine = [copy(t) for t, (m, long) in zip(inner, where) if cuts[i] <= m[2] < cuts[i + 1] and (m[0] >= 0) == (side > 0) and long < reach]
                for rings, stuff in self.cores:
                    if abs(np.mean([p.x for p in rings[0]])) > 2 and np.mean([p.x for p in rings[0]]) * side < 0:
                        continue
                    some = [r for r in rings if cuts[i] - 6 <= r[0].z <= cuts[i + 1] + 6]
                    if len(some) < 2:
                        continue
                    whole = abs(np.mean([p.x for p in rings[0]])) <= 2          # the one in the middle goes to both, torn along its length
                    torn = []
                    for k, r in enumerate(some):
                        q = [Vector((max(p.x * side, 0.0) * side if whole else p.x, p.y, p.z)) for p in r]
                        if k in (0, len(some) - 1):
                            q = [p + Vector((c.uniform(-0.6, 0.6), c.uniform(-0.6, 0.6), c.uniform(-3.5, 3.5))) for p in q]
                        torn.append(q)
                    mine.append(loft(torn, stuff))
                out.append([moved(t, Matrix.Translation((-aside * side, 0, -z))) for t in mine])
        return out

    def core_things(self):
        return [t for t in self.things if t.get("core")]
    # book-end: big-pieces

    def primitives(self, file, numbers, stuffs):
        out = primitives_of(file, self.things, [], numbers, stuffs, limit=32)
        if self.marks:
            out += primitives_of(file, [], self.marks, numbers, stuffs, MARKS, words.mark)
        if self.windows:
            out += primitives_of(file, [], self.windows, numbers, stuffs, WINDOWS, words.window)
        return out

    def sign(self, name, middle, right, up, high):
        """A mark on a surface; it is as wide as its picture asks for."""
        _, _, w, h = words.MARKS[name]
        r, u, m = Vector(right).normalized() * high * w / h / 2, Vector(up).normalized() * high / 2, Vector(middle)
        self.marks.append(([m - r - u, m + r - u, m + r + u, m - r + u], name))

    def pane(self, middle, right, up, wide, high, dark=0.35):
        r, u, m = Vector(right).normalized() * wide / 2, Vector(up).normalized() * high / 2, Vector(middle)
        number = self.chance.randrange(56, 64) if self.chance.random() < dark else self.chance.randrange(0, 56)
        self.windows.append(([m - r - u, m + r - u, m + r + u, m - r + u], number))

    def window_row(self, middle, right, normal, many, wide=1.15, high=0.85, gap=0.45, dark=0.35, rim=DARK):
        """Panes side by side in a rim that stands out a little."""
        r, n, m = Vector(right).normalized(), Vector(normal).normalized(), Vector(middle)
        u = n.cross(r).normalized()
        long = many * wide + (many - 1) * gap
        self.add(moved(box((0, 0, 0), (long + 0.7, high + 0.55, 0.36), rim, 0.10), frame(m, n, u)))
        for k in range(many):
            self.pane(m + r * (k * (wide + gap) - (long - wide) / 2) + n * 0.20, r, u, wide, high, dark)

    def lamp(self, at, normal, stuff=LAMP, size=0.30):
        self.add(moved(box((0, 0, 0.05), (size * 1.8, size * 1.8, 0.22), DARK, 0.05), frame(at, normal)), moved(box((0, 0, 0.22), (size, size, 0.16), stuff, 0.05), frame(at, normal)))

    def lamps(self, a, b, normal, many, stuff=LAMP, size=0.26):
        a, b = Vector(a), Vector(b)
        for k in range(many):
            self.lamp(a.lerp(b, k / max(many - 1, 1)), normal, stuff, size)

    def rail(self, a, b, normal, high=1.1):
        """A railing, as high as somebody's hip: nothing says better how large the rest is."""
        a, b, n = Vector(a), Vector(b), Vector(normal).normalized()
        many = max(2, round((b - a).length / 2.0) + 1)
        for h in (0.55, 1.0):
            self.add(pipe([a + n * high * h, b + n * high * h], 0.035, STEEL, 5))
        for k in range(many):
            p = a.lerp(b, k / (many - 1))
            self.add(pipe([p - n * 0.1, p + n * high], 0.035, STEEL, 5))

    # ---------------------------------------------------------------- what lies in the open
    def clump(self, place, normal, along, long, wide, deep):
        """Machinery on a patch of the core: long along `along`, wide across it, at most as high as the plates are thick."""
        c, m = self.chance, frame(place, normal, along)

        def put(thing):
            self.add(moved(thing, m))
        kind = c.choice(("pipes", "pipes", "boxes", "tanks", "fins", "boxes"))
        if kind == "fins" and min(long, wide) < 1.5:
            kind = "boxes"
        if kind == "fins":
            many = max(3, int(long / 0.55))
            for k in range(many):
                put(box((0, (k + 0.5) / many * long - long / 2, deep * 0.4), (wide * 0.86, 0.16, deep * 0.85), FINS))
            return
        if kind == "tanks" and wide > 1.6 and long > 3:
            r, many = min(deep * 0.75, 0.9), max(1, int(wide / (2.4 * min(deep * 0.75, 0.9))))
            for k in range(many):
                x = (k + 0.5) / many * wide - wide / 2
                l = long * c.uniform(0.55, 0.85)
                t = lathe([(0, -l / 2), (r * 0.6, -l / 2 + r * 0.12), (r, -l / 2 + r * 0.6), (r, l / 2 - r * 0.6), (r * 0.6, l / 2 - r * 0.12), (0, l / 2)], 14, (0, 0, 0), c.choice((STEEL, SHEET, SECOND)))
                put(moved(t, Matrix.Translation((x, 0, r * 0.45)) @ Matrix.Rotation(math.pi / 2, 4, "X")))
                for q in (-0.25, 0.25):
                    put(box((x, q * l, r * 0.45), (2.15 * r, 0.22, 2.1 * r), DARK, 0.1))
            return
        if kind != "boxes":
            x = -wide / 2 + 0.2
            while x < wide / 2 - 0.2:
                r = c.uniform(0.07, 0.26)
                a, b = -long / 2 * c.uniform(0.7, 1.0), long / 2 * c.uniform(0.7, 1.0)
                aside = c.uniform(-0.6, 0.6) if c.random() < 0.3 else 0
                h = r + c.uniform(0, max(0.05, deep - 2.2 * r))
                line = [(x, a, -0.1), (x, a, h), (x, (a + b) / 2, h), (x + aside, (a + b) / 2 + abs(aside) + 0.01, h), (x + aside, b, h), (x + aside, b, -0.1)] if aside else [(x, a, -0.1), (x, a, h), (x, b, h), (x, b, -0.1)]
                put(pipe(line, r, c.choice((STEEL, STEEL, DARK, ACCENT, SHEET)), 8, 2 * r))
                x += 2 * r + c.uniform(0.08, 0.5)
            return
        for _ in range(int(3 + long * wide / 5)):
            w, l, h = c.uniform(0.3, 0.42 * wide + 0.3), c.uniform(0.4, min(3.0, long * 0.4) + 0.4), deep * c.uniform(0.25, 1.0)
            put(box((c.uniform(-1, 1) * max(0, wide - w) / 2, c.uniform(-1, 1) * max(0, long - l) / 2, h / 2 - 0.05), (w, l, h + 0.1), c.choice((DARK, SHEET, STEEL, MACHINE, SECOND)), 0.07))


class Hull:
    """A body along z from outlines (x, y) that all have the same number of corners. Side k lies between corner k and the next."""

    def __init__(self, ship, keys, outline, deep=0.8):
        self.ship, self.keys, self.outline, self.deep = ship, keys, outline, deep
        self.low, self.high = keys[0][0], keys[-1][0]

    def ring(self, z):
        return [Vector((x, y, z)) for x, y in self.outline(*between(self.keys, z))]

    def at(self, k, z, b):
        r = self.ring(z)
        return r[k % len(r)].lerp(r[(k + 1) % len(r)], b)

    def normal(self, k, z, b=0.5):
        r = self.ring(z)
        middle = sum(r, Vector()) / len(r)
        e = 0.2
        across = r[(k + 1) % len(r)] - r[k % len(r)]
        along = self.at(k, min(z + e, self.high), b) - self.at(k, max(z - e, self.low), b)
        n = across.cross(along).normalized()
        return n if n.dot(self.at(k, z, b) - middle) > 0 else -n

    def core(self, steps=14, stuff=MACHINE, less=0.0):
        rings = []
        for i in range(steps + 1):
            z = self.low + (self.high - self.low) * i / steps
            r = self.ring(z)
            c = sum(r, Vector()) / len(r)
            near = min((p - c).length for p in r)
            rings.append([c + (p - c) * max(0.25, 1 - (self.deep + less) / max(near, 0.01)) for p in r])
        thing = loft(rings, stuff)
        thing["core"] = 1
        self.ship.add(thing)
        self.ship.cores.append((rings, stuff))

    def plate(self, k, z0, z1, b0, b1, stuff=ARMOUR, out=0.0, gap=0.09, cut=0.10):
        """One plate on side k. out: how far it stands above the outline."""
        z0, z1 = z0 + gap, z1 - gap
        wide = max((self.at(k, (z0 + z1) / 2, 1) - self.at(k, (z0 + z1) / 2, 0)).length, 0.05)
        b0, b1 = b0 + gap / wide, b1 - gap / wide
        if z1 - z0 < 0.3 or b1 - b0 < 0.02:
            return
        steps = max(1, int((z1 - z0) / 4))
        rings = []
        for i in range(steps + 1):
            z = z0 + (z1 - z0) * i / steps
            n = self.normal(k, z)
            d = cut if i == 0 else -cut if i == steps else 0
            s = cut / wide
            o, low = n * out, -n * (self.deep + 0.25)
            top = max(min(z + d, self.high), self.low)
            rings.append([self.at(k, z, b0) + low, self.at(k, z, b0) + o - n * cut, self.at(k, top, b0 + s) + o, self.at(k, top, b1 - s) + o, self.at(k, z, b1) + o - n * cut, self.at(k, z, b1) + low])
        first, last = [p.copy() for p in rings[0]], [p.copy() for p in rings[-1]]
        self.ship.add(loft([first, *rings[1:-1], last], stuff))

    def cover(self, sides, breaks, open_=0.12, stuffs=((ARMOUR, 1.0),), rows=1, rise=0.22, keep=()):
        """Plates over sides, from break to break along z. Some are left out, with machinery in the gap. keep: (side, z) places that must have a plate."""
        c = self.ship.chance
        for k in sides:
            many = rows if isinstance(rows, int) else rows.get(k, 1)
            for z0, z1 in zip(breaks, breaks[1:]):
                share = [0, 1] if many == 1 or c.random() < 0.25 else [0, *sorted(c.uniform(0.3, 0.7) if many == 2 else (j + 1) / many for j in range(many - 1)), 1]
                for b0, b1 in zip(share, share[1:]):
                    must = any(k == q and z0 <= z <= z1 for q, z in keep)
                    if not must and c.random() < open_:
                        z, b = (z0 + z1) / 2, (b0 + b1) / 2
                        n = self.normal(k, z)
                        wide = (self.at(k, z, b1) - self.at(k, z, b0)).length
                        self.ship.clump(self.at(k, z, b) - n * self.deep, n, self.at(k, z1, b) - self.at(k, z0, b), (z1 - z0) * 0.92, wide * 0.9, self.deep * 0.95)
                        continue
                    pick, name = c.random() * sum(s for _, s in stuffs), stuffs[-1][0]
                    for q, s in stuffs:
                        if pick < s:
                            name = q
                            break
                        pick -= s
                    self.plate(k, z0, z1, b0, b1, name, 0 if must else c.choice((0, 0, rise * 0.5, rise)))


# ---------------------------------------------------------------- drawn plates
def inset(line, by):
    """An outline (z, s), counted around, smaller by so much on all sides, with as many corners."""
    n, out = len(line), []
    p = [Vector(q) for q in line]
    turn = 1 if sum(p[i].x * p[(i + 1) % n].y - p[(i + 1) % n].x * p[i].y for i in range(n)) > 0 else -1
    for i in range(n):
        a, b = (p[i] - p[i - 1]).normalized(), (p[(i + 1) % n] - p[i]).normalized()
        na, nb = Vector((-a.y, a.x)) * turn, Vector((-b.y, b.x)) * turn
        m = na + nb
        out.append(p[i] + m / max(m.dot(na), 0.4) * by)
    return out


class Field:
    """A drawn plate on side k of a hull: corners cut, a rim that stands out, a sunken field within. Its places are (z, s) in metres: along the ship, and from the middle of the side towards its next corner."""

    def __init__(self, hull, k, z0, z1, b0=0.0, b1=1.0, cuts=(0, 0, 0, 0), stuff=ARMOUR, rim=SHEET, wide=0.55, out=0.25, sunk=0.22, gap=0.45):
        """cuts: how much is cut off at (z0, low), (z1, low), (z1, high), (z0, high)."""
        self.hull, self.k, self.ship, self.b0, self.b1 = hull, k, hull.ship, b0, b1
        z0, z1 = z0 + gap, z1 - gap
        self.z0, self.z1, self.out, self.sunk = z0, z1, out, sunk
        least = min(self.wide(z0), self.wide(z1), self.wide((z0 + z1) / 2)) - gap
        a, b, c, d = (min(q, 0.42 * least, 0.45 * (z1 - z0)) for q in cuts)
        places = sorted({z0, z1, *(z0 + q for q in (a, d) if q), *(z1 - q for q in (b, c) if q), *(z0 + (z1 - z0) * i / max(1, round((z1 - z0) / 5)) for i in range(1, max(1, round((z1 - z0) / 5))))})
        low, high = [], []
        for z in places:
            h = (self.wide(z) - gap) / 2
            low.append((z, -h + max(a - (z - z0), b - (z1 - z), 0))), high.append((z, h - max(d - (z - z0), c - (z1 - z), 0)))
        self.n = len(places)
        self.line = low + high[::-1]
        rings = [(self.line, -hull.deep - 0.2), (self.line, out - 0.12), (inset(self.line, 0.12), out), (inset(self.line, wide), out), (inset(self.line, wide + 0.12), out - sunk)]
        self.inner = inset(self.line, wide + 0.12)
        if rim:
            self.stack(rings, [rim, rim, rim, rim, stuff])
        else:
            self.stack(rings[:3], [stuff, stuff, stuff])
            self.inner, self.sunk = inset(self.line, 0.12), 0
        self.floor = out - self.sunk

    def wide(self, z):
        return (self.hull.at(self.k, z, self.b1) - self.hull.at(self.k, z, self.b0)).length

    def to(self, z, s, h=0.0):
        """A place on the hull, h above it."""
        z = min(max(z, self.hull.low), self.hull.high)
        a, b = self.hull.at(self.k, z, self.b0), self.hull.at(self.k, z, self.b1)
        return (a + b) / 2 + (b - a).normalized() * s + self.hull.normal(self.k, z) * h

    def stack(self, rings, stuffs):
        """A closed body from outlines at heights; the last substance is that of the lid."""
        n, m = 2 * self.n, self.n
        v = [self.to(*p, h) for line, h in rings for p in line]
        faces, kinds = [], []
        for r in range(len(rings) - 1):
            for i in range(n):
                j = (i + 1) % n
                faces.append((r * n + i, r * n + j, (r + 1) * n + j, (r + 1) * n + i)), kinds.append(stuffs[r])
        for r, kind in ((0, stuffs[0]), (len(rings) - 1, stuffs[-1])):
            for i in range(m - 1):
                faces.append((r * n + i, r * n + i + 1, r * n + n - 2 - i, r * n + n - 1 - i)), kinds.append(kind)
        self.ship.add(body(v, faces, kinds))

    def frame(self, z, s, h=0.0):
        return frame(self.to(z, s, h), self.hull.normal(self.k, z), (0, 0, -1))

    def span(self, z):
        """The lowest and highest s of the inner field at z."""
        low, high = self.inner[:self.n], self.inner[self.n:][::-1]

        def at(line):
            for p, q in zip(line, line[1:]):
                if p[0] <= z <= q[0]:
                    return p[1] + (q[1] - p[1]) * (z - p[0]) / max(q[0] - p[0], 1e-6)
            return line[0][1] if z < line[0][0] else line[-1][1]
        return at(low), at(high)

    def put(self, thing, z, s, h=0.0):
        self.ship.add(moved(thing, self.frame(z, s, self.floor + h)))

    def lines(self, step=1.3, z0=None, z1=None, lean=0.0, wide=0.09):
        """Fine dark lines across the field, as if it were made of strips."""
        z, end = (self.inner[0][0] if z0 is None else z0) + step, self.inner[self.n - 1][0] if z1 is None else z1
        while z < end - 0.4 * step:
            a, b = self.span(z)
            if b - a > 0.4:
                p, q = self.to(z - lean * a, a + 0.02, self.floor + 0.004), self.to(z - lean * b, b - 0.02, self.floor + 0.004)
                n = self.hull.normal(self.k, z)
                t = (q - p).normalized().cross(n) * wide / 2
                self.ship.add(body([p - t - n * 0.05, p + t - n * 0.05, q + t - n * 0.05, q - t - n * 0.05, p - t + n * 0.008, p + t + n * 0.008, q + t + n * 0.008, q - t + n * 0.008],
                                   [(0, 1, 2, 3), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)], DARK))
            z += step

    def stripe(self, z0, z1, lean=0.6, stuff=ACCENT, h=0.03):
        """A band of colour across the field, leaning."""
        (a0, b0), (a1, b1) = self.span(z0), self.span(z1)
        a, b = max(a0, a1), min(b0, b1)
        lo, hi = self.inner[0][0], self.inner[self.n - 1][0]

        def clip(z):
            return min(max(z, lo), hi)
        if b - a < 0.3:
            return
        c = [(clip(z0 + lean * a), a), (clip(z1 + lean * a), a), (clip(z1 + lean * b), b), (clip(z0 + lean * b), b)]
        v = [self.to(*p, self.floor + q) for q in (-0.1, h) for p in c]
        self.ship.add(body(v, [(0, 1, 2, 3), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)], stuff))

    def port(self, z, s, size=1.7):
        """A nozzle for turning, in a square pocket: the same on all ships."""
        r = size * 0.32
        self.put(box((0, 0, 0.05), (size, size, 0.34), DARK, 0.12), z, s)
        self.put(lathe([(r * 0.55, 0.0), (r * 1.25, 0.0), (r * 1.25, 0.36), (r * 1.0, 0.44), (r * 0.72, 0.30)], 20, (0, 0, 0), STEEL), z, s)
        self.put(lathe([(0, 0.1), (r * 0.6, 0.1), (r * 0.6, 0.26), (0, 0.30)], 14, (0, 0, 0), MACHINE), z, s)
        for x in (-1, 1):
            for y in (-1, 1):
                self.put(box((x * size * 0.40, y * size * 0.40, 0.24), (0.16, 0.16, 0.10), STEEL), z, s)

    def vents(self, z, s, many=6, long=2.0, step=0.75, glow=COIL):
        """Slots with something hot behind them, side by side along the ship."""
        self.put(box((0, 0, 0.0), (long + 0.5, many * step + 0.4, 0.30), DARK, 0.10), z, s)
        for k in range(many):
            y = (k + 0.5) * step - many * step / 2
            self.put(box((0, y, 0.12), (long, step * 0.42, 0.12), glow), z, s)
            self.put(moved(box((0, 0, 0), (long + 0.1, step * 0.75, 0.07), SHEET, 0.02), Matrix.Translation((0, y + step * 0.30, 0.34)) @ Matrix.Rotation(0.75, 4, "X")), z, s)

    def hatch(self, z, s, w=1.5, l=2.2):
        self.put(box((0, 0, 0.02), (w + 0.25, l + 0.25, 0.10), DARK, 0.03), z, s)
        self.put(box((0, 0, 0.06), (w, l, 0.16), SHEET, 0.05), z, s)
        self.put(pipe([(w * 0.28, -0.3, 0.12), (w * 0.28, -0.3, 0.26), (w * 0.28, 0.3, 0.26), (w * 0.28, 0.3, 0.12)], 0.035, STEEL, 5, 0.05), z, s)

    def teeth(self, low=True, step=0.8, size=0.30):
        """Small blocks in a row on the rim: they count the metres."""
        z = self.line[0][0] + 1.6
        while z < self.line[self.n - 1][0] - 1.6:
            row = self.line[:self.n] if low else self.line[self.n:][::-1]
            for p, q in zip(row, row[1:]):
                if p[0] <= z <= q[0]:
                    s = p[1] + (q[1] - p[1]) * (z - p[0]) / max(q[0] - p[0], 1e-6) + (0.32 if low else -0.32)
                    self.ship.add(moved(box((0, 0, 0.04), (0.34, size, 0.12), DARK, 0.02), self.frame(z, s, self.out)))
                    break
            z += step

    def upper(self, z0, z1, a, b, cut=0.8, stuff=SHEET, high=0.35):
        """A second plate, on the field: from z0 to z1, from a to b (shares of the field's width)."""
        c = min(cut, 0.4 * (z1 - z0))
        places = [z0, z0 + c, z1 - c, z1]
        low, high_ = [], []
        for i, z in enumerate(places):
            p, q = self.span(z)
            w = q - p
            e = c if i in (0, 3) else 0
            low.append((z, p + a * w + min(e, 0.3 * (b - a) * w))), high_.append((z, p + b * w - min(e, 0.3 * (b - a) * w)))
        line, n = low + high_[::-1], self.n
        self.n = 4
        self.stack([(line, self.floor - 0.1), (line, self.floor + high - 0.1), (inset(line, 0.1), self.floor + high)], [stuff, stuff, stuff])
        self.n = n


def breaks(chance, low, high, least, most):
    out = [low]
    while high - out[-1] > most + least:
        out.append(out[-1] + chance.uniform(least, most))
    if high - out[-1] > most:
        out.append((out[-1] + high) / 2)
    return [*out, high]


def nozzle(at, z0, z1, r0, r1, petals=20):
    """A large engine from z0 to z1: a ring of steel, plates of the bell outside, ribs inside, and the fire far in."""
    x, y = at
    long, out = z1 - z0, []
    for k in range(petals):
        a, h = 2 * math.pi * k / petals, math.pi / petals * 0.90
        rings = []
        for t in (0, 0.25, 0.6, 1.0):
            r, z = r0 + (r1 - r0) * t ** 1.3, z0 + long * t
            q = [(s * h, r + 0.0) for s in (-1, 0, 1)] + [(s * h, r - 0.28) for s in (1, 0, -1)]
            rings.append([(x + p * math.cos(a + b), y + p * math.sin(a + b), z) for b, p in q])
        out.append(loft(rings, DARK if k % 5 else STEEL))
        m = Vector((math.cos(a + h * 1.1), math.sin(a + h * 1.1), 0))
        o = Vector((x, y, 0))
        out.append(pipe([o + m * (r0 + 0.05) + Vector((0, 0, z0 - 0.4)), o + m * (r0 + (r1 - r0) * 0.25 + 0.22) + Vector((0, 0, z0 + long * 0.35)), o + m * (r1 + 0.02) + Vector((0, 0, z0 + long * 0.9))], 0.09, STEEL, 6))
    lining = [(r0 - 0.25, z0 - 0.6), (r1 - 0.25, z1 - 0.15), (r1 - 0.4, z1 - 0.15)]
    for k in range(9):
        t = (k + 1) / 9
        r = (r1 - 0.4) + (r0 * 0.66 - r1 + 0.4) * t
        z = z1 - 0.15 - (long * 0.85) * t
        lining += [(r + 0.16, z + long * 0.05), (r, z + long * 0.045), (r, z)]
    out.append(lathe(lining, 40, (x, y, 0), MACHINE))
    deep = z0 + long * 0.12
    out.append(lathe([(0, deep - 0.3), (r0 * 0.7, deep - 0.3), (r0 * 0.7, deep), (0, deep + 0.05)], 40, (x, y, 0), FIRE))
    for q in (0.52, 0.30):
        out.append(lathe([(r0 * q - 0.10, deep + 0.5), (r0 * q, deep + 0.3), (r0 * q + 0.10, deep + 0.5), (r0 * q, deep + 0.65)], 32, (x, y, 0), DARK))
    out.append(lathe([(0, deep), (r0 * 0.17, deep), (r0 * 0.15, deep + 0.6), (r0 * 0.05, deep + 1.5), (0, deep + 1.6)], 20, (x, y, 0), DARK))
    for k in range(6):
        a = 2 * math.pi * k / 6
        d = Vector((math.cos(a), math.sin(a), 0))
        o = Vector((x, y, deep + 0.45))
        out.append(pipe([o + d * r0 * 0.12, o + d * r0 * 0.68], 0.10, DARK, 6))
    out.append(lathe([(r0 - 0.3, z0 - 1.0), (r0 + 0.35, z0 - 1.0), (r0 + 0.45, z0 - 0.7), (r0 + 0.45, z0 + 0.1), (r0 + 0.2, z0 + 0.3), (r0 - 0.3, z0 + 0.3)], 40, (x, y, 0), STEEL))
    return out


def mount(ship, at, out, radius=2.6):
    """The ring that a turret sits in, on a socket."""
    m = frame(at, out)
    r = radius
    ship.add(moved(lathe([(r * 0.98, -1.2), (r * 1.55, -1.2), (r * 1.50, 0.15), (r * 1.28, 0.55), (r * 1.02, 0.55), (r * 0.98, 0.35)], 32, (0, 0, 0), DARK), m),
             moved(lathe([(0, -1.2), (r * 0.99, -1.2), (r * 0.99, -0.9), (0, -0.9)], 32, (0, 0, 0), MACHINE), m))
    for k in range(12):
        a = 2 * math.pi * k / 12
        ship.add(moved(box((0, 0, 0), (0.55, 0.30, 0.30), STEEL, 0.06), m @ Matrix.Rotation(a, 4, "Z") @ Matrix.Translation((r * 1.40, 0, 0.42))))


def turret(ship, radius=2.45, long=7.5, fat=0.30, apart=0.95):
    """A ball in a ring, so it may look anywhere: around the origin, its barrels along -z. In plates over a dark core, with an eye between the barrels."""
    r = radius
    ship.add(lathe([(0, -r * 0.93)] + [(r * 0.93 * math.sin(math.pi * k / 14), -r * 0.93 * math.cos(math.pi * k / 14)) for k in range(1, 14)] + [(0, r * 0.93)], 28, (0, 0, 0), DARK))
    # plates around the axis of the barrels, in three belts; the front one leaves a slot for them
    for a0, a1, many, stuff in ((0.62, 1.05, 8, ARMOUR), (1.10, 1.62, 10, ARMOUR), (1.67, 2.25, 8, SHEET)):
        for k in range(many):
            b0, b1 = 2 * math.pi * (k + 0.04) / many, 2 * math.pi * (k + 0.96) / many
            rings = []
            for i in range(4):
                a = a0 + (a1 - a0) * i / 3
                ring = [(q * math.sin(a) * math.cos(b), q * math.sin(a) * math.sin(b), -q * math.cos(a)) for q, bs in ((r, (b0, (b0 + b1) / 2, b1)), (r * 0.88, (b1, (b0 + b1) / 2, b0))) for b in bs]
                rings.append(ring)
            ship.add(loft(rings, ACCENT if stuff == ARMOUR and many == 8 and k in (1, 2) else stuff))
    for s in (1, -1):
        x = s * apart
        ship.add(box((x, 0, -r * 0.80), (1.15, 1.35, 1.7), STEEL, 0.18))
        ship.add(lathe([(0, -r * 0.7), (fat * 1.7, -r * 0.7), (fat * 1.7, -r - 1.6), (fat * 1.25, -r - 1.9), (fat * 1.0, -r - 2.0), (fat, -long * 0.94), (fat * 1.45, -long * 0.94), (fat * 1.45, -long * 1.04), (fat * 0.62, -long * 1.04), (fat * 0.60, -long * 0.9), (0, -long * 0.9)],
                       16, (x, 0, 0), STEEL))
        for k in range(5):
            z = -r - 0.35 - 0.28 * k
            ship.add(lathe([(fat * 1.5, z), (fat * 2.15, z), (fat * 2.15, z - 0.12), (fat * 1.5, z - 0.12)], 16, (x, 0, 0), DARK))
        ship.add(pipe([(x + s * 0.45, 0.35, -r * 0.7), (x + s * 0.5, 0.35, -r - 1.0), (x + s * 0.25, 0.15, -r - 1.75)], 0.07, ACCENT, 6))
    ship.add(box((0, 0.55, -r * 0.92), (0.55, 0.45, 0.7), DARK, 0.1), box((0, 0.55, -r * 0.92 - 0.36), (0.34, 0.22, 0.06), RED))
