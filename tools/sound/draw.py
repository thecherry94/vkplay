"""Pictures of sounds for look.py and compare.py, made to be read by somebody who cannot hear: large letters, axes with numbers, the same colours for the same levels. numpy and Pillow, nothing else.

Every spectrogram shows how much energy lies in a twelfth of an octave, so noise and tones can be compared, and what the ear finds equally rough looks equally bright.
"""
import math

import numpy as np
from PIL import Image, ImageDraw, ImageFont

import hear

WIDE = 1600
GROUND, PLATE, GRID, TEXT, DIM = (16, 18, 24), (6, 7, 11), (58, 64, 78), (232, 236, 242), (150, 158, 172)
ONE, TWO, MARK = (110, 200, 255), (255, 170, 70), (120, 255, 150)
HERTZ = [20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000]
RANGE = 75                                                      # dB from the brightest to black
_heat = np.array([(6, 7, 11), (30, 16, 74), (84, 20, 120), (150, 34, 112), (212, 60, 70), (246, 124, 24), (252, 204, 60), (255, 255, 225)], float)
HEAT = np.stack([np.interp(np.linspace(0, 7, 256), np.arange(8), _heat[:, c]) for c in range(3)], axis=1).astype(np.uint8)
_apart = np.array([(70, 170, 255), (24, 60, 130), (12, 13, 18), (140, 50, 20), (255, 150, 50)], float)
APART = np.stack([np.interp(np.linspace(0, 4, 256), np.arange(5), _apart[:, c]) for c in range(3)], axis=1).astype(np.uint8)


def letters(size, bold=False):
    try:
        return ImageFont.truetype("DejaVuSans-Bold.ttf" if bold else "DejaVuSans.ttf", size)
    except OSError:
        return ImageFont.load_default(size)


SMALL, PLAIN, HEAD, TITLE = letters(18), letters(20), letters(21, True), letters(30, True)


def steps(a, b, most):
    """Round numbers between a and b, at most so many."""
    raw = max((b - a) / most, 1e-9)
    ten = 10 ** math.floor(math.log10(raw))
    step = next(m * ten for m in (1, 2, 5, 10) if m * ten >= raw * 0.999)
    return [step * i for i in range(math.ceil(a / step - 1e-6), math.floor(b / step + 1e-6) + 1)], step


def number(v, step):
    return f"{v:.{max(0, -math.floor(math.log10(step) + 1e-9))}f}"


def hz_text(v):
    return f"{v / 1000:g}k" if v >= 1000 else f"{v:g}"


