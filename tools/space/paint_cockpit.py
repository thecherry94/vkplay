"""The pictures of the cockpit's materials: small ones that repeat, so that a thumb's width of a dashboard still has its grain. No Blender; needs numpy and Pillow.
  python3 tools/space/paint_cockpit.py assets/models/space/cockpit <folder with Rajdhani-SemiBold.ttf>
Everything about a material that is not in a picture stands in cockpit.py.
"""
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

import cockpit_words as words

N = 1024


def smooth_noise(seed, wave, spread=0.5, n=N):
    """Repeats at its edges. wave: how many pixels a lump is wide."""
    r = np.random.default_rng(seed)
    f = np.fft.fftfreq(n)
    k = np.hypot(*np.meshgrid(f, f)) * wave
    a = np.fft.ifft2(np.fft.fft2(r.standard_normal((n, n))) * np.exp(-((k - 1) / spread) ** 2)).real
    return a / a.std()


def scratches(seed, many, longest, n=N):
    """Fine lines in all directions that go on at the other side. 0 to 1."""
    r = np.random.default_rng(seed)
    out = np.zeros((n, n))
    for _ in range(many):
        x, y, a, l, d = r.uniform(0, n), r.uniform(0, n), r.uniform(0, np.pi), r.uniform(0.1, 1) ** 2 * longest, r.uniform(0.3, 1)
        t = np.arange(0, l, 0.7)
        bend = r.uniform(-0.3, 0.3) / max(l, 1)
        ix = (x + np.cos(a + bend * t) * t).astype(int) % n
        iy = (y + np.sin(a + bend * t) * t).astype(int) % n
        out[iy, ix] = np.maximum(out[iy, ix], d * np.sin(np.pi * np.clip(t / l, 0, 1)) ** 0.5)
    return out


def normal_from(height, strength):
    """height in pixels."""
    dx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) / 2 * strength
    dy = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) / 2 * strength
    n = np.dstack((-dx, dy, np.ones_like(dx)))
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    return n * 0.5 + 0.5


def save(folder, name, picture):
    a = np.clip(np.asarray(picture, float), 0, 1)
    Image.fromarray(np.round(a * 255).astype(np.uint8)).save(os.path.join(folder, name + ".png"), optimize=True)


def surface(folder, name, height, strength, rough, base=None, metal=0.0):
    save(folder, name + "_normal", normal_from(height, strength))
    m = metal if isinstance(metal, np.ndarray) else np.full((N, N), float(metal))
    save(folder, name + "_orm", np.dstack((np.ones((N, N)), rough, m)))
    if base is not None:
        save(folder, name + "_base", base if base.ndim == 3 else np.dstack((base,) * 3))


def paint(folder):
    """Powder coat: orange peel, a few scratches down to a lighter ground, greasy where hands go."""
    peel, broad, s = smooth_noise(1, 9), smooth_noise(2, 260, 0.8), scratches(3, 70, 260)
    smear = smooth_noise(4, 70, 0.9)
    height = 0.10 * peel - 1.2 * s
    base = 0.86 + 0.030 * broad + 0.012 * smear + 0.35 * s
    surface(folder, "paint", height, 1.0, 0.50 + 0.035 * broad + 0.045 * smear - 0.10 * s, np.clip(base, 0, 1))


def grain(folder):
    """Soft stuff with the grain of leather: cells with folds between them."""
    r = np.random.default_rng(7)
    side = 64                                                   # cells in a row
    gx, gy = np.meshgrid(np.arange(side), np.arange(side))
    px, py = (gx + r.uniform(0.1, 0.9, gx.shape)) / side * N, (gy + r.uniform(0.1, 0.9, gx.shape)) / side * N
    y, x = np.mgrid[0:N, 0:N]
    cx, cy = x * side // N, y * side // N
    first, second = np.full((N, N), 1e9), np.full((N, N), 1e9)
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            ix, iy = (cx + dx) % side, (cy + dy) % side
            qx, qy = px[iy, ix] - x, py[iy, ix] - y
            qx, qy = (qx + N / 2) % N - N / 2, (qy + N / 2) % N - N / 2
            d = np.hypot(qx, qy)
            second = np.where(d < first, first, np.minimum(second, d))
            first = np.minimum(first, d)
    fold = np.clip((second - first) / 7, 0, 1) ** 0.6
    height = 2.6 * fold + 0.10 * smooth_noise(8, 5) + 1.4 * smooth_noise(9, 180, 0.8) * 0.5
    surface(folder, "grain", height, 0.8, 0.60 + 0.14 * (1 - fold) + 0.03 * smooth_noise(10, 120, 0.8), np.clip(0.80 + 0.16 * fold + 0.02 * smooth_noise(11, 90), 0, 1))


def weave(folder):
    """Coarse cloth: warp over weft, two and two."""
    y, x = np.mgrid[0:N, 0:N]
    p = 16                                                      # pixels a thread is wide
    i, j = x // p, y // p
    u, v = (x % p + 0.5) / p * 2 - 1, (y % p + 0.5) / p * 2 - 1
    over = ((i + j) % 4) < 2
    along = np.where(over, (y % (2 * p)) / (2 * p), (x % (2 * p)) / (2 * p))
    across = np.where(over, u, v)
    round_ = np.sqrt(np.clip(1 - across ** 2 * 0.92, 0, 1))
    fibre = np.sin((np.where(over, x, y) * 1.9 + np.where(over, y, x) * 0.7)) * 0.10
    fuzz = smooth_noise(13, 4)
    height = 4.0 * round_ + 1.4 * np.sin(np.pi * along) + fibre * 3 + 0.25 * fuzz
    surface(folder, "weave", height, 0.75, np.clip(0.84 + 0.03 * fuzz, 0, 1), np.clip(0.62 + 0.30 * round_ + 0.05 * fuzz + 0.04 * smooth_noise(14, 150, 0.8), 0, 1))


