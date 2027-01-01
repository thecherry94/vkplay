"""The smaller stations around Kestrel, each with a purpose that one sees from afar, and the ships that fly between them.

    python3 tools/space/outposts.py assets/models/space

Writes outposts.gltf (wren, dipper, plover, siskin, rook, heron, swift, linnet, tarn, and harbour, Kestrel's) and craft.gltf (hauler, freighter, tanker, digger, liner, courier, cutter, ferry, yacht), and for each station ../../game/places/<name>.docks: where ships
stand, `dock x y z  outwards  longest  [how far straight on before one may turn]`. Metres; y is up. A craft looks along -Z. Needs numpy.
"""
import math
import os
import sys

os.environ.setdefault("OPENBLAS_NUM_THREADS", "1")
import numpy as np

from girders import *           # noqa: F401,F403
from girders import FONT
import harbour as drums
import quay as large
from whole import must_be_whole

X, Y, Z = np.eye(3)
V = lambda *p: np.array(p, float)
materials.update({"glass green": {"emissiveFactor": [0.05, 0.11, 0.06], "extensions": {"KHR_materials_emissive_strength": {"emissiveStrength": 1.0}}, "pbrMetallicRoughness": {"baseColorFactor": [0.05, 0.16, 0.07, 1], "metallicFactor": 0.1, "roughnessFactor": 0.12}},
                  "solar": {"pbrMetallicRoughness": {"baseColorFactor": [0.02, 0.035, 0.12, 1], "metallicFactor": 0.6, "roughnessFactor": 0.22}, "normalTexture": {"index": 1}},
                  "rust": tinted((0.55, 0.27, 0.13), 1.0), "white": tinted((1.0, 1.0, 1.0), 0.9), "algae": {"emissiveFactor": [0.05, 0.62, 0.16], "extensions": {"KHR_materials_emissive_strength": {"emissiveStrength": 0.55}}, "pbrMetallicRoughness": {"baseColorFactor": [0.03, 0.22, 0.07, 1], "metallicFactor": 0.0, "roughnessFactor": 0.10}}, "sunlit": shine([1, 0.93, 0.78], 160),
                  "blue paint": tinted((0.10, 0.22, 0.62), 0.9), "molten": shine([1, 0.30, 0.05], 26), "light sodium": shine([1, 0.52, 0.16], 26)})
FONT.update({"F": "11111 10000 10000 11110 10000 10000 10000", "K": "10001 10010 10100 11000 10100 10010 10001", "C": "01110 10001 10000 10000 10000 10001 01110", "A": "01110 10001 10001 11111 10001 10001 10001", "D": "11110 10001 10001 10001 10001 10001 11110", "H": "10001 10001 10001 11111 10001 10001 10001", "I": "01110 00100 00100 00100 00100 00100 01110", "N": "10001 11001 10101 10011 10001 10001 10001",
             "O": "01110 10001 10001 10001 10001 10001 01110", "P": "11110 10001 10001 11110 10000 10000 10000", "V": "10001 10001 10001 10001 10001 01010 00100", "W": "10001 10001 10001 10101 10101 11011 10001"})
polar = lambda a, r, y=0.0: V(r * math.cos(a), y, r * math.sin(a))
around = lambda a: (V(math.cos(a), 0, math.sin(a)), V(-math.sin(a), 0, math.cos(a)))
docks = []


def pier(root, out, long_, room, lit="light blue", clear=None):
    """An arm to which a ship is moored, with lights along it and a collar at its end. The ship stands before that."""
    out = unit(out)
    side = unit(np.cross(out, Y))
    end = root + out * long_
    lattice(root, end, 3.2, max(3, int(long_ / 9)), 0.45, up=Y)
    tube("steel", end, end + out * 5, 4.6, 3.6, n=16), tube("dark", end + out * 5, end + out * 6.5, 2.8, n=16)
    for k in range(4):
        box(lit, root + out * long_ * (k + 0.7) / 4 + 3.9 * Y, out, Y, side, (1.6, 0.25, 0.3))
    with own_dice():                            # the floor below it, from which its machines hang
        box("dark", root + out * long_ * 0.4 - 3.3 * Y, out, side, Y, (long_ * 0.3 + 0.4, 3.4, 0.12))
    small_things(root + out * long_ * 0.4 - 3.4 * Y, -Y, out, side, long_ * 0.3, 3.2, 4, (1, 3))
    # Along the pier, not across it: a long ship has its nose at the collar.
    docks.append((end + out * (12 + room / 2), out, room) + (() if clear is None else (clear,)))


def sign(name, at, out, cell=2.2, material="sign"):
    out = unit(out)
    # With a board behind it: from the other side one would read it the wrong way round.
    box("dark", np.asarray(at, float) - 0.7 * out, np.cross(Y, out), Y, out, ((6 * len(name) + 1) * cell / 2, 4.6 * cell, 0.3), 0.1)
    text_on(name, at, np.cross(Y, out), Y, out, cell, material)


def drum(at, y0, y1, r, sectors, lit=0.3, high=2.6):
    """An upright drum with plates on it: girders.armour stands along Z."""
    before = {m: len(p["p"]) for m, p in parts.items()}
    armour(y0, y1, r, sectors, lit, high)
    tube("dark", V(0, 0, y0 + 0.5), V(0, 0, y1 - 0.5), r - 0.4, n=sectors * 2)
    turn = np.array([[1, 0, 0], [0, 0, 1], [0, -1, 0]], np.float32)             # z becomes y, y becomes -z
    for m, p in parts.items():
        for i in range(before.get(m, 0), len(p["p"])):
            p["p"][i] = p["p"][i] @ turn.T + np.asarray(at, np.float32)
            p["n"][i] = p["n"][i] @ turn.T
            p["t"][i] = np.hstack([p["t"][i][:, :3] @ turn.T, p["t"][i][:, 3:]])


def ring_of(r, tube_r, y, pieces, material="hull", lit=True, cut=0.0):
    """A wheel out of straight pieces."""
    for k in range(pieces):
        a, b = 2 * math.pi * k / pieces, 2 * math.pi * (k + 1) / pieces
        p, q = polar(a, r, y), polar(b, r, y)
        along, out = unit(q - p), unit((p + q) / 2 - y * Y)
        half = np.linalg.norm(q - p) / 2 + 0.6
        box("hull lit" if lit and k % 5 else material, (p + q) / 2, along, Y, out, (half, tube_r, tube_r * 0.8), tube_r * 0.3)
        if k % 5 == 0:
            box("paint", (p + q) / 2, along, Y, out, (half * 0.4, tube_r * 1.06, tube_r * 0.86), 0.3)
        if k % 3 == 0:
            small_things((p + q) / 2 + Y * tube_r, Y, along, out, half * 0.7, tube_r * 0.4, 3, (0.8, 3))


def spine(y0, y1, r):
    tube("steel", y0 * Y, y1 * Y, r, n=20)
    for y in np.arange(y0 + 6, y1 - 4, 14):
        tube("dark", y * Y, (y + 2.2) * Y, r * 1.12, n=20)


def beacon(at, color="light red"):
    beam(at - 14 * Y, at, 0.35), box(color, at, X, Y, Z, (1.0, 1.0, 1.0), 0.2)


