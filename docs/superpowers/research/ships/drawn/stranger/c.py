"""Stranger C: two rows of standing plates, one open to the bow and one to the stern, and between them a high slit that burns. Straight lines only; it rises from the bow to a cliff."""
import sys; sys.path[:0] = ["out/draw/stranger2"]
from parts import *

LEAN = 0.24                                                                      # everything leans ahead
GONE = 5                                                                         # one of the plates at the right is missing


def top(z):
    return lerp(84, 196, (z + 350) / 700)


def foot(z):
    return lerp(-58, -128, (z + 350) / 700)


def half(z):
    """How wide the spine is there."""
    return lerp(11, 30, (z + 350) / 700)


def at(x, y, z):
    return V((x, y, z - LEAN * y))


class Tower:
    """One standing plate. side: 1 right, -1 left; root, tip: where it stands at the spine and where its outer edge; reach: how far out."""

    def __init__(self, side, root, tip, reach, up=0.0, down=0.0, thick=13.0, narrow=0.30):
        i = half(root) + 4
        g = lambda u, y, k=1.0: at(side * (i + (reach - i) * u * k), y, lerp(root, tip, u * k))
        t, f = top((root + tip) / 2) + up, foot((root + tip) / 2) + down
        self.side, self.root, self.tip, self.reach, self.t, self.f, self.i = side, root, tip, reach, t, f, i
        p00, p10, p11, p01 = g(0, f), g(1, f + 0.24 * reach), g(1, t - 0.30 * reach, 1 - narrow), g(0, t)
        out = V((side * 0.5, 0, 1 if tip < root else -1))
        self.panel = Panel(p00, p10, p11, p01, out, thick) if side > 0 else Panel(p00, p01, p11, p10, out, thick)


RIGHT, LEFT = [], []
N = 9
for i in range(N):                                                               # like cards that somebody spreads: each stands a little wider open than the one before it
    t = i / (N - 1)
    root, a, l = -216 + 506 * t ** 0.96, math.radians(lerp(20, 88, t ** 1.05)), lerp(104, 196, t ** 0.9)
    RIGHT.append(Tower(1, root, root - l * math.cos(a), half(root) + 4 + l * math.sin(a), up=(6, 26, -14, 12)[i % 4] + 24 * math.sin(math.pi * t), down=(4, -16, 8, -6, -22)[i % 5] - 8 * math.sin(math.pi * t), thick=12.0, narrow=0.24))
for a, b, reach, up, down in ((-330, -222, 48, 4, -4), (-246, -98, 74, -14, -12), (-128, 62, 100, 4, -6), (22, 322, 128, -30, -4)):
    LEFT.append(Tower(-1, a, b, reach, up, down, 17.0, 0.14))


def glow_at(z):
    """How bright the light at the root of a pocket is."""
    return max(0.0, min(1.0, (310 - z) / 620))


def spine(m):
    row = lambda z: [at(h_, y, z) for h_, y in ((half(z), foot(z) + 16), (half(z), top(z) - 20), (half(z) * 0.5, top(z) - 8), (-half(z) * 0.5, top(z) - 8), (-half(z), top(z) - 20), (-half(z), foot(z) + 16))]
    p = Long([row(-262), row(0), row(332)])
    p.body(m, "bone")
    for k in (0, 4):
        p.sheet(k).cells(m, 15, 58, 4.0, 1.3, 0.16, 0.0, 0.03, 0.97, 0.0, 1.0, "inner", "void", skew=0.5)
    for a, b in zip(RIGHT, RIGHT[1:]):                                           # in the depth of each pocket stands a line of light, cut by shelves
        z = b.root - 9
        g = glow_at(z)
        y0, y1, x = a.f + 0.20 * (a.t - a.f), a.f + 0.80 * (a.t - a.f), half(z) + 5.2
        n = 9
        for q in range(n):
            lo, hi = lerp(y0, y1, q / n) + 1.2, lerp(y0, y1, (q + 1) / n) - 1.2
            m.add([at(x, lo, z - 0.7), at(x, lo, z + 0.7), at(x, hi, z + 0.7), at(x, hi, z - 0.7)], [(0, 1, 2, 3)], red(0.50 + 0.50 * g))
        for d in (-3.2, 3.2):
            m.bar(at(x + 1.5, y0 - 6, z + d), at(x + 1.5, y1 + 6, z + d), (0, 0, 1), 5.0, 1.6, "inner", 0.4)
    end = [V(q) for q in row(332)]                                               # its stern: a high pit, shelves in it, one is not there, and a little light far inside
    mid = sum(end, V((0, 0, 0))) / len(end)
    n = V((0, LEAN, 1)).normalized()
    ring = lambda q, dz: [mid + (e - mid) * q + n * dz for e in end]
    m.rings([ring(1.10, -12), ring(1.10, 14), ring(0.90, 14), ring(0.86, 1)], "plain", (False, False))
    m.face(ring(0.87, 1.2), "void")
    up = (V((0, 1, 0)) - n * n.y).normalized()
    lo, hi = foot(332) + 24, top(332) - 34
    many = 29
    for q in range(many):
        y = lerp(lo, hi, q / (many - 1)) - mid.y
        if q != 19:
            m.bar(mid + up * y - V((23, 0, 0)) + n * 6, mid + up * y + V((23, 0, 0)) + n * 6, n, 1.8, 9, "plain" if q % 7 == 3 else "bone", 0.3)
        if q % 4 == 1:
            m.bar(mid + up * (y + 4) - V((20, 0, 0)) + n * 1.8, mid + up * (y + 4) + V((20, 0, 0)) + n * 1.8, n, 0.9, 0.4, red(0.42), 0.1)
    for s in (1, -1):                                                            # the ridge: two rails and a groove
        m.bar(at(s * 8, top(-262) - 6, -262), at(s * 15, top(332) - 6, 332), (0, 1, 0), 6, 9, "shell", 1.2)
    for z in np.arange(-250, 325, 7.5):
        m.block((-half(z) * 0.4, top(z) - 10, z - LEAN * top(z)), (half(z) * 0.4, top(z) - 3.5, z + 2 - LEAN * top(z)), "bone", 0.3)