class Panel:
    """A plate with a scale to the right and one upwards; x and y of numbers become pixels."""

    def __init__(self, page, box, right, up, log=False, title=None):
        self.page, self.d, self.box, self.right, self.up, self.log = page, ImageDraw.Draw(page), box, right, up, log
        self.d.rectangle(box, fill=PLATE)
        if title:
            self.d.text((box[0], box[1] - 6), title, font=HEAD, fill=TEXT, anchor="lb")

    def x(self, v):
        return self.box[0] + (v - self.right[0]) / (self.right[1] - self.right[0]) * (self.box[2] - self.box[0])

    def y(self, v):
        a, b = self.up
        part = math.log(max(v, 1e-9) / a) / math.log(b / a) if self.log else (v - a) / (b - a)
        return self.box[3] - part * (self.box[3] - self.box[1])

    def picture(self, levels, top, colours=HEAT, deep=RANGE):
        """levels: (rows from below, columns) in dB; nan is where the file cannot hold anything."""
        i = np.clip((levels - (top - deep)) / deep * 255, 0, 255)
        out = colours[np.nan_to_num(i).astype(np.uint8)]
        out[np.isnan(levels)] = (38, 42, 50)
        size = (int(self.box[2] - self.box[0]), int(self.box[3] - self.box[1]))
        self.page.paste(Image.fromarray(out[::-1]).resize(size, Image.BILINEAR), (int(self.box[0]), int(self.box[1])))

    def frequencies(self, words=True):
        for v in HERTZ:
            if self.up[0] * 0.99 <= v <= self.up[1] * 1.01:
                y = self.y(v)
                self.d.line([(self.box[0] - 7, y), (self.box[0], y)], fill=DIM, width=2)
                if v in (100, 1000, 10000):
                    for x in range(int(self.box[0]), int(self.box[2]), 16):
                        self.d.line([(x, y), (x + 3, y)], fill=(120, 126, 140))
                if words:
                    self.d.text((self.box[0] - 11, y), hz_text(v), font=PLAIN, fill=TEXT, anchor="rm")

    def heights(self, most=5, unit=""):
        values, step = steps(*self.up, most)
        for v in values:
            y = self.y(v)
            self.d.line([(self.box[0], y), (self.box[2], y)], fill=GRID)
            if self.box[1] + 4 <= y <= self.box[3] - 2 or v in self.up:
                self.d.text((self.box[0] - 11, min(max(y, self.box[1] + 9), self.box[3] - 9)), number(v, step) + unit, font=SMALL, fill=TEXT, anchor="rm")

    def times(self, words=True, most=12, factor=1, unit=" s"):
        values, step = steps(self.right[0] * factor, self.right[1] * factor, most)
        for i, v in enumerate(values):
            x = self.x(v / factor)
            self.d.line([(x, self.box[3]), (x, self.box[3] + 7)], fill=DIM, width=2)
            if words:
                self.d.text((x, self.box[3] + 9), number(v, step) + (unit if i == len(values) - 1 else ""), font=PLAIN, fill=TEXT, anchor="ma")

    def line(self, xs, ys, colour, width=3):
        lo, hi = min(self.up), max(self.up)
        self.d.line([(self.x(a), self.y(min(max(b, lo), hi))) for a, b in zip(xs, ys)], fill=colour, width=width)

    def label(self, x, y, words, colour=TEXT, font=SMALL, anchor="lm"):
        b = self.d.textbbox((x, y), words, font=font, anchor=anchor)
        over = min(0, self.box[2] - b[2] - 3) + max(0, self.box[0] - b[0] + 3)
        b = self.d.textbbox((x + over, y), words, font=font, anchor=anchor)
        self.d.rectangle((b[0] - 3, b[1] - 2, b[2] + 3, b[3] + 2), fill=(0, 0, 0))
        self.d.text((x + over, y), words, font=font, fill=colour, anchor=anchor)

    def wave(self, x, rate, colour):
        columns = int(self.box[2] - self.box[0])
        edges = np.linspace(self.right[0] * rate, self.right[1] * rate, columns + 1).astype(int)
        for c in range(columns):
            part = x[max(0, edges[c]):max(edges[c + 1], edges[c] + 1)] if edges[c + 1] > 0 else x[:0]
            if len(part):
                a, b = self.y(float(part.max())), self.y(float(part.min()))
                self.d.line([(self.box[0] + c, a - 0.5), (self.box[0] + c, b + 0.5)], fill=colour)


def scale(page, box, top, colours=HEAT, deep=RANGE, words="dB"):
    """What the colours mean."""
    strip = colours[np.linspace(255, 0, int(box[3] - box[1])).astype(np.uint8)][:, None].repeat(int(box[2] - box[0]), axis=1)
    page.paste(Image.fromarray(strip), (int(box[0]), int(box[1])))
    d = ImageDraw.Draw(page)
    for v in range(math.ceil((top - deep) / 10) * 10, math.floor(top) + 1, 10):
        y = box[3] - (v - top + deep) / deep * (box[3] - box[1])
        d.text((box[2] + 6, min(max(y, box[1] + 8), box[3] - 8)), f"{v:+d}" if colours is APART and v else str(v), font=SMALL, fill=TEXT, anchor="lm")
    d.text(((box[0] + box[2]) / 2 + 8, box[1] - 8), words, font=SMALL, fill=TEXT, anchor="mb")


def spectrogram(m, rate, right, up, columns, rows, longest):
    """(rows from below, columns) in dB, the energy of a twelfth of an octave around each row."""
    edges = np.geomspace(up[0], up[1], rows + 1)
    middle = np.sqrt(edges[:-1] * edges[1:])
    each = (right[1] - right[0]) / columns
    more = min(24, max(1, math.ceil(each / (longest / 16))))
    at = right[0] + (np.arange(columns * more) + 0.5) * each / more
    p = hear.power(m, rate, at, middle * 2 ** (-1 / 24), middle * 2 ** (1 / 24), longest)
    p = hear.db(p.reshape(columns, more, rows).mean(axis=1)).T
    p[middle > rate / 2] = np.nan
    return p, middle


