"""Marabou B, one high back: highest just behind the head, falling in one plane to the stern; the engines are inside the armour."""
import sys
sys.path[:0] = ["out/draw/marabou"]
from common import *
T = 0.34
BACK = planes_of([(1.5, 5.3, -4.9), (3.1, 5.3, -2.6), (2.3, 3.1, 13.2), (3.4, 1.0, -9.6), (7.2, 1.2, -4.2), (6.32, -1.22, 13.2), (3.4, -2.0, -9.6), (7.2, -2.0, -4.2), (6.3, -2.0, 13.2)], True)
FLANK = planes_of([(4.6, 0.9, -10.4), (7.6, -0.6, -10.0), (7.6, -1.5, -10.2), (5.0, -3.5, -11.0), (6.2, 2.1, -4.0), (9.2, 0.6, -4.0), (9.2, -1.5, -4.0), (6.6, -3.5, -4.0),
                   (6.2, 2.1, 6.0), (9.2, 0.6, 6.0), (9.2, -1.5, 6.0), (6.6, -3.5, 6.0), (5.6, 1.8, 13.0), (8.4, 0.4, 13.0), (8.4, -1.5, 13.0), (6.0, -3.2, 13.0)], True)
HEAD = planes_of([(2.2, -0.7, -16.4), (3.3, -1.3, -15.8), (3.3, -2.2, -15.8), (2.2, -3.0, -15.8), (2.5, 1.5, -9.6), (4.7, 0.0, -9.2), (4.7, -1.9, -9.2), (3.0, -3.9, -9.0), (2.5, 1.5, -4.0), (4.7, 0.0, -4.0), (4.7, -1.9, -4.0), (3.0, -3.9, 2.0)], True)
SIDE = planes_of([(5.0, 1.3, 11.0), (6.7, 1.3, 11.0), (8.0, 0.3, 11.0), (8.0, -1.4, 11.0), (6.8, -2.7, 11.0), (5.0, -2.7, 11.0), (3.9, 0.4, 11), (3.9, -1.7, 11), (5.2, 1.0, 15.2), (6.4, 1.0, 15.2), (7.4, 0.2, 15.2), (7.4, -1.3, 15.2), (6.5, -2.3, 15.2), (5.2, -2.3, 15.2), (4.3, 0.2, 15.2), (4.3, -1.5, 15.2)])
MIDDLE = planes_of([(1.8, 2.7, 11.0), (3.3, 1.2, 11.0), (3.3, -1.4, 11.0), (1.8, -2.8, 11.0), (1.6, 2.3, 16.0), (2.9, 1.0, 16.0), (2.9, -1.2, 16.0), (1.6, -2.4, 16.0)], True)
#  the armour: three pieces over the dark hull, each with a gap in shadow to the next
LOW, END = ((0, -1.62, 0), (0, -1, 0)), ((0, 0, 11.4), (0, 0.06, 1))
back, flank, head = solid(BACK, T, "paint", 0.05, more=[END, ((0, -1.2, 0), (0, -1, 0))]), solid(FLANK, T, upper, 0.05, more=[LOW, END]), solid(HEAD, T, upper, 0.05, more=[LOW])
cut(flank, solid(BACK, T + 0.13), keep=False)
cut(head, [solid(FLANK, T + 0.13), solid(BACK, T + 0.13)])
cut(flank, solid(HEAD, T * 0.5))
cut(head, prism_y([(-1.9, -30), (1.9, -30), (2.3, -14.9), (-2.3, -14.9)]))         # the cut in the bow
OPEN = [(-1.5, 4.9), (1.5, 4.9), (1.9, 5.3), (1.9, 9.8), (1.5, 10.2), (-1.5, 10.2), (-1.9, 9.8), (-1.9, 5.3)]
cut(back, prism_y(OPEN, 1.5))                                                      # open along the middle behind
for s in (1, -1):
    cut(flank, prism_y([(s * 3.0, 0.2), (s * 14, 2.8), (s * 14, 2.96), (s * 3.0, 0.36)], -6))
hull = Hull(joined([back, flank, head]))
under = solid(BACK)
cut(under, cut(prism_y(OPEN, 0, 9, "bay"), prism_x([(0, -2), (14, -2), (14, 2.45), (0, 4.40)], what="bay")))      # and deep enough for what lies in it
ship = [solid(FLANK), under, solid(HEAD)]
slant = lambda s: [((s * 3, 0, 1.5), (s * 2.6, 0, -11)), ((s * 3, 0, 2.15), (-s * 2.6, 0, 11)), ((0, -1.6, 0), (0, -1, 0))]
for s in (1, -1):                                                                  # one line of red across its flanks, along the gap
    line = solid(FLANK, T + 0.008, "orange", more=slant(s) + [((s * 5.0, 0, 0), (-s, 0, 0))])
    cut(line, solid(BACK, T + 0.13))
    ship += [line, solid(BACK, T + 0.008, "orange", more=slant(s) + [((s * 3.3, 0, 0), (-s, 0, 0)), ((0, 0.2, 0), (0, -1, 0))])]