def mouth(m):
    """A high funnel, open to the bow; the left cheek reaches much farther ahead than the right one. Shelves stand across it, all the same, and deep in it stands the fire."""
    u, d = 74, -52
    for s, z0, w0 in ((1, -300, 24), (-1, -356, 40)):
        face = [at(s * w0, d - 6, z0), at(s * (w0 - 5), u + 10, z0), at(s * 7, u, -248), at(s * 7, d, -248)]
        m.slab(face, 4.0, "inner", 0.5, (-s, 0, -0.6))
        q = flat_sheet(*face, (-s, 0, -0.6))
        q.bends = 0.1
        for k in range(9):                                                       # blades on it, each a little shorter than the one behind it
            v = 0.06 + 0.085 * k
            m.bar(q.at(0.03 + 0.02 * (8 - k), v, 2.5), q.at(0.97 - 0.02 * (8 - k), v, 2.5), q.n(0.5, v), 1.6, 5.0, "inner", 0.3)
        o = V((s * 9, 0, 2))
        r = random.Random(60 + s)
        Panel(face[0] + o, face[1] + o, face[2] + V((s * 34, 6, 16)), face[3] + V((s * 34, -6, 16)), (s, 0, -0.25), 9.0).draw(m, r, [(2, 1, 3, 1, 2), (1, 3, 1, 2)], slabs=2, long_=(30, 80), rails=(("out", 0.0, 1.0),))
    for y, out in ((u + 9, 1), (d - 6, -1)):                                     # above and below it is shut
        m.slab([at(-36, y, -350), at(20, y, -298), at(12, y - 6 * out, -248), at(-12, y - 6 * out, -248)], 5.0, "plainb", 0.8, (0, out, 0))
    n = 27
    for i in range(n):
        if i == 17:                                                              # where one is missing it looks out
            continue
        y = lerp(d + 3, u - 3, i / (n - 1))
        m.slab([at(-20, y, -292), at(16, y, -280), at(8, y, -256), at(-8, y, -256)], 1.0, "inner", 0.2, (0, 1, 0))
    for w, a, b, back, on in ((6.0, d + 1, u - 1, -249.5, "r9"), (3.0, d + 12, u - 12, -251, "hot"), (1.6, d + 28, u - 28, -252.5, "core_hot")):
        m.add([at(-w, a, back), at(w, a, back), at(w, b, back), at(-w, b, back)], [(0, 1, 2, 3)], on)


