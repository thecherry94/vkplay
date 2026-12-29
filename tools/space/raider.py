"""What all ships of the raiders have in common, so that one knows them by their shadow: flat armour with sharp edges, a back of
overlapping plates, slits that glow instead of a canopy, engines with their insides bare between the plates, wings like claws that point ahead."""
import math
import random

import numpy as np
from mathutils import Matrix, Vector

import kit
from shapes import (Skin, armour, beam, box, cut, drop, frame, groove, grown, joined, laid, lathe, loft, mirrored, moved, pipe, prism, rectangle, rounded, thin, tube)
from yard import Smooth


def shift(x, y, z):
    return Matrix.Translation((x, y, z))


def flipped(where):
    return Vector((-where[0].x, *where[0].yz)), Vector((-where[1].x, *where[1].yz))


# ---------------------------------------------------------------- bodies

#   z, half, chine, edge, top, flat, shoulder x, shoulder y, bottom, flat below, corner below x, corner below y
def facets(keys, z, worn=0.05):
    """The outline of a hull at z: flat sides, straight from key to key, edges only as round as they are worn."""
    k = np.array(keys, float)
    half, chine, edge, top, flat, sx, sy, bottom, bf, bx, by = (np.interp(z, k[:, 0], k[:, i]) for i in range(1, 12))
    right = rounded([(0, top), (flat, top), (sx, sy), (half, chine + edge), (half, chine - edge), (bx, by), (bf, bottom), (0, bottom)], [worn, worn, worn * 0.7, worn * 0.7, worn, worn], 1)
    return [(x, y, z) for x, y in right] + [(-x, y, z) for x, y in right[-2:0:-1]]


class Body:
    """A large part while it is being worked on: its surface as it was, and all that will be taken out of it at once. `centre`: it lies across the middle, so both of its sides are cut."""

    def __init__(self, ship, thing, centre=False, plates=0.03, middle=(0, 0), unit=1.0):
        self.ship, self.thing, self.centre, self.middle, self.unit = ship, thing, centre, middle, unit
        self.skin, self.smooth, self.fat, self.core = Skin(thing), Smooth(thing), grown(thing, plates), grown(thing, -0.03)
        self.tools, self.lines = [], []

    def at(self, view, a, b):
        found = self.skin.around(math.radians(a), b, middle=self.middle) if view == "around" else getattr(self.skin, view)(a, b)
        if found is None:
            raise ValueError(f"nothing there: {view} {a:.2f} {b:.2f}")
        return found

    def share(self, view, a):
        return "centre" if self.centre and view in ("top", "bottom") and abs(a) < 1e-6 else "half"

    def tool(self, thing, twice):
        self.tools.append(thing)
        if twice:
            self.tools.append(mirrored(thing))

    def open(self, view, a, b, w, l, deep, seed=0, slats=0, forward=(0, 0, -1), stuff="steel", lean=0.6, crowd=1.0):
        """A pocket with pipes and boxes in it, or with slats."""
        m, share = frame(*self.at(view, a, b), forward), self.share(view, a)
        self.tool(moved(kit.pocket(w, l, deep, 0.03 * self.unit, "dark" if slats else "bay"), m), self.centre and share == "half")
        u = self.unit                                                    # pipes as thick as the ship is large
        self.ship.add(moved(kit.louvres(w, l, slats, deep, stuff, lean) if slats else moved(kit.bay((w - 0.01) / u, (l - 0.01) / u, deep / u, seed, crowd), Matrix.Scale(u, 4)), m), "bays", "frame", share, tile=True)

    def joint(self, view, points, wide=0.028, deep=0.032, closed=False):
        turn = [(math.radians(a), b) for a, b in points] if view == "around" else points
        line = self.skin.line(view, turn, 0.5 if view == "around" else 0.3, closed, **({"middle": self.middle} if view == "around" else {}))
        if closed and len(line) > 2:
            line = line[:-1] if (line[0][0] - line[-1][0]).length < 1e-4 else line
        across = view == "around" and closed or all(abs(p[0]) < 1e-6 for p in points)
        self.lines.append(groove(line, wide * self.unit, deep * self.unit, closed))
        if self.centre and not across and view != "around":
            self.lines.append(groove([flipped(p) for p in line], wide * self.unit, deep * self.unit, closed))

    def ring(self, z, wide=0.032, deep=0.036):
        self.joint("around", [(a, z) for a in np.arange(0, 360, 1.5)], wide, deep, True)

    def lid(self, view, a, b, w, l, corner=0.05):
        self.joint(view, [(a + p, b + q) for p, q in rectangle(w, l, corner * self.unit)], 0.018, 0.022, True)

    def plate(self, outline, view, low=None, high=None, share="both"):
        self.ship.add(armour(self.fat, outline, view, low=low, high=high, core=self.core), "armour", "hull", share, skin=Smooth(self.fat))

    def lay(self, thing, view, a, b, part="fittings", tile=True, forward=(0, 0, -1), lift=0.0, limit=35.0):
        self.ship.add(laid(thing, self.at(view, a, b), forward, lift), part, "frame", self.share(view, a), tile=tile, limit=limit)

    def done(self, part, sheet="hull", share="centre", inside=()):
        """All cuts, and what lies inside of others (their cores) goes."""
        if self.tools:
            cut(self.thing, self.tools)
        if self.lines:
            cut(self.thing, self.lines)
        for other in inside:
            cut(self.thing, other.core, keep=True)
        self.ship.add(self.thing, part, sheet, share, skin=self.smooth)
        drop(self.fat)

    def forget(self):
        drop(self.core)


