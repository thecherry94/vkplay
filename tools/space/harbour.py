"""Kestrel's harbour: a drum 280 metres across and 560 deep with air in it, open towards +Z but for a curtain of force. Ships stand on pads all around its wall, where there is no weight and clamps hold them; bands of
light run along it; and at its far end a town turns on the wall, once in 37 seconds, so that those who live there weigh four tenths of what they would at home. Built by outposts.py.

What the rules know of it stands once more in src/game/life/docking.cpp (the guest's pad and the way there) and src/scenes/space/traffic_shown.cpp (mouth, lamps, how the town turns).
"""
from girders import *           # noqa: F401,F403

# Its own paint, darker than outside: what is seen here is what a lamp lights.
materials.update({"wall": tinted((0.21, 0.225, 0.25), 0.95), "deck": tinted((0.13, 0.135, 0.15), 0.62), "pad": tinted((0.18, 0.185, 0.20), 0.55), "grass": pictured(10, 5, (1, 1, 1)),
                  "wall lit": {**materials["hull lit"], "extensions": {"KHR_materials_emissive_strength": {"emissiveStrength": 1.6}}, "pbrMetallicRoughness": {**materials["hull lit"]["pbrMetallicRoughness"], "baseColorFactor": [0.21, 0.225, 0.25, 1]}}})
# Lines that only lead the eye: weak, or the hall looks like a drawing of itself in neon.
materials.update({"line": shine([0.86, 0.93, 1.0], 0.30), "line blue": shine([0.30, 0.62, 1], 0.45), "pane": shine([1, 0.72, 0.42], 0.75), "pane cool": shine([0.72, 0.88, 1.0], 0.55), "pane dark": {"pbrMetallicRoughness": {"baseColorFactor": [0.012, 0.014, 0.018, 1], "metallicFactor": 0, "roughnessFactor": 0.12}}, "band": shine([0.86, 0.93, 1.0], 3.2), "glow blue": shine([0.30, 0.62, 1], 1.4), "glow warm": shine([1, 0.66, 0.32], 1.8), "glow sodium": shine([1, 0.52, 0.16], 1.6)})
materials.update({"crate red": pictured(7, 10, (0.62, 0.10, 0.06)), "crate blue": pictured(7, 10, (0.07, 0.19, 0.46)), "crate yellow": pictured(7, 10, (0.72, 0.42, 0.05)), "crate green": pictured(7, 10, (0.07, 0.27, 0.15))})
X, Y, Z = np.eye(3)
V = lambda *p: np.array(p, float)
R, D = 140.0, 560.0                             # its wall, its mouth
MOUTH = (95.0, 50.0)                            # half of it
TOWN = (40.0, 162.0)                            # from where to where along the axis the town lies
ROWS = (222.0, 306.0, 390.0, 474.0)             # of pads
LAMPS = (20, 160, 200, 340)                     # degrees: where the bands of light run


def wall(degrees, z, high=0.0):
    """A place on the wall, `high` metres above it; the way up there, the way round, and the axis."""
    a = math.radians(degrees)
    o = V(math.cos(a), math.sin(a), 0)
    return o * (R - high) + z * Z, -o, V(-math.sin(a), math.cos(a), 0), Z


def disc(material, r0, r1, z, steps=72):
    """A flat ring that looks along +Z."""
    swept(material, [(r0, z), (r1, z)], 0, 2 * math.pi, steps)


def hoop(material, r, z, high, wide, steps=72, slope=0.6):
    """A rib round the wall."""
    swept(material, [(r, z - wide), (r - high, z - wide + slope), (r - high, z + wide - slope), (r, z + wide)], 0, 2 * math.pi, steps)


def tree(p, up, h):
    beam(p, p + up * h * 0.55, 0.22, "soil")
    for _ in range(3):
        leaves("leaf" if rng.random() < 0.65 else "leaf light", p + up * h * rng.uniform(0.6, 0.95) + rng.uniform(-0.22, 0.22, 3) * h, h * rng.uniform(0.2, 0.32))


