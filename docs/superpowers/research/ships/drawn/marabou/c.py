"""Marabou C, braced: one broad hull, its flanks reach ahead and hang lower than the middle, the head lies before it."""
import sys
sys.path[:0] = ["out/draw/marabou"]
from common import *
T = 0.34
YOKE = planes_of([(4.2, 3.3, -4.6), (8.8, 3.3, -0.31), (8.8, 2.7, 8.4), (4.0, 0.9, -9.4), (9.6, 0.9, -4.13), (4.0, -1.2, -9.4), (9.6, -1.2, -4.13), (4.2, -3.2, -6.2), (9.6, -3.2, -1.1), (9.6, -2.9, 8.4), (4.0, 2.7, 8.4), (4.0, -2.9, 8.4)], True)
TAIL = planes_of([(3.6, 2.2, 7.0), (5.0, 0.9, 7.0), (5.0, -1.3, 7.0), (3.8, -2.6, 7.0), (3.2, 1.7, 12.4), (4.3, 0.7, 12.4), (4.3, -1.1, 12.4), (3.3, -2.1, 12.4)], True)
HEAD = planes_of([(2.0, -0.6, -16.4), (3.1, -1.2, -15.9), (3.1, -2.0, -15.9), (2.0, -2.8, -15.7), (2.6, 2.1, -7.0), (4.9, 0.5, -6.6), (4.9, -1.5, -6.6), (3.2, -3.9, -6.6), (2.6, 2.1, 2.0), (4.9, 0.5, 2.0), (4.9, -1.5, 2.0), (3.2, -3.9, 2.0)], True)
ARM = planes_of([(7.6, 0.7, -7.6), (10.3, 0.4, -6.8), (10.3, -2.1, -6.8), (7.6, -3.7, -7.3), (9.6, -3.7, -6.9), (7.2, 4.1, -0.9), (9.5, 4.1, -0.4), (12.6, 0.9, -0.4), (12.6, -2.1, -0.4), (10.3, -4.7, -0.4), (7.2, -4.7, -0.9),
                 (7.2, 3.1, 9.8), (9.4, 3.1, 9.8), (12, 0.5, 9.4), (12, -2, 9.4), (10, -4, 9.8), (7.2, -4, 9.8)])
ENGINE = planes_of([(7.9, 2.5, 8), (9.3, 2.5, 8), (11.5, 0.3, 8), (11.5, -1.8, 8), (9.9, -3.5, 8), (7.9, -3.5, 8), (6.8, 1.2, 8), (6.8, -2.2, 8), (8, 1.9, 14.2), (9.1, 1.9, 14.2), (10.8, 0.2, 14.2), (10.8, -1.7, 14.2), (9.6, -2.9, 14.2), (8, -2.9, 14.2), (7.2, 0.9, 14.2), (7.2, -1.9, 14.2)])
flip = lambda planes: [(Vector((-n.x, n.y, n.z)), d) for n, d in planes]
ARMS = (ARM, flip(ARM))
LOW, END = ((0, -1.45, 0), (0, -1, 0)), ((0, 0, 7.6), (0, 0.06, 1))
yoke, head = solid(YOKE, T, upper, 0.05, more=[LOW, ((0, 0, 7.9), (0, 0.2, 1))]), solid(HEAD, T, upper, 0.05, more=[LOW])
cut(yoke, [solid(a, T + 0.13) for a in ARMS])
cut(head, solid(YOKE, T + 0.13))
OPEN = [(-2.9, 3.6), (2.9, 3.6), (3.3, 4.0), (3.3, 6.5), (2.9, 6.9), (-2.9, 6.9), (-3.3, 6.5), (-3.3, 4.0)]
cut(yoke, prism_y(OPEN, 1.0))                                                      # open behind, along the middle
cut(head, prism_y([(-1.7, -30), (1.7, -30), (2.1, -15.0), (-2.1, -15.0)]))
parts = [yoke, head]
for s, a in zip((1, -1), ARMS):
    t = solid(a, T, lambda m, n: "metal" if n.y < -0.25 else "paint", 0.05, more=[((0, -2.25, 0), (0, -1, 0)), END])
    cut(t, prism_y([(s * 5.0, 2.5), (s * 17, 5.26), (s * 17, 5.42), (s * 5.0, 2.66)], -6))
    parts.append(t)
