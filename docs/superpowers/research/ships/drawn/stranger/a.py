"""Stranger A: unequal shells of armour, wound around a hollow that is open at the bow."""
import sys; sys.path[:0] = ["out/draw/stranger2"]
from parts import *

rng = random.Random(7)
TURN = 64                                                                        # degrees that everything goes around from the bow to the stern
pol = lambda a, r: (r * math.cos(math.radians(a)), r * math.sin(math.radians(a)))


def R(z):
    """How wide the hollow is there."""
    return 60 + 40 * math.exp(-((z + 350) / 250) ** 2) - 20 * max(0.0, (z - 40) / 310) ** 1.3


BEND = [-62.0, 72.0]                                                              # so far its stern lies to the left of its bow, and above it: the hollow bends away, and from ahead one sees no end


def axis(z):
    t = max(0.0, (z + 350) / 700)
    return V((BEND[0] * t * t, BEND[1] * t * t, z))


def outwards(a, z=0.0):
    b = a + TURN * (z + 350) / 700
    return V((1.06 * math.cos(math.radians(b)), 0.94 * math.sin(math.radians(b)), 0))


def place(a, r, z):
    """The one rule of the whole ship: an angle means another one further back."""
    return axis(z) + outwards(a, z) * r


class Shell:
    """a0 to a1 around the hollow, z0 to z1 along it; its bow is cut so that its far end lies `cut` farther back."""

    def __init__(self, a0, a1, lift, thick, z0, z1, facets=3, cut0=0.0, cut1=0.0):
        self.a0, self.a1, self.lift, self.t, self.z0, self.z1, self.k, self.c0, self.c1 = a0, a1, lift, thick, z0, z1, facets, cut0, cut1
        self.corners = [lerp(a0, a1, q / facets) for q in range(facets + 1)]

    def z(self, s, v):
        return lerp(self.z0 + self.c0 * s, self.z1 + self.c1 * s, v)

    def sheet(self, j, off=0.0):
        """Facet j, straight between two of its corners."""
        b0, b1 = self.corners[j], self.corners[j + 1]
        def at(u, v):
            z0, z1 = self.z(j / self.k, v), self.z((j + 1) / self.k, v)
            return place(b0, R(z0) + self.lift + off, z0).lerp(place(b1, R(z1) + self.lift + off, z1), u)
        z = (self.z0 + self.z1) / 2
        r = R(z) + self.lift + off
        return Sheet(at, lambda u, v: at(u, v) - axis(at(u, v).z), 2 * r * math.sin(math.radians((b1 - b0) / 2)), self.z1 - self.z0)

    def layer(self, m, off, thick, stuff, du=0.0, dv=0.0, parts=26, c=1.0):
        """One continuous skin: `off` above the inner face; its borders lie du, dv metres farther in."""
        rings = []
        w = math.radians(self.a1 - self.a0) * (R((self.z0 + self.z1) / 2) + self.lift)
        e = du / w
        k = [lerp(e, 1 - e, q / self.k) if q in (0, self.k) else q / self.k for q in range(self.k + 1)]
        l = self.z1 - self.z0
        for i in range(parts + 1):
            for drop_ in ((c,) if i in (0, parts) else (0.0,)) if c <= 0 else ((c, 0.0) if i == 0 else (0.0, c) if i == parts else (0.0,)):
                v = lerp(dv / l, 1 - dv / l, i / parts) + ((c - drop_) / l if i == 0 else (drop_ - c) / l if i == parts else 0)
                top, low = [], []
                for s in k:
                    z = self.z(s, v)
                    a = lerp(self.a0, self.a1, s)
                    top.append(place(a, R(z) + self.lift + off + thick - drop_, z)), low.append(place(a, R(z) + self.lift + off, z))
                rings.append(low + top[::-1])
        m.rings(rings, stuff)


SHELLS = [Shell(50, 152, 8, 20, -350, 200, 3, 74, -60), Shell(162, 228, 14, 17, -196, 318, 2, -52, 20), Shell(240, 338, 5, 22, -262, 258, 3, 70, 40), Shell(-6, 32, 11, 15, -92, 236, 1, 30, -30),
          Shell(78, 138, 48, 15, -104, 350, 2, 60, -30), Shell(254, 312, 46, 14, -10, 330, 2, -44, 16)]


