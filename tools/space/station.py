"""Builds the space station: a turning ring of 1.2 km where people live, with modules, tanks and radiators on it; a lattice ring inside; six spokes; a hub with a docking bay one can fly into,
antennas and a reactor. From boxes, tubes and beams, whose surfaces have coordinates in metres for the hull of panels.py.

    python3 tools/space/station.py assets/models/space/station

Writes station.gltf and station.bin: `station`, its axis along Z, its bay open towards +Z; and `boat`, a shuttle that flies towards -Z. Needs numpy.
"""
import json
import math
import pathlib
import sys

import numpy as np

METRES = 40.0                                   # that one repetition of the hull covers
rng = np.random.default_rng(1200)
parts = {}                                      # by material: lists of positions, normals, tangents, uvs, and triangles


def put(material, p, n, t, uv, tris):
    m = parts.setdefault(material, {"p": [], "n": [], "t": [], "uv": [], "i": [], "count": 0})
    m["p"].append(np.asarray(p, np.float32)), m["n"].append(np.asarray(n, np.float32)), m["t"].append(np.asarray(t, np.float32)), m["uv"].append(np.asarray(uv, np.float32))
    m["i"].append(np.asarray(tris, np.uint32) + m["count"])
    m["count"] += len(p)


def unit(v):
    v = np.asarray(v, float)
    return v / np.linalg.norm(v)


def quad(material, a, b, c, d, own=None):
    """Corners counter-clockwise seen from outside, a to b along the picture."""
    a, b, c, d = (np.asarray(v, float) for v in (a, b, c, d))
    along = unit(b - a)
    n = unit(np.cross(b - a, d - a))
    up = np.cross(n, along)
    own = rng.integers(0, 16, 2) / 16 if own is None else own
    p = np.array([a, b, c, d])
    uv = np.stack([(p - a) @ along, -(p - a) @ up], 1) / METRES + own
    put(material, p, np.tile(n, (4, 1)), np.tile(np.append(along, 1.0), (4, 1)), uv, [0, 1, 2, 0, 2, 3])


def box(material, middle, x, y, z, half, cut=0.0, sides=None):
    """x, y, z: its axes. cut: edges are taken off by so many metres."""
    middle = np.asarray(middle, float)
    axes = [unit(x), unit(y), unit(z)]
    if np.dot(np.cross(axes[0], axes[1]), axes[2]) < 0:            # or it would be inside out
        axes[0] = -axes[0]
    c = min(cut, 0.45 * min(half))
    for k in range(3):
        u, v = axes[(k + 1) % 3], axes[(k + 2) % 3]
        hu, hv = half[(k + 1) % 3], half[(k + 2) % 3]
        for s in (1, -1):
            if sides is not None and (k, s) not in sides:
                continue
            o = middle + s * half[k] * axes[k]
            uu = u * s
            quad(material, o - uu * (hu - c) - v * (hv - c), o + uu * (hu - c) - v * (hv - c), o + uu * (hu - c) + v * (hv - c), o - uu * (hu - c) + v * (hv - c))
            if c > 0:                           # the edge between this side and the next one
                for q in (1, -1):
                    w = axes[(k + 1) % 3]
                    e0 = middle + s * half[k] * axes[k] + q * (half[(k + 1) % 3] - c) * w
                    e1 = middle + s * (half[k] - c) * axes[k] + q * half[(k + 1) % 3] * w
                    l = (hv - c) * v
                    a, b, cc, d = e0 - l, e0 + l, e1 + l, e1 - l
                    if np.dot(np.cross(b - a, d - a), s * axes[k] + q * w) < 0:
                        a, b, cc, d = b, a, d, cc
                    quad(material, a, b, cc, d)


def tube(material, start, end, r0, r1=None, n=16, caps=True, turned=0.0, inside=False):
    start, end = np.asarray(start, float), np.asarray(end, float)
    r1 = r0 if r1 is None else r1
    axis = unit(end - start)
    side = unit(np.cross(axis, [0, 1, 0] if abs(axis[1]) < 0.9 else [1, 0, 0]))
    other = np.cross(axis, side)
    length = np.linalg.norm(end - start)
    a = turned + 2 * math.pi * np.arange(n + 1) / n
    out = np.cos(a)[:, None] * side + np.sin(a)[:, None] * other
    slope = (r0 - r1) / max(length, 1e-6)
    normal = out + slope * axis
    normal /= np.linalg.norm(normal, axis=1, keepdims=True)
    along = -np.sin(a)[:, None] * side + np.cos(a)[:, None] * other
    p = np.concatenate([start + r0 * out, end + r1 * out])
    flip = -1 if inside else 1
    rounds = max(1.0, round(2 * math.pi * max(r0, r1) / METRES * 4) / 4)
    u = np.arange(n + 1) / n * rounds
    own = rng.random()
    uv = np.concatenate([np.stack([u, np.full(n + 1, own)], 1), np.stack([u, np.full(n + 1, own - length / METRES)], 1)])
    i = np.arange(n)
    tris = np.stack([i, i + 1, i + n + 2, i, i + n + 2, i + n + 1], 1).reshape(-1)
    if inside:
        tris = tris.reshape(-1, 3)[:, ::-1].reshape(-1)
    put(material, p, flip * np.concatenate([normal, normal]), np.concatenate([np.hstack([along, np.full((n + 1, 1), float(flip))])] * 2), uv, tris)
    if caps:
        for where, r, way in ((start, r0, -1), (end, r1, 1)):
            if r < 0.02:
                continue
            q = np.vstack([where, where + r * out[:-1]])
            j = np.arange(n)
            f = np.stack([np.zeros(n, int), 1 + j, 1 + (j + 1) % n], 1)
            if way < 0:
                f = f[:, ::-1]
            put(material, q, np.tile(way * axis, (n + 1, 1)), np.tile(np.append(side, 1.0), (n + 1, 1)), np.stack([(q - where) @ side, -(q - where) @ other], 1) / METRES + own, f.reshape(-1))


def beam(a, b, r=0.6, material="steel"):
    tube(material, a, b, r, n=6, caps=False)


