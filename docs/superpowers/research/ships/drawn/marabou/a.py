"""Marabou A, hunched: the head hangs low between two shoulders, which carry guns and engines."""
import sys
sys.path[:0] = ["out/draw/marabou"]
from common import *
T = 0.34                                                                          # how thick the armour lies on the hull
HEAD = planes_of([(1.5, -1.0, -16.4), (2.4, -1.6, -16.0), (2.4, -2.5, -16.0), (1.6, -3.2, -15.6), (2.1, 1.1, -8.5), (4.0, -0.6, -8.0), (4.0, -2.3, -8.0), (2.8, -4.0, -8.0), (2.1, 1.1, 3.0), (4.0, -0.6, 3.0), (4.0, -2.3, 3.0), (2.8, -4.0, 3.0)], True)
TORSO = planes_of([(5.6, 3.5, -1.8), (5.6, 0.4, -6.4), (5.6, 2.9, 4.6), (5.6, 1.2, 8.4), (5.6, -3.5, -6.0), (5.6, -3.2, 8.4)], True)
SHOULDER = planes_of([(5.0, 0.3, -11.0), (8.5, 0.0, -10.1), (8.5, -1.9, -9.9), (7.4, -2.9, -10.2), (5.2, -2.9, -10.7),
                      (4.0, 4.9, -3.6), (7.2, 4.9, -3.0), (10.9, 1.2, -3.0), (10.9, -1.5, -3.0), (8.6, -3.8, -3.0), (5.2, -3.8, -3.6),
                      (4.3, 3.3, 10.0), (7.0, 3.3, 10.0), (10.0, 0.7, 9.4), (10.0, -1.4, 9.4), (8.0, -3.1, 9.8), (5.0, -3.1, 10.0)])
ENGINE = planes_of([(5.0, 2.7, 8.0), (7.0, 2.7, 8.0), (9.4, 0.5, 8.0), (9.4, -1.2, 8.0), (7.8, -2.7, 8.0), (5.4, -2.7, 8.0), (4.5, 1.6, 8), (4.5, -1.8, 8),
                    (5.2, 2.1, 15.0), (6.9, 2.1, 15.0), (8.7, 0.4, 15.0), (8.7, -1.1, 15.0), (7.4, -2.3, 15.0), (5.5, -2.3, 15.0), (4.7, 1.3, 15), (4.7, -1.5, 15)])
flip = lambda planes: [(Vector((-n.x, n.y, n.z)), d) for n, d in planes]
#  armour above, in four pieces with a gap in shadow between them; the dark hull below it. It ends before the engines in a slant, and is open between them
LOW, END = ((0, -1.7, 0), (0, -1, 0)), ((0, 0, 7.4), (0, 0.06, 1))
torso = solid(TORSO, T, upper, 0.05, more=[LOW, ((0, 0, 2.5), (0, 0, 1))])
head = solid(HEAD, T, upper, 0.05, more=[LOW])
cut(torso, [solid(SHOULDER, T + 0.13), solid(flip(SHOULDER), T + 0.13)])
cut(head, [solid(SHOULDER, T + 0.13), solid(flip(SHOULDER), T + 0.13)])
cut(head, solid(TORSO, T + 0.13))
cut(head, prism_y([(-1.2, -30), (1.2, -30), (1.7, -14.9), (-1.7, -14.9)]))         # the cut in the bow, with the eyes in it
pieces_ = [torso, head]
for s in (1, -1):                                                                  # and one gap across each shoulder
    t = solid(SHOULDER if s > 0 else flip(SHOULDER), T, upper, 0.05, more=[LOW, END])
    cut(t, prism_y([(s * 3.0, -1.0), (s * 14, 1.6), (s * 14, 1.76), (s * 3.0, -0.84)], -6))
    pieces_.append(t)
ship = [solid(TORSO, more=[((0, 0, 2.55), (0, 0, 1))]), solid(TORSO, -0.55), solid(HEAD), solid(SHOULDER), solid(flip(SHOULDER))]
hull = Hull(joined(pieces_))
#  one line of red across both shoulders, along the gap
for s in (1, -1):
    ship.append(solid([(Vector((s * n.x, n.y, n.z)), d) for n, d in SHOULDER], T + 0.008, "orange", more=[((s * 3, 0, 0.3), (s * 2.6, 0, -11)), ((s * 3, 0, 0.95), (-s * 2.6, 0, 11)), ((0, -1.72, 0), (0, -1, 0)), ((s * 4.7, 0, 0), (-s, 0, 0))]))
