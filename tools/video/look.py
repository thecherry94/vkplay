"""Turns a film into stills and numbers from which somebody who cannot see it move can judge its motion: is it smooth, does it jump, flicker, stutter, tear, start too abruptly, does a sound fit its flash?

    python3 tools/video/look.py <video, or folder of frames> [--out DIR] [--from S] [--to S] [--fps N]
    python3 tools/video/look.py <the same> --at S [--at S ...]

The first writes out/videos/<name>/ (DIR/<name>/ with --out):
    facts.txt       what stands out and at which second, in words; then all numbers. facts.json has the same for programs. Read this first
    motion.png      over time: speed, shift, zoom, turn, acceleration, jerk, changes, brightness, time between frames, loudness and spectrogram
    strips.png      single lines of the picture over time: smooth motion is a clean slope, stutter stairs, flicker stripes, a cut an edge
    sheet.png ...   frames side by side, many where much happens (sheet_2.png ... for longer films, overview.png: all of it on one page)
The second writes only a close look at the second around S into the same folder: at_S.png (consecutive frames, what changes in each, arrows, curve, slices) and at_S_second.png (12 frames of that second).
A folder is one film: the longest row of numbered pictures in it, 60 a second unless --fps says otherwise. Of long films the first 5 minutes are looked at, more with --from and --to; 15 to 25 ms for each frame. Times always count from the beginning of the file.
Speeds are in widths of the picture a second (w/s), of the whole picture and of the largest thing that moves otherwise. Exit code 1: it could not be read, with a sentence that says why.
"""
import argparse
import json
import math
import pathlib
import sys

import film as films
import measure
import paint
import tell

SHEET, MOST_SHEETS = 9, 6
MINE = ["sheet.png", "sheet_[0-9].png", "overview.png", "strips.png", "motion.png", "facts.txt", "facts.json"]


def look(path, out, begin=0.0, end=None, fps=None):
    film = films.Film(path, begin, end, fps)
    watcher, f, curves, sound = measure.watch(film)
    name = films.folder_for(path, begin, end)
    folder = out / name
    films.bare(folder, MINE + ["at_*.png"])
    f = {"name": name, "words": tell.in_words(f), **f}
    (folder / "facts.json").write_text(json.dumps(f, indent=1, ensure_ascii=False) + "\n", encoding="utf-8")
    (folder / "facts.txt").write_text(tell.text(f, name), encoding="utf-8")
    paint.curves_page(curves, f, sound, name, f["words"], begin).save(folder / "motion.png", compress_level=3)

    n, special = f["frames"], paint.marks(f)
    pages = min(MOST_SHEETS, max(1, math.ceil(f["seconds"] / 3)), math.ceil(n / SHEET))
    chosen = paint.choose(curves, special, pages * SHEET)
    all_of = paint.choose(curves, special, 30) if pages > 1 else []
    columns, w, h = paint.tiles(film.width, film.height, min(len(chosen), SHEET))
    got = films.picked(film, w, h, {*chosen, *all_of, n // 2})
    words = "Frames are not evenly spaced: many where much changes, few where it is calm. #: number of the frame, from the beginning of the file; +: time since the one before."
    for i in range(0, len(chosen), SHEET):
        part = chosen[i:i + SHEET]
        k = i // SHEET + 1
        title = f"{name}, sheet {k} of {math.ceil(len(chosen) / SHEET)}: {curves['times'][part[0]]:.2f} to {curves['times'][part[-1]]:.2f} s"
        paint.sheet(got, part, curves, special, title, (w, h), columns, words).save(folder / ("sheet.png" if k == 1 else f"sheet_{k}.png"), compress_level=3)
    if all_of:
        c, a, b = paint.tiles(film.width, film.height, len(all_of))
        paint.sheet(got, all_of, curves, special, f"{name}: all of it", (a, b), c, words).save(folder / "overview.png", compress_level=3)
    paint.slices_page(watcher, curves, f, got[n // 2], name).save(folder / "strips.png", compress_level=3)
    print(f"{folder / 'facts.txt'}: {f['words']}")


def closer(path, out, at, begin, end, fps):
    """Only the second around one moment."""
    whole = films.Film(path, 0.0, None, fps)
    if not 0 <= at <= (whole.whole or math.inf):
        raise films.Unreadable(f"--at {at:g}: it is only {whole.whole:.2f} s long")
    a, b = max(0.0, at - 0.5), at + 0.5
    if whole.whole:
        a = max(0.0, min(a, whole.whole - 0.5))
    film = films.Film(path, a, b, fps)
    middle = round((at - a) * film.rate)
    watcher, f, curves, _ = measure.watch(film, arrows=range(max(0, middle - 40), middle + 40))
    folder = out / films.folder_for(path, begin, end)
    folder.mkdir(parents=True, exist_ok=True)
    first, second = paint.close_look(film, watcher, curves, f, at, path.name)
    first.save(folder / f"at_{at:.2f}.png", compress_level=3), second.save(folder / f"at_{at:.2f}_second.png", compress_level=3)
    print(f"{folder / f'at_{at:.2f}.png'}: {tell.in_words(f).split(' Look closer')[0]}")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("what", type=pathlib.Path)
    p.add_argument("--out", type=pathlib.Path, default=pathlib.Path(__file__).resolve().parents[2] / "out" / "videos")
    p.add_argument("--from", dest="begin", type=float, default=0.0)
    p.add_argument("--to", dest="end", type=float)
    p.add_argument("--at", type=float, action="append")
    p.add_argument("--fps", type=float)
    args = p.parse_args()
    try:
        if args.at:
            for at in args.at:
                closer(args.what, args.out, at, args.begin, args.end, args.fps)
        else:
            look(args.what, args.out, args.begin, args.end, args.fps)
    except films.Unreadable as why:
        print(f"{args.what}: {why}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