hull = Hull(joined(parts))
under = solid(YOKE)
cut(under, prism_y(OPEN, 2.35, 9, "bay"))
ship = [under, solid(HEAD), *(solid(a) for a in ARMS)]
for s, a in zip((1, -1), ARMS):                                                   # one line of red across each arm, along the gap
    ship.append(solid(a, T + 0.008, "orange", more=[((s * 7, 0, 3.9), (s * 2.3, 0, -10)), ((s * 7, 0, 4.55), (-s * 2.3, 0, 10)), ((0, -2.27, 0), (0, -1, 0)), ((s * 7.5, 0, 0), (-s, 0, 0))]))
#  the seat: one, low on the head
SEAT = planes_at([((1.55, 0.6, 0), (1, 0.28, 0)), ((1.20, 1.85, -8), (1, 1.05, 0)), ((0, 2.75, -8.0), (0, 1, -0.13)), ((0, 0.75, -12.2), (0, 0.72, -0.69)), ((0.85, 0.75, -12.1), (0.62, 0.40, -0.67)), ((0, 0, -7.6), (0, 0, 1)), ((0, -0.4, 0), (0, -1, 0))])
def panes(m, n):
    if abs(n.x) < 0.1 and n.y > 0.2 and m.z < -7.8:
        return [((0, 0), (0, 1))]
    return [] if abs(n.x) > 0.3 and m.z < -7.8 else None
ship += cabin(SEAT, panes, [(0, 2.05, -9.6)])
ship.append(solid(planes_at([((1.59, 0.6, 0), (1, 0.28, 0)), ((1.24, 1.85, -8), (1, 1.05, 0)), ((0, 2.84, -8.3), (0, 1, 0.10)), ((0, 0, -8.15), (0, 0, -1)), ((0, 0, -3.0), (0, 0, 1)), ((0, -0.4, 0), (0, -1, 0))]), 0, "paint", 0.05))
for s in (1, -1):
    hull.door(hull.at(s * 4.75, 0.0), 1.35, 4.6)
    hull.put(jets(hull.at(s * 10.3, -2.0), 0.72))
    hull.put(jets(hull.side(s, -0.8, 6.4), 0.72))
    hull.put(louvres(hull.at(s * 5.6, 5.4), 1.3, 2.2, 0.19, 0.22, fin="metal"))
    hull.put(slots(hull.side(s, -0.9, 1.4), 2, 0.15, 1.8, 0.42, 0.14, 0.0))
    for m in (hull.at(s * 8.9, -6.2), hull.at(s * 8.4, 1.2), hull.at(s * 5.9, -5.4), hull.at(s * 2.3, -14.2), hull.at(s * 3.2, -3.7), hull.at(s * 3.8, 5.2), hull.side(s, -0.4, 4.2)):
        hull.lamp(m)
hull.rack(hull.at(0, 0.6), 4.3, 3.4, 3, 2)
ship += hull.done()
for x, r, stuff in ((0.55, 0.30, "duct"), (1.20, 0.14, "copper"), (1.60, 0.14, "steel"), (2.15, 0.24, "duct"), (2.75, 0.14, "copper")):
    for s in (1, -1):
        ship.append(pipe([(s * x, 2.36 + r, 3.5), (s * x, 2.36 + r, 7.0)], r, stuff, 14))
for z in (4.4, 6.1):
    ship.append(box((0, 2.88, z), (6.7, 0.22, 0.32), "metal", 0.06))
for s in (1, -1):
    ship += [moved(t, Matrix.Diagonal((s, 1, 1, 1))) for t in nozzle(ENGINE, 14.2) + ribs(ENGINE, (10.8, 11.3, 11.8))]
ship += nozzle(TAIL, 12.4, 2.0, vanes=2) + ribs(TAIL, (9.7, 10.1), high=0.04)
eyes(ship, (-0.72, 0, 0.72), -1.7, -16.08)
show("c", ship, title="Marabou C", idea="The raiders' all-round fighter. One broad, thick hull with a heavy flank at each side. Each has its own engine, a third lies between.", length=29, view=(-38, 22), seed=2,
     notes=[((4.75, 3.7, 0.0), "a gun behind each door"), ((0, 3.6, 0.6), "six missiles, flush"), ((0, 2.6, -9.0), "one seat, low on the head")])