def armour(m, s, seed, bands, bays=(), grooves=(), ridges=()):
    """Lining, a gap with webs in it, a middle skin, armour in lanes. bays: (facet, u0, u1, v0, v1, what stands in it); grooves: (facet, u, v0, v1), at their ground a thread of light; ridges: (corner, v0, v1, width)."""
    r = random.Random(seed)
    s.layer(m, 0, 2.2, "inner", 2.5, 3.0)
    for j in range(s.k):                                                         # its inside: beams across, all the same, one every 15 m
        q = s.sheet(j)
        q = Sheet(q.p, lambda u, v, o=q.o: -o(u, v), q.w, q.l)
        q.comb(m, 0.03, 0.97, 0.01, 0.99, 15.0, 2.4, 6.5, "bone", c=0.4)
    s.layer(m, s.t * 0.34, s.t * 0.16, "bone", 5.0, 7.0)
    s.layer(m, s.t * 0.58, s.t * 0.16, "shellb", 1.2, 1.5)
    l = s.z1 - s.z0
    for j in range(s.k):
        q = s.sheet(j, s.t * 0.78)
        mine, cutsin = [b for b in bays if b[0] == j], [g for g in grooves if g[0] == j]
        e = 4.0 / q.w
        keep = lambda u, v: not any(b[1] - e < u < b[2] + e and b[3] - 8 / l < v < b[4] + 8 / l for b in mine)
        stops = sorted([0.0, 1.0] + [x for g in cutsin for x in (g[1] - 1.7 / q.w, g[1] + 1.7 / q.w)])
        for n, (a, b) in enumerate(zip(stops[::2], stops[1::2])):
            lanes = bands[(j + n) % len(bands)]
            long_ = [(70, 190), (30, 90)][(j + n) % 2]
            # large slabs first, then lanes on them
            k = max(2, int(l / 150))
            cuts = [0.0] + [(c + r.uniform(-0.2, 0.2)) / k for c in range(1, k)] + [1.0]
            for c, (v0, v1) in enumerate(zip(cuts, cuts[1:])):
                up = (0.0, 2.6, 1.2, 3.8)[(c + j + n + seed) % 4]
                q.rows(m, lanes, r, 2.4 + up, 2.6 + up, 0.8, (26, 110), 0.45, step=0.9, share=0.25, miss=0.03, c=0.45, u0=a + 0.012, u1=b - 0.012, v0=v0 + 1.4 / l, v1=v1 - 1.4 / l, keep=keep)
        for _, u, v0, v1 in cutsin:
            for d in (-1, 1):
                q.plate(m, u + d * 1.5 / q.w - 0.35 / q.w, u + d * 1.5 / q.w + 0.35 / q.w, v0, v0, v1, v1, 3.2, 3.2, "trim", 0.2)
            q.strip(m, u - 0.55 / q.w, u + 0.55 / q.w, v0, v1, 0.5, lambda v: red(0.20 + 0.60 * max(0, 1 - (s.z(0.5, v) + 330) / 420)))
            q.comb(m, u - 1.2 / q.w, u + 1.2 / q.w, v0, v1, 9.0, 1.2, 1.6, "bone", off=0.6)
        for _, u0, u1, v0, v1, what in mine:
            for a0, a1, b0, b1 in ((u0 - 1.8 / q.w, u0, v0 - 1.8 / l, v1 + 1.8 / l), (u1, u1 + 1.8 / q.w, v0 - 1.8 / l, v1 + 1.8 / l), (u0, u1, v0 - 1.8 / l, v0), (u0, u1, v1, v1 + 1.8 / l)):
                q.plate(m, a0, a1, b0, b0, b1, b1, 4.6, 4.6, "trim" if what != "deep" else "shell", 0.5)
            if what == "comb":
                q.comb(m, u0, u1, v0, v1, 3.6, 1.0, 3.6, "bone")
            elif what == "long":
                q.comb(m, u0, u1, v0, v1, 3.2, 1.0, 3.8, "bone", across=False)
            elif what == "cells":
                q.cells(m, max(2, int((u1 - u0) * q.w / 7)), max(2, int((v1 - v0) * l / 13)), 4.4, 1.1, 0.2, 0.0, u0, u1, v0, v1, "bone", "void", skew=0.5, lit=lambda a_, b_: red(0.34) if (a_ * 3 + b_) % 9 == 0 else None)
    n = int(l / 9)                                                               # webs in the gap along its borders: all the same, one every 9 m
    for side in (0, 1):
        q = s.sheet(0 if side == 0 else s.k - 1)
        for i in range(1, n):
            v = i / n
            u0, u1 = (0.09, 0.20) if side == 0 else (0.80, 0.91)
            m.bar(q.at(u0, v, 2.0 + s.t * 0.28), q.at(u1, v, 2.0 + s.t * 0.28), q.n(0.5, v), 1.1, s.t * 0.56, "bone", 0.2)
    for j in range(s.k):                                                         # and along its bow
        q = s.sheet(j)
        for i in range(int(q.w / 7)):
            u = (i + 0.5) / int(q.w / 7)
            m.bar(q.at(u, 11 / l, s.t * 0.31), q.at(u, 26 / l, s.t * 0.31), q.n(u, 0.02), 1.1, s.t * 0.56, "bone", 0.2)
    for c, v0, v1, w in ridges:                                                  # long beams along a crease
        q = s.sheet(min(c, s.k - 1), s.t * 0.78)
        u = 0.0 if c < s.k else 1.0
        k = max(3, int((v1 - v0) * 30))
        for i in range(k):
            a, b = lerp(v0, v1, i / k), lerp(v0, v1, (i + 1) / k)
            m.bar(q.at(u, a, 4.0), q.at(u, b, 4.0), q.n(u, a), w, 6.0, "shell", 1.0)
        for i in range(int((v1 - v0) * l / 24)):
            a = v0 + (i + 0.5) * 24 / l
            m.bar(q.at(u, a, 4.0), q.at(u, a + 5 / l, 4.0), q.n(u, a), w + 4.5, 8.4, "bone", 0.8)


