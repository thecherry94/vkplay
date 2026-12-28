"""Builds the mine Pellworm: an asteroid of 900 metres that is being eaten. A pit in terraces, a drill that hangs into it from a crown of girders, a refinery with silos on its rim, houses, a long
pier with freighters, and radiators behind. Everything that Kestrel is not: heavy, dirty, lit by lamps.

    python3 tools/space/mine.py assets/models/space

Writes mine.gltf and mine.bin: `mine`, its pit open towards +Z; and what flies there, towards its own -Z: `hauler`, a barge for ore; `miner`, which cuts with light; `catcher`, which gathers the pieces. Needs numpy.
"""
import math
import sys

import numpy as np

from girders import *           # noqa: F401,F403

seed(77)
R, PIT, STEP = 430.0, math.radians(43), 24.0                # metres of the rock, how wide the pit opens, how high a terrace is
X, Y, Z = np.eye(3)
materials.update({
    "rock": {"extras": {"stone": 1}, "normalTexture": {"index": 7}, "occlusionTexture": {"index": 8}, "pbrMetallicRoughness": {"baseColorFactor": [0.120, 0.110, 0.101, 1], "metallicFactor": 0, "roughnessFactor": 1, "baseColorTexture": {"index": 9}, "metallicRoughnessTexture": {"index": 8}}},
    "fresh rock": {"extras": {"stone": 1}, "normalTexture": {"index": 7}, "occlusionTexture": {"index": 8}, "pbrMetallicRoughness": {"baseColorFactor": [0.135, 0.104, 0.082, 1], "metallicFactor": 0, "roughnessFactor": 1, "baseColorTexture": {"index": 9}, "metallicRoughnessTexture": {"index": 8}}},
    "ore": {"extras": {"stone": 1}, "normalTexture": {"index": 7}, "occlusionTexture": {"index": 8}, "pbrMetallicRoughness": {"baseColorFactor": [0.125, 0.205, 0.215, 1], "metallicFactor": 0.6, "roughnessFactor": 0.45, "baseColorTexture": {"index": 9}, "metallicRoughnessTexture": {"index": 8}}},
    "rust": {"pbrMetallicRoughness": {**hull, "baseColorFactor": [0.55, 0.27, 0.13, 1], "roughnessFactor": 1.0}, **more},
    "machine": {"pbrMetallicRoughness": {**hull, "baseColorFactor": [0.92, 0.52, 0.08, 1], "roughnessFactor": 0.95}, **more},
    "molten": shine([1, 0.30, 0.05], 30), "light sodium": shine([1, 0.52, 0.16], 30)})


# ---- The rock -----------------------------------------------------------------------------------------
def lattice_noise(p, many):
    """Smooth, between -1 and 1; `many`: another number, another noise."""
    def value(c):
        h = (c[..., 0] * 0x9E3779B1 ^ c[..., 1] * 0x85EBCA77 ^ c[..., 2] * 0xC2B2AE3D ^ many * 0x27D4EB2F) & 0xFFFFFFFF
        h = ((h ^ h >> 15) * 0x2C1B3C6D) & 0xFFFFFFFF
        return ((h ^ h >> 13) & 0xFFFFFF) / 0x800000 - 1.0
    low = np.floor(p).astype(np.int64)
    f = p - low
    f = f * f * (3 - 2 * f)
    out = 0
    for k in range(8):
        o = np.array([k & 1, k >> 1 & 1, k >> 2])
        out = out + value(low + o) * np.prod(np.where(o, f, 1 - f), axis=-1)
    return out


def layers(p, count, many):
    return sum(lattice_noise(p * 2.03 ** i + 7.7 * i, many + i) * 0.5 ** i for i in range(count))


craters = []                                                # directions, how wide (as an angle), how deep in metres
for size in [0.42, 0.33, 0.27, 0.24, 0.20, 0.18] + list(rng.uniform(0.05, 0.15, 34)):
    craters.append((unit(rng.normal(size=3) * [1, 1, 1] - [0, 0, 0.35]), size, R * size * rng.uniform(0.16, 0.26)))


def bowls(d):
    """What the craters take away, and the rims they have thrown up."""
    out = np.zeros(len(d))
    for c, wide, deep in craters:
        x = np.arccos(np.clip(d @ c, -1, 1)) / wide
        out += np.where(x < 1, deep * (x * x - 1) + 0.22 * deep, 0.22 * deep * np.exp(-((x - 1) / 0.28) ** 2)) * (x < 2.2)
    return out


