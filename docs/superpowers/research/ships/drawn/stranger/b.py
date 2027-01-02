"""Stranger B: a wall, a floor and a short roof, three unequal hulls that hold an empty middle; in it the beam is made. All of it is cut at one slant."""
import sys; sys.path[:0] = ["out/draw/stranger2"]
from parts import *

AX, AY = 14.0, 4.0                                                               # where the thread hangs
LEAN = 0.42                                                                      # the one slant: a place lies so much farther ahead for each metre it is higher
BOW = -232.0                                                                     # where the fire gathers


def cut(x, y, z):
    return V((x, y, z - LEAN * y))


def prism_(pts, z0, z1, k0=1.0, k1=1.0, about=(0, 0), l0=None, l1=None):
    """A straight hull: one section from z0 to z1, smaller by k0, k1 at its ends; its ends cut at the slant."""
    cx, cy = about
    row = lambda z, k, l: [V((cx + (x - cx) * k, cy + (y - cy) * k, z - (LEAN if l is None else l) * (cy + (y - cy) * k))) for x, y in pts]
    return Long([row(z0, k0, l0), row(lerp(z0, z1, 0.5), (k0 + k1) / 2, 0), row(z1, k1, l1)])


def wall(m):
    """At the left. Behind, a plain black slab with chambers that look at the thread; before it, outside, five great slabs of armour that do not touch each other."""
    r = random.Random(21)
    back = [cut(-66, -92, -262), cut(-52, 118, -262), cut(-52, 150, 322), cut(-66, -118, 322)]
    o = V((-1, 0.07, 0)).normalized()
    m.slab(back, 13, "bone", 1.0, o)
    s = flat_sheet(back[0] + V((15, 0, 0)), back[1] + V((13, 0, 0)), back[2] + V((13, 0, 0)), back[3] + V((15, 0, 0)), (1, 0, 0))
    far = lambda j: max(0.0, 1 - j / 34)
    s.cells(m, 15, 44, 11.0, 1.7, 0.17, 0.0, 0.02, 0.98, 0.01, 0.99, "inner", "void", skew=0.5, lit=lambda i, j: red(0.22 + 0.3 * far(j)) if (i * 7 + j * 3) % 29 == 0 else None)
    for u in (0.0, 0.345, 0.68, 0.985):                                          # rails that run to the bow
        s.plate(m, u, u + 0.018, 0, 0, 1, 1, 17, 17, "shell", 0.8)
    P = lambda x, y0, y1, z0, z1, y2=None, y3=None, t=16: Panel(cut(x, y0, z0), cut(x + 0.06 * (y1 - y0), y1, z0), cut(x + 0.06 * (y1 - y0), y1 if y3 is None else y3, z1), cut(x, y0 if y2 is None else y2, z1), (-1, 0.06, 0), t)
    P(-80, 62, 142, -318, 142, 62, 152, 18).draw(m, r, [(3, 1, 5, 2), (1, 4, 2, 3)], bays=[(0.18, 0.55, 0.60, 0.74, "cells")], grooves=[(0.74, 0.01, 0.99, 0.50, 0.0)], slabs=4)
    P(-82, -104, 50, -246, 52, -128, 50, 20).draw(m, r, [(4, 1, 3, 2, 6), (2, 1, 5, 1, 3)], bays=[(0.56, 0.80, 0.22, 0.52, "along"), (0.10, 0.34, 0.62, 0.78, "comb")], grooves=[(0.46, 0.01, 0.99, 0.42, 0.0)], slabs=3)
    P(-80, -152, 48, 66, 344, -118, 48, 15).draw(m, r, [(5, 1, 2, 4), (1, 3, 1, 6, 2)], bays=[(0.60, 0.84, 0.16, 0.36, "comb")], grooves=[(0.50, 0.01, 0.99, 0.0, 0.0)], slabs=3)
    P(-80, 64, 166, 156, 330, 64, 150, 17).draw(m, r, [(2, 5, 1, 3)], slabs=2)
    P(-108, -6, 96, -36, 206, -6, 96, 13).draw(m, r, [(3, 1, 4, 1, 2)], bays=[(0.22, 0.78, 0.40, 0.56, "along")], slabs=3)            # one lies over the joints of all others
    for z in (-10, 60, 130, 180):
        for y in (14, 74):
            m.bar(cut(-90, y, z), cut(-110, y, z), (0, 1, 0), 14, 10, "bone", 1.5)
    for z in np.arange(-250, 330, 15.0):                                         # what shows in the joint between the upper and the lower ones
        m.bar(cut(-70, 46, z), cut(-70, 68, z), (1, 0, 0), 2.2, 9, "bone", 0.3)
    for y in (51, 56, 61):
        m.bar(cut(-76, y, -250), cut(-76, y, 320), (0, 1, 0), 2.0, 2.0, "trim", 0.4)


