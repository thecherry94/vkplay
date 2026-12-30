"""Paints what large hulls are covered with, 40 metres of it, 2048 x 2048, and it goes on without a seam: large drawn plates with cut corners, a raised light rim and a sunken field; between them dark bands in which
the machines lie; small things in clumps, and calm fields beside them. Philipp's measure is a station of Elite Dangerous, and what makes one is written in docs/superpowers/plans/2026-12-30-corvettes-workshop-harbour-look.md.

    python3 tools/space/panels.py assets/models/space/station/textures

Writes plate_color.jpg, plate_normal.png and plate_orm.jpg (occlusion, roughness, metal), and the same with rows of windows: hull_color.jpg, hull_normal.png, hull_orm.jpg and hull_light.png, what shines: rooms
with people in them. Needs numpy and Pillow.
"""
import pathlib
import sys

import numpy as np
from PIL import Image, ImageDraw

N, METRES = 2048, 40.0
PX = N / METRES                                 # pixels in a metre
rng = np.random.default_rng(20261230)
ROWS = (12.5, 6.5, 13.5, 7.5)                   # metres: how high the rows of plates are


class Sheet:
    """What a surface is, for each pixel: metres of height, how light its paint is, how rough, how much metal, how much of the second colour, and what shines."""

    def __init__(self, high):
        self.h = high
        self.height, self.tone = np.full((high, N), -0.30, np.float32), np.full((high, N), 0.16, np.float32)
        self.rough, self.metal = np.full((high, N), 0.55, np.float32), np.full((high, N), 0.35, np.float32)
        self.warm, self.light = np.zeros((high, N), np.float32), np.zeros((high, N, 3), np.float32)

    def all(self):
        return self.height, self.tone, self.rough, self.metal, self.warm, self.light

    def fill(self, where, height=None, tone=None, rough=None, metal=None, warm=None):
        for a, v in ((self.height, height), (self.tone, tone), (self.rough, rough), (self.metal, metal), (self.warm, warm)):
            if v is not None:
                a[where] = v

    def rect(self, x, y, w, h):
        """In metres."""
        x0, y0 = int(round(x * PX)), int(round(y * PX))
        return slice(max(y0, 0), min(int(round((y + h) * PX)), self.h)), slice(max(x0, 0), min(int(round((x + w) * PX)), N))

    def shape(self, corners):
        m = Image.new("L", (N, self.h), 0)
        ImageDraw.Draw(m).polygon([(x * PX, y * PX) for x, y in corners], fill=1)
        return np.asarray(m, bool)

    def round(self, x, y, r):
        yy, xx = np.ogrid[:self.h, :N]
        return (xx - x * PX) ** 2 + (yy - y * PX) ** 2 < (r * PX) ** 2


def cut_box(x, y, w, h, cuts, by=0.0):
    """A box without its corners (upper left, upper right, lower right, lower left), smaller by `by` on all sides."""
    a, b, c, d = (max(q - 0.586 * by, 0) for q in cuts)
    x0, y0, x1, y1 = x + by, y + by, x + w - by, y + h - by
    return [(x0 + a, y0), (x1 - b, y0), (x1, y0 + b), (x1, y1 - c), (x1 - c, y1), (x0 + d, y1), (x0, y1 - d), (x0, y0 + a)]


def pipe(s, x, y, long, r, across=True, tone=0.45):
    w = s.rect(x, y - r, long, 2 * r) if across else s.rect(x - r, y, 2 * r, long)
    n = (w[0].stop - w[0].start) if across else (w[1].stop - w[1].start)
    if n < 2 or s.height[w].size == 0:
        return
    t = (np.arange(n) + 0.5) / n * 2 - 1
    bow = np.sqrt(1 - t * t) * r * 1.6 - 0.26
    s.fill(w, bow[:, None] if across else bow[None, :], tone, 0.36, 0.9, 0)
    for q in np.arange(rng.uniform(0.3, 1.2), long, rng.uniform(1.6, 2.6)):               # what holds it
        c = s.rect(x + q, y - r - 0.05, 0.12, 2 * r + 0.1) if across else s.rect(x - r - 0.05, y + q, 2 * r + 0.1, 0.12)
        s.height[c] += 0.05
        s.tone[c] = 0.3


def band(s, y, high):
    """The dark gap between two rows: pipes along it, boxes on it."""
    at = 0.18
    while at < high - 0.12:
        r = rng.uniform(0.06, 0.15)
        x = 0.0
        while x < METRES:
            long = rng.uniform(5, 15)
            if rng.random() < 0.8:
                pipe(s, x, y + at, min(long, METRES - x), r, tone=rng.choice([0.28, 0.45, 0.55]))
            x += long + rng.uniform(0.4, 1.5)
        at += 2 * r + rng.uniform(0.06, 0.2)
    for _ in range(15):
        w = s.rect(rng.uniform(0, 38.5), y + 0.08, rng.uniform(0.4, 1.4), high - 0.16)
        s.fill(w, rng.uniform(-0.12, 0.10), rng.uniform(0.2, 0.5), rng.uniform(0.35, 0.6), 0.2, 0)