# book-begin: pit
def carved(d):
    """How far the ground is from the middle in the directions d, and whether somebody has dug there."""
    lump = d * np.array([1.0, 1.25, 1.1])
    r = R * (1 + 0.17 * layers(lump * 1.3, 2, 1) + 0.075 * layers(d * 3.7, 3, 11) - 0.055 * np.abs(layers(d * 6.1, 2, 21)) + 0.012 * layers(d * 19, 3, 31))
    r = r / np.sqrt((d[:, 0] / 1.13) ** 2 + (d[:, 1] / 0.93) ** 2 + d[:, 2] ** 2)
    r = r + bowls(d)
    # The pit goes down along the axis. How far out one is, in metres from that axis, says how deep it is there; and the depth goes down in steps, a wall and a road, a wall and a road.
    off = np.arccos(np.clip(d[:, 2], -1, 1))
    around = np.arctan2(d[:, 1], d[:, 0])
    share = off / PIT * (1 + 0.05 * np.sin(3 * around + 1) + 0.03 * np.sin(7 * around))
    floor = R * (0.30 + 0.72 * share ** 0.85)
    slope = floor / STEP + around / (2 * math.pi)                    # the roads wind down, one terrace in each round: so there is no jump where a round closes
    part = slope - np.floor(slope)
    terrace = STEP * (np.floor(slope) + np.clip((part - 0.5) / 0.5, 0, 1)) - STEP * around / (2 * math.pi)
    terrace = terrace + 1.3 * layers(d * 26, 2, 41)
    return np.minimum(terrace, r), terrace < r
# book-end: pit


def height(d):
    """The same, as a mean over five metres: a wall that is steeper than triangles are large would fall into shards."""
    r, dug = carved(d)
    side = np.cross(np.where(np.abs(d[:, 1:2]) < 0.9, [[0, 1.0, 0]], [[1.0, 0, 0]]), d)
    side /= np.linalg.norm(side, axis=1, keepdims=True)
    other = np.cross(d, side)
    for k in range(6):
        q = d + 0.012 * (math.cos(math.pi / 3 * k) * side + math.sin(math.pi / 3 * k) * other)
        r = r + carved(q / np.linalg.norm(q, axis=1, keepdims=True))[0]
    return r / 7, dug


# book-begin: finer
def finer(v, t, limit):
    """Cuts all edges that are longer than limit(their middle); neighbours agree, so nothing gapes."""
    while True:
        e = np.stack([t, t[:, [1, 2, 0]]], 2)
        key = np.sort(e, 2).reshape(-1, 2)
        ends, back = np.unique(key, axis=0, return_inverse=True)
        back = back.reshape(-1, 3)
        a, b = v[ends[:, 0]], v[ends[:, 1]]
        middle = (a + b) / 2
        most = limit(middle / np.linalg.norm(middle, axis=1, keepdims=True))
        apart = np.linalg.norm(a - b, axis=1) * R                   # seen from the middle: a wall alone is no reason to cut for ever
        long_ = (np.linalg.norm(a * carved(a)[0][:, None] - b * carved(b)[0][:, None], axis=1) > most) & (apart > 0.45 * most)
        if long_.sum() < 40 and len(t) > 5000:              # a handful that is a little too long may stay
            return v, t
        number = np.full(len(ends), -1)
        number[long_] = len(v) + np.arange(long_.sum())
        v = np.concatenate([v, middle[long_] / np.linalg.norm(middle[long_], axis=1, keepdims=True)])
        m = number[back]
        cut = m >= 0
        count = cut.sum(1)
        out = [t[count == 0]]
        for turn in range(3):                                       # one edge cut, or all but one: turned so that the odd one is the first
            q, n = np.roll(t, -turn, 1), np.roll(m, -turn, 1)
            one, two = (count == 1) & cut[:, turn], (count == 2) & ~cut[:, turn]
            A, B, C, D = q[one, 0], q[one, 1], q[one, 2], n[one, 0]
            out += [np.stack([A, D, C], 1), np.stack([D, B, C], 1)]
            A, B, C, E_, F = q[two, 0], q[two, 1], q[two, 2], n[two, 1], n[two, 2]
            out += [np.stack([A, B, E_], 1), np.stack([A, E_, F], 1), np.stack([F, E_, C], 1)]
        q, n = t[count == 3], m[count == 3]
        out += [np.stack([q[:, 0], n[:, 0], n[:, 2]], 1), np.stack([n[:, 0], q[:, 1], n[:, 1]], 1), np.stack([n[:, 2], n[:, 1], q[:, 2]], 1), n]
        t = np.concatenate(out)
# book-end: finer


