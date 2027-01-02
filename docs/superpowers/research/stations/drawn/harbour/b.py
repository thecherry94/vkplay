"""Harbour B: quays and streets. The six ribs of the front go on inside as six quays with four pads each, and the guest's pad on the lowest one; between them, 18 m lower, lie six streets that end as lit valleys below the hub."""
import sys
sys.path[:0] = ["tools/draw", "tools/space", "out/draw/harbour"]
from town import *
R, TOP, HALF = 140, 122, 31
Z0, Z1, PITCH = 92, 552, 92
rng = random.Random(6)
near_pad = SHOT in ("pad", "back")

s = Part()
s.hoop([(R, 556), (R, 60)], "street")
place(s)

# ---- a quay, 46 m of it: a flat deck on a wall of workshops
def quay(seed, L=46):
    b, g = Part(), random.Random(seed)
    b.box((0, -.6, 0), (HALF, .6, L / 2), "deck")
    for e in (-1, 1):
        with b.at(e * (HALF - .2), -15.6, 0, turn=90 * e):
            facade(b, L, 4, g, "wall", "works", shops=False, balconies=.0, cell=L / 8, high=3.55, deep=1.1, trim="wall dark", first=seed * 5)
            for k in range(3):                                                                       # gates at the foot, where goods come out from below the pads
                x = (k - 1) * L / 3
                if g.random() < .7:
                    b.boxes([(x, 2.3, .12)], (3.0, 2.3, .25), "iron")
                    if g.random() < .6:
                        b.boxes([(x, 1.5, .42)], (2.7, 1.5, .03), "strip"), b.lamp((x, 3.0, 1.4), WARM, 1300, (0, -.6, 1), 130, .4, .6)
                    b.boxes([(x, 4.9, 1.0)], (3.6, .09, 1.0), "iron")
            for y, q, what in ((8.1, .34, "steel"), (9.0, .20, "copper"), (11.7, .28, "steel")):                # pipes along it
                b.tube((-L / 2, y, .55), (L / 2, y, .55), q, what, None, 10, False)
            for k in range(8):
                b.boxes([(-L / 2 + L / 8 * (k + .5), 9.6, .4)], (.12, 2.4, .5), "iron")
            b.boxes([(0, 14.9, .5)], (L / 2, .55, .9), "wall"), b.boxes([(0, 14.28, .9)], (L / 2 - .4, .04, .10), "strip")
        b.prism([(e * 30.4, 0), (e * 31.2, 0), (e * 31.2, .5), (e * 30.4, .5)], -L / 2, L / 2, "amber paint" if False else "wall", "z")
        rail(b, e * 30.8, -L / 2, e * 30.8, L / 2, .5)
        b.boxes([(e * 27.6, .03, 0)], (.07, .05, L / 2), "steel"), b.boxes([(e * 29.4, .03, 0)], (.07, .05, L / 2), "steel")
    return b


HOUSES = [house(15, 20, 5, 11, "house", "few"), house(15, 21, 5, 12, "house 3", "few", step=2), house(14, 19, 4, 13, "house 2", "few"), house(15, 21, 5, 14, "house 3", "offices", roof="machines"), house(15, 20, 5, 15, "house", "few", step=2), house(14, 21, 5, 16, "blue", "offices", roof="machines")]
SHOPS = [house(9, 12, 1, 17, "house 3"), house(8, 16, 2, 18, "timber")]
PARK = [park(22, 40, 41, trees=16), park(22, 38, 42, trees=16)]