def wrap(d, words, font, wide):
    lines = [""]
    for w in words.split():
        if d.textlength(lines[-1] + " " + w, font=font) > wide and lines[-1]:
            lines.append("")
        lines[-1] += (" " if lines[-1] else "") + w
    return lines


def one_sound(x, rate, f, title):
    """The picture of one sound: wave, loudness, spectrogram and mean spectrum, below them the strongest beginning and the tones."""
    page = Image.new("RGB", (WIDE, 1500), GROUND)
    d = ImageDraw.Draw(page)
    m, length = hear.one(x), len(x) / rate
    lines = wrap(d, title, TITLE, WIDE - 40)[:1]
    d.text((20, 10), lines[0], font=TITLE, fill=TEXT)
    for i, l in enumerate(wrap(d, f["words"], PLAIN, WIDE - 40)[:3]):
        d.text((20, 50 + 25 * i), l, font=PLAIN, fill=MARK)
    if f["silent"]:
        return page.crop((0, 0, WIDE, 130))
    left, end = 96, 1200
    right = (0.0, length)

    top = 1.05 * float(np.abs(x).max())
    p = Panel(page, (left, 160, end, 290), right, (-top, top), title="wave" + (" (left side blue, above; right side orange, below)" if x.shape[1] == 2 else ""))
    if x.shape[1] == 2:
        for c, colour, box in ((0, ONE, (left, 160, end, 224)), (1, TWO, (left, 226, end, 290))):
            Panel(page, box, right, (-top, top)).wave(x[:, c], rate, colour)
    else:
        p.wave(m, rate, ONE)
        p.heights(5)
    p.times(False)

    slow = hear.db(hear.strength(m, rate, 0.01) ** 2)
    most = math.ceil(slow.max() / 5) * 5
    p = Panel(page, (left, 330, end, 480), right, (most - 70, most), title="loudness, dB (mean of 10 ms); green: something begins, at so many seconds")
    p.heights(5)
    free = 0
    for o in f["onsets"]:
        at = p.x(o["at"])
        d.line([(at, p.box[1]), (at, p.box[3])], fill=MARK, width=2)
        words = f"{o['at']:.3f}" if length < 10 else f"{o['at']:.2f}"
        if at >= free:
            p.label(at + 4, p.box[3] - 13, words, MARK)
            free = at + d.textlength(words, font=SMALL) + 14
    count = min(1200, len(slow))
    parts = np.linspace(0, len(slow), count + 1).astype(int)
    p.line([(a + b) / 2 / rate for a, b in zip(parts, parts[1:])], [slow[a:b].max() for a, b in zip(parts, parts[1:])], ONE)
    p.times(False)

    up = (20, 20000)
    s, middle = spectrogram(m, rate, right, up, end - left, 480, 0.085 if length > 0.8 else 0.043)
    top = math.ceil(np.nanmax(s) / 5) * 5
    p = Panel(page, (left, 520, end, 1000), right, up, True, "spectrogram: Hz upwards, seconds to the right")
    p.picture(s, top)
    p.frequencies()
    p.times()
    if rate < 38000:
        p.label((left + end) / 2, p.y(rate / 2) - 10 if p.y(rate / 2) - p.box[1] > 24 else p.box[1] + 11, f"this file holds nothing above {rate / 2000:g} kHz", DIM, anchor="mm")

    mean, loud = hear.db((10 ** (s / 10)).mean(axis=1)), s.max(axis=1)
    q = Panel(page, (1246, 520, 1470, 1000), (top - RANGE, top), up, True, "all of it, dB")
    q.frequencies(False)
    ok = ~np.isnan(loud)
    q.d.line([(q.x(max(v, top - RANGE)), q.y(h)) for v, h in zip(loud[ok], middle[ok])], fill=TWO, width=2)
    q.d.line([(q.x(max(v, top - RANGE)), q.y(h)) for v, h in zip(mean[ok], middle[ok])], fill=ONE, width=3)
    q.times(most=4, unit="")
    q.label(1252, 988, "mean", ONE), q.label(1316, 988, "loudest", TWO)
    scale(page, (1500, 520, 1528, 1000), top)

    k = f["fades"]
    beats = f["swings"]
    facts = [f"{f['length']:.3f} s, {f['rate']} Hz, {f['channels']} ch", f"peak {f['peak_db']:.1f} dB, {f['lufs']:.1f} LUFS", f"loudest at {f['loudest']['at']:.3f} s",
             "-20/-40/-60 dB after " + " / ".join(f"{k[f'to_{n}_db']:.2f}" if k[f"to_{n}_db"] is not None else "-" for n in (20, 40, 60)) + " s",
             "no even fading" if not k["k"] else f"its end falls like exp(-{k['k']} t)" if k["only_its_end"] else f"fades like exp(-{k['k']} t)",
             f"tones: {100 * f['tonal_share']:.0f} % of the energy, {100 * f['tonal_share_heard']:.0f} % of what one hears",
             f"swings {beats['hertz']} Hz, depth {beats['depth']}" if beats else "no even swinging", "loop: " + ("yes" if f["loop"]["fits"] else "no")]
    if "stereo" in f:
        facts.append(f"stereo: {f['stereo']['words']}")
    if f["cut_off_tops"]:
        facts.append(f"CLIPPED ({f['cut_off_tops']} tops)")
    y = 160
    for i, line in enumerate(facts):
        for part in wrap(d, line, PLAIN, WIDE - 1230 - 12)[:2]:
            if y < 480:
                d.text((1230, y), part, font=PLAIN, fill=TWO if line.startswith("CLIPPED") else TEXT)
            y += 29

    start = f["strongest_onset"]
    around = (start - 0.02, start + 0.15)
    p = Panel(page, (left, 1080, 770, 1170), around, (-1.05 * float(np.abs(x).max()), 1.05 * float(np.abs(x).max())), title=f"the beginning at {start:.3f} s, with short windows")
    p.wave(m, rate, ONE)
    p = Panel(page, (left, 1176, 770, 1460), around, (40, 20000), True)
    s, _ = spectrogram(m, rate, around, p.up, 674, 284, 0.012)
    p.picture(s, math.ceil(np.nanmax(s) / 5) * 5)
    p.frequencies()
    shown = Panel.__new__(Panel)                                # its axis counts from the beginning itself
    shown.__dict__ = {**p.__dict__, "right": (-0.02, 0.15)}
    shown.times(most=9, factor=1000, unit=" ms")

    highest = max([400] + [1.6 * t["highest"] for t in f["tones"]])
    up = (20, min(20000, highest))
    first = f.get("tones_looked_for_in", [0.0, length])
    right = (first[0], min(length, first[1]))
    p = Panel(page, (890, 1080, 1528, 1460), right, up, True, f"tones ({len(f['tones'])} found), with long windows")
    s, _ = spectrogram(m, rate, right, up, 638, 380, min(0.25, max(0.03, length / 4)))
    p.picture(s - 12, math.ceil(np.nanmax(s) / 5) * 5)          # darker, so that the lines stand out
    p.frequencies()
    p.times(most=7)
    used = []
    for t in f["tones"]:
        p.line([w[0] for w in t["way"]], [w[1] for w in t["way"]], MARK, 2)
        for at, hz, side in ((t["way"][0][0], t["hertz_at_begin"] if t["glides"] else t["hertz"], "lm"), (t["way"][-1][0], t["hertz_at_end"], "rm")):
            px, py = p.x(at) + (5 if side == "lm" else -5), p.y(min(max(hz, up[0]), up[1])) - 13
            if side == "rm" and (not t["glides"] or p.x(t["way"][-1][0]) - p.x(t["way"][0][0]) < 110) or any(abs(py - b) < 22 and abs(px - a) < 90 for a, b in used):
                continue
            used.append((px, py))
            p.label(px, max(py, p.box[1] + 12), f"{hz:.0f} Hz", MARK, anchor=side)
    if not f["tones"]:
        p.label((890 + 1528) / 2, 1270, "none: this is noise", MARK, HEAD, "mm")
    return page


