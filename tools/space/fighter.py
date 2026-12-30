"""The player's fighter: 18 m, a slender hull, two engines, wings that droop a little, two tilted fins.

  blender --background --factory-startup -t 4 --python tools/space/fighter.py -- <out folder> [size=2048] [draft=1]

Fixed by the game: nose along -z, the middle at the origin; engines at x = +-2.3, y = -0.1, ending at z = 8.6 with a
radius of 0.75; the gun for shells in the belly, a laser on each engine (`BAY`, `HATCH`: where they turn). The same input gives the same files.
"""
import math
import os
import random
import sys
import time

import bpy
import numpy as np
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kit
from shapes import *            # noqa: F401,F403
from yard import Ship, Smooth

T0 = time.time()


def log(text):
    print(f"[{time.time() - T0:6.1f} s] {text}", flush=True)


def shift(x, y, z):
    return Matrix.Translation((x, y, z))


CORE = {}       # large bodies a little smaller than they are: what lies inside of them nobody sees, and it is cut from others


def trimmed(thing, *names):
    return cut(thing, [CORE[n] for n in names], keep=True)


def turned(thing, angle, axis, at=(0, 0, 0)):
    return moved(thing, Matrix.Translation(at) @ Matrix.Rotation(angle, 4, axis))


# ---------------------------------------------------------------- the hull

#        z     half   chine  edge   top    flat   shoulder     bottom flat  belly's corner
HULL = [(-9.40, 0.15, -0.35, 0.025, -0.25, 0.06, 0.115, -0.28, -0.46, 0.05, 0.11, -0.43),
        (-8.90, 0.29, -0.31, 0.03, -0.10, 0.12, 0.22, -0.17, -0.55, 0.11, 0.21, -0.48),
        (-8.20, 0.45, -0.27, 0.04, 0.06, 0.18, 0.34, -0.06, -0.64, 0.17, 0.33, -0.52),
        (-7.00, 0.72, -0.20, 0.05, 0.33, 0.27, 0.54, 0.13, -0.80, 0.28, 0.54, -0.62),
        (-5.60, 0.97, -0.14, 0.06, 0.60, 0.40, 0.74, 0.36, -0.95, 0.40, 0.74, -0.72),
        (-3.80, 1.18, -0.10, 0.07, 0.86, 0.50, 0.92, 0.57, -1.06, 0.50, 0.90, -0.80),
        (-1.50, 1.33, -0.06, 0.08, 1.02, 0.56, 1.03, 0.70, -1.12, 0.58, 1.02, -0.84),
        (1.50, 1.41, -0.04, 0.08, 1.08, 0.60, 1.08, 0.74, -1.12, 0.62, 1.08, -0.84),
        (5.00, 1.30, -0.02, 0.08, 0.98, 0.56, 1.00, 0.68, -0.98, 0.56, 0.98, -0.72),
        (7.40, 0.94, 0.02, 0.07, 0.74, 0.42, 0.72, 0.50, -0.66, 0.40, 0.70, -0.46),
        (8.10, 0.80, 0.03, 0.06, 0.64, 0.36, 0.62, 0.44, -0.54, 0.34, 0.60, -0.38)]


def hull_ring(z):
    half, chine, edge, top, flat, sx, sy, bottom, bf, bx, by = between(HULL, z)
    right = rounded([(0, top), (flat, top), (sx, sy), (half, chine + edge), (half, chine - edge), (bx, by), (bf, bottom), (0, bottom)], [0.10, 0.12, 0.05, 0.05, 0.12, 0.10])
    return [(x, y, z) for x, y in right] + [(-x, y, z) for x, y in right[-2:0:-1]]


def ring_line(skin, z, a0=None, a1=None, middle=(0, 0.0), lean=0.0):
    """Across the whole hull, or from one angle (degrees) to another."""
    if a0 is None:
        points = [(math.radians(a), z) for a in np.arange(0, 360, 1.5)]
        return skin.line("around", points, 0.5, True, middle=middle)
    return skin.line("around", [(math.radians(a), z) for a in np.arange(a0, a1 + 0.1, 1.5)], 0.5, middle=middle)


def hatch(skin, view, a, b, w, l, corner=0.05):
    """A closed line around a lid; both sides of the ship if it is not on the middle line."""
    out = [skin.line(view, [(a + p, b + q) for p, q in rectangle(w, l, corner)], 0.07, True)]
    return out


def two(lines):
    """The same on the other side."""
    return lines + [[(Vector((-p.x, p.y, p.z)), Vector((-n.x, n.y, n.z))) for p, n in line] for line in lines]