def street(seed, kind):
    """46 m of a street: two rows of houses, between them a way with trees, water and a tram; behind them lanes for goods."""
    b, g = Part(bent=R), random.Random(seed)
    for e in (-1, 1):
        for z in (-11.6, 11.6):
            if kind == "market" and e > 0:
                b.put(SHOPS[g.randrange(2)], e * 19, .2, z * .8)
            else:
                b.put(g.choice(HOUSES), e * 21.8, .2, z + g.uniform(-.4, .4), turn=g.choice((0, 180)))
        b.box((e * 12.0, .1, 0), (2.3, .14, 23), "slab")                                              # pavement
        b.boxes([(e * 10.9, 7.6, 0)], (.12, .05, 23), "iron"), b.boxes([(e * 10.9, 7.5, 0)], (.10, .03, 22.9), "lamp")      # one line of light over the way, all along the street
        for z in (-17, -6, 6, 17):
            b.lamp((e * 10.9, 7.2, z), WARM, 4700, (0, -1, 0), 165, .5, .8)
        for z in (-20, 0, 20):
            b.tube((e * 14.2, 7.6, z), (e * 10.9, 7.7, z), .04, "iron", None, 5, False)
        for z in (-19, -9, 1, 11, 21):
            if g.random() < .8:
                b.put(g.choice(TREES), e * 9.0, 0, z + g.uniform(-1, 1), turn=g.uniform(0, 360), size=g.uniform(.55, .8))
        b.boxes([(e * 7.6, .03, 0), (e * 6.1, .03, 0)], (.06, .05, 23), "steel")
        if g.random() < .8:                                                                            # the lane behind the houses
            b.put(g.choice(TRUCKS), e * 35.5, .05, g.uniform(-10, 10), turn=g.choice((0, 180)))
        b.put(DIM, e * 39.5, 0, e * 8, turn=90 * e)
    if kind == "market":
        b.put(PARK[seed % 2], 0, .1, 0)
    else:                                                                                              # water down the middle, with a rim one sits on, and low bridges
        b.box((0, .1, 0), (3.4, .35, 23), "slab"), b.box((0, .28, 0), (2.7, .20, 23), "water")
        b.box((0, .75, g.choice((-9, 9))), (4.2, .12, 1.3), "timber")
        for z in range(-20, 21, 5):
            green(b, g.choice((-1, 1)) * 3.1, .4, z, .35, 1.7, .8, g, 50)
    for _ in range(40):
        person(b, g.choice((-1, 1)) * g.uniform(10.2, 14) if g.random() < .8 else g.uniform(-9, 9), .25, g.uniform(-22, 22), g)
    if g.random() < .6:
        b.put(TRAMS[0], g.choice((-6.85, 6.85)), .1, g.uniform(-6, 6))
    return b


DIM = post(7, AMBER, 4200, "lamp amber")
STACKS = [crates(3, 2, 2, 21), crates(2, 3, 2, 22), crates(3, 2, 1, 23), crates(2, 2, 2, 24)]
TRAMS = [tram(2)]
QUAYS = [quay(k) for k in range(3)]
STREETS = [street(50 + k, kind) for k, kind in enumerate(("houses", "market", "houses", "houses"))]
CRANE = crane(56, 17, 5)
def bridge():
    """From quay to quay over a street, at every gap between two pads: the frames that count the length. A closed way with windows on a girder, held by two slanting legs."""
    b = Part()
    y = 18.4
    b.prism([(-35, y - 1.9), (-30, y - .9), (30, y - .9), (35, y - 1.9), (35, y + .1), (-35, y + .1)], -2.4, 2.4, "rib", "z")
    b.boxes([(0, y + 1.8, 0)], (34, 1.7, 1.7), "wall"), b.boxes([(0, y + 3.6, 0)], (34.4, .18, 2.1), "wall dark")
    for turn in (0, 180):
        with b.at(0, y + .2, 0, turn=turn):
            with b.at(z=1.74):
                b.panes(-32, 32, 0, 3.0, 1, "offices", 2.0, turn)
    for e in (-1, 1):
        for q in (-1, 1):
            b.tube((e * 15.0, 0, q * 1.6), (e * 20, y - .9, q * 1.6), .42, "rib", .32, 8)
        rail(b, -34, e * 2.3, 34, e * 2.3, y)
        b.boxes([(e * 7, y - 1.0, 0)], (.5, .12, .5), "lamp"), b.lamp((e * 7, y - 1.4, 0), WARM, 5200, (0, -1, 0), 120, .5, .8)
        b.boxes([(e * 34, y + 2.2, 0)], (1.4, 2.6, 2.9), "blue"), b.boxes([(e * 34, y + 5.0, 0)], (.16, .2, .16), "lamp red")
    b.boxes([(0, y - 1.25, 2.45)], (30, .10, .05), "amber paint")
    return b