# ---- The six ---------------------------------------------------------------------------------------------------------------
def wren():
    """People live here: two wheels on one axle, gardens in the lower one."""
    spine(-150, 150, 11)
    drum(V(0, 0, 0), -34, 34, 27, 24, 0.6), drum(V(0, 0, 0), 96, 132, 20, 18, 0.5), drum(V(0, 0, 0), -128, -100, 18, 18, 0.2)
    for y, r, t in ((62, 150, 11), (-62, 176, 13)):
        ring_of(r, t, y, 44)
        for k in range(6):
            o, l = around(2 * math.pi * (k + 0.5) / 6)
            lattice(o * 11 + y * Y, o * (r - t * 0.7) + y * Y, 4.2, 12, 0.55, up=Y)
            tube("hull lit", o * 24 + y * Y, o * (r - t) + y * Y, 3.0, n=10)
    for k in range(6):
        o, l = around(2 * math.pi * k / 6)
        garden(o * 176 - 62 * Y + 11 * Y, Y, l, o, 26)
    for k in range(10):
        o, l = around(2 * math.pi * (k + 0.25) / 10)
        pier(o * 26 + (0 if k % 2 else 14) * Y, o, 60 + 14 * (k % 3), 40 if k % 3 else 60)
    for k in range(4):
        o, l = around(2 * math.pi * k / 4 + 0.4)
        pier(o * 18 + 114 * Y, o, 74, 175)
    for s in (-1, 1):
        solar_wing(V(s * 12, -140, 0), s * X, Z, 260, 34)
    sign("WREN", V(0, 116, 24), Z, 2.6), sign("WREN", V(0, 116, -24), -Z, 2.6)
    beacon(168 * Y), beacon(-160 * Y)


def dipper():
    """Ore becomes plates: hoppers, three furnaces that glow, slag, and what cools all of it."""
    lattice(V(-190, 0, 0), V(190, 0, 0), 24, 18, 1.5, up=Y)
    for x in (-95, 0, 95):
        tube("dark", V(x, -46, 0), V(x, 30, 0), 27, 31, n=28), tube("rust", V(x, 30, 0), V(x, 42, 0), 31, 24, n=28)
        tube("molten", V(x, 41.6, 0), V(x, 42.4, 0), 19, n=24), tube("rust", V(x, 42, 0), V(x, 62, 0), 24, 21, n=28, caps=False)
        for k in range(8):
            o, l = around(2 * math.pi * k / 8)
            box("machine" if k % 2 else "steel", V(x, -8, 0) + o * 31, l, Y, o, (5, 26, 3), 0.6)
            box("molten", V(x, 12 - 10 * (k % 3), 0) + o * 34.2, l, Y, o, (1.6, 3.4, 0.2))
        for k in range(3):
            tube("steel", V(x + 14 * (k - 1), 60, -8), V(x + 14 * (k - 1), 118 + 12 * k, -26), 4.2, 3.4, n=12)
            box("light red", V(x + 14 * (k - 1), 120 + 12 * k, -26), X, Y, Z, (0.9, 0.9, 0.9))
    for x in (-150, -48, 48, 150):                              # hoppers for ore
        tube("rust", V(x, 34, 44), V(x, 74, 44), 20, n=18), tube("rust", V(x, 34, 44), V(x, 8, 44), 20, 6, n=18)
        beam(V(x, 10, 40), V(x * 0.85, 26, 14), 2.6, "machine")
    for x in (-1, 1):                                           # what cools it
        for k in range(4):
            box("radiator", V(x * (226 + 9 * k), -10, 0), Z, Y, X, (74, 62, 0.9), 0.1)
        beam(V(x * 190, -10, 0), V(x * 262, -10, 0), 3.0)
    box("hull lit", V(0, -78, 0), X, Y, Z, (64, 20, 22), 3), box("hull", V(0, -104, 0), X, Y, Z, (44, 8, 16), 2)
    small_things(V(0, -58, 18), Y, X, Z, 50, 4, 16, (2, 7)), containers(V(-60, -128, 0), X, Y, Z, (4, 3, 6)), containers(V(60, -128, 0), X, Y, Z, (4, 3, 6))
    box("dark", V(0, -130, 0), X, Y, Z, (118, 1.6, 26), 0.4)
    for k in range(7):
        pier(V(-168 + 56 * k, 40, 66), Z + 0.12 * (k - 3) * X, 46, 60 if k % 2 else 175)
        pier(V(-168 + 56 * k, -84, -24), -Z + 0.12 * (k - 3) * X, 70, 175 if k % 3 == 0 else 60, "light sodium")
    sign("DIPPER", V(0, -78, 23), Z, 2.4), sign("DIPPER", V(0, -78, -23), -Z, 2.4)
    beacon(V(0, 160, 0))


def plover():
    """Food: long glass halls like the petals of a flower, and mirrors that turn the sun into them."""
    spine(-90, 120, 13), drum(V(0, 0, 0), -30, 30, 30, 24, 0.5), drum(V(0, 0, 0), 84, 118, 24, 20, 0.6)
    for k in range(8):
        o, l = around(2 * math.pi * k / 8)
        p = o * 128 - 6 * Y
        box("hull", p - 9 * Y, o, Y, l, (92, 3, 17), 1), box("soil", p - 5.6 * Y, o, Y, l, (90, 0.6, 15.6), 0.2)
        for x in np.arange(-84, 85, 7):                         # rows of green, seen through the roof
            for z in (-10.5, -3.5, 3.5, 10.5):
                if rng.random() < 0.9:
                    ball("leaf" if rng.random() < 0.6 else "leaf light", p + o * x + l * z - 2.6 * Y, rng.uniform(2.0, 3.0), 6, 0.8)
        for x in np.arange(-90, 91, 12):
            arc = [p + o * x + l * 16.5 * math.cos(a) + Y * (13 * math.sin(a) - 5) for a in np.linspace(0, math.pi, 8)]
            for a, b in zip(arc, arc[1:]):
                beam(a, b, 0.42, "white")
        for z in (-8, 0, 8):
            box("light pink" if False else "light white", p + l * z + (12.2 - abs(z) * 0.45) * Y, o, Y, l, (90, 0.18, 0.24))
        for z in (-16.5, 16.5):
            beam(p - o * 90 + l * z - 5 * Y, p + o * 90 + l * z - 5 * Y, 0.5, "white")
        box("white", p + o * 95, o, Y, l, (4, 9, 17), 1.5), box("light warm", p + o * 99.2, l, Y, o, (9, 1.0, 0.2))
        if k % 2 == 0:                                          # a mirror over every second one
            m = o * 150 + 70 * Y
            box("radiator", m, l, unit(Y + 0.8 * o), unit(-0.8 * Y + o), (34, 24, 0.6), 0.2), beam(o * 13 + 60 * Y, m, 1.1), beam(p + o * 40 + 12 * Y, m, 0.6)
    for k in range(12):
        o, l = around(2 * math.pi * (k + 0.5) / 12)
        pier(o * 26 + (100 if k % 2 else -58) * Y, o, 62, (175 if k % 4 == 1 else 60) if k % 2 else 40)
    sign("PLOVER", V(0, 101, 27), Z, 1.9), sign("PLOVER", V(0, 101, -27), -Z, 1.9)
    beacon(140 * Y)