N = 7                                                                            # walls of the hollow: a number that has no left and right
ODD = 11                                                                         # one rib stands still


def nave(m):
    """Ribs every 22 m, closer deep inside, each turned with the rest. Each has its light on its back: from ahead one sees black ribs before walls that glow, and no lamp."""
    z, zs = -236.0, []
    while z < 300:
        zs.append(z)
        z += 23 - 10 * max(0, (z + 100) / 400)
    for i, z in enumerate(zs):
        t = max(0.0, min(1.0, 1 - (z + 236) / 440))                                # 1 at the mouth, 0 deep inside
        r = R(z) - 3
        a = 0 if i != ODD else 360 / N / 2
        deep = lerp(9, 6, i / len(zs))
        for k in range(N):
            b0, b1 = 360 / N * k + a, 360 / N * (k + 1) + a
            p, q = place(b0, r, z), place(b1, r, z)
            inward = -(p + q - 2 * axis(z)).normalized()
            m.bar(p, q, inward, 4.6, deep, "bone", 0.7)                          # the rib
            m.bar(p.lerp(q, 0.03) + inward * (deep * 0.5 + 4.0) - V((0, 0, 1.2)), p.lerp(q, 0.97) + inward * (deep * 0.5 + 4.0) - V((0, 0, 1.2)), inward, 1.3, 9.0, "trim", 0.3)     # a blade on its inside
            m.bar(p.lerp(q, 0.10) + inward * (deep * 0.5 + 1.0) + V((0, 0, 2.0)), p.lerp(q, 0.90) + inward * (deep * 0.5 + 1.0) + V((0, 0, 2.0)), inward, 0.6, 1.3, "hot" if t > 0.86 else red(0.60 + 0.42 * t ** 1.2), 0.1)   # its light, behind the blade
            out = (p - axis(z)).normalized()
            m.bar(p - out * 2, p + out * 15, (0, 0, 1), 5, 8, "bone", 0.8, to=(3, 5))             # its foot, out to the shells
        if i + 1 < len(zs):
            z1 = zs[i + 1]
            for k in range(N):
                b0, b1 = 360 / N * k, 360 / N * (k + 1)
                mid = (b0 + b1) / 2
                f = flat_sheet(place(b0, R(z) + 2, z + 2.5), place(b1, R(z) + 2, z + 2.5), place(b1, R(z1) + 2, z1 - 2.5), place(b0, R(z1) + 2, z1 - 2.5), -outwards(mid, z))
                if inside_any(mid, (z + z1) / 2):
                    f.cells(m, 6, 2, 5.0, 1.3, 0.18, 0, stuff="inner", floor="void", lit=lambda a_, b_, i=i, k=k: red(0.10 + 0.25 * t) if (a_ * 3 + b_ * 2 + i * 2 + k * 5) % 11 == 0 else None)
                elif (i + k) % 3:                                                # where no shell lies over it, the wall is thin and has slits
                    f.comb(m, 0.06, 0.94, 0.04, 0.96, 3.4, 1.0, 3.0, "bone")


def inside_any(a, z):
    return any(inside(s, a, z) for s in SHELLS)


