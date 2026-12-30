"""The pictures of what large things in space are made of, each with a true size in metres, so that a rivet is a rivet on every ship and every station. No Blender; needs numpy and Pillow.
  python3 tools/space/paint_hull.py assets/models/space/hull <folder with Rajdhani-Bold.ttf>
They are grey: whoever uses one gives it a colour (tiled.py). Two more are sheets with cells: marks (letters and stripes, cut out) and windows (rooms behind glass, that glow).
"""
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

import hull_words as words
from paint_cockpit import normal_from, scratches, smooth_noise


def split(rect, least, most, chance, out):
    """Cuts a rectangle until its pieces are small enough. Sizes in pixels."""
    x, y, w, h = rect
    if (w <= most and h <= most and (chance.random() < 0.75 or max(w, h) < 1.6 * least)) or max(w, h) < 2 * least:
        out.append(rect)
        return
    if w * chance.uniform(0.7, 1.4) > h:
        a = int(np.clip(w * chance.choice((0.33, 0.5, 0.5, 0.62)), least, max(w - least, least)))
        split((x, y, a, h), least, most, chance, out), split((x + a, y, w - a, h), least, most, chance, out)
    else:
        a = int(np.clip(h * chance.choice((0.33, 0.5, 0.5, 0.62)), least, max(h - least, least)))
        split((x, y, w, a), least, most, chance, out), split((x, y + a, w, h - a), least, most, chance, out)


def seams(plates, n, wide):
    """1 in the gaps between plates."""
    a = np.zeros((n, n))
    for x, y, w, h in plates:
        a[y:y + wide, x:x + w] = 1
        a[y:y + h, x:x + wide] = 1
    return a


def soft(a, r):
    """Blurred by a box, twice, over the edges."""
    for _ in range(2):
        for axis in (0, 1):
            c = np.cumsum(np.concatenate([np.take(a, range(-r - 1, 0), axis), a, np.take(a, range(0, r), axis)], axis), axis)
            a = (np.take(c, range(2 * r + 1, c.shape[axis]), axis) - np.take(c, range(0, c.shape[axis] - 2 * r - 1), axis)) / (2 * r + 1)
    return a


def save(folder, name, picture):
    a = np.clip(np.asarray(picture, float), 0, 1)
    Image.fromarray(np.round(a * 255).astype(np.uint8)).save(os.path.join(folder, name + ".png"), optimize=True)


def surface(folder, name, height, strength, rough, base, metal=0.0, shade=None):
    n = len(height)
    save(folder, name + "_normal", normal_from(height, strength))
    m = metal if isinstance(metal, np.ndarray) else np.full((n, n), float(metal))
    save(folder, name + "_orm", np.dstack((np.ones((n, n)) if shade is None else shade, rough, m)))
    save(folder, name + "_base", base if base.ndim == 3 else np.dstack((base,) * 3))


