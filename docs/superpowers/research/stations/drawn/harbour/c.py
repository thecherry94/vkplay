"""Harbour C: two halves. Below the docks, loud and dark; above them, upside down for whoever lands, a quiet garden town on a lake. Between the halves runs a promenade; a long lantern near the axis shines only upwards."""
import sys
sys.path[:0] = ["tools/draw", "tools/space", "out/draw/harbour"]
from town import *
R, G = 140, 132                                                                                       # the docks' floor; the gardens lie 8 m higher
Z0, Z1 = 64, 556
rng = random.Random(7)
near_pad = SHOT in ("pad", "back")
DAY = (1, .80, .56)

s = Part()
s.hoop([(R, Z1), (R, Z0)], "deck", 184, 356)
s.hoop([(R + 1, Z1), (R + 1, Z0)], "grass", -4, 184)
place(s)

# ---- where the halves meet: a wall with three decks of inns, shops and offices, and a promenade on it
def bank(seed, L=41):
    b, g = Part(), random.Random(seed)
    with b.at(-13, 0, 0, turn=-90):
        facade(b, L, 4, g, "house" if seed % 2 else "house 3", "homes" if seed % 2 else "offices", shops=True, balconies=.45, cell=L / 11, first=seed * 5)
    b.box((-4, 13.4, 0), (9.6, .5, L / 2), "street"), b.box((-13.2, 13.5, 0), (.5, .7, L / 2), "house")
    b.boxes([(-13.75, 13.1, 0)], (.05, .10, L / 2 - .3), "strip")
    b.prism([(5, 13.9), (16, 7), (16, 2), (5, 2)], -L / 2, L / 2, "house 2", "z")
    for k in range(4):
        z = (k - 1.5) * L / 4
        b.put(g.choice(TREES), -9, 13.8, z + g.uniform(-1, 1), turn=g.uniform(0, 360), size=g.uniform(.6, .85))
        b.put(LAMP_SMALL, -11.4, 13.8, z + 5, turn=90)
        b.boxes([(-10.5, 14.3, z + 2.5)], (.3, .05, .9), "timber")
        b.lamp((-15, 4.6, z), WARM, 1100, (-.6, -1, 0), 150, .5, .6)
    if seed % 2 == 0:                                                                                 # a house on it where one eats and looks down at the ships
        b.box((1, 15.8, 0), (3.2, 1.7, 9), "timber"), b.boxes([(-.5, 17.7, 0)], (5.4, .15, 10), "slab")
        with b.at(-2.25, 14.0, 0, turn=-90):
            b.panes(-8.6, 8.6, 0, 3.3, 1, "shops", 1.6)
        for z in (-6, -2, 2, 6):
            b.tube((-6, 13.9, z), (-6, 16.3, z), .04, "iron", None, 6), b.tube((-6, 16.1, z), (-6, 16.7, z), 1.5, "crate white", .1, 10), b.boxes([(-6, 14.7, z)], (.5, .04, .5), "timber")
    for _ in range(22):
        person(b, -12.3 + abs(g.gauss(0, 3)), 13.9, g.uniform(-.5, .5) * L, g)
    for _ in range(10):
        person(b, -17 + g.uniform(-2, 2), .1, g.uniform(-.5, .5) * L, g)
    return b


# ---- the gardens, 41 m of them: a lake in the middle, lanes along it, houses behind hedges
COTTAGES = [house(9, 17, 2, 31, "house 3", shops=False), house(9, 14, 2, 32, "timber", shops=False), house(10, 20, 3, 33, "house", shops=False), house(10, 18, 3, 34, "house 3", shops=False, step=0), house(8, 12, 1, 35, "timber", shops=False)]


LAKE = 62


