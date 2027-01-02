"""Middle and small parts that lie on any surface: armour in lanes, edges in layers, combs, chambers. A surface is a function (u across, v along the ship), both 0 to 1."""
from kit import *


class Sheet:
    def __init__(self, at, out, wide, long_):
        """at(u, v) -> place; out: a function (u, v) -> about where outside is, or a vector; wide, long_: its size in metres."""
        self.p, self.w, self.l = at, wide, long_
        self.o = out if callable(out) else (lambda u, v: V(out))

    def n(self, u, v, e=0.004):
        a, b = self.p(min(u + e, 1), v) - self.p(max(u - e, 0), v), self.p(u, min(v + e, 1)) - self.p(u, max(v - e, 0))
        q = a.cross(b).normalized()
        return q if q.dot(self.o(u, v)) > 0 else -q

    def at(self, u, v, off=0.0):
        p = self.p(u, v)
        return p + self.n(u, v) * off if off else p

    def plate(self, m, u0, u1, a0, a1, b0, b1, off, thick, stuff="shell", c=0.6, k=0, side=None):
        """From (u0, a0), (u1, a1) to (u0, b0), (u1, b1) along v. Its outer face lies `off` above the sheet; its edges are broken by c."""
        k = k or max(1, int(round((max(b0, b1) - min(a0, a1)) * self.bends)))
        c = min(c, thick * 0.6)
        e = c / max(self.l, 1)
        rings = []
        for s in range(k + 1):
            vl, vr = lerp(a0, b0, s / k), lerp(a1, b1, s / k)
            todo = [(0, 1)] if 0 < s < k else ([(0, 0), (e, 1)] if s == 0 else [(-e, 1), (0, 0)])
            for dv, up in todo:
                pl, pr = self.p(u0, min(max(vl + dv, 0), 1)), self.p(u1, min(max(vr + dv, 0), 1))
                nl, nr = self.n(u0, min(max(vl, 0), 1)), self.n(u1, min(max(vr, 0), 1))
                d = (pr - pl).normalized() * c
                h = off if up else off - c
                rings.append([pl + nl * (off - thick), pl + nl * (off - c), pl + nl * h + d, pr + nr * h - d, pr + nr * (off - c), pr + nr * (off - thick)])
        n0 = len(m.f)
        m.rings(rings, stuff)
        return self

    bends = 24

    def rows(self, m, bands, rng, off=1.0, thick=2.0, gap=0.7, long_=(30, 90), slant=0.5, stuff="shell", other="shellb", step=0.8, c=0.5, miss=0.0, share=0.25, u0=0.0, u1=1.0, v0=0.0, v1=1.0, keep=None):
        """Armour in lanes along v, of the widths `bands` (any sum), each lane cut into plates of these lengths, all at one slant. keep(u, v) -> bool: where there is any."""
        total = sum(bands)
        u = u0
        g = gap / max(self.w, 1)
        h = gap / self.l
        for b in bands:
            ue = u + b / total * (u1 - u0)
            sl = slant * (ue - u) * self.w / self.l
            v = v0 - rng.random() * long_[0] / self.l
            while v < v1:
                e = v + rng.uniform(*long_) / self.l
                if e > v1 - 0.35 * long_[0] / self.l:
                    e = v1 + abs(sl)
                a0, a1, b0, b1 = (min(max(q, v0), v1) for q in (v, v + sl, e, e + sl))
                skip = rng.random() < miss
                lift, dark = off + step * 0.5 * rng.choice((0, 0, 1, 2)), rng.random() < share
                if not skip and b0 - a0 > 3 * h and b1 - a1 > 3 * h and (keep is None or keep((u + ue) / 2, (a0 + b1) / 2)):
                    self.plate(m, u + g / 2, ue - g / 2, a0 + h / 2, a1 + h / 2, b0 - h / 2, b1 - h / 2, lift, thick, other if dark else stuff, c)
                v = e
            u = ue
        return self

    def comb(self, m, u0, u1, v0, v1, pitch, w, high, stuff="bone", across=True, off=0.0, lean=0.0, c=0.15):
        """Exact fins, all the same. across: each runs from u0 to u1, one behind the other along v."""
        n = max(1, int(((v1 - v0) * self.l if across else (u1 - u0) * self.w) / pitch))
        for i in range(n):
            t = (i + 0.5) / n
            if across:
                v = lerp(v0, v1, t)
                a, b = (u0, v), (u1, v)
            else:
                u = lerp(u0, u1, t)
                a, b = (u, v0), (u, v1)
            k = 1 if across else max(1, int((v1 - v0) * self.bends))
            for s in range(k):
                p, q = [lerp(a[j], b[j], s / k) for j in (0, 1)], [lerp(a[j], b[j], (s + 1) / k) for j in (0, 1)]
                na, nb = self.n(*p), self.n(*q)
                pa, pb = self.p(*p) + na * (off + high / 2), self.p(*q) + nb * (off + high / 2)
                up = na
                if lean:
                    d = (pb - pa).normalized()
                    up = Matrix.Rotation(lean, 3, d) @ na
                m.bar(pa, pb, up, w, high, stuff, c)
        return self

    def cells(self, m, nu, nv, deep, rim=0.9, taper=0.22, off=0.0, u0=0.0, u1=1.0, v0=0.0, v1=1.0, stuff="bone", floor="void", lit=None, skew=0.0, skip=None):
        """Chambers in a grid that stand `deep` above the sheet: one looks into each. lit(i, j) -> the stuff of its floor, or None. skew: each lane begins so much later (a share of a chamber)."""
        for i in range(nu):
            for j in range(nv + (1 if skew else 0)):
                if skip and skip(i, j):
                    continue
                s = (skew * i) % 1.0
                ua, ub = lerp(u0, u1, i / nu), lerp(u0, u1, (i + 1) / nu)
                va, vb = (min(max(lerp(v0, v1, (q - s) / nv), v0), v1) for q in (j, j + 1))
                if (vb - va) * self.l < 0.25 * (v1 - v0) * self.l / nv:
                    continue
                corners = [(ua, va), (ub, va), (ub, vb), (ua, vb)]
                top, mid = [self.at(*q, off + deep) for q in corners], sum((self.p(*q) for q in corners), V((0, 0, 0))) / 4
                low = [self.at(*q, off) for q in corners]
                n = self.n((ua + ub) / 2, (va + vb) / 2)
                def shrink(ps, by):
                    c = sum(ps, V((0, 0, 0))) / 4
                    eu, ev = (ps[1] - ps[0]).length, (ps[3] - ps[0]).length
                    return [c + (p - c) * 1.0 - ((ps[1] - ps[0]).normalized() * by * (1 if k in (1, 2) else -1)) - ((ps[3] - ps[0]).normalized() * by * (1 if k in (2, 3) else -1)) for k, p in enumerate(ps)]
                r1 = shrink(top, rim / 2)
                small = min((top[1] - top[0]).length, (top[3] - top[0]).length)
                r2 = shrink(low, rim / 2 + taper * small)
                f = (lit(i, j) if lit else None) or floor
                m.add(top + r1 + r2, [(k, (k + 1) % 4, 4 + (k + 1) % 4, 4 + k) for k in range(4)] + [(4 + k, 4 + (k + 1) % 4, 8 + (k + 1) % 4, 8 + k) for k in range(4)] + [(8, 9, 10, 11)], [stuff] * 8 + [f])
        return self

    def strip(self, m, u0, u1, v0, v1, off, stuff, k=0):
        """A band of light or dark that lies on it."""
        k = k or max(1, int((v1 - v0) * self.bends))
        pts = []
        for s in range(k + 1):
            v = lerp(v0, v1, s / k)
            pts += [self.at(u0, v, off), self.at(u1, v, off)]
        m.add(pts, [(2 * s, 2 * s + 1, 2 * s + 3, 2 * s + 2) for s in range(k)], stuff if isinstance(stuff, str) else [stuff(lerp(v0, v1, (s + 0.5) / k)) for s in range(k)])
        return self


