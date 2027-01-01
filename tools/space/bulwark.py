"""The raiders' heavy ship, 33 m: a broad flat wedge that is armour from ahead. A shell as thick as a fist is wide lies over a dark hull, held by brackets, with a gap below it one can look into; at its bow it is thicker. It ends behind the
shoulders. What is behind that is two bare engines under a roof each, a smaller one between them, and behind the seat an open trench with all that feeds them: get behind it. A crew of two.
  blender --background --factory-startup --python tools/space/bulwark.py -- assets/models/space
writes bulwark.gltf and .bin: `bulwark`, `bulwark_fire` in its engines, `bulwark_glass`, `bulwark_cabin` with its crew, and its doors. Every weapon lies level in the hull, in a compartment of its own: a gun in each shoulder, a laser in the
belly below each, missiles in six tubes at the left, under two flaps with three lids each. Where these are stands once more in mounts.cpp. Lamps: assets/game/hulls/lamps.txt. Metres, nose along -z. Engines at (+-4.55, 0.30, 15.4) and (0, -0.35, 13.0).
Its shape is that of docs/superpowers/research/ships/drawn/bulwark-a.jpg, which Philipp chose on 2027-01-01: "Yes, that's the right direction. [...] But it needs to be much higher quality and polish for the actual game"."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hull_kit import *
from detail import Skin, antenna, grip, lens, plane_of, ram, round_, within
from facets import hole, rim
from fittings import *
from joints import bolt
from shapes import copy
import cabin
import plated
import skin
import surface

begin()
SOFT[0] = True
BONE, SOOT, RED_, BLACK = ((0.245, 0.228, 0.195), 0.42, 0.25), ((0.046, 0.046, 0.047), 0.46, 0.25), ((0.225, 0.026, 0.014), 0.44, 0.2), ((0.022, 0.022, 0.023), 0.50, 0.2)
WHAT = stuffs(BONE[0], SOOT[0], (0.060, 0.060, 0.062), **{SEAM: ("seam", (0.05, 0.05, 0.05), 0, 1.0, "lacquer", 5.0, None), "copper": ("copper", (0.42, 0.20, 0.10), 1, 0.42, None, 1, None), **cabin.STUFFS})
WHAT[LAMP] = ("lamp", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (1.0, 0.70, 0.40, 50.0))
WHAT[MACHINE] = ("machinery", (0.110, 0.105, 0.098), 0.7, 0.9, "sheet", 1.6, None)
WHAT["bay"] = ("bay", (0.040, 0.040, 0.040), 0, 0.8, "sheet", 2.0, None)
WHAT[FIRE] = ("fire", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (1.0, 0.40, 0.11, 26.0))
EMBER = (7.6, 5.2, 3.0)
IRON = "bay"                                                                                                             # small things that carry others: a tile, and no place on the sheet of its own
right, middle, lamps = [], [], []
two = lambda made: [q for a in made for q in (a, mirrored(a))]
T = lambda *p: Matrix.Translation(p)


def over_ship(points, lo=-20, hi=20, what=SHELL):
    """A wall that stands over these places (x, z), to cut with."""
    return loft([[(x, y, z) for x, z in points] for y in (lo, hi)], what)


def edged(t, width, least=8.0, segments=2, of=None):
    """Its outer edges rounded, but not those it has to its own inside. of: only edges of faces made of this."""
    b = bmesh.new()
    b.from_mesh(t.data)
    bmesh.ops.remove_doubles(b, verts=b.verts, dist=1e-4)
    bmesh.ops.dissolve_limit(b, angle_limit=0.004, verts=b.verts, edges=b.edges, delimit={"MATERIAL"})
    b.normal_update()
    inner, own = NUMBER["bay"], NUMBER[of] if of else None
    rounded_creases(b, width, least, segments, lambda e: e.is_convex and all(f.material_index != inner for f in e.link_faces) and (of is None or any(f.material_index == own for f in e.link_faces)))
    b.to_mesh(t.data)
    b.free()
    return t


# ---- the hull, three times: the armour outside, the armour inside, and what is below. In a cross-section the shoulder falls everywhere by the same angle, and so does the slope below, so every one of its faces is flat
SHOULDER, UNDER, ARMOUR, ROOM = 0.4014, 0.477, 0.42, 0.13            # how steep these two are; how far out the armour is; how much air there is below it
#        z      half of its crest, its height, half its width, half of its keel, and how low that is
ROWS = ((-17.0, 2.6, 0.90, 5.2, 3.6, -1.75), (-13.2, 3.3, 2.50, 9.0, 5.6, -2.85), (-7.0, 3.5, 3.50, 10.6, 6.2, -3.35), (0.5, 2.9, 3.45, 9.2, 5.0, -3.25), (8.0, 2.3, 2.90, 6.5, 3.4, -2.60))


def hull_at(out, front, paint):
    made = []
    for i, (z, a, top, w, c, low) in enumerate(ROWS):
        x = w + 0.75 * out
        made.append((front if i == 0 else z, [(0, top + out), (a, top + out), (x, top + out - SHOULDER * (x - a)), (x, low - out + UNDER * (x - c)), (c, low - out), (0, low - out)]))
    b = cage(made)
    painted_faces(b, paint)
    return thing(b)


def cheeks(back, what=SHELL):
    """The bow is cut back to both sides; `back`: so far behind the face of the armour."""
    a, e = Vector((3.3, -17.6)), Vector((9.5, -13.0))
    way = (e - a).normalized()
    a, e = (p + back * Vector((-way.y, way.x)) for p in (a - 4 * way, e + 9 * way))
    return [over_ship([(s * a.x, a.y), (s * e.x, e.y), (s * 30, -30), (s * a.x, -30)], what=what) for s in (1, -1)]


STERN = [(-20, 4.6), (-6.5, 4.6), (-3.4, 1.4), (3.4, 1.4), (6.5, 4.6), (20, 4.6), (20, 12), (-20, 12)]                  # the armour ends there
OPEN = [(-1.75, -5.6), (1.75, -5.6), (2.3, -4.4), (2.3, 3), (-2.3, 3), (-2.3, -4.4)]                                      # and is open there, behind the seat
NOTCH = [(-1.5, -20), (1.5, -20), (2.3, -14.6), (1.6, -13.3), (-1.6, -13.3), (-2.3, -14.6)]                                # and there, in its bow
dark_below = lambda k, m, n: LOWER if n.y < -0.3 else SHELL
SLAB = 0.24                                                                                                              # the face of the bow lies so far behind its outline, and thick slabs lie on it
shell_ = hull_at(ARMOUR, -17.55 + SLAB, dark_below)
cut(shell_, over_ship(STERN))
cut(shell_, over_ship(OPEN, 1.0))
cut(shell_, over_ship(NOTCH, -1.35))
for t in cheeks(SLAB):
    cut(shell_, t)
whole_shell = copy(shell_)
inside = hull_at(ROOM, -16.95, "bay")
for t in cheeks(0.60, "bay"):
    cut(inside, t)
cut(shell_, inside)
edged(shell_, 0.055)
# one joint across it, so that it may bend: wide where it works, and then only a line as far as the seat
for s in (1, -1):
    gap = [(s * 30, -1.27), (s * 7.4, -5.30), (s * 7.4, -5.37), (s * 1.2, -6.474), (s * 1.2, -6.514), (s * 7.4, -5.41), (s * 7.4, -5.44), (s * 30, -1.41)]
    cut(shell_, over_ship(gap, -1.50, what=SEAM))
edged(shell_, 0.022, 20, 2, SEAM)
tagged(shell_, "shell")


def slab(x0, x1, z, inset=0.10):
    """One plate on the face of the bow between two places across the ship: as thick as a hand is long, its edges cut, with large bolts. It follows the outline of the face. z: where that is, for each x."""
    high, across = face_heights(z), np.linspace(x0, x1, 49)
    def line(k):                                                            # its lower or upper edge, with a corner only where the hull has one
        y = [high(float(x))[k] + (inset if k == 0 else -inset) for x in across]
        keep = [0, *(i for i in range(1, 48) if abs(y[i - 1] - 2 * y[i] + y[i + 1]) > 1.5e-3), 48]
        return [Vector((float(across[i]), y[i], z(float(across[i])))) for i in keep]
    ring = line(0) + line(1)[::-1]
    way = (ring[-1] - ring[0]).cross(ring[len(line(0)) - 1] - ring[0]).normalized()
    out = way if way.z < 0 else -way                                        # ahead
    middle_ = sum(ring, Vector()) / len(ring)
    def at(d, by):
        q = []
        for a, p, e in zip(ring[-1:] + ring[:-1], ring, ring[1:] + ring[:1]):
            u, w = (p - a).normalized().cross(out), (e - p).normalized().cross(out)
            m = u + w
            m = m * (by / max(m.dot(u), 0.4))
            q.append(tuple(p + (m if m.dot(middle_ - p) > 0 else -m) - d * out))
        return q
    t = loft([at(SLAB + 0.03, 0.0), at(0.080, 0.0), at(0.0, 0.080)], SHELL)
    b = bmesh.new()
    b.from_mesh(t.data)
    rounded_creases(b, 0.016, 20, 2)
    b.to_mesh(t.data)
    b.free()
    bolts, left = [], 0.35
    for a, e in zip(ring, ring[1:] + ring[:1]):
        long_, k = (e - a).length, left
        while k < long_:
            p = a.lerp(e, k / long_)
            bolts.append(bolt(p + 0.22 * ((e - a).normalized().cross(out) * (1 if (e - a).normalized().cross(out).dot(middle_ - p) > 0 else -1)), out, 0.058))
            k += 0.95
        left = max(0.25, k - long_)
    return [tagged(t, "slab"), *bolts]


def face_heights(z):
    """From where to where the face of the bow reaches at a place z of its outline."""
    def of(x):
        r = [[*q] for q in ROWS]
        r[0][0] = -17.55
        top, a, c, low = (float(np.interp(z(x), [q[0] for q in r], [q[i] for q in r])) for i in (2, 1, 4, 5))
        return low - ARMOUR + UNDER * max(0.0, x - c), top + ARMOUR - SHOULDER * max(0.0, x - a)
    return of


CHEEK = lambda x: -17.6 + (x - 3.3) * 4.6 / 6.2
for x0, x1, z in ((1.62, 3.24, lambda x: -17.55), (3.38, 6.27, CHEEK), (6.37, 9.20, CHEEK)):
    middle += two(slab(x0, x1, z))                                          # a picture for each side: no two of them have been hit in the same places

core = hull_at(0.0, -16.82, LOWER)
for t in cheeks(0.74, "bay"):
    cut(core, t)
whole_core = copy(core)
FLOOR = lambda z: float(np.interp(z, [-4.2, 8.6], [2.62, 1.95]))                                                         # of the trench behind the seat
TRENCH = 2.0
trench = loft([[(x, y, z) for x, y in ((-TRENCH, FLOOR(z)), (TRENCH, FLOOR(z)), (TRENCH, 9), (-TRENCH, 9))] for z in (-4.2, 8.6)], "bay")
RECESS = (1.22, -1.06, 0.42, 1.05)                                                                                       # in the bow, for what sees: half its width, from, to, how deep
recess = box((0, (RECESS[1] + RECESS[2]) / 2, -16.82), (2 * RECESS[0], RECESS[2] - RECESS[1], 2 * RECESS[3]), "bay")

# ---- the seat: a house with flat panes, low behind the notch
#        z      the edge of its roof (x, y), the edge below that, its foot
C = ((-10.6, 0.86, 3.55, 1.28), (-8.9, 0.95, 4.75, 1.55), (-7.2, 1.00, 5.05, 1.65), (-4.4, 1.00, 4.55, 1.55))
SIDE, WALL = 1.3333, 6.75                                                                                                # how steep its sides are, above and below
def house_at(in_, z0, z1, stuff, foot=2.6):
    made = []
    for z, a, top, x in C:
        a, x, top = a - 0.55 * in_, x - in_, top - in_
        y = top - SIDE * (x - a)
        made.append((z, [(0, top), (a, top), (x, y), (x + (y - foot) / WALL, foot), (0, foot)]))
    b = cage(made)
    painted_faces(b, stuff)
    t = thing(b)
    for lo, hi in ((-30, z0), (z1, 30)):
        if hi > C[0][0] and lo < C[-1][0]:
            cut(t, box((0, 0, (lo + hi) / 2), (20, 30, hi - lo), stuff if isinstance(stuff, str) else SHELL))
    return t
house = house_at(0, -30, 30, lambda k, m, n: SHADE if m.z < -7.25 else SHELL)
whole_house = copy(house)
ROOM_AFT = -7.16
cut(house, house_at(0.11, -10.44, ROOM_AFT, "bay", 2.4))
edged(house, 0.030)
corner = lambda i, k: [Vector((x, y, C[i][0])) for x, y in ((0, C[i][2]), (C[i][1], C[i][2]), (C[i][3], C[i][2] - SIDE * (C[i][3] - C[i][1])))][k]
panes, glass = [], []
for i in (0, 1):
    for k, by in ((0, (0.085, 0.085, 0.085, 0.060)), (1, (0.085, 0.10, 0.085, 0.085))):
        c = [corner(i, k), corner(i, k + 1), corner(i + 1, k + 1), corner(i + 1, k)]
        n = (c[1] - c[0]).cross(c[2] - c[0]).normalized()
        n = n if n.y > 0 else -n
        m, p = plane_of(c, n, 0.0)
        q = within(p, 0.085)
        if k == 0:                                                                                                       # the bar between the two front panes is thinner
            q = [(x - (0.035 if x < 0 else 0), z) for x, z in q]
        for s in (1, -1):
            f_ = Matrix.Diagonal((s, 1, 1, 1)) @ m
            g = lambda y, by=0.0: [f_ @ Vector((x, y, z)) for x, z in (within(q, by) if by else q)]
            cut(house, loft([g(-0.35), g(0.35)], DARK))
            v = g(-0.050, -0.0)
            pane = body([tuple(e) for e in v], [tuple(range(len(v)))], GLASS, outward=False)
            if pane.data.polygons[0].normal.dot(Vector((s * n.x, n.y, n.z))) < 0:
                pane.data.flip_normals()
            glass.append(pane)
        middle += [moved(t, e) for e in (Matrix(), Matrix.Scale(-1, 4, (1, 0, 0))) for t in [lip(m, round_(q), 0.030, 0.008, STEEL)]]
tagged(house, "house")
# what it stands in: a kerb on the armour all around it
KERB = []
for z, grow in ((-10.86, 0.02), (-8.9, 0.0), (-7.0, 0.0), (-4.55, 0.0)):
    top = float(np.interp(z, [r[0] for r in ROWS], [r[2] for r in ROWS])) + ARMOUR
    x = float(np.interp(z, [c[0] for c in C], [(lambda yy: c[1] + (c[2] - yy) / SIDE if c[2] - SIDE * (c[3] - c[1]) < yy else c[3] + (c[2] - SIDE * (c[3] - c[1]) - yy) / WALL)(float(np.interp(c[0], [r[0] for r in ROWS], [r[2] for r in ROWS])) + ARMOUR) for c in C])) + 0.11 + grow
    KERB.append((z, [(0, top + 0.10), (x - 0.05, top + 0.10), (x, top + 0.04), (x, top - 0.35), (0, top - 0.35)]))
b = cage(KERB)
painted_faces(b, SHADE)
rounded_creases(b, 0.022, 20, 2)
kerb = tagged(thing(b), "kerb")
tub = loft([[(x, y, z) for x, y in ((-w, lo), (w, lo), (w, 4.4), (-w, 4.4))] for z, w, lo in ((-10.25, 1.18, 3.10), (-8.9, 1.34, 3.10), (ROOM_AFT - 0.02, 1.42, 3.10))], "bay")

# ---- an engine at each side: a block that grows out of the hull, its roof of armour, and what is bare behind
X, Y, EW, EH, EC = 4.55, 0.30, 2.95, 2.30, 1.265
LEAN = -0.45 / 2.30                                                                                                      # its mouth looks up a little
octagon = lambda k, dy=0.0: [(X + k * a, Y + dy + k * q) for a, q in chamfered(EW, EH, EC)]
def block_at(grow=0.0, stuff=SHADE, end=12.35):
    return shell([(z, [(X + (k + grow) * a, Y + dy + (k + grow) * q) for a, q in chamfered(EW, EH, EC)]) for z, k, dy in ((3.0, 0.62, -0.18), (6.3, 0.97, -0.05), (8.4, 1.0, 0), (end, 0.965, 0))], stuff, 30, 0)
block = edged(block_at(), 0.050)
tagged(block, "block")
TOP_, OUT_, LOW_, RT = EH + 0.44, EW + 0.36, 0.12 * EH, 0.32
ROOF = [(-0.50 * EW, TOP_), (0.50 * EW, TOP_), (OUT_, 0.52 * EH), (OUT_, LOW_), (OUT_ - RT, LOW_), (OUT_ - RT, 0.455 * EH), (0.44 * EW, TOP_ - RT), (-0.44 * EW, TOP_ - RT), (-0.30 - 0.62 * EW, 0.66 * EH), (-0.60 - 0.62 * EW, 0.80 * EH)]
roof = loft([[(X + a * k, Y + dy + c * k, z) for a, c in ROOF] for z, k, dy in ((5.75, 0.84, -0.02), (7.5, 1.0, 0), (14.0, 0.985, 0))], SHELL)
cut(roof, loft([[(x, y, z) for z, y in ((11.45, 9), (18, 9), (18, -9), (13.9, -9))] for x in (-20, 20)], SHELL))
whole_roof = copy(roof)
for q in roof.data.polygons:                                                # its inside
    if Vector((q.center.x - X, q.center.y - Y, 0)).normalized().dot(q.normal) < -0.5:
        q.material_index = NUMBER[IRON]
edged(roof, 0.050)
tagged(roof, "roof")

# ---------------------------------------------------------------- the compartments: where each lies on the skin, how wide, long and deep
def lying(m, out=0.004):
    y = Vector(m.col[1][:3])
    return frame_at(m.translation + out * y, y, (1 if y.y > 0 else -1, 0, 0))
plain = Skin([whole_shell])
GW, GL, GD, LW, LL, LD, TW, TL = 1.10, 4.45, 1.00, 1.10, 2.75, 1.05, 1.56, 2.24
GUNS, LASERS, TUBES = lying(plain.down(6.60, -9.42)), lying(plain.up(4.75, -9.10)), lying(plain.down(5.50, -2.55))
MIRROR = Matrix.Scale(-1, 4, (1, 0, 0))
mirror_of = lambda m: frame_at(MIRROR @ m.translation, MIRROR.to_3x3() @ Vector(m.col[1][:3]), (1 if m.col[1][1] > 0 else -1, 0, 0))


def tray(m, w, l, deep, top=-0.17):
    """What a weapon lies in: walls and a floor, from below the armour down into the hull."""
    t = box((0, (top - deep - 0.05) / 2, 0), (w + 0.10, deep + 0.05 + top, l + 0.10), "bay")
    return moved(cut(t, box((0, 0, 0), (w, 2 * deep, l), "bay")), m)


# ---------------------------------------------------------------- what sits in its skin
f = Fitted(shell=shell_, core=core, block=block, roof=roof)
on = f.skin
side = lambda where, y, z: on[where].hit((20, y, z), (-1, 0, 0), (0, 0, 1))
f.sink("shell", slots(side("shell", -0.30, -9.6), 2, 0.16, 1.9, 0.42, 0.13, 0.0))
f.sink("shell", jets(on["shell"].down(8.62, -12.0), 0.85)), f.sink("shell", jets(on["shell"].down(4.45, -14.3), 0.70)), f.sink("shell", louvres(on["shell"].down(8.45, -6.24), 1.05, 1.28, 0.125, 0.18, 0.6, fin=MACHINE))
f.sink("shell", jets(on["shell"].up(7.9, -11.6), 0.80)), f.sink("shell", louvres(on["shell"].up(3.1, -5.35), 1.5, 2.2, 0.125, 0.19, 0.6, fin=MACHINE)), f.sink("shell", slots(on["shell"].up(8.1, -3.0), 3, 0.15, 1.8, 0.38, 0.13, 0.0))
f.sink("roof", louvres(on["roof"].down(X, 9.35), 1.45, 2.2, 0.125, 0.19, 0.6, fin=MACHINE))
f.sink("block", jets(side("block", -0.09, 9.9), 0.80)), f.sink("block", louvres(on["block"].up(X, 9.7), 1.9, 2.2, 0.125, 0.19, 0.6, fin=MACHINE)), f.sink("block", workings(on["block"].up(X, 11.55), 1.6, 0.85, 0.30, 8))
f.sink("block", slots(side("block", -0.09, 7.55), 2, 0.14, 1.7, 0.36, 0.12, 0.0))
for where, x, z, below, strong in (("shell", 4.40, -11.9, False, 1.0), ("shell", 8.0, -3.4, False, 1.1), ("shell", 2.9, -15.6, False, 0.9), ("roof", X + 2.35, 7.9, False, 1.1), ("roof", X - 0.9, 11.15, False, 0.9),
                                   ("shell", 2.6, -13.0, True, 1.0), ("shell", 5.6, -5.0, True, 1.1), ("shell", 1.4, 0.4, True, 1.0), ("block", X + 0.9, 8.3, True, 1.0)):
    f.lamp(where, x, z, below, strong, EMBER)


def lidded(m, w, l, stuff=LOWER, split=True, c=0.14):
    """A flap that stays shut, such as those before its feet: level with the hull, in a thin rim, with its hinges."""
    p = outline(w, l, c)
    out = [lip(m, p, 0.045, 0.012, SHADE), tagged(moved(loft([[(x * k, y, z * k) for x, z in p] for y, k in ((-0.12, 0.985), (-0.012, 0.985), (0.0, 0.975))], stuff), m), "flap")]
    if split:
        out.append(moved(box((0, 0.001, 0), (0.022, 0.006, l - 0.16), DARK), m))
    out += [moved(box((s * (w / 2 - 0.07), 0.006, z * l), (0.10, 0.022, 0.26), STEEL, 0.006), m) for s in ((1, -1) if split else (1,)) for z in (-0.32, 0.0, 0.32)]
    return [well(m, p, 0.16)], out


f.sink("shell", lidded(on["shell"].up(3.6, -0.5), 1.6, 3.6))
only = [lidded(plain.up(0.001, -11.4), 1.5, 3.2)]                       # in the middle: one of a kind, its hole is its own mirror image
middle += only[0][1]
# the crew's own door at the right, missiles at the left: both in an opening of the same size, so that the sides of the armour stay alike
p = outline(TW, TL, 0.14)
opening = well(TUBES, p, 0.60, over=0.4)
right.append(lip(TUBES, p, 0.050, 0.010, SHADE))

# ---- between armour and hull: brackets, wherever one can see them
def bracket(m, l=0.46, w=0.20, high=ARMOUR - 0.06):
    """m: on the inner hull, y out of it, z to where the armour is open."""
    return [moved(box((0, high / 2 - 0.03, -l / 2 + 0.16), (w, high, l), IRON, 0.02), m), moved(box((0, 0.02, 0.14), (w + 0.16, 0.06, 0.34), IRON, 0.015), m)] + [moved(bolt(Vector((x, 0.05, 0.22)), Vector((0, 1, 0)), 0.036), m) for x in (-0.13, 0.13)]


hull_skin = Skin([whole_core])
for x in (4.1, 5.7, 7.3, 8.5):                                                                                          # along its hind edge, above
    z = float(np.interp(x, [3.4, 6.5, 20], [1.4, 4.6, 4.6]))
    if x < float(np.interp(z, [r[0] for r in ROWS], [r[3] for r in ROWS])) - 0.3:
        right += bracket(hull_skin.down(x, z - 0.10, (-0.72, 0, 0.70) if x < 6.5 else (0, 0, 1)))
for x in (1.2, 3.4, 5.4):
    right += bracket(hull_skin.up(x, 4.5))
right += bracket(hull_skin.hit((20, 0.1, 4.5), (-1, 0, 0), (0, 0, 1)))
for z in (-3.5, -1.7, 0.2):                                                                                              # along the trench
    right += bracket(hull_skin.down(2.36, z, (-1, 0, 0)), 0.40)
for x, z, way in ((1.66, -16.3, (-1, 0, 0.2)), (2.02, -14.9, (-1, 0, 0.2)), (0.9, -13.42, (0, 0, -1))):                # around the notch
    right += bracket(hull_skin.down(x, z, way), 0.40, 0.18)

# ---------------------------------------------------------------- in the notch: a row of eyes behind a brow, lamps, and above them where air comes in
Z = -16.82
middle += [box((0, RECESS[1] + 0.05, Z + 0.50), (2.40, 0.10, 1.0), IRON, 0.02), box((0, RECESS[2] - 0.04, Z + 0.50), (2.40, 0.08, 1.0), IRON, 0.02), box((0, -0.32, Z + 0.96), (2.40, 1.40, 0.08), IRON, 0.01)]
for x, y, r in ((-0.74, -0.10, 0.235), (0.02, -0.44, 0.20), (0.74, -0.10, 0.235)):
    middle += lens(T(x, y, Z + 0.34) @ Matrix.Rotation(-math.pi / 2, 4, "X"), r)
    middle += [lathe([(0, 0.0), (1.28 * r, 0.0), (1.50 * r, 0.06), (1.50 * r, 0.44), (1.2 * r, 0.50), (0, 0.50)], 28, (x, y, Z + 0.34), MACHINE), box((x, y, Z + 0.88), (2.6 * r, 2.2 * r, 0.20), IRON, 0.03)]
for s in (1, -1):
    middle += [box((s * 0.74, -0.70, Z + 0.30), (0.56, 0.20, 0.12), LAMP, 0.03), box((s * 0.74, -0.70, Z + 0.44), (0.66, 0.30, 0.24), STEEL, 0.03)] + [box((s * 0.74, -0.70 + y, Z + 0.235), (0.60, 0.016, 0.10), STEEL) for y in (-0.05, 0.05)]
    lamps.append(((s * 0.74, -0.70, Z - 0.05), (0, -0.16, -1), 40, (4.6, 3.3, 2.0)))
    middle += [pipe([(s * 1.06, 0.34, Z + 0.95), (s * 1.06, 0.24, Z + 0.42), (s * 1.06, -0.30, Z + 0.30), (s * 1.06, -0.52, Z + 0.52), (s * 1.02, -0.66, Z + 0.56)], 0.034, "copper", 10)]
f.sink("core", louvres(on["core"].down(0.64, -14.75), 0.92, 1.30, 0.120, 0.18, 0.6))
right += grip(on["core"].down(0.62, -16.10), 0.40, 0.07)

# ---------------------------------------------------------------- behind the seat: all that feeds the engines, from the wall of the cabin to the stern
def clamp(at, r, stuff=IRON):
    """What holds a pipe down: a foot, and a strap over it."""
    x, y, z = at
    return [box((x, y - r - 0.03, z), (2 * r + 0.16, 0.06, 0.12), stuff, 0.012), lathe([(r + 0.002, -0.045), (r + 0.022, -0.045), (r + 0.022, 0.045), (r + 0.002, 0.045)], 20, (x, y, z), STEEL)]
def flange(at, r, way=(0, 0, 1)):
    """A joint of two pipes, with its bolts."""
    m = T(*at) @ Vector(way).to_track_quat("Z", "Y").to_matrix().to_4x4()
    return [moved(lathe([(0, -0.07), (r + 0.07, -0.07), (r + 0.07, -0.008), (r + 0.055, -0.008), (r + 0.055, 0.008), (r + 0.07, 0.008), (r + 0.07, 0.07), (0, 0.07)], 24, (0, 0, 0), STEEL), m)] + [moved(box(((r + 0.045) * math.cos(a), (r + 0.045) * math.sin(a), 0), (0.030, 0.030, 0.18), DARK, 0.004), m) for a in np.linspace(0, 2 * math.pi, 8, endpoint=False)]
def bottle(at, r, l, stuff=MACHINE):
    """A tank for what is under pressure: round ends, two straps, a valve."""
    x, y, z = at
    out = [lathe([(0, 0), (0.50 * r, 0.05 * r), (0.82 * r, 0.22 * r), (r, 0.60 * r), (r, l - 0.60 * r), (0.82 * r, l - 0.22 * r), (0.50 * r, l - 0.05 * r), (0, l)], 28, at, stuff)]
    for k in (0.24, 0.76):
        out += [lathe([(r - 0.01, k * l - 0.06), (r + 0.022, k * l - 0.06), (r + 0.022, k * l + 0.06), (r - 0.01, k * l + 0.06)], 28, at, STEEL), box((x, y - r - 0.05, z + k * l), (1.3 * r, 0.20, 0.16), IRON, 0.02)]
    return out + [lathe([(0, l - 0.02), (0.10, l - 0.02), (0.10, l + 0.10), (0.065, l + 0.12), (0.065, l + 0.24), (0, l + 0.24)], 16, at, STEEL), box((x, y + 0.11, z + l + 0.05), (0.05, 0.14, 0.05), "copper", 0.008)]
fl = FLOOR
middle += [box((0, 3.06, -4.17), (3.98, 0.94, 0.10), IRON, 0.02)]                                                      # the wall of the cabin
middle += [loft([[(x, y, z) for x, y in ((-1.96, fl(z) - 0.02), (1.96, fl(z) - 0.02), (1.96, fl(z) + 0.05), (-1.96, fl(z) + 0.05))] for z in (-4.15, 8.04)], IRON)]
middle += [box((0, fl(z) + 0.06, z), (3.96, 0.10, 0.12), IRON, 0.02) for z in np.arange(-3.6, 8.0, 1.15)]                 # ribs on its floor
# in its middle the reactor's line: an eight-sided duct from the wall to a pump, and from that one large pipe to each engine
DY = lambda z: fl(z) + 0.52
middle.append(loft([[(a, DY(z) + q, z) for a, q in chamfered(0.36, 0.30, 0.11)] for z in (-4.14, -0.45)], MACHINE))
middle += [loft([[(a, DY(z + e) + q, z + e) for a, q in chamfered(0.42, 0.36, 0.13)] for e in (-0.06, 0.06)], STEEL) for z in (-4.02, -3.1, -2.2, -1.3, -0.5)]
middle += [box((0, DY(0.35) - 0.02, 0.35), (1.18, 0.84, 1.55), IRON, 0.07), box((0, DY(0.35) + 0.42, 0.35), (0.86, 0.06, 1.20), MACHINE, 0.03)]
middle += [moved(lathe([(0, 0), (0.36, 0), (0.36, 0.06), (0.30, 0.07), (0.30, 0.20), (0.24, 0.25), (0.10, 0.25), (0.10, 0.31), (0, 0.31)], 32, (0, 0, 0), STEEL), T(0, DY(0.35) + 0.44, 0.35) @ Matrix.Rotation(-math.pi / 2, 4, "X"))]
middle += [box((0.30 * math.cos(a), DY(0.35) + 0.50, 0.35 + 0.30 * math.sin(a)), (0.045, 0.07, 0.045), DARK, 0.006) for a in np.linspace(0, 2 * math.pi, 10, endpoint=False)]
# Whatever leaves the trench goes into the block beside it, through a flange in the face that looks up and inwards: nothing ends in the open.
INWARD = Vector((1, -1, 0)).normalized()
def into_block(line, x, z, r, stuff, sides=14):
    """A pipe along this line, and then square into that face at (x, z)."""
    at = Vector((x, Y + EH - (X - EW + EC - x), z))
    return [pipe([*line, tuple(at - (2.2 * r + 0.16) * INWARD), tuple(at + 0.35 * INWARD)], r, stuff, sides), *flange(tuple(at - 0.05 * INWARD), r, INWARD)]
MAIN = [(0.34, DY(1.1), 1.05), (0.34, DY(2.2), 2.2), (0.44, DY(4.0), 4.0), (0.52, DY(6.8), 6.8), (0.60, fl(8.2) + 0.46, 8.25), (0.98, fl(8.2) + 0.40, 9.10)]
right += into_block(MAIN, 1.85, 9.42, 0.19, STEEL, 20)
right += flange(MAIN[1], 0.19, (0.06, -0.05, 1)) + flange((0.50, DY(6.1), 6.1), 0.19, (0.03, -0.05, 1))
right += clamp((0.40, DY(3.2), 3.2), 0.19) + clamp((0.475, DY(5.0), 5.0), 0.19)
# at both sides first a tank, then what cools it, and along the walls thin lines
BX = 1.16
right += bottle((BX, fl(-2.6) + 0.52, -3.72), 0.37, 2.45)
right.append(pipe([(BX, fl(-1.2) + 0.49, -1.06), (BX, fl(-0.6) + 0.49, -0.62), (0.90, DY(0.0), -0.12), (0.56, DY(0.1), 0.10)], 0.062, STEEL, 12))
for z0, l in ((1.50, 2.3), (4.45, 2.3)):                                                                                # combs over two pipes: what is hot gives it off here
    c = lambda z: fl(z) + 0.42
    right += [box((1.26, c(z), z), (0.84, 0.50, 0.022), MACHINE) for z in np.arange(z0, z0 + l, 0.085)]
    right += [box((1.26 + s * 0.40, c(z0 + l / 2), z0 + l / 2 - 0.03), (0.035, 0.56, l + 0.08), IRON, 0.008, Matrix.Rotation(0.052, 3, "X")) for s in (1, -1)]
for dx, z in ((0.18, 8.56), (-0.18, 8.90)):
    right += into_block([(1.26 + dx, fl(0.9) + 0.30, 0.55), (1.26 + dx, fl(1.2) + 0.42, 1.20), (1.26 + dx, fl(6.9) + 0.42, 6.95), (1.26 + dx, fl(8.0) + 0.40, z - 0.32)], 1.79, z, 0.075, "copper")
right += [box((1.26, fl(0.5) + 0.22, 0.42), (0.74, 0.40, 0.34), IRON, 0.03)] + [box((1.26, fl(z) + 0.11, z), (0.90, 0.12, 0.10), IRON, 0.01) for z in (1.6, 3.7, 4.6, 6.7)]
WALL_X = 1.84
for dx, y, r, stuff, z in ((0.0, 0.66, 0.050, "copper", 8.46), (0.01, 0.50, 0.038, DARK, 8.31), (-0.02, 0.22, 0.065, STEEL, 8.15)):       # the lowest turns down first
    x = WALL_X + dx
    right.append(pipe([(x, fl(-4.1) + y, -4.12), (x, fl(-2.0) + y, -2.0), (x, fl(2.0) + y, 2.0), (x, fl(7.5) + y, 7.5), (x, fl(8.0) + y, z), (x, 1.2, z)], r, stuff, 10))
    right.append(lathe([(r, -0.02), (r + 0.045, -0.02), (r + 0.045, 0.07), (r, 0.07)], 16, (0, 0, 0), STEEL))
    moved(right[-1], T(x, Y + EH - (X - EW + EC - x) + 0.03, z) @ Matrix.Rotation(-math.pi / 2, 4, "X"))
right += [box((1.93, fl(z) + 0.46, z), (0.12, 0.58, 0.09), IRON, 0.01) for z in np.arange(-3.7, 7.9, 1.16)]
# four beams across it, which hold the two sides of the armour together
for z in (-3.1, -1.1, 0.95, 2.75):
    y = float(np.interp(z, [-7, 0.5, 8], [3.50, 3.45, 2.90])) + 0.17
    middle += [box((0, y, z), (4.52, 0.20, 0.30), IRON, 0.035), box((0, y + 0.10, z), (4.0, 0.03, 0.16), MACHINE, 0.008)]
    for s in (1, -1):
        middle += [box((s * 2.12, y - 0.02, z), (0.30, 0.28, 0.52), IRON, 0.03)] + [bolt(Vector((s * 2.12, y + 0.12, z + e)), Vector((0, 1, 0)), 0.036) for e in (-0.20, 0.20)]

# ---------------------------------------------------------------- what is bare: behind the roof the block ends, struts carry the mouth, and between them one sees what burns
lean = Matrix(((1, 0, 0, 0), (0, 1, 0, 0), (0, LEAN, 1, -LEAN * Y), (0, 0, 0, 1)))
def mouth(x, y, w, h, c, z0, z1, ribs, vanes, struts):
    """An engine from the end of its block at z0 to its mouth at z1. Returns what stands upright, and what leans."""
    o = lambda a, q, e=0: chamfered(a, q, c * min(a / w, q / h), x, y)
    l = z1 - z0
    ring = lambda *line: tube_of(lambda a, q, e: o(a, q), [(z, k * w, k * h, 0) for z, k in line], MACHINE)
    hot = [ring((z0 - 0.15, 0.70), (z0 + 0.18, 0.70), (z0 + 0.24, 0.76), (z0 + 0.52, 0.76), (z0 + 0.58, 0.70), (z0 + 1.1, 0.70), (z0 + 1.1, 0.60), (z0 - 0.15, 0.60))]
    hot += [tube_of(lambda a, q, e: o(a, q), [(z, k * w, k * h, 0) for z, k in ((z0 + q, 0.70), (z0 + q, 0.735), (z0 + q + 0.045, 0.735), (z0 + q + 0.045, 0.70))], "copper") for q in np.arange(0.66, 1.0, 0.10)]
    # its mouth: a collar, the outside with its frames, a lip, and back in to the throat
    line = [(z0 + 0.60, 0.46), (z0 + 0.86, 0.60), (z0 + 0.86, 0.955), (z0 + 0.92, 0.975)]
    at = lambda z: float(np.interp(z, [z0 + 0.92, z1 - 1.5, z1], [0.965, 0.945, 0.800]))
    for z in ribs:
        line += [(z, at(z)), (z + 0.02, at(z) + 0.045), (z + 0.15, at(z + 0.15) + 0.045), (z + 0.17, at(z + 0.17))]
    line += [(z1, at(z1)), (z1, at(z1) - 0.040)]
    outside = tube_of(lambda a, q, e: o(a, q), [(z, k * w, k * h, 0) for z, k in line], SHADE)
    out = [tagged(edged(outside, 0.022, 20), "mouth"), ring((z1, at(z1) - 0.040), (z1 - 0.5, 0.715), (z1 - 1.25, 0.66), (z1 - 1.9, 0.50), (z0 + 0.45, 0.46))]
    out.append(loft([[(a, q, z) for a, q in o(0.47 * w, 0.47 * h)] for z in (z0 + 0.50, z0 + 0.53)], FIRE))
    deep = z1 - 1.55
    for k in vanes:                                                                                                      # blades: thin ahead, thick in their middle, thin behind
        reach = 0.60 * w - max(0.0, abs(k) * 0.66 * h + c * 0.60 - 0.66 * h)
        out.append(loft([[(x - reach, y + k * 0.66 * h - t, z), (x + reach, y + k * 0.66 * h - t, z), (x + reach, y + k * 0.66 * h + t, z), (x - reach, y + k * 0.66 * h + t, z)] for z, t in ((deep, 0.010), (deep + 0.34, 0.038), (deep + 0.86, 0.008))], STEEL))
    for k in (-0.34, 0.34):
        out.append(loft([[(x + k * w - t, y - 0.60 * h, z), (x + k * w + t, y - 0.60 * h, z), (x + k * w + t, y + 0.60 * h, z), (x + k * w - t, y + 0.60 * h, z)] for z, t in ((deep + 0.10, 0.008), (deep + 0.40, 0.024), (deep + 0.72, 0.008))], MACHINE))
    return hot, out
def struts(x, y, w, h, c, z0, r, skip=()):
    """What carries a mouth: a strut at each corner of the block, two and two towards each other, with a foot at both ends; beside them rams that turn it."""
    out, p = [], chamfered(0.86 * w, 0.86 * h, 0.86 * c, x, y)
    for i, (a, e) in enumerate(zip(p, p[1:] + p[:1])):
        if i in skip:
            continue
        a, e = Vector((*a, 0)), Vector((*e, 0))
        far = (e - a).length
        for k0, k1 in (((0.10, 0.42), (0.90, 0.58)) if far > 1.5 else ((0.25, 0.75),)):
            q0, q1 = a.lerp(e, k0) + Vector((0, 0, z0 - 0.06)), a.lerp(e, k1) + Vector((0, 0, z0 + 0.98))
            out += [pipe([tuple(q0), tuple(q1)], r, STEEL, 12)] + [box(tuple(q), (3.2 * r, 3.2 * r, 0.16), IRON, 0.02) for q in (q0 + Vector((0, 0, 0.06)), q1 - Vector((0, 0, 0.10)))]
        if far > 1.5:
            m = a.lerp(e, 0.5)
            out += ram(tuple(m + Vector((0, 0, z0))), tuple(m + Vector((0, 0, z0 + 0.95))), 0.052)
    return out
hot, lip_ = mouth(X, Y, EW, EH, EC, 12.35, 15.42, (13.62, 14.12, 14.62), (-0.52, 0.0, 0.52), 0)
right += hot + [moved(t, lean) for t in lip_] + struts(X, Y, EW, EH, EC, 12.35, 0.062)
# plates over the end of the mouth, each with a small ram that bends it in
MX, MY, MW_, MH, MC = 0.0, -0.35, 1.45, 1.35, 0.74
mid_block = tagged(edged(shell([(z, [(MX + k * a, MY + k * q) for a, q in chamfered(MW_, MH, MC)]) for z, k in ((6.6, 0.90), (8.6, 1.0), (10.95, 0.965))], SHADE, 30, 0), 0.035), "mid")
hot, lip_ = mouth(MX, MY, MW_, MH, MC, 10.95, 13.05, (12.10, 12.45), (-0.34, 0.34), 0)
middle += hot + lip_ + struts(MX, MY, MW_, MH, MC, 10.95, 0.042) + [mid_block]
# what ties the three together and carries their push into the hull
for z in (8.75, 10.55):
    middle += [box((0, 1.34, z), (3.5, 0.26, 0.34), IRON, 0.04), box((0, 1.00, z), (0.62, 0.46, 0.30), IRON, 0.04)]
    for s in (1, -1):
        middle += [box((s * 1.66, 1.34, z), (0.26, 0.62, 0.62), IRON, 0.04)] + [bolt(Vector((s * 1.52, 1.34 + a, z + e)), Vector((-s, 0, 0)), 0.045) for a in (-0.20, 0.20) for e in (-0.20, 0.20)]
for s in (1, -1):
    middle += [pipe([(s * 1.45, 1.36, 8.95), (s * 0.15, 1.36, 10.4)], 0.07, STEEL, 12)]
    middle += ram((s * 0.9, 1.75, 7.95), (s * 1.50, 1.45, 10.5), 0.085)
right += [box((0.62 + 0.5 * k, -1.95, 8.02), (0.34, 0.34, 0.08), IRON, 0.04) for k in range(2)]
right += [box((7.33, 0.72, 12.05), (0.05, 0.10, 0.36), RED, 0.012), box((X + 2.3, -1.15, 12.25), (0.30, 0.05, 0.07), RED, 0.012)]
middle += antenna(Skin([whole_house]).down(0.55, -4.85), 0.62) + antenna(Skin([whole_house]).down(-0.55, -4.95), 0.40)
middle += [t for s in (1, -1) for z in (-6.5, -5.5) for t in grip(Skin([whole_house]).hit((s * 20, 4.30, z), (-s, 0, 0), (0, 0, 1)), 0.34, 0.06)]
m = Skin([whole_house]).down(0.0, -6.3)
middle += small_lamp(m)
at, way = lamp_of(m)
lamps.append((tuple(at), tuple(way), 62, EMBER))
lamps += f.lamps

# ---------------------------------------------------------------- who sits there, two beside each other
SEATS = 0.66
EYES = Vector((0, 4.34, -7.95))
seated = []
for s in (1, -1):
    seated += cabin.cabin(EYES + Vector((s * SEATS, -0.735, 0.115)), 0.60, 0.7, 1)
seated += bulkhead([(0, 4.90), (0.90, 4.90), (1.46, 4.10)], 3.12, ROOM_AFT - 0.06, 3.95)
seated += [box((0, 3.13, -8.7), (2.7, 0.04, 2.9), IRON), box((0, 3.42, -8.35), (0.16, 0.46, 1.5), IRON, 0.03)]
lamps += [((0, 4.72, -7.55), (0, 0, 0), 0, (1.5, 1.05, 0.62)), ((0, 4.05, -8.9), (0, -0.80, 0.60), 78, (0.34, 0.20, 0.08))]

# ---------------------------------------------------------------- the doors and what is behind them
takes("gun", CANNON, 1.12, 0.45, 0.29, GW, GL, GD), takes("laser", LASER, 1.25, 0.47, -0.05, LW, LL, LD)
parts, hangs = {}, {}
for s, n in ((1, "right"), (-1, "left")):
    for what, m, w, l, stuff in (("gun", GUNS, GW, GL, SHELL), ("laser", LASERS, LW, LL, LOWER)):
        parts[f"{what}_door_{n}"], hangs[f"{what}_door_{n}"] = leaf(w / 2, l, -s, stuff), m @ T(s * w / 2, 0, 0)
LAUNCHER = mirror_of(TUBES)
CAP, GAP = 0.64, (TW - 2 * 0.64) / 3
tube_at = [(i, k, (i - 0.5) * (CAP + GAP), (k - 1) * (CAP + GAP)) for i in range(2) for k in range(3)]
field_ = [lathe([(0.315, -0.78), (0.315, -0.11), (0.275, -0.11), (0.275, -0.74), (0, -0.74), (0, -0.78)], 32, (x, -z, 0), MACHINE) for i, k, x, z in tube_at]
field_ += [lathe([(0, -0.60), (0.20, -0.60), (0.20, -0.40), (0.15, -0.28), (0.06, -0.21), (0, -0.20)], 24, (x, -z, 0), [STEEL, STEEL, STEEL, RED if False else DARK, DARK, DARK]) for i, k, x, z in tube_at]
launcher = [moved(t, LAUNCHER @ Matrix.Rotation(-math.pi / 2, 4, "X")) for t in field_]
plate_ = box((0, -0.19, 0), (TW - 0.01, 0.06, TL - 0.01), IRON)
cut(plate_, [moved(lathe([(0, -0.1), (0.317, -0.1), (0.317, 0.1), (0, 0.1)], 32, (0, 0, 0), IRON), T(x, -0.19, z) @ Matrix.Rotation(math.pi / 2, 4, "X")) for i, k, x, z in tube_at])
launcher += [moved(t, LAUNCHER) for t in [plate_, *(box((s * (TW / 2 - 0.02), -0.20, 0), (0.035, 0.16, TL - 0.02), IRON) for s in (1, -1)), *(box((0, -0.20, s * (TL / 2 - 0.02)), (TW - 0.02, 0.16, 0.035), IRON) for s in (1, -1))]]
middle += launcher
def flap(ways):
    """Three lids on one shaft, shut; it lies along x towards ways."""
    w = TW / 2 - 0.008
    e, l = 0.17, TL / 2 - 0.015                                             # its outer corners are cut, as those of the opening are
    out = [tagged(loft([[(ways * x, y, z) for x, z in ((0.004 + e, -l), (w, -l), (w, l), (0.004 + e, l), (0.004, l - e), (0.004, -l + e))] for y in (-0.065, -0.035)], LOWER), "flap")]
    for i, k, x, z in tube_at:
        if i == 0:
            x = ways * (GAP + CAP / 2)
            out.append(tagged(moved(loft([[(a * q, y, e * q) for a, e in outline(CAP, CAP, 0.11)] for y, q in ((-0.036, 1.0), (-0.012, 1.0), (0.0, 0.975))], SHELL), T(x, 0, z)), "cap"))
            out += [box((x + ways * 0.22, 0.003, z), (0.034, 0.012, 0.18), DARK, 0.004), box((x, -0.080, z), (0.40, 0.030, 0.40), DARK, 0.010)]
    return out + [moved(lathe([(0, -0.10), (0.030, -0.10), (0.030, 0.10), (0, 0.10)], 12, (0, 0, 0), STEEL), T(ways * 0.030, -0.065, z)) for z in (-0.95, -0.36, 0.36, 0.95)]
for s, n in ((1, "right"), (-1, "left")):
    parts[f"flap_{n}"], hangs[f"flap_{n}"] = flap(-s), LAUNCHER @ T(s * TW / 2, 0, 0)
# the crew's door
HATCH = TUBES
p = outline(TW, TL, 0.14)
cover = tagged(loft([[(x * k, y, z * k) for x, z in p] for y, k in ((-0.20, 0.992), (-0.008, 0.992), (0.0, 0.986))], SHELL), "crew")
q = outline(0.95, 1.55, 0.14)
cut(cover, well(Matrix(), q, 0.10, stuff=DARK))
crew = [cover, lip(Matrix(), q, 0.040, 0.010), tagged(loft([[(x * k, y, z * k) for x, z in q] for y, k in ((-0.10, 0.985), (-0.014, 0.985), (0.0, 0.970))], SHADE), "crew")]
crew += [box((0.44, 0.008, z), (0.16, 0.030, 0.22), STEEL, 0.008) for z in (-0.48, 0.48)] + [box((-0.28, 0.004, 0.0), (0.12, 0.016, 0.34), DARK, 0.006), box((-0.28, 0.016, 0.0), (0.035, 0.022, 0.26), STEEL, 0.006)] + grip(T(-0.62, 0.0, 0.0), 0.50, 0.06)
middle += [moved(t, HATCH) for t in crew]

# ---------------------------------------------------------------- the holes
frames = [(GUNS, GW, GL, GD), (LASERS, LW, LL, LD)]
deeper = lambda m, w, l, d: hole(m, w + 0.12, l + 0.12, d + 0.12)
f.cut({"shell": [q for m, w, l, d in frames for e in [hole(m, w, l, d)] for q in (e, mirrored(e))] + [opening, mirrored(opening), copy(tub), *only[0][0]],
       "core": [q for m, w, l, d in frames for e in [deeper(m, w, l, d)] for q in (e, mirrored(e))] + [q for e in [well(TUBES, outline(TW + 0.1, TL + 0.1, 0.14), 0.90, over=0.5)] for q in (e, mirrored(e))] + [tub, trench, recess]})
cut(kerb, house_at(0.03, -30, 30, "bay", 2.0))


def seen_only(t):
    """What of the hull below the armour one never sees gets no place on the sheet."""
    b = bmesh.new()
    b.from_mesh(t.data)
    edge = lambda x: float(np.interp(abs(x), [3.4, 6.5, 20], [0.1, 3.3, 3.3]))
    for at, no in (((2.7, 0, 0), (1, 0, 0)), ((-2.7, 0, 0), (1, 0, 0)), ((0, 0, -13.0), (0, 0, 1)), ((0, 0, -6.2), (0, 0, 1)), ((0, 0, 3.3), (0, 0, 1)), ((3.4, 0, 0.1), (0.718, 0, -0.696)), ((-3.4, 0, 0.1), (-0.718, 0, -0.696))):
        bmesh.ops.bisect_plane(b, geom=[*b.verts, *b.edges, *b.faces], dist=1e-5, plane_co=at, plane_no=no)
    b.normal_update()
    for q in b.faces:
        m = q.calc_center_median()
        if q.material_index == NUMBER[LOWER] and not (m.z > edge(m.x) or abs(m.x) < 2.7 and (m.z < -13.0 or m.z > -6.2) and m.y > -1.9):
            q.material_index = NUMBER["bay"]
    b.to_mesh(t.data)
    b.free()


def under_roof(t):
    """The same for what of a block lies below its roof."""
    b = bmesh.new()
    b.from_mesh(t.data)
    for z in (6.4, 11.1):
        bmesh.ops.bisect_plane(b, geom=[*b.verts, *b.edges, *b.faces], dist=1e-5, plane_co=(0, 0, z), plane_no=(0, 0, 1))
    b.normal_update()
    for q in b.faces:
        m = q.calc_center_median()
        if q.material_index == NUMBER[SHADE] and 6.4 < m.z < 11.1 and (q.normal.y > 0.9 or q.normal.y > 0.3 and m.x > X):
            q.material_index = NUMBER[IRON]
    b.to_mesh(t.data)
    b.free()


seen_only(core), under_roof(block)
tagged(core, "core")
def in_lengths(t, at=(-15.0, -10.0, -5.0, 0.0, 5.0, 10.0)):
    """Cut across every five metres, where skin.Sheet ends its pieces: its large faces are flat from one end to the other, and split between their own long triangles they could not be laid side by side."""
    out = []
    for lo, hi in zip((None, *at), (*at, None)):
        b = bmesh.new()
        b.from_mesh(t.data)
        for z, keeps in ((lo, -1), (hi, 1)):
            if z is not None:
                bmesh.ops.bisect_plane(b, geom=[*b.verts, *b.edges, *b.faces], dist=1e-5, plane_co=(0, 0, z), plane_no=(0, 0, keeps), clear_outer=True)
        if b.faces:
            out.append(tagged(thing(b), t["tag"]))
        else:
            b.free()
    return out


right_half(shell_), right_half(core)
right += [q for t in (shell_, core, block, roof) for q in in_lengths(t)] + f.things
for m, w, l, d in frames:
    right += [*rim(m, w, l, w=0.085, high=0.010), tray(m, w, l, d)]
    right += [moved(box((e * (w / 2 - 0.022), -0.090, 0), (0.044, 0.016, l), IRON), m) for e in (1, -1)]          # a ledge below the edge of each door, or the lamps in there shine out through the slit
middle += [house, kerb]

# book-begin: bulwark-clear
# Nothing that moves may go through the ship, in, out and on the way. What the weapons do is asked by test_space.
from mathutils.bvhtree import BVHTree
def tree_of(things, m=Matrix()):
    v, q = [], []
    for t in things:
        n = len(v)
        v += [m @ p.co for p in t.data.vertices]
        q += [[n + i for i in p.vertices] for p in t.data.polygons]
    return BVHTree.FromPolygons(v, q)
around = tree_of([shell_, mirrored(shell_), house, kerb, roof, *launcher])
TURNS = {"gun_door_right": -165, "laser_door_right": -165, "flap_right": -118, "flap_left": 118}
for n, turns in TURNS.items():
    print("CLEAR", n, {share: len(tree_of(parts[n][:-4], hangs[n] @ Matrix.Rotation(math.radians(turns * share), 4, "Z")).overlap(around)) for share in (0, 0.1, 0.25, 0.5, 0.75, 1)})
for n, m, size_ in (("guns", GUNS, (GW, GL, GD)), ("lasers", LASERS, (LW, LL, LD)), ("launcher, at the left", LAUNCHER, (TW, TL))):
    print("PLACE", n, " ".join(f"{x:.4f}" for x in m.translation), "| out", " ".join(f"{x:.5f}" for x in m.col[1][:3]), "|", size_)
# book-end: bulwark-clear

# ---------------------------------------------------------------- its paint: old bone over soot, as on the Lancer, and one band of red across each shoulder. Its bow has taken what was meant for everybody behind it
COLOURS = {SHELL: BONE[:2], SHADE: SOOT[:2], LINE: RED_[:2], LOWER: ((0.050, 0.050, 0.050), 0.48), SEAM: ((0.028, 0.028, 0.028), 0.62)}
BURNT = [((X, Y, 15.0), 3.2, 0.9), ((0, -0.35, 12.9), 2.0, 0.85), ((8.62, 1.7, -12.0), 0.7, 0.35), ((4.45, 2.3, -14.3), 0.6, 0.35), ((6.6, 2.1, -11.9), 1.0, 0.45), ((7.5, -0.4, 9.9), 0.6, 0.35)]
HANDS = [(tuple(GUNS.translation), 2.0), (tuple(TUBES.translation), 1.5), ((1.9, 4.2, -6.0), 1.2), (tuple(LASERS.translation), 1.6), ((X, 3.0, 9.4), 1.4), ((1.2, 2.6, 2.0), 2.5)]


def drawn():
    d = skin.Plan()
    d.SCALE, d.WIDE, d.HIGH, d.LOW = 120.0, 12.0, 5.4, -4.0
    for view in ("right", "left"):
        for k in range(11):                                                                                               # whom it has met
            plated.lettered(d, view, "words", "I", (-2.9 + 0.17 * k + 0.12 * (k // 5), 0.10), 0.34, 0)
    return d


# book-begin: bulwark-hits
def struck(look):
    """What its bow has stopped: a dent with a rim of bare metal, and around it paint that has burnt. Only on the slabs, which have a picture for each side. Returns how black and how bare each pixel is."""
    rng = np.random.default_rng(23)
    p, on_slab = look.p, look.t.tag == "slab"
    black, bare = np.zeros(len(p), np.float32), np.zeros(len(p), np.float32)
    cloud, grain = plated.rough_noise(p * 3.1, 51, 3), plated.rough_noise(p * 26, 53, 2)
    for k in range(15):
        x = float(rng.uniform(1.9, 8.8))
        low, high = face_heights(CHEEK if x > 3.3 else lambda q: -17.55)(x)
        at = np.array((x * (1 if rng.random() < 0.5 else -1), float(rng.uniform(low + 0.3, high - 0.3)), CHEEK(x) if x > 3.3 else -17.55), np.float32)
        r = 0.15 if k in (3, 8) else float(rng.uniform(0.035, 0.075))
        w = np.flatnonzero(on_slab & (np.abs(p - at).max(axis=1) < 12 * r))
        away = np.linalg.norm(p[w] - at, axis=1)
        q = away / r * (0.80 + 0.40 * grain[w])
        look.height[w] += (-0.20 * r * np.exp(-(q / 0.75) ** 2) + 0.07 * r * np.exp(-((q - 1.10) / 0.28) ** 2)).astype(np.float32)
        burnt = np.exp(-(away / r / 3.6) ** 1.5) * (0.35 + 0.9 * cloud[w]) * (0.75 + 0.5 * grain[w])
        black[w] = np.maximum(black[w], np.clip(0.95 * burnt, 0, 0.9).astype(np.float32))
        bare[w] = np.maximum(bare[w], (0.85 * np.exp(-((q - 1.05) / 0.30) ** 2) * surface.step(0.35, 0.6, cloud[w])).astype(np.float32))
    return black, bare
# book-end: bulwark-hits


def its_paint(t):
    look = plated.Look(t)
    black, bare = struck(look)
    p, n = t.at, t.normal
    x, y, z = np.abs(p[:, 0]), p[:, 1], p[:, 2]
    is_ = {k: t.tag == k for k in ("shell", "core", "block", "roof", "house", "kerb", "flap", "cap", "crew", "door", "mid", "mouth")}
    t.tag = None                                                                # a word for each pixel takes more room than its colour
    A, X_, Y_, Z_, F = (lambda q: np.abs(q[:, 0])), (lambda q: q[:, 0]), (lambda q: q[:, 1]), (lambda q: q[:, 2]), lambda *a, **k: plated.field(*a, **{"seam": 0.0070, "calm": 0.5, "things": 0.6, "screws": 0.25, **k})
    look.taken = is_["shell"] & (np.abs(z - np.interp(x, [1.2, 7.4, 30.0], [-6.49, -5.37, -1.34])) < 0.12) & (n[:, 1] > -0.3)
    at = [r[0] for r in ROWS]
    row = lambda k: (lambda q: np.interp(q[:, 2], at, [r[k] for r in ROWS]).astype(np.float32))
    crest, wide, keel = row(1), row(3), row(4)
    up, down, flat = n[:, 1] > 0.15, n[:, 1] < -0.15, n[:, 1] > 0.965
    face = n[:, 2] < -0.5                                                       # of the bow
    big = (1.55, 4.0)                                                           # larger plates than on others: it is the thickest of them
    slant = lambda q: (A(q) - crest(q)) / (wide(q) + 0.3 - crest(q)) * 6.9
    joints = [("v", -13.2), ("v", -7.0), ("v", 0.5)]
    body_ = is_["shell"] | is_["core"]
    F(look, body_ & up & ~flat & ~face, slant, Z_, (0.0, 7.0, -17.6, 8.0), 21, big, [*joints, ("u", 3.45), ("v", -4.35), ("v", -11.95)])
    F(look, body_ & up & flat & ~face, X_, Z_, (-3.5, 3.5, -17.0, 8.0), 22, big, [*joints])
    F(look, body_ & ~up & ~down & ~face & (np.abs(n[:, 0]) > 0.6), Y_, Z_, (-1.5, 1.4, -13.2, 8.0), 23, big, [("v", -7.0), ("v", -11.0), ("v", 0.5)])
    F(look, body_ & ~up & ~down & face, Y_, A, (-1.8, 1.6, 0.0, 9.5), 24, (1.1, 3.0), [("v", 5.1), ("v", 7.3)])
    F(look, body_ & down & (n[:, 1] < -0.965), X_, Z_, (-6.3, 6.3, -17.6, 8.0), 25, big, [*joints, ("u", 0.0), ("v", -4.0)])
    F(look, body_ & down & (n[:, 1] >= -0.965), lambda q: A(q) - keel(q), Z_, (0.0, 4.8, -17.6, 8.0), 26, big, joints)
    for w, u, box_, seed in ((n[:, 1] > 0.8, lambda q: A(q) - X, (-3.0, 3.0), 31), (n[:, 1] < -0.8, lambda q: A(q) - X, (-3.0, 3.0), 32), (np.abs(n[:, 1]) <= 0.8, Y_, (-2.1, 3.1), 33)):
        F(look, is_["block"] & w, u, Z_, (*box_, 3.0, 12.4), seed, (0.9, 2.5), [("v", 8.4), ("v", 11.5)])
        F(look, is_["roof"] & w, u, Z_, (*box_, 5.7, 14.0), seed + 5, (1.1, 3.0), [("v", 7.5), ("v", 10.9)])
    F(look, is_["mouth"], lambda q: np.where(np.abs(A(q) - X) > 2.0, Y_(q), A(q) - np.where(A(q) > 1.8, X, 0)), Z_, (-3.0, 3.0, 11.0, 15.5), 45, (0.9, 2.2), things=0.0, screws=0.0)
    F(look, is_["mid"], lambda q: X_(q) + Y_(q), Z_, (-3.2, 3.2, 6.6, 11.0), 41, (0.8, 2.0))
    F(look, is_["house"] & (z > -7.25), lambda q: X_(q) + 0.9 * np.maximum(4.9 - q[:, 1], 0) * np.sign(X_(q)), Z_, (-3.0, 3.0, -7.25, -4.4), 42, (0.8, 2.0), [("u", 1.0), ("u", -1.0)])
    F(look, is_["kerb"], Y_, Z_, (3.0, 4.4, -10.9, -4.5), 43, (0.8, 1.9), things=0.0)
    F(look, is_["crew"], X_, Z_, (4.0, 7.0, -4.0, -1.0), 44, (1.2, 2.5), things=0.0)
    coat, over = plated.Coat(len(p)), plated.over
    for s, paint in COLOURS.items():
        coat.put(t.is_stuff(s), (*paint, 0.15))
    bone = t.is_stuff(SHELL)
    coat.put(bone, BONE)
    band = z - np.interp(x, [0, 4.6, 8.0, 30], [-1.05, -1.05, 2.15, 2.15])
    coat.put((bone & is_["shell"]) * over(x, 4.62) * over(band, 0) * (1 - over(band, 0.88)) * over(y, -1.38), RED_)
    colour, rough, metal, lean_ = plated.finished(look, coat.colour, coat.rough, coat.metal, np.ones(len(p), np.float32), drawn(), (0.44, 0.44), (RED_[0], RED_[0]), BURNT, HANDS, worn=1.75)
    colour, rough, metal = surface.mix(colour, surface.SOOT, black), rough + 0.25 * black, metal * (1 - black)
    colour, rough, metal = surface.mix(colour, (0.36, 0.35, 0.33), bare), rough + (0.34 - rough) * bare, metal + (1 - metal) * bare
    return colour, np.clip(rough, 0.12, 0.95), np.clip(metal, 0, 1), lean_


size = int(os.environ.get("VKPLAY_SHEET", "4096"))
whole = [*right, *(mirrored(t) for t in right), *middle]
closed = [moved(copy(t), hangs[n]) for n in ("flap_right", "flap_left") for t in parts[n]]
finish("bulwark", WHAT, whole, parts, [(GUNS, GW, GL), (LASERS, LW, LL)], ((SHELL, SHADE, LINE, LOWER, SEAM), COLOURS, its_paint, hangs), size, twins=(right, middle, None), glass=glass, lamps=lamps, inside=seated,
       solid=[whole_shell, whole_core, *two([block_at(), whole_roof]), whole_house], closed=closed)