def lattice(a, b, wide, cells, r=0.55, up=(0, 0, 1)):
    """Four long beams, held together crosswise."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    axis = unit(b - a)
    u = unit(np.cross(axis, up))
    v = np.cross(u, axis)
    corner = [wide * (s * u + t * v) for s, t in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    for c in corner:
        beam(a + c, b + c, r)
    for i in range(cells):
        p, q = a + (b - a) * i / cells, a + (b - a) * (i + 1) / cells
        for k in range(4):
            beam(p + corner[k], p + corner[(k + 1) % 4], 0.6 * r)
            beam(p + corner[k if i % 2 else (k + 1) % 4], q + corner[(k + 1) % 4 if i % 2 else k], 0.6 * r)


def frame_at(angle, radius, z=0.0):
    """On the ring: outwards, along it, and the axis."""
    out = np.array([math.cos(angle), math.sin(angle), 0.0])
    return out * radius + [0, 0, z], out, np.array([-math.sin(angle), math.cos(angle), 0.0]), np.array([0, 0, 1.0])


def swept(material, outline, a0, a1, steps):
    """A piece of a ring: `outline` in (radius, z), first along +z on the side near the axis, then outwards."""
    for k in range(len(outline) - 1):
        (r0, z0), (r1, z1) = outline[k], outline[k + 1]
        wide = math.hypot(r1 - r0, z1 - z0)
        own = rng.integers(0, 8, 2) / 8
        a = np.linspace(a0, a1, steps + 1)
        out = np.stack([np.cos(a), np.sin(a), 0 * a], 1)
        along = np.stack([-np.sin(a), np.cos(a), 0 * a], 1)
        up = np.array([0, 0, 1.0])
        first, second = out * r0 + up * z0, out * r1 + up * z1
        n = np.cross((second - first) / wide, along)
        way = a * 0.5 * (r0 + r1) / METRES + own[0]
        uv = np.concatenate([np.stack([way, np.full(steps + 1, own[1])], 1), np.stack([way, np.full(steps + 1, own[1] + wide / METRES)], 1)])
        i = np.arange(steps)
        tris = np.stack([i, i + steps + 2, i + 1, i, i + steps + 1, i + steps + 2], 1).reshape(-1)
        put(material, np.concatenate([first, second]), np.concatenate([n, n]), np.concatenate([np.hstack([along, np.ones((steps + 1, 1))])] * 2), uv, tris)


def armour(z0, z1, r, sectors, lit=0.3, high=3.2, inside=False):
    """Large plates on a drum, some of them doubled, each at a height of its own, a few with windows. `inside`: on the wall of a hall."""
    z = z0
    while z < z1 - 1:
        band = min(rng.choice([9, 14, 22, 30]), z1 - z)
        if z1 - z - band < 6:
            band = z1 - z
        i = 0
        while i < sectors:
            many = min(int(rng.choice([1, 1, 2, 3, 4])), sectors - i)
            a0, a1 = 2 * math.pi * i / sectors + 0.35 / r, 2 * math.pi * (i + many) / sectors - 0.35 / r
            i += many
            kind = rng.random()
            if kind < 0.10:
                continue                        # nothing: one sees the drum below
            h = rng.uniform(0.4, high) * (1 if rng.random() < 0.8 else 1.7)
            m = "hull lit" if rng.random() < lit else rng.choice(["hull", "hull", "hull", "dark", "steel"]) if rng.random() < 0.96 else "paint"
            b0, b1, slope = z + 0.35, z + band - 0.35, min(0.8, 0.4 * h)
            steps = max(1, round((a1 - a0) / 0.14))
            if inside:
                swept(m, [(r, b0), (r - h, b0 + slope), (r - h, b1 - slope), (r, b1)], a0, a1, steps)
            else:
                swept(m, [(r, b1), (r + h, b1 - slope), (r + h, b0 + slope), (r, b0)], a0, a1, steps)
            for a, way in ((a0, -1), (a1, 1)):
                o, l = np.array([math.cos(a), math.sin(a), 0]), np.array([-math.sin(a), math.cos(a), 0])
                s = -1 if inside else 1
                c = [o * r + [0, 0, b0], o * (r + s * h) + [0, 0, b0 + slope], o * (r + s * h) + [0, 0, b1 - slope], o * r + [0, 0, b1]]
                if np.dot(np.cross(c[1] - c[0], c[3] - c[0]), way * l) < 0:
                    c = c[::-1]
                quad(m, *c)
        z += band


def small_things(middle, out, along, up, wide, deep, count, high=(0.5, 3.5)):
    """Boxes, pipes and domes that stand on a flat piece of hull, `wide` along it and `deep` across."""
    for _ in range(count):
        p = middle + along * rng.uniform(-wide, wide) + up * rng.uniform(-deep, deep)
        h = rng.uniform(*high) * rng.uniform(0.4, 1)
        kind = rng.random()
        if kind < 0.62:
            box(rng.choice(["hull", "hull", "dark", "steel"]), p + out * h / 2, along, up, out, (rng.uniform(0.6, 4.5), rng.uniform(0.6, 3.5), h / 2 + 0.2), 0.12)
        elif kind < 0.84:
            way = along if rng.random() < 0.6 else up
            l = rng.uniform(3, 14)
            for i in range(rng.integers(1, 4)):
                q = p + (up if way is along else along) * 1.3 * i
                tube("steel", q - way * l + out * 0.7, q + way * l + out * 0.7, 0.42, n=8)
        else:
            tube("hull", p, p + out * h, rng.uniform(1, 2.6), n=12)


# ---- What tells that somebody lives here ------------------------------------------------------------
FONT = {"K": "10001 10010 10100 11000 10100 10010 10001", "E": "11111 10000 10000 11110 10000 10000 11111", "S": "01111 10000 10000 01110 00001 00001 11110", "T": "11111 00100 00100 00100 00100 00100 00100",
        "R": "11110 10001 10001 11110 10100 10010 10001", "L": "10000 10000 10000 10000 10000 10000 11111", "0": "01110 10001 10011 10101 11001 10001 01110", "1": "00100 01100 00100 00100 00100 00100 01110",
        "2": "01110 10001 00001 00110 01000 10000 11111", "3": "11110 00001 00001 01110 00001 00001 11110", "4": "00010 00110 01010 10010 11111 00010 00010", "5": "11111 10000 11110 00001 00001 10001 01110",
        "6": "00110 01000 10000 11110 10001 10001 01110", "7": "11111 00001 00010 00100 01000 01000 01000", "8": "01110 10001 10001 01110 10001 10001 01110", "9": "01110 10001 10001 01111 00001 00010 01100"}


def letters(text):
    """Bars of the letters: from, to and row, in cells, counted from the middle of the text."""
    wide = 6 * len(text) - 1
    for k, letter in enumerate(text):
        for row, line in enumerate(FONT[letter].split()):
            x = 0
            while x < 5:
                if line[x] == "0":
                    x += 1
                    continue
                e = x
                while e < 5 and line[e] == "1":
                    e += 1
                yield 6 * k + x - wide / 2, 6 * k + e - wide / 2, 3 - row
                x = e


def text_on(text, middle, right, up, out, cell, material):
    for x0, x1, row in letters(text):
        box(material, middle + right * (x0 + x1) / 2 * cell + up * row * cell, right, up, out, ((x1 - x0) / 2 * cell, cell / 2, 0.35))


def ball(material, middle, radius, n=9, flat=1.0):
    middle = np.asarray(middle, float)
    u, v = np.meshgrid(np.linspace(0, 2 * math.pi, n + 1), np.linspace(0, math.pi, n // 2 + 1))
    p = np.stack([np.sin(v) * np.cos(u), np.sin(v) * np.sin(u), np.cos(v)], 2).reshape(-1, 3)
    along = np.stack([-np.sin(u), np.cos(u), 0 * u, 1 + 0 * u], 2).reshape(-1, 4)
    tris = []
    for j in range(n // 2):
        for i in range(n):
            a, b, c, d = j * (n + 1) + i, j * (n + 1) + i + 1, (j + 1) * (n + 1) + i + 1, (j + 1) * (n + 1) + i
            tris += ([a, d, c] if j < n // 2 - 1 else []) + ([a, c, b] if j else [])
    put(material, middle + p * radius, p, along, np.stack([u.reshape(-1) / 6, v.reshape(-1) / 6], 1), tris)


def boat(place, ahead, up, size=1.0, paint="cargo blue"):
    """A shuttle of 16 metres: cabin, body, stub wings, two engines."""
    ahead, up = unit(ahead), unit(up)
    side = np.cross(ahead, up)
    at = lambda x, y, z: np.asarray(place) + (side * x + up * y + ahead * z) * size
    s = lambda *h: tuple(v * size for v in h)
    box("hull", at(0, 0, 0), side, up, ahead, s(1.9, 1.5, 5.5), 0.5 * size)
    box(paint, at(0, 1.1, -0.8), side, up, ahead, s(1.3, 0.8, 4.0), 0.3 * size)
    box("hull", at(0, -0.1, 6.4), side, up, ahead, s(1.4, 1.1, 1.7), 0.6 * size)
    box("light white", at(0, 0.55, 7.7), side, up, ahead, s(1.0, 0.25, 0.45))
    box("steel", at(0, -0.4, -1.5), side, up, ahead, s(5.2, 0.22, 1.7), 0.1 * size)
    for x in (-1, 1):
        tube("dark", at(4.3 * x, -0.3, -4.4), at(4.3 * x, -0.3, 1.6), 0.95 * size, 0.8 * size, n=12)
        tube("light blue", at(4.3 * x, -0.3, -4.45), at(4.3 * x, -0.3, -4.38), 0.66 * size, n=12)
        box(paint, at(4.3 * x, 1.2, -2.9), side, up, ahead, s(0.16, 1.2, 1.1), 0.05 * size)


def containers(middle, x, y, z, count, room=0.86):
    """Stacked goods: `count` of them along each axis, 12 x 4.6 x 4.6 metres each, some are missing."""
    half = np.array([5.8, 2.15, 2.15])
    for i in range(count[0]):
        for k in range(count[2]):
            high = count[1] if rng.random() < 0.55 else rng.integers(1, count[1] + 1)
            for j in range(high):
                if rng.random() > room and j == high - 1:
                    continue
                o = np.array([(i - (count[0] - 1) / 2) * 12.2, j * 4.6 + 2.3, (k - (count[2] - 1) / 2) * 4.9])
                m = rng.choice(["cargo red", "cargo blue", "cargo yellow", "cargo green", "hull", "steel"], p=[0.23, 0.24, 0.18, 0.13, 0.12, 0.10])
                box(m, middle + x * o[0] + y * o[1] + z * o[2], x, y, z, tuple(half), 0.12)


def garden(p, out, along, up, long):
    """A park under ribs: earth, a pond, trees, paths of light. What keeps the air in is not seen."""
    box("hull", p + out * 2.5, along, up, out, (0.8 * long, 19, 2.6), 0.6)
    box("soil", p + out * 5.2, along, up, out, (0.77 * long, 17.6, 0.5), 0.3)
    box("pond", p + out * 5.75 + along * 3 + up * 4, along, up, out, (7.5, 3.6, 0.08))
    for s in (-1, 1):
        box("light white", p + out * 5.9 + up * s * 12.6, along, up, out, (0.72 * long, 0.18, 0.12))
    for _ in range(70):
        x, z = rng.uniform(-0.73, 0.73) * long, rng.uniform(-16.5, 16.5)
        if abs(x - 3) < 9 and abs(z - 4) < 5 or abs(abs(z) - 12.6) < 1.2:
            continue
        h = rng.uniform(2.2, 6.5) * (1 - 0.35 * abs(z) / 17)
        q = p + along * x + up * z + out * 5.6
        tube("soil", q, q + out * h * 0.6, 0.16, 0.10, n=5, caps=False)
        for _ in range(3):
            ball("leaf" if rng.random() < 0.7 else "leaf light", q + out * h * rng.uniform(0.6, 0.95) + along * rng.uniform(-0.25, 0.25) * h + up * rng.uniform(-0.25, 0.25) * h, h * rng.uniform(0.2, 0.34), n=7)
    ribs = 9
    arc = lambda x, a: p + along * x + out * (5 + 14.2 * math.sin(a)) + up * 18.4 * math.cos(a)
    for i in range(ribs):
        x = (2 * i / (ribs - 1) - 1) * 0.78 * long
        for k in range(8):
            beam(arc(x, math.pi * k / 8), arc(x, math.pi * (k + 1) / 8), 0.32, "hull")
        if i < ribs - 1:
            e = (2 * (i + 1) / (ribs - 1) - 1) * 0.78 * long
            for k in range(1, 8):
                beam(arc(x, math.pi * k / 8), arc(e, math.pi * k / 8), 0.16)
            box("light warm", (arc(x, math.pi / 2) + arc(e, math.pi / 2)) / 2 - out * 0.5, along, up, out, (1.5, 0.35, 0.15))


def freighter(place, ahead, up):
    """160 metres of somebody else's ship, moored."""
    ahead, up = unit(ahead), unit(up)
    side = np.cross(ahead, up)
    at = lambda x, y, z: np.asarray(place) + side * x + up * y + ahead * z
    lattice(at(0, 0, -52), at(0, 0, 48), 3.6, 14, 0.5, up=up)
    for s in (1, -1):                                               # goods above and below its spine
        for k in range(4):
            containers(at(0, s * 4.4, -36 + 24.8 * k), ahead, up * s, side, (2, 2, 5), 0.95)
    box("hull lit", at(0, 0, 60), side, up, ahead, (9, 10, 12), 2.5)
    box("hull", at(0, 11, 63), side, up, ahead, (6, 3, 6), 1.2)
    box("light warm", at(0, 11.6, 69.2), side, up, ahead, (5, 0.7, 0.2))
    box("paint", at(0, 0, 47), side, up, ahead, (9.6, 10.6, 1.2), 0.5)
    tube("steel", at(0, 0, 72), at(0, 0, 77), 5, 2.4, n=20)
    box("hull", at(0, 0, -62), side, up, ahead, (13, 9, 10), 2)
    small_things(at(0, 9, -62), up, ahead, side, 8, 10, 12, (0.6, 2.6))
    small_things(at(0, 10, 58), up, ahead, side, 5, 7, 6, (0.4, 2))
    for x in (-8, 8):
        for y in (-4.4, 4.4):
            tube("dark", at(x, y, -72), at(x, y, -80), 3.2, 4.1, n=20, caps=False)
            tube("steel", at(x, y, -80), at(x, y, -72), 3.9, 2.9, n=20, caps=False, inside=True)
            tube("dark", at(x, y, -73), at(x, y, -72.6), 3.0, n=20)


