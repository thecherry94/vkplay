"""How a hull that is one skin (flowing.py) looks as if it had been built: seams as thin as a finger, with steps in them, in fields that follow the ship's own lines; plates that differ a little; lids, slits and screws in them;
paint, dirt that air never took along, and what burns has blackened. All of it is worked out for each pixel of the ship's sheet from where on the ship it lies, in metres."""
import numpy as np

from shapes import NUMBER
import surface
from surface import BARE, DIRT, SOOT, mix, step


def rough_noise(p, seed=0, octaves=4, piece=250_000):
    """As in surface.py, but a piece of the sheet after the other: on its way each pixel needs a hundred times what comes out in the end, and a sheet of 4096 has eight million of them."""
    return np.concatenate([surface.rough_noise(p[i:i + piece], seed, octaves).astype(np.float32) for i in range(0, max(1, len(p)), piece)])


def tangents(n):
    a = np.where(np.abs(n[:, :1]) < 0.7, np.array([[1.0, 0, 0]], np.float32), np.array([[0, 0, 1.0]], np.float32))
    t = np.cross(n, a)
    t /= np.linalg.norm(t, axis=1)[:, None]
    return t.astype(np.float32), np.cross(n, t).astype(np.float32)


class Look:
    """What is known of each pixel while a ship is painted."""

    def __init__(self, t):
        many = len(t.at)
        self.t, self.p, self.n = t, t.at, t.normal
        self.t1, self.t2 = tangents(self.n)
        self.seam = np.full(many, 9.0, np.float32)           # metres to the nearest seam
        self.height = np.zeros(many, np.float32)             # metres; what is engraved or stands out
        self.dark = np.zeros(many, np.float32)               # the share of colour that is gone in it
        self.metal_spot = np.zeros(many, np.float32)         # heads of screws
        self.plate = np.zeros(many, np.int64)
        self.tint = np.ones(many, np.float32)
        self.gloss = np.zeros(many, np.float32)
        self.marks = np.zeros(many, np.float32)              # small writing
        self.taken = np.zeros(many, bool)                    # where something real is, such as a joint: no lid is engraved across it
        self.next = 1

    def slope(self, f, w, h=0.004):
        """How fast f(place) changes along the skin, in the two directions t1 and t2."""
        p, a, b = self.p[w], self.t1[w], self.t2[w]
        return np.stack(((f(p + h * a) - f(p - h * a)) / (2 * h), (f(p + h * b) - f(p - h * b)) / (2 * h)), 1).astype(np.float32)


