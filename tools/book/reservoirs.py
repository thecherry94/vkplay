"""A row of pixels under many lamps, small enough to try out what reservoirs do. For the chapter on them.

    python tools/book/reservoirs.py         prints the table of the chapter, in about a minute

A floor 12.8 metres long is seen by 128 pixels. 40 small lamps hang 2.5 metres above it, some strong and
most weak, and boards at a height of one metre throw shadows. Each pixel may send one ray per frame, to one
lamp. How it chooses that lamp is the question. make_diagrams.py draws two of the answers.

The weights are those of a reservoir without corrections for what a neighbour cannot see. Here that is
right on average, because every lamp could light every pixel if no board were in the way, and whether one
is, no pixel knows before its ray.
"""
import bisect
import itertools
import math
import random

PIXELS, WIDE, LAMPS, HIGH = 128, 12.8, 40, 2.5
BOARDS, BOARD_HIGH, BOARD_WIDE = 7, 1.0, 0.5
REACH = 12              # pixels to either side in which a neighbour is looked for


class Floor:
    def __init__(self, seed=1):
        draw = random.Random(seed).random
        lamps = [(-1 + (WIDE + 2) * draw(), math.exp(1.2 * math.sqrt(-2 * math.log(1 - draw())) * math.cos(2 * math.pi * draw()))) for _ in range(LAMPS)]
        boards = [WIDE * draw() for _ in range(BOARDS)]
        total = sum(power for _, power in lamps)
        self.chance = [power / total for _, power in lamps]             # of being drawn: by power, as from our table
        self.up_to = list(itertools.accumulate(self.chance))
        self.promise, self.light = [], []                               # [pixel][lamp]: without and with the boards
        for pixel in range(PIXELS):
            x = (pixel + 0.5) * WIDE / PIXELS
            promise = [power * HIGH ** 2 / ((lamp - x) ** 2 + HIGH ** 2) ** 2 for lamp, power in lamps]
            free = [all(abs(x + (lamp - x) * BOARD_HIGH / HIGH - board) >= BOARD_WIDE / 2 for board in boards) for lamp, _ in lamps]
            self.promise.append(promise)
            self.light.append([p if f else 0.0 for p, f in zip(promise, free)])
        self.truth = [sum(row) for row in self.light]
        self.mean = sum(self.truth) / PIXELS


def merge(promise, reservoirs, draw):
    """Several reservoirs into one, for the pixel with these promises. Each is (lamp, weight, how many looks it stands for)."""
    looks = sum(r[2] for r in reservoirs)
    total, kept = 0.0, reservoirs[0][0]
    for lamp, weight, count in reservoirs:
        w = count / looks * promise[lamp] * weight
        total += w
        if draw() * total < w:
            kept = lamp
    return kept, total / promise[kept], looks


def film(floor, frames, candidates=4, cap=0, neighbours=0, asks=False, seed=3, before=60):
    """What every pixel shows in every frame. cap: the past may count for so many frames at most, 0: there is none.
    asks: a ray finds out at once whether the lamp is hidden that was kept of the candidates. If it is, it weighs nothing from then on."""
    draw = random.Random(seed).random
    last = lambda x: min(bisect.bisect(floor.up_to, x), LAMPS - 1)
    past, shown = None, []
    for frame in range(-before, frames):
        now = []
        for pixel in range(PIXELS):
            fresh = [(lamp, 1 / floor.chance[lamp], 1) for lamp in (last(draw()) for _ in range(candidates))]
            lamp, weight, _ = merge(floor.promise[pixel], fresh, draw)
            now.append((lamp, 0.0 if asks and not floor.light[pixel][lamp] else weight, 1))
        if cap and past:
            now = [merge(floor.promise[i], [now[i], (*past[i][:2], min(past[i][2], cap))], draw) for i in range(PIXELS)]
        if neighbours:
            old = now
            now = []
            for pixel in range(PIXELS):
                beside = (abs(pixel + int(draw() * (2 * REACH + 1)) - REACH) for _ in range(neighbours))
                now.append(merge(floor.promise[pixel], [old[pixel], *(old[i if i < PIXELS else 2 * PIXELS - 2 - i] for i in beside)], draw))
        past = now
        if frame >= 0:
            shown.append([floor.light[i][lamp] * weight for i, (lamp, weight, _) in enumerate(now)])
    return shown


def error(floor, shown, pixels=1, frames=1):
    """How far means over so many pixels and frames are off, in per cent of the mean light (root of the mean square)."""
    squares = []
    for first in range(0, len(shown) - frames + 1, frames):
        for left in range(0, PIXELS, pixels):
            off = sum(shown[f][i] - floor.truth[i] for f in range(first, first + frames) for i in range(left, left + pixels))
            squares.append((off / (pixels * frames) / floor.mean) ** 2)
    return 100 * math.sqrt(sum(squares) / len(squares))


WAYS = (("one lamp, drawn by its power", {"candidates": 1}),
        ("4 looked at, one kept", {}),
        ("32 looked at, one kept", {"candidates": 32}),
        ("4, and the pixel's own past", {"cap": 20}),
        ("4, and 4 neighbours", {"neighbours": 4}),
        ("4, the past and 4 neighbours", {"cap": 20, "neighbours": 4}),
        ("the same, but the past counts for 4 frames", {"cap": 4, "neighbours": 4}),
        ("4 and the past, hidden lamps dropped", {"cap": 20, "asks": True}),
        ("4, the past, 4 neighbours, hidden lamps dropped", {"cap": 20, "neighbours": 4, "asks": True}))

if __name__ == "__main__":
    print(f"{'':48} one pixel   16 pixels   one pixel   16 pixels   mean light\n{'':48} one frame   one frame   32 frames   32 frames   off by")
    for words, how in WAYS:
        rows, light = [], 0
        for seed in (1, 2, 3):
            floor = Floor(seed)
            shown = film(floor, 640, seed=seed + 10, **how)
            rows.append([error(floor, shown, *size) for size in ((1, 1), (16, 1), (1, 32), (16, 32))])
            light += 100 / 3 * (sum(map(sum, shown)) / len(shown) / PIXELS / floor.mean - 1)
        print(f"{words:48} " + "   ".join(f"{math.sqrt(sum(v * v for v in column) / 3):7.1f} %" for column in zip(*rows)) + f"   {light:+7.1f} %", flush=True)
