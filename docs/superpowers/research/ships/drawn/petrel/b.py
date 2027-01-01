"""Petrel B: a long narrow body, and a block of armour at each side of its rear half; what joins them is dark and lies deep."""
import sys; sys.path.insert(0, "out/draw/petrel")
from kit import *
# the body. z, crest half, top, edge half, edge up, edge low, keel half, keel
R = ((-75, 5.0, 2.8, 8.0, .8, -2.2, 5.0, -4.8), (-44, 5.2, 6.0, 10.6, 1.4, -2.6, 5.8, -7.4), (-20, 5.4, 7.6, 12.4, 1.8, -2.8, 7.2, -9.2), (-10, 5.4, 10.4, 12.2, 2.0, -2.8, 7.4, -9.8), (50, 5.6, 11.2, 12.2, 2.2, -2.8, 7.6, -10.4), (70, 5.2, 9.2, 11.2, 2.2, -2.2, 6.8, -8.6))
rows = [(z, [(0, t), (a, t), (w, m), (w, n), (c, b), (0, b)]) for z, a, t, w, m, n, c, b in R]
# the flanks: inner wall, crest, top, edge, edge up, edge low, keel, bottom
F = ((-31, 19.6, 21.5, 3.6, 26.0, .8, -2.0, 23.5, -3.8), (-20, 18.8, 23.0, 6.4, 30.4, 1.4, -2.4, 25.5, -6.0), (20, 18.8, 23.5, 7.4, 31.8, 1.6, -2.4, 26.5, -6.8), (54, 18.8, 23.5, 7.4, 31.8, 1.6, -2.4, 26.5, -6.8), (69, 19.2, 23.0, 6.2, 29.4, 1.4, -2.0, 25.5, -5.6))
flank = [(z, [(i, t), (o, t), (w, m), (w, n), (k, b), (i, b)]) for z, i, o, t, w, m, n, k, b in F]
front = lambda d=0.0: [(0, -28 + d), (21.0, -28 + d), (35.5, -17 + d)]             # from above the flanks are cut at a slant ahead
S = Ship()
core = hull(rows, LOWER)
f_core = block(flank, 0, LOWER)
cut(f_core, prism_y([(0, 90), *front(1.2), (60, 3), (60, 90)], -40, 40, LOWER), "INTERSECT")
root = prism_y([(0, -12), (10.5, -12), (20.5, 2), (20.5, 64), (0, 64)], -5.2, .2, LOWER)
collar = prism_y([(9, -9), (20.5, 7), (20.5, 11), (9, -3)], -5.8, 3.4, MIDDLE)
up_ = [slab(rows, .7, [(1.7, -78), (40, -78), (40, -40), (1.7, -46)], [(-75, -.7), (-44, -.5)], LIGHT, .22, MIDDLE),
       slab(rows, 1.2, [(2.2, -45), (40, -39), (40, -6), (2.2, -18)], [(-45, -.5), (0, -.3)], LIGHT, .26, MIDDLE),
       block_slab(flank, .7, [(18.6, -28), *front(0)[1:], (40, -6), (18.6, -14)], -.5, LIGHT, .24),
       block_slab(flank, 1.2, [(18.4, -15), (40, -7), (40, 22), (18.4, 14)], -.4, BLUE, .26),
       block_slab(flank, 1.7, [(18.2, 13), (40, 21), (40, 62), (18.2, 66)], -.2, LIGHT, .28)]
low_ = [block_slab(flank, .6, [(18.6, -27.4), *front(.6)[1:], (40, 20), (18.6, 20)], -40, MIDDLE, .22, None, -2.9),
        block_slab(flank, 1.0, [(18.4, 21.5), (40, 21.5), (40, 62), (18.4, 62)], -40, MIDDLE, .22, None, -2.9)]