def rock():
    g = (1 + math.sqrt(5)) / 2
    v = np.array([(-1, g, 0), (1, g, 0), (-1, -g, 0), (1, -g, 0), (0, -1, g), (0, 1, g), (0, -1, -g), (0, 1, -g), (g, 0, -1), (g, 0, 1), (-g, 0, -1), (-g, 0, 1)], float)
    v /= np.linalg.norm(v, axis=1, keepdims=True)
    t = np.array([(0, 11, 5), (0, 5, 1), (0, 1, 7), (0, 7, 10), (0, 10, 11), (1, 5, 9), (5, 11, 4), (11, 10, 2), (10, 7, 6), (7, 1, 8), (3, 9, 4), (3, 4, 2), (3, 2, 6), (3, 6, 8), (3, 8, 9), (4, 9, 5), (2, 4, 11), (6, 2, 10), (8, 6, 7), (9, 8, 1)])
    v, t = finer(v, t, lambda d: np.where(np.arccos(np.clip(d[:, 2], -1, 1)) < PIT * 1.12, 7.0, 15.0))
    r, dug = height(v)
    fresh = dug[t].sum(1) >= 2
    ends = np.concatenate([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]])
    for turn in range(40):                                          # whatever still looks away from its neighbours is pulled to the mean of those around it
        p = v * r[:, None]
        face = np.cross(p[t[:, 1]] - p[t[:, 0]], p[t[:, 2]] - p[t[:, 0]])
        n = np.stack([np.bincount(t.reshape(-1), np.repeat(face[:, k], 3), len(p)) for k in range(3)], 1)
        n /= np.linalg.norm(n, axis=1, keepdims=True)
        bad = np.unique(t[((face / np.linalg.norm(face, axis=1, keepdims=True))[:, None] * n[t]).sum(2).min(1) < 0.4])
        if len(bad) == 0:
            break
        around = np.bincount(ends[:, 0], r[ends[:, 1]], len(p)) / np.bincount(ends[:, 0], minlength=len(p))
        r[bad] = around[bad]
    print(f"the rock: {len(t)} triangles, {len(bad)} corners in shards after {turn} rounds")
    middle = p[t].mean(1)
    vein = np.abs(layers(middle / 95 + [0, 0, 3.1], 3, 61)) < 0.026    # thin sheets of ore, cut open by the pit
    for name, which in (("rock", ~fresh), ("fresh rock", fresh & ~vein), ("ore", fresh & vein)):
        some, back = np.unique(t[which], return_inverse=True)       # the normals are those of all faces, so that the seam between old and fresh rock is not seen
        q, m = p[some], n[some]
        side = np.cross(np.where(np.abs(m[:, 1:2]) < 0.9, [[0, 1.0, 0]], [[1.0, 0, 0]]), m)
        side /= np.linalg.norm(side, axis=1, keepdims=True)
        put(name, q, m, np.hstack([side, np.ones((len(q), 1))]), q[:, :2] / 40, back.reshape(-1))
    return p


rock_points = rock()


def ground(direction):
    """A place on the rock in that direction, and which way is up there."""
    d = unit(direction)
    e = 0.02
    side = unit(np.cross(d, Y if abs(d[1]) < 0.9 else X))
    other = np.cross(d, side)
    at = lambda q: unit(q) * height(unit(q)[None])[0][0]
    p = at(d)
    n = unit(np.cross(at(d + e * side) - p, at(d + e * other) - p))
    return p, n if n @ d > 0 else -n


def rim(angle, share=1.24):
    """Beside the pit: a place, outwards from the axis, along the rim, and up."""
    a = PIT * share
    p, _ = ground([math.sin(a) * math.cos(angle), math.sin(a) * math.sin(angle), math.cos(a)])
    out = np.array([math.cos(angle), math.sin(angle), 0.0])
    return p, out, np.array([-math.sin(angle), math.cos(angle), 0.0]), Z


# ---- The crown: six feet on the rim, a ring of girders over the pit, and what hangs from it ------------------------------
HIGH, WIDE = 520.0, 235.0
knots = [np.array([WIDE * math.cos(math.pi / 3 * i + 0.3), WIDE * math.sin(math.pi / 3 * i + 0.3), HIGH]) for i in range(6)]
for i, k in enumerate(knots):
    after = knots[(i + 1) % 6]
    lattice(k, after, 9, 14, 1.3, up=Z)
    lattice(k, [0, 0, HIGH + 34], 6.5, 12, 1.0, up=Z)
    foot, out, along, up = rim(math.pi / 3 * i + 0.3, 1.28)
    knee = np.array([foot[0] * 1.14, foot[1] * 1.14, 0.55 * HIGH + 0.45 * foot[2] + 60])
    lattice(knee, k, 8, 12, 1.3, up=along)
    lattice(foot - 8 * out, knee, 10, 11, 1.5, up=along)
    box("rust", foot + 2 * up, along, out, up, (26, 30, 15), 4)      # the foot, anchored
    box("machine", foot + 20 * up, along, out, up, (17, 20, 7), 3)
    small_things(foot + 17 * up, up, along, out, 22, 26, 10, (2, 9))
    for s in (-1, 1):
        tube("steel", foot + along * s * 20 + up * 14, foot + along * s * 34 - out * 6 - up * 34, 3.0, 1.2, n=10)
    box("hull lit", k, along, out, up, (15, 15, 17), 3)
    box("light red", k + up * 19, along, out, up, (1.6, 1.6, 1.2))
    for s in (-1, 1):                                               # floodlights that look down
        box("dark", k - up * 20 + along * 8 * s, along, out, up, (4, 3, 2), 0.4)
        box("light sodium", k - up * 22.3 + along * 8 * s, along, out, up, (3.4, 2.4, 0.3))

