"""Pictures of films for look.py and compare.py, made to be read by somebody who sees only stills. Pillow and numpy; letters, scales and colours are those of tools/sound/draw.py. No program of its own.

Time goes to the right in all of them, and what is marked in one has the same colour in the others.
"""
import math

import numpy as np
from PIL import Image, ImageDraw

import film as films                                            # first: it says where tools/sound is
import draw
import hear
from measure import CLEAR, runs
from draw import DIM, GROUND, MARK, ONE, PLAIN, SMALL, TEXT, TITLE, TWO, HEAD, Panel

RED, VIOLET, WIDE = (255, 90, 90), (200, 150, 255), 2400
MARKS = {"cut": RED, "odd frame": RED, "jump": RED, "repeated": VIOLET, "torn": RED, "late": VIOLET, "flash": TWO, "light on": TWO, "new": TWO}


def marks(f):
    """{frame: what is special about it}, the most important last."""
    out = {}
    for name, rows in (("late", f["frame_times"]["late"]), ("flash", f["flashes"]), ("new", f["leaps"]), ("jump", f["whole_picture"]["jumps"] + [j for t in f["things"] if (t["unevenness_percent"] or 0) < CLEAR for j in t["jumps"]]), ("torn", f["torn"]), ("odd frame", f["odd_frames"]), ("cut", f["cuts"])):
        for r in rows:
            out[r["frame"]] = "light on" if name == "flash" and not r["falls_back"] else name
    for i in f["repeated"]["frames"]:
        out.setdefault(i, "repeated")
    return out


def choose(curves, special, count, first=0, last=None):
    """Which frames to show: the special ones, and between them many where much changes and few where it is calm."""
    n = len(curves["times"])
    last = n - 1 if last is None else last
    if last - first + 1 <= count:
        return list(range(first, last + 1))
    change = np.minimum(curves["step"], 40) ** 0.6 + 2 * np.minimum(np.linalg.norm(curves["move"], axis=1), 2) ** 0.6
    part = np.arange(n)[first:last + 1]
    change = change[part]
    weight = np.concatenate([[0], np.cumsum(0.4 / len(part) + 0.6 * change[1:] / max(change[1:].sum(), 1e-9))])
    must = {first, last}
    order = ["cut", "odd frame", "torn", "jump", "flash", "light on", "new"]
    for i in sorted((i for i, w in special.items() if w in order and first < i < last), key=lambda i: order.index(special[i])):
        if len(must) < 0.6 * count:
            must.add(i)
            if special[i] == "cut" and i - 1 > first:
                must.add(i - 1)
    chosen = sorted(must)
    while len(chosen) < count:                                  # the heaviest gap is halved
        gaps = [(weight[b - first] - weight[a - first] if b - a > 1 else -1, k) for k, (a, b) in enumerate(zip(chosen, chosen[1:]))]
        heavy, k = max(gaps)
        if heavy < 0:
            break
        a, b = chosen[k], chosen[k + 1]
        middle = int(np.searchsorted(weight, (weight[a - first] + weight[b - first]) / 2)) + first
        chosen.insert(k + 1, min(max(middle, a + 1), b - 1))
    return chosen


def tiles(w, h, count, wide=WIDE, high=1900):
    """(columns, width, height) of the largest pictures of which so many fit on a page."""
    best = (1, 2, 2)
    for columns in range(1, count + 1):
        rows = math.ceil(count / columns)
        s = min(((wide - 10 * (columns + 1)) / columns) / w, ((high - 60) / rows - 42) / h, 1.5)
        if s > 0 and s * w > best[1]:
            best = (columns, max(2, int(s * w)), max(2, int(s * h)))
    return best