def inside(s, a, z):
    """Is there a shell over this angle?"""
    for turn in (-360, 0, 360):
        u = (a + turn - s.a0) / (s.a1 - s.a0)
        if -0.05 < u < 1.05 and s.z0 + s.c0 * u < z < s.z1 + s.c1 * u:
            return True
    return False


def mouth(m):
    """Nothing hangs in it: what burns, burns on the walls, and its end is black."""
    for z, r, w, stuff in ((-246, 2, 8.0, "shell"), (-240, -7, 7.0, "shellb"), (-243, -12, 2.0, "trim")):      # the first rib is a frame of three
        p = [place(360 / N * k, R(z) + r, z) for k in range(N)]
        for k in range(N):
            a, b = p[k], p[(k + 1) % N]
            m.bar(a.lerp(b, -0.03), a.lerp(b, 1.03), -(a + b - 2 * axis(z)).normalized(), 7.0 if w > 3 else 14.0, w, stuff, 0.9)


def feeder(at, turn):
    """One of the two small ones, 50 m: the same rule, three shells."""
    global TURN
    keep, TURN = TURN, 110
    bend, BEND[:] = BEND[:], [0, 0]
    m = Bulk()
    for a0, a1, lift, t, z0, z1 in ((20, 130, 0, 26, -350, 240), (150, 250, 8, 26, -230, 350), (270, 360, 4, 26, -300, 280)):
        s = Shell(a0, a1, lift, t, z0, z1, 2, 60, -60)
        s.layer(m, 0, t * 0.4, "bone", 6, 8, parts=12), s.layer(m, t * 0.55, t * 0.45, "shell", 0, 0, parts=12, c=4)
    for z in range(-240, 300, 60):
        p = [place(360 / N * k, R(z) - 6, z) for k in range(N)]
        for k in range(N):
            m.bar(p[k], p[(k + 1) % N], (0, 0, 1), 10, 14, "bone", 1.0)
    ring = lambda r, z: [(r * math.cos(k * math.pi / 5), r * math.sin(k * math.pi / 5), z) for k in range(10)]
    m.rings([ring(2, -200), ring(16, -120), ring(16, 120), ring(2, 220)], "r8")
    TURN = keep
    BEND[:] = bend
    o = Bulk()
    o.merge(m, Matrix.Translation(V(at)) @ Matrix.Rotation(math.radians(turn), 4, "Z") @ Matrix.Scale(0.072, 4))
    return o


def heart(m):
    """What closes the hollow behind: a long body in facets that runs out to a blunt end; plates stand on it in rows, each row turned with the rest."""
    N = 9
    ring = lambda r, z: [place(360 / N * k, r, z) for k in range(N)]
    cuts = ((150, 18), (186, 38), (262, 40), (322, 33), (364, 17), (372, 9))
    m.rings([ring(r, z) for z, r in cuts], "plainb", (True, True))
    m.face([p + V((0, 0, -0.5)) for p in ring(19, 150)], "void")               # no light shows its end
    for (z0, r0), (z1, r1) in zip(cuts[1:], cuts[2:-1]):
        for k in range(N):
            b0, b1 = 360 / N * k, 360 / N * (k + 1)
            f = flat_sheet(place(b0, r0 + 0.5, z0 + 3), place(b1, r0 + 0.5, z0 + 3), place(b1, r1 + 0.5, z1 - 3), place(b0, r1 + 0.5, z1 - 3), outwards((b0 + b1) / 2, (z0 + z1) / 2))
            if k != 4:                                                           # one facet is bare
                f.comb(m, 0.06, 0.94, 0.02, 0.98, 5.4, 1.6, 6.5, "bone", lean=0.5)
        p = ring(r1 + 7, z1)
        for k in range(N):                                                       # and a hoop between two rows
            a, b = p[k], p[(k + 1) % N]
            m.bar(a, b, -(a + b - 2 * axis(z1)).normalized(), 3.2, 8.0, "shell", 0.6)


FEEDERS = [((22, 50, -392), 20), ((-10, -96, -392), 200)]