FLOOR = prism_([(-44, -66), (52, -58), (84, -84), (70, -128), (10, -150), (-36, -118)], -312, 336, 0.62, 1.0, (4, -84), 0.9, -0.3)
ROOF = prism_([(-14, 62), (54, 56), (98, 80), (104, 128), (64, 166), (0, 160), (-30, 104)], -84, 322, 0.96, 0.78, (30, 100), LEAN, -0.3)


def hull(m, h, seed, top, lanes):
    """Armour on all sides but the one that looks at the thread."""
    r = random.Random(seed)
    h.body(m, "bone")
    for k in range(h.k):
        if k == top:
            continue
        s = h.sheet(k)
        cuts = [(0, 0.34, 0.47, 1.0), (0, 0.18, 0.62, 1.0), (0, 0.46, 0.80, 1.0), (0, 0.25, 0.55, 1.0)][k % 4]
        for i, (a, b) in enumerate(zip(cuts, cuts[1:])):
            up = (2.0, 6.5, 3.5)[(i + k) % 3]
            s.plate(m, 0.02, 0.98, a + 0.003, a + 0.003, b - 0.003, b - 0.003, up, up + 1, "bone", 0.5)
            s.rows(m, lanes[(k + i) % len(lanes)], r, up + 1.6, 1.8, 0.8, (60, 200), 0.34, step=0.8, share=0.25, miss=0.02, c=0.45, u0=0.02 + 1.2 / s.w, u1=0.98 - 1.2 / s.w, v0=a + 0.006, v1=b - 0.006)


def floor(m):
    hull(m, FLOOR, 33, 0, [(2, 1, 3), (1, 4, 2), (3, 1, 1, 2)])
    s = FLOOR.sheet(0)                                                           # it looks up at the thread: a long bed of blades, and two rails
    for u in (0.02, 0.24, 0.74, 0.96):
        s.plate(m, u, u + 0.03, 0, 0, 1, 1, 9, 9, "shell", 0.8)
    s.comb(m, 0.06, 0.23, 0.01, 0.99, 6.0, 1.6, 5.0, "inner"), s.comb(m, 0.78, 0.95, 0.01, 0.99, 6.0, 1.6, 5.0, "inner")
    for i in range(31):
        if i == 19:                                                              # one is missing
            continue
        v = 0.05 + 0.030 * i
        a, c = s.at(0.30, v), s.at(0.71, v)
        top = lerp(AY - 14, AY - 34, min(1, abs(i - 5) / 25))
        m.slab([a, c, V((AX + 11, top, c.z - 9)), V((AX - 11, top, a.z - 9))], 2.6, "inner", 0.5, (0, 0, -1))
    r = random.Random(8)
    Panel(V((40, -166, -190)), V((52, -118, -214)), V((52, -118, 190)), V((40, -166, 150)), (1, -0.2, 0), 11).draw(m, r, [(1, 3, 2), (2, 1, 2)], bays=[(0.3, 0.72, 0.40, 0.62, "along")], slabs=3)