def overview(x, rate, pieces, title, words):
    """A recording with several sounds in it: where each of them is, with its number."""
    page = Image.new("RGB", (WIDE, 800), GROUND)
    d = ImageDraw.Draw(page)
    d.text((20, 10), wrap(d, title, TITLE, WIDE - 40)[0], font=TITLE, fill=TEXT)
    d.text((20, 52), words, font=PLAIN, fill=MARK)
    m, right, up = hear.one(x), (0.0, len(x) / rate), (20, 20000)
    top = max(1e-4, 1.05 * float(np.abs(x).max()))
    a = Panel(page, (96, 130, 1480, 270), right, (-top, top), title="wave, and the number of each sound")
    a.wave(m, rate, ONE)
    s, _ = spectrogram(m, rate, right, up, 1384, 420, 0.085)
    top = math.ceil(np.nanmax(s) / 5) * 5
    b = Panel(page, (96, 320, 1480, 740), right, up, True, "spectrogram: Hz upwards, seconds to the right")
    b.picture(s, top), b.frequencies(), b.times()
    scale(page, (1505, 320, 1530, 740), top)
    free = 0
    for i, (begin, end) in enumerate(pieces, 1):
        for p in (a, b):
            for t, colour in ((begin, MARK), (end, TWO)):
                p.d.line([(p.x(t), p.box[1]), (p.x(t), p.box[3])], fill=colour)
        if a.x(begin) >= free:
            a.label(a.x(begin) + 4, a.box[1] + 13, str(i), MARK, HEAD)
            free = a.x(begin) + 40
    return page