mid_ = [slab(rows, 1.7, sym([(5.2, -12), (40, 6), (40, 30), (0, 22)]), .6, LIGHT, .28, MIDDLE),
        slab(rows, 2.2, sym([(0, 21), (40, 29), (40, 62), (5, 68)]), .6, LIGHT, .28, MIDDLE),
        slab(rows, .35, sym([(1.25, -73.5), (1.25, -30)]), 0, MIDDLE, 0),
        slab(rows, .7, sym([(40, -73), (40, -36), (0, -30)]), -40, MIDDLE, .22, None, -3.2),
        slab(rows, 1.1, sym([(0, -28.5), (40, -34.5), (40, 20), (0, 26)]), -40, MIDDLE, .25, None, -3.4),
        slab(rows, 1.5, sym([(0, 27.5), (40, 21.5), (40, 64)]), -40, MIDDLE, .25, None, -3.4)]
armour = both(up_ + low_) + mid_
blocks = [core, bow_plate(rows)] + both([f_core, root, collar])
skin = Skin(blocks + armour)
S.add(blocks, armour, both([block_slab(flank, 1.235, [(18.6, -14.3), (40, -6.3), (40, -5.5), (18.6, -13.5)], -.1, LINE, 0)]))
S.add(bridge(7.4, -32, 11.2, 23.0, 5.0, stuff=MIDDLE))
bodies = blocks + armour
for s in (1, -1):
    S.add(machinery(6, 63, 2.1, .2, 3 + s, 4.5, s * 16.1))
    for z0, z1 in ((24, 31), (47, 54)):                                        # armour goes across the trench twice
        S.add(chamfer(loft([[(s * x, y, z) for x, y in ((11.0, 6.4), (19.2, 7.4), (19.2, 6.2), (11.0, 5.2))] for z in (z0, z1)], MIDDLE), .15, None, 50))
    S.add(engine(s * 24.8, .2, 5.3, 4.0, 56, 75.0, (5, 4)), engine(s * 5.3, .2, 4.3, 5.0, 56, 76.5, (4, 4)))
S.sink(slot_bow(-75.9, -.85, 6.0))
S.sink(opened(down(skin, -24.9, 1), 14, 7, 10, BLUE)), S.sink(shut(down(skin, 24.9, 1), 7, 10, BLUE))
S.sink(shut(down(skin, 0, 44), 7, 10)), S.sink(shut(up(skin, 0, 0), 7, 10, MIDDLE))
S.sink(shut(down(skin, 0, -56), 6.4, 9, MIDDLE))
S.sink(bay(-1, 31.8 + 1.4, -.6, 34, 11, 3.6))
for s in (1, -1):
    S.add(windows(skin, s, -1.6, -66, -42, seed=3), windows(skin, s, -1.6, -36, -20, seed=5), windows(skin, s, -1.3, 2, 20, seed=4), windows(skin, s, -1.3, 44, 58, seed=6))
    S.sink(ports(down(skin, s * 8, -66), 3)), S.sink(ports(down(skin, s * 28.4, 46), 4))
    S.sink(grilles(down(skin, s * 21.0, 36), 1.6, 7.0)), S.sink(grilles(down(skin, s * 23.2, 36), 1.6, 7.0))
    for x, z in ((6.0, -62), (8.5, -34), (23.4, -18), (25.4, 20), (9, 30)):
        S.add(lamp(down(skin, s * x, z), .22, 7.0))
S.add(mast(0, 12.2, -14.0))
for s in (1, -1):
    S.add(words('PETREL', down(skin, s * 8.4, -55), 1.6, MIDDLE, s), words('31', down(skin, s * 27.9, 13), 3.6, LIGHT, s))
S.cut_into(bodies)
own = list(S.things)
S.add(fighter((-34, -7, -50), 5, -6))
looks("out/draw/petrel/b", S.things, own, title="Petrel B", idea="A long narrow body around the gun, and a block of armour at each side, as on the Harrier. What joins them is dark and lies deep.", view=(-38, 22), seed=2, notes=[((0, -.85, -76), "the long gun: its mouth is a slot in the bow"), ((0, 13.4, 44), "five turrets, each in a compartment of its own"), ((-34, -7, -50), "a fighter, 26 m")])