# The hub in the middle, the mast with its drill, and the hole where it works.
top = np.array([0, 0, HIGH + 34.0])
tube("machine", top - 22 * Z, top + 24 * Z, 34, 30, n=24)
tube("hull lit", top + 24 * Z, top + 46 * Z, 22, 20, n=24)
tube("steel", top + 46 * Z, top + 92 * Z, 3, 1, n=10)
box("light red", top + 93 * Z, X, Y, Z, (1.5, 1.5, 1.5))
small_things(top + 24 * Z, Z, X, Y, 27, 27, 26, (2, 9))
bottom = height(np.array([[0, 0, 1.0]]))[0][0]
lattice(top - 22 * Z, [0, 0, bottom + 78], 13, 22, 1.6, up=X)
for i in range(3):                                                  # what brings power down and slurry up
    a = 2.1 * i + 0.4
    o = np.array([math.cos(a), math.sin(a), 0]) * 17
    tube(("rust", "steel", "machine")[i], o + top - 22 * Z, o + [0, 0, bottom + 74], 3.4, n=12, caps=False)
tube("rust", (0, 0, bottom + 84), (0, 0, bottom + 52), 27, 30, n=24)
for i in range(6):
    a = math.pi / 3 * i
    o = np.array([math.cos(a), math.sin(a), 0])
    tube("steel", o * 24 + [0, 0, bottom + 66], o * 11 + [0, 0, bottom + 8], 6.5, 2.2, n=12)
    box("machine", o * 33 + [0, 0, bottom + 68], np.cross(Z, o), o, Z, (7, 5, 11), 1.2)
tube("steel", (0, 0, bottom + 52), (0, 0, bottom + 5), 11, 3, n=16)
q = np.linspace(0, 2 * math.pi, 40)[:-1]
for r0, material, z in ((17, "molten", 3.6), (44, "dark", 2.4)):    # the glowing hole, and slag around it
    ring = np.vstack([[0, 0, bottom + z], np.stack([r0 * (1 + 0.12 * np.sin(5 * q)) * np.cos(q), r0 * (1 + 0.12 * np.cos(4 * q)) * np.sin(q), np.full(39, bottom + z)], 1)])
    put(material, ring, np.tile(Z, (40, 1)), np.tile([1.0, 0, 0, 1], (40, 1)), ring[:, :2] / METRES, np.stack([np.zeros(39, int), 1 + np.arange(39), 1 + (np.arange(39) + 1) % 39], 1).reshape(-1))

# ---- On the terraces -------------------------------------------------------------------------------------------
# Nothing here has any weight: a machine of 100 tons presses on this rock like four kilograms, and would push itself off with its first bite. So all of them hold on to it,
# and up is wherever the rock ends: walkers with their feet drilled in, cutters on rails that are bolted on, lamps on anchored masts. The rest is done by ships (mine_shown.cpp).
def in_pit(share, a):
    t = PIT * share
    return ground([math.sin(t) * math.cos(a), math.sin(t) * math.sin(a), math.cos(t)])


taken_by = []                                               # places that somebody has, and how much room it needs


def is_free(p, room):
    """Not on top of others, and not where the light of the ships goes to and fro (mine_team in mine_shown.cpp)."""
    share, a = math.acos(p[2] / np.linalg.norm(p)) / PIT, math.atan2(p[1], p[0]) % (2 * math.pi)
    cut = any(abs(a - 0.3 - math.pi / 3 * (k + 1)) < 0.40 for k in range(4)) and 0.50 < share < 0.80
    return not cut and all(np.linalg.norm(p - q) > room + other for q, other in taken_by)