def siskin():
    """Ice becomes fuel: spheres in a cage, a splitting tower, and nothing that could make a spark near them."""
    for i in range(3):
        for k in range(3):
            c = V((i - 1) * 86, 0, (k - 1) * 86)
            if i == 1 and k == 1:
                continue
            ball("white", c, 34, 26), tube("paint", c - 3 * Y, c + 3 * Y, 34.6, n=32)
            for a in range(4):
                o, l = around(math.pi / 2 * a + math.pi / 4)
                beam(c + o * 38 - 44 * Y, c + o * 38 + 44 * Y, 1.0)
            small_things(c + 33 * Y, Y, X, Z, 6, 6, 4, (1, 4))
    for y in (-44, 44):
        for i in range(4):
            x = (i - 1.5) * 86
            lattice(V(x, y, -129), V(x, y, 129), 3.4, 20, 0.5, up=Y), lattice(V(-129, y, x), V(129, y, x), 3.4, 20, 0.5, up=Y)
    tube("steel", -60 * Y, 112 * Y, 15, n=24)
    for y in np.arange(-50, 110, 16):
        tube("dark", y * Y, (y + 3) * Y, 17.4, n=24)
        for a in range(5):
            o, l = around(2 * math.pi * a / 5 + y)
            beam(o * 16 + y * Y, o * 40 + (y - 10) * Y, 0.9, "machine")
    drum(V(0, 0, 0), 112, 138, 24, 18, 0.7)
    for k in range(8):                                          # blocks of ice that wait
        c = V(rng.uniform(-100, 100), -74 - rng.uniform(0, 18), rng.uniform(-100, 100))
        box("white", c, unit(rng.normal(size=3)), Y, Z, tuple(rng.uniform(5, 12, 3)), 2.5)
    lattice(V(-120, -66, 0), V(120, -66, 0), 5, 18, 0.6, up=Y)
    for k in range(12):
        o, l = around(2 * math.pi * (k + 0.5) / 12)
        reach = 129 / max(abs(o[0]), abs(o[2]))
        pier(o * reach + (44 if k % 2 else -44) * Y, o, 52, 130 if k % 2 else 60, "light sodium")
    for s in (-1, 1):
        solar_wing(V(s * 16, 96, 0), s * X, Z, 230, 32)
    sign("SISKIN", V(0, 125, 27), Z, 1.9), sign("SISKIN", V(0, 125, -27), -Z, 1.9)
    beacon(160 * Y)


def rook():
    """Those who keep the peace: low, armoured, with a tower that looks everywhere."""
    for k in range(3):
        o, l = around(2 * math.pi * k / 3 + math.pi / 6)
        box("dark", o * 70, o, Y, l, (62, 13, 21), 5), box("hull lit", o * 70 + 14 * Y, o, Y, l, (50, 4, 15), 2), box("blue paint", o * 100, o, Y, l, (7, 14, 22), 3)
        box("dark", o * 100 - 12 * Y, l, Y, o, (16, 3, 26), 1)                     # a hangar: light in it, and a floor before it
        for z in (-1, 1):
            tube("steel", o * 132 + l * 11 * z, o * 146 + l * 11 * z, 2.4, 1.8, n=12), ball("dark", o * 129 + l * 11 * z, 5.2, 14)
        box("light blue", o * 127.5 - 3 * Y, l, Y, o, (12, 4.5, 0.3))
        small_things(o * 70 + 18 * Y, Y, o, l, 40, 10, 14, (1, 6))
    tube("dark", -26 * Y, 26 * Y, 34, n=6), tube("hull", 26 * Y, 58 * Y, 19, 13, n=6), drum(V(0, 0, 0), 58, 78, 21, 18, 0.9, 1.6)
    tube("steel", 78 * Y, 132 * Y, 2.2, 0.7, n=10)
    for y, r in ((92, 12), (106, 8)):
        tube("white", y * Y, (y + 1.0) * Y, r, n=24)
    for k in range(3):
        o, l = around(2 * math.pi * k / 3 - math.pi / 6)
        for n, z in enumerate((-24, 0, 24)):
            pier(o * 32 + l * z * 0.6 + (8 - 12 * (n % 2)) * Y, o + 0.35 * (n - 1) * l, 54, 40 if n != 1 else 60, "light blue")
        pier(o * 30 - 24 * Y, unit(o - 0.35 * Y), 60, 60, "light blue")
    sign("ROOK", 40 * Y + 19 * Z, Z, 1.6), sign("ROOK", 40 * Y - 19 * Z, -Z, 1.6)
    beacon(138 * Y, "light blue")


def heron():
    """Whatever nobody needs today: a long rack full of goods, with cranes that run along it."""
    lattice(V(0, 0, -210), V(0, 0, 210), 9, 26, 0.9, up=Y)
    for s in (-1, 1):
        for k in range(7):
            z = -180 + 60 * k
            box("dark", V(s * 38, -8, z), X, Y, Z, (27, 1.0, 27), 0.3), beam(V(s * 8, 0, z), V(s * 40, -8, z), 1.4)
            containers(V(s * 38, -7, z), X, Y, Z, (4, 1 + int(rng.integers(1, 5)), 10), 0.8)
            if rng.random() < 0.7:
                containers(V(s * 38, -9, z), X, -Y, Z, (4, 1 + int(rng.integers(1, 4)), 10), 0.8)
        for z in (-120 + 70 * s, 95 + 40 * s):                  # a crane over the rack
            for x in (12, 64):
                lattice(V(s * x, -6, z), V(s * x, 46, z), 2.2, 6, 0.45, up=Z)
            lattice(V(s * 8, 46, z), V(s * 72, 46, z), 2.6, 8, 0.5, up=Y)
            box("cargo yellow", V(s * 40, 44, z), X, Y, Z, (5, 3, 4), 0.5), beam(V(s * 40, 42, z), V(s * 40, 24, z), 0.3), box("cargo red", V(s * 40, 21, z), X, Y, Z, (5.8, 2.2, 2.2), 0.1)
            box("light sodium", V(s * 40, 48, z), X, Y, Z, (24, 0.3, 0.5))
    drum(V(0, 0, 0), 14, 52, 25, 20, 0.7), tube("steel", V(0, -40, 0), V(0, 80, 0), 7, n=14)
    for z in (-226, 226):
        box("hull lit", V(0, 0, z), X, Y, Z, (22, 14, 15), 3), box("paint", V(0, 0, z - math.copysign(16, z)), X, Y, Z, (22.8, 14.8, 1.5), 0.5)
        small_things(V(0, 14, z), Y, X, Z, 15, 9, 8, (1, 5))
    for s in (-1, 1):
        for k in range(8):
            pier(V(s * 66, 2 if k % 2 else -14, -196 + 56 * k), s * X, 34, 175 if k % 3 == 1 else 60, "light blue")
    for s in (-1, 1):
        solar_wing(V(0, 74, s * 8), s * Z, X, 200, 30)
    sign("HERON", V(0, 33, 28), Z, 2.2), sign("HERON", V(0, 33, -28), -Z, 2.2)
    beacon(V(0, 96, 0))