# ---------------------------------------------------------------- a back of plates

# book-begin: back
def back(ship, line, many, high, seed=3, over=0.32):
    """Plates that lie over each other like slates, each lifted at its end. line: (z, y, half width) from front to rear."""
    k, c = np.array(line, float), random.Random(seed)
    ends = np.linspace(k[0, 0], k[-1, 0], many + 1)
    on = lambda z: [float(np.interp(z, k[:, 0], k[:, i])) for i in (1, 2)]
    for z0, z1 in zip(ends, ends[1:]):
        long = z1 - z0
        rings = []
        for z, lift, w in ((z0, 0.10, 0.62), (z0 + 0.30 * long, 0.50, 0.90), (z1 - 0.10 * long, 0.96, 1.0), (z1 + over * long, 1.0, 0.94), (z1 + over * long + 0.05 * high, 0.86, 0.90)):
            y, half = on(min(z, k[-1, 0]))
            half, h = half * w, high * lift
            rings.append([(half * a, y + h * b - (0.45 * high if b < 0 else 0), z + (0.16 * long * (1 - abs(a)) if z > z1 else 0)) for a, b in ((0, 1), (0.30, 1), (0.78, 0.55), (1, 0.05), (1, -0.4), (-1, -0.4), (-1, 0.05), (-0.78, 0.55), (-0.30, 1))])
        ship.add(loft(rings), "back", "hull", "centre", limit=22)
        y, half = on(z1)
        for x in (0.42, 0.66):                                          # bolts near the edge that sticks out
            ship.add(laid(tube(0.045 * high / 0.3, 0.05, 6, (0, 0, -0.02), "steel", 0.008), (Vector((half * x, y + high * (1.0 - 0.85 * (x - 0.30)), z1 + 0.02 * long)), Vector((0.75, 1, 0)))), "bolts", "frame", "half", tile=True)
        if c.random() < 0.6:                                            # what runs under them shows at the side
            r = 0.05 * high / 0.3
            ship.add(pipe([(half * 0.9, y - 0.1 * high, z0 + 0.1 * long), (half * 1.10, y + 0.06 * high, z0 + 0.3 * long), (half * 1.10, y + 0.06 * high, z1), (half * 0.9, y - 0.1 * high, z1 + 0.25 * long)], r, c.choice(("copper", "rubber", "steel")), 8), "hoses", "frame", "half", tile=True)
