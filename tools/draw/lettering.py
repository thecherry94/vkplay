"""The words on a drawing, and its small views (ship_drawing.py calls this: Blender's own Python has no PIL).
  python3 tools/draw/lettering.py <path without ending>      python3 tools/draw/lettering.py sheet <out.jpg> <a.png> <b.png> ..."""
import glob
import json
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))


def font(size, bold=True):
    found = sorted(glob.glob(os.path.join(HERE, "..", "..", "build", "fonts-*", "Rajdhani-Bold.ttf" if bold else "Rajdhani-SemiBold.ttf"))) or sorted(glob.glob(os.path.join(HERE, "..", "..", "build", "fonts-*", "Rajdhani-*.ttf")))
    return ImageFont.truetype(found[0], size) if found else ImageFont.load_default(size)


def wrapped(d, words, f, wide):
    lines, line = [], ""
    for w in words.split():
        if d.textlength(f"{line} {w}".strip(), font=f) > wide and line:
            lines.append(line)
            line = w
        else:
            line = f"{line} {w}".strip()
    return lines + [line]


def lettered(path):
    z, t = np.load(path + ".npz"), json.load(open(path + ".json"))
    im = Image.fromarray(z["a"]).convert("RGBA")
    over = Image.new("RGBA", im.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(over)
    w, h = im.size
    d.text((58, 40), t["title"], font=font(56), fill=(232, 230, 224, 255))
    for i, line in enumerate(wrapped(d, t["idea"], font(29, False), 820)):
        d.text((60, 104 + 34 * i), line, font=font(29, False), fill=(190, 190, 186, 255))
    long_ = t.get("measures") or f"{t['size'][2]:g} m long, {t['size'][0]:g} m wide, {t['size'][1]:g} m high" + (f"  ({t['size_of']})" if t["size_of"] else "")
    d.text((w - 60 - d.textlength(long_, font=font(29, False)), 52), long_, font=font(29, False), fill=(190, 190, 186, 255))
    # the small views, one beside the other at the lower edge
    x = 46
    for i in range(3):
        if f"s{i}" not in z:
            break
        a = np.dstack((z[f"s{i}"], z[f"c{i}"]))
        small = Image.fromarray(a, "RGBA").resize((364, 182), Image.LANCZOS)
        d.rounded_rectangle((x, h - 232, x + 384, h - 30), 14, fill=(10, 13, 18, 150), outline=(190, 190, 184, 90), width=2)
        over.alpha_composite(small, (x + 10, h - 226))
        d.text((x + 14, h - 66), ("from the side", "from above", "from ahead")[i], font=font(24, False), fill=(196, 194, 186, 230))
        x += 402
    # notes: a line from the place to words at the nearer side, none over another
    f = font(28, False)
    taken = {0: [], 1: []}
    order = sorted(range(len(t["notes"])), key=lambda k: z["where"][k][1])
    for k in order:
        px, py = z["where"][k]
        right = 1 if px > w / 2 else 0
        lines = wrapped(d, t["notes"][k], f, 330)
        high = 32 * len(lines)
        y = max(250 if not right else 130, min(py - high / 2, h - 270 - high))
        for a, b in taken[right]:
            if y < b + 18 and y + high > a - 18:
                y = b + 18
        taken[right].append((y, y + high))
        wide = max(d.textlength(line, font=f) for line in lines)
        tx = w - 56 - wide if right else 60
        for i, line in enumerate(lines):
            d.text((tx, y + 32 * i), line, font=f, fill=(240, 234, 220, 255), stroke_width=3, stroke_fill=(10, 12, 16, 190))
        ex = tx - 12 if right else tx + wide + 12
        d.line((ex, y + high / 2, px, py), fill=(240, 234, 220, 170), width=2)
        d.ellipse((px - 5, py - 5, px + 5, py + 5), fill=(240, 234, 220, 230))
    Image.alpha_composite(im, over).convert("RGB").save(path + ".png")
    for end in (".npz", ".json"):
        os.remove(path + end)


def sheet(out, files):
    ims = [Image.open(f).convert("RGB").resize((1200, 675), Image.LANCZOS) for f in files]
    o = Image.new("RGB", (2416, 691 * ((len(ims) + 1) // 2) - 16), (8, 10, 14))
    for k, im in enumerate(ims):
        o.paste(im, ((k % 2) * 1216, (k // 2) * 691))
    o.save(out, quality=92)


if __name__ == "__main__":
    sheet(sys.argv[2], sys.argv[3:]) if sys.argv[1] == "sheet" else lettered(sys.argv[1])