def clump(s, x, y, w, h):
    """Small things close together: boxes, a cable or two, a lid."""
    for _ in range(rng.integers(4, 9)):
        bw, bh = rng.uniform(0.25, 0.9), rng.uniform(0.2, 0.7)
        c = s.rect(x + rng.uniform(0, max(w - bw, 0.01)), y + rng.uniform(0, max(h - bh, 0.01)), bw, bh)
        s.height[c] = np.maximum(s.height[c], rng.uniform(0.10, 0.28))
        s.tone[c], s.rough[c] = rng.choice([0.18, 0.30, 0.62, 0.70]), rng.uniform(0.35, 0.6)
    for _ in range(rng.integers(1, 3)):
        pipe(s, x + rng.uniform(0, 0.3), y + rng.uniform(0.1, h), w * rng.uniform(0.6, 1.0), 0.05, True, 0.4)


def vents(s, x, y, w, h):
    s.fill(s.rect(x, y, w, h), 0.02, 0.10, 0.6, 0.3, 0)
    step = 0.32
    for q in np.arange(y + 0.12, y + h - 0.2, step):
        s.fill(s.rect(x + 0.12, q, w - 0.24, 0.13), 0.15, 0.50, 0.45, 0.1, 0)


def port(s, x, y, size=1.5):
    s.fill(s.rect(x - size / 2, y - size / 2, size, size), -0.02, 0.10, 0.6, 0.3, 0)
    s.fill(s.round(x, y, size * 0.40), 0.16, 0.55, 0.32, 0.9), s.fill(s.round(x, y, size * 0.27), -0.12, 0.08, 0.5, 0.8)
    for q in (-1, 1):
        for p in (-1, 1):
            s.fill(s.rect(x + q * size * 0.40 - 0.07, y + p * size * 0.40 - 0.07, 0.14, 0.14), 0.12, 0.5, 0.4, 0.8)


def hatch(s, x, y, w=1.1, h=1.8):
    s.fill(s.shape(cut_box(x - 0.1, y - 0.1, w + 0.2, h + 0.2, (0.3,) * 4)), 0.02, 0.10), s.fill(s.shape(cut_box(x, y, w, h, (0.24,) * 4)), 0.17, 0.64, 0.42)
    s.fill(s.rect(x + w * 0.72, y + h * 0.42, 0.08, 0.34), 0.25, 0.25)


def drawn(s, x, y, w, h, plain):
    """One large plate. plain: windows will come onto it, so its field stays calm."""
    cuts = [rng.choice([0, 0, 0.9, 1.5]) if min(w, h) > 5 else rng.choice([0, 0.5]) for _ in range(4)]
    rim, own = (0.42 if min(w, h) > 5 else 0.28), rng.normal(0, 0.022)
    s.fill(s.shape(cut_box(x, y, w, h, cuts)), 0.0, 0.72 + own, 0.44 + rng.normal(0, 0.03), 0.0, 0)
    s.fill(s.shape(cut_box(x, y, w, h, cuts, rim)), -0.10, 0.22, 0.5, 0.0)
    field, dark = s.shape(cut_box(x, y, w, h, cuts, rim + 0.09)), rng.random() < 0.20
    shade = (0.30 if dark else 0.53) + own
    s.fill(field, -0.05, shade, 0.50 + rng.normal(0, 0.04), 0.0)
    if rng.random() < 0.14 and w > 6:                                       # a wedge of the second colour, over the whole height
        at, wide, lean = rng.uniform(0.15, 0.6) * w, rng.uniform(1.2, 2.6), h * rng.choice([-0.5, 0.5])
        for d, q in ((0, wide), (wide + 0.5, 0.45)):
            s.warm[s.shape([(x + at + d, y), (x + at + d + q, y), (x + at + d + q + lean, y + h), (x + at + d + lean, y + h)]) & field] = 1
    step = rng.choice([1.2, 1.6, 2.4])
    across = rng.random() < 0.75
    for q in np.arange(step, (w if across else h) - 0.3, step):             # it is made of strips
        c = s.rect(x + q, y, 0.05, h) if across else s.rect(x, y + q, w, 0.05)
        m = np.zeros_like(field)
        m[c] = True
        m &= field
        s.height[m], s.tone[m] = -0.10, shade * 0.62
    if plain:
        return
    x, y, w, h = x + rim + 0.5, y + rim + 0.5, w - 2 * rim - 1.0, h - 2 * rim - 1.0
    if w < 1.5 or h < 1.5:
        return
    kind = rng.choice(["calm", "upper", "vents", "clump", "ports", "calm"])
    if kind == "upper" and w > 3 and h > 3:
        ww, hh = w * rng.uniform(0.45, 0.9), h * rng.uniform(0.5, 0.95)
        ox, oy = x + rng.choice([0, 1]) * (w - ww), y + (h - hh) / 2
        s.fill(s.shape(cut_box(ox, oy, ww, hh, (min(1.2, hh * 0.3),) * 4)), 0.10, 0.62 + own, 0.42, 0.0), s.fill(s.shape(cut_box(ox, oy, ww, hh, (min(1.2, hh * 0.3),) * 4, 0.22)), 0.13, 0.66 + own)
        if ww > 3.4 and hh > 3:
            hatch(s, ox + ww * 0.5 - 1.5, oy + hh * 0.5 - 0.9), hatch(s, ox + ww * 0.5 + 0.4, oy + hh * 0.5 - 0.9)
    elif kind == "vents":
        vents(s, x, y + h * 0.2, min(w * 0.6, 4.2), min(h * 0.6, 3.6))
        if w > 6:
            port(s, x + w - 1.2, y + h / 2)
    elif kind == "clump":
        cw, ch = min(w, 4.5), min(h, 2.6)
        clump(s, x + rng.choice([0, 1]) * (w - cw), y + rng.choice([0, 1]) * (h - ch), cw, ch)
    elif kind == "ports":
        for q in (0.2, 0.8) if w > 5 else (0.5,):
            port(s, x + w * q, y + h * rng.choice([0.25, 0.75]) if h > 3 else y + h / 2, 1.4)