def sheet(pictures, chosen, curves, special, title, size, columns, words=""):
    """Frames side by side, each with its time, its number and how long after the one before it is."""
    w, h = size
    rows = math.ceil(len(chosen) / columns)
    page = Image.new("RGB", (max(900, columns * (w + 10) + 10), 60 + rows * (h + 42)), GROUND)
    d = ImageDraw.Draw(page)
    d.text((12, 8), draw.wrap(d, title, HEAD, page.width - 30)[0], font=HEAD, fill=TEXT)
    d.text((12, 34), draw.wrap(d, words, SMALL, page.width - 30)[0], font=SMALL, fill=DIM)
    times = curves["times"]
    for k, i in enumerate(chosen):
        x, y = 10 + k % columns * (w + 10), 60 + k // columns * (h + 42)
        what = special.get(i)
        colour = MARKS.get(what, TEXT)
        label = f"{times[i]:.3f} s"
        d.text((x + 2, y + 2), label, font=HEAD, fill=colour)
        more = d.textlength(label, font=HEAD) + 12
        rest = f"#{i + curves['first']}" + (f"  +{1000 * (times[i] - times[chosen[k - 1]]):.0f} ms" if k else "")
        if what:
            rest += f"  {what.upper()}"
        if more + d.textlength(rest, font=SMALL) < w:
            d.text((x + more, y + 4), rest, font=SMALL, fill=colour if what else DIM)
        p = pictures[i]
        page.paste(p if p.size == size else p.resize(size, Image.LANCZOS), (x, y + 30))
        if what:
            d.rectangle((x - 3, y + 27, x + w + 2, y + 32 + h), outline=colour, width=3)
    return page


# slices through time