def roof(m):
    hull(m, ROOF, 45, 0, [(2, 5, 1, 3), (1, 3, 2), (4, 1, 2, 1)])
    s = ROOF.sheet(0)
    s.cells(m, 5, 24, 7.0, 1.6, 0.2, 0.0, 0.05, 0.95, 0.03, 0.97, "inner", "void", skew=0.5, lit=lambda i, j: red(0.36) if (i * 5 + j) % 11 == 0 else None)
    q = ROOF.sheet(4)                                                            # long plates that stand off its back, side by side, one of them is not there
    for i, (a, b) in enumerate(((0.03, 0.24), (0.25, 0.49), (0.50, 0.55), (0.56, 0.97))):
        if i == 2:
            continue
        for u0, u1 in ((0.04, 0.46), (0.52, 0.96)):
            q.plate(m, u0, u1, a, a + 0.03, b - 0.008, b + 0.022, 15, 2.6, "shell", 0.5)
            for v in np.arange(a + 0.03, b, 0.035):
                m.bar(q.at(u0 + 0.05, v, 8), q.at(u1 - 0.05, v, 8), (0, 1, 0), 2.0, 8, "bone", 0.3)


def yokes(m):
    """What joins them: webs of armour that lie at the one slant, each as long as the two before it together."""
    for z, l, w, c in ((-40, 24, 9, 0.2), (40, 40, 10, 0.3), (148, 66, 12, 0.35)):
        for a, b, out in (((-58, 126), (8, 130), (0, 1, 0)), ((-66, -96), (-22, -92), (0, -1, 0)), ((90, 84), (70, -76), (1, 0, 0))):
            p, q = (V((*k, 0)) for k in (a, b))
            n = V(out)
            f = lambda k, z_: V((k.x, k.y, z_ - LEAN * k.y * (1.35 if n.x else 1)))
            mid = (p + q) / 2
            e = l * c / 2                                                        # narrower in its middle
            m.slab([f(p, z - e), f(mid, z + e), f(q, z - e), f(q, z + l + e), f(mid, z + l - e), f(p, z + l + e)], w, "shell", 0.8, n)
            m.slab([f(p, z + 2 - e) + n * 2.5, f(mid, z + e + 3) + n * 2.5, f(q, z + 2 - e) + n * 2.5, f(q, z + l * 0.45) + n * 2.5, f(mid, z + l * 0.45) + n * 2.5, f(p, z + l * 0.45) + n * 2.5], 3, "shellb", 0.5, n)
            for k, t in ((p, 1), (q, -1)):
                g = (q - p).normalized() * t
                m.bar(f(k, z - 5 - e) - n * w / 2 + g * 3, f(k, z + l + 5 + e) - n * w / 2 + g * 3, n, 15, w + 9, "bone", 1.5)


def thread(m):
    """A line, and before it, touching nothing, a point."""
    ring = lambda r, z, n=12: [(AX + r * math.cos(2 * k * math.pi / n), AY + r * math.sin(2 * k * math.pi / n), z) for k in range(n)]
    zz = np.linspace(306, BOW + 30, 25)
    for i, (a, b) in enumerate(zip(zz, zz[1:])):
        m.rings([ring(0.3 + 1.0 * i / 24, a), ring(0.3 + 1.0 * (i + 1) / 24, b)], f"t{i}", (i == 0, i == 23))
    ball(m, (AX, AY, BOW), 6.0)


def ends(m):
    """Each end is open: a dark pit with shelves standing in it, and deep in it a little light."""
    for h in (FLOOR, ROOF):
        for end, mid, k in ((h.r[-1], h.mid[-1], 1), (h.r[0], h.mid[0], -1)):
            e1, e2 = end[1] - end[0], end[3] - end[0]
            n = e1.cross(e2).normalized()
            n = n if n.z * k > 0 else -n
            ring = lambda s, dz: [mid + (p - mid) * s + n * dz for p in end]
            m.rings([ring(1.05, -6), ring(1.05, 12), ring(0.87, 12), ring(0.82, 0.5)], "shell", (False, False))
            m.face(ring(0.83, 0.6), "void")
            up = (V((0, 1, 0)) - n * n.y).normalized()
            across = up.cross(n)
            lo, hi = min((p - mid).dot(up) for p in end), max((p - mid).dot(up) for p in end)
            wide = max(abs((p - mid).dot(across)) for p in end)
            for i in range(11):
                y = lerp(lo, hi, (i + 1) / 12) * 0.92
                w = wide * (0.80 if abs(i - 5) < 4 else 0.52)
                if i != 7:
                    m.bar(mid + up * y - across * w + n * 4.5, mid + up * y + across * w + n * 4.5, n, 1.6, 8, "inner", 0.3)
                if i % 3 == 1:
                    m.bar(mid + up * (y + 3) - across * w * 0.8 + n * 1.0, mid + up * (y + 3) + across * w * 0.8 + n * 1.0, n, 0.8, 0.4, red(0.55 if k < 0 else 0.3), 0.1)


