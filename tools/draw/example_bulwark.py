"""An example for ship_drawing.py: the Bulwark, a raider whose bow is armour. Nothing of it is in the game.
  blender --background --factory-startup --python tools/draw/example_bulwark.py"""
import sys
sys.path[:0] = ["tools/draw", "tools/space"]
from ship_drawing import *
from facets import cage, thing, chamfered
from flowing import bent, rows_through, rounded_creases, painted_faces, louvres, slots, jets, outline, lip, well
from detail import Skin, antenna
import flowing

two = lambda made: [q for a in made for q in (a, mirrored(a))]
#       z      crest half, top,  edge half, edge up, edge low, keel half, keel
ROWS = ((-17.0, 2.6, 0.9, 5.2, -0.25, -1.15, 3.6, -1.75), (-13.2, 3.3, 2.5, 9.0, 0.35, -1.25, 5.6, -2.85), (-7.0, 3.5, 3.5, 10.6, 0.65, -1.25, 6.2, -3.35), (0.5, 3.2, 3.7, 9.0, 0.70, -1.15, 5.4, -3.25), (8.0, 2.7, 3.2, 6.2, 0.60, -1.05, 4.0, -2.75))
def rows(out=0.0, back=0.0):
    r = []
    for z, a, t, w, m, n, c, b in ROWS:
        r.append((z - (0.55 if z < -15 and out else 0) * out / 0.42, [(0, t + out), (a, t + out), (w + 0.75 * out, m + 0.35 * out), (w + 0.75 * out, n - 0.35 * out), (c, b - out), (0, b - out)]))
    return rows_through(bent(r, 0.05), 1.5)[0]
b = cage(rows())
painted_faces(b, lambda k, m, n: "metal")
core = thing(b)
b = cage(rows(0.42))
painted_faces(b, lambda k, m, n: "metal" if k >= 3 else "paint")
rounded_creases(b, 0.06, 6, 2)
shell = thing(b)
def prism_y(points, lo=-9, hi=9, what="metal"):
    """points: (x, z) from above"""
    return loft([[(x, y, z) for x, z in points] for y in (lo, hi)], what)
def prism_x(points, lo=-20, hi=20, what="metal"):
    return loft([[(x, y, z) for z, y in points] for x in (lo, hi)], what)
# the shell ends behind in a slant, is open along the middle behind the seat, and has one gap across
cut(shell, prism_y([(-20, 9), (-20, 4.6), (-6.5, 4.6), (-3.4, 1.4), (3.4, 1.4), (6.5, 4.6), (20, 4.6), (20, 9)]))
cut(shell, prism_y([(-1.75, -5.6), (1.75, -5.6), (2.3, -4.4), (2.3, 3), (-2.3, 3), (-2.3, -4.4)], 1.0))
cut(shell, prism_y([(-20, -3.05), (-7.4, -5.3), (-7.4, -5.48), (-20, -3.23)], -0.9)); cut(shell, prism_y([(20, -3.05), (7.4, -5.3), (7.4, -5.48), (20, -3.23)], -0.9))
# the chin: open below the bow, dark, so that the armour reads as a layer
cut(shell, prism_x([(-19, -1.62), (-15.0, -1.95), (-15.0, -2.35), (-19, -2.35)]))
cut(shell, prism_y([(-1.5, -20), (1.5, -20), (2.3, -14.6), (1.6, -13.3), (-1.6, -13.3), (-2.3, -14.6)]))
for s_ in (1, -1):                                                              # the cheeks reach ahead and are cut back outwards
    cut(shell, prism_y([(s_ * 3.3, -20), (s_ * 3.3, -17.6), (s_ * 9.5, -13.0), (s_ * 20, -13.0), (s_ * 20, -20)]))
skin, under = Skin([shell]), Skin([core])
ship = [core, shell]
# red band, one, across the shoulders
b = cage(rows(0.428)); painted_faces(b, lambda k, m, n: "orange" if k < 3 else "metal")
band2 = thing(b)
keep = [prism_y([(-20, 2.15), (-8, 2.15), (-4.6, -1.05), (-4.6, -20), (-20, -20)]), prism_y([(-20, 3.05), (-8, 3.05), (-4.6, -0.15), (4.6, -0.15), (8, 3.05), (20, 3.05), (20, 20), (-20, 20)]), prism_y([(20, 2.15), (8, 2.15), (4.6, -1.05), (4.6, -20), (20, -20)]), prism_y([(-4.65, -20), (4.65, -20), (4.65, 20), (-4.65, 20)]), prism_x([(-20, -0.1), (20, -0.1), (20, -9), (-20, -9)])]
for k in keep:
    cut(band2, k)