def park(degrees, z, long, wide, base=0.0, trees=16):
    p, up, round_, axis = wall(degrees, z, base)
    box("wall", p + up * 0.7, round_, axis, up, (wide, long, 0.9), 0.4), box("grass", p + up * 1.7, round_, axis, up, (wide - 1.4, long - 1.4, 0.15))
    x, y = rng.uniform(-0.35, 0.35) * wide, rng.uniform(-0.35, 0.35) * long
    r = min(wide, long) * rng.uniform(0.25, 0.4)
    q = p + up * 1.9 + round_ * x + axis * y
    tube("wall", q - up * 0.4, q + up * 0.15, r + 1.4, n=20), tube("pond", q, q + up * 0.22, r, n=20)
    for s in (-1, 1):                           # ways through it, with lamps
        box("wall", p + up * 1.95 + round_ * s * wide * 0.72, round_, axis, up, (1.1, long - 1.6, 0.1))
        for k in range(3):
            c = p + up * 2 + round_ * s * wide * 0.72 + axis * (k - 1) * long * 0.6
            beam(c, c + up * 3.4, 0.10), box("glow warm", c + up * 3.5, round_, axis, up, (0.5, 0.5, 0.16))
    for _ in range(trees):
        a, b = rng.uniform(-0.92, 0.92) * wide, rng.uniform(-0.92, 0.92) * long
        if (a - x) ** 2 + (b - y) ** 2 > (r + 2.4) ** 2 and abs(abs(a) - 0.72 * wide) > 1.8:
            tree(p + up * 1.8 + round_ * a + axis * b, up, rng.uniform(4, 8.5))


def dress(p, up, round_, axis, w, l, h, first):
    """What makes a storey out of a box, w and l half as wide as it is: pillars, ledges, fins, pipes, a balcony, things that hang on its wall; for the lowest a door with a roof over it. Rolled with dice of their own (OWN in girders.py)."""
    at = lambda x, y, z: p + axis * x + up * y + round_ * z
    for a in (-1, 1):
        for b in (-1, 1):
            box("steel", at(a * l, h / 2, b * w), axis, up, round_, (0.32, h / 2, 0.32))
    for y in np.arange(3.1, h - 0.8, 3.1):
        box("wall", at(0, y, 0), axis, up, round_, (l + 0.28, 0.11, w + 0.28))
    for b in (-1, 1):
        for x in np.arange(-l + 1.6, l - 1.2, OWN.choice([1.7, 2.4, 3.3])):
            box("steel", at(x, h / 2, b * (w + 0.14)), axis, up, round_, (0.07, h / 2 - 0.2, 0.16))
        if OWN.random() < 0.55:                 # pipes, up to the roof
            x = OWN.uniform(-0.7, 0.7) * l
            for q in range(OWN.integers(1, 4)):
                tube("steel", at(x + 0.42 * q, 0, b * (w + 0.36)), at(x + 0.42 * q, h + 0.5, b * (w + 0.36)), 0.15, n=6)
        for _ in range(OWN.integers(0, 4)):     # what cools it
            x, y = OWN.uniform(-0.8, 0.8) * l, OWN.uniform(0.25, 0.9) * h
            box(OWN.choice(["wall", "deck", "steel"]), at(x, y, b * (w + 0.45)), axis, up, round_, (0.55, 0.38, 0.35))
    # Windows, storey by storey. Who is in there has his lamp on, in one colour for all of his rooms; next door nobody is at home.
    for face, half, deep, along, look in ((1, l, w, axis, round_), (-1, l, w, axis, round_), (1, w, l, round_, axis), (-1, w, l, round_, axis)):
        out = look * face
        right = np.cross(up, out)
        for y in np.arange(1.55, h - 0.7, 3.1):
            x, kind, left = -half + 0.7, "pane dark", 0
            while x < half - 1.3:
                if left == 0:
                    kind, left = ("pane", "pane", "pane cool", "pane dark", "pane dark")[OWN.integers(5)], OWN.integers(1, 5)
                wide = 1.15
                c = p + up * y + out * (deep + 0.05) + right * (x + wide / 2)
                a, b = right * wide / 2 * 0.86, up * 0.72
                quad(kind, c - a - b, c + a - b, c + a + b, c - a + b)
                x, left = x + wide + 0.12, left - 1
    if h > 6 and OWN.random() < 0.6:            # a balcony with its rail
        b, y, half = OWN.choice([-1, 1]), 3.1 * OWN.integers(1, max(2, int(h / 3.1))), l * OWN.uniform(0.35, 0.8)
        box("wall", at(0, y, b * (w + 0.9)), axis, up, round_, (half, 0.12, 0.85))
        box("steel", at(0, y + 1.15, b * (w + 1.7)), axis, up, round_, (half, 0.04, 0.04)), box("steel", at(0, y + 0.65, b * (w + 1.7)), axis, up, round_, (half, 0.03, 0.03))
        for x in np.arange(-half, half + 0.1, half / 3):
            box("steel", at(x, y + 0.6, b * (w + 1.7)), axis, up, round_, (0.04, 0.6, 0.04))
    if first:
        b = OWN.choice([-1, 1])
        box("wall", at(0, 0.35, 0), axis, up, round_, (l + 0.55, 0.4, w + 0.55), 0.1)
        box("deck", at(0, 3.0, b * (w + 1.2)), axis, up, round_, (2.0, 0.14, 1.2)), box("glow warm", at(0, 2.83, b * (w + 1.2)), axis, up, round_, (1.6, 0.05, 0.12)), box("deck", at(0, 1.6, b * (w + 0.12)), axis, up, round_, (1.3, 1.3, 0.12))
        if OWN.random() < 0.3:                  # a blade of light: a bar, a shop, a line that has its office here
            box(OWN.choice(["glow blue", "glow sodium", "glow warm", "line"]), at(OWN.choice([-1, 1]) * (l + 0.9), h * 0.62, b * w * 0.6), axis, up, round_, (0.75, h * 0.26, 0.13))


