"""Gnat A: a wedge out of a few flat plates that grows towards one engine; the engine lies open between its two flanks."""
import sys; sys.path.insert(0, "out/draw/gnat")
from kit import *
Z0, Z1 = -4.3, 2.6
M = six(((Z0, .42, .02, .84, -.23, -.46, .50, -.60), (Z1, 1.08, 1.42, 2.55, .54, -.52, 1.25, -1.12)))      # the slopes at both ends are parallel, so every face is flat
top = lambda z: .12 + 1.40 * (z - Z0) / (Z1 - Z0)
slant = lambda by, what: prism_x([(-9, 3), (Z0 - .02 + by, 3), (Z0 + .34 + by, -2), (-9, -2)], what=what)
core = hull(M, "metal")
core_ = Skin([core])
s = hull(wider(longer(M, Z0 - .1, 3.05), .10), "paint")
skin = Skin([s])
# the shell: only above, open over the engine, its corners behind cut
cut(s, prism_x([(-9, -.42), (9, -.55), (9, -9), (-9, -9)]))
cut(s, prism_y([(-1.24, 9), (-1.24, 1.15), (-.86, .72), (.86, .72), (1.24, 1.15), (1.24, 9)]))
# behind: one slant, seen from the side and from above; the armour is a layer there, the hull inside ends a little earlier
def stern(t, by):
    cut(t, prism_x([(1.90 - by, 9), (1.90 - by, 1.55), (2.78 - by, -.60), (2.78 - by, -9), (9, -9), (9, 9)]))
    for q in (1, -1):
        cut(t, prism_y([(q * 1.75, 9), (q * 1.75, 2.90 - by), (q * 2.8, 1.72 - by), (q * 9, 1.72 - by), (q * 9, 9)]))
def facet(q, more=0.0, what="paint"):
    """The inner edge of a flank falls towards the engine: what is taken off, one plane that begins in the corner of the opening."""
    ring = lambda z, k: [(q * x, y, z) for x, y in ((1.0, top(z) - .20 - .42 * k - more), (1.24 + .32 * k + more, top(z) - .17 - .16 * k - .3 * more), (1.24 + .32 * k + more, 3), (1.0, 3))]
    return loft([ring(1.15, 0), ring(3.7, 3)], what)
inner = hull(wider(longer(M, 0, 3.5), .015), "bay", crease=0)
cut(inner, prism_x([(-9, 9), (1.10, 9), (1.10, 1.55), (1.98, -.60), (1.98, -9), (-9, -9)])); cut(inner, prism_y([(-1.34, 9), (-1.34, -9), (1.34, -9), (1.34, 9)]))
cut(inner, facet(1, .10)); cut(inner, facet(-1, .10))
cut(s, inner)
cut(s, facet(1)); cut(s, facet(-1)); cut(core, facet(1, .13, "metal")); cut(core, facet(-1, .13, "metal"))
stern(s, 0)
cut(core, prism_y([(-1.16, 9), (-1.16, 1.2), (-.80, .80), (.80, .80), (1.16, 1.2), (1.16, 9)], -.62, 9, "bay"))
stern(core, .28)
cut(s, slant(0, "paint")); cut(core, slant(.14, "metal"))
# the bow: one notch, in it two eyes
cut(s, prism_y([(-.36, -9), (.36, -9), (.36, -3.72), (.24, -3.50), (-.24, -3.50), (-.36, -3.72)]))
# the seat
H = (0, .24, -1.16)
rim = lambda z: top(z) - .03
C = [(-3.02, [(0, rim(-3.02) + .05), (.35, rim(-3.02) + .05), (.45, rim(-3.02))]), (-1.98, [(0, 1.20), (.37, 1.20), (.58, rim(-1.98))]), (-.86, [(0, 1.31), (.37, 1.31), (.60, rim(-.86))]), (.52, [(0, top(.52) + .03), (.37, top(.52) + .03), (.60, rim(.52))])]
ship = canopy(C[:3], front=True, stuff="metal") + canopy(C[2:], front=False, stuff="paint", glass=lambda i, k: False, thick=.08)
cut(s, tub(0, .96, -.4, 3, -2.84, -.40)); cut(core, tub(0, .94, -.24, 3, -2.82, -.42))
ship += pilot(H)
# the engine, held by two collars
E = (0, .08, 1.06, 1.04, .46)
ship += engine(*E, .84, 4.3)
ship += [strap(*E, 1.40), strap(*E, 2.02)] + ribs(*E, (3.05, 3.22, 3.39))
for z in (1.48, 2.10):
    ship.append(box((0, .30, z), (2.5, .26, .12), "metal", .02))
# red, one line over both flanks
r = hull(wider(longer(M, Z0 - .1, 3.05), .104), "orange", crease=0)
within(r, prism_x([(.98, 9), (1.16, 9), (1.16, -.50), (.98, -.50)]))
cut(r, prism_y([(-1.24, 9), (-1.24, -9), (1.24, -9), (1.24, 9)]))
cut(r, facet(1)); cut(r, facet(-1))
ship.append(r)
for q in (1, -1):
    ship += fit(s, door(skin.hit((q * 1.16, 9, -.95), (0, -1, 0), (0, 0, 1)), .36, 1.75))
    ship += fit(s, jets(skin.hit((q * .74, 9, -3.05), (0, -1, 0), (0, 0, 1)), .34))
    ship += fit(s, louvres(skin.hit((q * 1.93, 9, 1.50), (0, -1, 0), (0, 0, 1)), .50, .46, .10, .12))
    ship += fit(s, slots(skin.hit((q * 9, -.05, .20), (-q, 0, 0), (0, 0, 1)), 2, .07, .80, .19, .08, 0.0))
    ship += lamps(skin, [(q * .62, 9, -3.62), (q * 1.50, 9, .45)])
for x in (-.15, .15):
    ship += eye(x, -.20, -3.62, .085)
ship += [core, s]
looks("out/draw/gnat/a", ship, title="Gnat A", idea="The smallest raider, it comes in groups. A wedge of a few flat plates: one seat, and behind it one large engine.", length=8.4, size_of="less than half a Sparrow",
      notes=[((-1.16, .68, -.95), "one small gun in each flank, flush when shut"), ((0, 1.13, 1.75), "the engine lies open, held by two collars")], view=(-38, 24), shift=(.05, .05))