def plating(folder, name, n, least, most, seed, rivets, relief, tones, hatches, rough):
    """Plates beside each other: thin seams, each a hair different in tone and gloss, worn at a few edges, with rows of rivets here and there and a few hatches. Flat: until 2026-12-30 there was noise in the
    height, and as soon as paint had to mirror a lamp all large ships had the skin of an orange."""
    chance = np.random.default_rng(seed)
    plates = []
    split((0, 0, n, n), least, most, chance, plates)
    height, tone, gloss = np.zeros((n, n)), np.zeros((n, n)), np.zeros((n, n))
    gap = seams(plates, n, max(2, n // 700))
    for x, y, w, h in plates:
        height[y:y + h, x:x + w] = chance.choice((0, 0, 0, 1)) * relief + chance.uniform(0, 0.15) * relief
        tone[y:y + h, x:x + w] = chance.normal(0, tones)
        gloss[y:y + h, x:x + w] = chance.normal(0, 0.045)
        if chance.random() < rivets:
            step, edge, r = max(9, n // 90), max(5, n // 200), max(1, n // 900)
            for a in range(x + edge + 2, x + w - edge, step):
                for b in (y + edge + 2, y + h - edge):
                    height[b - r:b + r + 1, a - r:a + r + 1] += 0.7
            for b in range(y + edge + 2, y + h - edge, step):
                for a in (x + edge + 2, x + w - edge):
                    height[b - r:b + r + 1, a - r:a + r + 1] += 0.7
        if chance.random() < hatches and min(w, h) > n // 14:
            hw, hh = int(w * chance.uniform(0.25, 0.5)), int(h * chance.uniform(0.25, 0.5))
            hx, hy, t = x + (w - hw) // 2, y + (h - hh) // 2, max(2, n // 800)
            for sl in (np.s_[hy:hy + t, hx:hx + hw], np.s_[hy + hh:hy + hh + t, hx:hx + hw], np.s_[hy:hy + hh, hx:hx + t], np.s_[hy:hy + hh + t, hx + hw:hx + hw + t]):
                gap[sl] = np.maximum(gap[sl], 0.8)
            tone[hy:hy + hh, hx:hx + hw] += chance.normal(0, tones)
    broad, fine, wear = smooth_noise(seed + 1, n / 5, 0.9, n), smooth_noise(seed + 2, 7, 0.6, n), smooth_noise(seed + 3, n / 40, 1.1, n)
    near = np.clip(soft(gap, max(2, n // 256)) * 3.2, 0, 1)                      # close to a seam
    chips = (near > 0.35) & (wear > 1.15) & (gap < 0.5)
    lines = scratches(seed + 4, 60, n / 5, n)
    drips = np.zeros((n, n))                                                    # dirt that has crept along, out of a seam
    for _ in range(170):
        x, y, w, l = chance.integers(0, n), chance.integers(0, n), chance.integers(2, max(3, n // 220) + 2), int(chance.uniform(0.02, 0.12) * n)
        rows = np.arange(l)
        drips[np.ix_((y + rows) % n, np.arange(x, x + w) % n)] += (chance.uniform(0.2, 0.7) * (1 - rows / l) ** 1.5)[:, None]
    drips = soft(np.minimum(drips, 1), 2)
    height = height - 2.6 * gap - 0.5 * chips - 0.5 * lines
    base = 0.80 + tone + 0.012 * broad + 0.004 * fine - 0.40 * gap - 0.05 * near - 0.06 * drips + 0.16 * chips + 0.05 * lines
    surface(folder, name, height, 0.9, np.clip(rough + 0.6 * gloss + 0.02 * broad + 0.06 * near + 0.08 * drips - 0.05 * lines, 0.12, 1), base, np.where(chips, 0.6, 0.0), 1 - 0.7 * gap)


def machinery(folder, n=2048, seed=70):
    """What lies under the plates: boxes on boxes, pipes, ribs, vents, all dark."""
    chance = np.random.default_rng(seed)
    height, tone, rough = np.zeros((n, n)), np.full((n, n), 0.45), np.full((n, n), 0.55)
    metal = np.zeros((n, n))
    big = []
    split((0, 0, n, n), n // 9, n // 3, chance, big)
    for x, y, w, h in big:
        g = n // 170
        x, y, w, h = x + g, y + g, w - 2 * g, h - 2 * g
        base = chance.uniform(6, 26)
        kind = chance.choice(("box", "ribs", "pipes", "vent", "boxes"), p=(0.16, 0.2, 0.24, 0.14, 0.26))
        sl = np.s_[y:y + h, x:x + w]
        height[sl], tone[sl], rough[sl] = base, chance.uniform(0.30, 0.62), chance.uniform(0.4, 0.7)
        if kind == "ribs":
            p = int(chance.integers(n // 110, n // 50))
            along = np.arange(w) if w > h else np.arange(h)
            r = ((along % p) < p * 0.45) * chance.uniform(5, 12)
            height[sl] += r[None, :] if w > h else r[:, None]
        elif kind == "vent":
            p = int(chance.integers(n // 120, n // 70))
            r = -((np.arange(h) % p) / p) * 12
            m = n // 100
            height[y + m:y + h - m, x + m:x + w - m] += r[m:h - m, None]
            tone[y + m:y + h - m, x + m:x + w - m] *= 0.45
        elif kind == "pipes":
            at, across = 0, h if w > h else w
            while at < across - n // 130:
                d = int(chance.integers(n // 130, n // 34))
                d = min(d, across - at)
                t = (np.arange(d) + 0.5) / d * 2 - 1
                r, c, k = np.sqrt(1 - t * t) * d * 0.42, chance.uniform(0.28, 0.75), chance.random() < 0.35
                part = np.s_[y + at:y + at + d, x:x + w] if w > h else np.s_[y:y + h, x + at:x + at + d]
                height[part] = base - 4 + (r[:, None] if w > h else r[None, :])
                tone[part], metal[part], rough[part] = c, 1.0 if k else 0.0, 0.35 if k else 0.5
                for q in np.arange(chance.uniform(0.1, 0.4), 1, chance.uniform(0.25, 0.5)):              # what holds them
                    s = max(3, n // 300)
                    c0 = int(q * (w if w > h else h))
                    clamp = np.s_[y + at:y + at + d, x + c0:x + min(c0 + s, w)] if w > h else np.s_[y + c0:y + min(c0 + s, h), x + at:x + at + d]
                    height[clamp] += 3.5
                at += d + int(chance.integers(0, n // 150))
        if kind in ("box", "boxes", "vent"):
            small = []
            split((x, y, w, h), n // 60, n // 14, chance, small)
            for a, b, c, d in small:
                if chance.random() < (0.55 if kind == "boxes" else 0.18):
                    e = max(1, n // 700)
                    part = np.s_[b + e:b + d - e, a + e:a + c - e]
                    height[part], tone[part] = base + chance.uniform(3, 22), chance.uniform(0.3, 0.8)
                    if chance.random() < 0.12:
                        metal[part], rough[part] = 1.0, 0.32
    dirt = smooth_noise(seed + 1, n / 9, 1, n)
    height = soft(height, 1)
    deep = np.clip((soft(height, n // 90) - height) / 16, 0, 1)
    surface(folder, "machinery", height, 0.55, np.clip(rough + 0.05 * dirt + 0.12 * deep, 0.1, 1), np.clip(tone + 0.03 * dirt - 0.35 * deep, 0.03, 1), metal, 1 - 0.75 * deep)


def ribs(folder, n=1024):
    """Radiators: thin fins in a frame, eight to the metre."""
    p = n // 32
    x = np.arange(n) % p
    fin = np.where(x < p * 0.4, 1.0, 0.0)[None, :].repeat(n, 0)
    y = np.arange(n) % (n // 4)
    frame_ = ((y < n // 60) | (y > n // 4 - n // 60))[:, None].repeat(n, 1)
    height = np.where(frame_, 9.0, fin * 8)
    noise = smooth_noise(91, n / 6, 1, n)
    height = soft(height, 1)
    surface(folder, "ribs", height, 0.8, np.clip(0.42 + 0.05 * noise + 0.2 * (1 - fin), 0, 1), np.where(frame_, 0.75, 0.25 + 0.5 * fin) + 0.03 * noise, np.where(frame_, 0.0, 1.0), np.where(frame_, 1, 0.35 + 0.65 * fin))


def marks(folder, fonts):
    """Letters, numbers, stripes and small notices, white or in a colour, cut out: what is not painted has no alpha."""
    size = 2048
    out = Image.new("RGBA", (size, size), (220, 220, 215, 0))
    for name, (x, y, w, h) in words.MARKS.items():
        own = Image.new("RGBA", (w, h), (225, 225, 220, 0))
        d = ImageDraw.Draw(own)
        kind, _, rest = name.partition(":")
        if kind == "word":
            text, colour = rest, (228, 228, 222, 255)
            for high in range(h, 8, -1):
                f = ImageFont.truetype(os.path.join(fonts, "Rajdhani-Bold.ttf"), high)
                b = f.getbbox(text)
                if b[2] - b[0] <= w - 8 and b[3] - b[1] <= h - 6:
                    break
            d.text((w / 2, h / 2), text, font=f, fill=colour, anchor="mm")
        elif kind == "stripes":
            for k in range(-h // 32 - 1, w // 64 + 2):
                d.polygon([(k * 64, h), (k * 64 + 32, h), (k * 64 + 32 + h, 0), (k * 64 + h, 0)], fill=(232, 172, 30, 255))
        elif kind == "bar":
            d.rectangle((0, 0, w, h), fill=(230, 230, 226, 255))
        elif kind == "arrow":
            d.polygon([(4, h * 0.36), (w * 0.62, h * 0.36), (w * 0.62, 4), (w - 4, h / 2), (w * 0.62, h - 4), (w * 0.62, h * 0.64), (4, h * 0.64)], fill=(230, 80, 36, 255))
        elif kind == "notice":
            f, s = ImageFont.truetype(os.path.join(fonts, "Rajdhani-Bold.ttf"), 26), ImageFont.truetype(os.path.join(fonts, "Rajdhani-Medium.ttf"), 17)
            d.rectangle((2, 2, w - 3, h - 3), outline=(230, 230, 224, 255), width=4)
            d.text((14, 10), rest, font=f, fill=(232, 90, 40, 255))
            for i, line in enumerate(("keep clear while pressurised", "28 V DC   160 bar   see manual 7")):
                d.text((14, 40 + 18 * i), line, font=s, fill=(230, 230, 224, 255))
        elif kind == "skull":                                    # the raiders': three claws
            for k in (-1, 0, 1):
                d.polygon([(w / 2 + k * w * 0.24 - w * 0.07, h * 0.06), (w / 2 + k * w * 0.24 + w * 0.10, h * 0.10), (w / 2 + k * w * 0.10, h * 0.95)], fill=(214, 206, 190, 255))
        elif kind == "wing":                                     # the Watch's: a star between two bars
            d.rectangle((0, h * 0.42, w * 0.30, h * 0.58), fill=(230, 232, 236, 255)), d.rectangle((w * 0.70, h * 0.42, w, h * 0.58), fill=(230, 232, 236, 255))
            p = [(w / 2 + r * h * np.sin(np.pi * k / 4), h / 2 - r * h * np.cos(np.pi * k / 4)) for k, r in enumerate((0.48, 0.16) * 4)]
            d.polygon(p, fill=(230, 232, 236, 255))
        out.paste(own, (x, y))
    out.save(os.path.join(folder, "marks_base.png"), optimize=True)


def windows(folder):
    """Rooms as one sees them through a pane from outside: a lit ceiling, a back wall with things before it, sometimes somebody. Many are dark."""
    size, across, down = 1024, words.WINDOWS_ACROSS, words.WINDOWS_DOWN
    chance = np.random.default_rng(12)
    out = np.zeros((size, size, 3))
    cw, ch = size // across, size // down
    for j in range(down):
        for i in range(across):
            warm = np.array(((1.0, 0.80, 0.52), (1.0, 0.88, 0.70), (0.72, 0.88, 1.0), (1.0, 0.70, 0.38))[chance.choice(4, p=(0.4, 0.3, 0.2, 0.1))])
            y, x = np.mgrid[0:ch, 0:cw] / np.array((ch, cw))[:, None, None]
            back = (abs(x - 0.5) < 0.36) & (y > 0.18) & (y < 0.80)
            light = np.where(back, 0.42 + 0.3 * (1 - y), np.where(y <= 0.18, 0.95 * (abs(x - 0.5) < 0.42), np.where(y >= 0.8, 0.20, 0.30)))
            for _ in range(chance.integers(2, 6)):                       # cupboards, screens, tables
                a, w, h = chance.uniform(0.05, 0.85), chance.uniform(0.05, 0.22), chance.uniform(0.12, 0.45)
                light = np.where((x > a) & (x < a + w) & (y > 0.82 - h), light * chance.uniform(0.15, 0.55), light)
            colour = light[:, :, None] * warm
            if chance.random() < 0.35:                                  # a screen
                a, b = chance.uniform(0.2, 0.6), chance.uniform(0.3, 0.5)
                on = (x > a) & (x < a + 0.16) & (y > b) & (y < b + 0.14)
                colour[on] = np.array((0.25, 0.75, 1.0)) * 0.9
            if chance.random() < 0.30:                                  # somebody
                a = chance.uniform(0.2, 0.8)
                on = ((x - a) ** 2 / 0.0011 + (y - 0.46) ** 2 / 0.0035 < 1) | ((abs(x - a) < 0.055) & (y > 0.52))
                colour[on] *= 0.08
            if j == down - 1:                                           # the last row: nobody is there, or the blind is down
                colour = colour * (0.03 if i % 2 else 0.12)
            m = 3
            colour[:m], colour[-m:], colour[:, :m], colour[:, -m:] = 0, 0, 0, 0
            out[j * ch:(j + 1) * ch, i * cw:(i + 1) * cw] = colour
    save(folder, "windows_glow", out)


if __name__ == "__main__":
    out, fonts = sys.argv[1:3]
    os.makedirs(out, exist_ok=True)
    plating(out, "armour", 2048, 300, 900, 31, 0.25, 0.5, 0.010, 0.15, 0.27)         # 24 metres
    plating(out, "sheet", 2048, 200, 620, 47, 0.40, 0.4, 0.013, 0.12, 0.33)           # 12 metres
    machinery(out), ribs(out), marks(out, fonts), windows(out)
    print(sum(os.path.getsize(os.path.join(out, f)) for f in os.listdir(out)) // 1024, "KiB")