# book-begin: fields
def field(look, w, u, v, box, seed, size=(0.9, 2.6), lines=(), calm=0.35, seam=0.0052, things=1.0, screws=0.35):
    """Divides the pixels w into plates. u, v: functions of the place, in about metres, which run across and along the ship as its creases do; a seam is where one of them has a value, but for the steps in it.
    box: (u0, u1, v0, v1). size: plates smaller than the first are not divided any more, larger than the second always. lines: seams that have to be: ("u" or "v", value)."""
    rng = np.random.default_rng(seed)
    at = np.flatnonzero(w)
    if len(at) == 0:
        return
    U, V = u(look.p[at]).astype(np.float32), v(look.p[at]).astype(np.float32)
    dU, dV = look.slope(u, at), look.slope(v, at)
    su, sv = 1 / max(float(np.median(np.linalg.norm(dU, axis=1))), 1e-6), 1 / max(float(np.median(np.linalg.norm(dV, axis=1))), 1e-6)

    def engrave(i, f, g, wide, deep):
        """A groove where f is 0; g: its slope along the skin."""
        d = np.abs(f) / np.maximum(np.linalg.norm(g, axis=1), 1e-6)
        k = at[i]
        look.seam[k] = np.minimum(look.seam[k], d)
        inside = 1 - step(wide * 0.45, wide * 1.15, d)
        look.dark[k] = np.maximum(look.dark[k], inside)
        look.height[k] = np.minimum(look.height[k], -deep * inside)
        return d

    def cut(i, box, axis, c, straight):
        """One seam through a plate, and the two plates it makes."""
        u0, u1, v0, v1 = box
        lo, hi, s_other, s_own = (u0, u1, su, sv) if axis == "v" else (v0, v1, sv, su)
        span = (hi - lo) * s_other
        if straight or span < 0.8 or rng.random() < 0.40:
            knots, values = [lo, hi], [0.0, 0.0]
        else:                                                                  # a step in it, over a short slant
            jump = float(rng.choice([-1, 1]) * rng.uniform(0.10, min(0.34, 0.22 * span))) / s_own
            a = lo + (hi - lo) * float(rng.uniform(0.22, 0.68))
            r = abs(jump) * s_own / s_other * float(rng.choice([0.6, 1.0, 1.0]))
            knots, values = [lo, a, a + r, hi], [0.0, 0.0, jump, jump]
            if span > 1.9 and rng.random() < 0.4 and a + 3 * r + 0.3 / s_other < hi:             # and back again
                q = a + r + float(rng.uniform(0.25, 0.6)) / s_other
                if q + r < hi:
                    knots, values = [lo, a, a + r, q, q + r, hi], [0.0, 0.0, jump, jump, 0.0, 0.0]
        x, y, dx, dy = (U[i], V[i], dU[i], dV[i]) if axis == "v" else (V[i], U[i], dV[i], dU[i])
        k = np.clip(np.searchsorted(knots, x) - 1, 0, len(knots) - 2)
        rise = np.diff(values) / np.maximum(np.diff(knots), 1e-9)
        f = y - c - np.interp(x, knots, values).astype(np.float32)
        d = engrave(i, f, dy - rise[k].astype(np.float32)[:, None] * dx, seam, 0.004)
        if rng.random() < screws:
            s = (x * s_other / 0.24)
            q = np.hypot((np.modf(s + 1000)[0] - 0.5) * 0.24, d - 0.042)
            put_screws(look, at[i], q, 0.0095)
        below = f < 0
        first, other = ((u0, u1, v0, c), (u0, u1, c, v1)) if axis == "v" else ((u0, c, v0, v1), (c, u1, v0, v1))
        return (i[below], first), (i[~below], other)

    def divide(i, box, deep):
        if len(i) < 40:
            return
        u0, u1, v0, v1 = box
        wide, long_ = (u1 - u0) * su, (v1 - v0) * sv
        most, least = max(wide, long_), min(wide, long_)
        if most < size[0] or deep > 9 or (most < size[1] and rng.random() < calm):
            return leaf(i, box, wide, long_)
        axis = "v" if long_ > wide * float(rng.uniform(0.75, 1.35)) else "u"
        a, b = (v0, v1) if axis == "v" else (u0, u1)
        k = float(rng.choice([0.5, 0.34, 0.66, 0.27, 0.73, 0.42]))
        for part, inner in cut(i, box, axis, a + (b - a) * k, False):
            divide(part, inner, deep + 1)

    def leaf(i, box, wide, long_):
        k = at[i]
        look.plate[k] = look.next
        look.next += 1
        r = rng.random(6)
        look.tint[k] = 1 + 0.17 * (r[0] - 0.5) - (0.20 if r[1] < 0.09 else 0.0)
        look.gloss[k] = 0.16 * (r[2] - 0.5) + (0.10 if r[1] < 0.10 else 0.0)
        if min(wide, long_) < 0.5 or rng.random() > things:
            return
        a, b = (U[i] - (box[0] + box[1]) / 2) * su, (V[i] - (box[2] + box[3]) / 2) * sv       # metres from its middle
        kind = rng.random()
        hw, hl = wide / 2, long_ / 2
        ox, oz = float(rng.uniform(-0.35, 0.35)) * hw, float(rng.uniform(-0.35, 0.35)) * hl
        if kind < 0.26:                                                         # a lid, with a screw in each corner and a latch
            w2, l2 = min(hw * 0.55, float(rng.uniform(0.16, 0.34))), min(hl * 0.55, float(rng.uniform(0.20, 0.45)))
            lid(look, k, a - ox, b - oz, w2, l2)
        elif kind < 0.31 and hw > 0.35:                                          # slits
            many, l2 = int(rng.integers(4, 8)), min(0.55 * hl, float(rng.uniform(0.12, 0.26)))
            for j in range(many):
                x = a - ox - (j - (many - 1) / 2) * 0.062 - 0.35 * (b - oz)
                q = np.maximum(np.abs(x) - 0.013, np.abs(b - oz) - l2)
                hole(look, k, q, 0.010)
        elif kind < 0.36:                                                        # three plugs
            for j in range(3):
                hole(look, k, np.hypot(a - ox - 0.085 * (j % 2), b - oz - 0.075 * j) - 0.024, 0.006, 0.7)
        if rng.random() < 0.20 and hw > 0.4 and hl > 0.4:                        # and what a crew reads beside it
            x, y = a + hw - 0.13, b - hl + 0.16
            for j in range(int(rng.integers(2, 5))):
                l2 = float(rng.uniform(0.05, 0.15))
                q = np.maximum(np.abs(x + 0.10 - l2 / 2) - l2 / 2, np.abs(y - 0.034 * j) - 0.0065)
                look.marks[k] = np.maximum(look.marks[k], 1 - step(-0.002, 0.004, q))

    every = [(np.arange(len(at)), box)]
    for axis, c in lines:
        done = []
        for i, b in every:
            lo, hi = (b[0], b[1]) if axis == "u" else (b[2], b[3])
            done += list(cut(i, b, axis, c, True)) if lo < c < hi else [(i, b)]
        every = done
    for i, b in every:
        divide(i, b, 0)
