"""Bulwark B: high and narrow. Two tall walls of armour meet ahead in a blunt stem, as on an icebreaker; they are farthest apart where they end, and behind that step the machinery is slender and bare."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *
END, OUT = 3.0, 0.42
H = Planes((0, 0, -3), nose=level(-18.5, -2.6, -17.0, 3.0), stern=level(END + 3, 0, END + 3, 1),
           wall=((0.9, 0.0, -17.8), (5.0, 3.9, END), (5.3, -3.0, END)), up=((0.9, 2.4, -17.2), (5.0, 3.9, END), (1.9, 7.2, END)), low=((1.0, -2.4, -18.4), (5.3, -3.2, END), (2.4, -5.6, END)),
           rake=level(-17.1, 2.9, -6.0, 6.7), top=level(-6.0, 6.7, END, 7.2), b0=level(-18.4, -2.8, -12.0, -5.6), b1=level(-12.0, -5.6, END, -5.6))
core, shell = H.solid(), H.solid(OUT, "paint", 0.06, {"low": "metal", "b0": "metal", "b1": "metal"})
end = [(END + 1.2, 9), (END + 0.6, 3.9), (END - 1.4, -3.3), (END - 6.0, -3.3), (END - 7.6, -9), (20, -9), (20, 9)]       # where the armour ends, from the side
cut(shell, prism_x(end))
cut(core, prism_x([(z - 0.9 if y > -2 else z, y) for z, y in end[:3]] + [(END - 1.9, -9), (20, -9), (20, 9)]))
# what the armour leaves bare: a slender tail, and two engines one above the other
T = Planes((0, 0.2, 2), a=level(0.5, 0, 0.5, 1), z=level(9.5, 0, 9.5, 1), v=upright(3.5, -3, 2.9, 9.5), u=((3.5, 4.2, -3), (2.9, 4.0, 9.5), (2.0, 5.9, -3)), l=((3.5, -3.2, -3), (2.9, -3.0, 9.5), (2.0, -4.9, -3)), t=level(-3, 5.9, 9.5, 5.3), b=level(-3, -4.9, 9.5, -4.4))
tail = T.solid()
ship = []
ship += engine(0, 2.95, 2.75, 2.25, 5.0, 16.8, corner=0.36, root=0.8, ribs=(15.5, 15.9)) + engine(0, -2.15, 2.75, 2.1, 4.0, 15.4, corner=0.36, root=0.8, ribs=(14.1, 14.5))
ship.append(cap(0, 2.95, 2.75, 2.25, 8.4, 14.6, corner=0.36, low=0.35))
# a second layer of armour over the bow; the seat lies behind the step where it ends
bow = H.solid(OUT + 0.32, "paint", 0.06, low=OUT - 0.05, b0=OUT - 0.05, b1=OUT - 0.05)
cut(bow, prism_x([(-9.5, 9), (-9.75, 7.6), (-12.3, -3.0), (-13.7, -9), (20, -9), (20, 9)], what="paint"))
if not BARE:
    slit(shell, H, prism_x(strip((-9.18, 9), (-12.15, -3.0), 0.30), what="gap"), OUT)
    for t in (shell, bow):
        slit(t, H, prism_x([(-30, -2.98), (20, -3.42), (20, -3.66), (-30, -3.22)], what="gap"), OUT, 0.35)
S = Skin([shell, bow])
F, B = Fitted(shell), Fitted(bow)
seat = Planes((0, 6, -6), front=level(-9.9, 5.6, -8.5, 7.30), roof=level(-8.5, 7.40, -3.4, 7.95), aft=level(-3.8, 7.95, 2.0, 7.45), side=((1.55, 5.6, -9), (1.55, 5.6, -2), (1.15, 7.8, -5)), corner=((0.95, 5.6, -9.9), (0.75, 7.30, -8.5), (1.5, 6.0, -8.3)), back=level(2.2, 0, 2.2, 1), down=level(-9, 5.0, 0, 5.0))
if BARE:
    ship.append(seat.solid(0, "metal"))
else:
    panes = [((s * 0.38, 6.55, -20), (0, 0, 1), (0, -1, 0), 0.62, 1.15) for s in (1, -1)] + [((s * 20, 6.95, z), (-s, 0, 0), (0, 0, 1), 0.66, l) for s in (1, -1) for z, l in ((-7.05, 1.15), (-5.65, 1.15))] + [((s * 0.42, 20, z), (0, -1, 0), (0, 0, 1), 0.62, 1.1) for s in (1, -1) for z in (-7.6, -6.2)]
    panes += [((s * 1.13, 6.45, -20), (0, 0, 1), (0, -1, 0), 0.40, 0.95) for s in (1, -1)]
    ship += cab(seat, panes) + [collar(seat, H, OUT, 0.0, 0.07, 0.07)]
    ship.append(band(H, prism_x(strip((1.55, 9), (-1.55, -3.35), 0.55)), OUT))
    for s in (1, -1):
        F.add(door(S.hit((s * 2.95, 20, -2.6), (0, -1, 0), (0, 0, 1)), 1.35, 4.2))
        B.add(jets(S.hit((s * 20, 0.2, -15.4), (-s, 0, 0), (0, 0, 1)), 0.75))
        F.add(jets(S.hit((s * 20, 2.5, 1.9), (-s, 0, 0), (0, 0, 1)), 0.8))
        F.add(slots(S.hit((s * 20, -1.3, -5.0), (-s, 0, 0), (0, 0, 1)), 2, 0.16, 2.0, 0.42, 0.14, 0.0))
        for at, way in (((s * 20, 2.1, -13.9), (-s, 0, 0)), ((s * 20, 2.9, -5.4), (-s, 0, 0)), ((s * 20, -1.9, -9.6), (-s, 0, 0)), ((s * 2.6, 20, -6.6), (0, -1, 0))):
            ship += lamp(S.hit(at, way, (0, 0, 1)), 0.13, 3.4)
    F.add(lids(S.hit((-20, 0.9, -2.9), (1, 0, 0), (0, 0, 1)), 2, 4))
    F.add(door(S.hit((20, 0.3, -2.4), (-1, 0, 0), (0, 1, 0)), 1.0, 1.9, "metal", False, 0.12))
    # eyes in a slot of the stem
    m = S.hit((0, 0.3, -30), (0, 0, 1), (0, -1, 0))
    B.add(([well(m, outline(0.95, 2.0, 0.2), 0.45)], [lip(m, outline(0.95, 2.0, 0.2), 0.05, 0.014, "metal")]))
    for k in (-0.5, 0.35):
        ship += [moved(t, m @ Matrix.Translation((0, -0.42, k)) @ Matrix.Rotation(-math.pi / 2, 4, "X")) for t in eye(0, 0, 0, 0.27)]
    N, U = Skin([core]), Fitted(core)
    U.add(belly(N, ((0, -1.3, 1.5, 2.8),)))
    U.done()
    ship += U.inside
    # the tail: heat goes out at its sides, two tanks and a few pipes lie along it
    R, Q = Skin([tail]), Fitted(tail)
    for s in (1, -1):
        Q.add(slats(R.hit((s * 20, 1.9, 6.4), (-s, 0, 0), (0, 0, 1)), 1.7, 3.0))
        ship += tank((s * 3.9, -0.6, 2.2), 0.62, 5.6)
        for y, r, stuff in ((0.45, 0.11, "copper"), (0.78, 0.13, "duct"), (-1.75, 0.13, "duct")):
            ship.append(pipe([(s * 3.3, y, 1.0), (s * 3.45, y, 3.0), (s * 3.2, y, 9.0), (s * 2.6, y, 9.9)], r, stuff, 12))
        for z in (3.4, 6.4):
            ship.append(box((s * 3.4, -0.55, z), (1.0, 0.34, 0.5), "metal", 0.08))
    ship += Q.done()
    for x, z, h in ((0.9, 3.0, 1.6), (0.9, 3.9, 1.1)):
        ship += antenna(R.hit((x, 20, z + 1.9), (0, -1, 0), (0, 0, 1)), h, 0.5 * h)
ship += [core] + F.done() + B.done() + ([tail] if BARE else [])
show("out/draw/bulwark/b", ship, title="Bulwark B", idea="Two tall walls of armour that meet in a blunt stem, so shots from ahead glance off. From the side it is a large target, and behind the armour its machinery is bare.", length=35, seed=2,
     notes=[((-3.0, 5.9, -2.6), "gun compartments, flush when shut"), ((0, 7.4, -9.4), "crew of two, one behind the other"), ((-4.35, 0.9, -2.9), "launcher, eight tubes")], view=(-38, 20))
