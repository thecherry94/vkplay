"""Paints what large hulls are covered with: plates of all sizes with gaps, rivets, vents, hatches and pipes, each plate with a tone of its own, dirt, and rows of windows. 40 metres
of it, 2048 x 2048, and it goes on without a seam.

    python3 tools/space/panels.py assets/models/space/station/textures

Writes plate_color.jpg, plate_normal.png and plate_orm.jpg (occlusion, roughness, metal), and the same with rows of windows: hull_color.jpg, hull_normal.png, hull_orm.jpg and hull_light.png, what shines. Needs numpy and Pillow.
"""
import pathlib
import sys

import numpy as np
from PIL import Image

N, METRES = 2048, 40.0
PX = N / METRES                                 # pixels in a metre
rng = np.random.default_rng(20261228)

height = np.zeros((N, N), np.float32)           # metres
tone = np.full((N, N), 0.5, np.float32)
rough = np.full((N, N), 0.5, np.float32)
metal = np.full((N, N), 0.35, np.float32)
warm = np.zeros((N, N), np.float32)             # paint: 0 none, 1 all
light = np.zeros((N, N, 3), np.float32)


def box(x, y, w, h):
    return slice(max(y, 0), min(y + h, N)), slice(max(x, 0), min(x + w, N))


def groove(x, y, w, h, wide, deep):
    """A gap along the edge of a plate."""
    s = box(x, y, w, h)
    d = height[s]
    d[:wide, :] = np.minimum(d[:wide, :], -deep)
    d[-wide:, :] = np.minimum(d[-wide:, :], -deep)
    d[:, :wide] = np.minimum(d[:, :wide], -deep)
    d[:, -wide:] = np.minimum(d[:, -wide:], -deep)


def rivets(x, y, w, h):
    step, r = int(0.45 * PX), 2
    for cx in range(x + 9, x + w - 9, step):
        for cy in (y + 9, y + h - 10):
            height[box(cx - r, cy - r, 2 * r, 2 * r)] += 0.012
    for cy in range(y + 9 + step, y + h - 9 - step, step):
        for cx in (x + 9, x + w - 10):
            height[box(cx - r, cy - r, 2 * r, 2 * r)] += 0.012