def fuselage(ship):
    z = sorted(set(np.round(np.concatenate((np.arange(-9.4, -5, 0.4), np.arange(-5, 8.1, 0.65), [8.1])), 3)))
    whole = loft([hull_ring(q) for q in z])
    skin, smooth = Skin(whole), Smooth(whole)
    fat = grown(whole, 0.028)
    CORE["hull"] = grown(whole, -0.03)

    # --- the cockpit's opening and larger pockets
    sill = [(-0.20, -5.98), (0.20, -5.98), (0.58, -4.72), (0.58, -3.22), (-0.58, -3.22), (-0.58, -4.72)]
    cut(whole, loft([[(x, y, q) for x, q in sill] for y in (-0.30, 3.0)], "bay"))
    pockets, content = [], []

    def open_bay(view, a, b, w, l, depth, seed, corner=0.04, crowd=1.0, both=True, forward=(0, 0, -1)):
        where = getattr(skin, view)(a, b)
        for s in ((1, -1) if both else (1,)):
            m = frame(Vector((s * where[0].x, *where[0].yz)), Vector((s * where[1].x, *where[1].yz)), forward)
            pockets.append(moved(kit.pocket(w, l, depth, corner), m))
        content.append((moved(kit.bay(w - 0.01, l - 0.01, depth, seed, crowd), frame(where[0], where[1], forward)), both))

    # beside the spine: two long troughs full of pipes, with bridges across
    open_bay("top", 0.80, 0.55, 0.42, 1.55, 0.17, 11)
    open_bay("top", 0.80, 2.45, 0.42, 1.60, 0.17, 12)
    open_bay("top", 0.76, 5.05, 0.36, 1.10, 0.15, 13)
    # flanks, in front of the intakes and behind the nose
    open_bay("side", 0.22, -2.95, 0.20, 0.62, 0.12, 14, 0.03)
    open_bay("side", -0.52, -5.35, 0.24, 0.80, 0.12, 15, 0.04)
    open_bay("bottom", 0.0, 4.4, 0.50, 1.2, 0.16, 17, 0.06, both=False)

    # slits that let heat out
    slits = []

    def vent(view, a, b, w, l, many, depth=0.07, both=True, forward=(0, 0, -1), lean=0.6, stuff="dark"):
        where = getattr(skin, view)(a, b)
        for s in ((1, -1) if both else (1,)):
            m = frame(Vector((s * where[0].x, *where[0].yz)), Vector((s * where[1].x, *where[1].yz)), forward)
            pockets.append(moved(kit.pocket(w, l, depth, 0.015, "dark"), m))
        slits.append((moved(kit.louvres(w + 0.01, l, many, depth, stuff, lean), frame(where[0], where[1], forward)), both))

    vent("top", 0.27, -7.45, 0.22, 0.34, 5)
    vent("top", 0.86, -2.35, 0.26, 0.62, 8)
    vent("side", 0.36, -4.45, 0.16, 0.55, 8)
    vent("side", -0.44, -3.55, 0.26, 0.90, 11)
    vent("top", 0.70, 6.75, 0.34, 0.72, 9)
    vent("bottom", 0.62, -2.6, 0.30, 0.8, 10)
    vent("bottom", 0.60, 2.6, 0.34, 1.2, 14)
    # small nozzles for turning: a shallow scorched hollow with three of them
    for y, q, k in ((0.10, -7.55, 0), (-0.40, -7.45, 1)):
        where = skin.side(y, q)
        for s in (1, -1):
            pockets.append(moved(prism(rectangle(0.20, 0.46, 0.06), -0.05, 0.1, "heat"), frame(Vector((s * where[0].x, *where[0].yz)), Vector((s * where[1].x, *where[1].yz)))))
        m = frame(*where)
        for d in (-0.13, 0.0, 0.13):
            ship.add(moved(kit.thruster(0.052, 0.10), m @ shift(0, d, -0.02)), "thrusters", "frame", "half", limit=40)
    # the end of the hull: a hollow behind the last ring
    pockets.append(loft([[(p[0] * 0.80, 0.03 + (p[1] - 0.03) * 0.80, q) for p in hull_ring(8.1)] for q in (7.72, 8.5)], "dark"))
    pockets.append(loft([[(p[0] * 0.9, p[1] * 0.9 - 0.02, q) for p in hull_ring(-9.4)] for q in (-9.6, -9.33)], "dark"))
    gun_bay(ship, skin, fat, pockets)
    cut(whole, pockets)

    # --- joints between plates
    wide, fine = [], []
    for q in (-8.30, -6.35, -1.35, 1.38, 4.15, 6.15):
        wide.append((ring_line(skin, q), True))
    for q in (-7.05, -2.62, -0.25, 3.42, 7.35):
        fine.append((ring_line(skin, q), True))
    chine = lambda q: between(HULL, q)[1]
    for a, b in ((-8.30, -6.35), (-6.35, -1.35), (-1.35, 1.38), (1.38, 4.15), (4.15, 6.15), (6.15, 8.1)):
        n = max(2, int((b - a) / 0.35))
        for up in (0.085, -0.085):
            line = [skin.side(chine(q) + up, q) for q in np.linspace(a, b, n)]
            wide += [(l, False) for l in two([[p for p in line if p]])]
    longs = [("top", [(0.36, -8.3), (0.30, -7.05), (0.42, -6.35)]), ("top", [(0.0, -8.3), (0.0, -6.35)]), ("top", [(0.95, -2.62), (0.95, -1.35)]),
             ("top", [(0.52, -1.35), (0.52, 6.15), (0.40, 7.35)]), ("top", [(1.08, -1.35), (1.10, 1.38), (1.06, 4.15)]),
             ("bottom", [(0.0, -8.3), (0.0, -7.05)]), ("bottom", [(0.42, -7.05), (0.55, -6.35), (0.66, -1.35)]),
             ("bottom", [(0.40, 1.38), (0.40, 6.15), (0.0, 7.35)]), ("bottom", [(0.9, -1.35), (0.92, 1.38), (0.84, 4.15)]),
             ("side", [(0.12, -6.35), (0.30, -5.2), (0.42, -2.62)]), ("side", [(-0.52, -6.35), (-0.66, -4.6), (-0.66, -1.35)])]
    for view, pts in longs:
        line = skin.line(view, pts)
        fine += [(l, False) for l in (two([line]) if abs(pts[0][0]) > 0.01 or view == "side" else [line])]
    lids = hatch(skin, "top", 0.0, -7.68, 0.42, 0.62, 0.10) + two(hatch(skin, "side", 0.02, -5.75, 0.24, 0.55, 0.05) + hatch(skin, "side", -0.40, -6.35 + 0.42, 0.20, 0.46, 0.05)
           + hatch(skin, "side", 0.24, -3.85, 0.22, 0.62, 0.05) + hatch(skin, "side", -0.42, -2.35, 0.30, 0.95, 0.06) + hatch(skin, "side", -0.42, -4.55, 0.22, 0.50, 0.05)
           + hatch(skin, "top", 0.80, 3.80, 0.30, 0.42, 0.05) + hatch(skin, "top", 0.74, -1.80, 0.22, 0.32, 0.05))
    # doors of the nose wheel, with teeth at their ends
    teeth = [(0.30, -6.1), (0.30, -4.1), (0.15, -3.95), (0.0, -4.1), (-0.15, -3.95), (-0.30, -4.1), (-0.30, -6.1), (-0.15, -6.25), (0.0, -6.1), (0.15, -6.25)]
    lids.append(skin.line("bottom", teeth, 0.07, True))
    fine.append((skin.line("bottom", [(0.0, -6.1), (0.0, -4.1)]), False))
    tools = [groove(l, 0.034, 0.045, c) for l, c in wide] + [groove(l, 0.022, 0.03, c) for l, c in fine] + [groove(l, 0.018, 0.022, True) for l in lids]
    cut(whole, tools)
    ship.add(whole, "fuselage", "hull", "centre", skin=smooth)
    for thing, both in content + slits:
        ship.add(thing, "bays", "frame", "half" if both else "centre", tile=True)
    log("fuselage")

    # --- plates that lie on top
    plates = [armour(fat, [(0.20, -6.9), (0.44, -6.6), (0.86, -4.5), (1.02, -3.2), (0.72, -3.2), (0.66, -4.7), (0.30, -6.25)], "top", low=0.0, core=CORE["hull"]),
              armour(fat, [(1.00, -1.2), (1.30, -0.9), (1.32, 1.0), (1.06, 1.25)], "top", low=0.1, core=CORE["hull"]),
              armour(fat, [(1.03, 1.52), (1.30, 1.6), (1.24, 3.9), (1.00, 4.02)], "top", low=0.1, core=CORE["hull"])]
    for p in plates:
        ship.add(p, "armour", "hull", "both", skin=Smooth(fat))
    drop(fat)
    # bridges across the troughs
    for q in (-0.22, 1.50, 3.26, 4.52, 5.58):
        w = skin.top(0.79, q)
        ship.add(laid(prism(rectangle(0.50, 0.11, 0.02), -0.02, 0.022, "metal", 0.008), w), "straps", "frame", "half", tile=True)

    # --- the nose: a window for eyes that see heat, probes, an eye under the chin
    ship.add(lathe([(0, 0.0), (0.075, 0.0), (0.095, 0.02), (0.095, 0.12), (0, 0.12)], 20, (0, -0.35, -9.44), "steel"), "sensors", "frame", limit=40)
    ship.add(kit.ball((0, -0.35, -9.42), (0.062, 0.062, 0.062), "visor", 16, 10), "sensors", "frame", tile=True)
    for x, y, q, long in ((0.40, -0.20, -8.62, 0.85), (0.33, -0.44, -8.6, 0.55)):
        w = skin.side(y, q)[0]
        ship.add(pipe([(w.x - 0.03, y, q), (w.x + 0.09, y - 0.02, q - 0.10), (w.x + 0.09, y - 0.02, q - long)], 0.013, "steel", 8, 0.06), "sensors", "frame", "half", tile=True)
        ship.add(tube(0.022, 0.18, 10, (w.x + 0.09, y - 0.02, q - long * 0.62), "dark", 0.005), "sensors", "frame", "half", tile=True)
    chin = skin.bottom(0, -7.55)[0]
    ship.add(tube(0.20, 0.10, 24, (0, 0, -0.06), "dark", 0.02), "sensors", "frame", tile=True)
    moved(ship.parts[-1]["thing"], shift(*chin) @ Matrix.Rotation(math.pi / 2, 4, "X"))
    ship.add(kit.ball((0, chin.y - 0.09, -7.55), (0.155, 0.155, 0.155), "steel", 24, 14), "sensors", "frame")
    ship.add(turned(tube(0.075, 0.03, 18, (0, 0, 0.135), "visor", 0.006), math.radians(200), "X", (0, chin.y - 0.09, -7.55)), "sensors", "frame", tile=True)

    # --- small things: grips, steps, lamps, blades that listen
    for y, q in ((0.30, -4.95), (0.16, -5.0), (0.02, -5.05)):
        ship.add(laid(kit.grip(0.20, 0.035), skin.side(y, q)), "grips", "frame", "half", tile=True)
    for view, a, b, w, l in (("side", -0.05, -6.62, 0.018, 0.42), ("side", 0.50, -1.85, 0.018, 0.50)):
        ship.add(laid(kit.lamp(w, l, 0.016), getattr(skin, view)(a, b)), "strip lamps", "frame", "half", tile=True)
    ship.add(laid(kit.antenna(0.30, 0.26), skin.bottom(0, 3.35)), "antennas", "frame", tile=True)
    ship.add(laid(kit.antenna(0.22, 0.20), skin.bottom(0, 2.4)), "antennas", "frame", tile=True)
    ship.add(laid(kit.lamp(0.07, 0.07, 0.03), skin.bottom(0, 1.05)), "beacon below", "frame", tile=True)
    for a in (18, 52, 128, 162, 205, 245, 295, 335):                    # what holds the tail's ring, and bars across it
        w = skin.around(math.radians(a), 7.72, middle=(0, 0.03))
        ship.add(laid(box((0, 0, 0.012), (0.12, 0.34, 0.05), "steel", 0.014), w), "tail", "frame", tile=True)
        for d in (-0.11, 0.11):
            ship.add(laid(tube(0.022, 0.05, 8, (0, d, 0.01), "dark", 0.005), w), "tail", "frame", tile=True)
    for y in (-0.22, 0.34):
        ship.add(box((0, y, 7.98), (1.18 if y < 0 else 1.05, 0.045, 0.07), "steel", 0.012), "tail", "frame", tile=True)
    ship.add(joined([box((0, -0.40, 8.02), (0.44, 0.10, 0.10), "dark", 0.02), box((-0.14, -0.40, 8.075), (0.10, 0.05, 0.02), "orange"), box((0.14, -0.40, 8.075), (0.10, 0.05, 0.02), "orange")]), "tail", "frame", tile=True)
    # the tail: a grille, two small exhausts
    ship.add(moved(kit.louvres(1.3, 0.9, 9, 0.06, "steel", 0.8), shift(0, 0.05, 7.80) @ Matrix.Rotation(0, 4, "X")), "tail", "frame", tile=True)
    for x in (-0.3, 0.3):
        ship.add(lathe([(0.10, 0), (0.15, 0.02), (0.155, 0.42), (0.13, 0.44), (0.115, 0.40), (0.10, 0.1)], 20, (x, 0.08, 7.74), "heat"), "tail", "frame", limit=40)
        ship.add(tube(0.11, 0.02, 16, (x, 0.08, 7.80), "gap"), "tail", "frame", tile=True)
    return skin


# ---------------------------------------------------------------- the canopy