# book-end: back


# ---------------------------------------------------------------- eyes

def eyes(ship, body, places, view="side"):
    """Slits in an armoured hood: dark glass, and a line of light along the lower edge. places: (a, b, height, length)."""
    for a, b, high, long in places:
        w = body.at(view, a, b)
        m = frame(*w)
        centre = body.share(view, a)
        body.tool(moved(prism(rectangle(high, long, 0.3 * high), -0.10, 0.15, "gap"), m), body.centre and centre == "half")
        ship.add(moved(box((0, 0, -0.045), (high * 1.02, long, 0.012), "glass"), m), "eyes", "glass", centre, tile=True)
        low = (1 if m.to_3x3().col[0].y < 0 else -1) if view == "side" else 0
        ship.add(moved(box((low * high * 0.36, 0, -0.030), (high * 0.13, long * 0.9, 0.02), "light"), m), "eyes", "light", centre, tile=True)


# ---------------------------------------------------------------- engines

def fan(ship, at, r, z, blades=22, share="half"):
    x, y = at
    things = [tube(r, 0.05, 28, (x, y, z + 0.14 * r), "gap"), lathe([(0.70 * r, z - 0.12 * r), (r, z - 0.12 * r), (r, z), (0.70 * r, z)], 36, (x, y, 0), "steel"),
              lathe([(0, z - 0.45 * r), (0.07 * r, z - 0.42 * r), (0.20 * r, z - 0.2 * r), (0.24 * r, z), (0, z)], 20, (x, y, 0), "orange")]
    for k in range(blades):
        things.append(moved(box((0.46 * r, 0, 0), (0.56 * r, 0.13 * r, 0.015 * r), "metal", 0, Matrix.Rotation(0.75, 3, "X")), shift(x, y, z - 0.02 * r) @ Matrix.Rotation(2 * math.pi * k / blades, 4, "Z")))
    ship.add(things, "fan", "frame", share, tile=True)


def shell(at, a0, a1, z0, z1, r, thick, sides, lean=0.0):
    """A plate around an engine, bent in flat pieces from angle a0 to a1 (degrees); its corners are cut."""
    x, y = at
    arc = [math.radians(a) for a in np.linspace(a0, a1, sides + 1)]
    short = 0.10 * (z1 - z0)
    rings = []
    for z, grow, less in ((z0, -0.4 * thick, 1), (z0 + 0.6 * thick, 0.0, 1), (z1 - 0.6 * thick, lean, 1), (z1, lean - 0.4 * thick, 1)):
        outer = [(x + (r + grow) * math.cos(a), y + (r + grow) * math.sin(a), z + (short if i in (0, sides) and z < 0.5 * (z0 + z1) else -short if i in (0, sides) else 0)) for i, a in enumerate(arc)]
        inner = [(x + (r - thick) * math.cos(a), y + (r - thick) * math.sin(a), z + (short if i in (0, sides) and z < 0.5 * (z0 + z1) else -short if i in (0, sides) else 0)) for i, a in enumerate(arc)]
        rings.append(outer + inner[::-1])
    return loft(rings)