# ---- Kestrel's harbour, and what feeds and drives all of it -----------------------------------------------------------------------
def solar_wing(root, out, along, length, wide, rows=2):
    """Cells on both sides of a boom. root: where it begins; along: across the boom; the cells look at out x along."""
    out, along = unit(out), unit(along)
    face = unit(np.cross(out, along))
    lattice(root, root + out * length, 3.4, max(4, int(length / 14)), 0.5, up=face)
    many = max(1, int(length / 34))
    for k in range(many):
        for s in (-1, 1):
            for r in range(rows):
                c = root + out * (length * (k + 0.5) / many) + along * s * (5 + wide * (r + 0.5))
                box("solar", c + 0.25 * face, out, along, face, (length / many * 0.47, wide * 0.47, 0.25))
                box("steel", c - 0.35 * face, out, along, face, (length / many * 0.47, 0.5, 0.35))
            beam(root + out * (length * (k + 0.5) / many) + along * s * 4, root + out * (length * (k + 0.5) / many) + along * s * (5 + wide * rows), 0.35)
    box("light red", root + out * (length + 1), X, Y, Z, (0.9, 0.9, 0.9))


def farm_drum(a, b, r, turns=3):
    """A drum of ribs in which fields run round and round, as seen through its side. From a to b."""
    axis = unit(b - a)
    u = unit(np.cross(axis, Y if abs(axis[1]) < 0.9 else X))
    w = np.cross(axis, u)
    length = np.linalg.norm(b - a)
    on = lambda t, s, q: a + axis * s + q * (u * math.cos(t) + w * math.sin(t))
    tube("white", a - axis * 5, a, r * 1.04, n=36), tube("white", b, b + axis * 5, r * 1.04, n=36), tube("steel", a, b, r * 0.12, n=12)
    for k in range(18):
        t = 2 * math.pi * k / 18
        beam(on(t, 0, r), on(t, length, r), 0.4, "white")
    for k in range(1, int(length / 18)):
        s = length * k / int(length / 18)
        for i in range(18):
            beam(on(2 * math.pi * i / 18, s, r), on(2 * math.pi * (i + 1) / 18, s, r), 0.35, "white")
    # Three terraces along it, soil below and rows above, and a line of light over each.
    for k in range(turns):
        t = 2 * math.pi * k / turns
        out, side = u * math.cos(t) + w * math.sin(t), -u * math.sin(t) + w * math.cos(t)
        c = a + axis * length / 2 + out * r * 0.62
        box("hull", c + out * 1.4, side, axis, out, (r * 0.44, length / 2 - 1, 0.8), 0.2), box("soil", c + out * 0.3, side, axis, out, (r * 0.42, length / 2 - 2, 0.5))
        for s in np.arange(-length / 2 + 6, length / 2 - 4, 6.2):
            for x in np.arange(-0.36, 0.37, 0.18):
                if rng.random() < 0.92:
                    ball(["leaf", "leaf light", "leaf"][int(rng.integers(3))], c + axis * s + side * x * r - out * rng.uniform(0.8, 1.5), rng.uniform(1.7, 2.7), 6, 0.8)
        box("light pink", a + axis * length / 2 + out * r * 0.16, side, axis, out, (0.5, length / 2 - 3, 0.25))


def harbour():
    drums.harbour(docks, pier, sign, beacon, farm_drum, solar_wing)


def swift():
    """Power from the sun: four hundred mirrors that look at one point, where it is as hot as on the sun itself, and wings of cells for the rest."""
    lattice(V(0, -60, 0), V(0, 128, 0), 11, 18, 0.9, up=X), drum(V(0, 0, 0), -92, -58, 30, 24, 0.5), tube("dark", V(0, 128, 0), V(0, 134, 0), 15, n=24)
    tube("sunlit", V(0, 134, 0), V(0, 152, 0), 9, n=24), tube("steel", V(0, 152, 0), V(0, 158, 0), 13, 5, n=24)
    for k in range(6):
        o, l = around(math.pi / 3 * k)
        beam(o * 13 + 130 * Y, o * 13 + 154 * Y, 0.7), tube("machine", o * 22 - 90 * Y, o * 22 - 110 * Y, 7, n=14)
    focus = V(0, 143, 0)
    for ring in range(4, 14):
        many = int(5.6 * ring)
        for k in range(many):
            t = 2 * math.pi * (k + 0.5 * (ring % 2)) / many
            at = polar(t, 19.0 * ring, -44 + 0.0016 * (19.0 * ring) ** 2)
            look = unit(unit(focus - at) + V(0.25, 0.9, 0.3))
            side = unit(np.cross(look, V(0.1, 0, 1)))
            box("radiator", at, side, np.cross(look, side), look, (7.6, 7.6, 0.35), 0.1), beam(at - look * 0.5, at - look * 0.5 - 7 * Y, 0.35)
    for ring in (5, 9, 13):
        for k in range(48):
            a, b = polar(2 * math.pi * k / 48, 19.0 * ring, -52 + 0.0016 * (19.0 * ring) ** 2), polar(2 * math.pi * (k + 1) / 48, 19.0 * ring, -52 + 0.0016 * (19.0 * ring) ** 2)
            beam(a, b, 0.9)
    for k in range(12):
        o, l = around(math.pi / 6 * k)
        lattice(o * 20 - 58 * Y, o * 246 - 10 * Y, 4, 16, 0.5, up=Y)
    for s in (-1, 1):
        solar_wing(V(s * 30, -76, 0), s * X, Z, 330, 44)
    for k in range(8):
        o, l = around(2 * math.pi * (k + 0.5) / 8)
        pier(o * 24 - 88 * Y, unit(o - 0.3 * Y), 74, 175 if k % 4 == 0 else 64, "light sodium")
    sign("SWIFT", V(0, -75, 33), Z, 1.8), sign("SWIFT", V(0, -75, -33), -Z, 1.8)
    beacon(V(0, 176, 0))


def linnet():
    """Everything that grows: three drums with orchards, and tubes in which green water stands in the light."""
    spine(-120, 120, 12), drum(V(0, 0, 0), -22, 22, 30, 24, 0.6), drum(V(0, 0, 0), 84, 112, 24, 20, 0.6)
    for k in range(3):
        o, l = around(2 * math.pi * k / 3)
        c = o * 118
        farm_drum(c - l * 105 - 4 * Y, c + l * 105 - 4 * Y, 44)
        lattice(o * 28, o * 74, 6, 6, 0.6, up=Y)
    for k in range(3):                                          # algae: rows of tubes that glow green
        o, l = around(2 * math.pi * k / 3 + math.pi / 3)
        for i in range(9):
            x = (i - 4) * 12.5
            for y in (-62, -36):
                tube("algae", o * 58 + l * x + y * Y, o * 176 + l * x + y * Y, 4.4, n=16), tube("steel", o * 55 + l * x + y * Y, o * 58 + l * x + y * Y, 5.2, n=16), tube("steel", o * 176 + l * x + y * Y, o * 179 + l * x + y * Y, 5.2, n=16)
        for r in (58, 117, 176):
            beam(o * r - l * 58 - 49 * Y, o * r + l * 58 - 49 * Y, 1.3)
            for i in range(5):
                beam(o * r + l * (i - 2) * 25 - 66 * Y, o * r + l * (i - 2) * 25 - 31 * Y, 0.6)
        lattice(o * 12 - 49 * Y, o * 60 - 49 * Y, 5, 5, 0.6, up=Y), solar_wing(o * 26 + 98 * Y, o, l, 250, 36)
    for k in range(12):
        o, l = around(2 * math.pi * (k + 0.5) / 12)
        pier(o * 14 + (-108 if k % 2 else -92) * Y, unit(o - 0.25 * Y), 64, 175 if k % 4 == 1 else 64)
    sign("LINNET", V(0, 128, 14), Z, 1.9), sign("LINNET", V(0, 128, -14), -Z, 1.9)
    beacon(158 * Y)