def feeder(at, turn, size):
    """One of the two small ones, 50 m: a wall and a floor, and a spark between them."""
    m = Bulk()
    for x, y0, y1, z0, z1, t in ((-70, -110, 150, -300, 300, 24), (-98, -40, 90, -160, 120, 26)):
        m.slab([cut(x, y0, z0), cut(x, y1, z0), cut(x, y1, z1), cut(x, y0, z1)], t, "shell", 6, (-1, 0, 0))
    FLOOR.body(m, "shellb")
    for k in range(1, 6):
        FLOOR.sheet(k).plate(m, 0.05, 0.95, 0.03, 0.03, 0.5, 0.5, 9, 9, "shell", 4), FLOOR.sheet(k).plate(m, 0.05, 0.95, 0.53, 0.53, 0.97, 0.97, 5, 5, "shell", 4)
    for z in (-120, 180):
        m.bar(cut(-70, -96, z), cut(-10, -96, z), (0, 1, 0), 40, 34, "bone", 3)
    for z in range(-200, 260, 90):
        ball(m, (AX, AY, z), 11, "r9", 8)
    o = Bulk()
    o.merge(m, Matrix.Translation(V(at)) @ Matrix.Rotation(math.radians(turn), 4, "Z") @ Matrix.Scale(size, 4))
    return o


def build():
    m = Bulk()
    wall(m), floor(m), roof(m), yokes(m), ends(m), thread(m)
    o = Bulk()
    for at, turn in (((34, 92, -400), 0), ((74, -62, -420), 90)):
        o.merge(feeder(at, turn, 0.078))
    return [m.thing()], [o.thing()]


if __name__ == "__main__":
    album("b", build, {
        "front": dict(idea="A wall, a floor and a short roof hold an empty middle. In it hangs a line of fire, and before the line, touching nothing, a point.", notes=[((14, 4, -232), "the mouth, loading"), ((74, -62, -420), "one of two that feed the shield")], eye=(740, 80, -1230), to=(8, -2, -40), fov=37, shift=(0.045, 0.022), sun=(118, 32), strong=5.5, small=True, storm=dict(seed=9, centre=(0.58, 0.40), strong=2.3), ours=[("corvette", (10, -124, -420), (-0.4, 0.02, -1)), ("fighter", (200, 56, -430), (-0.4, 0.05, 1))]),
        "stern": dict(idea="From behind, at the wall.", eye=(-860, 250, 1090), to=(0, 2, 10), fov=32, sun=(112, 34), strong=6, more=[(-50, 26, 3.0, (1.0, 0.97, 0.93), 0.05)], storm=dict(seed=5, strong=2.0, centre=(0.5, 0.45))),
        "near": dict(idea="A hundred and fifty metres before it, at its open side; the fighter is 26 m long.", eye=(150, 44, -345), to=(-44, -4, -90), fov=56, ours=[("fighter", (34, 34, -196), (-0.55, -0.05, 0.85))], sun=(66, 46), strong=5, storm=dict(seed=8, strong=1.8)),
        "left": dict(idea="From its other side it is a wall, and only the point looks past it.", eye=(-900, 60, -1060), to=(0, 6, -10), fov=32, sun=(-118, 32), strong=6.5, storm=dict(seed=9, strong=2.0)),
        "behind": dict(idea="From behind: three hulls, and what they hold.", eye=(640, 360, 1260), to=(0, -4, 30), fov=32, sun=(-112, 30), strong=4.6, more=[(56, 26, 3.0, (1.0, 0.97, 0.93), 0.05)], storm=dict(seed=5, strong=2.0, centre=(0.5, 0.45))),
    }, "Stranger B", "", "{2} m long, {0} m wide, {1} m high; beside it a corvette of 150 m", fire=[((AX, AY, BOW), 1.5e6, 6)] + [((AX, AY, lerp(-170, 260, i / 7)), 6.5e5 * 0.60 ** i, 3) for i in range(8)])