def around(u0, u1, v0, v1, holes, least=(0.01, 0.01)):
    """What is left of a field around its holes, as rectangles."""
    if u1 - u0 < least[0] or v1 - v0 < least[1]:
        return []
    for i, h in enumerate(holes):
        if h[0] < u1 and h[1] > u0 and h[2] < v1 and h[3] > v0:
            rest = holes[:i] + holes[i + 1:]
            a, b = max(v0, h[2]), min(v1, h[3])
            return around(u0, u1, v0, a, rest, least) + around(u0, u1, b, v1, rest, least) + around(u0, h[0], a, b, rest, least) + around(h[1], u1, a, b, rest, least)
    return [(u0, u1, v0, v1)]


def flat_sheet(a, b, c, d, out):
    """a, b across at the bow; d, c at the stern."""
    a, b, c, d = V(a), V(b), V(c), V(d)
    return Sheet(lambda u, v: a.lerp(b, u).lerp(d.lerp(c, u), v), out, ((b - a).length + (c - d).length) / 2, ((d - a).length + (c - b).length) / 2)


def red(t):
    """The stuff for a light of 0 (faint) to 1 (burning)."""
    return f"r{min(9, max(0, int(round(9 * t))))}"


def ours(where, load=1.0):
    """A corvette of 150 m and a fighter of 26 m, for the size. where: [(kind, place, towards)]"""
    import common
    import watch
    keep = ship_drawing.plate_scale
    ship_drawing.plate_scale = 2.4
    for name, what in {**ship_drawing.PAINTS, **watch.WATCH, "light": ((0.80, 0.90, 1.0), 0, 1, 4)}.items():
        common.material(name, *what)
    ship_drawing.plate_scale = keep
    out = []
    for kind, at, towards in where:
        out += (watch.corvette if kind == "corvette" else watch.fighter)(at, towards, fire="light")
    return out