def room(wide, high, on):
    """What one sees through a pane: a lit ceiling, a back wall with things before it, sometimes somebody."""
    if not on:
        return np.zeros((high, wide, 3), np.float32) + 0.004
    hue = np.array([[1.0, 0.78, 0.50], [1.0, 0.87, 0.68], [0.70, 0.86, 1.0], [1.0, 0.68, 0.36]])[rng.choice(4, p=(0.4, 0.3, 0.2, 0.1))] * rng.uniform(0.45, 1.0)
    y, x = np.mgrid[0:high, 0:wide] / np.array([high, wide])[:, None, None]
    lit = np.where(y < 0.18, 0.95, np.where(y > 0.84, 0.22, 0.62 - 0.30 * y))
    for _ in range(rng.integers(1, 5)):
        a, w, h = rng.uniform(0, 0.9), rng.uniform(0.08, 0.3), rng.uniform(0.15, 0.5)
        lit = np.where((x > a) & (x < a + w) & (y > 0.88 - h), lit * rng.uniform(0.2, 0.55), lit)
    colour = lit[..., None] * hue
    if rng.random() < 0.22:
        a = rng.uniform(0.15, 0.85)
        body = ((x - a) * wide / high) ** 2
        colour[(body + (y - 0.40) ** 2 < 0.008) | ((body < 0.013) & (y > 0.50))] *= 0.08
    if rng.random() < 0.2:                                                   # the blind is half down
        colour[: int(high * rng.uniform(0.3, 0.8))] *= 0.15
    return colour


def windows(s, x, y, w, on):
    """A strip of panes in a frame that stands out."""
    wide, high, gap = rng.choice([0.9, 1.3, 2.2]), 1.05, 0.22
    many = int((w - 0.5) / (wide + gap))
    if many < 2:
        return
    long = many * (wide + gap) + 0.28
    x += (w - long) / 2
    s.fill(s.shape(cut_box(x, y, long, high + 0.5, (0.2,) * 4)), 0.10, 0.20, 0.45, 0.2, 0)
    for k in range(many):
        c = s.rect(x + 0.25 + k * (wide + gap), y + 0.25, wide, high)
        s.fill(c, -0.06, 0.03, 0.10, 0.0, 0)
        s.light[c] = room(c[1].stop - c[1].start, c[0].stop - c[0].start, rng.random() < on)