# ---- The ships ----------------------------------------------------------------------------------------------------------------
def engines(at, r, light="light blue"):
    """Seen from behind a bell with light in it, and three collars around it; at: its middle, towards +Z. What it is fixed to may reach 0.3 r into it, or it hides the light."""
    at = np.asarray(at, float)
    bell(at, Z, 2.2 * r, 0.78 * r, r, light)
    for k in range(3):
        a, b, wide = at + Z * r * (0.4 + 0.6 * k), at + Z * r * (0.52 + 0.6 * k), r * (0.9 + 0.045 * k)
        tube("steel", a, b, wide, n=20, caps=False), flange("steel", a, -Z, wide, r * (0.81 + 0.06 * k)), flange("steel", b, Z, wide, r * (0.82 + 0.06 * k))


def cabin(at, size, paint):
    at = np.asarray(at, float)
    a, b, c = size
    box("hull", at, X, Y, Z, (a, b, c), min(a, b) * 0.35), box("dark", at + V(0, b * 0.35, -c * 0.99), X, Y, Z, (a * 0.72, b * 0.24, c * 0.06), 0.1)
    box("light warm", at + V(0, b * 0.35, -c * 1.06), X, Y, Z, (a * 0.62, b * 0.13, 0.05)), box(paint, at + V(0, b * 0.98, c * 0.2), X, Y, Z, (a * 0.55, b * 0.12, c * 0.6), 0.1)


def hauler():
    """46 metres: a cabin, a beam, and whatever fits under it."""
    cabin(V(0, 0.6, -18), (3.4, 2.9, 4.4), "cargo yellow"), lattice(V(0, 1.5, -14), V(0, 1.5, 14), 1.5, 9, 0.22, up=Y)
    for z in (-7.5, 5.5):
        for x in (-2.6, 2.6):
            box(rng.choice(["cargo red", "cargo blue", "cargo green", "hull"]), V(x, -1.8, z), Z, Y, X, (6.0, 2.2, 2.3), 0.12)
    box("hull", V(0, 0.4, 17.5), X, Y, Z, (4.6, 2.6, 4.2), 0.9), box("paint", V(0, 3.0, 17.5), X, Y, Z, (2.2, 0.3, 3.2), 0.1)
    for x in (-3.1, 3.1):
        engines(V(x, 0.2, 21.4), 1.5, "light warm")
        box("steel", V(1.9 * x, 0.4, 15.5), X, Y, Z, (2.2, 0.25, 2.6), 0.1), box("light red" if x < 0 else "light green", V(2.6 * x, 0.4, 15), X, Y, Z, (0.18, 0.18, 0.18))
    small_things(V(0, 3.0, 17), Y, X, Z, 2.6, 3, 5, (0.4, 1.4))


def freighter_craft():
    """165 metres: goods on both sides of a spine, a tower, four engines."""
    freighter(V(0, 0, 0), -Z, Y)
    for x in (-8, 8):
        for y in (-4.4, 4.4):
            flange("light blue", V(x, y, 73.8), Z, 3.12)
    box("light red", V(-9.2, 0, -52), X, Y, Z, (0.3, 0.6, 0.6)), box("light green", V(9.2, 0, -52), X, Y, Z, (0.3, 0.6, 0.6))


def tanker():
    """110 metres: five balls in a row, and rails around them that hold on to each ball, to the cabin and to the stern."""
    lattice(V(0, 0, -41.5), V(0, 0, 39.5), 2.6, 14, 0.42, up=Y)
    for k in range(5):
        c = V(0, 0, -31 + 15.6 * k)
        ball("white", c, 8.6, 24), tube("blue paint" if k % 2 else "paint", c - 0.9 * Z, c + 0.9 * Z, 8.75, n=30)
        for a in range(4):
            b = math.pi / 4 + a * math.pi / 2
            out, side = V(math.cos(b), math.sin(b), 0), V(-math.sin(b), math.cos(b), 0)
            rail = c + 9.2 * out
            beam(rail - 7.8 * Z, rail + (7.8 if k < 4 else 11.5) * Z, 0.3), box("steel", c + 8.95 * out, side, out, Z, (0.75, 0.5, 1.3), 0.15)
            if k == 0:
                at = V(4.2 * math.copysign(1, out[0]), 4.9 if out[1] > 0 else -1.9, -41.6)
                beam(rail - 7.8 * Z, at, 0.3), ball("steel", rail - 7.8 * Z, 0.42, 10)
    cabin(V(0, 1.5, -47), (5.6, 4.6, 6.4), "blue paint"), box("hull", V(0, 0, 45), X, Y, Z, (9.5, 6.4, 6.0), 1.6), small_things(V(0, 6.4, 45), Y, X, Z, 6, 4, 9, (0.6, 2.4))
    for x, y in ((-5.6, -2.2), (5.6, -2.2), (0, 3)):
        engines(V(x, y, 50.5), 2.5)


def digger():
    """34 metres: two arms with a cutter, and a hopper behind."""
    cabin(V(0, 2.4, -7.5), (2.6, 2.3, 3.4), "cargo yellow")
    box("rust", V(0, -0.4, 4), X, Y, Z, (5.0, 3.4, 7.6), 1.0), box("dark", V(0, 3.2, 4), X, Y, Z, (4.2, 0.4, 6.6), 0.1)
    box("dark", V(0, 1.5, -3.9), X, Y, Z, (2.0, 1.2, 1.6), 0.3), box("steel", V(0, 1.5, -3.85), X, Y, Z, (2.25, 1.45, 0.2), 0.05)        # what holds the cabin
    for k in range(12):
        ball("dark", V(rng.uniform(-3.4, 3.4), 3.5, rng.uniform(-1.6, 9.6)), rng.uniform(0.7, 1.5), 6)
    for x in (-1, 1):
        beam(V(4.4 * x, -1, -2), V(6.6 * x, -1.6, -11), 0.7, "machine"), beam(V(6.6 * x, -1.6, -11), V(3.6 * x, -1.9, -17), 0.55, "machine")
        ball("machine", V(6.6 * x, -1.6, -11), 0.95, 12)
        tube("steel", V(3.6 * x, -1.9, -17), V(3.4 * x, -1.9, -18.6), 1.1, 0.5, n=12), box("molten", V(3.4 * x, -1.9, -18.7), X, Y, Z, (0.3, 0.3, 0.15))
        engines(V(3.4 * x, -0.4, 11.4), 1.5, "light sodium"), box("light sodium", V(1.2 * x, 4.95, -9.5), X, Y, Z, (0.5, 0.3, 0.3))


