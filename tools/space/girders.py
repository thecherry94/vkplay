"""What large things in space are built from: boxes, tubes, beams, lattices, plates, goods, shuttles, freighters, letters; and the file they end in. Surfaces have coordinates in metres for the
hull of panels.py. Whoever builds with it imports everything, calls `seed` first, and `write` last (station.py, mine.py), which with --check on the command line only compares. Needs numpy.
"""
import json
import math
import pathlib
import sys

import numpy as np

METRES = 40.0                                   # that one repetition of the hull covers
rng = np.random.default_rng(0)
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


CORNERS = np.array([(a, b, c) for a in (1, -1) for b in (1, -1) for c in (1, -1)])
PLAIN = np.array([0.8945, 0.25])                # the middle of 3 metres in both pictures of the hull where nothing is drawn, as bright and as dull as the rest: with a dark hatch on it a corner looks as if it were open


def box(material, middle, x, y, z, half, cut=0.0, sides=None):
    """x, y, z: its axes. cut: edges and corners are taken off by so many metres."""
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
    if c > 0:                                   # and a triangle at each corner, where three of these edges meet. They throw no dice: until 2027 the corners were open, and nothing else shall move
        p, n, t, uv, all_, size = [], [], [], [], np.array(axes), np.asarray(half, float)
        for s in CORNERS:
            if sides is not None and any((k, s[k]) not in sides for k in range(3)):
                continue
            q = np.array([middle + ((size - c + c * np.eye(3)[k]) * s) @ all_ for k in range(3)])[:: int(s.prod())]
            out = unit(np.cross(q[1] - q[0], q[2] - q[0]))
            along = unit(q[1] - q[0])
            p.append(q), n.append(np.tile(out, (3, 1))), t.append(np.tile(np.append(along, 1.0), (3, 1)))
            q = q - q.mean(0)
            uv.append(np.stack([q @ along, -q @ np.cross(out, along)], 1) / METRES + PLAIN)
        if p:
            put(material, np.concatenate(p), np.concatenate(n), np.concatenate(t), np.concatenate(uv), np.arange(3 * len(p)))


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


def flange(material, at, out, outer, inner=0.0, n=20):
    """A flat ring, or a disc, seen from where `out` points to; its corners are those of a tube along `out` with as many. Throws no dice."""
    out = unit(out)
    side = unit(np.cross(out, [0, 1, 0] if abs(out[1]) < 0.9 else [1, 0, 0]))
    other = np.cross(out, side)
    a = 2 * math.pi * np.arange(n + 1) / n
    d = np.cos(a)[:, None] * side + np.sin(a)[:, None] * other
    p = np.concatenate([np.asarray(at, float) + outer * d, np.asarray(at, float) + inner * d])
    i = np.arange(n)
    tris = np.stack([i, i + 1, i + n + 2, i, i + n + 2, i + n + 1], 1) if inner > 0 else np.stack([i, i + 1, i + n + 1], 1)
    put(material, p, np.tile(out, (2 * n + 2, 1)), np.tile(np.append(side, 1.0), (2 * n + 2, 1)), np.stack([p @ side, -p @ other], 1) / METRES, tris.reshape(-1))