def roof(p, up, round_, axis, w, l):
    """A wall round its edge, a hut for the lift, ducts, fans, a tank."""
    at = lambda x, y, z: p + axis * x + up * y + round_ * z
    for q in (-1, 1):
        box("wall", at(0, 0.5, q * (w - 0.1)), axis, up, round_, (l, 0.55, 0.12)), box("wall", at(q * (l - 0.1), 0.5, 0), axis, up, round_, (0.12, 0.55, w))
    x, z = OWN.uniform(-0.4, 0.4) * l, OWN.uniform(-0.4, 0.4) * w
    box("wall", at(x, 1.3, z), axis, up, round_, (min(1.5, 0.4 * l), 1.3, min(1.3, 0.4 * w)), 0.08)
    for _ in range(OWN.integers(1, 4)):
        q = at(OWN.uniform(-0.75, 0.75) * l, 0, OWN.uniform(-0.75, 0.75) * w)
        box("steel", q + up * 0.55, axis, up, round_, (0.7, 0.5, 0.7), 0.06), tube("deck", q + up * 1.05, q + up * 1.2, 0.52, n=12)
    a = at(-0.7 * l, 0.5, OWN.uniform(-0.6, 0.6) * w)
    tube("steel", a, a + axis * 1.4 * l, 0.24, n=8)


def house(p, up, round_, axis, w, l, h):
    """One storey on the other, narrower above, windows all round, something on the roof."""
    done = 0.0
    while done < h - 2:
        part = min(h - done, rng.uniform(5, 10))
        box("wall lit" if rng.random() < 0.85 else "wall", p + up * (done + part / 2), axis, up, round_, (l, part / 2, w), 0.35)
        box("steel", p + up * (done + part), axis, up, round_, (l + 0.35, 0.22, w + 0.35))
        with own_dice():
            dress(p + up * done, up, round_, axis, w, l, part, done == 0)
        last = (w, l)
        done += part
        w, l = w * rng.uniform(0.72, 1.0), l * rng.uniform(0.72, 1.0)
    small_things(p + up * done, up, round_, axis, 0.6 * w, 0.6 * l, 3, (0.8, 3.5))
    with own_dice():
        roof(p + up * (done + 0.2), up, round_, axis, *last)
    if rng.random() < 0.3:
        beam(p + up * done, p + up * (done + rng.uniform(4, 9)), 0.12), box("glow red", p + up * (done + 4), axis, round_, up, (0.25, 0.25, 0.25))