def liner():
    """140 metres, white, with a thousand windows: people who can afford it."""
    outline = [(-71.2, 0.3), (-70, 1.2), (-62, 5.2), (-46, 8.6), (-10, 10.4), (34, 10.0), (56, 7.6), (66, 5.0)]
    for (z0, r0), (z1, r1) in zip(outline, outline[1:]):
        tube("white", V(0, 0, z0), V(0, 0, z1), r0, r1, n=28, caps=False)
    flange("white", V(0, 0, outline[0][0]), -Z, outline[0][1], n=28), flange("dark", V(0, 0, 66), Z, 5.0, n=28)
    for s in (-1, 1):
        for y in (-2.6, 0.2, 3.0):
            for z in np.arange(-44, 46, 2.6):
                r = np.interp(z, [p[0] for p in outline], [p[1] for p in outline])
                if rng.random() < 0.82:
                    x = math.sqrt(max(r * r - y * y, 0.1))
                    box("light warm", V(s * (x + 0.02), y, z), Z, Y, X, (0.75, 0.42, 0.08))
        box("white", V(s * 17, -1, 29), X, Y, Z, (9, 0.6, 8), 0.3), box("blue paint", V(s * 26, -1, 31), X, Y, Z, (0.6, 1.4, 10), 0.3), engines(V(s * 21, -1.2, 36), 3.4)
        tube("dark", V(s * 21, -1.2, 32.6), V(s * 21, -1.2, 36), 1.0, 2.65, n=20)
    # A garden under glass: its panes lie behind a frame of ribs and rails.
    box("glass green", V(0, 9.6, -12), X, Y, Z, (4.6, 2.0, 20), 0.9)
    for z in np.linspace(-31.1, 7.1, 9):
        box("white", V(0, 11.65, z), X, Y, Z, (3.8, 0.14, 0.2))
        for s in (-1, 1):
            box("white", V(4.18 * s, 11.18, z), V(s, -1, 0), V(s, 1, 0), Z, (0.72, 0.14, 0.2)), box("white", V(4.65 * s, 9.5, z), X, Y, Z, (0.14, 1.27, 0.2))
    for x, y in ((0, 11.65), (-3.72, 11.6), (3.72, 11.6), (-4.62, 10.72), (4.62, 10.72)):
        box("white", V(x, y, -12), X, Y, Z, (0.16, 0.16, 19.2))
    for s in (-1, 1):
        box("white", V(4.8 * s, 8.85, -12), X, Y, Z, (0.3, 0.75, 20.3), 0.1)
    for z, y in ((-32.05, 9.5), (8.05, 10.2)):
        box("white", V(0, y, z), X, Y, Z, (4.9, 0.4, 0.3), 0.1)
        for x in (-2.4, 0, 2.4):
            box("white", V(x, 10.1, z), X, Y, Z, (0.14, 0.66, 0.14))
    box("blue paint", V(0, 11, 42), X, Y, Z, (0.7, 6, 9), 0.3)
    engines(V(0, 0, 65), 4.2), tube("blue paint", V(0, 0, -47), V(0, 0, -46), 8.7, n=28), box("light white", V(0, 3.05, -66), X, unit(V(0, 1, -0.5)), unit(V(0, 0.5, 1)), (1.3, 0.3, 0.4))


def courier():
    """22 metres: almost only engine."""
    cabin(V(0, 0.2, -6.8), (1.5, 1.2, 3.4), "cargo green")
    box("hull", V(0, 0, 1.5), X, Y, Z, (2.0, 1.4, 5.6), 0.5), box("cargo green", V(0, 1.45, 2), X, Y, Z, (0.9, 0.12, 4.4), 0.05)
    for x in (-1, 1):
        box("steel", V(3.4 * x, 0.1, 4.6), X, Y, Z, (1.9, 0.16, 2.6), 0.08), tube("dark", V(4.6 * x, 0.1, 0.4), V(4.6 * x, 0.1, 7.6), 1.0, 1.15, n=16), engines(V(4.6 * x, 0.1, 7.4), 1.0)
        box("light red" if x < 0 else "light green", V(5.8 * x, 0.1, 3), X, Y, Z, (0.12, 0.12, 0.12))


def cutter():
    """19 metres, dark blue and white: somebody who may stop you."""
    box("blue paint", V(0, 0, 0), X, Y, Z, (1.7, 1.1, 6.4), 0.6), cabin(V(0, 0.5, -5.4), (1.25, 0.95, 2.8), "white"), box("white", V(0, 0.2, 0.6), X, Y, Z, (1.76, 0.24, 3.0), 0.05)
    box("dark", V(0, 1.18, 1.2), X, Y, Z, (1.3, 0.15, 0.42), 0.05)
    for x in (-1, 1):
        q = V(1.6 * x, 0.1, 1.0)
        box("blue paint", q + V(2.6 * x, -0.5, 1.6), unit(V(1, -0.22 * x, 0.0)), Y, Z, (2.7, 0.16, 2.2), 0.08), tube("dark", V(1.9 * x, -0.1, 0.6), V(1.9 * x, -0.1, 6.6), 0.95, 1.1, n=16), engines(V(1.9 * x, -0.1, 6.4), 0.95)
        tube("steel", V(4.9 * x, -1.1, -2.2), V(4.9 * x, -1.1, 1.6), 0.22, n=8), box("light blue", V(0.7 * x, 1.44, 1.2), X, Y, Z, (0.45, 0.14, 0.3))
        box("dark", V(4.9 * x, -0.82, 0.95), X, Y, Z, (0.13, 0.3, 0.6), 0.04)                          # its gun hangs on the wing


def ferry():
    """62 metres: a bus. Two decks of windows, a stripe, doors in its side."""
    box("white", V(0, 0, 0), X, Y, Z, (4.4, 3.6, 23), 1.5), cabin(V(0, 0.4, -25.4), (3.6, 2.8, 4.2), "cargo yellow")
    for s in (-1, 1):
        for y in (-1.1, 1.5):
            for z in np.arange(-20.4, 21, 2.2):
                box("light warm" if rng.random() < 0.85 else "dark", V(s * 4.42, y, z), Z, Y, X, (0.8, 0.55, 0.06))
        box("cargo yellow", V(s * 4.44, 0.2, 0), Z, Y, X, (21.5, 0.3, 0.05))
        for z in (-9.6, 10.2):
            box("steel", V(s * 4.6, -1.1, z), Z, Y, X, (1.5, 1.6, 0.35), 0.2), box("light green", V(s * 4.68, 0.66, z), Z, Y, X, (1.1, 0.12, 0.30))
        tube("dark", V(s * 6.2, -1.6, 11), V(s * 6.2, -1.6, 25), 1.9, 2.0, n=20), box("steel", V(s * 5, -1.4, 17), X, Y, Z, (1.2, 0.4, 4)), engines(V(s * 6.2, -1.6, 24.5), 1.8)
        box("light red" if s < 0 else "light green", V(s * 8.2, -1.6, 14), X, Y, Z, (0.15, 0.2, 0.2))
    box("hull", V(0, 3.7, 6), X, Y, Z, (2.6, 0.6, 12), 0.3), small_things(V(0, 4.2, 6), Y, X, Z, 2, 10, 9, (0.5, 1.6))