def bell(at, way, long_, throat, mouth, light, n=20, deep=0.155, shell="dark", lining="steel"):
    """An engine: a shell from `at` along `way`, closed in front, open behind, with a lip and a lining, and light at its ground, which shows from behind and nowhere else. Throws no dice."""
    at, way = np.asarray(at, float), unit(way)
    end, ground, wide = at + way * long_, at + way * long_ * deep, 0.94 * mouth
    r = 0.9 * throat + (wide - 0.9 * throat) * deep
    with own_dice():
        tube(shell, at, end, throat, mouth, n=n, caps=False), flange(shell, at, -way, throat, n=n), flange(shell, end, way, mouth, wide, n)
        tube(lining, end, ground, wide, r, n=n, caps=False, inside=True), flange(light, ground, way, r, n=n)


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
    """Boxes, pipes and domes that stand on a flat piece of hull. None of them reaches beyond that field, `wide` to both sides along it and `deep` across: what is too long is shorter, and the rest moves in."""
    def into(x, half, reach):                   # where a thing of that size stands, and how large it may be. Places shrink towards the middle: no two of them end on the same line
        half = min(half, reach)
        return x * (1 - half / reach), half

    for _ in range(count):
        x, y = rng.uniform(-wide, wide), rng.uniform(-deep, deep)
        h = rng.uniform(*high) * rng.uniform(0.4, 1)
        kind = rng.random()
        if kind < 0.62:
            m = rng.choice(["hull", "hull", "dark", "steel"])
            (x, a), (y, b) = into(x, rng.uniform(0.6, 4.5), wide), into(y, rng.uniform(0.6, 3.5), deep)
            box(m, middle + along * x + up * y + out * h / 2, along, up, out, (a, b, h / 2 + 0.2), 0.12)
        elif kind < 0.84:
            lies = rng.random() < 0.6           # along the field, or across it
            l, many = rng.uniform(3, 14), rng.integers(1, 4)
            way, side, far, broad = (along, up, wide, deep) if lies else (up, along, deep, wide)
            fit = min(many, 1 + int(max(2 * broad - 1.1, 0) / 1.3))
            (x, l), (y, half) = into(x if lies else y, l + 0.55, far), into(y if lies else x, 0.65 * (fit - 1) + 0.55, broad)
            for i in range(many):
                if i >= fit:
                    rng.random()                # nobody else shall notice that there is no room for it
                    continue
                q = middle + way * x + side * (y + 1.3 * i - 0.65 * (fit - 1))
                a, b = q - way * (l - 0.55), q + way * (l - 0.55)
                tube("steel", a + out * 0.7, b + out * 0.7, 0.42, n=8, caps=False)
                for e in (a, b):                # a post at each end: it comes out of the hull and goes back into it
                    with own_dice():
                        tube("steel", e - out * 0.3, e + out * 1.2, 0.55, n=8, caps=False)
                    flange("steel", e + out * 1.2, out, 0.55, n=8)
        else:
            r = rng.uniform(1, 2.6)
            (x, r), (y, r) = into(x, min(r, deep), wide), into(y, min(r, wide), deep)
            p = middle + along * x + up * y
            tube("hull", p, p + out * h, r, n=12)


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