ship.append(band2)
# ---- the seat: low, behind the cut in the bow, in a frame of flat panes
C = [(-10.6, [(0, 3.55), (0.9, 3.55), (1.45, 3.25), (1.55, 2.6), (0, 2.6)]), (-8.9, [(0, 4.75), (0.95, 4.75), (1.55, 3.95), (1.75, 2.6), (0, 2.6)]), (-7.2, [(0, 5.05), (1.0, 5.05), (1.65, 4.15), (1.85, 2.6), (0, 2.6)]), (-4.4, [(0, 4.55), (1.0, 4.55), (1.7, 3.95), (1.9, 2.6), (0, 2.6)])]
b = cage(rows_through(bent(C, 0.03), 0.8)[0]); painted_faces(b, lambda k, m, n: "paint" if m.z > -7.25 or k >= 2 else "metal"); rounded_creases(b, 0.035, 8, 2)
house = thing(b)
from mathutils import Matrix, Vector
G = Skin([house])
for z0, z1, x0, x1, where in ((-10.35, -9.0, 0.08, 0.82, "top"), (-8.75, -7.45, 0.08, 0.86, "top"), (-10.2, -9.0, 0, 0, "side"), (-8.75, -7.45, 0, 0, "side")):
    for s in (1, -1):
        zm, l = (z0 + z1) / 2, z1 - z0
        m = G.hit((s * (x0 + x1) / 2, 20, zm), (0, -1, 0), (0, 0, 1)) if where == "top" else G.hit((s * 20, 4.05 if zm > -9 else 3.55, zm), (-s, 0, 0), (0, 0, 1))
        w = x1 - x0 if where == "top" else (0.62 if zm > -9 else 0.34)
        p = outline(w, l * 1.05, 0.10)
        cut(house, well(m, p, 0.07)); ship.append(lip(m, p, 0.03, 0.01, "metal"))
        ship.append(moved(box((0, -0.05, 0), (w - 0.01, 0.01, l * 1.05 - 0.01), "glass"), m)); ship.append(moved(box((0, -0.064, 0), (w - 0.03, 0.008, l * 1.05 - 0.03), "bay"), m))
ship.append(house)
# ---- what lies open behind the seat: a trench of machinery between the armour
for x, r, st in ((0.55, 0.19, "duct"), (1.05, 0.11, "copper"), (1.35, 0.11, "steel"), (1.9, 0.16, "duct")):
    for s in (1, -1):
        ship.append(pipe([(s * x, 3.72 + r, -4.3), (s * x, 3.80 + r, 0.4), (s * (x + 0.1), 3.70 + r, 2.0), (s * (x + 0.1), 3.25 + r, 7.2)], r, st, 12))
for z in (-3.2, -1.2, 0.8, 2.6):
    ship.append(box((0, 3.98 if z < 1 else 3.84, z), (4.3, 0.30, 0.34), "metal", 0.07))
# ---- engines: two blocks at the stern that grow out of the shoulders, a roof of armour over each, and a smaller one between
def engine(x, y, w, h, z0, z1, stuff="paint", lean=0.0):
    ring = lambda k, z, up=0, back=0: [(x + a * k, y + up + c * k, z - back * c * k / h) for a, c in chamfered(w, h, 0.55 * min(w, h))]
    e = loft([ring(0.60, z0, -0.2), ring(0.97, z0 + 3.4), ring(1.0, z0 + 5.5), ring(0.96, z1 - 2.0), ring(0.80, z1, 0, 0.45)], stuff)
    cut(e, loft([ring(0.62, z1 - 2.4), ring(0.72, z1 - 0.5), ring(0.76, z1 + 1.6, 0, 0.45)], "duct"))
    out = [e, loft([ring(0.60, z1 - 2.36), ring(0.60, z1 - 2.26)], "glow")]
    for k in (-0.40, 0.0, 0.40):                                                # vanes in it
        out.append(box((x, y + k * h, z1 - 1.15), (1.16 * w, 0.06, 1.2), "duct"))
    return out
def roof_over(s, x, y, w, h):
    """Armour over an engine: three planes, as thick as on the shoulders, cut in a slant behind."""
    top, out_, low = h + 0.42, w + 0.34, 0.15 * h
    line = [(-0.50 * w, top), (0.50 * w, top), (out_, 0.52 * h), (out_, low), (out_ - 0.34, low), (out_ - 0.34, 0.45 * h), (0.42 * w, top - 0.36), (-0.42 * w, top - 0.36), (-0.34 - w * 0.62, 0.62 * h), (-0.66 - w * 0.62, 0.74 * h)]
    t = loft([[(s * (x + a * k), y + dy + c * k, z) for a, c in line] for z, k, dy in ((6.2, 0.93, -0.02), (8.6, 1.0, 0), (14.0, 0.985, 0))], "paint")
    cut(t, prism_x([(11.6, 9), (16, 9), (16, -9), (13.9, -9)]))
    b_ = bmesh.new(); b_.from_mesh(t.data); rounded_creases(b_, 0.05, 12, 2); b_.to_mesh(t.data); b_.free()
    return t
