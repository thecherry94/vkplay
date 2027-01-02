"""The second round in grey: the blades and the long towns, each with a tail that has weight from every side.

  TO=out/draw/kestrel/masses2.jpg bash out/draw/draft.sh docs/superpowers/research/stations/drawn/kestrel2/masses2.py"""
import os, subprocess, sys
sys.path[:0] = [os.path.dirname(os.path.abspath(__file__))]
import masses
from masses import *


def smooth(points, many):
    """Rows of numbers, the first of which counts: as many in between on a soft curve."""
    p = np.array(points, float)
    t = np.linspace(p[0, 0], p[-1, 0], many)
    d = np.gradient(p, p[:, 0], axis=0)
    out = []
    for q in t:
        i = min(max(np.searchsorted(p[:, 0], q) - 1, 0), len(p) - 2)
        h = p[i + 1, 0] - p[i, 0]
        s = (q - p[i, 0]) / h
        out.append((2 * s ** 3 - 3 * s ** 2 + 1) * p[i] + (s ** 3 - 2 * s ** 2 + s) * h * d[i] + (3 * s ** 2 - 2 * s ** 3) * p[i + 1] + (s ** 3 - s ** 2) * h * d[i + 1])
    return [tuple(r) for r in out]


def fins(z, r0, r1, long_, many, turn, sweep=0.0, thick=6):
    b = Mass()
    for s in range(3):
        a, e = r0 + (r1 - r0) * s / 3 + 3, r0 + (r1 - r0) * (s + 1) / 3 - 3
        b.rings([[(x, A - r, q) for r, q in ((a, z + sweep * (a - r0) / (r1 - r0)), (e, z + sweep * (e - r0) / (r1 - r0)), (e, z + long_), (a, z + long_))] for x in (-thick / 2, thick / 2)], "light")
    b.box((0, A - (r0 + r1) / 2 + 20, z + long_ * 0.62), (11, r1 - r0 + 40, 12), "dim")
    return six(b, turn, 0, many)


def back(z, turn, six_fins=True, balls=False):
    """Quays at the left and the right in two storeys, tanks above and below: weight from every side. Then a waist, radiators in a star, a waist, the reactor."""
    b = Mass()
    b.turned([(0.1, z), (64, z), (64, z + 60), (0.1, z + 60)], 12, "dim")
    q = z + 50
    b.box((0, 0, q + 240), (84, 60, 480), "dim")
    for s in (1, -1):
        for k in range(3):
            l = 160
            c = q + (k + 0.5) * l
            b.box((s * 126, 0, c), (168, 26, l - 14), "mid"), b.box((s * 104, 30, c), (100, 34, l - 40), "town"), b.box((s * 104, -30, c), (100, 34, l - 40), "town")
        for k in range(4):
            b.box((s * 92, 0, q + 2 + k * 158), (110, 110, 12), "dim")
        if balls:
            for k in range(3):
                b.ball((0, s * 96, q + 80 + 160 * k), 62, "light", 20)
        else:
            for k in range(2):
                for x in (-38, 38):
                    c, e = q + 120 + 240 * k, 108
                    b.turned([(0.1, c - e), (20, c - e + 3), (33, c - e + 18), (33, c + e - 18), (20, c + e - 3), (0.1, c + e)], 18, "light", (x, s * 68, 0))
    y = q + 480
    b.turned([(0.1, y), (96, y), (104, y + 10), (104, y + 46), (60, y + 60), (34, y + 74), (34, y + 420), (60, y + 430)], 24, "mid")
    out = fins(y + 90, 70, 500, 250, 6, turn, 110) if six_fins else fins(y + 90, 70, 470, 260, 4, 45, 110)
    b.turned([(34, y + 400), (128, y + 410), (132, y + 426), (60, y + 440), (88, y + 462), (100, y + 490), (100, y + 560), (80, y + 600), (40, y + 622), (0.1, y + 626)], 28, "mid")
    for k in range(8):
        a = 2 * math.pi * k / 8
        o = V((math.cos(a), math.sin(a), 0))
        b.beam(o * 112 + V((0, 0, y + 430)), o * 112 + V((0, 0, y + 620)), 7, 9, "dim", o)
    return out + [b.put()]


def rail(r, z, posts=36):
    b = Mass()
    b.turned([(r - 1.5, z - 1.5), (r + 1.5, z - 1.5), (r + 1.5, z + 1.5), (r - 1.5, z + 1.5), (r - 1.5, z - 1.5)], 144, "light")
    return [b.put()]