def pad(degrees, z, number, wide=25.0, long=35.0, light="glow blue"):
    """A place for a ship: a deck on the wall with lights, a number that stands in the air, a wall against fire, somebody who watches. Its top is 7 metres above the wall."""
    p, up, round_, axis = wall(degrees, z)
    box("deck", p + up * 3.0, round_, axis, up, (wide + 2, long + 2, 3.2), 1.4), box("pad", p + up * 6.5, round_, axis, up, (wide, long, 0.5), 0.3)
    top = p + up * 7.0
    for s in (-1, 1):
        box(light, top + round_ * s * (wide - 1.2), round_, axis, up, (0.28, long - 3, 0.10)), box("paint", top + round_ * s * (wide - 3.4), round_, axis, up, (0.8, long - 3, 0.05))
        for k in range(5):                      # lamps on short legs along the edge
            c = top + round_ * s * (wide + 0.6) + axis * (k - 2) * long * 0.45
            box("steel", c + up * 0.5, round_, axis, up, (0.35, 0.35, 0.8)), box("glow sodium" if k % 2 else light, c + up * 1.4, round_, axis, up, (0.45, 0.45, 0.2))
        for t in (-1, 1):                       # a clamp at each corner
            c = top + round_ * s * wide * 0.52 + axis * t * long * 0.42
            box("cargo yellow", c + up * 0.8, round_, axis, up, (1.2, 2.2, 0.8), 0.3), beam(c + up * 1.2, c - round_ * s * 3.2 + up * 3.0, 0.35)
    for k in range(20):
        a, b = 2 * math.pi * k / 20, 2 * math.pi * (k + 0.6) / 20
        beam(top + 11 * (math.cos(a) * round_ + math.sin(a) * axis) + 0.1 * up, top + 11 * (math.cos(b) * round_ + math.sin(b) * axis) + 0.1 * up, 0.16, light)
    text_on(number, top + axis * 24 + 0.02 * up, round_ * -1 if np.dot(np.cross(round_, -axis), up) < 0 else round_, -axis, up, 1.5, "hull", flat=True)
    text_on(number, top + axis * (long + 1) + round_ * (wide - 9) + up * 13, np.cross(up, axis), up, axis, 1.15, "glow sodium")
    with own_dice():
        for q in (-1, 1):                           # the board has a frame, and a second post
            board = top + axis * (long + 0.4) + round_ * (wide - 9) + up * 13
            box("steel", board + up * q * 5.5, round_, up, axis, (8.6, 0.22, 0.5)), box("steel", board + round_ * q * 8.4, round_, up, axis, (0.22, 5.6, 0.5)), beam(board + round_ * q * 5 - up * 13, board + round_ * q * 5 - up * 5.4, 0.28)
    box("deck", top + axis * (long + 0.4) + round_ * (wide - 9) + up * 13, round_, up, axis, (8.2, 5.4, 0.2)), beam(top + axis * (long + 0.4) + round_ * (wide - 9), top + axis * (long + 0.4) + round_ * (wide - 9) + up * 8, 0.35)
    text_on(number, top + axis * (long - 0.2) + round_ * (wide - 9) + up * 13, -np.cross(up, axis), up, -axis, 1.15, "glow sodium")
    # Against the fire of those who leave, behind it: three leaning plates.
    for k in (-1, 0, 1):
        box("paint" if k else "wall", top - axis * (long - 1) + round_ * k * 15 + up * 3.4, round_, unit(up - 0.45 * axis), unit(axis + 0.45 * up), (6.8, 3.6, 0.35), 0.2)
        beam(top - axis * (long + 2) + round_ * k * 15, top - axis * (long - 0.4) + round_ * k * 15 + up * 5.4, 0.35)
    # Whoever clears ships for leaving sits beside it.
    s = 1 if degrees % 360 < 90 or degrees % 360 > 270 else -1
    c = p + round_ * s * (wide + 7) - axis * 22
    box("wall", c + up * 5, round_, axis, up, (3.6, 6, 5.2), 0.5), box("wall lit", c + up * 12.4, axis, up, round_, (7.2, 2.6, 4.6), 0.5), box("glow warm", c + up * 15.4, round_, axis, up, (2.0, 4.0, 0.15))
    containers(p + round_ * -s * (wide + 7.2) + axis * rng.uniform(-20, 12) + up * 0.5, axis, up, round_, (3, 3, 2), 0.7, crates=True)
    small_things(p + round_ * s * (wide + 7), up, axis, round_, 24, 3, 6, (1, 5))