# Letters as somebody would cut them out of sheet metal: strokes of one width, corners taken off. Lines through points in a field of 5 x 7; a line that begins and ends at the same place is closed.
_L, _R, _B, _T, _M, _C = 0.6, 4.4, 0.6, 6.4, 3.5, 1.15
_ROUND = [(_L + _C, _T), (_R - _C, _T), (_R, _T - _C), (_R, _B + _C), (_R - _C, _B), (_L + _C, _B), (_L, _B + _C), (_L, _T - _C), (_L + _C, _T)]
_BOWL = [(_L, _T), (_R - _C, _T), (_R, _T - _C), (_R, _M - 0.2 + _C), (_R - _C, _M - 0.2), (_L, _M - 0.2), (_L, _T)]          # of B, P and R
_EIGHT = [(_L + _C, _T), (_R - _C, _T), (_R, _T - _C), (_R, _M + 1.0), (_R - 0.8, _M), (_R, _M - 1.0), (_R, _B + _C), (_R - _C, _B), (_L + _C, _B), (_L, _B + _C), (_L, _M - 1.0), (_L + 0.8, _M), (_L, _M + 1.0), (_L, _T - _C), (_L + _C, _T)]
_SIX = [(_R, _T - _C + 0.2), (_R, _T - _C), (_R - _C, _T), (_L + _C, _T), (_L, _T - _C), (_L, _B + _C), (_L + _C, _B), (_R - _C, _B), (_R, _B + _C), (_R, 3.9 - _C), (_R - _C, 3.9), (_L, 3.9)][1:]
STROKES = {
    "0": [_ROUND], "O": [_ROUND], "1": [[(2.6, 0), (2.6, 7)], [(1.0, 5.2), (2.4, 6.5)], [(1.0, _B), (4.2, _B)]], "2": [[(_L, _T - _C), (_L + _C, _T), (_R - _C, _T), (_R, _T - _C), (_R, 4.2), (_L, 1.5), (_L, _B), (5, _B)]],
    "3": [[(_L, _T - _C), (_L + _C, _T), (_R - _C, _T), (_R, _T - _C), (_R, _M + 1.0), (_R - 0.8, _M), (_R, _M - 1.0), (_R, _B + _C), (_R - _C, _B), (_L + _C, _B), (_L, _B + _C)], [(_R - 0.8, _M), (1.8, _M)]],
    "4": [[(3.6, 0), (3.6, 7)], [(3.35, 7), (0.75, 1.9)], [(0.12, 2.1), (4.9, 2.1)]], "5": [[(4.9, _T), (_L, _T), (_L, 3.9), (_R - _C, 3.9), (_R, 3.9 - _C), (_R, _B + _C), (_R - _C, _B), (_L + _C, _B), (_L, _B + _C)]],
    "6": [_SIX], "7": [[(0, _T), (5, _T)], [(4.35, 6.4), (1.9, 0)]], "8": [_EIGHT, [(_L + 0.8, _M), (_R - 0.8, _M)]], "9": [[(5 - x, 7 - y) for x, y in _SIX]],
    "A": [[(_L, 0), (_L, _T - _C), (_L + _C, _T), (_R - _C, _T), (_R, _T - _C), (_R, 0)], [(_L, 2.8), (_R, 2.8)]], "B": [_BOWL, [(_L, _B), (_R - _C, _B), (_R, _B + _C), (_R, _M - 0.2 - _C), (_R - _C, _M - 0.2), (_L, _M - 0.2), (_L, _B)]],
    "C": [[(_R, _T - _C), (_R - _C, _T), (_L + _C, _T), (_L, _T - _C), (_L, _B + _C), (_L + _C, _B), (_R - _C, _B), (_R, _B + _C)]], "D": [[(_L, _B), (_L, _T), (_R - _C, _T), (_R, _T - _C), (_R, _B + _C), (_R - _C, _B), (_L, _B)]],
    "E": [[(5, _T), (_L, _T), (_L, _B), (5, _B)], [(_L, _M), (4.2, _M)]], "F": [[(5, _T), (_L, _T), (_L, 0)], [(_L, _M), (4.2, _M)]],
    "G": [[(_R, _T - _C), (_R - _C, _T), (_L + _C, _T), (_L, _T - _C), (_L, _B + _C), (_L + _C, _B), (_R - _C, _B), (_R, _B + _C), (_R, 3.2), (2.8, 3.2)]], "H": [[(_L, 0), (_L, 7)], [(_R, 0), (_R, 7)], [(_L, _M), (_R, _M)]],
    "I": [[(2.5, 0), (2.5, 7)]], "K": [[(_L, 0), (_L, 7)], [(4.3, 7), (1.6, 3.2)], [(2.0, 3.8), (4.35, 0)]], "L": [[(_L, 7), (_L, _B), (5, _B)]], "M": [[(_L, 0), (_L, 7)], [(_R, 0), (_R, 7)], [(0.75, 7), (2.5, 2.6)], [(4.25, 7), (2.5, 2.6)]],
    "N": [[(_L, 0), (_L, 7)], [(_R, 0), (_R, 7)], [(0.75, 7), (4.25, 0)]], "P": [_BOWL, [(_L, 0), (_L, _M)]], "R": [_BOWL, [(_L, 0), (_L, _M)], [(2.5, 3.3), (4.3, 0)]],
    "Q": [_ROUND, [(3.0, 1.9), (4.9, 0)]], "S": [[(_R, _T - _C), (_R - _C, _T), (_L + _C, _T), (_L, _T - _C), (_L, _M + _C), (_L + _C, _M), (_R - _C, _M), (_R, _M - _C), (_R, _B + _C), (_R - _C, _B), (_L + _C, _B), (_L, _B + _C)]],
    "T": [[(0, _T), (5, _T)], [(2.5, _T), (2.5, 0)]], "U": [[(_L, 7), (_L, _B + _C), (_L + _C, _B), (_R - _C, _B), (_R, _B + _C), (_R, 7)]], "V": [[(0.62, 7), (2.3, 0)], [(4.38, 7), (2.7, 0)]],
    "W": [[(0.55, 7), (1.3, 0)], [(2.4, 5.2), (1.5, 0)], [(2.6, 5.2), (3.5, 0)], [(4.45, 7), (3.7, 0)]], "Y": [[(0.65, 7), (2.4, 3.0)], [(4.35, 7), (2.6, 3.0)], [(2.5, 3.4), (2.5, 0)]], " ": []}


