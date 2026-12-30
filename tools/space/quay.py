"""The quay above Kestrel's harbour, for ships that find no room in there: a girder with a deck along the ship, arms that hold it, a tube with windows for whoever goes on board, a tower with somebody in it, masts with lamps, and
the long strut with a lift that ties all of it to the drum of the harbour. Built by outposts.py.

Its own frame: the middle of the ship that lies there, which looks along +x; y is up, and +z leads away from the station. The harbour's axis lies 340 metres below, and its mouth 270 metres in front (kQuayAt in src/game/life/docking.h):
inside the ball around Kestrel that all ways of others avoid.
The ship is that of tools/space/corvettes.py: 150 metres, its head as far as 15 metres to the side at x = 50, its body 12, its engines 31 at x = -26 to -75.
"""
from girders import *           # noqa: F401,F403

X, Y, Z = np.eye(3)
V = lambda *p: np.array(p, float)
DECK = -58.0                                    # z of the middle of the girder
materials.setdefault("machine", {"pbrMetallicRoughness": {**hull, "baseColorFactor": [0.92, 0.52, 0.08, 1], "roughnessFactor": 0.95}, **more})


def rail(a, b, high=1.1):
    a, b = V(*a), V(*b)
    n = max(1, int(np.linalg.norm(b - a) / 3))
    for h in (0.55, high):
        beam(a + Y * h, b + Y * h, 0.05)
    for k in range(n + 1):
        p = a + (b - a) * k / n
        beam(p, p + Y * high, 0.05)