def garden(seed, L=41):
    b, g = Part(bent=G), random.Random(seed)
    wide = math.radians(168) * G / 2
    b.box((0, -.6, 0), (wide, .6, L / 2), "grass")
    for x in (-150, -104, -58, -12, 24, 106, 152):                                                          # lanes
        b.box((x, .03, 0), (2.4, .06, L / 2), "gravel")
        for zz in (-10, 10):
            b.put(LAMP_SMALL, x + 3, 0, zz, turn=-90)
            b.put(g.choice(TREES), x - 4, 0, zz + 4, turn=g.uniform(0, 360), size=g.uniform(.8, 1.1)), b.put(g.choice(TREES), x + 4.5, 0, zz - 5, turn=g.uniform(0, 360), size=g.uniform(.8, 1.1))
        for _ in range(2):
            person(b, x + g.uniform(-2, 2), .1, g.uniform(-.5, .5) * L, g)
    for x in (-172, -127, -81, -35, 6, 129, 172):
        for zz in (-10.5, 10.5):
            if g.random() < .66:
                b.put(g.choice(COTTAGES), x + g.uniform(-4, 4), .2, zz + g.uniform(-1, 1), turn=g.choice((0, 180, 90)))
                green(b, x + 10, 0, zz, .5, 8, 1.3, g, 110)
            elif g.random() < .5:                                                                     # an orchard, or beds
                for i in range(4):
                    for j in range(3):
                        b.put(TREES[3], x + (i - 1.5) * 5, 0, zz + (j - 1) * 5, turn=g.uniform(0, 360), size=.62)
            else:
                for i in range(5):
                    b.box((x + (i - 2) * 3.4, .15, zz), (1.2, .2, 8), "soil"), green(b, x + (i - 2) * 3.4, .3, zz, 1, 7.6, .7, g, 90)
    for _ in range(95):
        x = g.uniform(6 - wide, wide - 6)
        if all(abs(x - q) > 4.5 for q in (-150, -104, -58, -12, 24, 106, 152)) and abs(x - LAKE) > 33:
            b.put(g.choice(TREES + SLIM[:1]), x, -.1, g.uniform(-.5, .5) * L, turn=g.uniform(0, 360), size=g.uniform(.7, 1.45))
    return b


def lake():
    """One water from the mouth to the far end, with two islands and a landing stage here and there."""
    b, g = Part(bent=G), random.Random(4)
    z = np.linspace(Z0 + 30, Z1 - 6, 120)
    t = (z - z[0]) / (z[-1] - z[0])
    ends = np.clip(np.minimum(t, 1 - t) * 9, 0, 1) ** .5
    mid = LAKE + 7 * np.sin(5.1 * t * np.pi) + 3 * np.sin(13 * t * np.pi + 1)
    for what, more, y in (("gravel", 2.2, .05), ("water", 0, .12)):
        w0, w1 = (ends * (23 + 5 * np.sin(8 * t * np.pi) + 2 * np.sin(21 * t * np.pi)) + more * 1.0, ends * (24 + 6 * np.sin(6.3 * t * np.pi + 2)) + more * 1.0)
        f = np.linspace(0, 1, 15)[None]
        x = (mid - w0)[:, None] * (1 - f) + (mid + w1)[:, None] * f
        p = np.stack((x, np.full_like(x, y), np.repeat(z[:, None], 15, 1)), -1)
        b.add(np.stack((p[:-1, :-1], p[:-1, 1:], p[1:, 1:], p[1:, :-1]), 2).reshape(-1, 4, 3), what)
    for q in (.33, .71):
        k = int(q * 120)
        a = np.linspace(0, 2 * np.pi, 20, endpoint=False)
        b.prism(np.stack((mid[k] + 8 * np.cos(a), z[k] + 13 * np.sin(a)), 1), 0, .7, "grass")
        for _ in range(9):
            b.put(g.choice(TREES), mid[k] + g.uniform(-5, 5), .6, z[k] + g.uniform(-9, 9), size=g.uniform(.8, 1.2))
    for k in range(8, 112, 13):
        e = g.choice((-1, 1))
        x = mid[k] + e * 20
        b.box((x, .55, z[k]), (7, .08, 1.0), "timber"), b.put(LAMP_SMALL, x - e * 6, .6, z[k])
        b.prism([(x - e * 8 - .9, z[k] + 2), (x - e * 8 + .9, z[k] + 2), (x - e * 8 + 1, z[k] + 5), (x - e * 8, z[k] + 7.5), (x - e * 8 - 1, z[k] + 5)], .1, .7, "crate white")
    return b


place(lake(), frame(90, 0, G))

# ---- the docks between the pads
def goods(kind, seed):
    """What lies between two columns of pads, 86 m deep and 33 m wide."""
    b, g = Part(), random.Random(seed)
    b.box((0, .25, 0), (15.5, .35, 40), "street")
    for e in (-1, 1):
        b.boxes([(e * 14.6, .62, 0)], (.10, .01, 39), "amber paint")
    if kind == "crates":
        b.put(STACKS[g.randrange(4)], -4, .6, -18), b.put(STACKS[g.randrange(4)], 5.5, .6, -20), b.put(STACKS[g.randrange(4)], -3, .6, 16), b.put(STACKS[g.randrange(4)], 6, .6, 18)
        b.put(CRANE, 0, .5, g.uniform(-16, 16))
    elif kind == "sheds":
        b.put(SHEDS[seed % 2], -2, .6, -19), b.put(SHEDS[(seed + 1) % 2], -2, .6, 17, turn=180)
        b.put(STACKS[3], 9, .6, 0, turn=90)
    else:
        b.put(TANKS[seed % 2], -3, .6, -12), b.put(SHEDS[seed % 2], 0, .6, 26)
    b.put(g.choice(TRUCKS), 11.5, .6, g.uniform(-25, 25), turn=g.choice((0, 180))), b.put(g.choice(CARTS), -11.5, .6, g.uniform(-25, 25), turn=g.choice((0, 180)))
    for zz in (-36, 0, 36):
        b.put(post(9, AMBER, 5200, "lamp amber"), 13.4, .5, zz, turn=-90)
    for _ in range(7):
        person(b, g.uniform(-14, 14), .6, g.uniform(-38, 38), g, "amber paint" if g.random() < .6 else None)
    return b