import bmesh
X, Y, EW, EH = 4.55, 0.30, 2.95, 2.30
for s in (1, -1):
    ship += engine(s * X, Y, EW, EH, 3.0, 15.4, "metal")
    roof = roof_over(s, X, Y, EW, EH)
    R = Skin([roof])
    holes, inside = louvres(R.hit((s * X, 20, 9.9), (0, -1, 0), (0, 0, 1)), 1.45, 2.2, 0.20, 0.22)
    for at, way in (((s * (X + 0.9 * EW), 20, 8.2), (0, -1, 0)),):
        ship += lamp(R.hit(at, way, (0, 0, 1)), 0.13, 3.0)
    for q in holes: cut(roof, q)
    ship += inside + [roof]

    for z in (12.6, 13.0, 13.4):                                                # ribs on the bare end
        ship.append(loft([[(s * X + a * 1.005, Y + c * 1.005, zz) for a, c in chamfered(EW * q, EH * q, 0.55 * EH)] for zz, q in ((z, 0.985), (z + 0.16, 0.975))], "steel"))
ship += engine(0, -0.35, 1.45, 1.35, 6.2, 13.0, "metal")
for z in (7.6, 10.2):                                                            # beams that hold them together
    ship.append(box((0, 1.35, z), (4.0, 0.60, 0.70), "metal", 0.12))
# ---- weapons: a door in each shoulder, one in each cheek; flush, each in a rim of its own
def door(m, w, l, both=True):
    p = outline(w, l, 0.16)
    out = [lip(m, p, 0.055, 0.016, "metal"), moved(loft([[(x * 0.985, y, z * 0.992) for x, z in p] for y in (-0.10, 0.006)], "paint"), m)]
    if both:
        out.append(moved(box((0, 0.004, 0), (0.030, 0.012, l - 0.10), "gap"), m))
    return well(m, p, 0.16), out
for s in (1, -1):
    for at, way, w, l in (((s * 6.6, 20, -9.2), (0, -1, 0), 1.35, 4.2), ((s * 5.6, 20, -1.6), (0, -1, 0), 1.15, 3.2)):
        h, out = door(skin.hit(at, way, (0, 0, 1)), w, l)
        cut(shell, h); ship += out
    # heat, thrusters, lamps
    holes, inside = slots(skin.hit((s * 20, 0.0, -9.6), (-s, 0, 0), (0, 0, 1)), 2, 0.16, 1.9, 0.42, 0.14, 0.0)
    for at, size in (((s * 8.7, 20, -12.2), 0.85), ((s * 4.4, 20, -14.2), 0.70)):
        hh, ii = jets(skin.hit(at, (0, -1, 0), (0, 0, 1)), size); holes += hh; inside += ii
    hh, ii = louvres(skin.hit((s * 8.4, 20, -6.4), (0, -1, 0), (0, 0, 1)), 1.1, 1.5, 0.17, 0.2); holes += hh; inside += ii
    for q in holes: cut(shell, q)
    ship += inside
    for at in ((s * 4.4, 20, -11.9), (s * 8.0, 20, -3.4), (s * 2.9, 20, -15.6)):
        ship += lamp(skin.hit(at, (0, -1, 0), (0, 0, 1)), 0.13, 3.4)
for z, r_ in ((-16.9, 0.34),):                                                   # eyes in the cut of the bow
    for x, y in ((0, 0.05), (-0.85, -0.35), (0.85, -0.35)):
        ship.append(moved(lathe([(0, 0.0), (r_, 0.0), (r_, 0.22), (r_ * 0.82, 0.24), (r_ * 0.78, 0.10), (0, 0.10)][::-1], 24, (0, 0, 0), "steel"), Matrix.Translation((x, y, z)) @ Matrix.Rotation(math.pi, 4, "X")))
        ship.append(moved(lathe([(0, 0.0), (r_ * 0.77, 0.0), (r_ * 0.6, 0.12), (0, 0.16)][::-1], 24, (0, 0, 0), "visor"), Matrix.Translation((x, y, z)) @ Matrix.Rotation(math.pi, 4, "X")))
for x, z, h in ((-2.9, -0.9, 1.5), (-2.9, -0.35, 1.0)):
    ship.append(pipe([(x, 3.9, z), (x, 3.9 + h, z + 0.5)], 0.03, "metal", 8))
draw("out/draw/example", ship, title="Bulwark", idea="A raider that is armour from the front. Its hull is one broad wedge, thickest at the bow; the engines behind are bare.", length=34,
     notes=[((-6.6, 3.2, -9.2), "gun compartments, flush when shut"), ((0, 5, -8), "crew of two, low behind the bow"), ((-4.5, 2.4, 13.3), "behind the armour the engines are bare")], view=(-38, 22))
