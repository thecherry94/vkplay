"""Gnat B: hunched. The seat hangs low in the bow, both engines lie above and behind it under one back of armour."""
import sys; sys.path.insert(0, "out/draw/gnat")
from kit import *
M = six(((-3.6, .48, -.26, .86, -.44, -.66, .56, -.82), (-1.9, .66, .30, 1.20, .04, -.62, .84, -1.02), (2.3, .66, .6, 1.20, .3, -.55, .80, -.98), (3.0, .6, .5, 1.0, .25, -.30, .6, -.62)))
core = hull([(z + (.09 if i == 0 else 0), p) for i, (z, p) in enumerate(M)], "metal")
head = hull(wider(M, .08), "paint")
skin_h = Skin([head])
cut(head, prism_x([(-9, 3), (-2.20, 3), (-3.58, -.62), (-9, -.62)], what="paint")); cut(core, prism_x([(-9, 3), (-2.04, 3), (-3.50, -.84), (-9, -.84)]))
cut(head, prism_x([(-9, -.56), (9, -.50), (9, -9), (-9, -9)])); cut(head, prism_y([(-9, -1.0), (9, -1.0), (9, 9), (-9, 9)]))
half = [(.60, 1.16), (.90, 1.44), (1.72, 1.44), (2.62, .74), (2.62, .18), (1.86, -.36)]
ring = half + [(-x, y) for x, y in half[::-1]]
b = loft([[(x, y, z) for x, y in ring] for z in (-3, 2.5)], "paint")
back = Skin([b])
# ahead: a brow over the seat, cheeks cut back outwards; behind: cut in a slant
cut(b, prism_x([(-9, 9), (-1.72, 9), (-2.12, 1.20), (-2.12, .86), (-1.15, -.6), (-9, -.6)], what="paint"))
cut(b, prism_y([(-.62, -9), (.62, -9), (.62, -.62), (-.62, -.62)]))
for q in (1, -1):
    cut(b, prism_y([(q * 1.70, -9), (q * 1.70, -2.13), (q * 2.9, -.80), (q * 9, -.80), (q * 9, -9)], what="paint"))
cut(b, prism_x([(2.5, 9), (2.5, 1.44), (1.75, -.5), (1.75, -9), (9, -9), (9, 9)]))
inner = [(.60, 1.04), (.94, 1.32), (1.68, 1.32), (2.50, .68), (2.50, .24), (1.80, -.24)]
inner = inner + [(-x, y) for x, y in inner[::-1]]
cut(b, loft([[(x, y, z) for x, y in inner] for z in (1.35, 4)], "bay"))
# the trench along the back, between the engines
cut(b, prism_y([(-.42, -.1), (.42, -.1), (.42, 9), (-.42, 9)], .62, 9, "bay"))
skin = Skin([b])
cut(head, prism_y([(-.40, -9), (.40, -9), (.40, -3.22), (.30, -3.10), (-.30, -3.10), (-.40, -3.22)], -9, -.22, "bay")); cut(core, prism_y([(-.36, -9), (.36, -9), (.36, -3.06), (-.36, -3.06)], -.56, 9, "bay"))
ship = []
for x in (-.15, .15):
    ship += eye(x, -.40, -3.16, .085)
H = (0, .12, -1.20)
C = [(-3.12, [(0, .03), (.36, .03), (.48, -.03)]), (-2.06, [(0, 1.00), (.40, 1.00), (.61, .30)]), (-.60, [(0, 1.18), (.42, 1.18), (.61, .50)])]
ship += canopy(C, stuff="metal")
cut(head, tub(0, .96, -.4, 3, -2.9, -.9)); cut(core, tub(0, .94, -.36, 3, -2.86, -.40))
ship += pilot(H)
E = (1.55, .47, .80, .65, .42)
ship += both([*engine(*E, 1.0, 3.5), *ribs(*E, (2.70, 2.84, 2.98)), strap(*E, 2.28)])
for x, r_, st in ((-.28, .085, "duct"), (-.08, .05, "copper"), (.06, .05, "steel"), (.27, .085, "duct")):
    ship.append(pipe([(x, .76, -.05), (x, .78, 2.0), (x, .30, 2.42)], r_, st, 10))
for z in (.35, 1.15, 1.95):
    ship.append(box((0, .90, z), (.86, .09, .12), "metal", .02))
r = loft([[(x + math.copysign(.004, x), y + (.004 if y > .5 else -.004), z) for x, y in ring] for z in (1.0, 1.2)], "orange")
cut(r, prism_y([(-1.0, 9), (-1.0, -9), (1.0, -9), (1.0, 9)]))
ship.append(r)
for q in (1, -1):
    ship += fit(b, door(skin.hit((q * 2.17, 9, .02), (0, -1, 0), (0, 0, 1)), .36, 1.45))
    ship += fit(b, louvres(skin.hit((q * 1.30, 9, .25), (0, -1, 0), (0, 0, 1)), .56, .90, .11, .12))
    ship += fit(b, jets(skin.hit((q * 9, .44, -.25), (-q, 0, 0), (0, 0, 1)), .36))
    ship += lamps(skin, [(q * 1.30, 9, -1.45)])
    ship += lamps(skin_h, [(q * .78, 9, -3.15)])
ship += [core, head, b]
looks("out/draw/gnat/b", ship, title="Gnat B", idea="The smallest raider, it comes in groups. The seat hangs low in the bow; two engines lie above and behind it, under one back of armour.", length=7.1, size_of="less than half a Sparrow",
      notes=[((-2.17, 1.09, .02), "one small gun in each shoulder, flush when shut"), ((0, .52, -2.62), "one seat, low between the shoulders")], view=(-26, 20), shift=(.03, .05))
