"""Builds the space station: a turning ring of 1.2 km where people live, with modules, tanks and radiators on it; a lattice ring inside; six spokes; a hub with a docking bay one can fly into,
antennas and a reactor. From boxes, tubes and beams, whose surfaces have coordinates in metres for the hull of panels.py.

    python3 tools/space/station.py assets/models/space/station

Writes station.gltf and station.bin: `station`, its axis along Z, its bay open towards +Z; and `boat`, a shuttle that flies towards -Z. Needs numpy.
"""
import math
import sys

import numpy as np

from girders import *           # noqa: F401,F403
from whole import must_be_whole

seed(1200)


# ---- The ring where people live ---------------------------------------------------------------------
SECTORS = 48


def street(a0, a1):
    """The side of the ring that looks at the hub, nine metres deep: two rows of houses, a path between them, trees, ribs over it. What keeps the air in is not seen; ships meet it (to_ring in station.cpp)."""
    floor, brim, w = 556, 547.2, 14.5
    wide = a1 - a0
    swept("dark", [(floor, -w), (floor, w)], a0, a1, 3)
    for s in (-1, 1):                                               # its walls, the line of light on its brim, and the edges of the path
        wall = [(brim, s * w), (floor, s * w)]
        swept("hull lit", wall if s < 0 else wall[::-1], a0, a1, 3)
        for material, r, z0, z1 in (("band", brim - 0.05, w + 0.5, w + 1.0), ("glow warm", floor - 0.1, 2.6, 2.85)):
            z = sorted((s * z0, s * z1))
            swept(material, [(r, z[0]), (r, z[1])], a0, a1, 3)
        x = a0 + 0.04 * wide
        while x < a1 - 0.10 * wide:                                 # houses as they come, here and there a garden instead
            half = min(rng.uniform(3.0, 6.5) / floor, (a1 - 0.03 * wide - x) / 2)
            p, out, along, up = frame_at(x + half, floor, s * 10.4)
            if rng.random() < 0.72:
                h = rng.uniform(1.4, 3.3)
                box(rng.choice(["hull lit", "hull lit", "hull", "dark"]), p - out * h, along, up, out, (half * floor - 0.5, rng.uniform(2.6, 3.7), h), 0.25)
                box("steel", p - out * (2 * h + 0.3) + along * rng.uniform(-1.5, 1.5), along, up, out, (0.8, 0.8, 0.35), 0.1)
                box(rng.choice(["glow warm", "glow warm", "glow blue", "glow sodium"]), p - out * 1.6 - up * s * 4.0, along, up, out, (rng.uniform(0.6, 1.8), 0.12, 0.25))
            else:
                box("soil", p - out * 0.2, along, up, out, (half * floor - 0.6, 3.4, 0.25), 0.1)
                for _ in range(4):
                    q, h = p + along * rng.uniform(-0.7, 0.7) * half * floor + up * rng.uniform(-2, 2), rng.uniform(2.2, 4.6)
                    tube("soil", q, q - out * h * 0.6, 0.16, 0.1, n=5, caps=False)
                    for _ in range(2):
                        leaves("leaf" if rng.random() < 0.7 else "leaf light", q - out * h * rng.uniform(0.6, 0.9) + along * rng.uniform(-0.2, 0.2) * h, h * rng.uniform(0.24, 0.36), 36)
            x += 2 * half + rng.uniform(0.4, 1.6) / floor
    for k in range(1, 6):                                           # ribs, with lamps on every second one
        p, out, along, up = frame_at(a0 + wide * k / 6, brim, 0)
        box("steel", p + out * 0.3, along, up, out, (0.35, w, 0.45), 0.08)
        if k % 2:
            box("glow warm", p + out * 0.9, along, up, out, (0.3, 1.6, 0.12))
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
    if i % 8 == 7:                                                  # a bulkhead, closed: six of them divide the street
        swept("hull lit", body[0:4], a0, a1, 3)
    else:                                                           # the side that looks at the hub is a street
        swept("hull lit" if i % 3 else "hull", body[0:2], a0, a1, 3)
        swept("steel", [(548, -18), (547.2, -16.5), (547.2, -14.5)], a0, a1, 3)
        swept("steel", [(547.2, 14.5), (547.2, 16.5), (548, 18)], a0, a1, 3)
        swept("hull lit" if i % 3 else "hull", body[2:4], a0, a1, 3)
        if not site:
            street(a0, a1)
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
    for x0, x1, row in letters("KESTREL"):                          # its old blocks, for their dice
        for _ in range(6):
            rng.integers(0, 16, 2)
    for c, _, _ in strokes("KESTREL"):
        quad("sign", *(frame_at(a + 3.0 * x / 114, 114.9, 189 + 3.0 * y)[0] for x, y in c), own=(0.3, 0.3))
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
    box("band", p - out * 0.6, along, up, out, (0.9, 58, 0.5))
    box("steel", p - out * 1.5 + along * 8, along, up, out, (1.2, 62, 2), 0.3)
    if i % 2:                                                       # berths
        box("dark", p - out * 6 + up * 6, along, up, out, (15, 26, 2), 0.4)
        for s in (-1, 1):
            box("glow blue", p - out * 8.3 + along * s * 13 + up * 6, along, up, out, (0.4, 24, 0.25))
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
    box("mark" if w % 4 else "glow blue", d * 47 + [0, 0, 136.3], l, d, (0, 0, 1), (3.1, 0.8, 0.3))
    if w % 2 == 0:
        box("paint", d * 57 + [0, 0, 136.3], l, d, (0, 0, 1), (3.0, 2.0, 0.25))
for w in range(8):
    b = 2 * math.pi * (w + 0.5) / 8
    d, l = np.array([math.cos(b), math.sin(b), 0]), np.array([-math.sin(b), math.cos(b), 0])
    box("hull", d * 17 + [0, 0, 137], l, unit(d + 0.35 * l), (0, 0, 1), (5.2, 13, 1.4), 0.5)
    box("glow warm", d * 33 + [0, 0, 137], l, d, (0, 0, 1), (4.5, 0.4, 0.6))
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
station = taken()
boat((0, 0, 0), (0, 0, -1), (0, 1, 0), 1.0, "cargo yellow")
shuttle = taken()
must_be_whole("boat", shuttle)
write(sys.argv[1], "station", {"station": station, "boat": shuttle}, [f"textures/{n}" for n in ("plate_color.jpg", "plate_normal.png", "plate_orm.jpg", "hull_color.jpg", "hull_normal.png", "hull_orm.jpg", "hull_light.png")])