def album(name, build, views, title, idea, measures, scale=120.0, load=1.0, fire=()):
    """views: {key: {eye, to, fov, sun: (around, up seen from the camera), strong, storm: {...}, rim, ...}}. PIC=front,stern,near: only these. A draft makes one look of all of them, without words."""
    want = [q for q in os.environ.get("PIC", ",".join(views)).split(",") if q in views]
    place = None if DRAFT or os.environ.get("HELD") else wait_for_a_place()                                # noqa: F841
    st = Stage()
    stuffs(load, scale=scale)
    things, others = build()
    low, high = extent(things)
    f = 700 / float(high[2] - low[2])                                            # seven hundred metres, whatever its parts add up to
    for t in things + others:
        t.data.transform(Matrix.Scale(f, 4))
    fire = [(V(at) * f, strong * f * f, radius) for at, strong, radius in fire]
    low, high = low * f, high * f
    print(f"SCALE {f:.3f}", "SIZE", [round(float(q)) for q in high - low], "FACES", sum(len(t.data.polygons) for t in things))
    made = []
    fires(fire)
    for key in want:
        q = views[key]
        import kit
        kit.FINE[0] = key == "near"
        stuffs(load, scale=scale)
        eye, to = V(q["eye"]), V(q["to"])
        back = (eye - to).normalized()
        a0, e0 = math.degrees(math.atan2(back.x, -back.z)), math.degrees(math.asin(back.y))
        d = lambda around, up: way(a0 + around, up)
        guests = ours(q["ours"]) if q.get("ours") else []
        sun = q.get("sun", (110, 30))
        rim, cold = q.get("rim", 0.45), q.get("cold", 0.09)
        st.glow([(d(180 + q.get("rim_at", (0, 10))[0], q.get("rim_at", (0, 10))[1]), q.get("rim_colour", (1.0, 0.68, 0.55)), rim, q.get("narrow", 7)), (d(*q.get("cold_at", (-70, 35))), (0.80, 0.88, 1.0), cold, 3)], q.get("base", (0.008, 0.008, 0.010)))
        st.suns((d(*sun), 1.2 * q.get("strong", 9.0), (1.0, 0.95, 0.88), q.get("soft", 0.012)), *[(d(x, y), s, c, w) for x, y, s, c, w in q.get("more", ())])
        size = (W // 2, H // 2) if DRAFT else (W, H)
        for extra in q.get("lamps", ()):
            pass
        a, c = st.shoot(f"{name}_{key}", eye, to, q.get("fov", 30), size, int(os.environ.get("SAMPLES", 20 if DRAFT else 110)), shift=q.get("shift", (0, 0)), roll=q.get("roll", 0))
        pic = developed(a * q.get("exposure", 1.0), c, storm(**q.get("storm", {})))
        where = []
        if q.get("notes"):
            from bpy_extras.object_utils import world_to_camera_view
            bpy.context.view_layer.update()
            for p, words_ in q["notes"]:
                s = world_to_camera_view(st.scene, st.cam, V(p) * f)
                where.append(((s.x * W, (1 - s.y) * H), words_))
        for t in guests:
            shapes.drop(t)
        file = f"out/draw/stranger2/{name}_{key}"
        if DRAFT:
            save_raw(file + ".npy", pic)
            made.append(file + ".npy")
        else:
            strip = small_views(st, float(np.linalg.norm(high - low)) / 2, V((low + high) / 2), False) if q.get("small") else ()
            written(file, pic, title, q.get("idea", ""), measures.format(*(round(float(x)) for x in (high - low))) if q.get("small") else " ", strip, where)
    if made:
        subprocess.run(["python3", "-c", f"""
import numpy as np, os
from PIL import Image
im = [np.load(p) for p in {made!r}]
h, w = im[0].shape[:2]
n = len(im)
o = np.full((h * ((n + 1) // 2) if n > 1 else h, w * (2 if n > 1 else 1), 3), 30, np.uint8)
for k, q in enumerate(im):
    o[k // 2 * h:k // 2 * h + h, k % 2 * w:k % 2 * w + w] = q
Image.fromarray(o).save('out/draw/stranger2/{name}_look.jpg', quality=92)
for p in {made!r}: os.remove(p)
"""], check=True)


class Long:
    """A hull through cross-sections: rows of outlines with as many corners, each a list of places (x, y, z); straight between them. Strip k lies between corner k and the next."""

    def __init__(self, rows):
        self.r = [[V(p) for p in row] for row in rows]
        self.k = len(self.r[0])
        self.mid = [sum(row, V((0, 0, 0))) / self.k for row in self.r]
        d = [0.0]
        for a, b in zip(self.mid, self.mid[1:]):
            d.append(d[-1] + (b - a).length)
        self.v = [q / d[-1] for q in d]
        self.l = d[-1]

    def find(self, v):
        for i in range(len(self.v) - 1):
            if v <= self.v[i + 1] or i == len(self.v) - 2:
                return i, (v - self.v[i]) / (self.v[i + 1] - self.v[i])

    def corner(self, k, v):
        i, t = self.find(v)
        return self.r[i][k % self.k].lerp(self.r[i + 1][k % self.k], t)

    def centre(self, v):
        i, t = self.find(v)
        return self.mid[i].lerp(self.mid[i + 1], t)

    def sheet(self, k):
        at = lambda u, v: self.corner(k, v).lerp(self.corner(k + 1, v), u)
        s = Sheet(at, lambda u, v: at(u, v) - self.centre(v), sum((a[k] - a[(k + 1) % self.k]).length for a in self.r) / len(self.r), self.l)
        s.bends = 9
        return s

    def body(self, m, stuff="bone", ends=True):
        m.rings(self.r, stuff, (ends, ends))

    def crease(self, m, k, v0, v1, w=2.2, high=1.6, stuff="trim", n=9):
        """A bar along a corner: it holds the plates of both sides and catches the light."""
        for i in range(n):
            a, b = lerp(v0, v1, i / n), lerp(v0, v1, (i + 1) / n)
            p, q = self.corner(k, a), self.corner(k, b)
            o = (p - self.centre(a)).normalized()
            m.bar(p, q, o, w, high * 2, stuff, 0.3)


def shingles(m, s, cuts, lanes, r, u0=0.0, u1=1.0, base=2.0, step=3.0, gap=3.0, slant=0.25, long_=(20, 70), order=(0, 1, 2), edge="bone", share=0.2, **more):
    """Large slabs of armour that lie at different heights, a shadow between two of them; on each its lanes."""
    for i, (a, b) in enumerate(zip(cuts, cuts[1:])):
        off = base + step * order[i % len(order)]
        g, sl = gap / s.l / 2, slant * (u1 - u0) * s.w / s.l
        clip = lambda q: min(max(q, cuts[0]), cuts[-1])
        s.plate(m, u0, u1, clip(a + g), clip(a + g + sl), clip(b - g), clip(b - g + sl), off, off + 1.5, edge, 0.5)
        e = 1.2 / s.w
        s.rows(m, lanes[i % len(lanes)], r, off + 1.3, 1.4, 0.7, long_, slant, u0=u0 + e, u1=u1 - e, v0=a + g + 1.5 / s.l + max(0, sl) * 0.0, v1=b - g - 1.0 / s.l, share=share, **more)


class Panel:
    """A great flat slab out of layers. a, b: its lower and upper corner at the bow; d, c: at the stern; lanes run along it."""

    def __init__(self, a, b, c, d, out, thick=16.0):
        self.s, self.t = flat_sheet(a, b, c, d, out), thick
        self.s.bends = 0.1

    def draw(self, m, r, lanes, bays=(), grooves=(), ribs=9.0, long_=(60, 210), slabs=3, step=2.4, share=0.25, slant=0.34, teeth=7.0, lining="plainb", belts=(), rails=()):
        """bays: (u0, u1, v0, v1, what); grooves: (u, v0, v1, how bright at its bow, at its stern)."""
        s, t = self.s, self.t
        skin = lambda d, off, th, stuff, c=0.6: s.plate(m, d / s.w, 1 - d / s.w, d / s.l, d / s.l, 1 - d / s.l, 1 - d / s.l, off, th, stuff, c)
        skin(3, 2.4, 2.4, lining), skin(7, t * 0.46, t * 0.16, "bone"), skin(1.5, t * 0.74, t * 0.16, "plainb"), skin(4, t * 0.86, t * 0.10, "bone")
        for side in (0, 1):                                                      # webs between the layers, along all four borders
            for i in range(1, int(s.l / teeth)):
                v, (u0, u1) = i * teeth / s.l, ((6 / s.w, 15 / s.w) if side == 0 else (1 - 15 / s.w, 1 - 6 / s.w))
                m.bar(s.at(u0, v, t * 0.45), s.at(u1, v, t * 0.45), s.n(0.5, 0.5), 1.1, t * 0.72, "bone", 0.15)
            for i in range(1, int(s.w / teeth)):
                u, (v0, v1) = i * teeth / s.w, ((6 / s.l, 17 / s.l) if side == 0 else (1 - 17 / s.l, 1 - 6 / s.l))
                m.bar(s.at(u, v0, t * 0.45), s.at(u, v1, t * 0.45), s.n(0.5, 0.5), 1.1, t * 0.72, "bone", 0.15)
        q = Sheet(lambda u, v: s.at(u, v, t * 0.86), s.o, s.w, s.l)
        q.bends = 0.1
        holes = [(b[0] - 2.1 / s.w, b[1] + 2.1 / s.w, b[2] - 2.1 / s.l, b[3] + 2.1 / s.l) for b in bays]
        stops = sorted([0.0, 1.0] + [x for g in grooves for x in (g[0] - 1.8 / s.w, g[0] + 1.8 / s.w)])
        for n, (a, b) in enumerate(zip(stops[::2], stops[1::2])):
            cuts = [0.0] + [(c + r.uniform(-0.25, 0.25)) / slabs for c in range(1, slabs)] + [1.0]
            for c, (v0, v1) in enumerate(zip(cuts, cuts[1:])):
                up = step * (0, 2, 1, 3)[(c * 3 + n * 2 + len(lanes)) % 4] * 0.5
                for a_, b_, v0_, v1_ in around(a + 0.6 / s.w, b - 0.6 / s.w, v0 + 1.3 / s.l, v1 - 1.3 / s.l, holes, (2.5 / s.w, 5 / s.l)):
                    wide = lanes[(n + c) % len(lanes)]
                    wide = wide[:max(1, int(round(len(wide) * (b_ - a_) / (b - a) + 0.3)))]
                    q.rows(m, wide, r, 2.2 + up, 2.4 + up, 0.8, long_, slant, step=0.8, share=share, c=0.45, u0=a_, u1=b_, v0=v0_, v1=v1_)
        for u, v0, v1, g0, g1 in grooves:
            for d in (-1, 1):
                q.plate(m, u + (d * 1.5 - 0.35) / s.w, u + (d * 1.5 + 0.35) / s.w, v0, v0, v1, v1, 3.4, 3.4, "trim", 0.2)
            for i in range(12):
                a, b = lerp(v0, v1, i / 12), lerp(v0, v1, (i + 1) / 12)
                if max(g0, g1) > 0.05:
                    q.strip(m, u - 0.35 / s.w, u + 0.35 / s.w, a, b, 0.3, red(lerp(g0, g1, i / 11)), 1)
        for u0, u1, v0, v1, what in bays:
            x, y = 1.8 / s.w, 1.8 / s.l
            for a0, a1, b0, b1 in ((u0 - x, u0, v0 - y, v1 + y), (u1, u1 + x, v0 - y, v1 + y), (u0, u1, v0 - y, v0), (u0, u1, v1, v1 + y)):
                q.plate(m, a0, a1, b0, b0, b1, b1, 5.0, 5.0, "trim", 0.5)
            if what == "cells":
                q.cells(m, max(2, int((u1 - u0) * s.w / 7)), max(2, int((v1 - v0) * s.l / 13)), 4.6, 1.1, 0.2, 0.0, u0, u1, v0, v1, "inner", "void", skew=0.5, lit=lambda i, j: red(0.34) if (i * 3 + j) % 9 == 0 else None)
            else:
                q.comb(m, u0, u1, v0, v1, 3.6, 1.0, 3.8, "bone", across=what == "comb")
        for side, a, b in rails:                                                 # a smooth rail along a border: "out" at u = 1, "end" at v = 1
            e = 2.2
            if side == "out":
                m.bar(s.at(1 + e / s.w, a, t * 0.55), s.at(1 + e / s.w, b, t * 0.55), s.p(1, 0.5) - s.p(0, 0.5), t * 0.9, 4.6, "shell", 1.0)
            else:
                m.bar(s.at(a, 1 + e / s.l, t * 0.55), s.at(b, 1 + e / s.l, t * 0.55), s.p(0.5, 1) - s.p(0.5, 0), t * 0.9, 4.6, "shell", 1.0)
        if belts:                                                                # its back is smooth: a few beams along, a few across
            p = Sheet(s.p, lambda u, v: -s.o(u, v), s.w, s.l)
            p.bends = 0.1
            n = max(2, int(s.w / 24))
            for i in range(n):
                u = (i + 0.7) / (n + 0.2)
                m.bar(p.at(u, 0.03, 3), p.at(u, 0.97, 3), p.n(u, 0.5), 3.4, 7.0, lining, 0.8)
            for v in belts:
                m.bar(p.at(0.02, v, 2.2), p.at(0.98, v, 2.2), p.n(0.5, v), 2.4, 5.0, lining, 0.6)
        elif ribs:                                                               # its back: standing ribs, all the same
            p = Sheet(s.p, lambda u, v: -s.o(u, v), s.w, s.l)
            p.bends = 0.1
            p.comb(m, 0.04, 0.96, 0.02, 0.98, ribs, 1.8, 5.0, "bone")


def fires(where):
    """Light that the fire throws on what is around it: [(place, strength, radius)]. They are not seen themselves."""
    out = []
    for at, strong, radius in where:
        q = bpy.data.lights.new("fire", "POINT")
        q.energy, q.color, q.shadow_soft_size = 1.4 * strong, (1.0, 0.014, 0.007), radius
        o = bpy.data.objects.new("fire", q)
        o.location, o.visible_camera, o.visible_glossy = V(at), False, False
        bpy.context.scene.collection.objects.link(o)
        out.append(o)
    return out


def ball(m, at, r, stuff="core_hot", n=48):
    at = V(at)
    rings = [[at + V((r * math.sin(a) * math.cos(2 * math.pi * k / n), r * math.sin(a) * math.sin(2 * math.pi * k / n), -r * math.cos(a))) for k in range(n)] for a in np.linspace(0.02, math.pi - 0.02, 25)]
    m.rings(rings, stuff)
