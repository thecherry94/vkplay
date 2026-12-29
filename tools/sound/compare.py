"""Two sounds side by side: how far is a rebuilt sound from its model, and in what?

    python3 tools/sound/compare.py <model> <ours> [--out DIR]

Writes out/sounds/<model> and <ours>/compare.png and compare.txt. Both are made equally loud and moved so that they begin together. The picture has both loudnesses, both spectrograms and what the second has more (orange) or less (blue).
"apart" is the number to bring down: the mean difference in dB of 30 thirds of an octave every 20 ms, only of what is loud enough to be heard. The same noise with another seed is 2 to 3 apart, the same file 0.
"""
import argparse
import pathlib
import sys

import numpy as np

import draw
import hear

THIRDS = 1000 * 2 ** (np.arange(-16, 14) / 3)


def cells(x, rate, begin, times):
    p = hear.power(x, rate, begin + times, THIRDS * 2 ** (-1 / 6), THIRDS * 2 ** (1 / 6), 0.085)
    return hear.db(p * hear.ear(THIRDS))


def compare(xs, rate, facts):
    """How far apart they are in dB, and sentences that say in what."""
    begins = [f["onsets"][0]["at"] for f in facts]
    times = np.arange(0, max(len(x) / rate - s for x, s in zip(xs, begins)), 0.02)
    times = times[:: max(1, len(times) // 6000)]
    a, b = (cells(x, rate, s, times) for x, s in zip(xs, begins))
    floor = max(a.max(), b.max()) - 45
    heard = np.maximum(a, b) > floor
    difference = np.maximum(b, floor) - np.maximum(a, floor)
    apart = float(np.abs(difference)[heard].mean())
    out = [f"{apart:.1f} dB apart"]
    A, B = facts
    if abs(A["length"] - B["length"]) > 0.05 * A["length"]:
        out.append(f"length {A['length']:.2f} s, B {B['length']:.2f} s")
    if abs(A["lufs"] - B["lufs"]) > 0.5:
        out.append(f"B is {abs(B['lufs'] - A['lufs']):.1f} dB {'louder' if B['lufs'] > A['lufs'] else 'quieter'} in its file")
    x, y = (f["onsets"][0]["rises_in_ms"] for f in facts)
    if abs(x - y) > max(3, 0.3 * max(x, y)):
        out.append(f"rises in {x:.0f} ms, B in {y:.0f} ms")
    x, y = (f["fades"]["to_20_db"] for f in facts)
    if x != y and (x is None or y is None or abs(x - y) > 0.12 * max(x, y)):
        out.append("falls 20 dB in " + ", B in ".join("no time (goes on)" if q is None else f"{q:.2f} s" for q in (x, y)))
    x, y = (f["tonal_share_heard"] for f in facts)
    if abs(x - y) > 0.12:
        out.append(f"tones are {100 * x:.0f} % of what one hears, in B {100 * y:.0f} %")
    x, y = (f["swings"] for f in facts)
    if (x or y) and (not x or not y or abs(x["hertz"] - y["hertz"]) > 0.1 * x["hertz"] or abs(x["depth"] - y["depth"]) > 0.15):
        out.append("swings " + ", B ".join(f"{q['hertz']:.3g} Hz, depth {q['depth']:.2f}" if q else "not at all" for q in (x, y)))
    if len(A["onsets"]) != len(B["onsets"]):
        out.append(f"{len(A['onsets'])} beginnings, B {len(B['onsets'])}")
    thirds = [hear.db((10 ** (np.maximum(c, floor - 15) / 10)).mean(axis=0)) for c in (a, b)]
    more = []
    for i, hz in enumerate(hear.OCTAVES):                       # only where one of them has something to say
        x, y = (hear.db((10 ** (t[3 * i:3 * i + 3] / 10)).sum()) for t in thirds)
        if max(x, y) > max(t.max() for t in thirds) - 30 and abs(x - y) > 2:
            more.append(f"{y - x:+.0f} dB around {hz:g} Hz")
    if more:
        out.append("B has " + ", ".join(more))
    return apart, out


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("model", type=pathlib.Path)
    p.add_argument("ours", type=pathlib.Path)
    p.add_argument("--out", type=pathlib.Path, default=pathlib.Path(__file__).resolve().parents[2] / "out" / "sounds")
    args = p.parse_args()
    files, sounds = (args.model, args.ours), []
    for f in files:
        try:
            sounds.append(hear.read(f, 0, 60))
        except hear.Unreadable as why:
            print(f"{f}: {why}", file=sys.stderr)
            return 1
    rate = max(s[1] for s in sounds)
    sounds = [s if s[1] == rate else hear.read(f, 0, 60, rate) for f, s in zip(files, sounds)]
    names = [f.stem for f in files] if files[0].stem != files[1].stem else [str(f)[-40:] for f in files]
    facts = [hear.measure(x, r, about, n) for (x, r, about), n in zip(sounds, names)]
    if any(f["silent"] for f in facts):
        print("one of them is nothing but silence", file=sys.stderr)
        return 1
    xs = [hear.one(x).astype(float) for x, _, _ in sounds]
    xs[1] = xs[1] * 10 ** ((hear.loudness(xs[0][:, None], rate) - hear.loudness(xs[1][:, None], rate)) / 20)
    apart, words = compare(xs, rate, facts)
    folder = args.out / f"{files[0].stem} and {files[1].stem}"
    folder.mkdir(parents=True, exist_ok=True)
    draw.two_sounds(xs, rate, names, [f["onsets"][0]["at"] for f in facts], "; ".join(words), [w for w in words if not w.startswith("B has")]).save(folder / "compare.png")
    rows = [f"A: {names[0]}: {facts[0]['words']}", f"B: {names[1]}: {facts[1]['words']}", "", *words, "", "tones of A:"]
    rows += [f"  {q['from']:.2f} to {q['to']:.2f} s: {hear.moves(q)}, {q['loudest_db']:.0f} dB" for q in facts[0]["tones"][:8]] + ["tones of B:"]
    rows += [f"  {q['from']:.2f} to {q['to']:.2f} s: {hear.moves(q)}, {q['loudest_db']:.0f} dB" for q in facts[1]["tones"][:8]]
    (folder / "compare.txt").write_text("\n".join(rows) + "\n", encoding="utf-8")
    print(f"{folder / 'compare.png'}: " + "; ".join(words))
    return 0


if __name__ == "__main__":
    sys.exit(main())