def star():
    """3b. The star: blades whose feet run on over the hub and into a well around the mouth. 2,040 m across, 1,900 long."""
    out = harbour() + back(440, 30)
    b = Mass()
    b.turned([(172, 318), (214, 316), (250, 296), (262, 262), (264, 120), (256, 112), (256, 40), (264, 32), (272, -120), (262, -128), (262, -176), (276, -184), (300, -262), (284, -262), (282, -232), (252, -232), (252, -206), (226, -206), (226, -176), (202, -176), (202, -130)], 36,
             ("dim", "mid", "mid", "mid", "dim", "dim", "dim", "mid", "dim", "dim", "dim", "light", "light", "town", "light", "dim", "mid", "town", "light", "dim"))
    b.turned([(160, -140), (192, -150), (196, -140)], 36, "light")
    out.append(b.put())
    b = Mass()
    rows = smooth([(262, 52, 292, 34), (300, 46, 236, 26), (360, 38, 178, 12), (440, 31, 138, 2), (560, 26, 110, 0), (700, 22, 90, 0), (800, 21, 82, 0)], 20)
    b.radial([(r, x, z, min(14, x * 0.45), m) for r, x, z, m in rows], "light")
    b.radial([(r + (4 if 0 else 0), x + 1.5, z * 0.52, 3, m) for r, x, z, m in rows[2:]], "dim")
    for i in (4, 7, 10, 13, 16):
        r, x, z, m = rows[i]
        b.radial([(r - 5, x + 5, z + 6, 12, m), (r + 5, x + 5, z + 6, 12, m)], "mid")
    b.radial([(790, 24, 86, 9, 0), (812, 40, 100, 10, 0), (826, 60, 112, 10, 0), (838, 60, 112, 10, 0)], "mid")
    b.rings([[(x, A - r, z) for r, z in ((300, -256), (322, -250), (322, -262), (300, -272), (284, -268), (256, -240), (228, -212), (204, -184), (204, -170), (228, -172), (256, -198), (284, -226))] for x in (-9, 9)], "mid")
    arc(b, [(1016, -24), (1016, -112), (992, -152), (950, -156), (950, -24)], 12.5, "light"), arc(b, [(1016, 24), (1016, 112), (992, 152), (950, 156), (950, 24)], 12.5, "light"), arc(b, [(1002, -24), (1002, 24), (950, 24), (950, -24)], 12.3, "dim")
    arc(b, [(950, -132), (950, 132), (912, 128), (912, -128)], 12, "town"), arc(b, [(912, -140), (912, 140), (907, 138), (907, -138)], 12.3, "light"), arc(b, [(907, -104), (907, 104), (874, 100), (874, -100)], 9.5, "town"), arc(b, [(874, -110), (874, 110), (870, 108), (870, -108)], 9.8, "light"), arc(b, [(870, -84), (870, 84), (838, 80), (838, -80)], 5, "town")
    for a in (-10, -5, 0, 5, 10):                # frames, standing off the armour
        for s in (1, -1):
            arcb = [(1022, 20), (1022, 114), (996, 156), (950, 162), (950, 154), (992, 148), (1014, 110), (1014, 20)]
            rows_ = [[(r * math.sin(math.radians(a + d)), A - r * math.cos(math.radians(a + d)), s * z) for r, z in arcb] for d in (-0.16, 0.16)]
            b.rings(rows_, "mid")
    for z in (-15, 15):
        arc(b, [(976, z - 7), (976, z + 7), (962, z + 7), (962, z - 7)], 30, "dim")
    return out + six(b) + rail(1040, -66) + rail(1040, 66)