def brushed(folder):
    """Metal that was rubbed in one direction, with handling marks."""
    r = np.random.default_rng(17)
    f = np.fft.fftfreq(N)
    kx, ky = np.meshgrid(f, f)
    lines = np.fft.ifft2(np.fft.fft2(r.standard_normal((N, N))) * np.exp(-(kx * 260) ** 2) * np.exp(-(ky * 1.6) ** 2)).real
    lines /= lines.std()
    s, spots = scratches(18, 240, 260), smooth_noise(19, 60, 0.9)
    surface(folder, "brushed", 0.20 * lines - 0.8 * s, 0.9, np.clip(0.34 + 0.05 * lines + 0.05 * spots - 0.05 * s, 0.05, 1), np.clip(0.86 + 0.05 * lines + 0.02 * spots + 0.1 * s, 0, 1), 1.0)


def plates(folder, fonts):
    size = 2048
    cw, ch = size // words.ACROSS, size // words.DOWN
    picture = Image.new("RGB", (size, size), (14, 15, 17))
    glow = Image.new("RGB", (size, size), (0, 0, 0))
    d, g = ImageDraw.Draw(picture), ImageDraw.Draw(glow)
    font = lambda h: ImageFont.truetype(os.path.join(fonts, "Rajdhani-SemiBold.ttf"), h)

    def fit(text, wide, high):
        for h in range(high, 8, -1):
            box = font(h).getbbox(text)
            if box[2] - box[0] <= wide:
                return font(h)
        return font(9)

    ink = (206, 210, 208)
    for name in words.PLATES + words.WARNINGS:
        x, y = words.cell(name)
        x, y = x * cw, y * ch
        middle = (x + cw / 2, y + ch / 2)
        if name in words.WARNINGS:
            colour = (255, 60, 34) if name in ("MISSILE", "HULL", "O2 LOW", "MASTER CAUTION") else (255, 168, 48)
            d.rectangle((x, y, x + cw, y + ch), fill=tuple(int(c * 0.09) for c in colour))
            d.text(middle, name, font=fit(name, cw - 34, 62), fill=(200, 190, 180), anchor="mm")
            g.rectangle((x, y, x + cw, y + ch), fill=tuple(int(c * 0.012) for c in colour))
            g.text(middle, name, font=fit(name, cw - 34, 62), fill=tuple(int(c * 0.09) for c in colour), anchor="mm")
            continue
        red = name in ("JETTISON", "EMERGENCY", "RESCUE", "SEAT ARM", "PULL", "FIRE L", "FIRE R")
        d.rectangle((x, y, x + cw, y + ch), fill=(120, 22, 14) if red else (14, 15, 17))
        d.rectangle((x + 5, y + 5, x + cw - 6, y + ch - 6), outline=ink, width=3)
        d.text(middle, name, font=fit(name, cw - 40, 66), fill=ink, anchor="mm")
        if not red:
            g.text(middle, name, font=fit(name, cw - 40, 66), fill=(34, 52, 60), anchor="mm")           # lit from behind, a little
    for name in words.SCALES:
        x, y = words.cell(name)
        x, y = x * cw, y * ch
        if name == "stripes":
            own = Image.new("RGB", (cw, ch), (14, 15, 17))
            for k in range(-4, 8):
                a = k * 48
                ImageDraw.Draw(own).polygon([(a, ch), (a + 24, ch), (a + 24 + ch, 0), (a + ch, 0)], fill=(226, 160, 22))
            picture.paste(own, (x, y))
        elif name == "ticks":
            for k in range(33):
                a = x + 6 + k * (cw - 12) / 32
                h = ch * (0.62 if k % 8 == 0 else 0.42 if k % 4 == 0 else 0.26)
                d.line((a, y + ch - 6, a, y + ch - 6 - h), fill=ink, width=4 if k % 8 == 0 else 2), g.line((a, y + ch - 6, a, y + ch - 6 - h), fill=(34, 52, 60), width=2)
        elif name == "dial":
            for k in range(25):
                a = np.radians(-220 + 260 * k / 24)
                c, r0, r1 = np.array((x + cw / 2, y + ch / 2)), ch * (0.33 if k % 6 == 0 else 0.39), ch * 0.46
                for t, i in ((d, ink), (g, (34, 52, 60))):
                    t.line((*(c + r0 * np.array((np.cos(a), np.sin(a)))), *(c + r1 * np.array((np.cos(a), np.sin(a))))), fill=i, width=5 if k % 6 == 0 else 2)
        else:
            for k in range(4):
                a, m = x + 20 + k * 58, y + ch / 2
                d.polygon([(a, m - 34), (a + 16, m - 34), (a + 44, m), (a + 16, m + 34), (a, m + 34), (a + 28, m)], fill=(226, 160, 22))
    wear = Image.fromarray(np.round(np.clip(smooth_noise(23, 30, 0.9, size) * 10 + 128, 0, 255)).astype(np.uint8))
    worn = np.asarray(picture, float) / 255 * (0.90 + (np.asarray(wear, float)[:, :, None] / 255 - 0.5) * 0.6)
    save(folder, "plates_base", worn), save(folder, "plates_glow", np.asarray(glow, float) / 255)


if __name__ == "__main__":
    out, fonts = sys.argv[1:3]
    os.makedirs(out, exist_ok=True)
    paint(out), grain(out), weave(out), brushed(out), plates(out, fonts)
    print(sum(os.path.getsize(os.path.join(out, f)) for f in os.listdir(out)) // 1024, "KiB")