def yacht():
    """28 metres, long and flat, with a roof of glass: somebody's own."""
    outline = [(-14, 0.12), (-11, 0.9), (-6, 1.65), (1, 2.0), (7, 1.8), (11, 1.35)]
    radius = lambda z: np.interp(z, [p[0] for p in outline], [p[1] for p in outline])
    for (z0, r0), (z1, r1) in zip(outline, outline[1:]):
        tube("white", V(0, 0, z0), V(0, 0, z1), r0, r1, n=24, caps=False)
    flange("white", V(0, 0, -14), -Z, 0.12, n=24)
    box("dark", V(0, 1.55, -3.2), X, unit(V(0, 1, -0.1)), unit(V(0, 0.1, 1)), (0.95, 0.55, 4.4), 0.45)
    for s in (-1, 1):
        box("white", V(s * 3.9, -0.5, 5.2), unit(V(s, -0.16, 0.3)), Y, Z, (2.7, 0.14, 2.0), 0.06), box("blue paint", V(s * 6.46, -0.9, 6.3), X, Y, Z, (0.12, 0.7, 2.5), 0.05)        # swept back, and its end lies within the plate
        tube("white", V(s, -0.1, 7.4), V(s, -0.1, 10.95), 0.3, 0.68, n=20, caps=False), engines(V(s * 1.0, -0.1, 10.85), 0.85)
        for z0, z1 in ((-7, -6), (-6, 1), (1, 6)):              # a stripe that keeps to the hull
            a, b = V(s * radius(z0), 0.1, z0), V(s * radius(z1), 0.1, z1)
            box("blue paint", (a + b) / 2, b - a, Y, np.cross(b - a, Y), (np.linalg.norm(b - a) / 2 + 0.005, 0.12, 0.04))
        for z in (2.2, 3.4, 4.6, 5.8):                          # windows, each on the curve of the hull
            out = V(s * math.cos(0.6), math.sin(0.6), 0)
            box("light warm", out * radius(z) + z * Z, Z, np.cross(out, Z), out, (0.44, 0.19, 0.05))
        box("light red" if s < 0 else "light green", V(s * 6.6, -0.8, 5.2), X, Y, Z, (0.1, 0.1, 0.1))
    tube("dark", V(0, 0, 10.6), V(0, 0, 11), 1.35, n=24)


def frigate():
    """118 metres, dark blue and white: the Watch means it. Slabs of armour over a long keel, two double turrets, a bridge behind them, the name on both sides."""
    for s in (-1, 1):                                           # a bow like a wedge, out of slabs that lean
        box("blue paint", V(s * 4.6, 0.6, -30), unit(V(1, 0, 0.17 * s)), Y, unit(V(-0.17 * s, 0, 1)), (3.2, 4.2, 26), 1.0)
        across, ahead = unit(V(1, 0, 0.17 * s)), unit(V(-0.17 * s, 0, 1))
        box("white", V(s * 4.6, 1.2, -30) + across * s * 3.4 + ahead * 3.4, across, Y, ahead, (0.35, 1.0, 20), 0.1)        # on the slab, as far as the hull behind it
        box("blue paint", V(s * 7.4, 0, 14), X, Y, Z, (4.6, 5.4, 24), 1.4), box("dark", V(s * 11.6, -0.4, 16), X, Y, Z, (1.2, 3.4, 15), 0.5)
        box("white", V(s * 12.1, 2.6, 14), X, Y, Z, (0.3, 0.9, 22.4), 0.1)
        sign("WATCH", V(s * 12.95, -0.4, 16), s * X, 0.62)
        for z in np.arange(-6, 34, 3.1):
            box("light warm", V(s * 11.3, 4.7, z), Z, V(-s, 1, 0), V(s, 1, 0), (0.8, 0.32, 0.1))
        tube("steel", V(s * 9.4, -3.6, -4), V(s * 9.4, -3.6, -17), 0.55, 0.42, n=10), box("dark", V(s * 9.4, -3.6, 0), X, Y, Z, (1.5, 1.3, 5), 0.4)
        engines(V(s * 8.2, 0, 47), 3.4)
        box("light red" if s < 0 else "light green", V(s * 12.5, 2.6, 33.5), X, Y, Z, (0.25, 0.25, 0.4))
    box("dark", V(0, -1.6, -4), X, Y, Z, (4.4, 3.6, 50), 1.2), box("hull", V(0, 4.8, 8), X, Y, Z, (6.2, 1.8, 30), 0.8), box("hull", V(0, 0, 41), X, Y, Z, (11.5, 5.0, 7), 1.6)
    for z, y in ((-17, 6.0), (-2, 7.8)):                        # turrets
        tube("steel", V(0, y - 1.4, z), V(0, y, z), 3.0, n=20), box("blue paint", V(0, y + 1.1, z + 0.4), X, Y, Z, (2.7, 1.3, 3.2), 0.6)
        for x in (-1.1, 1.1):
            tube("steel", V(x, y + 1.2, z - 2.6), V(x, y + 1.6, z - 10.5), 0.42, 0.32, n=10)
    box("blue paint", V(0, 9.0, 14), X, Y, Z, (4.4, 3.0, 6.5), 1.0), box("light warm", V(0, 10.4, 7.45), X, Y, Z, (3.6, 0.45, 0.12)), box("white", V(0, 12.2, 15), X, Y, Z, (3.0, 0.5, 4.2), 0.2)
    tube("steel", V(0, 12, 17), V(0, 22, 18.5), 0.5, 0.15, n=8), box("steel", V(0, 17, 17.8), X, Y, Z, (2.8, 0.2, 0.4)), engines(V(0, 1.6, 47.5), 2.6)
    small_things(V(0, 6.6, 28), Y, X, Z, 5, 9, 16, (0.6, 2.6)), small_things(V(0, 5.0, 41), Y, X, Z, 9, 5, 12, (0.6, 2.2)), small_things(V(0, -5.2, 0), -Y, X, Z, 3, 34, 16, (0.6, 2.4))