def two_sounds(xs, rate, names, starts, words, difference):
    """Two sounds above each other on the same scales, both equally loud and beginning at the same moment, and what the second has more or less."""
    page = Image.new("RGB", (WIDE, 1500), GROUND)
    d = ImageDraw.Draw(page)
    d.text((20, 10), wrap(d, f"A: {names[0]}", TITLE, 760)[0], font=TITLE, fill=ONE)
    d.text((800, 10), wrap(d, f"B: {names[1]}", TITLE, 760)[0], font=TITLE, fill=TWO)
    for i, l in enumerate(wrap(d, words, PLAIN, WIDE - 40)[:3]):
        d.text((20, 50 + 25 * i), l, font=PLAIN, fill=MARK)
    before = max(starts)
    right = (-before, max(len(x) / rate - s for x, s in zip(xs, starts)))
    left, end, up = 96, 1200, (20, 20000)
    levels = [hear.db(hear.strength(x, rate, 0.01) ** 2) for x in xs]
    most = math.ceil(max(l.max() for l in levels) / 5) * 5
    p = Panel(page, (left, 160, end, 350), right, (most - 70, most), title="loudness, dB; both made equally loud, 0 s is where they begin")
    p.heights(5)
    for l, s, colour in zip(levels, starts, (ONE, TWO)):
        parts = np.linspace(0, len(l), min(1200, len(l)) + 1).astype(int)
        p.line([(a + b) / 2 / rate - s for a, b in zip(parts, parts[1:])], [l[a:b].max() for a, b in zip(parts, parts[1:])], colour)
    p.times()
    pictures = []
    longest = 0.085 if right[1] - right[0] > 0.8 else 0.043
    for x, s in zip(xs, starts):
        seen, middle = spectrogram(x, rate, (right[0] + s, right[1] + s), up, end - left, 320, longest)
        pictures.append(seen)
    top = math.ceil(max(np.nanmax(s) for s in pictures) / 5) * 5
    for s, name, y, colour in zip(pictures, "AB", (420, 780), (ONE, TWO)):
        q = Panel(page, (left, y, end, y + 320), right, up, True, f"{name}: spectrogram")
        q.picture(s, top), q.frequencies(), q.times(False)
        scale(page, (1500, y, 1528, y + 320), top)
    m = Panel(page, (1246, 420, 1470, 740), (top - RANGE, top), up, True, "mean, dB")
    m.frequencies(False), m.times(most=4, unit="")
    for s, colour in zip(pictures, (ONE, TWO)):
        mean, ok = hear.db((10 ** (s / 10)).mean(axis=1)), ~np.isnan(s[:, 0])
        m.d.line([(m.x(max(v, top - RANGE)), m.y(h)) for v, h in zip(mean[ok], middle[ok])], fill=colour, width=3)
    floor = top - 60
    apart = np.maximum(pictures[1], floor) - np.maximum(pictures[0], floor)
    q = Panel(page, (left, 1140, end, 1460), right, up, True, "B against A: orange is more, blue is less, black is alike")
    q.picture(apart, 20, APART, 40), q.frequencies(), q.times()
    scale(page, (1500, 1140, 1528, 1460), 20, APART, 40)
    y = 160
    for line in difference:
        for i, part in enumerate(wrap(d, line, SMALL, WIDE - 1230 - 10)):
            if y < 385:
                d.text((1230 + (12 if i else 0), y), part, font=SMALL, fill=TEXT)
            y += 23
    m.label(1252, 728, "A", ONE, HEAD), m.label(1278, 728, "B", TWO, HEAD)
    return page