#  the seat: two behind each other, low on the head, before the yoke
SEAT = planes_at([((1.80, 0.2, 0), (1, 0.28, 0)), ((1.42, 1.3, -9), (1, 1.05, 0)), ((0, 2.30, -8.9), (0, 1, -0.13)), ((0, 0.25, -13.2), (0, 0.72, -0.69)), ((0.95, 0.25, -13.1), (0.62, 0.40, -0.67)), ((0, 0, -7.9), (0, 0, 1)), ((0, -0.8, 0), (0, -1, 0))])
def panes(m, n):
    if abs(n.x) < 0.1 and n.y > 0.2 and m.z < -8:
        return [((0, 0), (0, 1))]
    return ([((0, 0), (0, 1))] if n.y < 0.6 and n.z > -0.3 else []) if abs(n.x) > 0.3 and m.z < -8 else None
ship += cabin(SEAT, panes, [(0, 1.15, -10.9), (0, 1.5, -9.3)])
ship.append(solid(planes_at([((1.84, 0.2, 0), (1, 0.28, 0)), ((1.46, 1.3, -9), (1, 1.05, 0)), ((0, 2.38, -8.3), (0, 1, 0.11)), ((0, 0, -8.05), (0, 0, -1)), ((0, 0, -2.0), (0, 0, 1)), ((0, -0.8, 0), (0, -1, 0))]), 0, "paint", 0.05))
#  guns: a door on the slope of each shoulder, close to the middle; missiles: a rack in the yoke between them
for s in (1, -1):
    hull.door(hull.at(s * 5.9, -7.0), 1.35, 4.6)
    hull.put(jets(hull.at(s * 8.9, -3.9), 0.72))
    hull.put(jets(hull.side(s, -0.5, 4.4), 0.72))
    hull.put(louvres(hull.at(s * 5.7, 4.4), 1.5, 2.1, 0.19, 0.22, fin="metal"))
    hull.put(slots(hull.side(s, -0.3, -1.3), 2, 0.15, 1.8, 0.42, 0.14, 0.0))
    for m in (hull.at(s * 4.7, -9.6), hull.at(s * 5.2, -2.7), hull.at(s * 7.4, 0.2), hull.at(s * 1.7, -14.6), hull.at(s * 3.1, -9.2), hull.side(s, 0.2, 6.3)):
        hull.lamp(m)
hull.rack(hull.at(0, 0.2), 4.3, 3.4, 3, 2)
ship += hull.done()
#  between the engines: tanks and lines in the open, a little below the armour, held by beams
for x, r, stuff in ((0.85, 0.42, "duct"), (1.75, 0.16, "copper"), (2.20, 0.16, "steel"), (2.75, 0.24, "duct")):
    for s in (1, -1):
        ship.append(pipe([(s * x, 2.58 + 0.8 * r, 2.3), (s * x, 2.34 + 0.8 * r, 4.3), (s * x, 0.9 + 0.8 * r, 7.9)], r, stuff, 14, 0.6))
for z, y in ((3.3, 3.02), (4.5, 2.78), (5.9, 2.20), (7.2, 1.68)):
    ship.append(box((0, y, z), (8.2, 0.30, 0.36), "metal", 0.07))
for s in (1, -1):
    ship += [moved(t, Matrix.Diagonal((s, 1, 1, 1))) for t in nozzle(ENGINE, 15.0) + ribs(ENGINE, (10.6, 11.1, 11.6))]
for y in (1.0, -1.4):
    ship.append(box((0, y, 11.4), (10.0, 0.55, 0.75), "metal", 0.12))
eyes(ship, (-0.62, 0, 0.62), -2.05, -16.1)
show("a", ship, title="Marabou A", idea="The raiders' all-round fighter. Two thick shoulders carry the guns and the engines; the head hangs low between them.", length=32, view=(-38, 22), seed=2,
     notes=[((-5.9, 2.6, -7.0), "a gun behind each door"), ((0, 3.9, 0.2), "six missiles, flush"), ((0, 2.0, -9.5), "crew of two, below the shoulders")])