def canopy(ship, skin):
    W0, S1, S2 = Vector((0.26, 0.60, -6.12)), Vector((0.66, 0.80, -4.70)), Vector((0.66, 0.93, -3.20))
    H1, H2, R1, R2 = Vector((0.55, 1.20, -4.78)), Vector((0.53, 1.33, -3.20)), Vector((0.29, 1.40, -4.92)), Vector((0.27, 1.54, -3.20))
    other = lambda p: Vector((-p.x, p.y, p.z))
    # the raised rim between hull and glass
    low = [(0.36, 0.34, -6.42), (0.86, 0.48, -4.70), (0.86, 0.60, -3.05)]
    high = [(0.30, 0.61, -6.17), (0.70, 0.815, -4.70), (0.70, 0.945, -3.12)]
    rim = lambda pts: [Vector(p) for p in pts] + [other(Vector(p)) for p in pts[::-1]]
    collar = loft([rim(low), rim(high)])
    inside = [(-0.20, -5.98), (0.20, -5.98), (0.60, -4.72), (0.60, -3.24), (-0.60, -3.24), (-0.60, -4.72)]
    look = Skin(collar)
    cut(collar, loft([[(x, y, q) for x, q in inside] for y in (-0.30, 3.0)], "bay"))
    lines = [groove([p for p in (look.side(y, q) for y in np.linspace(0.62 + e, 0.95 + e, 9)) if p and p[0].x < 1.0], 0.02, 0.03) for q, e in ((-3.95, -0.08), (-5.3, -0.2))]
    cut(collar, lines + [mirrored(l) for l in lines])
    trimmed(collar, "hull")
    ship.add(collar, "collar", "hull", "centre")

    panes = [([W0, other(W0), other(R1), R1], False), ([W0, S1, H1], True), ([W0, H1, R1], True), ([S1, S2, H2, H1], True), ([H1, H2, R2, R1], True), ([R1, R2, other(R2), other(R1)], False)]
    for corners, both in panes:
        n = (corners[1] - corners[0]).cross(corners[2] - corners[0]).normalized()
        middle = sum(corners, Vector()) / len(corners)
        if n.dot(middle - Vector((0, 0.7, -4.2))) < 0:
            corners, n = corners[::-1], -n
        ship.add(body(corners, [tuple(range(len(corners)))], "glass", outward=False), "glass", "glass", "half" if both else "centre", tile=True)
    bars = [(W0, other(W0), 0.10, 0.07, False), (W0, S1, 0.075, 0.06, True), (S1, S2, 0.075, 0.06, True), (W0, R1, 0.06, 0.055, True), (R1, other(R1), 0.07, 0.06, False), (R1, H1, 0.08, 0.06, True),
            (H1, S1, 0.08, 0.06, True), (W0, H1, 0.04, 0.04, True), (H1, H2, 0.05, 0.05, True), (R1, R2, 0.05, 0.05, True)]
    centre = Vector((0, 0.75, -4.2))
    for a, b, w, t, both in bars:
        d = (b - a).normalized() * w * 0.35
        m = (a + b) / 2
        ship.add(beam(a - d, b + d, (m - Vector((0, 0.75, m.z))), w, t, "paint" if w > 0.06 else "dark", 0.7), "frames", "frame", "half" if both else "centre", limit=25)
    # the rear hoop: broad, with rollers and locks
    arch = [S2, H2, R2, other(R2), other(H2), other(S2)]
    ring = lambda grow, q: [Vector((p.x * grow, 0.9 + (p.y - 0.9) * grow, q)) for p in arch] + [Vector((p.x * (grow - 0.17), 0.9 + (p.y - 0.9) * (grow - 0.15), q)) for p in arch[::-1]]
    ship.add(loft([ring(1.03, -3.29), ring(1.07, -3.24), ring(1.07, -3.02), ring(1.04, -2.98)]), "hoop", "frame", limit=25)
    ship.add(loft([[Vector((p.x * 0.97, 0.9 + (p.y - 0.9) * 0.97, q)) for p in arch] + [Vector((-0.62, 0.3, q)), Vector((0.62, 0.3, q))] for q in (-3.10, -3.05)], "dark"), "cockpit", "frame", tile=True)
    for p in (S2, H2):
        ship.add(box(p + Vector((0.05, 0, 0.09)), (0.07, 0.09, 0.14), "steel", 0.015), "hoop", "frame", "half", tile=True)

    # --- inside
    inside_ = "cockpit"
    t = lambda *things: [ship.add(x, inside_, "frame", tile=True) for x in things]
    for thing in kit.pilot((0, 0.18, -3.86), 0.98):
        smooth = thing.data.materials and thing.data.polygons[0].material_index == NUMBER["helmet"] and len(thing.data.polygons) > 50
        ship.add(thing, "pilot", "frame", weight=1.6 if smooth else 1.0, tile=not smooth, limit=50)
    t(box((0, 0.46, -3.66), (0.46, 0.86, 0.12), "seat", 0.05, Matrix.Rotation(-0.12, 3, "X")), box((0, 0.95, -3.60), (0.30, 0.26, 0.12), "dark", 0.04), box((0, 0.05, -3.95), (0.48, 0.16, 0.56), "seat", 0.05),
      box((0.17, 1.00, -3.52), (0.045, 0.52, 0.05), "steel", 0.01), box((-0.17, 1.00, -3.52), (0.045, 0.52, 0.05), "steel", 0.01), box((0, 1.12, -3.56), (0.20, 0.07, 0.09), "orange", 0.02))
    # the board, its hood, screens
    t(loft([[(x * w, y, q) for x, y in ((-1, 0.10), (1, 0.10), (1, 0.50 + e), (0.75, 0.66 + e), (-0.75, 0.66 + e), (-1, 0.50 + e))] for q, w, e in ((-5.75, 0.24, -0.06), (-4.98, 0.50, 0.03), (-4.92, 0.50, 0.0))], "dark"))
    t(loft([[(x * w, y, q) for x, y in ((-1, 0.56 + e), (1, 0.56 + e), (0.8, 0.715 + e), (-0.8, 0.715 + e))] for q, w, e in ((-5.7, 0.22, -0.05), (-4.98, 0.46, 0.0), (-4.80, 0.44, -0.012))], "rubber"))
    for x, w, h in ((0.0, 0.26, 0.20), (-0.29, 0.20, 0.17), (0.29, 0.20, 0.17)):
        t(box((x, 0.47, -4.90), (w + 0.03, h + 0.03, 0.03), "dark", 0.008), box((x, 0.47, -4.883), (w, h, 0.012), "light"))
    t(box((0, 0.80, -4.95), (0.17, 0.13, 0.008), "glass"), box((0, 0.735, -4.95), (0.20, 0.02, 0.05), "steel", 0.005))
    c = random.Random(5)
    for s in (-1, 1):
        t(box((s * 0.46, 0.22, -4.15), (0.22, 0.42, 1.5), "dark", 0.02), box((s * 0.46, 0.436, -4.55), (0.13, 0.012, 0.26), "light"))
        for k in range(14):
            t(box((s * (0.40 + 0.05 * (k % 3)), 0.44, -4.32 + 0.05 * k), (0.022, 0.022 + 0.02 * c.random(), 0.026), c.choice(("steel", "orange", "metal", "red")), 0.004))
        t(pipe([(s * 0.33, 0.30, -4.24), (s * 0.31, 0.42, -4.22)], 0.018, "rubber", 8), kit.ball((s * 0.31, 0.44, -4.22), (0.025, 0.035, 0.03), "dark", 10, 6))
        t(pipe([(s * 0.57, 0.62, -5.0), (s * 0.60, 0.72, -4.5), (s * 0.60, 0.80, -3.3)], 0.016, "steel", 8))
    t(box((0, 1.40, -3.33), (0.30, 0.025, 0.03), "light"))
    t(box((0, -0.27, -4.5), (1.2, 0.03, 2.8), "bay"))
    log("canopy")


# ---------------------------------------------------------------- the spine

SPINE = [(-3.06, 0.60, 0.42, 1.56, 0.90), (-2.3, 0.52, 0.32, 1.56, 0.95), (-0.5, 0.44, 0.26, 1.52, 1.02), (2.5, 0.40, 0.23, 1.47, 1.04), (5.5, 0.34, 0.19, 1.30, 0.96), (7.5, 0.24, 0.13, 1.02, 0.74)]


def spine(ship, skin):
    def ring(z):
        w, t, top, base = between(SPINE, z)
        right = rounded([(0, top), (t, top), (w, base + 0.08), (w + 0.03, base - 0.30), (0, base - 0.30)], [0.06, 0.05, 0.0])
        return [(x, y, z) for x, y in right] + [(-x, y, z) for x, y in right[-2:0:-1]]
    ridge = loft([ring(q) for q in np.arange(-3.06, 7.501, 0.48)])
    look, smooth = Skin(ridge), Smooth(ridge)
    pockets, slits = [], []
    for q, l, many in ((-2.15, 0.70, 8), (5.95, 0.80, 10)):
        w = look.top(0, q)
        m = frame(*w)
        pockets.append(moved(kit.pocket(0.34 if q < 0 else 0.22, l, 0.09, 0.02, "dark"), m))
        slits.append(moved(kit.louvres(0.35 if q < 0 else 0.23, l, many, 0.09, "dark", 0.7), m))
    for q, l, s in ((0.6, 1.1, 21), (3.6, 0.9, 22)):            # openings in its flanks
        w = look.side(1.24, q)
        for k in (1, -1):
            pockets.append(moved(kit.pocket(0.20, l, 0.10, 0.03), frame(Vector((k * w[0].x, *w[0].yz)), Vector((k * w[1].x, *w[1].yz)))))
        ship.add(moved(kit.bay(0.19, l - 0.01, 0.10, s), frame(*w)), "bays", "frame", "half", tile=True)
    cut(ridge, pockets)
    lines = []
    for q in (-2.62, -1.55, -0.1, 1.38, 2.75, 4.35, 5.35, 6.55):
        w, t, top, base = between(SPINE, q)
        over = [(p, n) for p, n in (look.around(math.radians(a), q, middle=(0, 1.0)) for a in np.arange(-8, 188.1, 2)) if p.y > base - 0.12]
        lines.append(groove(thin(over, 0.0015), 0.026, 0.035))
    for x, a, b in ((0.0, -1.55, 1.38), (0.12, 2.75, 5.35)):
        for s in ((1, -1) if x else (1,)):
            lines.append(groove(look.line("top", [(s * x, a), (s * x, b)]), 0.018, 0.025))
    for q in (2.05,):
        lines.append(groove(look.line("top", rectangle_at(0, q, 0.26, 0.5, 0.05), closed=True), 0.018, 0.022, True))
    cut(ridge, lines)
    trimmed(ridge, "hull")
    ship.add(ridge, "spine", "hull", "centre", skin=smooth)
    ship.add(slits, "bays", "frame", tile=True)
    ship.add(laid(kit.antenna(0.42, 0.30), look.top(0, -0.8)), "antennas", "frame", tile=True)
    ship.add(laid(kit.antenna(0.26, 0.20), look.top(0, 4.75)), "antennas", "frame", tile=True)
    ship.add(laid(kit.lamp(0.07, 0.12, 0.05), look.top(0, 2.62)), "beacon above", "frame", tile=True)
    for a, b in ((-0.45, 1.25), (2.9, 5.2)):                             # rails to hold on to
        w = [look.top(0.17, q) for q in np.linspace(a, b, 5)]
        lift = [p + Vector((0.03, 0.055, 0)) for p, _ in w]
        ship.add(pipe([w[0][0] - Vector((0, 0.02, 0.0)), lift[0], *lift[1:-1], lift[-1], w[-1][0] - Vector((0, 0.02, 0))], 0.011, "steel", 6, 0.03), "rails", "frame", "half", tile=True)
        for p, h in zip(w[1:-1], lift[1:-1]):
            ship.add(pipe([p[0] - Vector((0, 0.02, 0)), h], 0.008, "steel", 5), "rails", "frame", "half", tile=True)
    ship.add(laid(joined([tube(0.13, 0.05, 24, (0, 0, -0.02), "dark", 0.01), kit.ball((0, 0, 0.03), (0.105, 0.105, 0.075), "helmet", 20, 10)]), look.top(0, 1.72)), "sensors", "frame", tile=True, limit=50)
    for q in (0.75, 1.0):
        ship.add(laid(tube(0.07, 0.045, 18, (0, 0, -0.01), "dark", 0.012), look.top(0.13 if q < 0.9 else -0.13, q)), "sensors", "frame", tile=True)
    log("spine")