def building_site(a0, a1, first, last):
    """A sector that is not finished: ribs, floors, a few plates of the hull."""
    n = 6
    corners = [(556, -30), (548, -18), (548, 18), (556, 30), (586, 36), (597, 22), (597, -22), (586, -36)]
    for i in range(n + 1):
        a = a0 + (a1 - a0) * i / n
        for k in range(len(corners)):
            (r0, z0), (r1, z1) = corners[k], corners[(k + 1) % len(corners)]
            beam(frame_at(a, r0, z0)[0], frame_at(a, r1, z1)[0], 0.8, "cargo yellow" if i % 3 == 0 else "steel")
            if i < n:
                b = a0 + (a1 - a0) * (i + 1) / n
                beam(frame_at(a, r0, z0)[0], frame_at(b, r0, z0)[0], 0.55)
        beam(frame_at(a, 572, -34)[0], frame_at(a, 572, 34)[0], 0.6)
        if i < n and rng.random() < 0.7:                            # floors
            b = a0 + (a1 - a0) * (i + 1) / n
            z = rng.uniform(-14, 14)
            swept("dark", [(585, z + 14), (586, z + 14), (586, z - 14), (585, z - 14)], a, b, 1)
            swept("dark", [(585, z - 14), (585, z + 14)], a, b, 1)
        for k in range(len(corners)):
            if i < n and rng.random() < 0.26:
                b = a0 + (a1 - a0) * (i + 1) / n
                swept("hull", [corners[k], corners[(k + 1) % len(corners)]] if k != 7 else [corners[7], corners[0]], a, b, 1)