# book-end: fields


class Coat:
    """Which paint is where, with edges as soft as a pixel."""

    def __init__(self, many):
        self.colour, self.rough, self.metal = np.zeros((many, 3), np.float32), np.full(many, 0.5, np.float32), np.zeros(many, np.float32)

    def put(self, share, paint):
        w = np.asarray(share, np.float32)
        self.colour, self.rough, self.metal = mix(self.colour, paint[0], w), self.rough + (paint[1] - self.rough) * w, self.metal + (paint[2] - self.metal) * w


def over(x, at, soft=0.005):
    """0 before `at`, 1 behind it."""
    return step(at - soft, at + soft, x)


def chamfer(a, b, w, l, c):
    x, y = np.abs(a) - w, np.abs(b) - l
    return np.maximum(np.maximum(x, y), (x + y + c) * 0.7071)


def put_screws(look, k, q, r):
    on = 1 - step(r * 0.75, r * 1.2, q)
    ring = (1 - step(0.002, 0.0055, np.abs(q - r * 1.35)))
    look.metal_spot[k] = np.maximum(look.metal_spot[k], on)
    look.dark[k] = np.maximum(look.dark[k], 0.75 * ring)
    look.height[k] = np.where(on > 0.5, -0.0008, look.height[k])


def lid(look, k, a, b, w, l, latch=True):
    d = chamfer(a, b, w, l, min(w, l) * 0.24)
    if look.taken[k][d < 0.03].any():
        return
    inside = 1 - step(0.0030, 0.0085, np.abs(d))
    look.dark[k] = np.maximum(look.dark[k], inside)
    look.height[k] = np.minimum(look.height[k], -0.004 * inside)
    look.seam[k] = np.minimum(look.seam[k], np.abs(d))
    look.tint[k] = np.where(d < 0, look.tint[k] * 0.955, look.tint[k])
    put_screws(look, k, np.hypot(np.abs(a) - w + 0.055, np.abs(b) - l + 0.055), 0.0095)
    if latch:
        hole(look, k, np.maximum(np.abs(a) - min(0.05, 0.3 * w), np.abs(b - 0.55 * l) - 0.014), 0.006, 0.8)