def walker(p, n, ahead, s):
    """Six legs, a body, and a head that cuts. False where its feet would find no hold."""
    f = unit(ahead - (ahead @ n) * n)
    side = np.cross(f, n)
    feet = [(k, z, *ground(p + side * k * 14 * s + f * z * 11 * s)) for k in (-1, 1) for z in (-1, 0, 1)]
    if max(abs((q - p) @ n) for _, _, q, _ in feet) > 8 * s:
        return False
    body = p + 9 * s * n
    box("machine", body, f, side, n, (7.5 * s, 3.8 * s, 2.4 * s), 0.9 * s)
    box("dark", body - 2.6 * s * n, f, side, n, (6 * s, 3 * s, 0.8 * s), 0.3)
    box("hull lit", body + 3.6 * s * n + 3.4 * s * f, f, side, n, (2.4 * s, 2.2 * s, 1.5 * s), 0.4)
    box("light sodium", body + 2.0 * s * n + 7.6 * s * f, f, side, n, (0.3, 2.6 * s, 0.4))
    for k in (-1, 1):
        tube("rust", body - f * 6 * s + side * k * 2 * s + 2.8 * s * n, body + f * 0.5 * s + side * k * 2 * s + 2.8 * s * n, 1.3 * s, n=10)
    for k, z, q, m in feet:
        hip = body + side * k * 3.8 * s + f * z * 5 * s
        knee = 0.45 * hip + 0.55 * q + n * 7.5 * s + side * k * 2.5 * s
        beam(hip, knee, 0.95 * s, "machine")
        beam(knee, q + m * 1.5, 0.75 * s)
        ball("dark", knee, 1.35 * s, 8)
        tube("dark", q - m * 0.5, q + m * 1.6 * s, 2.5 * s, 1.5 * s, n=10)
        tube("steel", q + m * 3 * s, q - m * 3, 0.55 * s, n=6)                          # the anchor, right through the foot
    bite, m = ground(p + f * 17 * s)
    beam(body + f * 7 * s, bite + m * 7 * s, 1.2 * s, "machine")
    tube("rust", bite + m * 7.5 * s, bite - m * 0.8, 3.6 * s, 1.8 * s, n=12)
    box("molten", bite + m * 0.4, f, np.cross(m, f), m, (2.6 * s, 2.6 * s, 0.25))
    return True


def rail(share, a0, a1, at):
    """Two rails on bolts, a cable beside them, and a cutter with a drum as high as a house. at: where on its way it is, 0 to 1."""
    many = int((a1 - a0) / 0.045)
    found = [in_pit(share, a0 + (a1 - a0) * i / many) for i in range(many + 1)]
    p, n = np.array([x[0] for x in found]), np.array([x[1] for x in found])
    for _ in range(3):                                                                    # a rail does not follow each bump
        n[1:-1] = (n[:-2] + 2 * n[1:-1] + n[2:]) / 4
    n /= np.linalg.norm(n, axis=1, keepdims=True)
    q = p + n * 6
    for _ in range(3):
        q[1:-1] = (q[:-2] + 2 * q[1:-1] + q[2:]) / 4
    way = np.gradient(q, axis=0)
    way /= np.linalg.norm(way, axis=1, keepdims=True)
    side = np.cross(way, n)
    for i in range(many + 1):
        for k in (-1, 1):
            beam(q[i] + side[i] * 2.4 * k, p[i] + side[i] * 4.5 * k - n[i] * 4, 0.45)
            if i < many:
                beam(q[i] + side[i] * 2.4 * k, q[i + 1] + side[i + 1] * 2.4 * k, 0.62)
        beam(q[i] - side[i] * 2.6, q[i] + side[i] * 2.6, 0.5)
        if i < many:
            beam(q[i] + side[i] * 4.4 - n[i], q[i + 1] + side[i + 1] * 4.4 - n[i + 1], 0.5, "rust")
    taken_by.extend((x, 8) for x in p)
    i = int(at * many)
    taken_by.append((p[i], 18))
    f, u = way[i], unit(n[i] - (n[i] @ way[i]) * way[i])
    s = np.cross(f, u)
    c = q[i] + u * 5
    box("dark", c - u * 3.2, f, s, u, (9, 3.6, 1.2), 0.4)
    box("machine", c, f, s, u, (8, 4.4, 2.8), 0.9)
    box("hull lit", c + u * 4 - f * 3, f, s, u, (3, 2.6, 1.6), 0.4)
    for k in (-1, 1):                                                                     # one drum on either side
        d = c + s * k * 15
        g, m = ground(d)
        d = g + m * 5.0
        beam(c + s * k * 4, d, 1.3, "machine")
        tube("rust", d - f * 7, d + f * 7, 5.6, n=18)
        for z in (-5.2, -1.8, 1.8, 5.2):
            tube("steel", d + f * (z - 0.5), d + f * (z + 0.5), 6.3, n=18)
        box("light sodium", c + s * k * 4.7 + u * 1.5, f, s, u, (3, 0.3, 0.5))


for share, a0, a1, at in ((0.93, 0.85, 2.15, 0.35), (0.90, 2.4, 3.7, 0.7), (0.43, 2.2, 3.9, 0.3), (0.41, 4.4, 5.9, 0.45), (0.90, 4.4, 5.5, 0.6)):
    rail(share, a0, a1, at)
count = 0
while count < 11:
    p, n = in_pit(rng.uniform(0.28, 1.02), rng.uniform(0.75, 5.6))      # not below the conveyors
    s = rng.uniform(0.95, 1.4)
    if is_free(p, 17 * s) and walker(p, n, unit(rng.normal(size=3)), s):
        taken_by.append((p, 17 * s))
        count += 1