STACKS = [crates(3, 4, 2, 21), crates(3, 3, 2, 22), crates(2, 4, 2, 23), crates(3, 2, 2, 24)]
SHEDS, TANKS = [shed(22, 26, 9, 1), shed(24, 24, 11, 2)], [tanks(1), tanks(2, 2, 7, 11)]
CRANE = crane(29, 19, 4)
BANKS, GARDENS = [bank(k) for k in range(4)], [garden(k) for k in range(3)]
GOODS = [goods(k, 60 + i) for i, k in enumerate(("crates", "sheds", "tanks", "crates"))]
for k in range(12):
    z = Z1 - 41 * (k + .5)
    place(BANKS[k % 4], frame(0, z, R)), place(BANKS[(k + 1) % 4], frame(180, z, R, turn=180))
    place(GARDENS[k % 3], frame(90, z, G, turn=180 * (k % 2) if False else 0))
number = 0
for k in range(5):
    z = 502 - 86 * k
    for q in range(5):
        number += 1
        a = 200 + 35 * q
        base = frame(a, z, R - 3.6)
        place(pad(number, 3.6, cabin=1 if q < 2 else -1 if q > 2 else 0, busy=1.1 if near_pad and number == 18 else busy(number)), base)
        parked(number, base, rng) if not (near_pad and number == 18) else None
        f = Part()
        f.put(board(number, w=14, h=9), 0, 11.5, -37.6)
        for e in (-1, 1):
            f.boxes([(e * 5, 3.2, -37.6)], (.3, 4.2, .3), "iron")
        place(f, frame(a, z, R - 3.6))
        if q < 4:
            place(GOODS[(k * 2 + q * 3) % 4], frame(a + 17.5, z, R))

for k in range(5):                                                                                    # a frame between every two rows
    ribs(502 - 86 * k - 43, R, 5.5, 186, 354, 10.5)
    ribs(502 - 86 * k - 43, G, 2.2, 6, 174, 21)

# ---- the lantern: a beam 440 m long, open towards the gardens, black towards the ships
Y = 57
l = Part()
for x in (-7.5, 7.5):
    l.tube((x, Y, 86), (x, Y, 530), .55, "iron", None, 8)
l.tube((0, Y - 5, 86), (0, Y - 5, 530), .7, "iron", None, 8)
n = 37
for k in range(n):
    z0, z1 = 86 + 12 * k, 98 + 12 * k
    for x in (-7.5, 7.5):
        l.tube((x, Y, z0), (0, Y - 5, (z0 + z1) / 2), .22, "iron", None, 6, False), l.tube((x, Y, z1), (0, Y - 5, (z0 + z1) / 2), .22, "iron", None, 6, False)
    l.tube((-7.5, Y, z0), (7.5, Y, z0), .25, "iron", None, 6, False)
    l.boxes([(0, Y + .9, (z0 + z1) / 2)], (6.4, .5, 5.3), "wall dark"), l.boxes([(e * 3.2, Y + 1.45, (z0 + z1) / 2) for e in (-1, 1)], (2.6, .06, 4.9), "lamp")
    l.boxes([(0, Y - 2.6, (z0 + z1) / 2)], (.9, .05, 6), "steel")
    for w, e in ((20000, 0), (42000, 1.5), (42000, -1.5)):
        l.lamp((e * 2, Y + 2.5, (z0 + z1) / 2), DAY, w, (e, 1, 0), 140, 3, .22)
    if k % 3 == 0:
        l.boxes([(0, Y - 5.9, z0)], (.3, .15, .3), "lamp white"), l.lamp((0, Y - 6.3, z0), WHITE, 900, (0, -1, 0), 150, .3, 1)
for k in range(6):
    for e in (-1, 1):
        z = 104 + 82 * k
        l.tube((e * 7.5, Y, z), (e * 46, 124, z), .8, "house 2", .9, 10)
place(l)