def plate(x, y, w, h, level):
    s = box(x, y, w, h)
    up = rng.uniform(0, 0.10 if level == 0 else 0.05) * (1 if rng.random() < 0.75 else -1.3)
    height[s] += up
    tone[s] = np.clip(tone[s] + rng.normal(0, 0.085), 0.12, 0.9)
    rough[s] = np.clip(rough[s] + rng.normal(0, 0.09), 0.22, 0.85)
    if rng.random() < 0.10:
        metal[s], tone[s], rough[s] = 0.92, tone[s] * 0.75, rng.uniform(0.25, 0.42)
    if rng.random() < 0.045:
        warm[s] = 1
    small = min(w, h) / PX
    kind = rng.random()
    if small > 1.2 and kind < 0.10:             # a vent
        m = int(0.25 * min(w, h))
        inner = box(x + m, y + m, w - 2 * m, h - 2 * m)
        rows = np.arange(inner[0].stop - inner[0].start)[:, None]
        height[inner] += np.where(rows % 9 < 4, -0.16, 0.0)
        tone[inner] *= np.where(rows % 9 < 4, 0.25, 0.8)
    elif small > 1.4 and kind < 0.17:           # a hatch
        m = int(0.22 * min(w, h))
        groove(x + m, y + m, w - 2 * m, h - 2 * m, 3, 0.09)
        height[box(x + m + 3, y + m + 3, w - 2 * m - 6, h - 2 * m - 6)] += 0.05
        height[box(x + w // 2 - 4, y + m + 8, 8, 20)] += 0.06
    elif small > 0.9 and kind < 0.27:           # pipes
        across = w > h
        count = rng.integers(2, 5)
        for i in range(count):
            r = int(rng.uniform(0.09, 0.2) * PX) + 2
            c = int((i + 1) / (count + 1) * (h if across else w))
            span = np.arange(-r, r)
            bow = np.sqrt(np.maximum(r * r - (span + 0.5) ** 2, 0)) / PX
            if across:
                height[box(x + 4, y + c - r, w - 8, 2 * r)] = (up + bow)[:, None][: height[box(x + 4, y + c - r, w - 8, 2 * r)].shape[0]]
                metal[box(x + 4, y + c - r, w - 8, 2 * r)] = 0.9
            else:
                height[box(x + c - r, y + 4, 2 * r, h - 8)] = (up + bow)[None, :][:, : height[box(x + c - r, y + 4, 2 * r, h - 8)].shape[1]]
                metal[box(x + c - r, y + 4, 2 * r, h - 8)] = 0.9
    elif small > 0.7:
        if rng.random() < 0.5:
            rivets(x, y, w, h)
    groove(x, y, w, h, 3 if level == 0 else 2, 0.13 if level == 0 else 0.07)


def split(x, y, w, h, level, least):
    long = max(w, h) / PX
    if long < least or (long < 3.2 * least and rng.random() < 0.28):
        plate(x, y, w, h, level)
        if level == 0 and min(w, h) / PX > 2.2 and rng.random() < 0.55:
            m = int(0.3 * PX)
            split(x + m, y + m, w - 2 * m, h - 2 * m, 1, rng.uniform(0.9, 2.4))
        return
    cut = rng.uniform(0.3, 0.7)
    if w * rng.uniform(0.7, 1.3) > h:
        c = int(w * cut)
        split(x, y, c, h, level, least), split(x + c, y, w - c, h, level, least)
    else:
        c = int(h * cut)
        split(x, y, w, c, level, least), split(x, y + c, w, h - c, level, least)


split(0, 0, N, N, 0, 4.6)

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
    closed = np.clip(1 - 7.0 * np.maximum(smooth(height, 9) - height, 0) - 4.0 * np.maximum(smooth(height, 3) - height, 0), 0.15, 1)

    # Dirt sits in corners and runs down; edges are rubbed bright.
    edges = np.clip((height - smooth(height, 3)) * 26, 0, 1)
    down = np.zeros_like(height)
    drops = np.maximum(cloud(5, 2.0) - 1.6, 0)
    for i in range(1, 90, 3):
        down += np.roll(drops, i, 0) * (1 - i / 90)
    dirt = np.clip(0.30 * (1 - closed) + 0.10 * cloud(1, 60) + 0.07 * cloud(2, 14) + 0.05 * down + 0.10, 0, 0.75)
    grain = 0.02 * cloud(3, 1.2)
    base = tone * (1 - dirt) + 0.10 * dirt + grain + 0.16 * edges
    colour = np.dstack([base * 0.95, base * 0.965, base]) * 0.62
    paint = np.array([0.62, 0.26, 0.07])
    kept = warm * np.clip(1.15 - 1.5 * dirt - 0.9 * edges + 0.12 * cloud(4, 5), 0, 1)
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
write("plate", height, tone, rough, metal, warm)

# Decks with windows: at certain heights, so that they make long rows.
for deck in range(8):
    y = int((deck + 0.5) / 8 * N) - int(0.6 * PX)
    x = int(rng.uniform(0, 3) * PX)
    while x < N - int(3 * PX):
        if rng.random() < 0.34:
            x += int(rng.uniform(2, 7) * PX)
            continue
        run, wide, high = rng.integers(3, 12), int(rng.choice([0.55, 0.8, 1.5]) * PX), int(rng.uniform(0.7, 1.15) * PX)
        cool, on = rng.random() < 0.22, rng.uniform(0.35, 0.95)
        for _ in range(run):
            if x + wide > N - 8:
                break
            s = box(x, y, wide, high)
            height[box(x - 3, y - 3, wide + 6, high + 6)] = 0.05
            height[s], tone[s], rough[s], metal[s], warm[s] = -0.10, 0.06, 0.12, 0.0, 0
            if rng.random() < on:
                colour = np.array([0.62, 0.80, 1.0] if cool else [1.0, 0.74, 0.44]) * rng.uniform(0.35, 1.0)
                fall = np.linspace(1.0, 0.55, s[0].stop - s[0].start)[:, None, None]        # brightest under the ceiling
                light[s] = colour * fall
                if rng.random() < 0.3:                                                       # somebody has drawn the blind
                    light[box(x, y, wide, int(high * rng.uniform(0.2, 0.7)))] *= 0.12
            x += wide + int(0.45 * PX)
        x += int(rng.uniform(0.8, 3) * PX)

write("hull", height, tone, rough, metal, warm)
Image.fromarray(eight(light ** (1 / 2.2))).resize((1024, 1024), Image.LANCZOS).save(to / "hull_light.png", optimize=True)
