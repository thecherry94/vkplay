"""Harbour A: terraces. Five rings, each 16 m higher and 84 m deeper; every step is a wall of homes that looks at the mouth, with the number of its pad on it."""
import sys
sys.path[:0] = ["tools/draw", "tools/space", "out/draw/harbour"]
from town import *
RINGS, DEEP, STEP = (140, 124, 108, 92, 76), 84, 16
rng = random.Random(5)
near_pad = SHOT in ("pad", "back")

# ---- the drum: treads, and a dark drum behind everything
s = Part()
for k, r in enumerate(RINGS):
    z1, z0 = 556 - DEEP * k, 556 - DEEP * (k + 1)
    s.hoop([(r, z1), (r, z0 - 2)], "street")
    s.hoop([(r - .12, z0 + 8.5), (r - .12, z0 + 8.9)], "white paint"), s.hoop([(r - .25, z0 + 11.5), (r - .25, z0 + 12)], "slab")
    if k:                                                                                            # the edge of a terrace: a parapet, plants over it, light below
        s.hoop([(r - .1, z1 - .1), (r - 1.0, z1 - .1), (r - 1.0, z1 - .7), (r, z1 - .7)], "house")
        s.hoop([(r + 2.5, z1 - .6), (r - .3, z1 + .35), (r - .1, z1 - .5)], "house")
        s.hoop([(r + 1.6, z1 + .02), (r + 1.25, z1 + .1)], "strip")
place(s)

# ---- the walls of homes: a tenth of a ring each
def riser(r, seed, L, decks=4):
    b, g = Part(bent=r), random.Random(seed)
    facade(b, L, decks, g, "house", "homes", shops=True, balconies=.42, cell=3.6)
    b.box((0, 14.2, -.6), (L / 2, 1.2, .8), "house"), b.box((0, 12.94, .12), (L / 2, .07, .10), "lamp")
    for k in range(int(L / 11)):                                                                     # taller piers that carry the cornice, and what washes the wall
        x = -L / 2 + 11 * (k + .5)
        b.box((x, 7.6, .35), (.45, 7.6, .55), "house 2")
        b.boxes([(x, 4.4, 1.0)], (.14, .25, .14), "lamp"), b.lamp((x, 4.9, 1.3), WARM, 4200, (0, 1, .10), 130, .2, .5) if k % 2 == 0 else None
    return b


def edge_green(r, L, seed):
    b, g = Part(bent=r), random.Random(seed)
    x = -L / 2
    while x < L / 2 - 4:
        w = g.uniform(3, 9)
        if g.random() < .72:
            green(b, x + w / 2, -.9 if g.random() < .6 else .1, .4, w / 2, .55, 1.9, g, int(w * (14 if LITE else 34)), "leaf" if g.random() < .7 else "leaf 2")
        x += w + g.uniform(0, 3)
    return b


def stairs(h=STEP, w=5.5):
    """Public stairs up a step, trees on both sides, a lamp on every landing."""
    b = Part()
    n = int(h / .5)
    for k in range(n):
        b.boxes([(0, k * .5 + .25 - h * 0, 21 - k * .62)], (w, .25 + 0 * k, .34), "slab")
    b.prism([(21.4, -1), (21.4, .2), (21 - n * .62, h - .1), (21 - n * .62, -1)], -w, w, "house 2", "x")
    for e in (-1, 1):
        b.prism([(22, -1), (22, 1.2), (21 - n * .62, h + 1.1), (21 - n * .62, -1)], e * (w + .35) - .3, e * (w + .35) + .3, "house", "x")
        for k in range(5):
            y, z = (k + .5) / 5 * h, 21 - (k + .5) / 5 * n * .62
            b.boxes([(e * (w + .35), y + 1.9, z)], (.10, .8, .10), "iron"), b.boxes([(e * (w + .35), y + 2.9, z)], (.2, .25, .2), "lamp")
            b.put(SLIM[k % 2], e * (w + 2.6), y * .0, z, size=.8 + .18 * k)
    for k in (1, 3):
        b.lamp((0, (k + .5) / 5 * h + 3, 21 - (k + .5) / 5 * n * .62), WARM, 1500, None, 0, 1, .8)
    g = random.Random(3)
    for _ in range(14):
        k = g.randrange(n)
        person(b, g.uniform(-w + .6, w - .6), k * .5 + .5, 21 - k * .62, g)
    return b


HOUSES = [house(12, 19, 3, 11, "house", "few"), house(12, 23, 4, 12, "house 3", "few", step=2), house(11, 16, 2, 13, "house 2", "few"), house(12, 20, 3, 14, "house 3", "offices", roof="machines"), house(13, 24, 4, 15, "house", "few", step=2), house(11, 18, 3, 16, "blue", "offices", roof="machines")]
STAIR = stairs()
STACKS = [crates(2, 2, 2, 21), crates(3, 3, 1, 22), crates(1, 2, 3, 23), crates(2, 3, 2, 24)]
PARKS = [park(24, 30, 31, trees=14), park(18, 24, 32, trees=10), park(13, 26, 33, False, 9)]