def straight(rows, m, r, skip, lanes, up0=2.0):
    """A straight hull in armour."""
    h = Long(rows)
    h.body(m, "bone")
    for k in range(h.k):
        if k in skip:
            continue
        s = h.sheet(k)
        cuts = [(0, 0.30, 0.46, 1.0), (0, 0.20, 0.64, 1.0), (0, 0.52, 0.78, 1.0)][k % 3]
        for i, (a, b) in enumerate(zip(cuts, cuts[1:])):
            up = up0 + (0.0, 4.0, 1.6)[(i + k) % 3]
            s.plate(m, 0.02, 0.98, a + 0.003, a + 0.003, b - 0.003, b - 0.003, up, up + 1, "bone", 0.5)
            s.rows(m, lanes[(k + i) % len(lanes)], r, up + 1.6, 1.8, 0.8, (60, 200), 0.34, step=0.8, share=0.25, miss=0.02, c=0.45, u0=0.02 + 1.2 / s.w, u1=0.98 - 1.2 / s.w, v0=a + 0.006, v1=b - 0.006)
    return h


def keel(m):
    """Below the spine two long blades side by side, with a narrow street between them: the weight of it, far behind."""
    r = random.Random(5)
    for k, (x, y0, z0, z1) in enumerate(((17, -214, 4, 318), (-19, -188, -74, 292))):
        o = 1 if x > 0 else -1
        up = lambda z: foot(z) + 26
        q = Panel(at(x, y0, z0), at(x + 4 * o, up(z0), z0), at(x + 4 * o, up(z1), z1), at(x, y0 + 18, z1), (o, -0.05, 0), 13.0)
        q.draw(m, r, [(3, 1, 4, 2), (1, 5, 1, 2), (2, 1, 3, 1, 1)], bays=([(0.30, 0.62, 0.16, 0.40, "along"), (0.24, 0.50, 0.66, 0.80, "cells")], [(0.34, 0.66, 0.44, 0.70, "comb")])[k], slabs=3, ribs=9.0, rails=(("end", 0.02, 0.98),))
    for z in np.arange(20, 290, 17.0):
        for y in (-176, -140):
            m.bar(at(-15, y, z), at(13, y, z), (0, 1, 0), 4, 8, "bone", 0.6)


def ties(m):
    """What holds each plate to the next, deep in the pocket; and at the left, where the plates overlap."""
    R_ = [t for i, t in enumerate(RIGHT) if i != GONE]
    for a, b in zip(R_, R_[1:]):
        for v in (0.16, 0.50, 0.84):
            p, q = a.panel.s.at(0.34, v, 4), b.panel.s.at(0.34, v, -6)
            m.bar(p, q, (0, 1, 0), 6, 11, "shellb", 1.0), m.bar(p, p.lerp(q, 0.12), (0, 1, 0), 11, 17, "bone", 1.5), m.bar(q.lerp(p, 0.12), q, (0, 1, 0), 11, 17, "bone", 1.5)
    for a, b in zip(LEFT, LEFT[1:]):
        for u in (0.2, 0.5, 0.8):
            m.bar(a.panel.s.at(u, 0.94, -2), b.panel.s.at(u, 0.16, 2), (0, 1, 0), 9, 14, "bone", 1.5)


def feeder(where, turn, size):
    """One of the two small ones, 50 m: four standing plates and a slit."""
    m = Bulk()
    for b in (RIGHT[1], RIGHT[5], RIGHT[8], LEFT[1], LEFT[3]):
        s = b.panel.s
        s.plate(m, 0, 1, 0, 0, 1, 1, 22, 22, "shell", 5), s.plate(m, 0.10, 0.90, 0.08, 0.08, 0.92, 0.92, 32, 11, "shellb", 4)
    m.bar((0, 10, -280), (0, 20, 300), (0, 1, 0), 40, 130, "bone", 6, to=(52, 210))
    for z in range(-240, 290, 75):
        m.block((-29, -20, z), (29, 50, z + 9), "r9", 0)
    o = Bulk()
    o.merge(m, Matrix.Translation(V(where)) @ Matrix.Rotation(math.radians(turn), 4, "Z") @ Matrix.Scale(size, 4))
    return o


