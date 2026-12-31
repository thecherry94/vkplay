"""Paint as it is on a ship that somebody looks after: python3 tools/space/paint_lacquer.py assets/models/space/hull
A tile of 1024 texels without a single line in it, since plates and seams are in the shape: a few soft clouds in the colour, wiped places and hair-thin scratches in the shine, nothing in the height."""
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

N = 1024
rng = np.random.default_rng(41)


def clouds(first, octaves, falls=0.55):
    """Soft, and the same at opposite edges."""
    k = np.fft.fftfreq(N) * N
    r = np.hypot(*np.meshgrid(k, k))
    out = np.zeros((N, N))
    for o in range(octaves):
        f = first * 2 ** o
        band = np.exp(-((r - f) / (0.5 * f)) ** 2)
        x = np.fft.ifft2(np.fft.fft2(rng.standard_normal((N, N))) * band).real
        out += falls ** o * x / x.std()
    return out / out.std()


def strokes(many, long_, wide):
    im = Image.new("L", (3 * N, 3 * N), 0)
    d = ImageDraw.Draw(im)
    for _ in range(many):
        x, y, a, l, v = rng.uniform(0, N), rng.uniform(0, N), rng.normal(0.2, 0.5), rng.exponential(long_), int(rng.uniform(60, 255))
        for i in range(3):
            for j in range(3):
                d.line([(x + i * N, y + j * N), (x + i * N + l * np.cos(a), y + j * N + l * np.sin(a))], fill=v, width=wide)
    return np.array(im.crop((N, N, 2 * N, 2 * N)).filter(ImageFilter.GaussianBlur(0.6)), float) / 255


soft, fine = clouds(2, 4), clouds(24, 3)
base = np.clip(0.970 + 0.009 * soft + 0.004 * fine, 0, 1)
rough = np.clip(0.33 + 0.035 * soft + 0.05 * np.clip(clouds(5, 3), 0, 3) + 0.10 * strokes(260, 70, 1) + 0.05 * strokes(40, 160, 2), 0.05, 1)
to = sys.argv[1]
Image.fromarray((np.repeat(base[..., None], 3, 2) * 255).round().astype(np.uint8)).save(f"{to}/lacquer_base.png", optimize=True)
Image.fromarray((np.stack([np.ones((N, N)), rough, np.ones((N, N))], 2) * 255).round().astype(np.uint8)).save(f"{to}/lacquer_orm.png", optimize=True)
Image.new("RGB", (4, 4), (128, 128, 255)).save(f"{to}/lacquer_normal.png")