YARD = [(crates(3, 3, 2, 41), shed(20, 18, 8, 4)), (tanks(7, 3, 6, 12), crates(3, 2, 2, 42))]
BRIDGE = bridge()
SIX = (270, 330, 30, 90, 150, 210)
number = 0
for q, a in enumerate(SIX):
    for k in range(10):
        place(QUAYS[(k + q) % 3], frame(a, Z1 - 23 - 46 * k, TOP))
        place(STREETS[(k * 3 + q) % 4 if k % 5 != 3 else 1], frame(a + 30, Z1 - 23 - 46 * k, R))
    for k in range(5):
        z = Z1 - 46 - PITCH * k + 4
        f = Part()
        if k or not q:
            number += 1
            base = frame(a, z, TOP - .5)
            own = near_pad and number == 3
            place(pad(number, .5, cabin=0, busy=1.1 if own else busy(number)), base)
            parked(number, base, rng) if not own else None
            f.put(board(number, w=14, h=9), 0, 11.5, -39)
            for e in (-1, 1):
                f.boxes([(e * 5, 3.6, -39)], (.3, 3.6, .3), "iron"), f.put(CARTS[(number + e) % 3], e * 28.4, 0, rng.uniform(-30, 30), turn=0 if e > 0 else 180)
        else:                                                                                         # behind the mouth, where the others have no pad: a yard
            one, two = YARD[q % 2]
            f.put(one, -12, 0, 6), f.put(two, 12, 0, 10 if q % 2 else -4)
        for e in (-1, 1):
            f.put(STACKS[(number + (e > 0)) % 4], e * 17, 0, -46.5, turn=90 if (number + e) % 3 == 0 else 0)
        place(f, frame(a, z, TOP - .1))
        if k < 4:
            place(BRIDGE, frame(a + 30, Z1 - PITCH * (k + 1), R))
    place(CRANE, frame(a, Z1 - PITCH * (1 + q % 3) + 1, TOP))

# ---- the end: six valleys climb between the girders, each with a lift of light in its middle, up to the hub
def climb(r, half, seed):
    b, g = Part(bent=r), random.Random(seed)
    for e in (-1, 1):
        w = half - 4.2
        with b.at(x=e * (4.2 + w / 2)):
            facade(b, w, 4, g, "house" if seed % 2 else "house 3", "homes", shops=r == R, balconies=.5, cell=3.4)
            b.box((0, 14.2, -.6), (w / 2, 1.2, .8), "house")
            b.box((0, 15.2, -5), (w / 2, .6, 5), "street")
            for k in range(int(w / 7)):
                b.put(g.choice(TREES), -w / 2 + 7 * (k + .5), 15.8, -3.5, size=g.uniform(.45, .7))
            green(b, 0, 14.8, .3, w / 2, .5, 1.6, g, int(w * 22))
    b.box((0, 8, .9), (3.4, 8, 1.6), "iron"), b.boxes([(0, 8, 2.52)], (1.9, 7.9, .02), "strip")                                                         # the lift
    for e in (-1, 1):
        b.boxes([(e * 3.5, 8, 1.8)], (.16, 8, .8), "house 2"), b.boxes([(e * 3.1, 8, 2.52)], (.10, 7.9, .03), "strip")
    for y in (4, 8, 12):
        b.boxes([(0, y, 2.5)], (3.4, .15, .06), "iron")
    b.boxes([(0, g.uniform(3, 12), 2.55)], (1.6, 1.3, .03), "strip")
    b.lamp((0, 8, 9), WARM, 14000, (0, 0, -1), 160, 2, .7)
    for e in (-1, 1):
        b.lamp((e * half * .55, 15, 7), WARM, 5200, (0, -.8, -.6), 130, .6, .5)
    return b


