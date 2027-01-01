"""Petrel A: three blocks, each wider than the one ahead of it; the mass sits at the stern."""
import sys; sys.path.insert(0, "out/draw/petrel")
from kit import *
# z, crest half, top, edge half, edge up, edge low, keel half, keel
R = ((-75, 5.6, 2.8, 9.4, .8, -2.2, 5.8, -4.8), (-47, 5.4, 5.6, 13.0, 1.2, -2.4, 6.8, -6.6), (-28, 5.4, 6.9, 20.0, 1.6, -2.4, 8.4, -8.2), (-16, 5.5, 7.6, 20.6, 1.7, -2.4, 9.0, -8.8), (-9, 5.6, 10.2, 20.9, 1.9, -2.4, 9.2, -9.1), (12, 5.8, 10.8, 21.8, 2.2, -2.4, 9.8, -9.6),
     (27, 6.2, 11.2, 29.0, 2.4, -2.2, 11, -10.2), (58, 6.2, 11.0, 30, 2.6, -2.0, 11, -9.8), (71, 6.0, 9.4, 27, 2.4, -1.6, 9.6, -8.2))
rows = [(z, [(0, t), (a, t), (w, m), (w, n), (c, b), (0, b)]) for z, a, t, w, m, n, c, b in R]
top = lambda z: float(np.interp(z, [r[0] for r in R], [r[2] for r in R]))
S = Ship()
core = hull(rows, LOWER)
TR = 4.2                                                                       # half the width of the long trench
cut(core, prism_x([(-4, 25), (-4, 7.4), (62, 7.8), (74, 6.8), (74, 25)], -TR, TR, LOWER))
# ---- armour above: four slabs a side, each a little farther out than the one ahead of it and laid over its end
side = lambda *p: list(p)
up_ = [slab(rows, 0.7, side((1.7, -78), (40, -78), (40, -36), (1.7, -44)), [(-75, -.9), (-30, -.6)], LIGHT, .22, MIDDLE),
       slab(rows, 1.2, side((2.4, -43.0), (40, -35.0), (40, 6), (TR + .1, -8.0)), [(-45, -.5), (6, -.3)], LIGHT, .28, MIDDLE),
       slab(rows, 1.8, side((TR + .1, -14.0), (40, 0), (40, 27), (TR + .1, 16)), [(-20, -.2), (40, 0)], BLUE, .28, MIDDLE),
       slab(rows, 2.3, side((TR + .1, 15.0), (40, 26), (40, 51), (TR + .1, 42)), [(10, 0), (75, .2)], LIGHT, .30, MIDDLE),
       slab(rows, 2.8, side((TR + .1, 41.0), (40, 50), (40, 62), (TR + .1, 70)), [(20, 0), (75, .2)], LIGHT, .30, MIDDLE)]
mid_ = [slab(rows, .35, sym([(1.25, -73.5), (1.25, -30)]), 0, MIDDLE, 0), slab(rows, 1.1, sym([(0, -20), (40, -28.5), (40, 20), (0, 28)]), -40, MIDDLE, .25, None, -3.1)]
line_ = both([stripe(rows, 1.8, side((TR + .2, -13.2), (40, .8), (40, 1.6), (TR + .2, -12.4)), .1)])
low_ = [slab(rows, 0.7, side((1.2, -73), (40, -73), (40, -30), (1.2, -22)), -40, MIDDLE, .22, None, -3.0),
        slab(rows, 1.5, side((1.2, 29.5), (40, 21.5), (40, 64), (1.2, 64)), -40, MIDDLE, .25, None, -3.0)]
armour = both(up_ + low_) + mid_
skin = Skin([core] + armour)
bodies = [core, bow_plate(rows)] + armour
S.add(bodies, line_)
S.add(bridge(7.2, -31, 11.4, 22.0, 4.9, stuff=MIDDLE))
if os.environ.get("FULL", "1") == "1":
    S.add(machinery(-3, 64, TR, lambda z: float(np.interp(z, (-4, 62, 74), (7.4, 7.8, 6.8)))))
    S.sink(slot_bow(-75.9, -.85))
    for s in (1, -1):
        S.add(engine(s * 8.3, .3, 4.6, 4.5, 56, 76.0, (4, 4)), engine(s * 19.4, .5, 5.2, 3.3, 54, 75.5, (5, 3)))
    # five turrets: two on the shoulders, two over the engines, one below
    S.sink(opened(down(skin, -13.0, -19), 18)), S.sink(shut(down(skin, 13.0, -19), 7, 10))
    S.sink(shut(down(skin, 17, 52), 7, 10)), S.sink(shut(down(skin, -17, 52), 7, 10))
    S.sink(shut(up(skin, 0, 4), 7, 10, MIDDLE))
    S.sink(bay(-1, 29.6 + 2.3, -.9, 42, 11, 3.6))
    for s in (1, -1):
        S.add(windows(skin, s, -1.55, -66, -40, seed=3), windows(skin, s, -1.45, -24, -2 if s < 0 else 20, seed=4), windows(skin, s, -1.2, 50, 60, seed=6), windows(skin, s, -1.3, 2, 11, seed=8))
        for x, z, n in ((7.4, -66, 3), (24.5, 36, 4)):
            S.sink(ports(down(skin, s * x, z), n))
        S.sink(grilles(down(skin, s * 8.6, 31), 1.7, 7.0)), S.sink(grilles(down(skin, s * 11.2, 31), 1.7, 7.0))
        S.sink(hatch(down(skin, s * 7.5, -40.5)))
        for x, z in ((5.0, -58), (9.5, -31), (19, 4), (9.0, 40), (26, 52)):
            S.add(lamp(down(skin, s * x, z), .22, 7.0))
    S.sink(dock(beside(skin, 1, -.5, -12)))
    S.add(mast(0, 11.8, -18.0))
    for s in (1, -1):
        S.add(words('PETREL', down(skin, s * 9.6, -56), 1.7, MIDDLE, s), words('31', down(skin, s * 14.5, 8.5), 4.6, LIGHT, s))
    S.cut_into(bodies)
own = list(S.things)
S.add(fighter((-34, -8, -50), 5, -6))
looks("out/draw/petrel/a", S.things, own, title="Petrel A", idea="One broad hull in three steps, each wider than the one ahead. Between the slabs of its armour one long trench holds the machines.", view=(-38, 22), seed=2, notes=[((0, -.85, -76), "the long gun: its mouth is a slot in the bow"), ((-17, 9.5, 52), "five turrets, each in a compartment of its own"), ((-34, -8, -50), "a fighter, 26 m")])
