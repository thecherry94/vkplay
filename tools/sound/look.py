"""Turns sounds into pictures and numbers, for somebody who cannot hear them but is to understand and rebuild them (tools/make_sounds.cpp).

    python3 tools/sound/look.py <file or folder> [more] [--out DIR] [--from S] [--to S] [--gap S] [--whole]

Takes any common audio file, and of a video its sound. For each file a folder out/sounds/<name>/ (DIR/<name>/ with --out):
    picture.png     wave, loudness, spectrogram, mean spectrum; the first 150 ms of the strongest beginning; the tones and where they glide
    facts.txt       the same as numbers, to read; facts.json has all of them. Fading is given as k of exp(-k t), glides from Hz to Hz: as make_sounds.cpp writes them
    page_01.png...  only for sounds over 8 s: 6 s each, all of them or the 8 loudest
If there are several sounds in a file, with at least --gap (0.4) seconds of quiet between them, each gets its own folder 01, 02, ... (at most 40), and overview.png and facts.txt say where they are; --whole leaves them together.
--from and --to read only that part. Of longer files 10 minutes are read. Look at picture.png first. Exit code 1: at least one file could not be read, with a sentence that says why.
"""
import argparse
import json
import pathlib
import sys

import numpy as np

import draw
import hear

MOST_PIECES, PAGE = 40, 6.0


def clear(folder):
    """Takes away what an earlier look left there, and nothing else."""
    for place in (*folder.glob("[0-9][0-9]"), folder):
        for name in ("picture.png", "overview.png", "facts.txt", "facts.json", *(f"page_{i:02}.png" for i in range(1, 9))):
            (place / name).unlink(missing_ok=True)
        if place != folder and place.is_dir() and not any(place.iterdir()):
            place.rmdir()


def put(folder, x, rate, about, name, begin):
    """Picture and facts of one sound."""
    folder.mkdir(parents=True, exist_ok=True)
    f = hear.measure(x, rate, about, name, begin)
    (folder / "facts.json").write_text(json.dumps(f, indent=1, ensure_ascii=False) + "\n", encoding="utf-8")
    (folder / "facts.txt").write_text(hear.text(f), encoding="utf-8")
    draw.one_sound(x, rate, f, name).save(folder / "picture.png")
    length = len(x) / rate
    if length > 8 and not f["silent"]:
        starts = np.arange(0, length - 0.5, PAGE)
        if len(starts) > 8:
            loud = [float((x[int(s * rate):int((s + PAGE) * rate)] ** 2).sum()) for s in starts]
            starts = np.sort(starts[np.argsort(loud)[::-1][:8]])
        for i, s in enumerate(starts, 1):
            part = x[int(s * rate):int((s + PAGE) * rate)]
            title = f"{name}, page {i}: {s:.0f} to {min(length, s + PAGE):.1f} s (times count from {s:.0f} s)"
            draw.one_sound(part, rate, hear.measure(part, rate, about, title, begin + s), title).save(folder / f"page_{i:02}.png")
    return f


def look(path, out, args):
    x, rate, about = hear.read(path, args.begin, args.end)
    name = "".join(c if c.isprintable() and c not in '/\\:*?"<>|' else "_" for c in out.name)
    folder = out.with_name(name)
    clear(folder)
    pieces = [] if args.whole else hear.split(x, rate, args.gap)
    if len(pieces) < 2:
        f = put(folder, x, rate, about, name, args.begin)
        print(f"{folder / 'picture.png'}: {f['words']}")
        return
    kept = pieces[:MOST_PIECES]
    folder.mkdir(parents=True, exist_ok=True)
    lines, all_facts = [], []
    for i, (a, b) in enumerate(kept, 1):
        f = put(folder / f"{i:02}", x[int(a * rate):int(b * rate)], rate, about, f"{name}, sound {i:02}", args.begin + a)
        lines.append(f"{i:02}  {args.begin + a:8.2f} to {args.begin + b:8.2f} s  {f['lufs']:6.1f} LUFS  {f['words']}")
        all_facts.append({"number": i, "from": round(args.begin + a, 3), "to": round(args.begin + b, 3), "words": f["words"]})
    head = f"{name}: {len(pieces)} sounds in {len(x) / rate:.1f} s" + (f", the first {MOST_PIECES} of them looked at (the others: --from)" if len(pieces) > len(kept) else "") + (f"; {about['note']}" if about.get("note") else "")
    draw.overview(x, rate, kept, name, head).save(folder / "overview.png")
    (folder / "facts.txt").write_text(head + "\nEach has a folder of its own with picture.png and facts.txt.\n\n" + "\n".join(lines) + "\n", encoding="utf-8")
    (folder / "facts.json").write_text(json.dumps({"name": name, **about, "length": round(len(x) / rate, 3), "sounds": all_facts}, indent=1, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"{folder / 'overview.png'}: {head}\n  " + "\n  ".join(lines))


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("what", nargs="+", type=pathlib.Path)
    p.add_argument("--out", type=pathlib.Path, default=pathlib.Path(__file__).resolve().parents[2] / "out" / "sounds")
    p.add_argument("--from", dest="begin", type=float, default=0.0)
    p.add_argument("--to", dest="end", type=float)
    p.add_argument("--gap", type=float, default=0.4)
    p.add_argument("--whole", action="store_true")
    args = p.parse_args()
    files = []
    for w in args.what:
        files += sorted(f for f in w.iterdir() if f.is_file() and f.suffix.lower() in hear.KINDS) if w.is_dir() else [w]
    if not files:
        print("no sounds there")
        return 1
    stems = [f.stem for f in files]
    failed = 0
    for f in files:
        name = f.stem if stems.count(f.stem) == 1 else f.name    # boom.wav and boom.mp3 must not end in the same folder
        if args.begin or args.end is not None:
            name += f" from {args.begin:g}" + (f" to {args.end:g}" if args.end is not None else "")
        try:
            look(f, args.out / name, args)
        except hear.Unreadable as why:
            print(f"{f}: {why}", file=sys.stderr)
            failed += 1
        except Exception as why:                                # one odd file must not keep the others from being looked at
            print(f"{f}: a mistake in this tool, not in the file: {type(why).__name__}, {why}", file=sys.stderr)
            failed += 1
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
