"""What all three harbours are built of: each part is made once and stands in many places. Metres; x along the round, y up, z along the axis."""
import sys
sys.path[:0] = ["tools/draw", "tools/space"]
from hall_drawing import *                                                                        # noqa: F401,F403

WARM, AMBER, WHITE, BLUE = (1, .70, .40), (1, .50, .15), (.84, .92, 1), (.32, .58, 1)
LITE = bool(DRAFT)
V = np.array


def rail(b, x0, z0, x1, z1, y=0, what="steel"):
    n = max(int(math.hypot(x1 - x0, z1 - z0) / 2), 1)
    t = np.linspace(0, 1, n + 1)
    x, z = x0 + (x1 - x0) * t, z0 + (z1 - z0) * t
    b.boxes(np.stack((x, np.full(n + 1, y + .55), z), 1), (.035, .55, .035), what)
    for h in (.55, 1.1):
        xm, zm = (x[1:] + x[:-1]) / 2, (z[1:] + z[:-1]) / 2
        b.boxes(np.stack((xm, np.full(n, y + h), zm), 1), (abs(x1 - x0) / 2 / n + .03, .03, abs(z1 - z0) / 2 / n + .03), what)


def facade(b, L, decks, rng, walls="house", what="homes", high=3.1, deep=.55, cell=3.6, shops=False, balconies=.35, trim="slab", first=0):
    """A wall of rooms in the plane z = 0, looking along +z, its foot at y = 0: panes set back, a ledge at every deck, piers, balconies with plants; below shops with a roof over the way."""
    n = max(round(L / cell), 1)
    cell, x0 = L / n, -L / 2
    with b.at(z=-deep):
        if shops:
            b.panes(x0, -x0, .1, high + .5, 1, "shops", cell / 2, 90 + first)
            b.panes(x0, -x0, high + .6, high, decks - 1, what, cell / 2, first)
        else:
            b.panes(x0, -x0, 0, high, decks, what, cell / 2, first)
    lift = .6 if shops else 0
    top = decks * high + lift
    x = x0 + cell * np.arange(n + 1)
    b.boxes(np.stack((x, np.full(n + 1, top / 2), np.full(n + 1, -deep / 2)), 1), (.19, top / 2, deep / 2 + .04), walls)
    if what in ("homes", "few"):                                                                      # homes have walls below and above their windows
        for d in range(decks):
            if d or not shops:
                b.box((0, d * high + lift + .55, -deep / 2 - .04), (L / 2, .50, deep / 2 - .06), walls), b.box((0, (d + 1) * high + lift - .42, -deep / 2 - .04), (L / 2, .22, deep / 2 - .06), walls)
    every = rng.choice((3, 4, 5)) if what in ("homes", "few") else 6                                   # fields of windows with plain wall between them, always the same width along one house
    some = V([q for q in range(n) if q % every == every // 2] if n >= every else [])
    if len(some):
        foot = high + .6 if shops else 0
        b.boxes(np.stack((x0 + cell * (some + .5), np.full(len(some), (top + foot) / 2), np.full(len(some), -deep / 2)), 1), (cell / 2, (top - foot) / 2, deep / 2 - .08), walls)
    for d in range(1, decks + 1):
        b.box((0, d * high + lift, -deep / 2 + .06), (L / 2, .24, deep / 2 + .14), trim if d < decks else walls)
    for q in range(n):
        if q % every == (every // 2 + 1) % every and rng.random() < 2.2 * balconies:
            for d in range(1, decks):
                if rng.random() < .8:
                    y = d * high + lift + .2
                    b.box((x0 + cell * (q + .5), y, .75), (cell / 2 - .1, .11, .75), trim)
                    b.boxes([(x0 + cell * (q + .5), y + .62, 1.46)], (cell / 2 - .1, .46, .03), "glass")
                    b.boxes([(x0 + cell * (q + .5), y + 1.1, 1.46)], (cell / 2 - .1, .035, .05), "steel")
                    if rng.random() < .6:
                        green(b, x0 + cell * (q + .5), y + .1, 1.15, cell / 2 - .4, .25, .9, rng)
    if shops:
        b.box((0, high + .55, 1.1), (L / 2, .10, 1.2), "iron")
        b.box((0, high + .42, .5), (L / 2 - .3, .03, .08), "strip")
        for q in range(n):
            if rng.random() < .45:
                b.box((x0 + cell * (q + .5), high + 1.1, 2.15), (cell * .32, .36, .05), rng.choice(("sign amber", "sign white", "sign blue", "sign white", "blue")))
    return top


def green(b, x, y, z, wx, wz, h, rng, many=None, what=None):
    """Leaves in a box: hedges, pots, plants that hang over a wall."""
    many = many or int(14 * (wx * wz * 4 + .6) * (.45 if LITE else 1)) + 5
    g = np.random.default_rng(rng.randrange(1 << 30))
    c = V((x, y + h / 2, z)) + g.uniform(-1, 1, (many, 3)) * (wx, h / 2, wz)
    leaves(b, c, g.uniform(.14, .30, many) * (1 if h < 3 else 1.5), what or rng.choice(("leaf", "leaf", "leaf 2")), g)


def leaves(b, c, size, what, g):
    u = g.normal(size=(len(c), 3))
    u /= np.linalg.norm(u, axis=1, keepdims=True)
    w = np.cross(u, g.normal(size=(len(c), 3)))
    w /= np.linalg.norm(w, axis=1, keepdims=True)
    u, w = u * size[:, None], w * size[:, None] * .75
    b.add(np.stack((c - u, c - w, c + u, c + w), 1), what)


def tree(seed, h=8.0, what="leaf", slim=False):
    g = np.random.default_rng(seed)
    b = Part()
    b.tube((0, -.4, 0), (g.uniform(-.2, .2), h * .5, g.uniform(-.2, .2)), .022 * h, "bark", .012 * h, 7)
    n = 5 if slim else 9
    for k in range(n):
        if slim:
            c, r = V((0, h * (.30 + .62 * k / n), 0)) + g.normal(0, .02, 3) * h, h * .12 * (1.15 - .75 * k / n)
        else:
            a = g.uniform(0, 2 * np.pi)
            c, r = V((math.cos(a) * h * .24, h * g.uniform(.45, .84), math.sin(a) * h * .24)) * (1 if k else (0, 1.15, 0)), h * g.uniform(.13, .20)
            b.tube((0, h * .36, 0), c, .008 * h, "bark", .004 * h, 5, False)
        m = int((70 if LITE else 160) * (.6 if slim else 1))
        p = g.normal(size=(m, 3))
        p *= (g.uniform(.45, 1, m) ** .5 / np.linalg.norm(p, axis=1))[:, None] * r
        leaves(b, c + p * (1, 1.5 if slim else .8, 1), g.uniform(.022, .042, m) * h * (1.6 if LITE else 1), what, g)
    return b


TREES = [tree(1, 8.5), tree(2, 7.0, "leaf 2"), tree(3, 9.5), tree(4, 6.0), tree(5, 7.5, "leaf red")]
SLIM = [tree(6, 9.0, "leaf", True), tree(7, 8.0, "leaf 2", True)]


def person(b, x, y, z, rng, coat=None):
    """1.8 m, standing or on his way."""
    t, s, h = rng.uniform(0, 360), rng.uniform(0, .22), rng.uniform(.93, 1.03)
    coat = coat or rng.choice(("amber paint", "blue", "crate white", "iron", "crate rust", "crate blue", "black"))
    with b.at(x, y, z, turn=t):
        for e in (-1, 1):
            b.tube((e * .10, 0, e * s), (e * .09, .86 * h, 0), .075, "black", .10, 6, False)
            b.tube((e * .25, .80 * h, -e * s * .8), (e * .21, 1.42 * h, 0), .045, coat, .06, 6)
        b.tube((0, .82 * h, 0), (0, 1.20 * h, 0), .17, coat, .19, 8), b.tube((0, 1.20 * h, 0), (0, 1.50 * h, 0), .19, coat, .10, 8)
        with b.at(y=1.65 * h):
            b.turned_round([(.01, -.13), (.085, -.08), (.105, .01), (.085, .09), (.01, .13)], rng.choice(("skin", "skin", "black", "amber paint")), 8)


def post(h=6.5, light=WARM, power=2600, face="lamp", arm=1.3):
    """A lamp in a street."""
    b = Part()
    b.tube((0, -.3, 0), (0, h, 0), .09, "iron", .06, 8, False), b.boxes([(0, h, arm / 2)], (.04, .04, arm / 2), "iron"), b.boxes([(0, h - .02, arm)], (.16, .05, .42), "iron"), b.boxes([(0, h - .08, arm)], (.12, .015, .36), face)
    b.lamp((0, h - .3, arm), light, power, (0, -1, 0), 150, .25, .8)
    return b


def mast(h=19, power=34000, way=(0, -1, .9), light=WHITE, heads=4, cone=70, lit=1.0):
    """Floodlights on a mast. The cone is real: it is what lights the pad."""
    b = Part()
    for x, z in ((-.5, -.5), (.5, -.5), (.5, .5), (-.5, .5)):
        b.tube((x, -1, z), (x * .5, h, z * .5), .075, "iron", .05, 6, False)
    for k in range(int(h / 1.6)):
        t, u = k * 1.6 / h, (k + 1) * 1.6 / h
        q, w = .5 * (1 - .5 * t), .5 * (1 - .5 * u)
        for (ax, az), (bx, bz) in (((-1, -1), (1, -1)), ((1, -1), (1, 1)), ((1, 1), (-1, 1)), ((-1, 1), (-1, -1))):
            b.tube((ax * q, t * h, az * q), (bx * w, u * h, bz * w), .03, "iron", None, 4, False)
    w = V(way, float) / np.linalg.norm(way)
    b.boxes([(0, h + .1, 0)], (1.9, .08, .5), "iron")
    for k in range(heads):
        x = (k - (heads - 1) / 2) * .95
        with b.at(x, h + .55, .1, turn=math.degrees(math.atan2(w[0], w[2])), tip=math.degrees(-math.asin(w[1]))):
            b.boxes([(0, 0, 0)], (.40, .34, .22), "iron"), b.boxes([(0, 0, .225)], (.34, .28, .01), ("lamp white" if light == WHITE else "lamp") if lit > .5 or k == 0 else "glass")
    b.lamp(V((0, h + .55, 0)) + w * .9, light, power, way, cone, .5, 1.0)
    return b


def crates(nx, ny, nz, seed, gap=.25, holes=.25, mix=("crate grey", "crate grey", "crate white", "crate blue", "crate blue", "crate ochre", "crate rust")):
    """Containers of 12.2 x 2.44 x 2.6 m, long along z."""
    b, rng = Part(), random.Random(seed)
    by = {}
    for i in range(nx):
        for k in range(nz):
            for j in range(ny - (rng.random() < holes) - (rng.random() < holes)):
                by.setdefault(rng.choice(mix), []).append(((i - (nx - 1) / 2) * (2.44 + gap), 1.3 + 2.62 * j, (k - (nz - 1) / 2) * (12.2 + .5) + rng.uniform(-.1, .1)))
    for what, c in by.items():
        c = V(c)
        b.boxes(c, (1.17, 1.24, 6.02), what)
        ribs = np.arange(-5.7, 5.71, 1.14 if LITE else .57)
        for e in (-1, 1):
            b.boxes((c[:, None] + np.stack((np.full(len(ribs), e * 1.19), 0 * ribs, ribs), 1)[None]).reshape(-1, 3), (.03, 1.16, .14), what, (1, 0) if LITE else ())
        t = np.arange(-.9, .91, .36)
        for e in (-1, 1):
            b.boxes((c[:, None] + np.stack((t, 0 * t, np.full(len(t), e * 6.04)), 1)[None]).reshape(-1, 3), (.09, 1.14, .03), what)
        edge = V([(x, y, z) for x in (-1.19, 1.19) for y in (-1.27, 1.27) for z in (-6.05, 6.05)])
        b.boxes((c[:, None] + edge[None]).reshape(-1, 3), (.09, .09, .09), "iron")
    return b


def crane(span=30, high=24, reach=8, load=True):
    """A bridge on four legs that runs along z on rails; its trolley hangs over the crates."""
    b = Part()
    for e in (-1, 1):
        for q in (-1, 1):
            b.prism([(e * span / 2 - .55, q * 5 - .55), (e * span / 2 + .55, q * 5 - .55), (e * span / 2 + .55, q * 5 + .55), (e * span / 2 - .55, q * 5 + .55)], .6, high, "amber paint")
            b.boxes([(e * span / 2, .5, q * 5)], (.5, .5, 1.6), "iron")
        b.boxes([(e * span / 2, high * .45, 0)], (.35, .5, 4.6), "amber paint"), b.boxes([(e * span / 2, 1.5, 0)], (.4, .5, 5), "iron")
    for q in (-1, 1):
        b.boxes([(0, high + .9, q * 2.2)], (span / 2 + reach, .9, .45), "amber paint")
        b.boxes([(0, high + 1.9, q * 3.0)], (span / 2 + reach, .04, .45), "iron")
        rail(b, -span / 2 - reach, q * 3.4, span / 2 + reach, q * 3.4, high + 1.9)
    for e in (-1, 1):
        b.boxes([(e * span / 2, high + .6, 0)], (.6, .6, 5.5), "amber paint")
    x = -span * .18
    b.boxes([(x, high + 2.4, 0)], (2.6, .7, 2.6), "iron"), b.boxes([(x + 3.2, high - 1.2, 1.4)], (1.0, 1.1, 1.0), "crate white"), b.boxes([(x + 3.2, high - 1.0, 2.42)], (.85, .6, .02), "strip")
    for dx in (-.9, .9):
        for dz in (-2, 2):
            b.tube((x + dx, high + 2, dz * .5), (x + dx, high - 9, dz), .035, "black", None, 4, False)
    b.boxes([(x, high - 9.2, 0)], (1.15, .22, 6), "amber paint")
    if load:
        b.boxes([(x, high - 10.8, 0)], (1.17, 1.28, 6.05), "crate blue")
    for e in (-.7, 0, .7):
        b.boxes([(e * span / 2, high - .15, 2.2)], (.5, .12, .3), "lamp")
        b.lamp((e * span / 2, high - .6, 1.5), WARM, 9000, (0, -1, 0), 100, .3, 1.0)
    for e in (-1, 1):
        b.boxes([(e * (span / 2 + reach), high + 2.1, 0)], (.15, .15, .15), "lamp red")
    return b


def shed(wx, wz, h, seed, lit=True):
    """A hall for goods: gates along +z, half of them open, a roof in teeth."""
    b, rng = Part(), random.Random(seed)
    b.box((0, h / 2, 0), (wx / 2, h / 2, wz / 2), "wall dark")
    n = max(int(wx / 7), 1)
    for k in range(n):
        x = (k - (n - 1) / 2) * wx / n
        up = rng.choice((0, 0, .5, 1))
        b.boxes([(x, 2.6, wz / 2 + .02)], (2.3, 2.6, .05), "iron")
        if up:
            b.boxes([(x, 2.6 * up, wz / 2 + .09)], (2.1, 2.5 * up, .02), "strip"), b.lamp((x, 3.2, wz / 2 + 1), WARM, 1600, (0, -.7, 1), 130, .4, .6)
        b.boxes([(x, 5.9, wz / 2 + .9)], (2.7, .08, .9), "iron"), b.boxes([(x - 3.1, 2.7, wz / 2 + .2)], (.16, 2.7, .2), "amber paint")
        b.boxes([(x, 7.0, wz / 2 + .08)], (.9, .55, .03), "sign white") if rng.random() < .4 else None
    m = max(int(wz / 8), 1)
    for k in range(m):
        z = (k - m / 2) * wz / m
        b.prism([(z, h), (z + wz / m, h), (z + .8, h + 2.6), (z, h + 2.6)], -wx / 2 + .5, wx / 2 - .5, "wall", "x")
        b.boxes([(0, h + 1.35, z - .02)], (wx / 2 - 1, .85, .02), "offices" if False else "strip" if rng.random() < .25 else "glass")
    return b


def tanks(seed, n=3, r=5.5, h=13):
    b, rng = Part(), random.Random(seed)
    for k in range(n):
        with b.at(z=(k - (n - 1) / 2) * (2 * r + 2.2)):
            b.turned_round([(r, 0), (r, h), (r * .86, h + r * .32), (r * .5, h + r * .52), (.01, h + r * .58)], "crate white" if k != 1 else "wall", 32)
            for y in (2.2, h * .5, h - .4):
                b.turned_round([(r + .02, y - .18), (r + .16, y - .18), (r + .16, y + .18), (r + .02, y + .18)], "iron", 32)
            b.turned_round([(r + .03, h - 3), (r + .03, h - 1.8)], "blue", 32)
            a = np.linspace(0, np.pi * 1.1, 30)                                                     # stairs around it
            b.boxes(np.stack(((r + .6) * np.cos(a), .4 + a / a[-1] * (h - .4), (r + .6) * np.sin(a)), 1), (.45, .05, .45), "steel")
            b.boxes([(0, h + r * .58 + .3, 0)], (.15, .3, .15), "lamp red")
    for y, q in ((.9, .30), (1.7, .22)):
        b.tube((r + 1.7, y, -n * r - 4), (r + 1.7, y, n * r + 4), q, "steel", None, 10)
    return b


def house(wx, wz, decks, seed, walls="house", what="homes", shops=True, step=0, roof="garden"):
    """A house of decks of 3.1 m, its long side along z; the shops look along +x and -x. step: how far its two upper decks stand back."""
    b, rng = Part(), random.Random(seed)
    lower = decks - 2 if step else decks
    def block(wx, wz, n, y, shops, first):
        with b.at(y=y):
            for turn, x, z, L in ((90, wx / 2, 0, wz), (-90, -wx / 2, 0, wz), (0, 0, wz / 2, wx), (180, 0, -wz / 2, wx)):
                with b.at(x, 0, z, turn=turn):
                    top = facade(b, L, n, rng, walls, what, shops=shops and abs(turn) == 90, balconies=.4 if abs(turn) == 90 else .1, first=first + 10 * (turn // 90 + 2))
            b.box((0, top - .1, 0), (wx / 2 - .05, .12, wz / 2 - .05), "slab")
        return y + top
    b.box((0, -1.2, 0), (wx / 2 + .25, 1.25, wz / 2 + .25), "slab")
    top = block(wx, wz, lower, 0, shops, 0)
    if step:
        edge(b, wx, wz, top, rng, walls)
        for e in (-1, 1):
            green(b, e * (wx / 2 - .8), top + .2, 0, .4, wz / 2 - 1, 1.1, rng, int(wz * 9))
        top = block(wx - 2 * step, wz - 1.5 * step, 2, top, False, 200)
        wx, wz = wx - 2 * step, wz - 1.5 * step
    edge(b, wx, wz, top, rng, walls)
    x, z = rng.uniform(-.2, .2) * wx, rng.uniform(-.3, .3) * wz
    b.box((x, top + 1.3, z), (1.7, 1.4, 2.2), walls), b.boxes([(x + 1.72, top + 1.1, z)], (.02, .95, .5), "strip")
    if roof == "garden":
        b.box((-wx * .22, top + .25, 0), (wx * .2, .2, wz * .4), "grass")
        green(b, -wx * .22, top + .4, 0, wx * .18, wz * .38, 1.3, rng, 130)
        for _ in range(2):
            person(b, rng.uniform(.1, .4) * wx, top, rng.uniform(-.4, .4) * wz, rng)
        b.boxes([(wx * .28, top + 2.6, -wz * .2)], (wx * .16, .05, wz * .12), "timber")
        for dx, dz in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
            b.boxes([(wx * (.28 + dx * .15), top + 1.3, wz * (-.2 + dz * .11))], (.06, 1.3, .06), "timber")
        b.boxes([(wx * .28, top + 2.5, -wz * .2)], (wx * .12, .03, .03), "strip")
    else:
        for _ in range(7):
            p = (rng.uniform(-.38, .38) * wx, top + .7, rng.uniform(-.42, .42) * wz)
            b.boxes([p], (rng.uniform(.5, 1.2), .7, rng.uniform(.5, 1.5)), rng.choice(("slab", "steel", "iron")))
        for e in (-.2, 0):
            b.tube((e * wx, top + .5, -wz * .42), (e * wx, top + .5, wz * .42), .22, "steel", None, 8)
        b.tube((wx * .3, top, wz * .3), (wx * .3, top + 7, wz * .3), .06, "steel", .03, 6), b.boxes([(wx * .3, top + 7.1, wz * .3)], (.14, .14, .14), "lamp red")
    b.top = top
    return b


def edge(b, wx, wz, y, rng, walls):
    for e in (-1, 1):
        b.boxes([(e * (wx / 2 - .12), y + .5, 0)], (.14, .5, wz / 2), walls), b.boxes([(0, y + .5, e * (wz / 2 - .12))], (wx / 2, .5, .14), walls)


def cart(seed=0):
    b = Part()
    b.prism([(-2.4, .5), (2.3, .5), (2.4, 1.2), (1.2, 1.35), (.6, 2.2), (-.8, 2.2), (-1.0, 1.35), (-2.4, 1.3)], -.95, .95, ("amber paint", "crate white", "blue")[seed % 3], "x")
    for z in (-1.5, 1.5):
        b.tube((-1.05, .42, z), (1.05, .42, z), .42, "black", None, 12)
    b.boxes([(.6, .95, 2.42), (-.6, .95, 2.42)], (.2, .1, .02), "lamp white"), b.boxes([(.7, .95, -2.42), (-.7, .95, -2.42)], (.18, .09, .02), "lamp red")
    b.boxes([(0, 1.8, 0)], (.97, .28, .5), "glass"), b.boxes([(0, 2.3, 0)], (.25, .07, .12), "lamp amber")
    b.lamp((0, 1, 2.9), WHITE, 1100, (0, -.14, 1), 50, .15, 1.2)
    return b


def truck(seed=0):
    b = Part()
    b.boxes([(0, .95, -1.5)], (1.2, .18, 7.2), "iron"), b.boxes([(0, 2.5, -2.3)], (1.18, 1.27, 6.0), ("crate white", "crate blue", "crate ochre")[seed % 3])
    b.prism([(4.2, .6), (6.4, .6), (6.5, 1.6), (6.0, 3.1), (4.2, 3.2)], -1.2, 1.2, "crate white", "x")
    b.boxes([(0, 2.35, 6.18)], (1.05, .5, .1), "glass")
    for z in (-7, -5.6, 3.2, 5.3):
        b.tube((-1.25, .55, z), (1.25, .55, z), .55, "black", None, 12)
    b.boxes([(.8, 1.1, 6.5), (-.8, 1.1, 6.5)], (.22, .12, .03), "lamp white"), b.boxes([(.9, 1.1, -8.7), (-.9, 1.1, -8.7)], (.2, .1, .02), "lamp red")
    b.lamp((0, 1.2, 7.2), WHITE, 2400, (0, -.13, 1), 55, .2, 1.2)
    return b


def tram(cars=2):
    b = Part()
    for k in range(cars):
        with b.at(z=(k - (cars - 1) / 2) * 15.4):
            b.prism([(-1.35, .5), (1.35, .5), (1.4, 1.5), (1.25, 3.3), (.8, 3.6), (-.8, 3.6), (-1.25, 3.3), (-1.4, 1.5)], -7.4, 7.4, "crate white", "z")
            for e in (-1, 1):
                b.boxes([(e * 1.36, 2.35, 0)], (.03, .55, 7.0), "strip"), b.boxes([(e * 1.42, 1.15, 0)], (.02, .22, 7.3), "blue")
                b.boxes(np.stack((np.full(8, e * 1.38), np.full(8, 2.35), np.linspace(-6.2, 6.2, 8)), 1), (.03, .6, .12), "crate white")
            b.boxes([(0, 2.4, 7.41)], (1.0, .6, .02), "glass")
            b.lamp((0, 2, 0), WARM, 1500, None, 0, .8, .5)
    return b


def park(wx, wz, seed, pond=True, trees=12, bent=None):
    """Grass, a way through it, water, trees, benches, lamps."""
    b, rng = Part(bent), random.Random(seed)
    b.box((0, .1, 0), (wx / 2, .45, wz / 2), "slab"), b.box((0, .62, 0), (wx / 2 - .5, .1, wz / 2 - .5), "grass")
    px, pz, r = rng.uniform(-.18, .18) * wx, rng.uniform(-.2, .2) * wz, min(wx, wz) * .24
    if pond:
        a = np.linspace(0, 2 * np.pi, 28, endpoint=False)
        line = np.stack((px + r * (1 + .15 * np.sin(2 * a + seed)) * np.cos(a), pz + r * (1.25 + .2 * np.cos(3 * a)) * np.sin(a)), 1)
        b.prism(line * 1.0, .6, .80, "slab"), b.prism(V((px, pz)) + (line - V((px, pz))) * .93, .7, .83, "water")
    for e in (-1, 1):
        b.box((e * wx * .36, .68, 0), (1.1, .07, wz / 2 - .5), "gravel")
        for k in range(max(int(wz / 15), 1)):
            z = (k + .5) / max(int(wz / 15), 1) * wz - wz / 2
            b.put(LAMP_SMALL, e * (wx * .36 + 1.5), .6, z, turn=-90 * e)
            b.boxes([(e * (wx * .36 - 1.7), 1.1, z + 3)], (.25, .05, .9), "timber"), b.boxes([(e * (wx * .36 - 1.7), .85, z + 3)], (.2, .22, .06), "iron")
            for _ in range(2):
                person(b, e * wx * .36 + rng.uniform(-.8, .8), .75, rng.uniform(-.45, .45) * wz, rng)
    b.box((0, .68, rng.choice((-.3, .3)) * wz), (wx * .36, .07, .9), "gravel")
    for _ in range(trees):
        x, z = rng.uniform(-.46, .46) * wx, rng.uniform(-.46, .46) * wz
        if (x - px) ** 2 + (z - pz) ** 2 > (1.5 * r + 1) ** 2 and abs(abs(x) - .36 * wx) > 1.7:
            b.put(rng.choice(TREES), x, .6, z, turn=rng.uniform(0, 360), size=rng.uniform(.75, 1.25))
    for _ in range(8):
        green(b, rng.uniform(-.45, .45) * wx, .6, rng.choice((-1, 1)) * wz * .46, 1.6, .5, 1.2, rng, 60)
    return b


LAMP, LAMP_SMALL = post(power=5200), post(3.6, WARM, 900, arm=.5)
CARTS, TRUCKS = [cart(k) for k in range(3)], [truck(k) for k in range(3)]


def board(number, light="digits", w=9.5, h=6.5):
    """The number of a pad as a lit box, to be read from the front and from behind."""
    b = Part()
    b.box((0, 0, 0), (w / 2, h / 2, .55), "iron"), b.box((0, 0, 0), (w / 2 - .35, h / 2 - .35, .60), "black")
    for turn in (0, 180):
        with b.at(turn=turn):
            with b.at(z=.64):
                b.words(f"{number:02}", h * .66, light)
        b.lamp((0, 0, 2.2 if turn == 0 else -2.2), AMBER if light == "digits" else WHITE, 500, (0, 0, 1 if turn == 0 else -1), 170, 1.5, .25)
    return b


def pad(number, deep=4.0, fence=True, masts=True, light=WHITE, power=40000, cabin=1, busy=1.0):
    """A pad: 50 x 70 m, its deck at y = 0, nose of the ship towards +z. The middle is the platform that goes down into the workshop: darker, in a seam with lamps. deep: how far its sides go down. busy: how much of its light is on."""
    b, rng = Part(), random.Random(number)
    line = lambda x, z, c: [(-x, -z + c), (-x + c, -z), (x - c, -z), (x, -z + c), (x, z - c), (x - c, z), (-x + c, z), (-x, z - c)]
    b.prism(line(25, 35, 4), -deep, -.02, "deck"), b.prism(line(24.9, 34.9, 4), -.30, 0, "pad")
    b.prism(line(17, 26, 5), -.1, .03, "deck")                                                        # the lift
    for r, what, y in ((17.0, "black", .034), (17.55, "amber paint", .030)):
        o, i = V(line(r + .22, r + 9.22, 5.1)), V(line(r - .12, r + 8.88, 4.95))
        q = np.stack((o, np.roll(o, -1, 0), np.roll(i, -1, 0), i), 1)
        b.add(np.stack((q[..., 0], np.full(q.shape[:2], y), q[..., 1]), -1), what)
    c = np.concatenate([np.linspace(V(u), V(w), max(int(np.hypot(*(V(u) - V(w))) / 4), 1), endpoint=False) for u, w in zip(line(18.4, 27.4, 5.3), line(18.4, 27.4, 5.3)[1:] + line(18.4, 27.4, 5.3)[:1])])
    b.boxes(np.stack((c[:, 0], np.full(len(c), .03), c[:, 1]), 1), (.22, .03, .22), "iron"), b.boxes(np.stack((c[:, 0], np.full(len(c), .065), c[:, 1]), 1), (.12, .012, .12), "lamp" if busy > .5 else "lamp blue")
    b.boxes([(0, .035, z) for z in (-18, -9, 0, 9, 18)], (16.8, .006, .05), "black"), b.boxes([(0, .035, 0)], (.05, .006, 25.8), "black")
    for k in range(3):                                                                                # where the nose belongs
        for e in (-1, 1):
            z = 12 + 3.4 * k
            b.add([[(0, .04, z + 2.6), (e * 2.6, .04, z), (e * 2.6, .04, z - 1.0), (0, .04, z + 1.6)]], "white paint")
    b.boxes([(e * 2.9, .04, -3) for e in (-1, 1)], (.14, .006, 11), "white paint"), b.boxes([(0, .04, -14)], (3.0, .006, .14), "white paint")
    b.add([[(-13, .012, -33), (13, .012, -33), (8, .012, -27.5), (-8, .012, -27.5)]], "stain")        # what engines have left
    with b.at(-20.9, .012, -16, tip=-90, roll=0):
        b.words(f"{number:02}", 5.0, "white paint")
    with b.at(20.9, .012, 24, tip=-90, roll=0):
        b.words(f"{number:02}", 5.0, "white paint")
    for e in (-1, 1):                                                                                 # lamps in the deck's edge, and a drain that runs along it
        z = np.linspace(-30, 30, 9)
        b.boxes(np.stack((np.full(9, e * 24.4), np.full(9, .10), z), 1), (.14, .10, .14), "iron"), b.boxes(np.stack((np.full(9, e * 24.4), np.full(9, .24), z), 1), (.11, .05, .11), "lamp blue")
        b.boxes([(e * 23.4, .004, 0)], (.28, .006, 30.5), "iron")
        b.lamp((e * 23.8, .8, -9), BLUE, 600, None, 0, .6, 1.0)
        b.boxes(np.stack((np.full(5, e * 25.04), np.full(5, -1.2), np.linspace(-26, 26, 5)), 1), (.05, .18, 1.0), "strip")
        rail(b, e * 24.8, -30.5, e * 24.8, -12)
        for k in (-1, 1):                                                                            # clamps that hold a ship, folded in
            with b.at(e * 13.0, 0, k * 11, turn=90 * e):
                b.prism([(-1.4, 0), (1.4, 0), (1.1, .55), (-.4, .75), (-1.2, .55)], -.7, .7, "amber paint", "x"), b.boxes([(0, .04, 0)], (1.1, .03, 2.0), "iron")
    for z in (-24, -18, 4, 15):                                                                       # lids, grilles, and the hoses for fuel
        for e in (-1, 1):
            x = e * rng.uniform(20.2, 21.6)
            b.boxes([(x, .01, z)], (1.0, .012, .7), "iron"), b.boxes(np.stack((np.full(6, x), np.full(6, .03), z + np.linspace(-.5, .5, 6)), 1), (.9, .02, .03), "steel")
    for z in (-20, 8):
        e = -cabin if cabin else 1
        b.box((e * 23, .9, z), (.7, .9, 1.3), "crate white"), b.boxes([(e * 22.28, 1.2, z)], (.02, .3, .5), "screen"), b.tube((e * 22.2, .7, z + .8), (e * 18.5, .08, z + 3), .09, "black", None, 6), b.tube((e * 18.5, .09, z + 3), (e * 15, .09, z + 1), .09, "black", None, 6)
    if fence:                                                                                         # against the fire of whoever leaves
        for k in range(-2, 3):
            with b.at(k * 7.3, 0, -33.6, tip=-24):
                b.box((0, 2.6, 0), (3.45, 2.6, .16), "wall"), b.boxes([(0, 5.0, .17)], (3.45, .2, .02), "amber paint"), b.boxes([(x, 2.6, -.3) for x in (-2.8, 0, 2.8)], (.14, 2.6, .18), "iron")
            b.tube((k * 7.3, 0, -36.6), (k * 7.3, 3.4, -35.2), .14, "iron", None, 6)
    if masts:
        for e in (-1, 1):
            b.put(mast(20, power * busy, (-e * 21, -20, 31), light, 4, 62, busy), e * 23.4, 0, -32.6)
            b.put(mast(11, power * .22 * busy, (-e * 20, -11, -18), light, 2, 70, busy), e * 24.2, 0, 32.2)
    if cabin:                                                                                         # whoever clears ships for leaving
        with b.at(cabin * 28.3, 0, -16):
            b.box((0, -deep / 2 + 2.6, 0), (2.5, deep / 2 + 2.6, 3.4), "wall"), b.prism(line(3.6, 4.6, .9), 5.2, 5.7, "slab"), b.prism(line(3.1, 4.1, .8), 5.7, 8.2, "glass"), b.prism(line(3.9, 4.9, 1.0), 8.2, 8.7, "wall")
            for turn, d, L in ((-90, 3.13, 6.4), (90, 3.13, 6.4), (0, 4.13, 4.6)):
                with b.at(0, 5.7, 0, turn=turn):
                    with b.at(z=d):
                        b.panes(-L / 2, L / 2, 0, 2.5, 1, "works", 1.3, turn)
            b.tube((0, 8.7, 2), (0, 12.5, 2), .05, "steel", .03, 6), b.boxes([(0, 12.6, 2)], (.12, .12, .12), "lamp red")
            b.boxes([(-cabin * 2.55, 1.1, 0)], (.03, 1.05, .55), "strip"), b.lamp((-cabin * 3.6, 2.6, 0), WARM, 700, (-cabin, -1, 0), 140, .2, .6)
    for _ in range(3):                                                                                # people and wagons at work
        person(b, rng.choice((-1, 1)) * rng.uniform(17, 23), 0, rng.uniform(-25, 25), rng, "amber paint")
    b.put(rng.choice(CARTS), -20.5 if cabin > 0 else 20.5, 0, rng.uniform(-6, 2), turn=rng.uniform(-20, 20))
    for k in range(4):                                                                                # bottles and boxes beside the fence
        b.boxes([(-20 + 2.3 * k + 30 * (k > 1), .6, -30.5)], (.8, .6, .6), rng.choice(("crate blue", "crate grey", "crate ochre")))
    return b


def curtain():
    """What holds the air in: faint blue, in six-sided cells, in its frame, as one sees it from inside."""
    b = Part()
    n = 1024
    y, x = np.mgrid[0:n // 2, 0:n] / n * 190
    s = 4.2
    q, r_ = (x * 2 / 3) / s, (-x / 3 + math.sqrt(3) / 3 * y) / s
    cx, cz, cy = q, r_, -q - r_
    rx, ry, rz = np.round(cx), np.round(cy), np.round(cz)
    dx, dy, dz = abs(rx - cx), abs(ry - cy), abs(rz - cz)
    rx = np.where((dx > dy) & (dx > dz), -ry - rz, rx)
    rz = np.where(~((dx > dy) & (dx > dz)) & (dy <= dz), -rx - ry, rz)
    px, py = s * 1.5 * rx, s * (math.sqrt(3) / 2 * rx + math.sqrt(3) * rz)
    ux, uy = abs(x - px), abs(y - py)
    d = np.maximum(uy, ux * math.sqrt(3) / 2 + uy / 2) / (s * math.sqrt(3) / 2)                       # 1 at the border of a cell
    cell = np.modf(np.sin(rx * 12.9898 + rz * 78.233) * 43758.5)[0] % 1
    u_, w_ = 95 - abs(x - 95), (47.5 - abs(y - 47.5)) * 100 / 95
    edge_ = np.minimum(np.minimum(u_, w_), (u_ + w_ - CUT) / math.sqrt(2))
    a = (edge_ > -1) * (.05 + .06 * (cell > .8) + .07 * (cell > .93) + .36 * np.clip((d - .94) / .04, 0, 1) + .75 * np.exp(-np.maximum(edge_, 0) / 4))
    im = bpy.data.images.new("curtain", n, n // 2, float_buffer=True)
    im.pixels.foreach_set(np.dstack((a * .20, a * .50, a, np.ones_like(a))).astype(np.float32).ravel())
    m, nn, l, p, num = nodes_of("curtain")
    t, uv = nn.new("ShaderNodeTexImage"), nn.new("ShaderNodeUVMap")
    t.image = im
    l.new(uv.outputs[0], t.inputs[0]), l.new(t.outputs[0], p.inputs["Emission Color"])
    p.inputs["Emission Strength"].default_value, p.inputs["Base Color"].default_value = 1.0, (0, 0, 0, 1)
    m.cycles.emission_sampling = "NONE"
    b.add([[(-95, -50, 557), (95, -50, 557), (95, 50, 557), (-95, 50, 557)]], "curtain", [[(0, 0), (1, 0), (1, 1), (0, 1)]])
    return b


CUT = 26


def slot(out=0.0):
    """The opening, `out` metres larger: eight corners."""
    x, y, c = 95 + out, 50 + out, CUT + .6 * out
    return V([(-x, -y + c), (-x + c, -y), (x - c, -y), (x, -y + c), (x, y - c), (x - c, y), (-x + c, y), (-x, y - c)], float)


def mouth(r=140):
    """The mouth from inside, a well of five steps: the slot, a plate that lamps wash, a dark groove with pipes, offices in fields, a plain rim. Six ribs hold it together; they are those of the front."""
    b = Part()
    def step(o0, z0, o1, z1, what):
        p, q = (np.column_stack((slot(o), np.full(8, float(z)))) for o, z in ((o0, z0), (o1, z1)))
        b.add(np.stack((p, np.roll(p, -1, 0), np.roll(q, -1, 0), q), 1), what)
    def along(o, z, each, do):
        p = slot(o)
        for u, w in zip(p, np.roll(p, -1, 0)):
            n = max(int(np.hypot(*(w - u)) / each), 1)
            for k in range(n):
                at = u + (w - u) * (k + .5) / n
                do(at, (w - u) / np.hypot(*(w - u)), np.hypot(*(w - u)) / n)
    step(0, 558, 0, 541, "rib"), step(0, 541, 4.5, 541, "rib"), step(4.5, 541, 4.5, 548, "wall dark"), step(4.5, 548, 17, 546, "wall"), step(17, 546, 17, 554, "wall dark"), step(17, 554, 21, 554, "black"), step(21, 554, 21, 547, "wall")
    for o, z, what in ((-.25, 542.5, "sign blue"), (18, 546.5, "strip")):
        step(o, z, o, z + .5, what)
    for o, q, what in ((18.0, .5, "steel"), (19.3, .35, "copper"), (20.2, .5, "steel")):
        p = np.column_stack((slot(o), np.full(8, 552.4)))
        for u, w in zip(p, np.roll(p, -1, 0)):
            b.tube(u, w, q, what, None, 8, False)
    def washer(at, way, L):                                                                           # a lamp in a niche at the outer edge of the plate, and its pool on it
        inward = -at / np.linalg.norm(at)
        q = V((at[0], at[1], 545.0))
        b.boxes([q], (.7, .7, .5), "iron"), b.boxes([q + (inward[0] * .5, inward[1] * .5, -.3)], (.45, .45, .2), "lamp white")
        b.lamp(q + (inward[0], inward[1], -1.2), WHITE, 1500, V((inward[0], inward[1], .55)), 110, .4, .25)
    along(16, 0, 17, washer)
    def teeth(at, way, L):
        t = math.degrees(math.atan2(way[1], way[0]))
        with b.at(at[0], at[1], 540.9, roll=t):
            for k in (-1, 1):
                b.boxes([(k * L / 4, 0, 0)], (L / 8, .8, .06), "amber paint")
    along(2.3, 0, 12, teeth)
    for e in (-1, 1):
        with b.at(0, e * 60.5, 546.2, turn=180):
            b.words("KESTREL" if e > 0 else "KEEP CLEAR", 6.5 if e > 0 else 3.2, "sign white" if e > 0 else "white paint", .3)
        for sx in (-1, 1):
            b.boxes([(sx * 101, e * 44, 540.4)], (.7, .7, .3), "lamp red")
        # offices above and below: three fields of four decks, plain plate between and around them
        for lo, decks, fields in ((73, 4, (-77, -30, 30, 77)), (98, 4, (-29, 29))):
            for x in fields:
                with b.at(x, e * lo, 547, turn=180, roll=0 if e > 0 else 180):
                    facade(b, 44, decks, random.Random(int(lo + x)), "wall", "offices", balconies=0, cell=3.7, deep=1.0)
                    b.box((0, -.5, .2), (22.6, .5, .7), "rib"), b.box((0, decks * 3.1 + .8, .2), (22.6, .8, .9), "rib"), b.boxes([(0, decks * 3.1 - .1, .9)], (21.5, .05, .1), "strip")
                    for k in (-1, 1):
                        b.box((k * 22.3, decks * 1.55, .2), (.5, decks * 1.55, .7), "rib")
            b.box((0, e * (lo + 18), 547.6), (math.sqrt(r * r - (lo + 21) ** 2), 2.4, .6), "wall dark")
    t = np.linspace(0, 2 * np.pi, 145)                                                                 # the wall they all lie on, from the edge of the groove to the drum
    o, e = np.stack((np.cos(t), np.sin(t)), 1), slot(21)
    n = np.roll(e, -1, 0) - e
    n = np.stack((n[:, 1], -n[:, 0]), 1) / np.linalg.norm(n, axis=1)[:, None]
    far = np.einsum("ij,ij->i", n, e)
    d = o @ n.T
    inner = o * np.min(np.where(d > 1e-6, far / np.maximum(d, 1e-6), 1e9), 1)[:, None]
    p, q = np.column_stack((inner, np.full(145, 548.5))), np.column_stack((o * (r + 2), np.full(145, 548.5)))
    b.add(np.stack((p[:-1], p[1:], q[1:], q[:-1]), 1), "wall")
    for sx in (-1, 1):                                                                                 # left and right of it: plain plate, two lines of lamps
        for k in range(-4, 5):
            a = math.radians((0 if sx > 0 else 180) + 5.2 * k)
            q = V((math.cos(a) * 131, math.sin(a) * 131, 547.6))
            b.boxes([q], (.5, .5, .4), "lamp"), b.lamp(q + (0, 0, -1.5), WARM, 900, (-math.cos(a), -math.sin(a), .5), 120, .4, .3)
    for k in range(6):                                                                                # the six ribs
        a = math.radians(30 + 60 * k)
        o, l = V((math.cos(a), math.sin(a), 0)), V((-math.sin(a), math.cos(a), 0))
        lo = 72 if k in (1, 4) else 94
        for h, z0, z1, what in ((4.2, 549, 541.5, "rib"), (2.0, 542, 540.2, "blue")):
            p = [o * lo + l * h, o * 141 + l * h * 1.5, o * 141 - l * h * 1.5, o * lo - l * h]
            b.add([[q + (0, 0, z1) for q in p]], what)
            b.add([[p[i] + (0, 0, z1), p[j] + (0, 0, z1), p[j] + (0, 0, z0), p[i] + (0, 0, z0)] for i, j in ((0, 1), (1, 2), (2, 3), (3, 0))], what)
        for e in (-1, 1):
            q = o * 136 + l * e * 8 + V((0, 0, 543))
            b.boxes([q], (.5, .5, .5), "lamp"), b.lamp(q + (0, 0, -.8), WARM, 2200, -o + V((0, 0, .35)) - l * e * .25, 90, .4, .5)
    b.hoop([(r + 2, 558), (.1, 558)], "black")
    place(b), place(curtain())
    g = Part()
    for x in (-60, -20, 20, 60):
        for y in (-25, 25):
            g.lamp((x, y, 553), BLUE, 90000, (0, 0, -1), 165, 9, .10)
    place(g)


def ribs(at, r, deep=5.0, a0=0, a1=360, each=12, seed=0):
    """A frame around the drum: what counts its length. Lamps at its foot, every `each` degrees."""
    b = Part()
    b.hoop([(r, at - 2.4), (r - deep, at - 1.3), (r - deep, at + 1.3), (r, at + 2.4)], "rib", a0, a1), b.hoop([(r - deep - .02, at - .35), (r - deep - .02, at + .35)], "amber paint", a0, a1)
    for a in np.arange(a0 + each / 2, a1, each):
        m = frame(a, at, r - deep + .1)
        b.boxes([m[:3, 3]], (.35, .35, .5), "lamp")
        p = frame(a, at + 1.7, r - deep * .75)
        b.lamp(p[:3, 3], WARM, 1300, V((math.cos(math.radians(a)), math.sin(math.radians(a)), .5)), 130, .3, .6)
    place(b)


def ship(name="harrier"):
    """A fighter of the game as it stands on a pad, nose towards +z; its middle at 0, its feet at y = 0."""
    b = Part()
    for p in taken_from("assets/models/space/harrier.gltf", "harrier", "harrier_glass", "harrier_cabin"):
        b.kids.append((p, turned(turn=180)))
    return b


def figures(at, n, seed, wide, long, coat=None):
    b, rng = Part(), random.Random(seed)
    for _ in range(n):
        person(b, rng.uniform(-wide, wide), 0, rng.uniform(-long, long), rng, coat)
    place(b, at)


def hub(z, r, deep=26, seed=1, trees=70):
    """The round window in the middle of the far wall: behind ribs a hall without weight, galleries around it, a garden on its wall."""
    b, g = Part(), random.Random(seed)
    b.hoop([(r + 4, z + .2), (r + 4, z + 2.4), (r, z + 1.2), (r, z - 1)], "rib"), b.hoop([(r + 1.2, z + 1.75), (r + .7, z + 1.6)], "strip")
    b.hoop([(r, z), (r, z - deep)], "house 2"), b.hoop([(r, z - deep), (.1, z - deep)], "wall")
    for q in range(16):
        a = math.radians(22.5 * q)
        o = V((math.cos(a), math.sin(a), 0))
        b.tube(o * .30 * r + (0, 0, z), o * r + (0, 0, z), .22, "rib", .42, 6)
    for f in (.30, .66):
        b.hoop([(f * r - .3, z + .2), (f * r + .3, z + .2), (f * r + .3, z - .5), (f * r - .3, z - .5)], "rib")
    for k, d in enumerate((.35, .68)):                                                                 # galleries
        b.hoop([(r, z - d * deep), (r - 3.2 - 2 * k, z - d * deep), (r - 3.2 - 2 * k, z - d * deep - .8), (r, z - d * deep - .8)], "house"), b.hoop([(r - 3.2 - 2 * k, z - d * deep - .2), (r - 3.2 - 2 * k, z - d * deep - .5)], "strip")
    for lo, hi in ((.34, .50), (.56, .72)):
        n = int(2 * math.pi * r * .5 / 1.8)
        a = 2 * np.pi * np.arange(n + 1) / n
        c = np.stack((np.cos(a), np.sin(a), 0 * a), 1)
        p = lambda k, q: c[k] * (q * r) + V((0, 0, z - deep + .3))
        k = np.arange(n) * 1.0
        b.add(np.stack((p(slice(0, -1), lo), p(slice(1, None), lo), p(slice(1, None), hi), p(slice(0, -1), hi)), 1), "offices", np.stack([np.stack((k + u, np.full(n, w)), 1) for u, w in ((0, .01), (.999, .01), (.999, .99), (0, .99))], 1))
    place(b)
    for q in range(trees):
        a, d = g.uniform(0, 360), g.choice((.15, .52, .85)) + g.uniform(-.05, .05)
        place(g.choice(TREES), frame(a, z - d * deep, r - (0 if d < .2 else 3.2 if d < .6 else 0)) @ turned(turn=g.uniform(0, 360)) @ np.diag((.6, .6, .6, 1)))
    l = Part()
    for q in range(6):
        a = math.radians(60 * q)
        l.lamp((.55 * r * math.cos(a), .55 * r * math.sin(a), z - .3 * deep), (1, .80, .54), 5200, None, 0, 2, .25), l.lamp((.45 * r * math.cos(a), .45 * r * math.sin(a), z - .75 * deep), (1, .86, .66), 4200, None, 0, 2, .2)
    place(l)


CRAFT = {}


def craft(name):
    """Small craft of the game, feet at y = 0, nose towards +z."""
    if not CRAFT:
        names = ("courier", "cutter", "yacht", "hauler_craft", "ferry", "tanker")
        g = json.load(open("assets/models/space/craft.gltf"))
        for p in taken_from("assets/models/space/craft.gltf", *names):
            v = V([q.co[:] for q in p.mesh.vertices])
            size = v.max(0) - v.min(0)
            for m in g["meshes"]:
                if m["name"] in names:
                    a = [g["accessors"][q["attributes"]["POSITION"]] for q in m["primitives"]]
                    w = V([max(x["max"][k] for x in a) - min(x["min"][k] for x in a) for k in range(3)])
                    if abs(w - size).max() < .05:
                        b = Part()
                        b.kids.append((p, turned(0, -v[:, 1].min() + .4, 0, turn=180)))
                        CRAFT[m["name"]] = b
    return CRAFT[name]


FIGHTER = []


def parked(number, base, rng):
    """Every second pad or so has a guest."""
    k = (number * 7) % 10
    if k < 5:
        place(craft(("courier", "hauler_craft", "yacht", "ferry", "cutter")[k]), base)
    elif k < 7:
        FIGHTER.append(ship()) if not FIGHTER else None
        place(FIGHTER[0], base @ turned(0, 3.9, 0))


def busy(number):
    return 1.0 if (number * 7) % 10 < 7 else .22


def freighter(x, y, z, turn=168):
    """One of 110 m in the lane, with its own lamps on its hull."""
    place(craft("tanker"), turned(x, y, z, turn=turn - 180, roll=4))
    b = Part()
    for dx, dy, dz, w in ((30, 8, 60, 90000), (34, 26, 0, 90000), (-24, 22, 40, 40000)):
        b.lamp((x + dx, y + dy, z + dz), WHITE, w, V((-dx, 8 - dy, -dz * .6)), 90, .6, 0)
    place(b)


def crew(base):
    """Our own fighter on its pad, people and wagons around it, and two stands with work lamps that light its flank."""
    place(ship(), base @ turned(0, 3.9, 2))
    figures(base @ turned(-9, 0, -8), 3, 3, 2, 2.5, "amber paint"), figures(base @ turned(12.5, 0, 4), 2, 5, 1.2, 2.5, "crate white")
    place(CARTS[1], base @ turned(-14, 0, -3, turn=35)), place(CARTS[0], base @ turned(15, 0, 14, turn=-160))
    b = Part()
    for x, z, w, power, colour in ((15.5, -15, (-11, 1.6, 12), 9500, (1, .80, .56)), (-15.5, -12, (11, 1.6, 12), 7000, (1, .80, .56)), (11, 19, (-7, 1.0, -11), 3000, WHITE)):
        with b.at(x, 0, z):
            for q in range(3):
                a = 2.1 * q
                b.tube((.7 * math.cos(a), 0, .7 * math.sin(a)), (0, 1.2, 0), .03, "iron", None, 5)
            b.tube((0, 1, 0), (0, 2.6, 0), .035, "iron", None, 6)
            with b.at(0, 2.7, 0, turn=math.degrees(math.atan2(w[0], w[2]))):
                b.boxes([(-.32, 0, 0), (.32, 0, 0)], (.26, .2, .10), "amber paint"), b.boxes([(-.32, 0, .11), (.32, 0, .11)], (.22, .16, .01), "lamp")
            b.lamp(V((0, 2.7, 0)) + V(w) / np.linalg.norm(w) * .35, colour, power, w, 95, .25, .7)
    place(b, base)
