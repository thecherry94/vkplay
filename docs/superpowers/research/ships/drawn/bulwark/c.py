"""Bulwark C: short and hunched. Nearly all of it is one thick hood of armour; the stern under it is slender and bare."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *
OUT = 0.45
H = Planes((0, 0, -3), nose=level(-13.5, 0, -13.5, 1), stern=level(12, 0, 12, 1),
           g=level(-13.5, -0.6, -5.5, 5.6), k=((3.2, -0.6, -13.5), (8.4, 0.8, -6.5), (3.2, 5.6, -5.5)), v1=upright(4.0, -13.5, 8.4, -7), v2=upright(8.4, -7, 8.6, -1), v3=upright(8.6, -1, 4.5, 8),
           t1=level(-5.5, 5.6, -1, 6.0), t2=level(-1, 6.0, 8, 3.4), u2=((3.2, 5.8, -4), (8.45, 1.0, -6), (8.6, 1.2, -1)), u3=((8.6, 1.2, -1), (4.5, 0.8, 8), (3.0, 5.8, -1)),
           c0=level(-13.5, -2.2, -9, -4.4), lk=((4.0, -2.2, -13.5), (8.4, -2.0, -7), (5.0, -4.4, -8)), l2=((8.45, -2.0, -6), (8.6, -1.8, -1), (5.2, -4.4, -4)), l3=((8.6, -1.8, -1), (4.5, -1.5, 8), (4.2, -4.0, 2)),
           b1=level(-9, -4.4, 0, -4.4), b2=level(0, -4.4, 8, -2.8))
dark = {k: "metal" for k in ("c0", "lk", "l2", "l3", "b1", "b2")}
shell, fore, hollow = H.solid(OUT, "paint", 0.06, dark), H.solid(0.0), H.solid(-0.10, "dark")
cut(fore, prism_y([(-20, -1.5), (20, -1.5), (20, 20), (-20, 20)]))
cut(hollow, prism_y([(-20, -1.6), (20, -1.6), (20, -20), (-20, -20)], what="dark"))
cut(shell, hollow)
cut(shell, prism_x([(5.4, 9), (2.0, 0.8), (0.6, -2.20), (-7.0, -2.26), (-8.0, -9), (20, -9), (20, 9)]))      # it ends in a slant, and below just above the gap
# a second plate comes out from under it and covers the stern from above
spine = Planes((0, 4.6, 4), top=level(-1, 6.14, 8, 3.54), under=level(-1, 5.55, 8, 2.95), ahead=level(0.4, 0, 0.4, 1), aft=level(9.7, 4.0, 9.0, 2.0), side=((3.35, 5.0, 0.4), (3.0, 3.0, 9.0), (3.15, 5.9, 0.4)), edge=((2.9, 5.74, 0.4), (2.55, 3.40, 8.5), (3.3, 5.40, 0.4))).solid(0, "paint", 0.05)
# the stern fills the roof from below
T = Planes((0, 0.4, 0), a=level(-1.5, 0, -1.5, 1), z=level(10.5, 0, 10.5, 1), v=upright(4.0, -4, 3.3, 10.5), u=((4.0, 1.9, -4), (3.3, 1.2, 10.5), (2.9, 4.4, 2)), l=((4.0, -1.4, -4), (3.3, -1.0, 10.5), (2.6, -3.3, -4)), t=level(-1, 5.88, 8, 3.28), b=level(-4, -3.5, 10.5, -2.2))
tail = T.solid()
ship = [spine] + engine(0, 0.45, 3.65, 2.85, 8.0, 15.2, corner=0.34, root=0.97, ribs=(13.9, 14.3))
ship += both(lambda s: engine(s * 4.75, -0.6, 1.3, 1.35, -1.0, 8.4, corner=0.36, root=0.9, deep=1.8, vanes=(-0.4, 0.4)))
S, F = Skin([shell]), None
if not BARE:
    slit(shell, H, prism_x(strip((-1.3, 9), (-6.45, -2.3), 0.16), what="gap"), OUT)
    slit(shell, H, prism_x([(-30, -2.45), (20, -2.05), (20, -2.28), (-30, -2.68)], what="gap"), OUT, 0.35)
F = Fitted(shell)
seat = Planes((0, 5.5, -5), front=level(-7.9, 4.3, -6.7, 6.55), roof=level(-6.7, 6.80, -2.6, 7.15), aft=level(-2.8, 7.15, 0.2, 5.85), side=((1.95, 5, -6), (1.95, 5, -1), (1.45, 7.2, -4)), corner=((1.15, 4.3, -7.9), (0.95, 6.55, -6.7), (1.9, 5.2, -6.0)), back=level(2, 0, 2, 1), down=level(-6, 3.6, 0, 3.6))
if BARE:
    ship.append(seat.solid(0, "metal"))
else:
    panes = [((s * 0.50, 5.75, -20), (0, 0, 1), (0, -1, 0), 0.84, 1.15) for s in (1, -1)] + [((s * 20, 6.15, z), (-s, 0, 0), (0, 0, 1), 0.8, l) for s in (1, -1) for z, l in ((-5.15, 1.1),)] + [((s * 0.55, 20, -5.75), (0, -1, 0), (0, 0, 1), 0.85, 1.1) for s in (1, -1)]
    panes += [((s * 1.42, 5.75, -20), (0, 0, 1), (0, -1, 0), 0.55, 1.0) for s in (1, -1)]
    ship += cab(seat, panes) + [collar(seat, H, OUT, -1.0)]
    ship.append(band(H, prism_x(strip((3.6, 9), (-1.55, -2.3), 0.6)), OUT))
    for s in (1, -1):
        F.add(door(S.hit((s * 5.35, 20, -7.9), (0, -1, 0), (0, 0, 1)), 1.35, 3.6))
        F.add(jets(S.hit((s * 20, -0.7, -10.9), (-s, 0, 0), (0, 0, 1)), 0.8))
        F.add(jets(S.hit((s * 7.2, 20, -4.9), (0, -1, 0), (0, 0, 1)), 0.85))
        F.add(slots(S.hit((s * 20, -0.4, -4.4), (-s, 0, 0), (0, 0, 1)), 2, 0.16, 2.0, 0.42, 0.14, 0.0))
        for at, way in (((s * 2.5, 20, -12.2), (0, -1, 0)), ((s * 6.9, 20, -1.2), (0, -1, 0)), ((s * 2.6, 20, -7.2), (0, -1, 0)), ((s * 20, 0.3, -7.4), (-s, 0, 0))):
            ship += lamp(S.hit(at, way, (0, 0, 1)), 0.13, 3.4)
    F.add(lids(S.hit((-4.55, 20, -0.75), (0, -1, 0), (0, 0, 1)), 2, 3))
    F.add(slats(S.hit((4.55, 20, -0.75), (0, -1, 0), (0, 0, 1)), 1.5, 2.2))
    F.add(belly(S, ((0, -8.0, 1.5, 2.2),), ((2.4, -9.6), (-2.4, -9.6))))
    # the lip: a long slot with eyes in it
    m = S.hit((0, -1.35, -30), (0, 0, 1), (0, -1, 0))
    F.add(([well(m, outline(3.8, 0.85, 0.2), 0.45)], [lip(m, outline(3.8, 0.85, 0.2), 0.05, 0.014, "metal")]))
    for x in (-1.25, -0.45, 1.1):
        ship += [moved(t, m @ Matrix.Translation((x, -0.42, 0)) @ Matrix.Rotation(-math.pi / 2, 4, "X")) for t in eye(0, 0, 0, 0.27)]
    # under the hood: tanks, pipes and the beams that carry the armour
    R, Q, N, U = Skin([tail]), Fitted(tail), Skin([fore]), Fitted(fore)
    U.add(belly(N, ((3.0, -4.3, 1.5, 3.2), (-3.0, -4.3, 1.5, 3.2)), ((1.2, -5.6), (-1.2, -5.6))))
    for s in (1, -1):
        Q.add(slats(R.hit((s * 20, 0.35, 6.2), (-s, 0, 0), (0, 0, 1)), 1.2, 1.9))
        ship += lamp(R.hit((s * 20, 1.35, -0.9), (-s, 0, 0), (0, 0, 1)), 0.13, 3.6)
        ship += tank((s * 6.0, 2.3, -1.6), 0.55, 3.0) + tank((s * 7.5, -1.0, -1.6), 0.55, 2.0)
        ship.append(box((s * 6.55, 0.55, -1.44), (1.5, 1.45, 0.06), "heat"))         # where the heat of the guns goes: one sees it from behind only
        ship += [box((s * 6.55, 0.55 + 0.18 * k, -1.30), (1.75, 0.045, 0.34), "duct") for k in range(-4, 5)] + [box((s * 6.55 + t, 0.55, -1.34), (0.10, 1.65, 0.44), "metal", 0.02) for t in (-0.9, 0.9)]
        for x, y, r, stuff in ((4.9, 2.2, 0.13, "copper"), (5.25, 2.5, 0.13, "duct"), (4.5, 2.55, 0.17, "duct")):
            ship.append(pipe([(s * x, y, -1.6), (s * x, y, 1.6), (s * 3.9, y - 0.5, 4.2), (s * 3.2, y - 0.7, 5.2)], r, stuff, 12))
        ship.append(box((s * 4.9, 2.7, 0.0), (3.4, 0.40, 0.5), "metal", 0.08))
    ship += Q.done()
    for x, z, h in ((2.35, -2.6, 0.8), (2.35, -1.9, 0.55)):
        ship += antenna(S.hit((x, 20, z + 2.6), (0, -1, 0), (0, 0, 1)), h, 0.5 * h)
    U.done()
    ship += U.inside
ship += [fore] + F.done() + ([tail] if BARE else [])
show("out/draw/bulwark/c", ship, title="Bulwark C", idea="One thick hood of armour from the lip of the bow to the shoulders. Seen from behind, the hood is hollow, and the stern under it is slender and bare.", length=30, seed=2, paints={"heat": ((1.0, 0.30, 0.08), 0, 1, 2.5)},
     notes=[((-5.75, 2.80, -8.35), "gun compartments, flush when shut"), ((0, 6.2, -7.2), "crew of two, side by side"), ((-3.95, 5.35, -1.45), "launcher, six tubes")], view=(-38, 20), shift=(0.03, 0.045))
