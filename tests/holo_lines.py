"""Do the displays get ships made of light?   python3 tests/holo_lines.py <first.png> <second.png> <none.png>     and     ... asked|rests <benchmark.json>
The pictures are of `--set holo=3`, where his own ship and the target stand still, large in the middle; of `holo=1`, where they have turned a little; and of `holo=2`, which asks for a ship whose mesh is not there. Each ship has to
have lines and faint faces and a closed line around it; it has to look different once it has turned; and of the ship that is not there nothing may be seen. asked, rests: whether the pass `holograms` is among the times of the card."""
import json
import sys

import numpy as np
from PIL import Image

wrong = []


def expect(ok, what):
    if not ok: wrong.append(what)


if sys.argv[1] in ("asked", "rests"):
    passes = json.load(open(sys.argv[2]))["passes"]
    there = "holograms" in (passes if isinstance(passes, dict) else [p["name"] for p in passes])
    expect(there == (sys.argv[1] == "asked"), f"holograms were {'drawn' if there else 'not drawn'}")
else:
    pictures = [np.asarray(Image.open(f).convert("L")).astype(float) / 255 for f in sys.argv[1:4]]
    h, w = pictures[0].shape
    side, apart = 0.3556 * h, 0.02 * h                      # as holo_show in holo_shown.cpp lays them out
    for which, name in enumerate(("his own", "the target")):
        x, y = round(w / 2 - side - apart / 2 + which * (side + apart)), round(h / 2 - side / 2)
        n = int(side)
        still, turned, nothing = (p[y:y + n, x:x + n] for p in pictures)
        for a in (still, turned):
            lines, faces = (a > 0.5).mean(), ((a > 0.05) & (a < 0.4)).mean()
            expect(0.03 < lines < 0.25, f"{name}: {100 * lines:.1f} % of it are lines")
            expect(0.04 < faces < 0.5, f"{name}: {100 * faces:.1f} % of it are faces")
            expect(max(a[0].max(), a[-1].max(), a[:, 0].max(), a[:, -1].max()) < 0.05, f"{name} is cut off")
            # What is dark and hangs together with a corner is outside. Wherever that ends there has to be a line.
            outside, dark = np.zeros(a.shape, bool), a < 0.04
            outside[0, 0] = True
            while True:
                grown = outside.copy()
                grown[1:] |= outside[:-1]
                grown[:-1] |= outside[1:]
                grown[:, 1:] |= outside[:, :-1]
                grown[:, :-1] |= outside[:, 1:]
                grown &= dark
                if (grown == outside).all(): break
                outside = grown
            edge, bright = np.zeros(a.shape, bool), a.copy()
            for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)): edge |= np.roll(outside, (dy, dx), (0, 1)) & ~outside
            for _ in range(2):                              # its sides are soft: the line itself is up to two pixels farther in
                bright = np.max([np.roll(bright, (dy, dx), (0, 1)) for dy in (-1, 0, 1) for dx in (-1, 0, 1)], axis=0)
            closed = (bright[edge] > 0.4).mean() if edge.any() else 0
            expect(edge.sum() > 150 and closed > 0.97, f"{name}: the line around it is there along {100 * closed:.0f} % of {edge.sum()} pixels")
            print(f"{name}: lines {100 * lines:.1f} %, faces {100 * faces:.1f} %, outline {100 * closed:.1f} %")
        expect(np.abs(still - turned).mean() > 0.01, f"{name} does not turn: {np.abs(still - turned).mean():.4f}")
        expect(nothing.max() < 0.02, f"{name}: a ship without a mesh is seen all the same")
for line in wrong: print("FAIL", line)
sys.exit(1 if wrong else 0)