# ---- The ring where people live ---------------------------------------------------------------------
SECTORS = 48
step = 2 * math.pi / SECTORS
body = [(556, -30), (548, -18), (548, 18), (556, 30), (586, 36), (597, 22), (597, 9), (590, 7), (590, -7), (597, -9), (597, -22), (586, -36), (556, -30)]
for i in range(SECTORS):
    a0, a1 = i * step, (i + 1) * step
    site = i in (33, 34, 35)
    if site:
        building_site(a0, a1, i == 33, i == 35)
    swept_ = swept
    if site:                                                        # the same calls, and nothing comes of them
        swept = lambda *a, **k: None
    swept("hull lit" if (i // 2) % 3 else "hull", body[0:4], a0, a1, 3)                         # the side that looks at the hub: windows
    swept("hull lit" if i % 5 in (1, 2) else "hull", body[3:5], a0, a1, 3)
    swept("hull", body[4:8], a0, a1, 3)
    swept("dark", body[7:9], a0, a1, 3)                             # a trench all the way round
    swept("hull", body[8:11], a0, a1, 3)
    swept("hull lit" if i % 4 == 2 else "hull", body[11:13], a0, a1, 3)
    swept = swept_
    for z in (-3.4, 0, 3.4):                                        # pipes in it
        p0, p1 = frame_at(a0, 592, z)[0], frame_at(a1, 592, z)[0]
        tube("steel", p0, p1, 1.1, n=8, caps=False)
    # A collar where two sectors meet.
    p, out, along, up = frame_at(a0, 573)
    big = i % 8 == 0
    s = 1.12 if big else 1.035
    ring = [((r - 573) * s + 573 + (3 if big else 0), z * s) for r, z in ((553, -31), (545, -19), (545, 19), (553, 31), (587, 38), (600, 23), (600, -23), (587, -38), (553, -31))]
    w = (9 if big else 2.2) / 573
    swept("steel" if not big else "hull", ring, a0 - w, a0 + w, 1)
    for a in (a0 - w, a0 + w):
        c = np.array([frame_at(a, r, z)[0] for r, z in ring[:-1]])
        middle = c.mean(0)
        t = -1 if a < a0 else 1
        for k in range(len(c)):
            b, d = c[k], c[(k + 1) % len(c)]
            quad_ = (middle, b, d) if np.dot(np.cross(b - middle, d - middle), t * along) > 0 else (middle, d, b)
            n = np.tile(t * along, (3, 1))
            q = np.array(quad_)
            put("steel", q, n, np.tile(np.append(out, 1.0), (3, 1)), np.stack([(q - middle) @ out, (q - middle) @ up], 1) / METRES, [0, 1, 2])
    if big:
        for z in (-26, 26):
            q, o, l, u = frame_at(a0, 602.5, z)
            box("light red" if z < 0 else "light white", q, l, u, o, (1.6, 1.6, 0.8), 0.2)

    # What stands on it.
    mid = (a0 + a1) / 2
    kind = "site" if site else [0, 1, 5, 2, 3, 0, 6, 4, 0, 1, 0, 2, 3, 5, 1, 4][i % 16]
    long = 573 * step / 2 - 5
    p, out, along, up = frame_at(mid, 597)
    if kind == "site":                                              # cranes, and what they are to build in
        q = p + out * 1 + along * (-10 if i == 34 else 9)
        lattice(q, q + out * 58, 1.9, 12, 0.3, up=up)
        lattice(q + out * 55 - along * 14, q + out * 55 + along * 36, 1.4, 11, 0.25, up=out)
        beam(q + out * 55 + along * 30, q + out * 24 + along * 30, 0.15)
        box("hull", q + out * 21 + along * 30, along, up, out, (6, 7, 2.6), 0.5)
        box("cargo yellow", q + out * 55 - along * 12, along, up, out, (3, 2.4, 2.4), 0.3)
        box("light red", q + out * 59, along, up, out, (0.7, 0.7, 0.5))
        box("light warm", q + out * 30 + up * 2.6, along, up, out, (1.2, 0.3, 0.9))
        containers(p - along * 4 + up * 12, along, out, up, (2, 2, 2))
    elif kind == 5:
        garden(p, out, along, up, long)
    elif kind == 6:                                                 # a yard for goods, with a crane over it
        box("dark", p + out * 0.8, along, up, out, (long, 22, 1), 0.3)
        containers(p + out * 1.8 - up * 9.5, along, out, up, (5, 3, 3))
        containers(p + out * 1.8 + up * 9.5, along, out, up, (5, 3, 3))
        for s in (-1, 1):
            beam(p + up * s * 20.5 + along * 8, p + up * s * 20.5 + along * 8 + out * 19, 0.8, "cargo yellow")
        lattice(p + along * 8 - up * 21 + out * 19, p + along * 8 + up * 21 + out * 19, 1.2, 9, 0.28, up=out)
    elif kind == 0:                                                 # houses, in steps
        box("hull lit", p + out * 9, along, up, out, (long * 0.80, 19, 11), 1.2)
        box("hull lit", p + out * 24, along, up, out, (long * 0.52, 13, 7), 1.0)
        box("hull", p + out * 33 + along * 6, along, up, out, (long * 0.2, 7, 4), 0.6)
        small_things(p + out * 31, out, along, up, long * 0.45, 10, 12)
        small_things(p + out * 20, out, along, up, long * 0.7, 17, 10)
        tube("steel", p + out * 34, p + out * 62, 0.5, 0.15, n=6)
        box("light red", p + out * 62, along, up, out, (0.6, 0.6, 0.6))
    elif kind == 1:                                                 # tanks
        for k in (-1, 0, 1):
            for z in (-13, 13):
                q = p + along * k * long * 0.55 + up * z + out * 11
                tube("hull", q - along * 10, q + along * 10, 9.5, n=24)
                tube("hull", q + along * 10, q + along * 14, 9.5, 5, n=24)
                tube("hull", q - along * 14, q - along * 10, 5, 9.5, n=24)
                for g in (-6, 6):
                    tube("paint" if k == 0 else "steel", q + along * (g - 0.8), q + along * (g + 0.8), 9.9, n=24)
        small_things(p, out, along, up, long * 0.9, 20, 12)
    elif kind == 2:                                                 # radiators: thin and wide
        for k in range(-3, 4):
            q = p + along * k * long * 0.27
            box("radiator", q + out * 40, along, up, out, (0.5, 17, 36), 0.1)
            beam(q, q + out * 76, 0.9)
            box("steel", q + out * 76.5, along, up, out, (1.0, 18, 0.8), 0.2)
    elif kind == 3:                                                 # antennas
        box("hull", p + out * 5, along, up, out, (long * 0.6, 16, 6), 1.0)
        for k in (-1, 0.1, 1):
            q = p + along * k * long * 0.42 + out * 11
            look = unit(out + 0.7 * rng.uniform(-1, 1) * along + 0.8 * rng.uniform(-1, 1) * up)
            tube("steel", q, q + out * 9, 1.4, 0.9, n=10)
            c = q + out * 10
            for (r0, d0), (r1, d1) in (((2, 0), (7, 1.6)), ((7, 1.6), (12, 5.2))):
                tube("hull", c + look * d0, c + look * d1, r0, r1, n=28, caps=False)
                tube("steel", c + look * d0, c + look * d1, r0 - 0.15, r1 - 0.15, n=28, caps=False, inside=True)
            beam(c, c + look * 10, 0.35)
            box("dark", c + look * 10, along, up, out, (0.9, 0.9, 0.9), 0.2)
        small_things(p + out * 11, out, along, up, long * 0.55, 14, 16)
    else:                                                           # a landing deck for small craft
        box("hull", p + out * 6, along, up, out, (long * 0.95, 30, 6), 1.2)
        box("dark", p + out * 12.2, along, up, out, (long * 0.72, 22, 0.4), 0.1)
        for k in range(3):
            c = p + along * (k - 1) * 14.5
            for w in range(16):                                     # a ring on the floor for each
                b = 2 * math.pi * w / 16
                d = along * math.cos(b) + up * math.sin(b)
                box("mark", c + d * 6.6 + out * 12.7, np.cross(out, d), d, out, (0.9, 0.22, 0.08))
            if (k + i // 8) % 3:
                boat(c + out * 14.9, along * rng.choice([-1, 1]) * 0.3 + up, out, 0.95, rng.choice(["cargo blue", "cargo red", "paint"]))
        for s in (-1, 1):
            for k in np.linspace(-0.7, 0.7, 9):
                box("light white", p + out * 12.8 + along * k * long + up * s * 22.5, along, up, out, (0.8, 0.35, 0.25))
            box("hull lit", p + out * 18 + along * s * long * 0.84, along, up, out, (5, 20, 9), 0.8)
    if i % 2 == 0 and not site:                                     # its number, to be read from the front
        flank, rise = unit(-6 * out + 30 * up), unit(30 * out + 6 * up)
        box("dark", frame_at(mid, 571, 33.6)[0], -along, rise, flank, (17, 11.5, 0.5), 0.3)
        text_on(f"{i // 2 + 1:02d}", frame_at(mid, 571, 34)[0] + flank * 0.4, -along, unit(30 * out + 6 * up), unit(-6 * out + 30 * up), 2.6, "mark")
    for s in (-1, 1):                                               # on its flanks
        if site or (s == 1 and i % 2 == 0):
            continue
        q, o, l, u = frame_at(mid, 577, s * 34)
        small_things(q, s * u, l, o, long * 0.9, 7, 7, (0.4, 2.4))
        box(rng.choice(["hull", "dark", "steel"]), q + l * rng.uniform(-0.4, 0.4) * long + s * u * 0.5, l, o, u, (rng.uniform(7, 20), rng.uniform(4, 8), 2.6), 0.7)

# ---- The lattice inside, and the spokes -------------------------------------------------------------
for i in range(60):
    a, b = 2 * math.pi * i / 60, 2 * math.pi * (i + 1) / 60
    lattice(frame_at(a, 330)[0], frame_at(b, 330)[0], 6.5, 3, 0.7)
for i in range(6):
    a = 2 * math.pi * i / 6 + step / 2
    p, out, along, up = frame_at(a, 0)
    for k in range(12):                                             # windows here and there
        tube("hull lit" if (5 * k + 3 * i) % 7 < 2 else ("hull", "dark", "steel")[(k + i) % 3], out * (92 + 38 * k), out * (130 + 38 * k), 9 - 0.6 * (k % 2), n=16, caps=False)
    lattice(out * 96, out * 546, 17, 26, 0.9)
    for r in (150, 235, 330, 415, 490):
        tube("hull", out * (r - 7), out * (r + 7), 14, n=16)
        tube("steel", out * (r + 7), out * (r + 9), 15, n=16)
        small_things(out * r + up * 14, up, along, out, 5, 6, 4, (0.5, 2))
    box("light blue", out * 330 + up * 15.5, along, out, up, (5, 0.5, 0.5))

# ---- The hub ------------------------------------------------------------------------------------------
stack = [(-250, -205, 46, 74, "hull"), (-205, -150, 74, 74, "dark"), (-150, -138, 84, 84, "steel"), (-138, -70, 96, 96, "dark"), (-70, -56, 96, 122, "hull"), (-56, 46, 122, 122, "dark"),
         (46, 60, 122, 104, "hull"), (60, 128, 104, 104, "dark"), (128, 136, 112, 112, "steel"), (136, 236, 108, 108, "dark"), (236, 250, 108, 98, "hull")]
for z0, z1, r0, r1, m in stack:
    tube(m, (0, 0, z0), (0, 0, z1), r0, r1, n=64, caps=m in ("steel",) or z0 == -250)
armour(-203, -151, 74, 24)
armour(-137, -71, 96, 32)
armour(-54, 44, 122, 40, lit=0.36)
armour(62, 127, 104, 32)
armour(137, 235, 108, 36, lit=0.36)
for z in (-205, -56, 46, 60):                                       # bands where they meet
    tube("steel", (0, 0, z - 2), (0, 0, z + 2), (76 if z == -205 else 124 if z in (-56, 46) else 106), n=64)
for i in range(24):                                                  # what stands on its widest part
    a = 2 * math.pi * i / 24
    p, out, along, up = frame_at(a, 121, -5)
    if i % 4 == 2:
        box("hull lit", p + out * 5, along, up, out, (13, 34, 7), 0.9)
        small_things(p + out * 12, out, along, up, 11, 30, 10)
    elif i % 4 == 0:
        for k in (-1, 1):
            tube("hull", p + along * 6 * k + out * 3 - up * 40, p + along * 6 * k + out * 3 + up * 38, 4.5, n=14)
    else:
        small_things(p, out, along, up, 12, 40, 14)
    p, out, along, up = frame_at(a + 0.1, 107, 186)
    small_things(p, out, along, up, 10, 40, 8, (0.5, 2.5))
    p, out, along, up = frame_at(a + 0.05, 95, -104)
    small_things(p, out, along, up, 9, 28, 7, (0.5, 2.5))

for k in range(3):                                                   # its name, three times around the bay
    a = 2 * math.pi * k / 3 + 0.5
    swept("dark", [(108, 206), (114, 205), (114, 173), (108, 172)], a - 0.60, a + 0.60, 10)
    for x0, x1, row in letters("KESTREL"):
        mid, wide = a + (x0 + x1) / 2 * 3.0 / 114, (x1 - x0) / 2 * 3.0
        p, out, along, up = frame_at(mid, 114.5, 189 + 3.0 * row)
        box("sign", p, along, up, out, (wide, 1.5, 0.4))
for z in (62, 126):                                                  # stripes of paint
    swept("paint", [(107, z + 4), (108, z + 3.6), (108, z - 3.6), (107, z - 4)], 0, 2 * math.pi, 96)
# Somebody's ship, moored between two spokes, and the way to it.
p, out, along, up = frame_at(math.radians(33.75), 158, -125)
freighter(p, up, out)
tube("hull lit", p - out * 62 + up * 30, p - out * 9 + up * 60, 3.2, n=14, caps=False)
tube("steel", p - out * 62 - up * 20, p - out * 4 - up * 20, 1.4, n=10, caps=False)

# The bay: a hall of 130 metres, open to the front, lit from inside.
tube("steel", (0, 0, 250), (0, 0, 246), 98, 76, n=64, caps=False, inside=True)
tube("dark", (0, 0, 246), (0, 0, 118), 76, 76, n=48, caps=False, inside=True)
armour(120, 244, 76, 24, lit=0.4, high=1.6, inside=True)
back = np.arange(48) / 48 * 2 * math.pi
q = np.vstack([[0, 0, 118], np.stack([76 * np.cos(back), 76 * np.sin(back), np.full(48, 118.0)], 1)])
put("dark", q, np.tile([0, 0, 1.0], (49, 1)), np.tile([1.0, 0, 0, 1], (49, 1)), q[:, :2] / METRES, np.stack([np.zeros(48, int), 1 + np.arange(48), 1 + (np.arange(48) + 1) % 48], 1).reshape(-1))
for i in range(12):
    a = 2 * math.pi * i / 12
    p, out, along, up = frame_at(a, 75, 184)
    box("light white", p - out * 0.6, along, up, out, (0.9, 58, 0.5))
    box("steel", p - out * 1.5 + along * 8, along, up, out, (1.2, 62, 2), 0.3)
    if i % 2:                                                       # berths
        box("dark", p - out * 6 + up * 6, along, up, out, (15, 26, 2), 0.4)
        for s in (-1, 1):
            box("light blue", p - out * 8.3 + along * s * 13 + up * 6, along, up, out, (0.4, 24, 0.25))
        small_things(p - out * 1 - up * 38, -out, along, up, 14, 14, 8, (1, 6))
for i in range(12):
    a = 2 * math.pi * i / 12                                        # a ship on most berths
    if i % 2 and i != 7:
        p, out, along, up = frame_at(a, 75, 184)
        for s in ((-1, 1) if i % 4 == 1 else (0,)):
            boat(p - out * 10.6 + up * (6 + 13 * s) + along * 2 * s, up, -out, 1.0 if s else 1.45, ("cargo red", "cargo blue", "paint", "cargo green")[(i + s) % 4])
# On its floor: rings, a cross and a round gate, by which one sees where the middle is.
for w in range(32):
    b = 2 * math.pi * w / 32
    d, l = np.array([math.cos(b), math.sin(b), 0]), np.array([-math.sin(b), math.cos(b), 0])
    box("mark" if w % 4 else "light blue", d * 47 + [0, 0, 136.3], l, d, (0, 0, 1), (3.1, 0.8, 0.3))
    if w % 2 == 0:
        box("paint", d * 57 + [0, 0, 136.3], l, d, (0, 0, 1), (3.0, 2.0, 0.25))
for w in range(8):
    b = 2 * math.pi * (w + 0.5) / 8
    d, l = np.array([math.cos(b), math.sin(b), 0]), np.array([-math.sin(b), math.cos(b), 0])
    box("hull", d * 17 + [0, 0, 137], l, unit(d + 0.35 * l), (0, 0, 1), (5.2, 13, 1.4), 0.5)
    box("light warm", d * 33 + [0, 0, 137], l, d, (0, 0, 1), (4.5, 0.4, 0.6))
for i in range(36):                                                  # lights around the mouth
    p, out, along, up = frame_at(2 * math.pi * i / 36, 90, 249.5)
    box("light blue" if i % 3 else "light white", p, along, out, up, (2.4, 0.6, 0.6))
for i in range(4):                                                   # arms that show the way in
    p, out, along, up = frame_at(math.pi / 4 + i * math.pi / 2, 101, 236)
    lattice(p, p + up * 92 + out * 14, 4, 9, 0.6, up=out)
    for k in range(6):
        box("light red" if i < 2 else "light white", p + (up * 92 + out * 14) * (k + 1) / 6 - out * 5, along, up, out, (0.9, 0.9, 0.5))

# The reactor behind, far from everybody, and what cools it.
lattice((0, 0, -245), (0, 0, -420), 16, 12, 1.1, up=(0, 1, 0))
tube("hull", (0, 0, -420), (0, 0, -432), 20, 34, n=32)
tube("hull", (0, 0, -432), (0, 0, -492), 34, 34, n=32)
tube("steel", (0, 0, -492), (0, 0, -506), 34, 22, n=32)
tube("light blue", (0, 0, -506), (0, 0, -507), 15, n=32)
for i in range(8):
    p, out, along, up = frame_at(2 * math.pi * i / 8, 34, -462)
    box("dark", p + out * 2, along, up, out, (4, 24, 4), 0.5)
    small_things(p + out * 1, out, along, up, 9, 26, 6)
for i in range(4):
    p, out, along, up = frame_at(math.pi / 4 + i * math.pi / 2, 0, -340)
    beam(out * 16 + p, out * 205 + p, 1.6)
    for k in range(5):
        box("radiator", p + out * (45 + 36 * k), along, up, out, (0.6, 46, 16), 0.1)
    box("light red", p + out * 206, along, up, out, (1.4, 1.4, 1.4), 0.2)
# A mast with antennas between bay and ring.
for i in range(3):
    p, out, along, up = frame_at(2 * math.pi * i / 3 + 0.5, 104, 150)
    tube("steel", p, p + out * 70 + up * 40, 1.5, 0.4, n=8)
    box("light red", p + out * 70 + up * 40, along, up, out, (0.8, 0.8, 0.8))

# ---- The file -----------------------------------------------------------------------------------------
textures = [{"source": i, "sampler": 0} for i in range(7)]
hull = {"baseColorTexture": {"index": 0}, "metallicRoughnessTexture": {"index": 2}, "metallicFactor": 1, "roughnessFactor": 1}
more = {"normalTexture": {"index": 1}, "occlusionTexture": {"index": 2}}
shine = lambda c, s: {"emissiveFactor": c, "extensions": {"KHR_materials_emissive_strength": {"emissiveStrength": s}}, "pbrMetallicRoughness": {"baseColorFactor": [0.05, 0.05, 0.05, 1], "metallicFactor": 0}}
tinted = lambda c, r=1.0: {"pbrMetallicRoughness": {**hull, "baseColorFactor": [*c, 1], "roughnessFactor": r}, **more}
materials = {
    "hull": tinted((0.95, 0.95, 0.93)),
    "hull lit": {"pbrMetallicRoughness": {"baseColorTexture": {"index": 3}, "metallicRoughnessTexture": {"index": 5}, "metallicFactor": 1, "roughnessFactor": 1, "baseColorFactor": [0.95, 0.95, 0.93, 1]}, "normalTexture": {"index": 4}, "occlusionTexture": {"index": 5}, "emissiveTexture": {"index": 6}, "emissiveFactor": [1, 1, 1], "extensions": {"KHR_materials_emissive_strength": {"emissiveStrength": 7}}},
    "steel": tinted((0.62, 0.64, 0.68), 0.8), "dark": tinted((0.26, 0.27, 0.29)), "paint": tinted((1.0, 0.45, 0.13)),
    "radiator": {"pbrMetallicRoughness": {"baseColorFactor": [0.40, 0.39, 0.37, 1], "metallicFactor": 0.2, "roughnessFactor": 0.38}, "normalTexture": {"index": 1}},
    "mark": {"emissiveFactor": [1, 0.96, 0.88], "extensions": {"KHR_materials_emissive_strength": {"emissiveStrength": 0.5}}, "pbrMetallicRoughness": {"baseColorFactor": [0.80, 0.78, 0.72, 1], "metallicFactor": 0, "roughnessFactor": 0.55}}, "cargo red": tinted((0.95, 0.16, 0.09)), "cargo blue": tinted((0.10, 0.30, 0.85)), "cargo yellow": tinted((1.0, 0.62, 0.05)), "cargo green": tinted((0.12, 0.55, 0.25)),
    "leaf": {"pbrMetallicRoughness": {"baseColorFactor": [0.045, 0.15, 0.03, 1], "metallicFactor": 0, "roughnessFactor": 0.8}}, "leaf light": {"pbrMetallicRoughness": {"baseColorFactor": [0.12, 0.24, 0.04, 1], "metallicFactor": 0, "roughnessFactor": 0.8}},
    "soil": {"pbrMetallicRoughness": {"baseColorFactor": [0.07, 0.10, 0.03, 1], "metallicFactor": 0, "roughnessFactor": 0.95}}, "pond": {"pbrMetallicRoughness": {"baseColorFactor": [0.02, 0.06, 0.07, 1], "metallicFactor": 0, "roughnessFactor": 0.04}},
    "sign": shine([0.75, 0.9, 1], 9), "light warm": shine([1, 0.66, 0.32], 24),
    "light white": shine([1, 0.93, 0.80], 22), "light blue": shine([0.30, 0.62, 1], 22), "light red": shine([1, 0.12, 0.05], 26)}
data, views, accessors = bytearray(), [], []


def accessor(array, kind, component, target, bounds=False):
    raw = array.tobytes()
    while len(data) % 4:
        data.append(0)
    views.append({"buffer": 0, "byteOffset": len(data), "byteLength": len(raw), "target": target})
    data.extend(raw)
    a = {"bufferView": len(views) - 1, "componentType": component, "count": len(array), "type": kind}
    if bounds:
        a["min"], a["max"] = array.min(0).tolist(), array.max(0).tolist()
    accessors.append(a)
    return len(accessors) - 1


triangles = 0
station_parts, parts = parts, {}
boat((0, 0, 0), (0, 0, -1), (0, 1, 0), 1.0, "cargo yellow")
names = list(dict.fromkeys([*station_parts, *parts]))
meshes = {"station": [], "boat": []}
for mesh, name, m in [("station", *x) for x in station_parts.items()] + [("boat", *x) for x in parts.items()]:
    i = np.concatenate(m["i"])
    triangles += len(i) // 3
    meshes[mesh].append({"material": names.index(name), "indices": accessor(i, "SCALAR", 5125, 34963), "attributes": {
        "POSITION": accessor(np.concatenate(m["p"]), "VEC3", 5126, 34962, True), "NORMAL": accessor(np.concatenate(m["n"]), "VEC3", 5126, 34962),
        "TANGENT": accessor(np.concatenate(m["t"]), "VEC4", 5126, 34962), "TEXCOORD_0": accessor(np.concatenate(m["uv"]), "VEC2", 5126, 34962)}})
to = pathlib.Path(sys.argv[1])
gltf = {"asset": {"version": "2.0", "generator": "tools/space/station.py"}, "extensionsUsed": ["KHR_materials_emissive_strength"], "scene": 0, "scenes": [{"nodes": [0, 1]}], "nodes": [{"name": "station", "mesh": 0}, {"name": "boat", "mesh": 1}],
        "meshes": [{"name": n, "primitives": p} for n, p in meshes.items()], "materials": [{"name": "station " + n, **materials[n]} for n in names],
        "textures": textures, "samplers": [{}], "images": [{"uri": f"textures/{n}"} for n in ("plate_color.jpg", "plate_normal.png", "plate_orm.jpg", "hull_color.jpg", "hull_normal.png", "hull_orm.jpg", "hull_light.png")],
        "buffers": [{"uri": "station.bin", "byteLength": len(data)}], "bufferViews": views, "accessors": accessors}
(to / "station.bin").write_bytes(data)
(to / "station.gltf").write_text(json.dumps(gltf, indent=1) + "\n")
print(f"{triangles} triangles, {len(names)} materials, {len(data) / 1e6:.1f} MB")