#  the seat: two beside each other, low on the head, before the back
SEAT = planes_at([((2.40, 0.3, 0), (1, 0.28, 0)), ((1.95, 1.65, -9), (1, 1.15, 0)), ((0, 2.65, -9.0), (0, 1, -0.16)), ((0, 0.45, -13.5), (0, 0.72, -0.69)), ((1.45, 0.45, -13.4), (0.62, 0.40, -0.67)), ((0, 0, -8.2), (0, 0, 1)), ((0, -0.6, 0), (0, -1, 0))])
def panes(m, n):
    if abs(n.x) < 0.1 and n.y > 0.2 and m.z < -8.3:
        return [((-0.52, 0), (0, 1)), ((0.52, 0), (0, 1))]
    return ([((0, 0), (0, 1))] if n.y < 0.6 and n.z > -0.3 else []) if abs(n.x) > 0.3 and m.z < -8.3 else None
ship += cabin(SEAT, panes, [(0.66, 1.42, -10.7), (-0.66, 1.42, -10.7)])
ship.append(solid(planes_at([((2.44, 0.3, 0), (1, 0.28, 0)), ((1.99, 1.65, -9), (1, 1.15, 0)), ((0, 2.70, -9.0), (0, 1, -0.03)), ((0, 0, -8.85), (0, 0, -1)), ((0, 0, -5.0), (0, 0, 1)), ((0, -0.6, 0), (0, -1, 0))]), 0, "paint", 0.05))
for s in (1, -1):
    hull.door(hull.at(s * 6.7, -7.45), 1.35, 4.6)
    hull.put(jets(hull.at(s * 8.35, -4.9), 0.72))
    hull.put(jets(hull.side(s, -0.4, 8.6), 0.72))
    hull.put(louvres(hull.at(s * 7.6, 6.4), 1.3, 2.2, 0.19, 0.22, fin="metal"))
    hull.put(slots(hull.side(s, -0.4, -1.8), 2, 0.15, 1.8, 0.42, 0.14, 0.0))
    for m in (hull.at(s * 5.2, -9.6), hull.at(s * 2.6, -2.9), hull.at(s * 7.3, -3.2), hull.at(s * 2.6, -14.4), hull.at(s * 6.9, 4.4), hull.at(s * 3.4, 4.2), hull.side(s, 0.1, 5.4)):
        hull.lamp(m)
hull.rack(hull.at(0, 0.3), 4.3, 3.4, 3, 2)
ship += hull.done()
#  lines in the open behind the rack, held by beams, all of it lower than the armour
for x, r, stuff in ((0.42, 0.27, "duct"), (0.98, 0.13, "copper"), (1.35, 0.13, "steel"), (1.68, 0.10, "duct")):
    for s in (1, -1):
        ship.append(pipe([(s * x, 3.78 + r, 4.8), (s * x, 3.02 + r, 10.3)], r, stuff, 14))
for z in (5.9, 7.5, 9.1):
    ship.append(box((0, 3.78 - (z - 4.8) * 0.138 + 0.50, z), (3.9, 0.22, 0.32), "metal", 0.06, Matrix.Rotation(0.138, 3, "X")))
for s in (1, -1):
    ship += [moved(t, Matrix.Diagonal((s, 1, 1, 1))) for t in nozzle(SIDE, 15.2, 2.0, 0.25, vanes=2) + ribs(SIDE, (13.3, 13.7), high=0.04)]
ship += nozzle(MIDDLE, 16.0, 1.9) + ribs(MIDDLE, (13.6, 14.0, 14.4))
eyes(ship, (-0.72, 0, 0.72), -1.85, -16.05)
show("b", ship, title="Marabou B", idea="The raiders' all-round fighter. Its back is high and thick and covers the engines up to their mouths: no side is weak.", length=33, view=(-38, 22), seed=2,
     notes=[((-6.7, 1.9, -7.45), "a gun behind each door"), ((0, 5.4, 0.3), "six missiles, flush"), ((-1.0, 2.2, -10.5), "crew of two, side by side")])