def rectangle_at(a, b, w, l, corner):
    return [(a + p, b + q) for p, q in rectangle(w, l, corner)]


# ---------------------------------------------------------------- the deck between hull and engines, and the engines

def deck(ship):
    keys = [(-1.45, 0.12, -0.22), (-0.9, 0.34, -0.42), (0.5, 0.46, -0.56), (4.5, 0.44, -0.56), (6.6, 0.30, -0.42), (7.0, 0.20, -0.30)]
    def ring(z):
        top, low = between(keys, z)
        return [(x, y, z) for x, y in ((0.75, top), (1.35, top), (1.9, top - 0.02), (2.4, top - 0.06), (2.4, low + 0.05), (1.6, low), (0.75, low))]
    slab = loft([ring(q) for q in np.linspace(-1.45, 7.0, 14)])
    look, smooth = Skin(slab), Smooth(slab)
    pockets = []
    for x, q, w, l, d, s, stuff in ((1.40, 0.35, 0.22, 1.15, 0.14, 31, "bay"), (1.42, 6.1, 0.24, 0.7, 0.10, 0, "vent")):
        w0 = look.top(x, q)
        pockets.append(moved(kit.pocket(w, l, d, 0.03), frame(*w0)))
        ship.add(moved(kit.bay(w - 0.01, l - 0.01, d, s) if s else kit.louvres(w, l, 9, d, "steel"), frame(*w0)), "bays", "frame", "half", tile=True)
    cut(slab, pockets)
    lines = [groove(look.line("top", [(1.0, q), (2.2, q)]), 0.03, 0.04) for q in (-0.5, 1.38, 2.7, 4.9, 5.6)] + [groove(look.line("bottom", [(1.0, q), (2.2, q)]), 0.03, 0.04) for q in (0.2, 2.7, 5.2)]
    cut(slab, lines)
    trimmed(slab, "hull", "pod")
    ship.add(slab, "deck", "frame", "auto", skin=smooth)


#       z     cx    cy     half wide, half high, squareness
POD = [(-2.75, 2.24, -0.12, 0.60, 0.66, 6.0), (-1.2, 2.27, -0.11, 0.78, 0.80, 5.0), (1.0, 2.30, -0.10, 0.94, 0.93, 3.2), (3.0, 2.30, -0.10, 1.00, 1.00, 2.4), (5.2, 2.30, -0.10, 1.00, 1.00, 2.0), (7.18, 2.30, -0.10, 0.94, 0.94, 2.0)]


def pod_ring(z, less=0.0, sides=48):
    cx, cy, w, h, e = between(POD, z)
    out = []
    for k in range(sides):
        a = 2 * math.pi * k / sides
        c, s = math.cos(a), math.sin(a)
        r = (abs(c) ** e + abs(s) ** e) ** (-1 / e)
        out.append((cx + (w - less) * r * c, cy + (h - less) * r * s, z))
    return out


# The laser in the back of each engine. `src/scenes/space/mounts.cpp` knows these numbers: where lids, arms and lasers turn.
BAY = dict(x=2.30, half=0.60, front=-0.78, rear=1.62, floor=-0.02)        # its opening, seen from above, and its bottom
ARMS = (0.0, 0.16, 1.40)                    # what the arms turn around: an axis across the ship
LASER = (0.0, 0.34, 0.264)                  # what a laser turns around, as it lies in its bay; its arms are 1.15 m long