def strokes(text, thick=1.15):
    """Pieces of the letters: four corners each, in cells from the middle of the text, x to the right and y up; and whether its two ends lie open. A single leaning stroke is cut level."""
    out = []
    for k, letter in enumerate(text):
        at = np.array([6 * k - (6 * len(text) - 1) / 2, -3.5])
        for line in STROKES[letter]:
            p = np.array(line, float)
            closed = np.allclose(p[0], p[-1])
            d = np.diff(p, axis=0)
            d /= np.linalg.norm(d, axis=1, keepdims=True)
            left = np.stack([-d[:, 1], d[:, 0]], 1)
            if len(p) == 2 and abs(d[0, 0]) > 0.03 and abs(d[0, 1]) > 0.75:
                s = np.array([-math.copysign(thick / 2 / abs(d[0, 1]), d[0, 1]), 0.0])
                out.append((np.array([p[0] - s, p[1] - s, p[1] + s, p[0] + s]) + at, True, True))
                continue
            side = []
            for i in range(len(p)):                     # where the edges of two strokes meet; a sharp point is cut off
                a, b = left[i - 1] if i else (left[-1] if closed else left[0]), left[i] if i < len(d) else (left[0] if closed else left[-1])
                m = a + b
                side.append(m / max(m @ m / 2, 0.55) * thick / 2)
            for i in range(len(d)):
                a, b, s, e = p[i], p[i + 1], side[i], side[i + 1]
                out.append((np.array([a - s, b - e, b + e, a + s]) + at, not closed and i == 0, not closed and i == len(d) - 1))
    return out


class own_dice:
    """What is added within rolls the dice as well, and afterwards they lie as before: so nothing else moves."""

    def __enter__(self):
        self.before = rng.bit_generator.state

    def __exit__(self, *_):
        rng.bit_generator.state = self.before


def text_on(text, middle, right, up, out, cell, material, flat=False, sides="steel"):
    """A word that stands on something: its face shines or is painted, its sides are metal. flat: only paint."""
    global put
    lay, put = put, lambda *_: None                     # the old blocks, for their dice: whatever comes later stands where it stood
    for x0, x1, row in letters(text) if set(text) <= set(FONT) else ():
        box(material, middle + right * (x0 + x1) / 2 * cell + up * row * cell, right, up, out, ((x1 - x0) / 2 * cell, cell / 2, 0.35))
    put = lay
    front, back = (0.03, 0) if flat else (0.35, -0.35)
    for c, first, last in strokes(text):
        f = [middle + right * x * cell + up * y * cell + out * front for x, y in c]
        quad(material, *f, own=(0.3, 0.3))
        if flat:
            continue
        b = [q + out * (back - front) for q in f]
        for i, j, open_ in ((0, 1, True), (2, 3, True), (1, 2, last), (3, 0, first)):
            if open_:
                quad(sides, b[i], b[j], f[j], f[i], own=(0.3, 0.3))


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


def pictured(first, often, colour):
    """A material out of three pictures (paint, relief, and occlusion with roughness and metal) from number `first` on, `often` times where a plate has its 40 metres."""
    t = lambda k: {"index": first + k, "extensions": {"KHR_texture_transform": {"scale": [often, often]}}}
    return {"pbrMetallicRoughness": {"baseColorTexture": t(0), "metallicRoughnessTexture": t(2), "metallicFactor": 1, "roughnessFactor": 1, "baseColorFactor": [*colour, 1]}, "normalTexture": t(1), "occlusionTexture": t(2)}


OWN = np.random.default_rng(77)                 # dice of their own: whoever comes after a tree stands where he stood before


def leaves(material, middle, radius, many=70):
    """A crown: leaves in tufts, each a small bent sheet, most of them near the outside. The material has two sides."""
    d = OWN.normal(size=(many, 3))
    d /= np.linalg.norm(d, axis=1, keepdims=True)
    at = np.asarray(middle, float) + d * radius * OWN.uniform(0.55, 1.08, (many, 1))
    n = d + OWN.normal(size=(many, 3)) * 0.55
    n /= np.linalg.norm(n, axis=1, keepdims=True)
    a = np.cross(n, OWN.normal(size=(many, 3)))
    a /= np.linalg.norm(a, axis=1, keepdims=True)
    b, size = np.cross(n, a), radius * OWN.uniform(0.16, 0.34, (many, 1))
    # Three points around a stalk, and a tip that hangs: two triangles.
    p = np.stack([at - a * size * 0.7, at - b * size + n * size * 0.1, at + a * size * 0.7, at + b * size * 1.1 - n * size * 0.25], 1).reshape(-1, 3)
    k = 4 * np.arange(many)[:, None]
    put(material, p, np.repeat(n, 4, 0), np.repeat(np.hstack([a, np.ones((many, 1))]), 4, 0), np.tile([[0, 0.5], [0.5, 0], [1, 0.5], [0.5, 1]], (many, 1)), (k + [0, 1, 2, 0, 2, 3]).reshape(-1))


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