def gardens():
    """4b. The long towns: each lies along the axis like a ship, under one glass roof, on a tower that divides in two. 1,960 m across, 1,900 long."""
    out = harbour() + back(470, 0, False, True)
    b = Mass()
    b.turned([(172, -6), (226, -6), (248, 18), (248, 190), (226, 214), (172, 214)], 36, ("dim", "light", "mid", "light", "dim"))
    b.turned([(160, -140), (190, -150), (208, -150), (208, -124), (186, -110), (186, -84), (160, -76)], 36, ("light", "light", "mid", "dim", "mid", "dim"))
    out.append(b.put())
    b = Mass()
    b.radial([(236, 66, 96, 18, 104), (300, 48, 78, 14, 104), (380, 38, 72, 12, 104), (430, 36, 84, 11, 104)], "light")
    for s in (1, -1):
        b.radial([(400, 34, 44, 11, 104 + s * 40), (520, 29, 33, 9, 104 + s * 84), (700, 25, 27, 8, 104 + s * 150), (760, 25, 28, 8, 104 + s * 168), (800, 52, 56, 12, 104 + s * 172)], "light")
        for r, w, z in ((520, 33, 84), (610, 30, 117), (700, 28, 150)):
            b.radial([(r - 5, w + 2, w + 6, 9, 104 + s * z), (r + 5, w + 2, w + 6, 9, 104 + s * z)], "mid")
    b.radial([(648, 9, 128, 3, 104), (662, 9, 128, 3, 104)], "dim")
    # a keel with a trench, a hull in two bands, and the glass over the valley: its ends run to a bow
    zs = smooth([(-250, 0.50, 26), (-215, 0.80, 10), (-150, 0.97, 2), (0, 1, 0), (210, 1, 0), (360, 0.97, 2), (425, 0.80, 10), (460, 0.50, 26)], 20)
    def boat(pts, stuff, z0=-1e9, z1=1e9):
        b.rings([[(x * w, A - (r - up * (r - 790) / 190), z) for x, r in pts] for z, w, up in zs if z0 <= z <= z1], stuff)
    boat([(-22, 980), (-96, 966), (-134, 920), (-134, 896), (-22, 896)], "light"), boat([(22, 980), (96, 966), (134, 920), (134, 896), (22, 896)], "light"), boat([(-24, 966), (24, 966), (24, 900), (-24, 900)], "dim")
    boat([(-124, 898), (124, 898), (124, 868), (-124, 868)], "town"), boat([(-130, 868), (130, 868), (130, 862), (-130, 862)], "light")
    boat([(-120, 862), (-104, 826), (-62, 800), (62, 800), (104, 826), (120, 862)], "town", -220, 430)
    for z, w, up in zs[1:-1:2]:
        b.rings([[(x * w, A - (r - up * (r - 790) / 190), z + d) for x, r in ((-126, 862), (-108, 822), (-64, 794), (64, 794), (108, 822), (126, 862), (118, 862), (102, 828), (60, 802), (-60, 802), (-102, 828), (-118, 862))] for d in (-3, 3)], "mid")
    for z in (-68, 276):
        arc(b, [(906, z - 9), (906, z + 9), (888, z + 9), (888, z - 9)], 30, "dim")
    return out + six(b) + rail(1000, -68) + rail(1000, 276)


masses.ALL[:] = [star, gardens]
if __name__ == "__main__":
    made = {}
    for i, f in enumerate(masses.ALL):
        sc, cam, sun = scene_up()
        f()
        made[f"q{i}"] = look(sc, cam, sun, (-1850, 680, -2250), (90, -40, 250), (640, 480), fov=46)
        made[f"s{i}"] = look(sc, cam, sun, (-5000, 0, 660), (0, 0, 660), (640, 480), ortho=2500, light=(-0.6, 0.7, -0.35))
        made[f"a{i}"] = look(sc, cam, sun, (0, 0, -5000), (0, 0, 0), (480, 480), ortho=2300, light=(-0.5, 0.6, -0.62))
        made[f"q{i + 2}"] = look(sc, cam, sun, (-2000, 1000, 3000), (40, -40, 500), (640, 480), fov=46, light=(-0.7, 0.6, 0.35))
        made[f"s{i + 2}"] = look(sc, cam, sun, (1, 5000, 660), (0, 0, 660.5), (640, 480), ortho=2500, light=(-0.6, 0.7, -0.35))
        made[f"a{i + 2}"] = look(sc, cam, sun, (-330, 190, -760), (0, -30, -100), (480, 480), fov=60)
        print("KESTREL", f.__name__, flush=True)
    np.savez("out/draw/kestrel/masses2.npz", **made)
    words_ = "|".join([f.__doc__ for f in masses.ALL] + ["3b from behind, from above, before the mouth", "4b from behind, from above, before the mouth"])
    subprocess.run(["python3", os.path.join(os.path.dirname(os.path.abspath(__file__)), "sheet.py"), "out/draw/kestrel/masses2.npz", os.environ.get("TO", "out/draw/kestrel/masses2.jpg"), words_], check=True)