# book-begin: bare-engine
def engine(ship, at, end, front, s=1.0, share="half", plates=(), seed=5, petals=16):
    """An engine without a skin: a drum with rings, tanks and pipes, and flat plates over a part of it. s: its size, 1 for a nozzle of 0.75 metres; from z = front to z = end."""
    x, y = at
    c = random.Random(seed)
    z0 = end - 1.44 * s
    o = Vector((x, y, 0))
    way = lambda a: Vector((math.cos(a), math.sin(a), 0))
    drum = [(0, front)]
    z = front
    while z < z0 - 0.35 * s:                                            # broad and narrow by turns
        long = c.uniform(0.35, 0.95) * s
        r = c.choice((0.66, 0.72, 0.78)) * s
        stop = min(z + long, z0 - 0.1 * s)
        drum += [(r - 0.04 * s, z + 0.01), (r, z + 0.04 * s), (r, stop - 0.05 * s), (r - 0.04 * s, stop - 0.02 * s), (0.58 * s, stop - 0.015 * s), (0.58 * s, stop + 0.03 * s)]
        z = stop + 0.04 * s
    drum += [(0.86 * s, z0 - 0.08 * s), (0.90 * s, z0 - 0.05 * s), (0.90 * s, z0 + 0.02 * s), (0, z0 + 0.02 * s)]
    ship.add(lathe(drum, 32, (x, y, 0), "heat"), "drum", "frame", share, limit=30, weight=0.8)
    for k in range(int(15 * s ** 0.5)):                                 # pipes along it, each with a step somewhere
        a = 2 * math.pi * (k + c.uniform(-0.3, 0.3)) / int(15 * s ** 0.5)
        r, d, q = c.choice((0.022, 0.03, 0.042)) * s, way(a), way(a + c.uniform(-0.16, 0.16))
        h = 0.79 * s + r
        m = c.uniform(front + 0.3 * (z0 - front), front + 0.7 * (z0 - front))
        ship.add(pipe([o + d * 0.6 * s + Vector((0, 0, front + 0.1 * s)), o + d * h + Vector((0, 0, front + 0.3 * s)), o + d * h + Vector((0, 0, m)), o + q * h + Vector((0, 0, m + 0.25 * s)), o + q * h + Vector((0, 0, z0 - 0.35 * s)), o + q * 0.7 * s + Vector((0, 0, z0 - 0.12 * s))], r, c.choice(("steel", "copper", "dark", "steel", "blanket")), 8),
                 "ribs", "frame", share, tile=True)
    for k in range(int(8 * s ** 0.5)):                                  # boxes and tanks between them
        a, q = c.uniform(0, 2 * math.pi), c.uniform(front + 0.5 * s, z0 - 0.8 * s)
        m = frame(o + way(a) * 0.80 * s + Vector((0, 0, q)), way(a))
        ship.add(moved(box((0, 0, 0), (c.uniform(0.18, 0.34) * s, c.uniform(0.25, 0.6) * s, 0.16 * s), c.choice(("steel", "dark", "metal", "orange")), 0.02 * s), m), "ribs", "frame", share, tile=True)
    many = max(2, int((z0 - front) / (1.05 * s)))
    for k in range(many):                                               # hoops that carry the plates
        q = front + (z0 - front) * (k + 0.6) / many
        ship.add(lathe([(0.80 * s, q - 0.05 * s), (0.925 * s, q - 0.04 * s), (0.925 * s, q + 0.04 * s), (0.80 * s, q + 0.05 * s)], 32, (x, y, 0), "steel"), "ribs", "frame", share, tile=True, limit=30)
    for a0, a1, p0, p1, sides in plates:
        ship.add(shell(at, a0, a1, p0, p1, 1.02 * s, 0.065 * s, sides, 0.03 * s), "shells", "hull", "both" if share == "half" else share, limit=20)
        wide = math.radians(a1 - a0)
        for q in (p0 + 0.16 * s, p1 - 0.16 * s):                        # bolts along both ends, where it is held
            for i in range(max(2, int(wide * 3.2))):
                b = math.radians(a0) + wide * (i + 0.5) / max(2, int(wide * 3.2))
                ship.add(moved(tube(0.032 * s, 0.05 * s, 6, (0, 0, -0.02 * s), "steel", 0.008 * s), frame(o + way(b) * 1.02 * s + Vector((0, 0, q)), way(b))), "bolts", "frame", share, tile=True)
    parts = kit.nozzle(at, z0, end, 0.93 * s, 0.765 * s, petals, 0.55 * s, seed)
    ship.add(parts["petals"], "petals", "frame", share, limit=30)
    ship.add(parts["inside"], "throat", "frame", share, limit=30, weight=0.8)
    ship.add(parts["glow"], "glow", "glow", share, tile=True, limit=40)