def hole(look, k, q, deep, dark=1.0):
    if look.taken[k][q < 0.03].any():
        return
    on = 1 - step(-0.003, 0.0045, q)
    look.dark[k] = np.maximum(look.dark[k], dark * on)
    look.height[k] = np.minimum(look.height[k], -deep * on)


def used(look, k, colour, rough, metal, coated, layer, letters, warns, burnt, hands, worn):
    """These pixels as years have left them."""
    p, n, many = look.p[k], look.n[k], len(look.p[k])
    tint, gloss, marks, seam, metal_spot, dark = (a[k] for a in (look.tint, look.gloss, look.marks, look.seam, look.metal_spot, look.dark))
    n1, n2, n3 = rough_noise(p * 0.55, 1, 4), rough_noise(p * 5, 5, 3), rough_noise(p * 38, 9, 2)
    flow = rough_noise(p * np.array((6.0, 6.0, 0.42), np.float32), 13, 3)                       # runs back along the ship
    fine = rough_noise(p * np.array((34.0, 34.0, 2.2), np.float32), 17, 2)
    colour = colour * (tint * (0.965 + 0.07 * n1))[:, None]
    rough = rough + gloss + 0.13 * (n1 - 0.5) + 0.06 * (flow - 0.5) + 0.05 * (fine - 0.5)
    inner = (n[:, 0] * p[:, 0] < 0) & (np.abs(n[:, 0]) > 0.6)           # the side of a pod that looks to the hull: what is written outside does not show there as well
    layer = {k: np.where(inner, 0, v) for k, v in layer.items()}
    light = colour.mean(axis=1) > 0.13
    colour = mix(colour, warns[0], layer["line"] * 0.94)
    colour = mix(colour, warns[1], layer["warn"] * 0.94)
    ink = np.where(light[:, None], np.float32(letters[0]), np.float32(letters[1]))
    words = np.maximum(layer["words"], 0.62 * marks) * (0.80 + 0.35 * step(0.30, 0.55, n2 * 0.6 + fine * 0.4))       # printed on, and no longer everywhere
    colour = colour + (ink - colour) * np.clip(words, 0, 0.95)[:, None]
    # Dirt lies beside seams, and runs back from them; around what hands open there is more of it.
    x = np.stack((np.abs(p[:, 0]), p[:, 1], p[:, 2]), 1)
    touched = np.zeros(many, np.float32)
    for at, r in hands:
        touched = np.maximum(touched, np.exp(-(np.linalg.norm(x - np.array(at, np.float32), axis=1) / r) ** 2 * 1.6))
    beside = np.exp(-seam / 0.035) * (0.35 + 0.9 * step(0.35, 0.75, n2))
    streaks = (1 - 0.9 * np.abs(n[:, 2])) * step(0.52, 0.80, flow) * step(0.40, 0.70, n1) * (0.5 + 0.8 * fine)
    dirt = np.clip(worn * (0.30 * beside + 0.42 * streaks + 0.24 * touched * step(0.35, 0.8, n2)), 0, 0.6)
    colour, rough = mix(colour, np.array(DIRT) * 0.8, dirt), rough + 0.22 * dirt
    # Worn: thin and bright along seams that look ahead, and only here and there.
    want = step(0.020, 0.004, seam) * step(0.60, 0.80, n1 * 0.5 + n2 * 0.5 + 0.10 * touched) * step(0.42, 0.62, n3) * coated * worn
    colour, rough, metal = mix(colour, np.array(BARE) * np.float32(0.8), want * 0.85), rough + (0.30 - rough) * want, metal + (1 - metal) * want * 0.9
    scratch = step(0.80, 0.90, rough_noise(p * np.array((60.0, 60.0, 1.1), np.float32), 31, 2)) * step(0.50, 0.68, n1) * coated * worn
    colour, rough = mix(colour, np.array(BARE) * np.float32(0.7), scratch * 0.22), rough - 0.05 * scratch
    soot = np.zeros(many, np.float32)
    for at, r, much in burnt:
        d = x - np.array(at, np.float32)
        d[:, 2] = np.where(d[:, 2] > 0, d[:, 2] * 0.42, d[:, 2] * 1.4)
        soot = np.maximum(soot, much * np.exp(-(np.linalg.norm(d, axis=1) / r) ** 2 * 1.4) * (0.40 + 0.9 * flow))
    soot = np.clip(soot, 0, 0.85)
    colour, rough, metal = mix(colour, SOOT, soot), rough + 0.28 * soot, metal * (1 - 0.6 * soot)
    # What is engraved, last.
    spot = metal_spot
    colour, rough, metal = mix(colour, (0.30, 0.30, 0.30), 0.8 * spot), rough + (0.36 - rough) * 0.8 * spot, metal + (1 - metal) * 0.8 * spot
    colour, rough, metal = colour * (1 - 0.80 * dark)[:, None], rough + (0.80 - rough) * 0.8 * dark, metal * (1 - 0.8 * dark)
    return colour, rough, metal