def quay():
    top = 1.0                                   # the deck, a little above the middle of the ship
    lattice(V(-98, top - 9.5, DECK), V(98, top - 9.5, DECK), 7.5, 16, 0.55, up=(0, 1, 0))
    box("hull", V(0, top - 0.7, DECK), X, Z, Y, (99, 9.0, 0.7), 0.3)
    for s in (-1, 1):
        rail((-98, top, DECK + s * 8.6), (98, top, DECK + s * 8.6))
        box("band", V(0, top - 0.7, DECK + s * 9.08), X, Y, Z, (98, 0.18, 0.06))
        box("machine", V(0, top + 0.05, DECK + s * 7.4), X, Z, Y, (97, 0.18, 0.06))
        box("dark", V(s * 99.5, top - 6, DECK), Z, Y, X, (9.5, 6.5, 1.2), 0.6), box("light red", V(s * 100.9, top + 1.4, DECK), X, Y, Z, (0.3, 0.5, 0.5))
    for k in range(12):                         # what hangs in the girder: tanks and pipes
        x = -88 + 16 * k
        if k % 3 == 0:
            tube("hull", V(x - 6, top - 9.5, DECK), V(x + 6, top - 9.5, DECK), 3.6, n=28), tube("machine", V(x - 1, top - 9.5, DECK), V(x + 1, top - 9.5, DECK), 3.75, n=28)
        else:
            box("dark", V(x, top - 5.4, DECK + 2.5), X, Y, Z, (4.5, 2.4, 3.2), 0.4)
    for y, z in ((-3.4, 6.2), (-4.4, 6.2), (-3.4, -6.2)):
        tube("steel", V(-97, top + y, DECK + z), V(97, top + y, DECK + z), 0.35, n=10)
    # Arms: a beam that slides, a joint, and a head with rubber that lies against the hull.
    for x, reach, y in ((56, -17.5, -0.5), (18, -14.8, 0.0), (-52, -36.0, 0.0)):
        a, b = V(x, top - 4.5, DECK + 7), V(x, y, reach - 3.2)
        lattice(a, b + (a - b) * 0.36, 2.1, 4, 0.28, up=(0, 1, 0)), box("machine", b + (a - b) * 0.24, X, Y, unit(b - a), (1.5, 1.5, np.linalg.norm(b - a) * 0.26), 0.3)
        tube("steel", b - X * 2.4, b + X * 2.4, 1.3, n=20), box("dark", V(x, y, reach - 1.6), X, Y, Z, (4.8, 2.6, 0.9), 0.4), box("rubber" if "rubber" in materials else "dark", V(x, y, reach - 0.4), X, Y, Z, (4.4, 2.2, 0.35), 0.2)
        for s in (-1, 1):
            beam(a + X * 2.2 * s + Y * 3, b + X * 1.6 * s, 0.32, "dark"), box("light warm", V(x + s * 5.0, y + 2.9, reach - 1.7), X, Y, Z, (0.25, 0.25, 0.25))
    # The way on board: a tube with windows, and a cuff that has gone to the ship's side.
    a, b = V(-6, top + 2.4, DECK + 8), V(-6, 1.6, -15.5)
    way = unit(b - a)
    box("hull", (a + b) / 2, X, np.cross(way, X), way, (2.0, 1.9, np.linalg.norm(b - a) / 2), 0.5)
    for k in range(9):
        p = a + (b - a) * (k + 0.7) / 9.6
        for s in (-1, 1):
            box("light warm", p + X * 2.02 * s + Y * 0.3, way, Y, X, (1.3, 0.5, 0.05))
        box("dark", p + way * 1.9, X, np.cross(way, X), way, (2.25, 2.15, 0.18))
    box("dark", b + way * 0.9, X, np.cross(way, X), way, (2.8, 2.6, 0.9), 0.4), box("hull", a - way * 1 + Y * 0.2, X, Y, Z, (4.4, 3.0, 4.0), 0.6)
    # The tower: somebody looks after all of this.
    t = V(-34, top, DECK - 1)
    box("hull", t + Y * 5, X, Y, Z, (7, 5, 5.5), 0.8), box("hull lit", t + Y * 12.6, X, Y, Z, (8.4, 2.4, 6.6), 0.6), box("dark", t + Y * 15.4, X, Y, Z, (9, 0.5, 7.2), 0.2)
    for s in (-1, 1):
        box("light warm", t + V(0, 13.0, s * 6.68), X, Y, Z, (7.2, 0.8, 0.05)), box("light warm", t + V(s * 8.48, 13.0, 0), Z, Y, X, (5.4, 0.8, 0.05))
    beam(t + V(3, 16, 0), t + V(3, 29, 0), 0.22), beam(t + V(-4, 16, 2), t + V(-4, 23, 2), 0.15), box("light red", t + V(3, 29.4, 0), X, Y, Z, (0.35, 0.35, 0.35)), tube("steel", t + V(-4, 23, 2), t + V(-4.6, 24, 3.6), 0.2, 1.9, n=20)
    text_on("QUAY 1", V(38, top + 7.4, DECK + 1.0), X, Y, Z, 1.15, "light white"), box("dark", V(38, top + 7.4, DECK + 0.2), X, Y, Z, (24, 5.6, 0.3), 0.2)
    for x in (18, 38, 58):
        beam(V(x, top, DECK), V(x, top + 2.2, DECK), 0.4)
    # Masts with lamps that look at the ship.
    for x in (-86, -14, 78):
        beam(V(x, top, DECK - 5), V(x, top + 25, DECK - 5), 0.5), beam(V(x, top + 25, DECK - 5), V(x, top + 27, DECK + 4), 0.3)
        box("dark", V(x, top + 27, DECK + 5), X, Y, unit(V(0, -0.45, 1)), (4.2, 1.3, 0.5), 0.2), box("light white", V(x, top + 26.75, DECK + 5.55), X, Y, unit(V(0, -0.45, 1)), (3.8, 1.0, 0.06))
    for k, (x, m) in enumerate(((8, "cargo blue"), (14.5, "cargo red"), (70, "cargo yellow"), (76.5, "cargo blue"), (70, "cargo green"), (-62, "cargo red"), (-68.5, "cargo yellow"))):
        box(m, V(x, top + 1.35 + (2.7 if k == 4 else 0), DECK - 4.5), X, Y, Z, (3.0, 1.3, 1.25), 0.1)
    small_things(V(-75, top, DECK), Y, X, Z, 9, 5, 8, (0.5, 2.2)), small_things(V(88, top, DECK), Y, X, Z, 6, 5, 7, (0.5, 2.2))
    # Two buoys with lamps on the open side, or one would only see its outline from there. A ship that comes in passes between them and the quay.
    for x in (-58, 58):
        p = V(x, 32, 118)
        look = unit(V(0, 0, 0) - p + X * x * 0.8)
        side = unit(np.cross(look, Y))
        up = np.cross(side, look)
        tube("hull", p - look * 5, p, 2.2, 3.0, n=24), box("dark", p + look * 0.6, side, up, look, (5.2, 3.4, 0.7), 0.3), box("light white", p + look * 1.35, side, up, look, (4.7, 2.9, 0.06))
        for s in (-1, 1):
            box("radiator" if "radiator" in materials else "dark", p - look * 3 + side * 7 * s, side, up, look, (4.0, 0.12, 2.0)), beam(p - look * 3, p - look * 3 + side * 4 * s, 0.25)
        box("light red", p - look * 5.3, side, up, look, (0.3, 0.3, 0.3))
    # The strut down to the harbour, and a cabin that is on its way up.
    a, b = V(-34, top - 17, DECK), V(-34, -186, -12)
    lattice(a, b, 5.0, 16, 0.5, up=(1, 0, 0))
    box("hull", a + V(0, 2, 0), X, Y, Z, (9, 5, 9), 1.0), box("hull", b + V(0, 0, 0), X, Y, Z, (13, 6, 13), 1.5)
    way = unit(b - a)
    n = np.cross(way, X)
    for s in (-1, 1):
        beam(a + n * 5.9 + X * 1.7 * s, b + n * 5.9 + X * 1.7 * s, 0.22, "dark")
    c = a + (b - a) * 0.31 + n * 8.6
    box("hull lit", c, X, n, way, (3.4, 2.4, 5.0), 0.7), box("light warm", c + X * 3.42, way, n, X, (4.0, 0.7, 0.05)), box("light warm", c - X * 3.42, way, n, X, (4.0, 0.7, 0.05))
    for k in range(1, 5):
        p = a + (b - a) * k / 5
        box("light red" if k % 2 else "light white", p + X * 5.8, X, n, way, (0.3, 0.3, 0.3)), box("dark", p, X, n, way, (6.0, 6.0, 0.7), 0.3)