def depot(degrees, z, long, wide):
    """What a port needs on the rest of its wall: goods, tanks, a crane, houses."""
    p, up, round_, axis = wall(degrees, z)
    box("deck", p + up * 0.8, round_, axis, up, (wide, long, 1.0), 0.4)
    kind = rng.choice(["goods", "tanks", "houses", "works"])
    if kind == "goods":
        for s in (-1, 1):
            containers(p + up * 1.8 + round_ * s * wide * 0.5, axis, up, round_, (max(2, int(long / 7.5)), 4, max(1, int(wide / 6))), 0.8, crates=True)
        for t in (-1, 1):
            c = p + axis * t * long * 0.4
            for s in (-1, 1):
                lattice(c + round_ * s * wide * 0.92 + up * 2, c + round_ * s * wide * 0.92 + up * 27, 1.3, 7, 0.28, up=axis)
            lattice(c - round_ * wide * 0.95 + up * 27, c + round_ * wide * 0.95 + up * 27, 1.6, 9, 0.32, up=axis)
            box("cargo yellow", c + up * 25 + round_ * rng.uniform(-0.5, 0.5) * wide, round_, axis, up, (3, 2.4, 1.6), 0.3)
            box("glow sodium", c + up * 25.2, round_, axis, up, (wide * 0.7, 0.25, 0.2))
    elif kind == "tanks":
        for a in np.arange(-long + 8, long - 6, 15):
            for b in (-0.5, 0.5) if wide > 15 else (0,):
                c, r = p + axis * a + round_ * b * wide, rng.uniform(4.6, 6.4)
                h = rng.uniform(7, 15)
                tube("white" if rng.random() < 0.6 else "rust", c + up * 1.5, c + up * h, r, n=20), ball("white", c + up * h, r, 12, 0.5), tube("paint", c + up * (h - 1.6), c + up * (h - 0.6), r + 0.12, n=20, caps=False)
                box("glow red", c + up * (h + r * 0.5 + 0.3), axis, round_, up, (0.3, 0.3, 0.3))
        for s in (-0.9, 0.0, 0.9):
            tube("steel", p + axis * -long + up * 2.6 + round_ * s * wide, p + axis * long + up * 2.6 + round_ * s * wide, 0.6, n=8)
    elif kind == "houses":
        for a in np.arange(-long + 9, long - 6, 19):
            for b in (-0.52, 0.52) if wide > 15 else (0,):
                house(p + axis * a + round_ * b * wide + up * 1.6, up, round_, axis, rng.uniform(5, 8), rng.uniform(5.5, 8.5), rng.uniform(8, 24))
        box("glow warm", p + up * 1.95, round_, axis, up, (0.35, long - 2, 0.12))
    else:
        box("machine", p + up * 5, round_, axis, up, (wide * 0.7, long * 0.45, 4.5), 1), small_things(p + up * 9.5, up, axis, round_, long * 0.4, wide * 0.6, 12, (2, 8)), small_things(p + up * 1.8, up, axis, round_, long * 0.9, wide * 0.9, 16, (1, 6))
        for k in range(3):
            tube("rust", p + axis * (k - 1) * 11 + up * 9, p + axis * (k - 1) * 11 + up * rng.uniform(16, 26), 1.8, 1.4, n=14)


def plates(z0, z1):
    """The wall itself: `armour` of girders.py in our paint."""
    before = {k: len(v["p"]) for k, v in parts.items()}
    armour(z0, z1, R, 72, 0.10, 1.4, inside=True)
    for old, new in (("hull", "wall"), ("hull lit", "wall lit"), ("dark", "deck"), ("paint", "wall")):
        if old not in parts:
            continue
        have, many = parts[old], before.get(old, 0)
        for p, n, t, uv, i in list(zip(have["p"], have["n"], have["t"], have["uv"], have["i"]))[many:]:
            put(new, p, n, t, uv, i - i.min())
        for k in ("p", "n", "t", "uv", "i"):
            del have[k][many:]
        have["count"] = sum(len(p) for p in have["p"])


def cap(z, way, material):
    """The wall at the mouth, around the opening, in strips; way: 1 looks out, -1 looks in."""
    edge = R + 10
    for x0 in np.arange(-edge, edge - 0.1, edge / 16):
        x1 = x0 + edge / 16
        m = (x0 + x1) / 2
        low = MOUTH[1] if abs(m) < MOUTH[0] else 0.0
        h0, h1 = math.sqrt(max(edge ** 2 - x0 ** 2, 0)), math.sqrt(max(edge ** 2 - x1 ** 2, 0))
        for s in (-1, 1):
            if max(h0, h1) - low < 0.5:
                continue
            a, b, c, d = V(x0, s * low, z), V(x1, s * low, z), V(x1, s * max(h1, low), z), V(x0, s * max(h0, low), z)
            if h0 - low < 0.5:                  # at the rim it is a triangle
                d = (a + c) / 2
            if h1 - low < 0.5:
                c = (b + d) / 2
            quad(material if (int(x0 / 20) + (s > 0)) % 3 else material.replace(" lit", ""), *((a, b, c, d) if s * way > 0 else (b, a, d, c)))