def finished(look, colour, rough, metal, coated, drawn, letters, warns, burnt, hands, worn=1.0, piece=500_000):
    """Colour, roughness, metal and slopes out of all that. coated: 0 to 1, where there is a coat that can wear off. Every pixel for itself, so a piece of the sheet after the other: what is worked out on the way takes ten times the room of what stays."""
    t, p = look.t, look.p
    many = len(p)
    look.t1 = look.t2 = None                                           # there are no more fields to come
    layer = {k: drawn.seen(t, k) if any(k == key[1] for key in drawn.layers) else np.zeros(many, np.float32) for k in ("line", "warn", "words")}
    for i in range(0, many, piece):
        k = slice(i, i + piece)
        colour[k], rough[k], metal[k] = used(look, k, colour[k], rough[k], metal[k], coated[k], {n: a[k] for n, a in layer.items()}, letters, warns, burnt, hands, worn)
    # Plates are not flat: each is pulled in a little where it is fixed, and that is what one sees in the light that runs over it.
    pillow = -0.0016 * np.exp(-look.seam / 0.09) + 0.0022 * (rough_noise(p * 1.1, 41, 2) - 0.5)
    sx, sy = t.slopes((look.height + pillow).astype(np.float32))
    lean = np.stack((-np.clip(sx, -1.2, 1.2), np.clip(sy, -1.2, 1.2), np.ones(many, np.float32)), 1)
    lean /= np.linalg.norm(lean, axis=1)[:, None]
    return colour, np.clip(rough, 0.12, 0.95), np.clip(metal, 0, 1), lean


def lettered(drawing, view, layer, words, at, high, turn=0.0):
    """Words in the typeface of the game's displays (cmake/Fonts.cmake): `at` their middle, `high` the height of a capital in metres, turned by degrees against the clock."""
    import glob
    import os
    from PIL import Image, ImageDraw, ImageFont
    found = sorted(glob.glob(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "build", "fonts-*", "Rajdhani-Bold.ttf")))
    if not found:
        raise RuntimeError("the typeface is not there: build the program once (cmake/Fonts.cmake fetches it)")
    font = ImageFont.truetype(found[0], round(high * drawing.SCALE / 0.64))
    box = font.getbbox(words)
    stamp = Image.new("L", (box[2] - box[0] + 8, box[3] - box[1] + 8), 0)
    ImageDraw.Draw(stamp).text((4 - box[0], 4 - box[1]), words, font=font, fill=255)
    stamp = stamp.rotate(turn, expand=True, resample=Image.BICUBIC)
    drawing.pen(view, layer)
    picture = drawing.layers[view, layer][0]
    x, y = drawing.pixel(view, *at)
    picture.paste(255, (round(x - stamp.width / 2), round(y - stamp.height / 2)), stamp)