# book-begin: weapon-bay
def weapon_bay(ship, look, fat, pockets):
    """A bay with two lids, two arms that swing up, and a laser between their ends. The lids are things of their own on each side; both pairs of arms are one, and so is the laser, which is used twice."""
    x, half, front, rear, floor = (BAY[k] for k in ("x", "half", "front", "rear", "floor"))
    long, middle = rear - front, (front + rear) / 2
    pockets.append(loft([[(x + a * (half - 0.03), y, z) for a, z in ((-1, front + 0.03), (1, front + 0.03), (1, rear - 0.03), (-1, rear - 0.03))] for y in (floor, 1.6)], "bay"))
    inside = lambda *things, part="weapon bay": [ship.add(t, part, "frame", "half", tile=True) for t in things]
    # ribs around the walls, pipes along them, lamps that are seen when it opens
    for z in np.linspace(front + 0.22, rear - 0.22, 5):
        for s in (-1, 1):
            inside(box((x + s * (half - 0.045), 0.36, z), (0.035, 0.60, 0.06), "steel", 0.008))
        inside(box((x, floor + 0.02, z), (2 * half - 0.08, 0.045, 0.06), "steel", 0.008))
    for s in (-1, 1):
        for y, r, stuff in ((0.20, 0.022, "copper"), (0.27, 0.016, "steel"), (0.33, 0.026, "rubber")):
            inside(pipe([(x + s * (half - 0.07), y, front + 0.04), (x + s * (half - 0.07), y, rear - 0.04)], r, stuff, 8))
        ship.add(box((x + s * (half - 0.05), 0.55, middle), (0.016, 0.022, long - 0.35), "light"), "strip lamps", "frame", "half", tile=True)
        inside(tube(0.075, 0.09, 16, (0, 0, -0.045), "steel", 0.012))
        moved(ship.parts[-1]["thing"], shift(x + s * 0.54, ARMS[1], ARMS[2]) @ Matrix.Rotation(math.pi / 2, 4, "Y"))
    # the lids, each hinged at its outer edge
    for side, name in ((1, "right"), (-1, "left")):
        for out, which in ((1, "outer"), (-1, "inner")):
            thing = f"fighter_lid_{name}_{which}"
            a, b = x + out * 0.004, x + out * half
            lid = armour(fat, [(min(a, b), front), (max(a, b), front), (max(a, b), rear), (min(a, b), rear)], "top", low=0.4, core=CORE["pod"])
            things = [(lid, "armour", "hull", False)]
            for z in np.linspace(front + 0.16, rear - 0.16, 6):
                w = look.top((a + b) / 2, z)
                things.append((laid(box((0, 0, 0), (half - 0.07, 0.05, 0.035), "steel", 0.008), w, lift=-0.045), "lid ribs", "frame", True))
            for z in (front + 0.35, middle, rear - 0.35):
                w = look.top(b - out * 0.03, z)
                things.append((laid(tube(0.022, 0.16, 10, (0, 0, -0.08), "steel", 0.004), (w[0] - w[1] * 0.03, Vector((0, 0, 1)))), "lid ribs", "frame", True))
            hinge = look.top(b, middle)[0]
            ship.pivots[thing] = (side * b, hinge.y, middle)
            for t, part, sheet, tile in things:
                ship.add(t if side > 0 else mirrored(t), part, sheet, "centre", tile=tile, skin=Smooth(fat) if part == "armour" and side > 0 else None, moves=thing)
    # the arms: two beams beside the laser, an axle at each end, a ram between them
    arms = "fighter_arms"
    ship.pivots[arms] = ARMS
    low, high = Vector((x, *ARMS[1:])), Vector((x, *LASER[1:]))
    for s in (-1, 1):
        off = Vector((s * 0.365, 0, 0))
        ship.add(beam(low + off, high + off, (s, 0, 0), 0.16, 0.07, "steel", 0.7), "laser arms", "frame", "half", tile=True, moves=arms)
        ship.add(beam(low.lerp(high, 0.18) + off, low.lerp(high, 0.82) + off, (s, 0, 0), 0.085, 0.09, "dark", 0.8), "laser arms", "frame", "half", tile=True, moves=arms)
        for p in (low, high):
            ship.add(moved(tube(0.10, 0.10, 18, (0, 0, -0.05), "metal", 0.012), Matrix.Translation(p + off) @ Matrix.Rotation(math.pi / 2, 4, "Y")), "laser arms", "frame", "half", tile=True, moves=arms)
        ship.add(pipe([low + off + Vector((s * 0.060, 0.07, -0.08)), low.lerp(high, 0.5) + off + Vector((s * 0.065, 0.10, 0)), high + off + Vector((s * 0.060, 0.06, 0.08))], 0.016, "rubber", 8, 0.1), "laser arms", "frame", "half", tile=True, moves=arms)
    for t, r in ((0.0, 0.042), (0.42, 0.030)):
        ship.add(moved(tube(r, 0.76, 14, (0, 0, -0.38), "metal", 0.006), Matrix.Translation(low.lerp(high, t)) @ Matrix.Rotation(math.pi / 2, 4, "Y")), "laser arms", "frame", "half", tile=True, moves=arms)
    # the laser itself, along -z
    laser = "fighter_laser"
    ship.pivots[laser] = (x, *LASER[1:])
    at = Vector((x, *LASER[1:]))
    c = lambda z, w, h, cut_=0.32: [tuple(at + Vector((a, b, z))) for a, b in ((w, -h * (1 - cut_)), (w, h * (1 - cut_)), (w * (1 - cut_), h), (-w * (1 - cut_), h), (-w, h * (1 - cut_)), (-w, -h * (1 - cut_)), (-w * (1 - cut_), -h), (w * (1 - cut_), -h))]
    case = loft([c(-0.52, 0.18, 0.17), c(-0.46, 0.24, 0.22), c(0.10, 0.28, 0.26), c(0.72, 0.265, 0.235), c(1.02, 0.17, 0.14)], "paint")
    skin, smooth = Skin(case), Smooth(case)
    tools = [groove(skin.line("around", [(math.radians(a), at.z + q) for a in range(0, 360, 4)], 0.5, True, middle=(at.x, at.y)), 0.02, 0.022, True) for q in (-0.30, 0.18)]
    vents = [skin.top(at.x, at.z + 0.46)] + [skin.side(at.y, at.z + 0.46)]
    for k, w in enumerate(vents):
        for s in ((1,) if k == 0 else (1, -1)):
            m = frame(Vector((at.x + s * (w[0].x - at.x), *w[0].yz)), Vector((s * w[1].x, *w[1].yz)))
            tools.append(moved(kit.pocket(0.26, 0.44, 0.055, 0.02, "dark"), m))
            ship.add(moved(kit.louvres(0.26, 0.44, 9, 0.055, "steel"), m), "laser fins", "frame", "centre", tile=True, moves=laser)
    cut(case, tools)
    ship.add(case, "laser", "frame", "centre", skin=smooth, moves=laser)
    tip = lathe([(0.075, -0.93), (0.10, -0.95), (0.142, -0.95), (0.160, -0.93), (0.160, -0.82), (0.128, -0.80), (0.128, -0.70), (0.160, -0.68), (0.160, -0.60), (0.128, -0.58), (0.128, -0.50), (0.075, -0.50)], 24, tuple(at),
                ["gap", "heat", "heat", "heat", "heat", "steel", "steel", "metal", "metal", "steel", "steel", "gap"])
    ship.add(tip, "laser tip", "frame", "centre", tile=True, limit=30, moves=laser)
    ship.add(tube(0.10, 0.02, 20, tuple(at + Vector((0, 0, -0.90))), "visor"), "laser tip", "frame", "centre", tile=True, moves=laser)
    for s in (-1, 1):                                                   # what cools it, and a finder beside it
        ship.add(pipe([tuple(at + Vector(p)) for p in ((s * 0.18, 0.16, -0.44), (s * 0.18, 0.17, -0.60), (s * 0.12, 0.12, -0.74))], 0.026, "copper", 8, 0.05), "laser tip", "frame", "centre", tile=True, moves=laser)
    ship.add(tube(0.055, 0.34, 14, tuple(at + Vector((0, -0.215, -0.70))), "dark", 0.008), "laser tip", "frame", "centre", tile=True, moves=laser)
    for s in (-1, 1):                                                   # seen from behind: it is out
        ship.add(box(at + Vector((s * 0.085, 0, 1.025)), (0.05, 0.17, 0.02), "light"), "laser lamps", "frame", "centre", tile=True, moves=laser)
    ship.add(box(at + Vector((0, 0.265, -0.10)), (0.06, 0.02, 0.26), "light", 0.004), "strip lamps", "frame", "centre", tile=True, moves=laser)
# book-end: weapon-bay


