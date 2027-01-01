"""Petrel C: a slim blade whose mass sits high amidships; the back is closed, the trench runs along each side."""
import sys; sys.path.insert(0, "out/draw/petrel")
from kit import *
# z, crest half, top, edge half, edge up, edge low, keel half, keel
R = ((-75, 5.4, 2.6, 8.6, .8, -2.2, 5.2, -4.8), (-46, 5.8, 5.0, 12.6, 1.2, -2.6, 6.6, -7.2), (-24, 6.2, 6.6, 19.6, 1.6, -2.8, 8.2, -9.0), (-10, 6.0, 12.2, 23.0, 2.0, -2.8, 9.0, -10), (10, 6.0, 12.8, 23.4, 2.2, -2.8, 9.2, -10.4), (48, 5.8, 10.0, 18.4, 2.0, -2.6, 8.6, -9.0), (71, 5.4, 7.2, 14.8, 1.6, -2.2, 7.6, -7.2))
rows = [(z, [(0, t), (a, t), (w, m), (w, n), (c, b), (0, b)]) for z, a, t, w, m, n, c, b in R]
S = Ship()
SIDE, EDGE = MIDDLE, LOWER
inner = lambda z: float(np.interp(z, (-26, -8, 14, 62), (23.5, 17.6, 17.4, 12.4)))                     # where the belt begins, from above
BELT = [(2.5, [(inner(-26), -26), (inner(-8), -8), (inner(6), 6), (40, 6), (40, -26)]), (3.0, [(inner(6.8), 6.8), (inner(14), 14), (inner(34), 34), (40, 34), (40, 6.8)]), (3.5, [(inner(34.8), 34.8), (inner(61), 61), (40, 56), (40, 34.8)])]
core = hull(rows, LOWER)
low1 = [(-75, -.1), (-46, .5), (-20, 1.0), (40, 1.1), (75, .6)]                 # where the armour of the sides ends; below it the gallery begins
up_ = [slab(rows, 1.8, [(6.25, -2), (40, 9), (40, 42), (6.25, 31)], low1, SIDE, .28, EDGE),
       slab(rows, 2.3, [(6.25, 30), (40, 41), (40, 60), (6.25, 67)], low1, SIDE, .28, EDGE),
       *(slab(rows, *q, low1, LIGHT, .30, MIDDLE) for q in BELT)]                                       # the belt: a second layer along her widest part
mid_ = [slab(rows, .7, sym([(40, -78), (40, -30), (0, -39)]), low1, SIDE, .22, EDGE), slab(rows, 1.3, sym([(0, -37.8), (40, -28.8), (40, 10), (6.25, -1), (6.25, -12), (0, -12)]), low1, SIDE, .26, EDGE),
        slab(rows, 1.9, sym([(5.9, -13), (5.9, 27), (0, 29.6)]), 5, BLUE, .26, MIDDLE), slab(rows, 2.4, sym([(0, 28.6), (5.9, 26), (5.9, 64)]), 5, BLUE, .26, MIDDLE),
        slab(rows, .8, sym([(40, -73), (40, -32), (0, -24)]), -40, LOWER, .22, None, -2.7),
        slab(rows, 1.2, sym([(0, -22.5), (40, -30.5), (40, 18), (0, 26)]), -40, LOWER, .25, None, -2.9),
        slab(rows, 1.6, sym([(0, 27.5), (40, 19.5), (40, 64)]), -40, LOWER, .25, None, -2.9)]
armour = both(up_) + mid_
skin = Skin([core] + armour)
plate = bow_plate(rows, LOWER)
S.add(core, plate, armour)
for out, plan in BELT[:2]:                                                     # one orange line, along the upper edge of the belt
    z0, z1 = max(plan[0][1], -12) + .3, plan[-3][1] - .3
    S.add(both([slab(rows, out + .035, [(inner(z0) + .75, z0), (inner(z1) + .75, z1), (inner(z1) + 1.35, z1), (inner(z0) + 1.35, z0)], 0, LINE, 0)]))
S.add(bridge(7.0, -30, 11.6, 21.0, 6.2, 4.8, 6.0, MIDDLE, BLUE))
bodies = [core, plate] + armour
S.sink(slot_bow(-75.9, -.85, 6.0))
for s in (1, -1):
    S.add(engine(s * 10.2, -.1, 4.3, 3.9, 54, 75.0, (4, 3)))
S.add(engine(0, .2, 4.6, 5.4, 56, 76.5, (4, 4)))
S.sink(opened(down(skin, -12.0, 15), 14, 7, 10)), S.sink(shut(down(skin, 12.0, 15), 7, 10, MIDDLE))
S.sink(shut(down(skin, 0, 46), 7, 10, BLUE)), S.sink(shut(up(skin, 0, 4), 7, 10, LOWER))
S.sink(shut(down(skin, 0, -56), 6.4, 9, MIDDLE))
S.sink(bay(-1, 21.9 + 1.5, -.85, 30, 11, 3.5))
rng = random.Random(4)
for s in (1, -1):
    # the gallery: windows in two rows ahead, frames and pipes farther back
    for y, z0, z1, k in ((-.9, -60, -42, 2), (-.9, -18, 0, 3), (-.9, 48, 60, 6)):
        S.add(windows(skin, s, y, z0, z1, seed=k + (s > 0) * 9))
    for z in np.arange(-32, 66, 5.2):
        if s < 0 and 22 < z < 38:
            continue
        m = beside(skin, s, -.7, float(z))
        S.add(moved(box((0, .35, 0), (3.6, .9, .5), LOWER, .1), m))
    S.add(pipe([tuple(beside(skin, s, .55, float(z)).translation + Vector((s * .35, 0, 0))) for z in np.arange(40, 66, 5)], .28, "duct", 10))
    S.sink(ports(down(skin, s * 8, -66), 3)), S.sink(ports(down(skin, s * 15, 50), 4))
    S.sink(grilles(down(skin, s * 9.0, 38), 1.6, 7.0)), S.sink(grilles(down(skin, s * 11.3, 38), 1.6, 7.0))
    for x, z in ((6.0, -62), (9, -34), (17, -14), (9, 24), (13, 56)):
        S.add(lamp(down(skin, s * x, z), .22, 7.0))
S.add(mast(0, 13.4, -12.0))
for s in (1, -1):
    S.add(words('PETREL', down(skin, s * 8.8, -55), 1.6, LIGHT, s), words('31', down(skin, s * 12.6, -6), 4.0, LIGHT, s))
S.cut_into(bodies)
own = list(S.things)
S.add(fighter((-31, -7, -51), 5, -6))
looks("out/draw/petrel/c", S.things, own, title="Petrel C", idea="A slim hull whose mass sits high in the middle. Its back is closed; a belt of armour covers the sides, and the machines lie below it.", view=(-38, 22), seed=2, notes=[((0, -.85, -76), "the long gun: its mouth is a slot in the bow"), ((0, 12.6, 46), "five turrets, each in a compartment of its own"), ((-31, -7, -51), "a fighter, 26 m")], paints={**COLOURS, "dark": ((0.145, 0.153, 0.166), 0.25, 0.42, 0)})