for _ in range(60):
    p, n = in_pit(rng.uniform(0.25, 1.0), rng.uniform(0, 2 * math.pi))
    if not is_free(p, 1):
        continue
    f = unit(np.cross(n, X))
    beam(p - 3 * n, p + 15 * n, 0.45)
    box("light sodium", p + 15 * n, f, np.cross(n, f), n, (2.0, 0.8, 0.5))

# ---- Conveyors: covered bridges from the pit to the refinery -----------------------------------------------------
yard, out0, along0, _ = rim(0.0, 1.42)
yard = yard + 26 * Z - 20 * out0
for k, a in enumerate((-0.38, 0.0, 0.42)):
    d = [math.sin(PIT * 0.52) * math.cos(a), math.sin(PIT * 0.52) * math.sin(a), math.cos(PIT * 0.52)]
    low, _ = ground(d)
    high = yard + along0 * 46 * (k - 1) + 34 * Z
    under = max(ground(low + (high - low) * s)[0][2] - (low + (high - low) * s)[2] for s in np.arange(0.1, 0.85, 0.05))
    low, high = low + max(0, under + 9) * Z, high + max(0, 0.4 * under) * Z     # over the rim, on pylons
    way = unit(high - low)
    across = unit(np.cross(Z, way))
    long_ = np.linalg.norm(high - low)
    box("rust", (low + high) / 2 + 9 * Z, way, across, np.cross(way, across), (long_ / 2, 4.6, 4.2), 0.6)
    lattice(low + 2 * Z, high + 2 * Z, 5, int(long_ / 16), 0.6, up=Z)
    for s in np.arange(0.12, 1, 0.14):
        q = low + (high - low) * s
        box("light sodium", q + 13.6 * Z, way, across, Z, (1.4, 0.3, 0.3))
        g, _ = ground(q)
        if q[2] - g[2] > 12:
            for k in (-1, 1):
                beam(q + 4 * k * across, [*(q + 9 * k * across)[:2], g[2] - 8], 1.1, "rust")
    box("machine", low + 7 * Z, way, across, Z, (13, 11, 10), 2)
    tube("rust", low, low - (low[2] - ground(low)[0][2] + 4) * Z, 6, 9, n=14)                   # the shaft by which it comes up

# ---- The refinery, east of the pit ----------------------------------------------------------------------------
for i in range(-1, 2):
    p = yard + along0 * 62 * i + out0 * 12
    box("rust", p - 14 * Z, out0, along0, Z, (52, 29, 34), 4)
    box("hull lit" if i else "hull", p + out0 * 6 + 32 * Z, out0, along0, Z, (34, 24, 14), 3)
    box("machine", p - out0 * 38 + 30 * Z, out0, along0, Z, (12, 20, 11), 2)
    small_things(p + 46 * Z + out0 * 6, Z, out0, along0, 30, 20, 18, (2, 12))
    for s in (-1, 1):                                               # stacks where gas burns off
        q = p + out0 * 26 + along0 * 15 * s + 44 * Z
        tube("rust", q, q + (46 + 12 * i) * Z, 4.6, 3.4, n=14, caps=False)
        tube("dark", q + (44 + 12 * i) * Z, q + (47 + 12 * i) * Z, 4.4, 4.4, n=14)
        if s > 0:
            box("light red", q + (49 + 12 * i) * Z, X, Y, Z, (0.8, 0.8, 0.8))
for i in range(5):                                                  # silos
    for k in range(2):
        p = yard + out0 * (84 + 36 * k) + along0 * (-74 + 37 * i) - 34 * Z
        tube("hull" if (i + k) % 3 else "rust", p - 30 * Z, p + 58 * Z, 15.5, n=24, caps=False)
        ball("hull" if (i + k) % 3 else "rust", p + 58 * Z, 15.5, 20)
        for z in (-4, 16, 36):
            tube("steel", p + z * Z, p + (z + 1.6) * Z, 16.3, n=24)
        if k == 0:
            tube("steel", p + 66 * Z, p + 66 * Z - out0 * 40, 1.6, n=8)
        box("light sodium", p + 76 * Z, X, Y, Z, (1, 1, 0.4))
for i in range(9):
    z = -30 + 9 * i
    tube(("steel", "rust", "machine")[i % 3], yard + along0 * 96 + out0 * 40 + z * Z, yard - along0 * 96 + out0 * 40 + z * Z, rng.uniform(1.4, 3.2), n=10)