def busiest(slices):
    """Two of the lines, far enough from each other, in which most happens."""
    if len(slices) < 2:
        return [2, 4]
    some = slices[::max(1, len(slices) // 600)].astype(np.int16)
    worth = np.abs(np.diff(some, axis=0)).mean(axis=(0, 2, 3))
    first = int(worth.argmax())
    worth[max(0, first - 1):first + 2] = -1
    return sorted((first, int(worth.argmax())))


def slice_picture(slices, line, kept_times, begin, end, size):
    """One line of the picture over time: time to the right, along the line downwards. Nothing is blended in time, so steps stay steps."""
    wide, high = size
    at = begin + (np.arange(wide) + 0.5) / wide * (end - begin)
    i = np.searchsorted(kept_times, at + 1e-9, side="right") - 1
    p = slices[i.clip(0, len(slices) - 1), line].transpose(1, 0, 2).copy()
    p[:, (i < 0) | (at > kept_times[-1] + max(0.034, (kept_times[-1] - kept_times[0]) / max(1, len(kept_times) - 1)))] = 38
    return Image.fromarray(p).resize((wide, high), Image.BILINEAR if high >= p.shape[0] else Image.BOX)


def key(picture, watcher, columns, rows, wide):
    """Where in the picture the slices were cut."""
    p = picture.resize((wide, round(wide * picture.height / picture.width)), Image.LANCZOS)
    d = ImageDraw.Draw(p)
    for name, line in zip("AB", columns):
        x = (watcher.column_at[line] + 0.5) / watcher.w * p.width
        d.line([(x, 0), (x, p.height)], fill=MARK, width=3)
        d.rectangle((x + 3, 3, x + 24, 28), fill=(0, 0, 0)), d.text((x + 6, 3), name, font=HEAD, fill=MARK)
    for name, line in zip("CD", rows):
        y = (watcher.row_at[line] + 0.5) / watcher.h * p.height
        d.line([(0, y), (p.width, y)], fill=TWO, width=3)
        d.rectangle((3, y + 3, 24, y + 28), fill=(0, 0, 0)), d.text((6, y + 3), name, font=HEAD, fill=TWO)
    return p


def slice_lines(watcher):
    return busiest(np.array(watcher.slices_y)), busiest(np.array(watcher.slices_x))


def slices_page(watcher, curves, f, picture, title):
    """strips.png"""
    times = curves["times"]
    usual = f["frame_times"]["usual_ms"] / 1000
    right = (float(times[0]), float(times[-1] + usual))
    columns, rows = slice_lines(watcher)
    ys, xs = np.array(watcher.slices_y), np.array(watcher.slices_x)     # columns run down the picture, rows across
    kept = times[watcher.kept]
    left, end = 70, 1880
    page = Image.new("RGB", (WIDE, 1720), GROUND)
    d = ImageDraw.Draw(page)
    d.text((20, 8), draw.wrap(d, f"{title}: slices through time", TITLE, WIDE - 40)[0], font=TITLE, fill=TEXT)
    y = 90
    special = marks(f)
    for name, line, high, slices, words, colour in (("A", columns[0], 330, ys, "a column of the picture, top to bottom", MARK), ("B", columns[1], 330, ys, "another column", MARK), ("C", rows[0], 400, xs, "a row of the picture: its left end is above, its right end below", TWO), ("D", rows[1], 400, xs, "another row", TWO)):
        p = Panel(page, (left, y, end, y + high), right, (0, 1))
        d.text((left, y - 6), f"{name}: {words}", font=HEAD, fill=colour, anchor="lb")
        page.paste(slice_picture(slices, line, kept, *right, (end - left, high)), (left, y))
        for i, what in special.items():
            if i < len(times) and what != "repeated":
                d.line([(p.x(times[i]), y - 5), (p.x(times[i]), y)], fill=MARKS[what], width=3)
        p.times(words=name == "D", most=14)
        y += high + 42
    at = 90
    where = key(picture, watcher, columns, rows, WIDE - end - 50)
    if where.height > 800:
        where = where.resize((round(where.width * 800 / where.height), 800))
    page.paste(where, (end + 30, at))
    at += where.height + 24
    each = (end - left) / max(1, len(times))
    for words, colour in (("Each strip is one line of the picture, seen over time.", TEXT), ("Even movement: a clean slanted line, the steeper the faster. Rest: level lines.", TEXT), ("Soft start: a curve. Abrupt start: a corner.", TEXT), ("Stutter: stairs. Shaking: a zigzag.", TEXT), ("Flicker: upright stripes that come back.", TEXT),
                          ("A cut: all four change at one upright edge.", TEXT), (f"One frame is {each:.1f} pixels wide here." + ("" if each >= 2 else " Single frames are lost at this scale: use --from and --to, or --at."), DIM), ("Ticks above a strip: red cut, jump or odd frame, orange flash or something new, violet late frame.", DIM)):
        for part in draw.wrap(d, words, PLAIN, WIDE - end - 50):
            d.text((end + 30, at), part, font=PLAIN, fill=colour)
            at += 27
        at += 8
    return page


# curves

def top_of(*curves, least=0.05):
    """A height that shows nearly everything; single wild values are cut off."""
    v = np.concatenate([np.abs(c).ravel() for c in curves if len(c)] or [np.zeros(1)])
    v = v[np.isfinite(v)]
    return max(least, 1.12 * float(min(v.max(), 1.6 * np.percentile(v, 99.3))) if len(v) else least)


def thin(x, y, most=2400):
    """Fewer points for a drawing, but no peak lost."""
    if len(x) <= 2 * most:
        return x, y
    edges = np.linspace(0, len(x), most + 1).astype(int)
    pick = [k for a, b in zip(edges, edges[1:]) for k in sorted({a + int(np.argmin(y[a:b])), a + int(np.argmax(y[a:b]))})]
    return x[pick], y[pick]


def curves_page(curves, f, sound, title, words, begin=0.0):
    """motion.png"""
    times, whole, things = curves["times"], curves["whole"], curves["things"]
    right = (float(times[0]), float(max(times[-1], times[0] + 0.01)))
    left, end = 120, 1660
    page = Image.new("RGB", (2000, 2040 if sound else 1600), GROUND)
    d = ImageDraw.Draw(page)
    d.text((20, 8), draw.wrap(d, title, TITLE, 1960)[0], font=TITLE, fill=TEXT)
    y = 50
    for line in draw.wrap(d, words, PLAIN, 1960)[:5]:
        d.text((20, y), line, font=PLAIN, fill=MARK)
        y += 26
    y = 220
    panels = []

    def panel(high, up, name, notes=(), **more):
        nonlocal y
        p = Panel(page, (left, y, end, y + high), right, up, title=name, **more)
        q = y
        for words, colour in notes:
            for part in draw.wrap(d, words, SMALL, 2000 - end - 30):
                d.text((end + 18, q), part, font=SMALL, fill=colour)
                q += 22
            q += 4
        y += high + 44
        panels.append(p)
        return p

    def curve(p, x, v, colour, width=2):
        p.line(*thin(np.asarray(x), np.asarray(v, float)), colour, width)

    good = [m for m in things if (m["unevenness_percent"] or 0) < CLEAR]
    others = [m for m in things if (m["unevenness_percent"] or 0) >= CLEAR]
    speeds = [np.linalg.norm(m["smooth"], axis=1) for m in good]
    p = panel(230, (0, top_of(whole["speed"][1:], *speeds)), "speed, widths of the picture per second", [("the whole picture", ONE), ("the largest thing that moves otherwise", TWO), *([("faint: many things, now one, now another", tuple(c // 2 for c in TWO))] if others else []), ("red: a jump or an odd frame", RED), ("thin: frame by frame, thick: smoothed over 40 ms", DIM)])
    p.heights(4)
    curve(p, times[1:], whole["speed"][1:], tuple(c * 5 // 9 for c in ONE), 1)
    curve(p, times, np.linalg.norm(whole["smooth"], axis=1), ONE, 3)
    for m in others:
        curve(p, times[m["a"]:m["b"]], m["speed"], tuple(c * 2 // 5 for c in TWO), 1)
    for m, s in zip(good, speeds):
        t = times[m["a"]:m["b"]]
        curve(p, t, m["speed"], tuple(c // 2 for c in TWO), 1), curve(p, t, s, TWO, 3)
    v, top = whole["smooth"], top_of(whole["smooth"])
    w = f["whole_picture"]
    p = panel(170, (-top, top), "of the whole picture: shift, zoom and turn, w/s", [("to the right", ONE), ("down", MARK), ("larger (it comes closer)", TWO), ("clockwise", VIOLET), (f"in all {w['way_right']:+.2f} right, {w['way_down']:+.2f} down, x {w['zoom']:.2f}, {w['turn_degrees']:+.0f} degrees", DIM)])
    p.heights(4)
    for k, colour in enumerate((ONE, MARK, TWO, VIOLET)):
        curve(p, times, v[:, k], colour)
    p = panel(120, (0, top_of(whole["acceleration"], *(m["acceleration"] for m in good), least=1)), "acceleration, w/s2: a high thin peak is a blow, a low hump a push", [("whole picture", ONE), ("thing", TWO)])
    p.heights(3)
    q = panel(120, (0, top_of(whole["jerk"], *(m["jerk"] for m in good), least=20)), "jerk, w/s3: how suddenly the push itself begins and ends", [("whole picture", ONE), ("thing", TWO)])
    q.heights(3)
    for name, where in (("acceleration", p), ("jerk", q)):
        for m in good:
            curve(where, times[m["a"]:m["b"]], m[name], TWO)
        curve(where, times, whole[name], ONE)
    share = 100 * curves["changed"]
    p = panel(100, (0, top_of(share, least=2)), "changed since the frame before, % of the picture", [("violet below: a repeated frame", VIOLET)])
    p.heights(3), curve(p, times[1:], share[1:], ONE)
    for t in f["repeated"]["times"]:
        d.line([(p.x(t), p.box[3] - 26), (p.x(t), p.box[3])], fill=VIOLET, width=2)
    light = curves["light"]
    middle, half = (light.max() + light.min()) / 2, max(6.0, 0.56 * float(np.ptp(light)))
    p = panel(120, (max(0, middle - half), middle + half), "brightness of the picture, 0 to 255; orange: restlessness from frame to frame, 5 times enlarged", [(f"{g['hertz']:g} Hz, {g['percent']:.0f} %: {g['where']}", TWO) for g in f["flicker"][:4]] or [("no even flicker", DIM)])
    p.heights(3), curve(p, times, p.up[0] + 5 * curves["restless"], TWO, 1), curve(p, times, light, ONE)
    gaps = 1000 * curves["gaps"]
    ft = f["frame_times"]
    p = panel(80, (0, max(2.2 * ft["usual_ms"], 1.05 * float(gaps.max()) if len(gaps) else 1)), "time between frames, ms", [(f"usually {ft['usual_ms']:g}, {ft['late_count']} late", VIOLET if ft["late_count"] else DIM)])
    p.heights(2)
    if len(gaps):
        curve(p, times[1:], gaps, VIOLET)
    if sound:
        x, rate = sound
        shown = (right[0] - begin, right[1] - begin)
        slow = hear.db(hear.strength(x, rate, 0.01) ** 2)
        most = math.ceil(slow.max() / 5) * 5
        p = panel(130, (most - 60, most), "loudness, dB; green: a sound begins; orange: how much later than its picture (ms)", [(f"{len(f['sound']['onsets'])} beginnings, {len(f['sound']['pairs'])} of them near a sudden change of the picture", DIM), ("up to 60 ms late is not noticed; before the picture it is wrong", DIM)])
        p.heights(3)
        curve(p, begin + np.arange(0, len(slow), rate // 500) / rate, slow[::rate // 500], ONE)
        free = 0
        for o in f["sound"]["onsets"]:
            if right[0] <= o["at"] <= right[1]:
                d.line([(p.x(o["at"]), p.box[1]), (p.x(o["at"]), p.box[3])], fill=MARK, width=2)
        for o in f["sound"]["pairs"]:
            a, b = p.x(o["picture"]), p.x(o["sound"])
            d.line([(a, p.box[1] + 8), (b, p.box[1] + 8)], fill=TWO, width=5)
            if min(a, b) > free:
                p.label(max(a, b) + 6, p.box[1] + 12, f"{o['sound_later_by_ms']:+.0f}", TWO)
                free = max(a, b) + 60
        s, _ = draw.spectrogram(x, rate, shown, (40, 20000), end - left, 230, 0.085 if shown[1] - shown[0] > 1.5 else 0.043)
        p = panel(230, (40, 20000), "spectrogram: Hz upwards", log=True)
        p.picture(s, math.ceil(np.nanmax(s) / 5) * 5), p.frequencies()
    bottom = panels[-1]
    bottom.times(most=14)
    free = 0
    for e in f["sudden"]:                                       # through all panels, so that causes and effects meet
        at = bottom.x(e["time"])
        bad = any(k in e["what"] for k in ("cut", "odd", "jump"))
        for p in panels if bad else panels[:1]:
            d.line([(at, p.box[1]), (at, p.box[3])], fill=RED if bad else (90, 98, 112), width=2 if bad else 1)
        if at > free:
            panels[0].label(at + 3, panels[0].box[1] + 12, f"{e['time']:.2f}", RED if bad else DIM)
            free = at + 64
    return page.crop((0, 0, 2000, min(page.height, int(bottom.box[3]) + 50)))


# a close look

def arrows(picture, found, factor):
    """Where every part of the picture goes, `factor` times as long as in one frame."""
    p = picture.copy()
    d = ImageDraw.Draw(p)
    if found is None:
        return p
    for place, way in zip(*found):
        a = np.array([place.real, place.imag]) * p.width
        b = a + np.array([way.real, way.imag]) * p.width * factor
        length = float(np.hypot(*(b - a)))
        if length < 3:
            d.ellipse((*(a - 2), *(a + 2)), fill=DIM)
            continue
        e = (b - a) / length
        side, head = np.array([-e[1], e[0]]), min(14, 0.5 * length)
        for colour, width in (((0, 0, 0), 6), (MARK, 3)):
            d.line([tuple(a), tuple(b)], fill=colour, width=width)
            d.line([tuple(b - head * e + 0.6 * head * side), tuple(b), tuple(b - head * e - 0.6 * head * side)], fill=colour, width=width, joint="curve")
    return p


def close_look(film, watcher, curves, f, at, title):
    """at_S.png: consecutive frames with what changed in each, ways as arrows, and the second around as curve and slices; and at_S_second.png."""
    times, special = curves["times"], marks(f)
    n = len(times)
    middle = int(np.abs(times - at).argmin())
    portrait = film.height > film.width
    count = min(n, 10 if portrait else 6)
    first = min(max(0, middle - (count - 1) // 2), n - count)
    row = list(range(first, first + count))
    w = (WIDE - 10) // count - 10
    size = (w, round(w * film.height / film.width))
    before = max(0, first - 1)
    many = [i for i in np.unique(np.linspace(0, n - 1, min(n, 12)).round().astype(int))]
    second_columns, sw, sh = tiles(film.width, film.height, len(many))
    big = 1180 if not portrait else 620
    got = films.picked(film, big, round(big * film.height / film.width), sorted({before, *row, *many, middle}))
    small = {i: np.asarray(got[i].resize(size, Image.LANCZOS), np.float32) for i in {before, *row}}
    tall = got[middle].height
    page = Image.new("RGB", (WIDE, 66 + 2 * (size[1] + 34) + 40 + max(tall, 700)), GROUND)
    d = ImageDraw.Draw(page)
    d.text((12, 6), draw.wrap(d, f"{title}, {times[middle]:.3f} s: consecutive frames, and below each what changed since the one before (3 times enlarged)", HEAD, WIDE - 24)[0], font=HEAD, fill=TEXT)
    for k, i in enumerate(row):
        x, y = 10 + k * (w + 10), 40
        what = special.get(i)
        d.text((x, y), f"{times[i]:.3f} s  #{i + curves['first']}" + (f"  {what.upper()}" if what else ""), font=PLAIN, fill=MARKS.get(what, MARK if i == middle else TEXT))
        page.paste(got[i].resize(size, Image.LANCZOS), (x, y + 27))
        if what or i == middle:
            d.rectangle((x - 3, y + 24, x + w + 2, y + 28 + size[1]), outline=MARKS.get(what, MARK), width=3)
        y += size[1] + 34
        j = max(before, i - 1)
        change = np.abs(small[i] - small[j]).mean(axis=2)
        page.paste(Image.fromarray(draw.HEAT[np.clip(3 * change, 0, 255).astype(np.uint8)]), (x, y + 4))
        words = f"{change.mean():.1f} levels, {100 * (change > 6).mean():.0f} % changed" if i != j else "the first frame"
        d.rectangle((x, y + 4, x + d.textlength(words, font=SMALL) + 8, y + 27), fill=(0, 0, 0)), d.text((x + 4, y + 5), words, font=SMALL, fill=TEXT)
    y = 40 + 2 * (size[1] + 34) + 34
    found = watcher.arrows.get(middle)
    longest = float(np.percentile(np.abs(found[1]), 95)) if found and len(found[1]) else 0
    factor = 1 if longest <= 0 else min(20, max(1, round(0.05 / longest)))
    d.text((12, y - 28), f"where each part goes at {times[middle]:.3f} s ({'arrows are ' + str(factor) + ' x as long as the way in one frame' if factor > 1 else 'arrows: the way in one frame'}; dots rest)", font=HEAD, fill=MARK)
    page.paste(arrows(got[middle], found, factor), (10, y))
    left, end, right = big + 110, WIDE - 40, (float(times[0]), float(times[-1] + f["frame_times"]["usual_ms"] / 1000))
    speed, things = curves["whole"]["speed"], curves["things"]
    p = Panel(page, (left, y, end, y + 170), right, (0, top_of(speed[1:], *(m["speed"] for m in things))), title="speed frame by frame, w/s: the whole picture blue, the largest thing orange")
    p.heights(4)
    for m in things:
        p.line(times[m["a"]:m["b"]], m["speed"], TWO, 2)
    p.line(times[1:], speed[1:], ONE, 3)
    for i in range(1, n):
        a, b = p.x(times[i]), p.y(min(speed[i], p.up[1]))
        d.ellipse((a - 3, b - 3, a + 3, b + 3), fill=VIOLET if special.get(i) == "repeated" else ONE)
    p.times(words=False)
    columns, rows = slice_lines(watcher)
    kept, top = times[watcher.kept], y + 210
    high = (max(tall, 700) - 210 - 90) // 2
    for slices, line, words, share in ((np.array(watcher.slices_y), columns, "column", watcher.column_at), (np.array(watcher.slices_x), rows, "row", watcher.row_at)):
        k = line[0]
        q = Panel(page, (left, top, end, top + high), right, (0, 1), title=f"the {words} at {100 * share[k] / (watcher.w if words == 'column' else watcher.h):.0f} % of the {'width' if words == 'column' else 'height'}, over time")
        page.paste(slice_picture(slices, k, kept, *right, (int(end - left), high)), (left, top))
        q.times(words=words == "row", most=10)
        for t in (times[row[0]], times[row[-1]]):               # the frames above
            d.line([(q.x(t), q.box[1] - 5), (q.x(t), q.box[1])], fill=MARK, width=3)
        top += high + 40
    second = sheet({i: got[i] for i in many}, many, curves, special, f"{title}: the second around {at:.2f} s, evenly spaced", (sw, sh), second_columns)
    return page, second


# two films

def spans(curves, shift):
    """What the axis covers: the times of A, and B laid on them."""
    a, b = (c["times"] for c in curves)
    b = b - b[0] + a[0] - shift
    return a, b, (float(min(a[0], b[0])), float(max(a[-1], b[-1], a[0] + 0.01)))


def heads(d, names, wide):
    d.text((20, 8), draw.wrap(d, f"A: {names[0]}", TITLE, wide // 2 - 30)[0], font=TITLE, fill=ONE)
    d.text((wide // 2 + 10, 8), draw.wrap(d, f"B: {names[1]}", TITLE, wide // 2 - 30)[0], font=TITLE, fill=TWO)


def two_curves(curves, facts, shift, names, words):
    """motion.png of compare.py: A blue, B orange."""
    ta, tb, right = spans(curves, shift)
    page = Image.new("RGB", (2000, 1500), GROUND)
    d = ImageDraw.Draw(page)
    heads(d, names, 2000)
    lines = draw.wrap(d, words, PLAIN, 1960)[:6]
    for i, line in enumerate(lines):
        d.text((20, 52 + 26 * i), line, font=PLAIN, fill=MARK)
    y = 100 + 26 * len(lines)
    of = lambda name: [c["whole"][name] for c in curves]        # noqa: E731
    things = []
    for c, f in zip(curves, facts):
        v = np.full(len(c["times"]), np.nan)
        for m in c["things"]:
            if (m["unevenness_percent"] or 0) < CLEAR:
                v[m["a"]:m["b"]] = m["speed"]
        things.append(v)
    rows = [(210, "speed of the whole picture, w/s, frame by frame", of("speed")), (150, "speed of the largest thing that moves otherwise, w/s", things if any(np.isfinite(v).any() for v in things) else None), (120, "acceleration of the whole picture, w/s2", of("acceleration")), (120, "jerk, w/s3", of("jerk")),
            (110, "changed since the frame before, % of the picture", [100 * c["changed"] for c in curves]), (110, "brightness, 0 to 255", [c["light"] for c in curves]), (80, "time between frames, ms", [np.concatenate([[f["frame_times"]["usual_ms"]], 1000 * c["gaps"]]) for c, f in zip(curves, facts)])]
    for high, title, values in rows:
        if values is None:
            continue
        p = Panel(page, (110, y, 1970, y + high), right, (0, top_of(values[0][1:], values[1][1:], least=0.05)), title=title)
        p.heights(3)
        for t, v, colour, f in zip((ta, tb), values, (ONE, TWO), facts):
            for a, b in [(i, j) for i, j in runs(np.isfinite(v)) if j - i > 1]:
                p.line(*thin(t[a:b], v[a:b]), colour, 2)
            for i, what in marks(f).items():
                if "speed of the whole" in title and what in ("cut", "jump", "odd frame", "repeated", "torn"):
                    row = p.box[1] + (4 if colour == ONE else 16)
                    d.rectangle((p.x(t[i]) - 2, row, p.x(t[i]) + 2, row + 10), fill=colour)
        p.times(words=title.startswith("time between"), most=14)
        y += high + 44
    d.text((110, y + 2), "Small bars at the top of the first curve: cuts, jumps, odd, torn and repeated frames of A (blue) and B (orange).", font=SMALL, fill=DIM)
    return page.crop((0, 0, 2000, y + 36))


def two_strips(watchers, curves, facts, shift, names):
    """The same lines of both pictures above each other."""
    ta, tb, right = spans(curves, shift)
    page = Image.new("RGB", (WIDE, 1660), GROUND)
    d = ImageDraw.Draw(page)
    heads(d, names, WIDE)
    columns, rows = slice_lines(watchers[0])
    y = 96
    w = watchers[0]
    for kind, line, words in (("slices_y", columns[0], f"the column at {100 * w.column_at[columns[0]] / w.w:.0f} % of the width, top to bottom"), ("slices_x", rows[0], f"the row at {100 * w.row_at[rows[0]] / w.h:.0f} % of the height, its left end above")):
        for name, watcher, t, colour, f in zip("AB", watchers, (ta, tb), (ONE, TWO), facts):
            p = Panel(page, (70, y, WIDE - 20, y + 340), right, (0, 1))
            d.text((70, y - 8), f"{name}: {words}", font=HEAD, fill=colour, anchor="lb")
            page.paste(slice_picture(np.array(getattr(watcher, kind)), line, t[watcher.kept], *right, (WIDE - 90, 340)), (70, y))
            for i, what in marks(f).items():
                if what != "repeated":
                    d.line([(p.x(t[i]), y - 6), (p.x(t[i]), y)], fill=MARKS[what], width=3)
            p.times(words=name == "B", most=14)
            y += 340 + (30 if name == "A" else 70)
    return page.crop((0, 0, WIDE, y))


def two_sheets(both, curves, facts, shift, names):
    """The same moments of both, chosen by what happens in A."""
    ta, tb, _ = spans(curves, shift)
    a, b = both
    inside = np.flatnonzero((ta >= tb[0] - 0.01) & (ta <= tb[-1] + 0.01))
    chosen = choose(curves[0], marks(facts[0]), 6, int(inside[0]), int(inside[-1])) if len(inside) else [0]
    beside = [int(np.abs(tb - ta[i]).argmin()) for i in chosen]
    wide = 3 if a.width >= a.height else 5
    w = (WIDE - 10) // wide - 10
    sizes = [(w, round(w * f.height / f.width)) for f in both]
    got = [films.picked(f, *s, n) for f, s, n in zip(both, sizes, (chosen, beside))]
    each = sizes[0][1] + sizes[1][1] + 70
    page = Image.new("RGB", (WIDE, 60 + -(-len(chosen) // wide) * each), GROUND)
    d = ImageDraw.Draw(page)
    heads(d, names, WIDE)
    for k, (i, j) in enumerate(zip(chosen, beside)):
        x, y = 10 + k % wide * (w + 10), 56 + k // wide * each
        for name, n, c, f, pictures, size, colour in (("A", i, curves[0], facts[0], got[0], sizes[0], ONE), ("B", j, curves[1], facts[1], got[1], sizes[1], TWO)):
            what = marks(f).get(n)
            d.text((x, y), f"{name}  {c['times'][n]:.3f} s  #{n + c['first']}" + (f"  {what.upper()}" if what else ""), font=PLAIN, fill=colour)
            page.paste(pictures[n], (x, y + 26))
            y += size[1] + 30
    return page