# ---- the end: below the gates to the stores, above a hillside of homes, in the middle the port's own hall
b = Part()
b.hoop([(141, Z0), (41, Z0)], "wall dark")
place(b)
def gate(number):
    b = Part(bent=R)
    b.box((0, 17, 1.5), (38, 17, 1.5), "wall"), b.box((0, 13, 3.1), (19, 13, .4), "blue")
    for k in range(7):
        b.box((0, 2 + 3.7 * k, 3.6), (18.6, .25, .25), "iron")
    for e in (-1, 1):
        b.box((e * 21, 15, 3.4), (1.6, 15, 1.6), "rib"), b.boxes([(e * 19.2, 13, 3.9)], (.12, 12.6, .12), "strip white")
        with b.at(e * 30, 0, 3.05):
            facade(b, 12, 6, random.Random(number + e), "wall", "works", balconies=0, cell=4, first=number)
    b.box((0, 27.6, 3.6), (19, .8, .8), "amber paint")
    for x in (-12, 0, 12):
        b.boxes([(x, 29.5, 5)], (.9, .25, .4), "lamp"), b.lamp((x, 29.2, 5.6), WARM, 9000, (0, -1, .15), 110, .4, 1)
    return b
for q in range(5):
    place(gate(q), frame(200 + 35 * q, Z0, R))
def rows(r, z, L, seed, walls):
    b, g = Part(bent=r), random.Random(seed)
    facade(b, L, 4, g, walls, "homes" if walls != "wall" else "offices", shops=walls != "wall", balconies=.5 if walls != "wall" else 0, cell=3.6)
    b.box((0, 14.2, -.5), (L / 2, 1.2, .9), walls), b.box((0, 15.3, -6), (L / 2, .5, 6), "street")
    for k in range(int(L / 7)):
        b.put(g.choice(TREES), -L / 2 + 7 * (k + .5), 15.7, -3.2, size=g.uniform(.5, .8))
        if k % 2:
            b.boxes([(-L / 2 + 7 * k, 13.9, .7)], (.4, .12, .25), "lamp"), b.lamp((-L / 2 + 7 * k, 13.5, 1.2), WARM, 2600, (0, -1, .5), 130, .4, .6)
    green(b, 0, 14.6, .4, L / 2, .5, 1.7, g, int(L * 20))
    return b
for k, r in enumerate((132, 116, 100, 84)):
    w = [rows(r, 0, math.radians(30) * r, 80 + 3 * k + q, ("house", "house 3")[q]) for q in range(2)]
    for q in range(6):
        place(w[(q + k) % 2], frame(15 + 30 * q, Z0 + 26 - 7 * k, r))
w = rows(104, 0, math.radians(36) * 104, 99, "wall")
for q in range(5):
    place(w, frame(198 + 36 * q, Z0 + 1, 104))
b = Part()
b.hoop([(66, Z0 + .5), (66, Z0 + 9), (62, Z0 + 9), (62, Z0 + 3), (40, Z0 + 3), (40, Z0 + 6), (39.5, Z0 + 6)], "wall"), b.hoop([(64.3, Z0 + 9.1), (63.9, Z0 + 9.1)], "strip")
for q in range(12):                                                                                   # a calm ring of plates around the hub, washed by lamps
    a = math.radians(30 * q + 15)
    o = V((math.cos(a), math.sin(a), 0))
    b.tube(o * 41 + (0, 0, Z0 + 3.6), o * 62 + (0, 0, Z0 + 3.6), .7, "rib", None, 6), b.boxes([o * 43.5 + (0, 0, Z0 + 5)], (.5, .5, .2), "lamp")
    b.lamp(o * 44 + (0, 0, Z0 + 7), WARM, 2600, o * 1.0 + V((0, 0, -.45)), 120, .4, .5)
with b.at(0, 51.5, Z0 + 4.4):
    b.words("KESTREL", 9, "sign white", .6)
place(b)
hub(Z0 + 5, 36)

if near_pad:
    mouth() if SHOT == "pad" else None
    z = 502 - 86 * 3
    base = frame(270, z, R - 3.6)
    crew(base)
    if SHOT == "back":
        draw("out/draw/harbour/c_back", "Harbour C: two halves", "The same pad as one sees it while landing: cargo and cranes around it, the promenade at both sides, the gardens overhead.", (-16, -136.4 + 16, z + 46), (4, -136.4 + 34, z - 56), fov=68, bright=.19, haze=.0016)
        sys.exit()
    draw("out/draw/harbour/c_pad", "Harbour C: two halves", "Pad 18 among the docks. Overhead, 260 m away, lie the gardens in the light of the lantern.", (11, -136.4 + 11.5, z - 34), (-22, -136.4 + 33, z + 103), fov=68, bright=.19, haze=.0016)
else:
    t = Part()
    for x in (-50, 50):
        t.lamp((x, 0, 553), BLUE, 90000, (0, 0, -1), 165, 20, .05)
    place(t)
    freighter(-36, 4, 300)
    draw("out/draw/harbour/c", "Harbour C: two halves", "All pads lie below, among cargo and cranes. Above hang the gardens of those who live here. A lantern along the axis lights only them.", (12, -24, 548), (0, -6, 100), fov=64, bright=.19, haze=.0021)