def engine(ship):
    pod = loft([pod_ring(q) for q in np.concatenate((np.arange(-2.75, 3.0, 0.5), np.arange(3.0, 7.0, 0.95), [7.18]))])
    look, smooth = Skin(pod), Smooth(pod)
    fat = grown(pod, 0.03)
    CORE["pod"] = grown(pod, -0.03)
    middle = (2.3, -0.1)
    # the mouth: cut slanting, the upper lip in front; then the duct, down to the first fan
    cut(pod, laid(prism(rectangle(6, 6), 0, 5), (Vector((2.25, 0.55, -2.62)), Vector((0, -0.50, -1.0))), (0, 1, 0)))
    duct = loft([[(x, y, q) for x, y, _ in pod_ring(max(q, -2.75), less, 40)] for q, less in ((-3.6, 0.075), (-2.2, 0.075), (-1.7, 0.10), (-1.25, 0.14), (-0.95, 0.17))], "duct")
    cut(pod, duct)
    fan = [tube(0.80, 0.04, 28, (2.27, -0.11, -0.99), "gap"), lathe([(0.56, -0.10), (0.60, -0.13), (0.80, -0.10), (0.80, 0.0), (0.56, 0.0)], 36, (2.27, -0.11, -1.0), "steel"), lathe([(0, -0.34), (0.05, -0.32), (0.13, -0.18), (0.17, 0.0), (0, 0.0)], 20, (2.27, -0.11, -1.02), "steel")]
    for k in range(22):
        a = 2 * math.pi * k / 22
        blade_ = box((0.36, 0, 0), (0.46, 0.105, 0.012), "metal", 0, Matrix.Rotation(0.75, 3, "X"))
        fan.append(moved(blade_, shift(2.27, -0.11, -1.07) @ Matrix.Rotation(a, 4, "Z")))
    ship.add(fan, "fan", "frame", "half", tile=True)
    for q, less in ((-1.95, 0.10),):                      # struts across the mouth
        ship.add(box((2.26, -0.11, q), (1.5, 0.035, 0.22), "steel", 0.012), "fan", "frame", "half", tile=True)

    # bared ribs in front of the nozzle, all around; three plates cover part of them again
    cut(pod, lathe([(0.86, 5.62), (1.3, 5.62), (1.3, 7.00), (0.84, 7.00)], 48, (*middle, 0), "heat"))
    for k in range(9):
        z = 5.70 + 0.145 * k
        r = 0.955 - 0.004 * k
        ship.add(lathe([(0.84, z), (r - 0.012, z), (r, z + 0.012), (r, z + 0.045), (r - 0.012, z + 0.057), (0.84, z + 0.057)], 40, (*middle, 0), "heat"), "ribs", "frame", "half", tile=True, limit=30)
    c = random.Random(8)
    for k in range(14):                                                 # pipes along them
        a = math.radians(-60 + 360 * k / 14 + c.uniform(-6, 6))
        r = 0.955
        d = Vector((math.cos(a), math.sin(a), 0))
        o = Vector((*middle, 0))
        ship.add(pipe([o + d * 0.93 + Vector((0, 0, 5.55)), o + d * (r + 0.022) + Vector((0, 0, 5.72)), o + d * (r + 0.018) + Vector((0, 0, 6.92)), o + d * 0.90 + Vector((0, 0, 7.05))], c.choice((0.013, 0.018, 0.026)), c.choice(("steel", "copper", "steel", "dark")), 8), "ribs", "frame", "half", tile=True)
    for a0, a1, z0, z1 in ((52, 98, 5.50, 6.62), (108, 146, 5.50, 6.30), (-24, 14, 5.50, 6.45), (-120, -60, 5.5, 6.7)):
        rings = []
        for z, r in ((z0, 1.0), (z0 + 0.03, 1.022), (z1 - 0.03, 1.002), (z1, 0.985)):
            arc = [math.radians(a) for a in np.linspace(a0, a1, 9)]
            rings.append([(2.3 + r * math.cos(a), -0.1 + r * math.sin(a), z) for a in arc] + [(2.3 + (r - 0.035) * math.cos(a), -0.1 + (r - 0.035) * math.sin(a), z) for a in arc[::-1]])
        ship.add(loft(rings), "ribs' plates", "hull", "auto")

    pockets = []
    def open_at(angle, z, w, l, d, seed, vent=0):
        w0 = look.around(math.radians(angle), z, middle=middle)
        m = frame(*w0)
        pockets.append(moved(kit.pocket(w, l, d, 0.035, "dark" if vent else "bay"), m))
        ship.add(moved(kit.louvres(w, l, vent, d, "steel") if vent else kit.bay(w - 0.01, l - 0.01, d, seed), m), "bays", "frame", "half", tile=True)
    open_at(30, 0.35, 0.30, 0.9, 0.10, 0, 11)
    open_at(118, 3.55, 0.34, 1.15, 0.13, 42)
    open_at(38, 4.65, 0.30, 0.9, 0.12, 43)
    open_at(-90, 3.2, 0.5, 1.5, 0.14, 44)
    open_at(-60, 0.8, 0.30, 0.8, 0.09, 0, 9)
    lines = []
    for q, w in ((-1.45, 0.034), (-0.55, 0.022), (1.38, 0.034), (2.62, 0.022), (4.10, 0.034), (5.15, 0.022)):
        lines.append(groove(look.line("around", [(math.radians(a), q) for a in np.arange(0, 360, 3.75)], 0.5, True, middle=middle), w, 0.04, True))
    for a, z0, z1 in ((90, -1.45, -0.55), (72, 1.38, 4.1), (104, -0.55, 2.62), (90, 4.1, 5.6), (22, -1.9, 1.38), (15, 1.38, 5.6), (138, 1.38, 4.1), (-30, -1.45, 5.6), (-75, -1.45, 2.62), (-110, 1.38, 5.6)):
        lines.append(groove(look.line("around", [(math.radians(a), z0), (math.radians(a), z1)], 0.4, middle=middle), 0.024, 0.032))
    for a, z, da, l in ((90, 2.05, 9, 0.62), (52, 3.3, 8, 0.7), (118, 0.6, 7, 0.5), (0, 2.2, 7, 0.7), (-52, 2.4, 9, 0.8)):
        pts = [(math.radians(a + p * da), z + q * l / 2) for p, q in ((-0.7, -1), (0.7, -1), (1, -0.8), (1, 0.8), (0.7, 1), (-0.7, 1), (-1, 0.8), (-1, -0.8))]
        lines.append(groove(look.line("around", pts, 0.07, True, middle=middle), 0.018, 0.022, True))
    weapon_bay(ship, look, fat, pockets)
    cut(pod, pockets + lines)
    ship.add(pod, "pod", "hull", "auto", skin=smooth)
    # plates on top, and a lip of bare metal around the mouth
    ship.add(armour(fat, [(1.95, 2.82), (2.68, 2.82), (2.80, 2.95), (2.80, 3.9), (2.45, 3.9), (2.30, 3.72), (1.95, 3.72)], "top", low=0.4, core=CORE["pod"]), "armour", "hull", "both", skin=Smooth(fat))
    drop(fat)
    lip = loft([[(2.25 + (x - 2.25) * g, -0.12 + (y + 0.12) * g, -2.62 - 0.50 * (y - 0.55) + dz) for x, y, _ in pod_ring(-2.6, 0.0, 48)] for g, dz in ((1.012, 0.10), (1.012, 0.02), (0.96, -0.035), (0.90, 0.0), (0.88, 0.10))] , "metal", caps=False)
    ship.add(lip, "lip", "frame", "half", limit=50)
    # the nozzle
    # conduits on its inner shoulder, held by clamps; a hose goes over to the hull
    for a, r in ((141, 0.032), (148, 0.024), (153, 0.017)):
        line = [look.around(math.radians(a), q, middle=middle) for q in (-0.35, -0.15, 1.4, 3.0, 4.6, 5.40, 5.50)]
        pts = [line[0][0] - line[0][1] * 0.05] + [w + m * (r + 0.012) for w, m in line[1:-1]] + [line[-1][0] - line[-1][1] * 0.05]
        ship.add(pipe(pts, r, ("steel", "copper", "blanket")[(a - 141) // 5], 8, 0.08), "conduits", "frame", "half", tile=True)
    for q in (0.35, 1.15, 2.0, 2.85, 3.7, 4.5, 5.2):
        w, m = look.around(math.radians(146.5), q, middle=middle)
        ship.add(laid(box((0, 0, 0.03), (0.34, 0.045, 0.075), "dark", 0.012), (w, m)), "conduits", "frame", "half", tile=True)
    for q, r in ((-0.75, 0.045), (0.95, 0.03), (4.95, 0.036)):
        w = look.around(math.radians(150), q, middle=middle)[0]
        ship.add(pipe([w + Vector((0.12, -0.05, 0)), w + Vector((-0.12, 0.05, 0.02)), Vector((1.24, 0.62, q + 0.10)), Vector((1.02, 0.50, q + 0.12))], r, "rubber", 10, 0.14), "hoses", "frame", "half", tile=True)
        ship.add(laid(tube(r * 1.7, 0.06, 12, (0, 0, -0.02), "steel", 0.01), (w + Vector((-0.02, 0.0, 0)), Vector((-0.8, 0.6, 0)))), "hoses", "frame", "half", tile=True)
    ship.add(laid(kit.antenna(0.20, 0.20), look.around(math.radians(90), 5.32, middle=middle)), "antennas", "frame", "half", tile=True)
    parts = kit.nozzle(middle, 7.16, 8.6, 0.93, 0.765)
    ship.add(parts["petals"], "petals", "frame", "half", limit=30)
    ship.add(parts["inside"], "throat", "frame", "half", limit=30, weight=0.8)
    ship.add(parts["glow"], "glow", "glow", "half", tile=True, limit=40)
    ship.add(lathe([(0.80, 6.98), (0.955, 6.98), (0.97, 7.0), (0.97, 7.13), (0.955, 7.16), (0.80, 7.16)], 48, (*middle, 0), "steel"), "ribs", "frame", "half", limit=30)
    log("engine")
    return look


# ---------------------------------------------------------------- wings

#        x     front   rear   y      half thickness
WING = [(2.60, -1.75, 5.60, -0.17, 0.30), (3.10, -1.15, 5.72, -0.205, 0.285), (4.55, 1.02, 5.98, -0.32, 0.215), (6.92, 3.22, 6.45, -0.68, 0.085)]


def wing_at(x):
    return np.array([np.interp(x, [w[0] for w in WING], [w[k] for w in WING]) for k in range(1, 5)])


def wing(ship):
    def station(x):
        front, rear, y, t = wing_at(x)
        return ((x, y, front), (x, y, rear), (0.06, 1, 0), t)
    slab = kit.blade([station(x) for x in (2.60, 3.10, 3.83, 4.55, 5.35, 6.15, 6.92)])
    look, smooth = Skin(slab), Smooth(slab)
    fat = grown(slab, 0.022)
    CORE["wing"] = grown(slab, -0.02)
    along = lambda x, share: wing_at(x)[0] + (wing_at(x)[1] - wing_at(x)[0]) * share
    pockets = []

    def open_at(view, x, z, w, l, d, seed=0, vent=0, stuff="steel", forward=(0, 0, -1), lean=0.6):
        w0 = getattr(look, view)(x, z)
        m = frame(*w0, forward)
        pockets.append(moved(kit.pocket(w, l, d, 0.03, "dark" if vent else "bay"), m))
        ship.add(moved(kit.louvres(w, l, vent, d, stuff, lean) if vent else kit.bay(w - 0.01, l - 0.01, d, seed), m), "bays", "frame", "half", tile=True)
    # a radiator at the root, dense and dark; two narrow openings farther out
    open_at("top", 3.92, 2.75, 0.74, 1.30, 0.10, vent=15, stuff="steel", lean=0.95)
    open_at("top", 3.92, 1.35, 0.62, 0.42, 0.09, 51, forward=(1, 0, 0))
    open_at("top", 5.10, 5.22, 0.16, 0.95, 0.06, 52, forward=(1, 0, 0))
    open_at("bottom", 4.2, 3.6, 0.6, 1.2, 0.08, 53)
    cut(slab, pockets)
    lines = []
    joint = lambda view, pts, w=0.026, d=0.032: lines.append(groove(look.line(view, pts, 0.3), w, d))
    for view in ("top", "bottom"):
        joint(view, [(3.0, along(3.0, 0.055)), (4.55, along(4.55, 0.085)), (6.92, along(6.92, 0.14))], 0.034, 0.03)          # the front edge, bare metal
        joint(view, [(3.2, 4.72), (4.55, 4.92), (6.72, 5.62)], 0.05, 0.05)                                              # flaps
        joint(view, [(6.72, along(6.72, 0.0)), (6.72, along(6.72, 1.0))], 0.034, 0.03)                                    # the tip
        for x in (3.36, 5.02, 5.10 + 0.98):
            joint(view, [(x, 4.60 if x < 4 else 4.9), (x, along(x, 1.0) + 0.02)], 0.045, 0.05)
        joint(view, [(4.52, along(4.52, 0.085)), (4.52, 4.92)], 0.034, 0.035)
    joint("top", [(3.40, along(3.4, 0.07)), (3.40, 4.72)])
    joint("top", [(4.52, 2.35), (6.72, 4.08)])
    joint("top", [(5.62, along(5.62, 0.11)), (5.62, 5.27)])
    joint("top", [(4.52, 3.75), (5.62, 4.12), (6.72, 4.85)], 0.018, 0.022)
    joint("top", [(3.40, 0.98), (4.52, 1.75)], 0.018, 0.022)
    joint("bottom", [(3.40, 2.4), (6.72, 4.3)])
    joint("bottom", [(5.6, 2.3), (5.6, 5.3)])
    for view, x, z, w, l in (("top", 5.05, 3.02, 0.34, 0.46), ("top", 6.20, 4.32, 0.30, 0.34), ("top", 5.05, 4.38, 0.42, 0.30), ("bottom", 5.0, 3.5, 0.5, 0.5), ("top", 3.90, 3.98, 0.5, 0.42)):
        lines.append(groove(look.line(view, rectangle_at(x, z, w, l, 0.05), 0.07, True), 0.018, 0.02, True))
    cut(slab, lines)
    trimmed(slab, "pod")
    ship.add(slab, "wing", "frame", "auto", skin=smooth)
    # what lies on it
    ship.add(armour(fat, [(4.70, 1.75), (5.45, 2.40), (5.45, 2.95), (4.70, 2.42)], "top", low=-2, core=CORE["wing"]), "armour", "hull", "both", skin=Smooth(fat))
    ship.add(armour(fat, [(5.75, 4.42), (6.60, 4.85), (6.60, 5.42), (5.75, 5.14)], "top", low=-2, core=CORE["wing"]), "armour", "hull", "both", skin=Smooth(fat))
    ship.add(armour(fat, [(3.46, 4.24), (4.44, 4.24), (4.44, 4.60), (3.46, 4.52)], "top", low=-2, core=CORE["wing"]), "armour", "hull", "both", skin=Smooth(fat))
    drop(fat)
    # drives of the flaps: long low humps
    for x, z in ((4.10, 4.85), (5.55, 5.32), (6.35, 5.52)):
        y = look.top(x, z)[0].y
        rings = [[(x + w * a, y - 0.03 + h * b, z + q) for a, b in ((-1, 0), (-0.72, 0.8), (0, 1), (0.72, 0.8), (1, 0))] for q, w, h in ((-0.42, 0.02, 0.035), (-0.28, 0.055, 0.08), (0.25, 0.06, 0.095), (0.62, 0.04, 0.07), (0.80, 0.012, 0.035))]
        ship.add(loft(rings), "humps", "hull", "both")
        ship.add(pipe([(x + 0.085, y + 0.0, z - 0.30), (x + 0.085, y + 0.028, z - 0.2), (x + 0.085, y + 0.028, z + 0.12), (x + 0.02, y + 0.028, z + 0.2)], 0.012, "steel", 8), "humps' pipes", "frame", "half", tile=True)
    # the tip: a slim body with a lamp in front and small nozzles behind
    front, rear, y, _ = wing_at(6.92)
    tip = lathe([(0, front - 0.62), (0.045, front - 0.60), (0.095, front - 0.35), (0.125, front + 0.1), (0.13, rear - 0.35), (0.115, rear + 0.10), (0.07, rear + 0.22), (0, rear + 0.22)], 20, (7.02, y, 0))
    look2 = Skin(tip)
    cut(tip, [groove(look2.line("around", [(math.radians(a), q) for a in range(0, 360, 12)], 0.5, True, middle=(7.02, y)), 0.02, 0.02, True) for q in (front - 0.2, front + 0.75, rear - 0.55)])
    ship.add(tip, "wing tip", "frame", "both", limit=50)
    lens = moved(kit.ball((0, 0, 0), (0.045, 0.045, 0.12), "light", 14, 8), shift(7.105, y + 0.02, front - 0.02))
    ship.add(lens, "tip lamp", "frame", "half", tile=True, limit=60)
    ship.add(box((7.09, y + 0.02, front - 0.02), (0.06, 0.12, 0.32), "dark", 0.02), "wing tip", "frame", "half", tile=True)
    for way, up in (((0, 1, 0), 1), ((0, -1, 0), -1), ((1, 0, 0), 0)):
        for d in (0, 0.16):
            p = Vector((7.02, y, rear - 0.28 + d)) + Vector(way) * 0.125
            ship.add(laid(kit.thruster(0.05, 0.05), (p, Vector(way))), "thrusters", "frame", "half", limit=40)
    for x, a, b in ((5.05, 2.0, 4.7), (6.0, 3.0, 5.3)):                 # rails for missiles, empty now
        y = look.bottom(x, (a + b) / 2)[0].y
        ship.add(loft([[(x + w * k, y + h, q) for k, h in ((1, 0.06), (1, -0.05), (-1, -0.05), (-1, 0.06))] for q, w in ((a + 0.55, 0.012), (a + 0.8, 0.045), (b - 0.7, 0.045), (b - 0.4, 0.012))], "paint"), "pylons", "frame", "half", tile=True)
        ship.add(box((x, y - 0.10, (a + b) / 2), (0.10, 0.11, b - a), "steel", 0.02), "pylons", "frame", "half", tile=True)
        ship.add(box((x, y - 0.165, (a + b) / 2), (0.05, 0.04, b - a - 0.06), "dark", 0.01), "pylons", "frame", "half", tile=True)
        ship.add(box((x, y - 0.10, a + 0.05), (0.13, 0.14, 0.09), "orange", 0.02), "pylons", "frame", "half", tile=True)
    for x in (4.9, 5.5, 6.1, 6.6):                                      # wicks that lead charge away
        f, r, yy, _ = wing_at(x)
        ship.add(pipe([(x, yy, r - 0.02), (x, yy + 0.01, r + 0.24)], 0.006, "dark", 5), "wicks", "frame", "half", tile=True)
    log("wing")
    return look


def fin(ship):
    up = Vector((2.92 - 1.52, 3.05 - 0.25, 0)).normalized()
    n = Vector((up.y, -up.x, 0))                                        # out to the right and down
    def station(s):                                                     # 0 at the root, 1 at the tip
        root_f, root_r, tip_f, tip_r = Vector((1.52, 0.25, 2.75)), Vector((1.52, 0.25, 7.05)), Vector((2.92, 3.05, 6.35)), Vector((2.92, 3.05, 8.25))
        return (root_f.lerp(tip_f, s), root_r.lerp(tip_r, s), n, 0.15 + (0.055 - 0.15) * s)
    slab = kit.blade([station(s) for s in (0, 0.33, 0.66, 1.0)], below=1.0)
    look, smooth = Skin(slab), Smooth(slab)
    fat = grown(slab, 0.02)

    def on(s, share, side):
        f, r, _, _ = station(s)
        p = f.lerp(r, share)
        return look.hit(p + n * side * 2, -n * side)
    def path(points, side):
        out = []
        for (s0, c0), (s1, c1) in zip(points, points[1:]):
            out += [on(s0 + (s1 - s0) * k / 8, c0 + (c1 - c0) * k / 8, side) for k in range(8)]
        out.append(on(*points[-1], side))
        return thin([p for p in out if p], 0.0015)
    lines, pockets = [], []
    for side in (1, -1):
        for pts, w, d in (([(0.0, 0.09), (0.98, 0.15)], 0.03, 0.03), ([(0.10, 0.70), (0.86, 0.66)], 0.05, 0.045), ([(0.10, 0.70), (0.10, 1.0)], 0.04, 0.045), ([(0.86, 0.66), (0.86, 1.0)], 0.04, 0.045),
                          ([(0.86, 0.02), (0.86, 0.66)], 0.03, 0.03), ([(0.36, 0.11), (0.36, 0.69)], 0.022, 0.03), ([(0.62, 0.12), (0.62, 0.68)], 0.022, 0.03), ([(0.36, 0.40), (0.62, 0.40)], 0.018, 0.02),
                          ([(0.48, 0.68), (0.48, 1.0)], 0.02, 0.025)):
            lines.append(groove(path(pts, side), w, d))
        p = on(0.24, 0.42, side)
        pockets.append(moved(kit.pocket(0.24, 0.8, 0.05, 0.03, "dark"), frame(*p)))
        ship.add(moved(kit.louvres(0.24, 0.8, 11, 0.05, "steel"), frame(*p)), "bays", "frame", "half", tile=True)
    cut(slab, pockets + lines)
    ship.add(slab, "fin", "frame", "both", skin=smooth)
    # a cap that listens, a lamp, the foot
    f, r, _, _ = station(1.0)
    cap = loft([[tuple(f.lerp(r, a) + n * w * x + up * h * y) for x, y in ((1, 0), (0.8, 0.8), (0, 1), (-0.8, 0.8), (-1, 0), (-0.7, -0.7), (0.7, -0.7))] for a, w, h in ((-0.12, 0.01, 0.01), (0.0, 0.05, 0.05), (0.3, 0.085, 0.09), (0.85, 0.08, 0.08), (1.06, 0.04, 0.04))], "dark")
    ship.add(cap, "fin cap", "frame", "both", limit=50)
    ship.add(moved(kit.ball((0, 0, 0), (0.035, 0.035, 0.07), "light", 12, 8), Matrix.Translation(f.lerp(r, 1.07))), "tail lamp", "frame", "half", tile=True, limit=60)
    ship.add(moved(box((0, 0, 0), (0.03, 0.022, 0.55), "light", 0.004), Matrix.Translation(f.lerp(r, 0.42) - up * 0.42 + n * 0.075)), "strip lamps", "frame", "half", tile=True)
    foot = loft([[tuple(Vector((1.52, 0.25, 0)) + n * w * a + up * b + Vector((0, 0, q))) for a, b in ((-1, 0.0), (-0.6, h), (0.6, h), (1, 0.0), (1, -0.2), (-1, -0.2))] for q, w, h in ((2.45, 0.06, 0.20), (2.9, 0.20, 0.36), (4.5, 0.26, 0.42), (6.6, 0.24, 0.38), (7.25, 0.10, 0.22))])
    ship.add(foot, "foot", "frame", "both", limit=30)
    for q in (3.4, 4.2, 5.0, 5.8):
        for s in (1, -1):
            c = Vector((1.52, 0.25, q)) + n * s * 0.225 + up * 0.24
            ship.add(laid(tube(0.028, 0.03, 8, (0, 0, -0.01), "steel", 0.006), (c, n * s + up * 0.25)), "bolts", "frame", "half", tile=True)
    drop(fat)
    log("fin")


# The gun in the belly. `src/scenes/space/mounts.cpp` knows these numbers as well.
HATCH = dict(half=0.42, front=-3.72, rear=0.46, roof=-0.42)     # its opening, seen from below, and how deep it goes
CRADLE = ((0.0, -0.50, 0.25), (0.0, -0.50, -1.55))              # what its two pairs of arms turn around; they are 0.85 m long
SLED = (0.0, -0.574, -0.597)                                    # where the rear pair holds the sled while it lies in the bay
GUN = (0.0, -0.80, -1.497)                                      # the gun hangs on a ring in the middle of that sled, and turns there


# book-begin: gun-bay
def gun_bay(ship, look, fat, pockets):
    """One gun for shells: two lids, two pairs of arms that are the same thing used twice, a sled between them, the gun on its ring, and a barrel that slides out of it."""
    half, front, rear, roof = (HATCH[k] for k in ("half", "front", "rear", "roof"))
    long, middle = rear - front, (front + rear) / 2
    pockets.append(loft([[(a * (half - 0.02), y, z) for a, z in ((-1, front + 0.02), (1, front + 0.02), (1, rear - 0.02), (-1, rear - 0.02))] for y in (-1.7, roof)], "bay"))
    for z in np.linspace(front + 0.25, rear - 0.25, 8):
        ship.add(box((half - 0.035, -0.74, z), (0.035, 0.50, 0.06), "steel", 0.008), "gun bay", "frame", "half", tile=True)
        ship.add(box((0, roof - 0.02, z), (2 * half - 0.06, 0.045, 0.06), "steel", 0.008), "gun bay", "frame", tile=True)
    for y, r, stuff in ((-0.52, 0.020, "copper"), (-0.58, 0.015, "steel"), (-0.65, 0.024, "rubber")):
        ship.add(pipe([(half - 0.06, y, front + 0.04), (half - 0.06, y, rear - 0.04)], r, stuff, 8), "gun bay", "frame", "half", tile=True)
    ship.add(box((half - 0.045, -0.90, middle), (0.016, 0.022, long - 0.5), "light"), "strip lamps", "frame", "half", tile=True)
    for side, name in ((1, "right"), (-1, "left")):
        thing = f"fighter_hatch_{name}"
        lid = armour(fat, [(0.004, front), (half, front), (half, rear), (0.004, rear)], "bottom", core=CORE["hull"])
        things = [(lid, "armour", "hull", False)]
        for z in np.linspace(front + 0.2, rear - 0.2, 9):
            things.append((laid(box((0, 0, 0), (half - 0.06, 0.05, 0.035), "steel", 0.008), look.bottom(half / 2, z), lift=-0.045), "lid ribs", "frame", True))
        ship.pivots[thing] = (side * half, look.bottom(half, middle)[0].y, middle)
        for t, part, sheet, tile in things:
            ship.add(t if side > 0 else mirrored(t), part, sheet, "centre", tile=tile, skin=Smooth(fat) if part == "armour" and side > 0 else None, moves=thing)
    # one pair of arms, modelled at the rear
    low, high = Vector(CRADLE[0]), Vector(SLED)
    arms = "fighter_cradle"
    ship.pivots[arms] = CRADLE[0]
    for s in (-1, 1):
        off = Vector((s * 0.27, 0, 0))
        ship.add(beam(low + off, high + off, (s, 0, 0), 0.13, 0.055, "steel", 0.7), "laser arms", "frame", tile=True, moves=arms)
        for q in (low, high):
            ship.add(moved(tube(0.075, 0.08, 16, (0, 0, -0.04), "metal", 0.010), Matrix.Translation(q + off) @ Matrix.Rotation(math.pi / 2, 4, "Y")), "laser arms", "frame", tile=True, moves=arms)
    for q in (low, high):
        ship.add(moved(tube(0.032, 0.58, 12, (0, 0, -0.29), "metal", 0.006), Matrix.Translation(q) @ Matrix.Rotation(math.pi / 2, 4, "Y")), "laser arms", "frame", tile=True, moves=arms)
    # the sled: two rails from one pair of arms to the other, and the ring
    sled = "fighter_sled"
    ship.pivots[sled] = SLED
    (_, sy, sz), gz = SLED, GUN[2]
    for s in (-1, 1):
        ship.add(box((s * 0.20, sy, (sz + sz - 1.80) / 2), (0.055, 0.07, 1.96), "steel", 0.012), "laser arms", "frame", tile=True, moves=sled)
    for z in (gz - 0.45, gz + 0.45):
        ship.add(box((0, sy, z), (0.40, 0.055, 0.09), "dark", 0.01), "laser arms", "frame", tile=True, moves=sled)
    ship.add(moved(tube(0.185, 0.055, 28, (0, 0, -0.0275), "metal", 0.010), Matrix.Translation((0, sy, gz)) @ Matrix.Rotation(math.pi / 2, 4, "X")), "laser arms", "frame", tile=True, limit=40, moves=sled)
    # the gun: a long case, a drum for its shells, what lets the gas out
    gun = "fighter_gun"
    ship.pivots[gun] = GUN
    y = GUN[1]
    c = lambda z, w, h, k=0.34: [(a, y + b, z) for a, b in ((w, -h * (1 - k)), (w, h * (1 - k)), (w * (1 - k), h), (-w * (1 - k), h), (-w, h * (1 - k)), (-w, -h * (1 - k)), (-w * (1 - k), -h), (w * (1 - k), -h))]
    case = loft([c(-2.90, 0.13, 0.13), c(-2.80, 0.165, 0.165), c(-1.9, 0.185, 0.185), c(-0.3, 0.195, 0.195), c(0.02, 0.17, 0.17), c(0.15, 0.11, 0.11)], "paint")
    skin, smooth = Skin(case), Smooth(case)
    tools = [groove(skin.line("around", [(math.radians(a), q) for a in range(0, 360, 4)], 0.5, True, middle=(0, y)), 0.022, 0.024, True) for q in (-2.45, -1.75, -0.85, -0.12)]
    for z, l, many in ((-2.12, 0.5, 9), (-1.30, 0.6, 11)):
        w = skin.side(y, z)
        for s in (1, -1):
            m = frame(Vector((s * w[0].x, *w[0].yz)), Vector((s * w[1].x, *w[1].yz)))
            tools.append(moved(kit.pocket(0.17, l, 0.045, 0.02, "dark"), m))
            ship.add(moved(kit.louvres(0.17, l, many, 0.045, "steel"), m), "laser fins", "frame", tile=True, moves=gun)
    cut(case, tools)
    ship.add(case, "gun house", "frame", skin=smooth, moves=gun)
    ship.add(moved(tube(0.155, 0.30, 24, (0, 0, -0.15), "dark", 0.02), Matrix.Translation((0, y - 0.055, -0.55)) @ Matrix.Rotation(math.pi / 2, 4, "Y")), "gun drum", "frame", tile=True, limit=40, moves=gun)
    for s in (-1, 1):
        ship.add(moved(tube(0.10, 0.02, 18, (0, 0, 0), "metal", 0.005), Matrix.Translation((s * 0.16 - 0.01, y - 0.055, -0.55)) @ Matrix.Rotation(math.pi / 2, 4, "Y")), "gun drum", "frame", tile=True, moves=gun)
        ship.add(pipe([(s * 0.17, y + 0.06, -0.7), (s * 0.205, y + 0.10, -0.9), (s * 0.205, y + 0.10, -2.2), (s * 0.15, y + 0.06, -2.4)], 0.018, "copper", 8, 0.06), "gun drum", "frame", tile=True, moves=gun)
    ship.add(moved(tube(0.15, 0.05, 28, (0, 0, -0.025), "steel", 0.010), Matrix.Translation((0, y + 0.195, gz)) @ Matrix.Rotation(math.pi / 2, 4, "X")), "gun drum", "frame", tile=True, limit=40, moves=gun)
    # the barrel, as it lies in the case
    barrel = "fighter_barrel"
    ship.pivots[barrel] = GUN
    ship.add(lathe([(0.05, -3.60), (0.062, -3.68), (0.115, -3.68), (0.13, -3.65), (0.13, -3.24), (0.112, -3.20), (0.080, -3.18), (0.080, -2.55), (0.108, -2.50), (0.108, -1.20), (0.05, -1.20)], 20, (0, y, 0),
                   ["gap", "heat", "heat", "heat", "heat", "heat", "steel", "steel", "steel", "steel", "gap"]), "barrel", "frame", limit=30, moves=barrel)
    for k in range(2):
        for a in (30, 150, 270):
            ship.add(moved(box((0.127, 0, 0), (0.012, 0.07, 0.09), "gap"), Matrix.Translation((0, y, -3.55 + 0.16 * k)) @ Matrix.Rotation(math.radians(a), 4, "Z")), "barrel", "frame", tile=True, moves=barrel)
    for z in np.arange(-2.35, -1.3, 0.34):
        for a in range(0, 360, 60):
            ship.add(moved(box((0.105, 0, 0), (0.012, 0.045, 0.22), "gap"), Matrix.Translation((0, y, z)) @ Matrix.Rotation(math.radians(a + 30), 4, "Z")), "barrel", "frame", tile=True, moves=barrel)
# book-end: gun-bay


def build():
    ship = Ship("fighter")
    skin = fuselage(ship)
    canopy(ship, skin)
    spine(ship, skin)
    engine(ship)
    deck(ship)
    fin(ship)
    wing(ship)
    log("wings")
    for core in CORE.values():
        drop(core)
    CORE.clear()
    return ship


if __name__ == "__main__":
    words = sys.argv[sys.argv.index("--") + 1:]
    wish = dict(w.split("=", 1) for w in words[1:])
    out = words[0]
    for thing in list(bpy.data.objects):
        bpy.data.objects.remove(thing)
    THIN[0] = float(wish.get("thin", 0.55))
    ship = build()
    ship.gather(cull="nocull" not in wish, log=log)
    ship.sides()
    if "draft" in wish:
        import draft
        draft.finish(ship, out, log)
    else:
        import paint_fighter
        paint_fighter.finish(ship, out, int(wish.get("size", 2048)), log)
    log("done")