def build():
    m = Bulk()
    bands = [[(3, 1, 5, 2), (2, 6, 1, 3), (5, 1, 3)], [(4, 1, 3), (1, 5, 2)], [(1, 4, 2, 5), (6, 1, 2), (2, 3, 1, 5)], [(3, 1, 4)], [(5, 2, 1, 4), (1, 3, 6)], [(4, 1, 2), (2, 1, 5)]]
    more = [dict(bays=[(1, 0.30, 0.72, 0.30, 0.47, "comb"), (2, 0.20, 0.60, 0.60, 0.72, "cells")], grooves=[(0, 0.55, 0.02, 0.97), (2, 0.78, 0.02, 0.9)], ridges=[(1, 0.10, 0.52, 7)]),
            dict(bays=[(0, 0.25, 0.75, 0.16, 0.30, "cells")], grooves=[(1, 0.40, 0.02, 0.95)], ridges=[(1, 0.35, 0.96, 6)]),
            dict(bays=[(1, 0.18, 0.55, 0.14, 0.34, "long"), (1, 0.30, 0.80, 0.55, 0.66, "comb"), (2, 0.22, 0.70, 0.24, 0.33, "cells")], grooves=[(1, 0.86, 0.02, 0.97)], ridges=[(2, 0.20, 0.80, 7)]),
            dict(bays=[(0, 0.2, 0.8, 0.52, 0.72, "long")], grooves=[]),
            dict(bays=[(0, 0.25, 0.65, 0.44, 0.60, "comb")], grooves=[(1, 0.5, 0.02, 0.98)], ridges=[(1, 0.05, 0.40, 6)]),
            dict(bays=[(1, 0.25, 0.75, 0.30, 0.42, "cells")], grooves=[(0, 0.35, 0.02, 0.98)], ridges=[])]
    for i, s in enumerate(SHELLS):
        armour(m, s, 11 + i, bands[i], **more[i])
    for outer, inner, n in ((SHELLS[4], SHELLS[0], 7), (SHELLS[5], SHELLS[2], 6)):   # what carries the two outermost
        for i in range(n):
            z = lerp(outer.z0 + 40, min(outer.z1, inner.z1) - 30, i / (n - 1))
            for a in (lerp(outer.a0, outer.a1, 0.16), lerp(outer.a0, outer.a1, 0.84)):
                p, q = place(a, R(z) + inner.lift + inner.t * 0.7, z), place(a, R(z + 8) + outer.lift + 3, z + 8)
                m.bar(p, q, (0, 0, 1), 9, 14, "bone", 1.5, to=(6, 10)), m.bar(p, p.lerp(q, 0.3), (0, 0, 1), 15, 21, "shellb", 2)
    nave(m), mouth(m), heart(m)
    o = Bulk()
    for at, turn in FEEDERS:
        o.merge(feeder(at, turn))
    return [m.thing()], [o.thing()]


if __name__ == "__main__":
    album("a", build, {
        "front": dict(idea="Six unequal shells of armour, wound around a hollow whose end one does not see. It leans out over whatever it is about to burn.", notes=[((0, -20, -236), "the mouth: the walls burn, nothing hangs in it"), ((-10, -96, -392), "one of two that feed the shield")], eye=(-720, -40, -1210), to=(-10, 0, -60), fov=34, shift=(0.045, 0.012), sun=(-97, 33), strong=3.9, small=True, storm=dict(seed=9, centre=(0.60, 0.44), strong=2.3), ours=[("corvette", (-330, -136, -190), (0.3, 0.02, -1)), ("fighter", (-260, -40, -300), (0.4, 0.1, -1))]),
        "stern": dict(idea="From behind: all of it goes around by a sixth of a turn.", eye=(600, 340, 1120), to=(5, 0, 20), fov=32, shift=(0.055, -0.045), sun=(-122, 34), strong=3.5, more=[(28, 8, 5.0, (1.0, 0.97, 0.93), 0.05)], storm=dict(seed=5, strong=2.0, centre=(0.5, 0.45))),
        "near": dict(idea="Two hundred metres before its open side; the fighter is 26 m long.", eye=(252, 66, -400), to=(58, 10, -180), fov=54, sun=(74, 34), strong=7, ours=[("fighter", (150, 46, -262), (-0.75, -0.1, 0.65))], storm=dict(seed=8, strong=1.8)),
        "ahead": dict(eye=(0, 0, -1500), to=(20, 20, 0), fov=20, sun=(-70, 40), strong=5, storm=dict(seed=9, strong=1.7)),
        "low": dict(idea="From below, at its other side.", eye=(620, -330, -1020), to=(0, 0, -40), fov=32, sun=(112, 20), strong=6, storm=dict(seed=9, strong=1.7)),
    }, "Stranger A", "", "{2} m long, {0} m wide, {1} m high; beside it a corvette of 150 m", fire=[(tuple(axis(z)), strong, r) for z, strong, r in ((-222, 1.4e6, 6), (-175, 1.2e6, 6), (-120, 7e5, 5), (-50, 4e5, 5), (30, 2e5, 4))])
