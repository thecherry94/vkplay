"""sheet.py <masses.npz> <out.jpg> <words|words|...>: the grey masses of each variant in one row, two variants beside each other."""
import glob, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont
z, out, words = np.load(sys.argv[1]), sys.argv[2], sys.argv[3].split("|")
font = ImageFont.truetype(sorted(glob.glob("build/fonts-*/Rajdhani-Bold.ttf"))[0], 26)
ids = sorted({k[1:] for k in z.files})
W, H, pad = 640 + 640 + 480, 480, 44
im = Image.new("RGB", (W, (H + pad) * len(ids)), (14, 14, 14))
d = ImageDraw.Draw(im)
for i, k in enumerate(ids):
    y = i * (H + pad)
    d.text((14, y + 8), words[i], fill=(225, 225, 220), font=font)
    for x, q in ((0, "q"), (640, "s"), (1280, "a")):
        im.paste(Image.fromarray(z[q + k]), (x, y + pad))
im.save(out, quality=90)
print(im.size)