def containers(middle, x, y, z, count, room=0.86, crates=False):
    """Stacked goods: `count` of them along each axis, 12 x 4.6 x 4.6 metres each, some are missing."""
    half = np.array([5.8, 2.27, 2.15])          # each stands on the one below
    for i in range(count[0]):
        for k in range(count[2]):
            high = count[1] if rng.random() < 0.55 else rng.integers(1, count[1] + 1)
            for j in range(high):
                if rng.random() > room and j == high - 1:
                    continue
                o = np.array([(i - (count[0] - 1) / 2) * 12.2, j * 4.6 + 2.3, (k - (count[2] - 1) / 2) * 4.9])
                m = rng.choice(["cargo red", "cargo blue", "cargo yellow", "cargo green", "hull", "steel"], p=[0.23, 0.24, 0.18, 0.13, 0.12, 0.10])
                m = m.replace("cargo", "crate") if crates else m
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
    for s in (1, -1):                                               # goods above and below its spine, on floors
        for k in range(4):
            with own_dice():
                box("dark", at(0, s * 4.2, -36 + 24.8 * k), side, up, ahead, (12.2, 0.17, 12.2))
            containers(at(0, s * 4.4, -36 + 24.8 * k), ahead, up * s, side, (2, 2, 5), 0.95)
    box("hull lit", at(0, 0, 60), side, up, ahead, (9, 10, 12), 2.5)
    box("hull", at(0, 11, 63), side, up, ahead, (6, 3, 6), 1.2)
    box("light warm", at(0, 11.6, 69.2), side, up, ahead, (5, 0.7, 0.2))
    box("paint", at(0, 0, 47), side, up, ahead, (9.6, 10.6, 1.2), 0.5)
    tube("steel", at(0, 0, 72), at(0, 0, 77), 5, 2.4, n=20)
    box("hull", at(0, 0, -62), side, up, ahead, (13, 9, 10), 2)
    small_things(at(0, 9, -62), up, ahead, side, 8, 10, 12, (0.6, 2.6))
    small_things(at(0, 10, 58), up, ahead, side, 5, 6.4, 6, (0.4, 2))
    for x in (-8, 8):
        for y in (-4.4, 4.4):
            tube("dark", at(x, y, -72), at(x, y, -80), 3.2, 4.1, n=20, caps=False)
            tube("steel", at(x, y, -80), at(x, y, -72), 3.9, 2.9, n=20, caps=False, inside=True)
            tube("dark", at(x, y, -73), at(x, y, -72.6), 3.0, n=20)
            flange("dark", at(x, y, -80), -ahead, 4.1, 3.9), flange("dark", at(x, y, -72), ahead, 3.2)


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

# ---- The file ---------------------------------------------------------------------------------------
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
    "leaf": {"doubleSided": True, "pbrMetallicRoughness": {"baseColorFactor": [0.045, 0.15, 0.03, 1], "metallicFactor": 0, "roughnessFactor": 0.8}}, "leaf light": {"doubleSided": True, "pbrMetallicRoughness": {"baseColorFactor": [0.12, 0.24, 0.04, 1], "metallicFactor": 0, "roughnessFactor": 0.8}},
    "soil": {"pbrMetallicRoughness": {"baseColorFactor": [0.07, 0.10, 0.03, 1], "metallicFactor": 0, "roughnessFactor": 0.95}}, "pond": {"pbrMetallicRoughness": {"baseColorFactor": [0.02, 0.06, 0.07, 1], "metallicFactor": 0, "roughnessFactor": 0.04}},
    "sign": shine([0.75, 0.9, 1], 9), "light warm": shine([1, 0.66, 0.32], 24),
    "light white": shine([1, 0.93, 0.80], 22), "light blue": shine([0.30, 0.62, 1], 22), "light red": shine([1, 0.12, 0.05], 26)}
