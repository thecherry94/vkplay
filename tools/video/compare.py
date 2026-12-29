"""Two films side by side, for example before and after a change: what differs in how they move?

    python3 tools/video/compare.py <a> <b> [--out DIR] [--from S] [--to S] [--shift S] [--fps N]

Writes out/videos/<a> and <b>/: sheet.png (the same moments above each other), strips.png (the same line of both pictures over time), motion.png (both curves on one axis), compare.txt (what differs, in words and numbers).
They are laid on each other where their changes fit best, up to 2 s apart, if that fits clearly better than their beginnings; --shift S says it instead: b runs S seconds later than a. Times are those of a. At most the first 60 s, more with --from and --to (which count in both).
"""
import argparse
import pathlib
import sys

import numpy as np

import film as films
import measure
import paint
import tell


def fitting(curves):
    """By how many seconds the second is later, and how well both fit then and without a shift (1: the same)."""
    step = 1 / 60
    rows = []
    for c in curves:
        t = c["times"] - c["times"][0]
        at = np.arange(0, t[-1] + 1e-6, step)
        rows.append(np.stack([np.interp(at, t, np.log1p(np.minimum(c["step"], 30))), np.interp(at, t, np.log1p(20 * c["whole"]["speed"])), np.interp(at, t, c["light"] / 20)], axis=1))

    def fit(shift):                                             # over what both have
        a, b = (rows[0], rows[1][shift:]) if shift >= 0 else (rows[0][-shift:], rows[1])
        n = min(len(a), len(b))
        if n < max(30, 0.5 * min(map(len, rows))):
            return -1.0
        a, b = a[:n] - a[:n].mean(axis=0), b[:n] - b[:n].mean(axis=0)
        size = np.sqrt((a * a).sum() * (b * b).sum())
        return float((a * b).sum() / size) if size > 1e-6 else 0.0
    fits = {s: fit(s) for s in range(-120, 121)}
    best = max(fits, key=lambda s: fits[s] - 0.0002 * abs(s))
    return best * step, fits[best], fits[0]