LEVELS = ((140, 92, 31), (124, 84, 29), (108, 77, 26), (92, 71, 23), (76, 66, 19), (60, 62, 15))
for k, (r, z, h) in enumerate(LEVELS):
    half = math.radians(30 - math.degrees(math.asin(h / r))) * r
    w = climb(r, half, 70 + k)
    for q in range(6):
        place(w, frame(60 * q, z, r))
g = Part()
for q in range(6):                                                                                    # the girders bend up and run to the hub
    a = math.radians(30 + 60 * q)
    o, l = V((math.cos(a), math.sin(a), 0)), V((-math.sin(a), math.cos(a), 0))
    f = lambda x, r, z: o * r + l * x + V((0, 0, z))
    line = [(TOP, 97, 31), (112, 92, 30), (92, 82, 25), (60, 70, 17), (44, 66, 12)]
    for (r0, z0, h0), (r1, z1, h1) in zip(line, line[1:]):
        L = math.hypot(r1 - r0, z1 - z0)
        for x0, x1, what, up in ((-1, -.72, "wall", 2.2), (.72, 1, "wall", 2.2), (-.72, -.20, "rib", 0), (.20, .72, "rib", 0), (-.20, .20, "wall", 1.2)):
            n0 = V((0, 0, up))
            p = [f(x0 * h0, r0, z0) + n0, f(x1 * h0, r0, z0) + n0, f(x1 * h1, r1, z1) + n0, f(x0 * h1, r1, z1) + n0]
            g.add([p], what, [[(x0 * h0, 0), (x1 * h0, 0), (x1 * h1, L), (x0 * h1, L)]])
            for i, j in ((0, 3), (1, 2)):
                g.add([[p[i], p[j], p[j] - V((0, 0, 24 if up == 2.2 else 3)), p[i] - V((0, 0, 24 if up == 2.2 else 3))]], what)
    for k in range(9):
        r = 112 - 7.5 * k
        z, h = np.interp(r, [q_[0] for q_ in line][::-1], [q_[1] for q_ in line][::-1]), np.interp(r, [q_[0] for q_ in line][::-1], [q_[2] for q_ in line][::-1])
        for e in (-1, 1):
            p = f(e * h * .86, r, z + 2.5)
            g.boxes([p], (.3, .3, .2), "lamp")
        if k % 2 == 0:
            g.lamp(f(0, r, z + 8), WHITE, 2600, (0, 0, -1), 150, .5, .5), g.boxes([f(0, r, z + 1.8)], (.25, .8, .2), "lamp white")
g.hoop([(48, 60), (48, 72), (33, 72)], "wall"), g.hoop([(46.6, 72.1), (46.2, 72.1)], "strip")
hub(72, 29)
place(g)

if near_pad:
    mouth() if SHOT == "pad" else None
    z = Z1 - 46 - PITCH * 2 + 4
    base = frame(270, z, TOP - .5)
    crew(base)
    if SHOT == "back":
        draw("out/draw/harbour/b_back", "Harbour B: quays and streets", "The same pad as one sees it while landing: the quay with all its pads runs ahead to the hub, a street on either side.", (-16, -121.5 + 16, z + 50), (3, -121.5 + 25, z - 52), fov=64, bright=.19, haze=.0018)
        sys.exit()
    draw("out/draw/harbour/b_pad", "Harbour B: quays and streets", "Pad 03 on the lowest quay. The town lies beside it, a wall deeper.", (11, -121.5 + 14, z - 34), (-26, -121.5 + 18, z + 103), fov=66, bright=.19, haze=.0018)
else:
    t = Part()
    for x in (-50, 50):
        t.lamp((x, 0, 553), BLUE, 90000, (0, 0, -1), 165, 20, .05)
    place(t)
    freighter(-30, 16, 300)
    draw("out/draw/harbour/b", "Harbour B: quays and streets", "The six ribs of the front go on inside as six quays with the pads. Between them, a wall deeper, run six streets that climb to the hub.", (12, -30, 548), (0, -10, 100), fov=64, bright=.19, haze=.0021)