# Lamps that one sees rather than sees by: with those of the stations outside there was no dark spot in the whole drum (mean 0.52 on the screen, where Elite has 0.20 to 0.28).
materials.update({"band": shine([0.86, 0.93, 1.0], 7), "glow blue": shine([0.30, 0.62, 1], 7), "glow warm": shine([1, 0.66, 0.32], 7), "glow sodium": shine([1, 0.52, 0.16], 8), "glow red": shine([1, 0.12, 0.05], 10)})


def seed(number):
    rng.bit_generator.state = np.random.default_rng(number).bit_generator.state


def taken():
    """What has been built since the last time, for one object of the file."""
    out = dict(parts)
    parts.clear()
    return out


def write(to, name, objects, pictures, called="station ", small=False):
    """objects: {name: what `taken` gave}. pictures: the images for `textures`, as the file names them. small: normals in 16 bits and tangents in 8, a third less."""
    data, views, accessors = bytearray(), [], []

    def accessor(array, kind, component, target, bounds=False, step=0):
        raw = array.tobytes()
        while len(data) % 4:
            data.append(0)
        views.append({"buffer": 0, "byteOffset": len(data), "byteLength": len(raw), "target": target})
        if step:
            views[-1]["byteStride"] = step
        data.extend(raw)
        a = {"bufferView": len(views) - 1, "componentType": component, "count": len(array), "type": kind}
        if component in (5120, 5122):
            a["normalized"] = True
        if bounds:
            a["min"], a["max"] = array.min(0).tolist(), array.max(0).tolist()
        accessors.append(a)
        return len(accessors) - 1

    triangles, meshes = 0, {n: [] for n in objects}
    names = list(dict.fromkeys(m for o in objects.values() for m in o))
    for mesh, material, m in [(o, n, m) for o, all_ in objects.items() for n, m in all_.items()]:
        i = np.concatenate(m["i"])
        triangles += len(i) // 3
        n, t = np.concatenate(m["n"]), np.concatenate(m["t"])
        indices = accessor(i, "SCALAR", 5125, 34963)
        place = accessor(np.concatenate(m["p"]), "VEC3", 5126, 34962, True)
        if small:
            wide = np.zeros((len(n), 4), np.int16)
            wide[:, :3] = np.round(n * 32767)
            normal, tangent = accessor(wide, "VEC3", 5122, 34962, step=8), accessor(np.round(t * 127).astype(np.int8), "VEC4", 5120, 34962)
        else:
            normal, tangent = accessor(n, "VEC3", 5126, 34962), accessor(t, "VEC4", 5126, 34962)
        meshes[mesh].append({"material": names.index(material), "indices": indices, "attributes": {"POSITION": place, "NORMAL": normal, "TANGENT": tangent, "TEXCOORD_0": accessor(np.concatenate(m["uv"]), "VEC2", 5126, 34962)}})
    to = pathlib.Path(to)
    used = ["KHR_materials_emissive_strength"] + (["KHR_mesh_quantization"] if small else []) + (["KHR_texture_transform"] if any("KHR_texture_transform" in json.dumps(materials[n]) for n in names) else [])
    gltf = {"asset": {"version": "2.0", "generator": f"tools/space/{name}.py"}, "extensionsUsed": used, **({"extensionsRequired": ["KHR_mesh_quantization"]} if small else {}), "scene": 0, "scenes": [{"nodes": list(range(len(objects)))}], "nodes": [{"name": n, "mesh": k} for k, n in enumerate(objects)],
            "meshes": [{"name": n, "primitives": p} for n, p in meshes.items()], "materials": [{"name": called + n, **materials[n]} for n in names],
            "textures": [{"source": i, "sampler": 0} for i in range(len(pictures))], "samplers": [{}], "images": [{"uri": n} for n in pictures],
            "buffers": [{"uri": f"{name}.bin", "byteLength": len(data)}], "bufferViews": views, "accessors": accessors}
    files = {f"{name}.bin": bytes(data), f"{name}.gltf": (json.dumps(gltf, indent=1) + "\n").encode()}
    if "--check" in sys.argv:                                   # is it what is committed?
        wrong = [n for n, all_ in files.items() if (to / n).read_bytes() != all_]
        sys.exit(f"{wrong}: tools/space/{name}.py would write something else now" if wrong else 0)
    for n, all_ in files.items():
        (to / n).write_bytes(all_)
    print(f"{triangles} triangles, {len(names)} materials, {len(data) / 1e6:.1f} MB")