def harbour(docks, pier, sign, beacon, farm_drum, solar_wing):
    W, H = MOUTH
    # ---- Outside: a drum in plates, girded, with houses and pipes.
    tube("dark", V(0, 0, -14), V(0, 0, D), R + 9, n=60, caps=False), armour(-10, D - 4, R + 9, 60, 0.38, 3.4)
    for z in (-6, 100, 206, 312, 418, 524):
        swept("steel", [(R + 8, z + 5), (R + 17, z + 3.6), (R + 17, z - 3.6), (R + 8, z - 5)], 0, 2 * math.pi, 60)
        for k in range(20):
            o = V(math.cos(k * math.pi / 10), math.sin(k * math.pi / 10), 0)
            box("light white" if k % 5 == 0 else "light warm", o * (R + 17.3) + z * Z, np.cross(Z, o), Z, o, (1.3, 0.5, 0.2))
    for k in range(26):
        o = V(math.cos(k * 0.2417 + 0.1), math.sin(k * 0.2417 + 0.1), 0)
        small_things(o * (R + 12) + rng.uniform(30, D - 40) * Z, o, Z, np.cross(Z, o), 20, 8, 5, (2, 9))
    swept("hull", [(R + 9.5, -14), (R + 9.5 - 60, -30)][::-1], 0, 2 * math.pi, 60), swept("dark", [(60, -30), (R - 50, -30)], 0, 2 * math.pi, 48)

    # ---- The mouth: a wall with an opening, a frame that carries the curtain, stripes, lamps, the name.
    cap(D + 5, 1, "hull lit"), cap(D - 1, -1, "wall lit")
    swept("steel", [(R + 9, D + 6), (R + 14, D + 5), (R + 14, D - 5), (R + 9, D - 6)], 0, 2 * math.pi, 60)
    for s in (-1, 1):
        box("steel", V(s * (W + 5), 0, D + 3), X, Y, Z, (6, H + 11, 8), 2.0), box("steel", V(0, s * (H + 5), D + 3), X, Y, Z, (W + 2, 6, 8), 2.0)
        for z in (D + 3, D - 7):
            box("light blue", V(s * (W - 1.2), 0, z), X, Y, Z, (0.5, H - 2, 1.2)), box("light blue", V(0, s * (H - 1.2), z), X, Y, Z, (W - 2, 0.5, 1.2))
        for k in range(9):
            for z, way in ((D + 11.1, 1), (D - 5.1, -1)):
                box("paint" if k % 2 else "dark", V((k - 4) * 21, s * (H + 6), z), X, Y, Z, (10.4, 3.4, 0.3))
        for y in (-1, 1):
            box("light red", V(s * (W + 10), y * (H + 10), D + 11), X, Y, Z, (1.8, 1.8, 0.8), 0.2)
        for k in range(5):                      # lamps that light the wall around it
            box("light white", V((k - 2) * 38, s * (H + 13), D + 9), X, Y, Z, (4, 0.6, 0.6))
    sign("KESTREL", V(0, H + 38, D + 8), Z, 3.6)

    # ---- Inside: the wall, ribs, bands of light.
    tube("deck", V(0, 0, 0), V(0, 0, D - 1), R, n=72, caps=False, inside=True)
    plates(TOWN[1] + 6, D - 3)
    ribs = [TOWN[1] + 12, 264, 348, 432, 516]
    for z in ribs:
        hoop("steel", R, z, 7.5, 2.0), hoop("paint", R, z, 7.7, 0.5, 72, 0.1)
        for k in range(36):
            p, up, round_, axis = wall(10 * k + 5, z, 7.8)
            box("glow warm" if k % 3 else "glow sodium", p, round_, axis, up, (0.9, 0.35, 0.14))
    for degrees in LAMPS:
        for z in np.arange(TOWN[1] + 24, D - 14, 27):
            p, up, round_, axis = wall(degrees, z, 12)
            box("band", p, round_, axis, up, (1.1, 12.2, 0.5)), box("steel", p - up * 0.9, round_, axis, up, (1.7, 13.2, 0.45), 0.2)
            for t in (-1, 1):
                beam(p - up * 1.2 + axis * t * 9, p - up * 12 + axis * t * 9 + round_ * 3, 0.3), beam(p - up * 1.2 + axis * t * 9, p - up * 12 + axis * t * 9 - round_ * 3, 0.3)

    # ---- Pads on both sides. The deeper, the nearer to the middle is the lane in which one leaves: so everybody has a way out of his own.
    number = 1
    for k, z in enumerate(ROWS[::-1]):
        for degrees in (320, 0, 40, 140, 180, 220):
            number += 1
            pad(degrees, z, f"{number:02}", light="glow blue" if number % 3 else "glow sodium")
            at, up, _, _ = wall(degrees, z, 14.5)
            lift = (47.5, 63.5, 79.5, 95.5)[k] if degrees % 180 == 0 else (72.0, 83.0, 94.0, 105.0)[k]
            docks.append((at, Z, 64, 2 * (D - z) + 120, lift, *up))
    # The guest's, below, with a wide street of lights that leads to it.
    pad(270, 250, "01", 24, 32, "glow blue")
    for z in np.arange(300, D - 12, 17):
        for s in (-1, 1):
            p, up, round_, axis = wall(270 + s * 6.2, z, 1.6)
            box("glow blue", p, round_, axis, up, (0.4, 3.4, 0.2))
    # What lies between: below and above, where nobody lands.
    cells = [270 + a for a in (-20.5, 20.5)] + [90 + a for a in (-20.5, 0, 20.5)]
    for k, z in enumerate(ROWS):
        for i, degrees in enumerate(cells):
            if (i + k) % 3 == 0:
                park(degrees, z, 34, 19)
            else:
                depot(degrees, z, 34, 19)
    for z in (366, 452):
        park(270, z, 26, 11.5, trees=9)

    # ---- The wall at its end: rings in rings, each a step deeper, with windows, and in the middle the lounge of the port.
    steps = [(R, 114, 30), (114, 88, 18), (88, 60, 6), (60, 30, -8), (30, 0.5, -20)]
    for i, (outer, inner, z) in enumerate(steps):
        disc("wall lit" if i % 2 == 0 else "wall", inner, outer, z)
        if i + 1 < len(steps):
            swept("wall lit", [(inner, steps[i + 1][2]), (inner, z)], 0, 2 * math.pi, 72)
        swept("line blue" if i % 2 else "line", [(inner + 1.0, z + 0.4), (inner + 2.0, z + 0.4)], 0, 2 * math.pi, 72)
        for k in range(12 if i < 3 else 6):
            a = 2 * math.pi * (k + 0.5 * (i % 2)) / (12 if i < 3 else 6)
            o, l = V(math.cos(a), math.sin(a), 0), V(-math.sin(a), math.cos(a), 0)
            box("steel", o * (outer + inner) / 2 + (z + 1.2) * Z, o, l, Z, ((outer - inner) / 2 - 0.4, 1.0, 1.8), 0.3)
            if i < 4:
                house(o * (outer + inner) / 2 + l * 9 + z * Z, Z, l, o, 5.5, (outer - inner) * 0.33, rng.uniform(5, 12)), small_things(o * (outer + inner) / 2 - l * 8 + z * Z, Z, l, o, 5, 8, 5, (1, 6))
    tube("glass green", V(0, 0, -19.6), V(0, 0, -17), 26, n=40), tube("glow warm", V(0, 0, -17), V(0, 0, -16.4), 9, n=32), ball("glass green", V(0, 0, -17), 8, 16)
    sign("KESTREL", V(0, 74, 26), Z, 1.7)

    # ---- Behind it: the block with all that drives it, and the neck that holds it before the hub.
    box("hull", V(0, 0, -68), X, Y, Z, (88, 52, 44), 6), box("dark", V(0, 0, -118), X, Y, Z, (62, 40, 14), 4)
    for s in (-1, 1):
        for y in (-34, -11, 12, 35):
            box("hull lit", V(s * 89, y, -68), Z, Y, s * X, (38, 9, 2.4), 0.6)
        small_things(V(0, s * 52, -68), s * Y, X, Z, 74, 34, 40, (2, 12)), small_things(V(s * 91, 0, -68), s * X, Y, Z, 40, 34, 20, (1, 6))
    tube("steel", V(0, 0, -132), V(0, 0, -212), 38, 72, n=48), tube("paint", V(0, 0, -206), V(0, 0, -212), 74, n=48)
    for k in range(12):
        o = V(math.cos(k * math.pi / 6), math.sin(k * math.pi / 6), 0)
        beam(o * 58 - 128 * Z, o * 78 - 208 * Z, 1.4), beam(o * 60 - 100 * Z, o * 118 - 24 * Z, 1.6)
    # Farms at its four edges, and cells far out on both sides.
    for x in (-1, 1):
        for y in (-1, 1):
            a = V(x * 138, y * 138, 60)
            farm_drum(a, a + 236 * Z, 30)
            for z in (90, 180, 270):
                beam(V(x * 100, y * 100, z), V(x * 118, y * 118, z), 2.0)
        solar_wing(V(x * 112, 0, -68), x * X, unit(0.97 * Y + 0.24 * Z), 610, 62), lattice(V(x * 88, 0, -68), V(x * 114, 0, -68), 8, 4, 0.8, up=Y)
    # The long ones moor outside.
    for s in (-1, 1):
        for z in (150, 330, 500):               # nobody leaves straight up: he would have no heading
            for y in (-36, 36):
                pier(V(s * (R + 7), y, z), s * X, 50, 175, clear=1250)             # past the end of the wings of cells
    beacon(V(0, R + 30, D - 20)), beacon(V(0, -R - 30, D - 20))