# ---- Where people live: blocks on the other side, with a name on them -----------------------------------------------
home, out1, along1, _ = rim(math.pi, 1.38)
for i in range(-3, 4):
    p = home + along1 * 31 * i + out1 * (4 if i % 2 else 16)
    h = (26, 38, 48, 58, 44, 34, 24)[i + 3]
    box("hull lit", p + (h - 22) * Z, along1, out1, Z, (13.5, 17, h), 1.6)
    box("hull", p + (2 * h - 20) * Z, along1, out1, Z, (9, 12, 3), 0.8)
    small_things(p + (2 * h - 18) * Z, Z, along1, out1, 8, 10, 6, (1.5, 8))
for i in range(-3, 3):
    tube("hull lit", home + along1 * (31 * i + 8) + out1 * 9 + 14 * Z, home + along1 * (31 * i + 25) + out1 * 9 + 14 * Z, 4, n=12, caps=False)
sign = home + out1 * -14 + 58 * Z
box("dark", sign, along1, Z, out1, (52, 9.5, 1.4), 0.4)
FONT["P"], FONT["W"], FONT["O"], FONT["M"] = "11110 10001 10001 11110 10000 10000 10000", "10001 10001 10001 10101 10101 11011 10001", "01110 10001 10001 10001 10001 10001 01110", "10001 11011 10101 10101 10001 10001 10001"
text_on("PELLWORM", sign - out1 * 1.8, -along1, Z, -out1, 2.0, "sign")

# ---- The pier: a boom to the north, pads, goods, two ships that load ore --------------------------------------------
root, out2, along2, _ = rim(math.pi / 2, 1.40)
root = root + 6 * Z
end = root + out2 * 380 + 40 * Z
lattice(root - out2 * 30, end, 15, 26, 1.5, up=Z)
box("rust", root - out2 * 6, along2, out2, Z, (30, 34, 26), 4)
way = unit(end - root)
box("dark", root + way * 190 + 17.5 * Z, along2, way, Z, (13, 188, 1.2), 0.3)
for i in range(7):
    s = 1 if i % 2 else -1
    p = root + way * (54 + 50 * i) + along2 * s * 41 + 17 * Z
    box("dark", p, along2, way, Z, (25, 20, 1.6), 0.6)
    beam(p - along2 * s * 24 - 2 * Z, root + way * (54 + 50 * i) + along2 * s * 12 - 14 * Z, 1.4)
    for k in range(4):
        c = p + along2 * (22 if k & 1 else -22) + way * (17 if k & 2 else -17) + 2 * Z
        box("light blue" if i % 3 else "light white", c, X, Y, Z, (0.9, 0.9, 0.4))
    if i in (1, 2, 5):
        boat(p + 4.4 * Z, way * (1 if i % 2 else -1), Z, 1.5, ("cargo red", "paint", "cargo green")[i % 3])
    elif i in (0, 4):
        containers(p + 1.6 * Z, along2, Z, way, (3, 2, 5))
for s in (-1, 1):
    freighter(root + way * (232 + 34 * s) + along2 * s * 88 - 34 * Z, way * s, Z)
    tube("steel", root + way * (232 + 34 * s) + along2 * s * 12, root + way * (232 + 34 * s) + along2 * s * 78 - 30 * Z, 2.6, n=10)
box("hull lit", end + 6 * Z, along2, way, Z, (22, 16, 20), 3)
box("light red", end + 28 * Z, X, Y, Z, (1.5, 1.5, 1.5))
for i in range(16):
    for s in (-1, 1):
        box("light sodium", root + way * (24 + 22 * i) + along2 * s * 13.5 + 19.5 * Z, along2, way, Z, (0.4, 1.2, 0.4))

# ---- Behind: the reactor and what cools it, in its own shadow --------------------------------------------------------
back, _ = ground([0.15, -0.35, -1])
b = unit(back)
side = unit(np.cross(b, Y))
over = np.cross(side, b)
lattice(back - 20 * b, back + 150 * b, 12, 10, 1.3, up=over)
tube("hull", back + 150 * b, back + 214 * b, 27, n=28)
tube("steel", back + 214 * b, back + 228 * b, 27, 17, n=28)
tube("light blue", back + 228 * b, back + 229 * b, 11, n=24)
for i in range(4):
    a = math.pi / 4 + i * math.pi / 2
    o = math.cos(a) * side + math.sin(a) * over
    beam(back + 100 * b, back + 100 * b + o * 175, 1.8)
    for k in range(4):
        box("radiator", back + 100 * b + o * (48 + 36 * k), np.cross(b, o), b, o, (0.7, 40, 16), 0.1)

mine = taken()

# A barge that brings ore up and out: a spine with six buckets, a cabin, two engines.
lattice((0, 0, -13), (0, 0, 13), 1.6, 8, 0.3, up=Y)
for i in range(3):
    for s in (-1, 1):
        box("rust", (s * 5.2, 0, -8.5 + 8.5 * i), X, Y, Z, (3.2, 3.0, 3.8), 0.8)
        box("fresh rock", (s * 5.2, 2.5, -8.5 + 8.5 * i), X, Y, Z, (2.7, 1.1, 3.3), 0.7)