def differences(a, b):
    """What is not the same, in words; a's value first."""
    out = []

    def differ(words, x, y, share, least, unit=""):
        x, y = (0 if v is None else v for v in (x, y))
        if abs(x - y) > max(least, share * max(abs(x), abs(y))):
            out.append(f"{words}: {x:g}{unit}, in B {y:g}{unit}")
    if (a["width"], a["height"]) != (b["width"], b["height"]):
        out.append(f"size: {a['width']} x {a['height']}, in B {b['width']} x {b['height']}")
    differ("length", a["seconds"], b["seconds"], 0.02, 0.1, " s"), differ("frames a second", a["rate"], b["rate"], 0.02, 0.5), differ("new pictures a second", a["new_pictures_per_second"], b["new_pictures_per_second"], 0.03, 1)
    for words, get in (("repeated frames", lambda f: f["repeated"]["count"]), ("late frames", lambda f: f["frame_times"]["late_count"]), ("torn frames", lambda f: len(f["torn"])), ("odd single frames", lambda f: len(f["odd_frames"])), ("cuts", lambda f: len(f["cuts"])),
                       ("jumps", lambda f: len(f["leaps"]) + len(f["whole_picture"]["jumps"])), ("places that flicker evenly", lambda f: len(f["flicker"])), ("places that blink", lambda f: len(f["blinks"])), ("flashes", lambda f: len(f["flashes"]))):
        differ(words, get(a), get(b), 0, 0)
    p, q = a["whole_picture"], b["whole_picture"]
    differ("peak speed of the whole picture", p["peak_speed"], q["peak_speed"], 0.08, 0.02, " w/s"), differ("unevenness from frame to frame", p["unevenness_percent"], q["unevenness_percent"], 0.25, 2, " %")
    differ("way to the right", p["way_right"], q["way_right"], 0.05, 0.02, " widths"), differ("way down", p["way_down"], q["way_down"], 0.05, 0.02, " widths"), differ("grows by", p["zoom"], q["zoom"], 0.03, 0.02), differ("turns by", p["turn_degrees"], q["turn_degrees"], 0.05, 2, " degrees")
    both = [(p["events"], q["events"], "movement")]
    clear = [[t for t in f["things"] if (t["unevenness_percent"] or 0) < measure.CLEAR] for f in (a, b)]
    if all(clear):
        x, y = (max(c, key=lambda t: t["to"] - t["from"]) for c in clear)
        differ("peak speed of the thing in it", x["peak_speed"], y["peak_speed"], 0.08, 0.02, " w/s")
        both.append((x["events"], y["events"], "movement of the thing"))
    for x, y, name in both:
        if x and y:
            x, y = (max(e, key=lambda e: e["speed"] * (e["to"] - e["from"])) for e in (x, y))
            for words, key in (("rises to its full speed in", "rises_in_ms"), ("falls to rest in", "falls_in_ms")):
                if x[key] is not None and y[key] is not None:
                    differ(f"the longest {name} {words}", x[key], y[key], 0.25, 25, " ms")
            differ(f"the longest {name}: jerk against speed", x["jerk_against_speed"], y["jerk_against_speed"], 0.35, 20, " per s2")
    if a["sound"] and b["sound"]:
        x, y = (np.median([o["sound_later_by_ms"] for o in f["sound"]["pairs"]]) if f["sound"]["pairs"] else None for f in (a, b))
        if x is not None and y is not None:
            differ("sounds come after their pictures by (middle value)", float(x), float(y), 0, 12, " ms")
    elif a["sound"] or b["sound"]:
        out.append(f"only {'A' if a['sound'] else 'B'} has sound")
    return out


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("a", type=pathlib.Path)
    p.add_argument("b", type=pathlib.Path)
    p.add_argument("--out", type=pathlib.Path, default=pathlib.Path(__file__).resolve().parents[2] / "out" / "videos")
    p.add_argument("--from", dest="begin", type=float, default=0.0)
    p.add_argument("--to", dest="end", type=float)
    p.add_argument("--shift", type=float)
    p.add_argument("--fps", type=float)
    args = p.parse_args()
    both, seen = [], []
    for path in (args.a, args.b):
        try:
            film = films.Film(path, args.begin, args.end, args.fps)
            if args.end is None and film.whole and film.whole - args.begin > 60:
                film = films.Film(path, args.begin, args.begin + 60, args.fps)
            both.append(film), seen.append(measure.watch(film))
        except films.Unreadable as why:
            print(f"{path}: {why}", file=sys.stderr)
            return 1
    facts, curves = [s[1] for s in seen], [s[2] for s in seen]
    if min(f["frames"] for f in facts) < 3:
        print("one of them has too few frames to compare", file=sys.stderr)
        return 1
    shift, fit, unmoved = fitting(curves)
    if args.shift is not None:
        shift, words = args.shift, f"B is laid {args.shift:+.2f} s later, as asked"
    elif shift and fit > 0.6 and fit > unmoved + 0.08:
        words = f"B is {abs(shift):.2f} s {'later' if shift > 0 else 'earlier'} than A (they fit to {100 * fit:.0f} % then, {100 * max(0, unmoved):.0f} % without)"
    else:
        shift, words = 0.0, f"both are compared from their beginnings ({100 * max(0, unmoved):.0f} % alike in when something changes)"
    names = [films.folder_for(q, args.begin, args.end) for q in (args.a, args.b)]
    folder = args.out / f"{names[0]} and {names[1]}"
    films.bare(folder, ["sheet.png", "strips.png", "motion.png", "compare.txt"])
    differ = differences(*facts)
    summary = words + ". " + ("What differs: " + "; ".join(differ) if differ else "No number differs by more than chance") + "."
    paint.two_curves(curves, facts, shift, names, summary).save(folder / "motion.png")
    paint.two_strips([s[0] for s in seen], curves, facts, shift, names).save(folder / "strips.png")
    paint.two_sheets(both, curves, facts, shift, names).save(folder / "sheet.png")
    rows = [f"A: {args.a}", f"B: {args.b}", words, "", *(differ or ["No number differs by more than chance."])]
    for name, f in zip("AB", facts):
        rows += ["", f"{name}: {tell.in_words(f)}"] + [f"  {'-' if t is None else f'{t:.2f}':>7} s  {w}" for _, w, t in tell.what_stands_out(f)]
    (folder / "compare.txt").write_text("\n".join(rows) + "\n", encoding="utf-8")
    print(f"{folder / 'compare.txt'}: {summary}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