def harbour_town():
    """What turns: a street of houses, parks and ponds round the wall, with the sky full of ships."""
    z0, z1 = TOWN
    middle = (z0 + z1) / 2
    swept("deck", [(R - 2, z0), (R - 2, z1)], 0, 2 * math.pi, 72)
    for z, way in ((z0, 1), (z1, -1)):          # its rims, with a rail of light
        swept("wall lit", [(R - 12, z), (R - 1, z)][::way], 0, 2 * math.pi, 72), swept("wall lit", [(R - 12, z + 2.4 * way), (R - 1, z + 2.4 * way)][::-way], 0, 2 * math.pi, 72)
        a, b = sorted((z, z + 2.4 * way))
        swept("line", [(R - 12, a), (R - 12, b)], 0, 2 * math.pi, 72)
    for z in (middle - 1.8, middle + 1.8):
        swept("glow warm", [(R - 2.3, z - 0.2), (R - 2.3, z + 0.2)], 0, 2 * math.pi, 72)
    for k in range(24):
        degrees = 15 * k
        for s in (-1, 1):
            z = middle + s * 32
            if (k * 7 + (s > 0) * 3) % 5 < 2:
                park(degrees, z, 25, 14.5, 2.2, 12)
                continue
            p, up, round_, axis = wall(degrees, z, 2.0)
            box("deck", p + up * 0.3, round_, axis, up, (15.5, 25, 0.4))
            for a in (-14, 4, 17):
                for b in (-8, 8):
                    if rng.random() < 0.86:
                        house(p + up * 0.6 + axis * a + round_ * b, up, round_, axis, rng.uniform(4, 6.4), rng.uniform(4.5, 7), rng.uniform(6, 13 + 9 * rng.random()))
        p, up, round_, axis = wall(degrees + 7.5, middle, 2.2)       # a lamp in the street
        beam(p, p + up * 6, 0.15), box("glow warm", p + up * 6.1, axis, round_, up, (2.4, 0.4, 0.15))
    for k in range(0, 24, 3):                   # bridges over the street
        p, up, round_, axis = wall(15 * k + 7.5, middle, 11)
        box("steel", p, axis, round_, up, (12, 1.2, 0.35)), box("wall lit", p + up * 1.8, axis, up, round_, (10, 1.4, 1.0), 0.2)


def harbour_solid():
    """Never seen: whoever flies into the town meets this instead, since houses that turn cannot be measured."""
    z0, z1 = TOWN
    swept("deck", [(R - 24, z0), (R - 24, z1)], 0, 2 * math.pi, 48), swept("deck", [(R - 24, z0), (R, z0)][::-1], 0, 2 * math.pi, 48), swept("deck", [(R - 24, z1), (R, z1)], 0, 2 * math.pi, 48)