def quarter(r, seed):
    """What lies between two pads of a ring, 84 m deep."""
    g = random.Random(seed)
    w = 72 * math.pi / 180 * r - 62
    b = Part(bent=r)
    n = max(int(w / 26), 1)
    b.put(STAIR, 0, 0, -41)
    for k in range(-4, 5):                                                                           # the promenade below the wall
        x = k * 11.5 + 5
        if abs(x) < w / 2 + 20 and abs(x) > 9:
            b.put(LAMP, x, 0, -30, turn=180), b.put(g.choice(TREES), x + 5, 0, -33, turn=g.uniform(0, 360), size=.8)
    for row, z in ((0, -19), (1, 7)):
        for k in range(n):
            x = (k - (n - 1) / 2) * (w / n)
            if row == 1 and (k == n // 2 or n == 1):
                b.put(PARKS[0 if w / n > 27 else 1], x, 0, 8)
            else:
                b.put(g.choice(HOUSES), x, .2, z + g.uniform(-1, 1), turn=90 if g.random() < .8 else 0)
    for e in (-1, 1):
        b.put(g.choice(STACKS), e * (w / 2 - 1), 0, 27, turn=g.choice((0, 90)))
        b.put(LAMP, e * w * .25, 0, 24, turn=180)
    b.put(g.choice(TRUCKS), g.uniform(-.3, .3) * w, .05, 24, turn=g.choice((90, -90))), b.put(g.choice(CARTS), g.uniform(-.3, .3) * w, .05, -35, turn=90)
    x = -w / 2                                                                                       # the lookout over the edge
    while x < w / 2:
        b.put(g.choice(TREES), x, 0, 36 + g.uniform(-1.5, 1.5), turn=g.uniform(0, 360), size=g.uniform(.6, .95))
        x += g.uniform(5, 10)
    for _ in range(26):
        person(b, g.uniform(-.5, .5) * w, .05, g.choice((-36, -32, 24, 38)) + g.uniform(-2.5, 2.5), g)
    return b


DOWN = Part()                                                                                        # the light below each cornice: what makes the rings
DOWN.boxes([(0, 0, 0)], (.9, .12, .22), "lamp")
DOWN.lamp((0, -.3, .3), WARM, 5200, (0, -1, .42), 125, .5, .55)
BOARD = {}
number = 0
for k, r in enumerate(RINGS):
    mid = 556 - DEEP * (k + .5)
    L = 2 * math.pi * r / 10
    walls = [riser(r, 40 + 7 * k + q, L) for q in range(2)] if k < 4 else []
    greens = [edge_green(r, L, 90 + 5 * k + q) for q in range(2)] if k else []
    quarters = [quarter(r, 60 + 9 * k + q) for q in range(2)]
    for q in range(10):
        if walls:
            place(walls[(q * 3 + k) % 2], frame(36 * q + 18, 556 - DEEP * (k + 1), r))
        if greens:
            place(greens[(q + k) % 2], frame(36 * q + 7, 556 - DEEP * k, r))
    if k < 4:
        for q in range(40):
            place(DOWN, frame(9 * q + 4.5, 556 - DEEP * (k + 1) + 1.3, r - 14.6))
    for q in range(5):
        number += 1
        a = 270 + 72 * q + 36 * (k % 2)
        base = frame(a, mid + 5.5, r - 5)
        place(pad(number, 5, fence=False, cabin=1 if q % 2 else -1, busy=1.1 if near_pad and number == 11 else busy(number)), base)
        parked(number, base, rng) if not (near_pad and number == 11) else None
        place(quarters[q % 2], frame(a + 36, mid, r))
        # its number on the wall behind it, on a field of deep blue
        f = Part()
        f.box((0, 8.6, 0), (9.5, 7.2, .8), "blue"), f.put(board(number, w=12, h=8), 0, 9.4, .9)
        for e in (-1, 1):
            f.boxes([(e * 9.2, 8.6, .9)], (.14, 7.0, .1), "strip")
        place(f, frame(a, 556 - DEEP * (k + 1) + .6, r))

# ---- the wall at the end: two more rings of rooms, the port's own, and in the middle a round window with a garden behind it
for r, z, n, lo in ((76, 136, 10, 0), (60, 129, 8, 1), (45, 122, 8, 2)):
    L = 2 * math.pi * r / n
    w = [riser(r, 130 + r + q, L * .999, 4 if r != 45 else 3) for q in range(2)]
    for q in range(n):
        place(w[q % 2], frame(360 / n * (q + .5), z, r))
    c = Part()
    c.hoop([(r - 16 if r > 45 else 30, z), (r - 16 if r > 45 else 30, z - 9)], "street"), c.hoop([(r - 14.8 if r > 45 else 32, z + .3), (r - 15.2 if r > 45 else 31.5, z + .3)], "strip")
    place(c)
hub(121, 29)

mouth() if near_pad and SHOT == "pad" else None
g = Part()
for x in (-50, 50):
    g.lamp((x, 0, 553), BLUE, 90000, (0, 0, -1), 165, 20, .05)
place(g) if not near_pad else None

if near_pad:                                                                                          # pad 11, on the third ring, looking out over the lower ones
    base = frame(270, 556 - DEEP * 2.5 + 5.5, RINGS[2] - 5)
    crew(base)
    z = 556 - DEEP * 2.5
    if SHOT == "back":                                                                                # what lies behind it: the walls that one does not see from there
        draw("out/draw/harbour/a_back", "Harbour A: terraces", "The same pad as one sees it while landing: its number on the wall of homes, above it the next terraces.", (-17, -103 + 15, z + 5.5 + 62), (3, -103 + 23, z - 40), fov=62, bright=.19, haze=.0018)
        sys.exit()
    draw("out/draw/harbour/a_pad", "Harbour A: terraces", "Pad 11 on the third terrace. One looks out over the lower ones, and leaves straight ahead.", (11, -103 + 14, z + 5.5 - 34), (-24, -103 + 20, z + 103), fov=66, bright=.19, haze=.0018)
else:
    freighter(-30, 16, 300)
    draw("out/draw/harbour/a", "Harbour A: terraces", "Five rings climb from the mouth to the far end. Each step is a street of homes, and carries the numbers of its pads.", (12, -30, 548), (0, -10, 100), fov=64, bright=.19, haze=.0021)