def painted(with_windows):
    """All rows, one above the other. Each is laid out from edge to edge, and then pushed aside by any length, so that no edge of the picture shows."""
    out, y = [], 0
    for r, metres in enumerate(ROWS):
        high = N - y if r == len(ROWS) - 1 else int(round(metres * PX))
        s, m = Sheet(high), high / PX
        gap = 0.95 if r % 2 == 0 else 0.6
        x, plates = 0.0, []
        while x < METRES - 0.1:
            w = rng.uniform(7, 15) if m > 9 else rng.uniform(4, 11)
            w = METRES - x if METRES - x - w < 4 else w
            plates.append((x, w)), setattr(s, "end", x)
            x += w
        band(s, 0, gap)
        for px, w in plates:
            drawn(s, px + 0.16, gap, w - 0.32, m - gap - 0.02, with_windows)
            if with_windows and rng.random() < 0.88:
                on, inner = rng.uniform(0.35, 0.92), w - 2.4
                for wy in ((gap + 2.0, gap + 5.2, gap + 8.4) if m > 9 else (gap + (m - gap) / 2 - 0.8,)):
                    if rng.random() < 0.85 and wy + 1.9 < m:
                        windows(s, px + 1.2, wy, inner, on)
        by = int(rng.integers(0, N))
        out.append([np.roll(a, by, 1) for a in s.all()])
        y += high
    return [np.concatenate(a, 0) for a in zip(*out)]


def smooth(a, r):
    """Blurred, and round the edge of the picture."""
    f = np.fft.rfft2(a)
    fy, fx = np.fft.fftfreq(N)[:, None], np.fft.rfftfreq(N)[None, :]
    return np.fft.irfft2(f * np.exp(-2 * (np.pi * r) ** 2 * (fx * fx + fy * fy)), s=a.shape).astype(np.float32)


def cloud(seed, scale):
    n = np.random.default_rng(seed).standard_normal((N, N)).astype(np.float32)
    n = smooth(n, scale)
    return (n - n.mean()) / n.std()


def write(name, height, tone, rough, metal, warm):
    """Relief, dirt and wear of what was laid out, as pictures."""
    height = smooth(height, 0.8)
    dy, dx = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * PX / 2, (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * PX / 2
    normal = np.dstack([-dx, dy, np.ones_like(dx)])                 # y up, as glTF has it
    normal /= np.linalg.norm(normal, axis=2, keepdims=True)
    closed = np.clip(1 - 7.0 * np.maximum(smooth(height, 9) - height, 0) - 4.0 * np.maximum(smooth(height, 3) - height, 0), 0.12, 1)

    # Dirt sits in corners and runs down; edges are rubbed bright.
    edges = np.clip((height - smooth(height, 3)) * 26, 0, 1)
    down = np.zeros_like(height)
    drops = np.maximum(cloud(5, 2.0) - 1.6, 0)
    for i in range(1, 90, 3):
        down += np.roll(drops, i, 0) * (1 - i / 90)
    dirt = np.clip(0.30 * (1 - closed) + 0.10 * cloud(1, 60) + 0.07 * cloud(2, 14) + 0.05 * down + 0.06, 0, 0.7)
    grain = 0.02 * cloud(3, 1.2)
    base = tone * (1 - dirt) + 0.10 * dirt + 0.5 * grain + 0.12 * edges
    colour = np.dstack([base * 0.95, base * 0.965, base]) * 0.62
    paint = np.array([0.62, 0.26, 0.07])
    kept = warm * np.clip(1.2 - 1.2 * dirt - 0.9 * edges + 0.12 * cloud(4, 5), 0, 1)
    colour = colour * (1 - kept[..., None]) + paint * (0.55 + 0.6 * tone[..., None]) * kept[..., None]
    colour = np.clip(colour, 0.012, 0.9)
    rough = np.clip(rough + 0.30 * dirt - 0.20 * edges + 0.03 * cloud(6, 8), 0.14, 0.95)
    metal = np.clip(metal * (1 - 0.8 * dirt) + 0.5 * edges, 0, 1) * (1 - 0.8 * kept)
    srgb = np.where(colour <= 0.0031308, 12.92 * colour, 1.055 * np.maximum(colour, 1e-6) ** (1 / 2.4) - 0.055)
    Image.fromarray(eight(srgb)).save(to / f"{name}_color.jpg", quality=90)
    Image.fromarray(eight(normal * 0.5 + 0.5)).save(to / f"{name}_normal.png", optimize=True)
    Image.fromarray(eight(np.dstack([closed, rough, metal]))).save(to / f"{name}_orm.jpg", quality=88)


to = pathlib.Path(sys.argv[1])
to.mkdir(parents=True, exist_ok=True)
eight = lambda a: (np.clip(a, 0, 1) * 255 + 0.5).astype(np.uint8)
height, tone, rough, metal, warm, _ = painted(False)
write("plate", height, tone, rough, metal, warm)
height, tone, rough, metal, warm, light = painted(True)
write("hull", height, tone, rough, metal, warm)
Image.fromarray(eight(light ** (1 / 2.2))).save(to / "hull_light.png", optimize=True)