def build():
    m = Bulk()
    spine(m), mouth(m), keel(m), ties(m)
    lanes = [[(3, 1, 4, 2, 1, 5, 2), (1, 5, 2, 1, 3, 1, 2)], [(2, 4, 1, 1, 3, 2), (5, 1, 2, 1, 1, 4)], [(1, 3, 1, 4, 2, 1, 2), (4, 2, 1, 3, 1)], [(2, 1, 5, 1, 2), (1, 2, 1, 2, 4, 1, 1)]]
    for i, t in enumerate(RIGHT):
        if i != GONE:
            r = random.Random(50 + i)
            bays = [[(0.30, 0.74, 0.60, 0.72, "cells"), (0.16, 0.52, 0.22, 0.34, "comb")], [(0.44, 0.84, 0.36, 0.58, "along")], [(0.20, 0.62, 0.20, 0.32, "comb"), (0.50, 0.84, 0.62, 0.78, "along")], [(0.55, 0.86, 0.46, 0.72, "along"), (0.18, 0.48, 0.20, 0.30, "cells")],
                    [(0.14, 0.46, 0.50, 0.70, "along"), (0.56, 0.86, 0.20, 0.33, "comb")], [(0.3, 0.7, 0.4, 0.6, "comb")], [(0.12, 0.40, 0.58, 0.76, "along"), (0.48, 0.88, 0.24, 0.36, "cells")], [(0.46, 0.82, 0.60, 0.80, "along"), (0.14, 0.50, 0.30, 0.44, "comb")],
                    [(0.14, 0.40, 0.34, 0.66, "along"), (0.50, 0.86, 0.68, 0.78, "comb"), (0.50, 0.80, 0.22, 0.34, "cells")]][i]
            t.panel.draw(m, r, lanes[i % 4], bays=bays, grooves=[(0.90, 0.06, 0.94, 0.0, 0.0)] if i % 3 == 1 else (), slabs=4, long_=(34, 120), lining="inner", belts=(0.20, 0.5, 0.80), rails=(("out", 0.02, 0.98), ("end", 0.02, 0.98)))
    some = [[(0.25, 0.62, 0.34, 0.62, "comb")], [(0.60, 0.84, 0.30, 0.62, "along")], [(0.18, 0.44, 0.34, 0.52, "cells"), (0.66, 0.84, 0.60, 0.84, "comb")], [(0.56, 0.80, 0.22, 0.40, "comb"), (0.16, 0.36, 0.56, 0.84, "along")]]
    for i, t in enumerate(LEFT):
        g = glow_at(t.root)
        t.panel.draw(m, random.Random(80 + i), [(3, 1, 5, 2, 4), (2, 6, 1, 3, 1)], bays=some[i], grooves=[(0.50, 0.01, 0.99, 0.5 * g, 0.0)], slabs=(2, 3, 3, 4)[i])
    o = Bulk()
    for where, turn in (((-62, 96, -418), 0), ((74, -64, -410), 180)):
        o.merge(feeder(where, turn, 0.074))
    return [m.thing()], [o.thing()]


if __name__ == "__main__":
    F = [((-3, y, -274), 3.2e5, 5) for y in (-36, -6, 24, 54)] + [((-4, y, -312), 1.2e5, 5) for y in (-20, 40)]
    for a, b in zip(RIGHT, RIGHT[1:]):
        g = glow_at(a.root)
        for k in (0.26, 0.42, 0.58, 0.74):
            F.append((at(half(b.root) + 13, lerp(b.f, b.t, k), b.root - 16), 0.2e5 + 1.2e5 * g ** 1.6, 5))
    album("c", build, {
        "front": dict(idea="Black plates, spread like cards, each wider open than the one before it. One is missing, and in its place one sees what burns.", notes=[((-22, 10, -290), "the mouth, loading"), ((74, -64, -410), "one of two that feed the shield")], eye=(705, 530, -1095), to=(20, -10, 0), fov=44.5, shift=(0.035, -0.026), sun=(-50, 34), strong=8.5, more=[(62, -6, 1.5, (1.0, 0.97, 0.93), 0.15)], small=True, storm=dict(seed=9, centre=(0.50, 0.42), strong=2.3), ours=[("corvette", (-116, 216, -340), (-0.4, 0.02, -1)), ("fighter", (136, 216, -360), (-0.4, 0.1, 1))]),
        "stern": dict(idea="From behind it is a cliff, and shut.", eye=(800, 250, 1120), to=(10, -20, 10), fov=35, shift=(0.045, -0.008), sun=(-50, 30), strong=7, more=[(22, 40, 4.6, (1.0, 0.97, 0.93), 0.05)], storm=dict(seed=5, strong=2.2, centre=(0.5, 0.45))),
        "near": dict(idea="A hundred and fifty metres before the place where one is missing; the fighter is 26 m long.", eye=(236, 30, -190), to=(40, 22, 30), fov=56, sun=(-46, 36), strong=5, storm=dict(seed=8, strong=1.8), ours=[("fighter", (150, 44, -84), (-0.7, 0.0, 0.7))]),
        "left": dict(idea="At its other side: four great scales, shut towards the bow.", eye=(-860, 40, -1060), to=(0, -10, 0), fov=33, sun=(-96, 34), strong=7, storm=dict(seed=9, strong=2.2)),
    }, "Stranger C", "", "{2} m long, {0} m wide, {1} m high; beside it a corvette of 150 m", fire=F)