materials.setdefault("machine", {"pbrMetallicRoughness": {**hull, "baseColorFactor": [0.92, 0.52, 0.08, 1], "roughnessFactor": 0.95}, **more})
materials.setdefault("light pink", shine([1, 0.42, 0.78], 14))
materials.setdefault("light green", shine([0.18, 1, 0.35], 16))
PLATES = [f"station/textures/{n}" for n in ("plate_color.jpg", "plate_normal.png", "plate_orm.jpg", "hull_color.jpg", "hull_normal.png", "hull_orm.jpg", "hull_light.png")]
MORE = [f"station/textures/{n}" for n in ("crate_color.jpg", "crate_normal.png", "crate_orm.jpg", "turf_color.jpg", "turf_normal.png", "turf_orm.jpg")]     # only the stations have these
def tarn():
    """Where one lands who has nowhere else to go: two old hulls and a stack of containers on a mast, welded together, half of the lamps out, one wing of cells torn off."""
    lattice(V(0, -70, 0), V(0, 62, 0), 7, 13, 0.8, up=X)
    drum(V(0, 0, 0), -34, -8, 19, 16, 0.10), drum(V(14, 0, 6), 6, 24, 12, 12, 0.22), tube("rust", V(14, 24, 6), V(14, 27, 6), 11.4, n=20)
    # what once was a freighter, moored for good
    for k in range(5):
        box(("hull", "rust", "hull", "paint", "dark")[k], V(-34 - 1.5 * (k % 2), -20, -44 + 21 * k), X, Y, Z, (9.0 - 0.6 * k, 8.0 - 0.7 * (k % 3), 9.6), 1.2)
    box("hull lit", V(-34, -9, -44), X, Y, Z, (5.5, 3.2, 6.0), 0.8), tube("machine", V(-34, -20, 52), V(-34, -20, 64), 7.5, 9.5, n=20), tube("dark", V(-34, -20, 64), V(-34, -20, 64.5), 8.8, n=20)
    for z in (-30, 20):
        beam(V(-25, -20, z), V(-8, -20, z * 0.4), 1.5), beam(V(-25, -14, z), V(-6, -4, z * 0.3), 0.8)
    for z in (-52, 6, 34):
        box("rust", V(-24.8, -18, z), Z, Y, X, (6.0, 5.0, 0.25), 0.05)
    # cabins out of containers, stairs between them, washing lines of cable
    for k in range(9):
        y, turn = 30 + 5.8 * (k // 3), 0.09 * (k * 7 % 5 - 2)
        along = V(math.cos(turn), 0, math.sin(turn))
        box(("cargo yellow", "rust", "cargo red", "white", "blue paint", "rust", "hull", "cargo red", "dark")[k], V(-13 + 13.5 * (k % 3), y, 3 * (k * 5 % 3)), along, Y, np.cross(along, Y), (6.1, 2.6, 2.6), 0.12)
        if k in (0, 4, 5, 7):
            box("light sodium", V(-13 + 13.5 * (k % 3), y + 0.4, 3 * (k * 5 % 3) + 2.75), along, Y, Z, (1.1, 0.6, 0.12))
    for a, b in ((V(-19, 34, 5), V(20, 44, 2)), (V(-12, 47, 3), V(15, 28, 12)), (V(-34, -8, -30), V(-8, 6, -4)), (V(0, 60, 0), V(24, 26, 10))):
        beam(a, b, 0.18)
    # cells: one wing whole, of the other only the frame
    solar_wing(V(8, -52, 0), X, Z, 78, 19)
    lattice(V(-6, -52, 0), V(-70, -47, 5), 2.6, 9, 0.4, up=Y)
    for k in (2, 5):
        box("solar", V(-18 - 9 * k, -50 + 0.3 * k, 9 + 2 * k), unit(V(1, 0.1 * k, 0.2)), unit(V(0, 0.3, 1)), Y, (3.6, 7.0, 0.15), 0.02)
    for k, (root, out, long_, room) in enumerate(((V(19, -20, 0), V(1, 0, 0.15), 34, 40), (V(6, -22, 18), V(0.25, 0, 1), 38, 40), (V(6, -22, -18), V(0.35, 0, -1), 44, 60))):
        pier(root, out, long_, room, "light sodium" if k < 2 else "dark")
    small_things(V(0, -8, 0), Y, X, Z, 15, 15, 9, (1, 5)), small_things(V(-34, -11.5, 10), Y, X, Z, 6, 26, 9, (1, 3))
    sign("TARN", V(-9, -13, 22.6), Z, 0.95), sign("TARN", V(-9, -13, -22.6), -Z, 0.95)
    beacon(V(0, 64, 0))


def quay():
    large.quay()
    docks.append((V(0, 0, 0), V(-1, 0, 0), 160))        # its one ship, the player's: src/game/life/docking.cpp


seed(2718)
stations, texts = {}, {}
for build in (wren, dipper, plover, siskin, rook, heron, harbour, swift, linnet, quay, tarn):
    docks.clear()
    build()
    name = build.__name__
    stations[name] = taken()
    print(f"{name}: {sum(sum(len(i) for i in m['i']) for m in stations[name].values()) // 3} triangles, {len(stations[name])} materials, {len(docks)} docks")
    if name == "harbour":
        for part in (drums.harbour_town, drums.harbour_solid):
            part()
            stations[part.__name__] = taken()
            print(f"{part.__name__}: {sum(sum(len(i) for i in m['i']) for m in stations[part.__name__].values()) // 3} triangles")
    texts[name] = (f"# Where ships stand at {name.capitalize()}, for src/game/life. Written by tools/space/outposts.py: change it there.\n" + "".join("dock " + " ".join(f"{x:.4g}" for x in (*at, *unit(out), room, *clear)) + "\n" for at, out, room, *clear in docks)).encode()
craft = {}
def tube_ring():
    """Of the highway: a slim hoop with a line of light inside. There are a hundred of them, and one looks through all of them."""
    for k in range(36):
        a, b = 2 * math.pi * k / 36, 2 * math.pi * (k + 1) / 36
        p, q = V(94 * math.cos(a), 94 * math.sin(a), 0), V(94 * math.cos(b), 94 * math.sin(b), 0)
        along, out = unit(q - p), unit(p + q)
        half = np.linalg.norm(q - p) / 2 + 0.1
        box("steel" if k % 9 else "dark", (p + q) / 2, along, Z, out, (half, 1.5 if k % 9 else 3.4, 0.7 if k % 9 else 1.8), 0.2)
        box("light blue", (p + q) / 2 - (0.76 if k % 9 else 1.86) * out, along, Z, out, (half * 0.86, 0.25, 0.12))


for name, build in (("tube_ring", tube_ring), ("hauler_craft", hauler), ("freighter_craft", freighter_craft), ("tanker", tanker), ("digger", digger), ("liner", liner), ("courier", courier), ("cutter", cutter), ("ferry", ferry), ("yacht", yacht), ("frigate", frigate)):
    seed(3141 + len(craft))                                   # each has dice of its own: whatever is added to one or to a station, the others stay as they have been measured
    build()
    craft[name] = taken()
    if "only=outposts" not in sys.argv:
        must_be_whole(name, craft[name])
    print(f"{name}: {sum(sum(len(i) for i in m['i']) for m in craft[name].values()) // 3} triangles, {len(craft[name])} materials")
places = os.path.join(sys.argv[1], "..", "..", "game", "places")
for name, text in texts.items():
    at = os.path.join(places, f"{name}.docks")
    if "--check" not in sys.argv:
        with open(at, "wb") as f:
            f.write(text)
    elif open(at, "rb").read() != text:
        sys.exit(f"{name}.docks: tools/space/outposts.py would write something else now")
# All of them share one of three berths (place_room in src/scenes/space/fight_shown.cpp). One vertex or material too many, and not a single one arrives: on 2026-12-30 that emptied Kestrel twice.
ROOM = {"vertices": 6_300_000 // 3, "triangles": 3_900_000 // 3, "materials": 660 // 3}
used = {"vertices": sum(m["count"] for o in stations.values() for m in o.values()), "triangles": sum(len(i) for o in stations.values() for m in o.values() for i in m["i"]) // 3, "materials": sum(len(o) for o in stations.values())}
print("of its berth:", ", ".join(f"{used[k]} of {ROOM[k]} {k}" for k in ROOM))
MOST = 40                                       # materials of one body: `parts` of kPostsRun, in the same file
if any(len(o) > MOST for o in stations.values()) or any(used[k] > ROOM[k] for k in ROOM):
    sys.exit("the stations do not fit into their berth: make place_room larger, here too")
which = [w for w in ("outposts", "craft") if f"only={w}" in sys.argv] or ["outposts", "craft"]
for name in which:
    if "--check" in sys.argv and len(which) > 1:
        sys.exit("--check one at a time: only=outposts, only=craft")
    write(sys.argv[1], name, stations if name == "outposts" else craft, PLATES + (MORE if name == "outposts" else []), f"{name} ", small=True)
