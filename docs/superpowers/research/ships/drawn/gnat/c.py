"""Gnat C: the seat lies beside the engine instead of before it; so it is the shortest. Seat at the right."""
import sys; sys.path.insert(0, "out/draw/gnat")
from kit import *
# one dark hull below both halves
low = block([(z, [(-2.22, .0), (2.02, .0), (2.02, -.44), (1.36, -.96), (-1.62, -1.02), (-2.22, -.50)]) for z in (-3.5, 2.3)], "metal", 0)
cut(low, prism_x([(-9, 3), (-3.3, 3), (-3.3, -.5), (-2.5, -1.1), (-2.5, -3), (-9, -3)]))
cut(low, prism_y([(-.25, -9), (-.25, -2.72), (-1.5, -2.72), (-2.4, -1.5), (-9, -1.5), (-9, -9)])); cut(low, prism_y([(1.25, -9), (1.25, -3.4), (2.3, -1.7), (9, -1.7), (9, -9)]))
cut(low, prism_y([(.3, 9), (.3, 2.3), (.9, 2.3), (2.3, 1.2), (9, 1.2), (9, 9)]))
cut(low, loft([[(x, y, z) for x, z in ((-9, 1.90), (.20, 1.90), (.20, 9), (-9, 9))] for y in (-.42, 9)], "bay"))       # room for the engine
# the engine's half: a high box of armour
e = block([(z, [(-1.72, 1.12), (-.28, 1.12), (.16, .74), (.16, -.40), (-2.32, -.40), (-2.32, .56)]) for z in (-4, 2.5)], "paint", 0)
cut(e, prism_x([(-9, 9), (-1.35, 9), (-1.35, 1.25), (-2.95, .02), (-2.95, -3), (-9, -3)], what="paint"))
cut(e, prism_y([(-1.45, -9), (-1.45, -3.0), (-2.5, -1.6), (-9, -1.6), (-9, -9)], what="paint"))
cut(e, prism_x([(2.5, 9), (2.5, 1.2), (2.05, -.5), (2.05, -3), (9, -3), (9, 9)]))
cut(e, loft([[(x, y, z) for x, y in ((-1.68, 1.02), (-.34, 1.02), (.06, .68), (.06, -.40), (-2.21, -.40), (-2.21, .50))] for z in (1.95, 4)], "bay"))
# the seat's half: lower, farther ahead
f = block([(z, [(.10, .60), (1.34, .60), (2.12, .10), (2.12, -.40), (.10, -.40)]) for z in (-4, 2.5)], "paint", 0)
cut(f, prism_x([(-9, 9), (-1.9, 9), (-1.9, .68), (-3.72, -.06), (-3.72, -3), (-9, -3)], what="paint"))
cut(f, prism_y([(1.30, -9), (1.30, -3.75), (2.4, -1.85), (9, -1.85), (9, -9)], what="paint"))
cut(f, prism_y([(.9, 9), (.9, 2.5), (2.4, 1.3), (9, 1.3), (9, 9)]))
cut(f, prism_x([(2.5, 9), (2.5, .7), (2.15, -.5), (2.15, -3), (9, -3), (9, 9)]))
cut(f, prism_y([(-3, -9), (-.36, -9), (-.36, -3.0), (.10, -2.5), (-3, -2.5)]))
skin = Skin([e, f])
cut(f, prism_y([(.40, .55), (1.30, .55), (1.30, 2.02), (.40, 2.02)], -.10, 9, "bay"))             # the open bay behind the seat
ship = []
X = .84
H = (X, .06, -1.42)
at = Matrix.Translation((X, 0, 0))
C = [(-3.18, [(0, .22), (.34, .22), (.44, .14)]), (-2.18, [(0, 1.04), (.37, 1.04), (.57, .50)]), (-1.05, [(0, 1.13), (.37, 1.13), (.58, .56)]), (.30, [(0, .70), (.37, .70), (.58, .57)])]
ship += [moved(t, at) for t in canopy(C[:3], stuff="metal") + canopy(C[2:], front=False, stuff="paint", glass=lambda i, k: False, thick=.08)]
cut(f, tub(X, .94, -.43, 3, -3.0, -.62)); cut(low, tub(X, .92, -.42, 3, -2.98, -.64))
ship += pilot(H)
E = (-1.08, .08, 1.00, .84, .40)
ship += engine(*E, 1.5, 3.65) + ribs(*E, (2.72, 2.88, 3.04))
ship.append(strap(*E, 2.30))
for x, r_, st in ((.50, .10, "duct"), (.74, .055, "copper"), (.90, .055, "steel"), (1.14, .12, "duct")):
    ship.append(pipe([(x, .14 + r_, .45), (x, .14 + r_, 2.1)], r_, st, 10))
for z in (.95, 1.65):
    ship.append(box((.84, .36, z), (1.02, .09, .12), "metal", .02))
r = block([(z, [(-1.72, 1.124), (-.28, 1.124), (.164, .74), (.164, -.404), (-2.324, -.404), (-2.324, .56)]) for z in (.55, .75)], "orange", 0)
ship.append(r)
ship += fit(e, door(skin.hit((-2.02, 9, -.55), (0, -1, 0), (0, 0, 1)), .34, 1.5))
ship += fit(f, door(skin.hit((1.72, 9, -.75), (0, -1, 0), (0, 0, 1)), .34, 1.5))
ship += fit(e, louvres(skin.hit((-1.0, 9, 1.5), (0, -1, 0), (0, 0, 1)), .95, .80, .11, .12))
ship += fit(e, jets(skin.hit((-.95, 9, -2.1), (0, -1, 0), (0, 0, 1)), .36))
ship += fit(f, jets(skin.hit((1.72, 9, .75), (0, -1, 0), (0, 0, 1)), .36))
ship += lamps(skin, [(-.60, 9, -1.0), (1.66, 9, -2.72), (1.98, 9, .30)])
ship += [low, e, f]
looks("out/draw/gnat/c", ship, title="Gnat C", idea="The smallest raider, it comes in groups. The seat lies beside the engine, not before it.", length=7.4, size_of="less than half a Sparrow",
      notes=[((1.72, .36, -.75), "one small gun at each outer edge, flush when shut"), ((-1.0, 1.12, .2), "one engine, under one box of armour")], view=(36, 24), shift=(.08, .055))