# book-end: bare-engine


def cannon(ship, at, muzzle, house, s=1.0):
    """A barrel in a jacket that ends in a brake, from z = muzzle back to its house. It is a thing of its own, <ship>_gun: it slides out of its house."""
    gun = dict(moves=f"{ship.name}_gun")
    x, y = at
    z = lambda q: muzzle + q * s
    st = "steel"
    profile = [(0.05, 0.10), (0.062, 0), (0.115, 0), (0.13, 0.03), (0.13, 0.44), (0.112, 0.48), (0.078, 0.50)]
    long = (house - muzzle) / s
    profile += [(0.078, 0.45 * long), (0.115, 0.45 * long + 0.05), (0.122, 0.45 * long + 0.10), (0.122, long - 0.35), (0.15, long - 0.28), (0.15, long), (0.05, long)]
    ship.add(lathe([(r * s, z(q)) for r, q in profile], 20, (x, y, 0), ["gap", "heat", "heat", "heat", "heat", "heat", st, st, st, st, st, st, st, "gap"]), "barrel", "frame", "half", limit=30, **gun)
    for k in range(2):
        for a in (30, 150, 270):
            ship.add(moved(box((0.127 * s, 0, 0), (0.012 * s, 0.07 * s, 0.09 * s), "gap"), shift(x, y, z(0.13 + 0.16 * k)) @ Matrix.Rotation(math.radians(a), 4, "Z")), "barrel", "frame", "half", tile=True, **gun)
    for q in np.arange(0.5 * long + 0.1, long - 0.4, 0.34):
        for a in range(0, 360, 60):
            ship.add(moved(box((0.12 * s, 0, 0), (0.012 * s, 0.045 * s, 0.22 * s), "gap"), shift(x, y, z(q)) @ Matrix.Rotation(math.radians(a + 30), 4, "Z")), "barrel", "frame", "half", tile=True, **gun)
    ship.add(pipe([(x, y - 0.13 * s, z(long)), (x, y - 0.16 * s, z(0.8 * long)), (x, y - 0.155 * s, z(0.47 * long)), (x, y - 0.08 * s, z(0.42 * long))], 0.022 * s, "steel", 8), "barrel", "frame", "half", tile=True, **gun)


# ---------------------------------------------------------------- claws

def claw(ship, stations, unit=1.0, bites=(), inside=(), part="wing", plates=0.024):
    """A wing that is bent ahead and ends in a point. stations: (x, front z, rear z, y, half thickness) from the root to the tip. Returns the body, to be worked on, and where its edges are."""
    k = np.array(stations, float)
    on = lambda x, share: (x, float(np.interp(x, k[:, 0], k[:, 1]) * (1 - share) + np.interp(x, k[:, 0], k[:, 2]) * share))
    rise = (k[-1, 3] - k[0, 3]) / (k[-1, 0] - k[0, 0])
    slab = kit.blade([((x, y, f), (x, y, r), (-rise, 1, 0), t) for x, f, r, y, t in stations], section=((0.0, 0.10), (0.10, 0.62), (0.34, 1.0), (0.70, 0.90), (1.0, 0.16)))
    body = Body(ship, slab, plates=plates, unit=unit)
    for x, w, deep in bites:                                            # pieces that are missing at the rear edge
        z = on(x, 1.0)[1]
        cut(body.thing, loft([[(x - w / 2, h, z + 0.4 * unit), (x - 0.12 * w, h, z - deep), (x + 0.30 * w, h, z - 0.8 * deep), (x + w / 2, h, z + 0.4 * unit)] for h in (-8, 8)], "edge"))
    return body, on