box("machine", (0, 0.4, -16.5), X, Y, Z, (3.6, 2.8, 3.6), 1.0)
box("light warm", (0, 1.0, -20.1), X, Y, Z, (2.4, 0.5, 0.1))
box("dark", (0, 0, 15), X, Y, Z, (6.5, 2.4, 2.6), 0.6)
for s in (-1, 1):
    tube("dark", (4.2 * s, 0, 17), (4.2 * s, 0, 21), 1.8, 2.3, n=14, caps=False)
    tube("light sodium", (4.2 * s, 0, 18.0), (4.2 * s, 0, 18.2), 1.7, n=14)
hauler = taken()

# A ship that cuts with light: a heavy frame around a lamp of 12 metres, a cabin on one side, tanks on the other. It hovers, and gets smaller by nothing it cuts.
box("machine", (0, 0, 1), X, Y, Z, (4.2, 3.4, 9), 1.2)
box("dark", (0, 0, -9.5), X, Y, Z, (2.6, 2.6, 2.2), 0.6)
tube("steel", (0, 0, -7), (0, 0, -19), 1.7, 1.1, n=14)
for z in (-10.5, -13, -15.5, -18):
    tube("dark", (0, 0, z - 0.45), (0, 0, z + 0.45), 2.3, n=14)
tube("mark", (0, 0, -19), (0, 0, -19.3), 0.9, n=14)
for a in range(3):
    o = np.array([math.cos(2.0944 * a + 0.52), math.sin(2.0944 * a + 0.52), 0])
    beam(o * 3.6 - 6 * Z, o * 2.3 - 18 * Z, 0.4, "machine")
box("hull lit", (6.6, 1.6, -4), X, Y, Z, (2.3, 2.0, 3.6), 0.9)
box("light warm", (6.6, 2.1, -7.7), X, Y, Z, (1.5, 0.6, 0.1))
box("steel", (4.4, 0.8, -3), X, Y, Z, (1.0, 1.0, 1.6), 0.2)
for y in (-2.2, 2.2):
    tube("rust", (-6.4, y, -6), (-6.4, y, 7), 2.0, n=14)
box("steel", (-4.4, 0, 0), X, Y, Z, (0.8, 3, 1.2), 0.2)
for x in (-1, 1):                                                   # it is pushed back by what it boils off, so its engines look both ways
    for y in (-1, 1):
        tube("dark", (x * 8.6, y * 5.4, 3), (x * 8.6, y * 5.4, 9), 1.5, 1.9, n=12)
        beam((x * 3.6, y * 2.8, 5), (x * 8.6, y * 5.4, 6), 0.6)
        tube("light blue", (x * 8.6, y * 5.4, 9), (x * 8.6, y * 5.4, 9.1), 1.4, n=12)
miner = taken()

# What catches the pieces: a mouth of 24 metres, a sack of girders behind it, engines. Its mouth is at -Z.
for r0, r1, z0, z1 in ((12, 11.4, -13, -10.5), (11.4, 6, -10.5, 1)):
    tube("machine" if z0 == -13 else "rust", (0, 0, z0), (0, 0, z1), r0, r1, n=12, caps=False)
    tube("dark", (0, 0, z0), (0, 0, z1), r0 - 0.35, r1 - 0.35, n=12, caps=False, inside=True)
tube("dark", (0, 0, 1), (0, 0, 1.4), 6, n=12)
box("rust", (0, 0, 9), X, Y, Z, (6.2, 6.2, 7.6), 1.5)
for x in (-1, 1):
    for y in (-1, 1):
        beam((x * 6.3, y * 6.3, 1.5), (x * 6.3, y * 6.3, 16), 0.5)
        tube("dark", (x * 5, y * 5, 16), (x * 5, y * 5, 20), 1.6, 2.0, n=12)
        tube("light sodium", (x * 5, y * 5, 17.6), (x * 5, y * 5, 17.7), 1.5, n=12)
box("hull lit", (0, 7.4, 6), X, Y, Z, (2.4, 1.6, 3), 0.6)
for a in range(6):
    o = np.array([math.cos(math.pi / 3 * a), math.sin(math.pi / 3 * a), 0])
    box("light white", o * 12.1 - 12 * Z, np.cross(Z, o), o, Z, (0.9, 0.3, 0.5))

own = "station/textures/"
write(sys.argv[1], "mine", {"mine": mine, "hauler": hauler, "miner": miner, "catcher": taken()}, [own + n for n in ("plate_color.jpg", "plate_normal.png", "plate_orm.jpg", "hull_color.jpg", "hull_normal.png", "hull_orm.jpg", "hull_light.png")] +
      [f"textures/{n}" for n in ("rock_nor_gl.jpg", "rock_arm.jpg", "rock_diff.jpg")], "mine ", small=True)
