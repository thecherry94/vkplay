"""The smallest ship that fights, 7.4 m: one large engine under a box of armour, and beside it, not before it, a seat. Raiders come in it, three to six at once; and somebody who has just begun may own one. Two hulls that were
bolted together, a dark one below, flat plates above; what was hit has been mended with what was there. In each outer edge a compartment of its own below two doors: a laser in the edge of the box, close to what feeds it, and a gun beside the seat.
  blender --background --factory-startup --python tools/space/gnat.py -- assets/models/space
writes gnat.gltf and .bin: `gnat` in the raiders' paint and `gnat_own` in that of somebody who bought it, with their doors, `gnat_fire` in the engine, `gnat_glass`, and `gnat_cabin` with its pilot. Where things are stands once more in
mounts.cpp and cockpit.cpp; its lamps are in assets/game/hulls/lamps.txt. Philipp, 2027-01-01, about the drawing (docs/superpowers/research/ships/drawn/gnat-c.jpg): "Gnat can be the crappy starter ship or one of them. For this Gnat C is
perfect." Its two sides have nothing in common, so nothing here is mirrored. Metres, nose along -z. The engine at (-1.08, 0.08, 3.45), the seat at x = 0.84."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hull_kit import *
from detail import Skin, antenna, clipped, grip, lens, round_, screws, slab_on
from facets import door, hole, rim
from fittings import *
from shapes import beam, copy
import cabin
import plated
import skin

begin()
SOFT[0] = True
skin.NARROW[0] = 0.05
BONE, SOOT, RED_ = ((0.290, 0.254, 0.196), 0.42, 0.15), ((0.046, 0.046, 0.047), 0.48, 0.2), ((0.300, 0.034, 0.016), 0.44, 0.1)
WHAT = stuffs(BONE[0], SOOT[0], (0.060, 0.060, 0.062), **{SEAM: ("seam", (0.05, 0.05, 0.05), 0, 1.0, "lacquer", 5.0, None), "copper": ("copper", (0.42, 0.20, 0.10), 1, 0.42, None, 1, None), **cabin.STUFFS})
WHAT[LAMP] = ("lamp", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (1.0, 0.80, 0.56, 40.0))
WHAT[MACHINE] = ("machinery", (0.110, 0.105, 0.098), 0.7, 0.9, "sheet", 1.6, None)
WHAT["bay"] = ("bay", (0.040, 0.040, 0.040), 0, 0.8, "sheet", 2.0, None)
WHAT[FIRE] = ("fire", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (1.0, 0.42, 0.12, 26.0))
T = lambda *p: Matrix.Translation(p)
ship = []                                        # all that is there
SX = 0.84                                        # the middle of the seat


# ---------------------------------------------------------------- bodies out of flat plates
# book-begin: planes
def through(axis, p, q, beyond):
    """The plane along one axis (0: x, 1: y, 2: z) through two points, given by the other two coordinates in that order. It looks to the side on which `beyond` lies."""
    other = [i for i in range(3) if i != axis]
    a = Vector((0, 0, 0))
    a[other[0]], a[other[1]] = p
    n = Vector((0, 0, 0))
    n[other[0]], n[other[1]] = q[1] - p[1], p[0] - q[0]
    d = Vector((0, 0, 0))
    d[other[0]], d[other[1]] = beyond[0] - p[0], beyond[1] - p[1]
    return a, (n if n.dot(d) > 0 else -n).normalized()


def around(section, leave=()):
    """Planes along the ship through the sides of a cross-section, which runs clockwise from its top; but for those numbers."""
    return [((*p, 0), Vector((p[1] - q[1], q[0] - p[0], 0)).normalized()) for i, (p, q) in enumerate(zip(section, section[1:] + section[:1])) if i not in leave]


def solid(planes, stuff, tag="", crease=0.020, less=0.0, least=10.0):
    """What lies behind all these planes, its edges a little round; `less`: so much smaller on all sides."""
    b = bmesh.new()
    b.faces.layers.int.new("strip")
    bmesh.ops.create_cube(b, size=30)
    for at, n in planes:
        new = bmesh.ops.bisect_plane(b, geom=[*b.verts, *b.edges, *b.faces], dist=1e-5, plane_co=Vector(at) - less * Vector(n), plane_no=n, clear_outer=True)
        bmesh.ops.contextual_create(b, geom=[e for e in new["geom_cut"] if isinstance(e, bmesh.types.BMEdge)])
    bmesh.ops.recalc_face_normals(b, faces=b.faces)
    if b.calc_volume(signed=True) < 0:
        bmesh.ops.reverse_faces(b, faces=b.faces)
    painted_faces(b, stuff)
    if crease:
        rounded_creases(b, crease, least, 2, material=-1)
    return tagged(thing(b), tag)
# book-end: planes


TOP, BOTTOM = ((0, 0, 0), (0, 1, 0)), ((0, -0.40, 0), (0, -1, 0))
# the box over the engine, at the left
BOX = [(-1.72, 1.12), (-0.28, 1.12), (0.16, 0.74), (0.16, -0.40), (-2.32, -0.40), (-2.32, 0.56)]
BOX_ENDS = [through(0, (1.25, -1.35), (0.02, -2.95), (2, -4)), ((0, 0, -2.95), (0, 0, -1)), through(1, (-1.45, -3.0), (-2.5, -1.6), (-4, -4)), through(0, (1.2, 2.5), (-0.5, 2.05), (0, 5))]
# the body around the seat, lower and farther ahead, at the right
SIDE = [(0.10, 0.60), (1.34, 0.60), (2.12, 0.10), (2.12, -0.40), (0.10, -0.40)]
SIDE_ENDS = [through(0, (0.68, -1.9), (-0.06, -3.72), (2, -4)), ((0, 0, -3.72), (0, 0, -1)), through(1, (1.30, -3.75), (2.4, -1.85), (4, -5)), through(1, (0.9, 2.5), (2.4, 1.3), (4, 4)), through(0, (0.7, 2.5), (-0.5, 2.15), (0, 5))]
box_ = solid(around(BOX) + BOX_ENDS, SHELL, "box", 0.024)
side = solid(around(SIDE) + SIDE_ENDS, SHELL, "side", 0.022)
# below each of them a dark hull, somewhat narrower; where the two meet a beam holds them together
BELLY = ((1.36, -0.96), (-1.62, -1.02))
keel = solid([TOP, ((-2.16, 0, 0), (-1, 0, 0)), through(2, (-2.16, -0.50), (-1.58, -1.02), (-4, -4)), through(2, *BELLY, (0, -4)), ((0.04, 0, 0), (1, 0, 0)), ((0, 0, -2.74), (0, 0, -1)), through(0, (-0.55, -2.74), (-1.05, -2.10), (-4, -4)),
              through(1, (-1.45, -2.74), (-2.4, -1.45), (-4, -4)), ((0, 0, 2.36), (0, 0, 1)), through(1, (-1.75, 2.36), (-2.30, 1.70), (-4, 4))], LOWER, "low", 0.020)
chin = solid([TOP, ((1.96, 0, 0), (1, 0, 0)), through(2, (1.96, -0.46), (1.32, -0.96), (4, -4)), through(2, *BELLY, (0, -4)), ((0.10, 0, 0), (-1, 0, 0)), ((0, 0, -3.34), (0, 0, -1)), through(0, (-0.52, -3.34), (-1.05, -2.55), (-4, -4)),
              through(1, (1.20, -3.44), (2.3, -1.72), (4, -5)), through(1, (0.9, 2.24), (2.3, 1.12), (4, 4)), ((0, 0, 2.24), (0, 0, 1))], LOWER, "low", 0.020)
whole = [copy(t) for t in (box_, side, keel, chin)]
# plates have a thickness that one sees at their edges: from below there is a gap all around between them and the hull, and the box is open behind
def hollow(planes, y0, y1, more=(), wall=0.050):
    return solid([*planes, ((0, y1, 0), (0, 1, 0)), *more], "bay", crease=0, less=wall) if y0 is None else solid([*[(Vector(a) - wall * Vector(n), n) for a, n in planes], ((0, y1, 0), (0, 1, 0)), ((0, y0, 0), (0, -1, 0)), *more], "bay", crease=0)
gaps = {"box": [hollow(around(BOX, (3,)) + BOX_ENDS, -0.60, -0.24)], "side": [hollow(around(SIDE, (3,)) + SIDE_ENDS, -0.60, -0.24)], "low": []}
gaps["box"].append(hollow(around(BOX, (3,)) + BOX_ENDS[:3], -0.45, 9, [((0, 0, 1.72), (0, 0, -1)), ((0, 0, 5), (0, 0, 1))]))
EX, EY, EW, EH, EC = -1.08, 0.08, 1.00, 0.84, 0.40                     # the engine: its middle, half its width and height, how much of its corners is cut
round_it = octagons(EX, EY)
scoop = loft([[(x, y, z) for x, y in round_it(EW + 0.06, EH + 0.06, EC + 0.03)] for z in (1.72, 4.0)], "bay")

# ---- compartments for weapons: where each lies on the skin, how wide, long and deep
on = {"box": Skin([box_]), "side": Skin([side]), "low": Skin([keel, chin])}
HW, HL, HD, SIZE = 0.40, 1.52, 0.42, 0.40                              # both are alike; SIZE: of their doors, frames and jacks against those of a hole one metre wide
lying = lambda m: frame_at(m.translation + 0.008 * Vector(m.col[1][:3]), m.col[1][:3])
LASER, GUN = lying(on["box"].down(-2.02, -0.42)), lying(on["side"].down(1.80, -0.29))

# ---- the seat: flat panes in a frame, one large one before him
SKY = [(-3.20, 0.40, 0.235, 0.47, 0.145), (-2.18, 0.42, 1.04, 0.60, 0.50), (-1.05, 0.42, 1.13, 0.61, 0.515)]        # z, half its roof, how high that is, half its sill, how high that is
glass = cage([(z, [(0, t), (a, t), (c, low)]) for z, a, t, c, low in SKY], (True, False))
painted_faces(glass, GLASS)
glass = moved(thing(glass), T(SX, 0, 0))
hood = cage(rows_through([(-1.05, [(0, 1.16), (0.44, 1.16), (0.64, 0.50), (0.64, 0.3), (0, 0.3)]), (-0.72, [(0, 1.12), (0.44, 1.12), (0.645, 0.52), (0.645, 0.3), (0, 0.3)]), (0.42, [(0, 0.66), (0.44, 0.66), (0.64, 0.52), (0.64, 0.3), (0, 0.3)])], 9)[0])
painted_faces(hood, lambda k, m, n: SHADE if k == -1 else SHELL)
rounded_creases(hood, 0.018, 10, 2, material=-1)
hood = tagged(moved(thing(hood), T(SX, 0, 0)), "hood")
tub = loft([[(x, y, z) for x, z in ((SX - w, z0), (SX + w, z0), (SX + w, -0.60), (SX - w, -0.60))] for y, w, z0 in ((-0.46, 0.50, -3.04), (3.0, 0.50, -3.04))], "bay")
hood_hole = loft([[(x, y, z) for x, y in ((SX - 0.46, 0.2), (SX + 0.46, 0.2), (SX + 0.36, 1.06), (SX - 0.36, 1.06))] for z in (-1.3, -0.80)], "bay")
corner = lambda i, k, s: Vector((SX + s * (SKY[i][1] if k == 0 else SKY[i][3]), SKY[i][2 if k == 0 else 4], SKY[i][0]))
outwards = lambda p: (p - Vector((SX, 0.35, p.z + 0.1 if p.z > -3 else p.z + 0.8))).normalized()
def bar(a, b, w=0.050, h=0.046, stuff=SHADE):
    d = (b - a).normalized()
    return tagged(beam(a - 0.35 * w * d, b + 0.35 * w * d, outwards((a + b) / 2), w, h, stuff, 0.72), "frame")
ship += [bar(corner(i, k, s), corner(i + 1, k, s), 0.052 if k == 0 else 0.062, 0.050) for s in (1, -1) for k in (0, 1) for i in (0, 1)]
ship += [bar(corner(i, 0, s), corner(i, 1, s)) for s in (1, -1) for i in (0, 1, 2)] + [bar(corner(i, 0, -1), corner(i, 0, 1)) for i in (0, 1, 2)] + [bar(corner(0, 1, -1), corner(0, 1, 1), 0.062)]
EYES = Vector((SX, 0.795, -1.535))
HIPS = EYES - Vector((0, 0.735, -0.115))
def desk():
    """What one sees of his instruments from outside: a narrow board with three small screens, a stick, a lever, and boxes beside his knees."""
    out = [loft([[(x, y, z) for x, y in ((-0.40, 0.30), (-0.34, 0.42), (0.34, 0.42), (0.40, 0.30), (0.38, 0.02), (-0.38, 0.02))] for z in (-1.05, -0.78)], DARK)]
    for x, w, stuff in ((-0.235, 0.15, "edge"), (0.235, 0.15, "heat")):
        out += [box((x, 0.31, -0.775), (w + 0.04, 0.16, 0.02), MACHINE, 0.006)] + [box((x - 0.02 * (r % 2), 0.355 - 0.03 * r, -0.763), (w * (0.8 - 0.14 * (r % 3)), 0.010, 0.004), stuff) for r in range(4)]
    out += [lathe([(0, -0.775), (0.10, -0.775), (0.10, -0.755), (0.085, -0.755), (0.085, -0.765), (0, -0.765)][::-1], 20, (0, 0.30, 0), STEEL), lathe([(0.055, -0.762), (0.060, -0.762), (0.060, -0.758), (0.055, -0.758)][::-1], 20, (0, 0.30, 0), "edge"), box((0, 0.30, -0.760), (0.10, 0.004, 0.004), "edge")]
    for s in (1, -1):
        out += [box((s * 0.405, -0.10, -0.42), (0.15, 0.26, 0.86), LOWER, 0.016), box((s * 0.405, 0.036, -0.42), (0.12, 0.014, 0.80), MACHINE, 0.004)] + [box((s * 0.405 + 0.03 * ((i % 3) - 1), 0.050, -0.76 + 0.075 * i), (0.022, 0.016, 0.034), ("edge", DARK, STEEL, DARK, "heat", DARK)[i % 6]) for i in range(9)]
    return out + [pipe([(0.265, 0.02, -0.40), (0.262, 0.17, -0.385), (0.258, 0.25, -0.37)], 0.020, DARK, 8), pipe([(-0.300, 0.04, -0.44), (-0.290, 0.21, -0.38)], 0.016, DARK, 8), box((-0.290, 0.225, -0.38), (0.030, 0.045, 0.085), "gap", 0.010)]
seated = [moved(t, T(*HIPS)) for t in [*cabin.seat(), *cabin.pilot(), *desk()]]
seated += [moved(t, T(SX, 0, -0.90)) for t in [box((0, 0.35, 0.10), (0.92, 1.42, 0.05), "bay"), box((-0.30, 0.55, 0.03), (0.22, 0.26, 0.10), MACHINE, 0.012), box((0.29, 0.62, 0.03), (0.20, 0.18, 0.10), LOWER, 0.012), box((0.29, 0.66, -0.024), (0.12, 0.010, 0.008), "heat"), pipe([(0.13, -0.2, 0.05), (0.13, 0.62, 0.05), (0.20, 0.80, 0.05)], 0.016, "copper", 8)]]
lamps = [((SX, 1.06, -1.25), (0, 0, 0), 0, (0.62, 0.48, 0.32)), ((SX, 0.42, -2.20), (0, -0.60, 0.80), 78, (0.14, 0.12, 0.08))]


# ---------------------------------------------------------------- what sits in its skin
holes = {"box": [], "side": [], "low": [], "hood": []}
on["hood"] = Skin([hood])
def sink(where, made):
    laid(on[where], where, made)
    holes[where] += made[0]
    ship.extend(made[1])


def jet(m, s=0.34):
    """What turns it: a dish sunk into the skin with one nozzle that looks out and four small ones that look aside. Few corners, since ten of these ships may be there at once."""
    p = outline(s, s, 0.25 * s)
    inside = [lip(m, p, 0.050 * s + 0.006, 0.008), moved(loft([[(x * k, y * s, z * k) for x, z in p] for y, k in ((-0.215, 0.70), (-0.17, 0.93))], DARK), m)]
    up = Matrix.Rotation(-math.pi / 2, 4, "X")
    bell = lambda r: [(0.32 * r, 0.0), (0.52 * r, 0.35 * r), (1.0 * r, 1.45 * r), (0.90 * r, 1.45 * r), (0.34 * r, 0.30 * r), (0.0, 0.20 * r)]
    inside.append(moved(lathe(bell(0.15 * s), 16, (0, 0, -0.18 * s), STEEL), m @ up))
    for i in range(4):
        a = math.pi / 4 + i * math.pi / 2
        q = Vector((math.cos(a), 0.60, math.sin(a))).normalized().to_track_quat("Z", "Y").to_matrix().to_4x4()
        q.translation = Vector((0.25 * s * math.cos(a), -0.125 * s, 0.25 * s * math.sin(a)))
        inside.append(moved(lathe(bell(0.075 * s), 10, (0, 0, 0), STEEL), m @ q))
    return [well(m, p, 0.22 * s, narrower=0.02 * s)], inside


def lid(m, w, l, stuff=SHELL, grips=1, c=0.06):
    """A plate that one can take off, level with the skin: a gap around it, hinges, and something to pull."""
    p = outline(w, l, c)
    out = [moved(loft([[(x * (1 - 0.018 / w), y, z * (1 - 0.018 / l)) for x, z in p] for y in (-0.05, 0.0)], stuff), m)]
    out += [moved(box((s * 0.30 * w, 0.004, -l / 2 + 0.01), (0.07, 0.022, 0.05), STEEL, 0.006), m) for s in (1, -1)]
    return [well(m, p, 0.035)], out + [moved(box((0, 0.002, l / 2 - 0.07), (0.12, 0.010, 0.030), DARK), m), moved(box((0, 0.010, l / 2 - 0.07), (0.085, 0.010, 0.012), STEEL), m)][:2 * grips]


down = lambda where, x, z: on[where].down(x, z)
sink("box", louvres(down("box", -1.00, 1.42), 0.95, 0.80, 0.100, 0.15, 1.00, fin=MACHINE))
sink("box", jet(down("box", -0.95, -2.16), 0.36)), sink("side", jet(down("side", 1.73, 0.78), 0.34)), sink("low", jet(on["low"].up(0.92, -1.75), 0.34)), sink("low", jet(on["low"].up(-1.05, 0.95), 0.34))
sink("side", lid(on["side"].hit((0.60, 0.12, 9), (0, 0, -1), (0, -1, 0)), 0.74, 0.66))                              # into its hold, from behind
sink("low", louvres(on["low"].up(-1.05, -1.00), 0.80, 0.90, 0.100, 0.14, 1.00, fin=MACHINE))
# in the slope of the box that lies beside his shoulder: where one looks after the pump, and two handles
slope = lambda z: on["box"].hit((-0.06 + 3 * 0.6538, 0.93 + 3 * 0.7567, z), (-0.6538, -0.7567, 0), (0, 0, 1))
sink("box", lid(slope(-0.52), 0.34, 0.46)), sink("box", louvres(slope(0.16), 0.26, 0.34, 0.056, 0.08, 1.00, fin=MACHINE))
ship += grip(slope(-1.02), 0.26, 0.055)
# the open place behind the seat: what keeps him alive, and what the yard never gave back its cover
BAY = [(0.40, 0.66), (1.28, 0.66), (1.28, 2.02), (0.40, 2.02)]
holes["side"].append(loft([[(x, y, z) for x, z in BAY] for y in (-0.16, 3)], "bay"))
Y0 = -0.16
ship += [moved(lathe([(0, 0.0), (0.10, 0.02), (0.155, 0.09), (0.155, 0.80), (0.10, 0.87), (0.04, 0.90), (0.04, 0.96), (0, 0.96)][::-1], 20, (0, 0, 0), LINE), T(0.63, Y0 + 0.20, 0.82))]          # air
ship += [box((0.63, Y0 + 0.13, z), (0.36, 0.14, 0.07), LOWER, 0.012) for z in (1.02, 1.50)] + [moved(lathe([(0.157, -0.022), (0.168, -0.022), (0.168, 0.022), (0.157, 0.022)], 20, (0, 0, 0), STEEL), T(0.63, Y0 + 0.20, z)) for z in (1.02, 1.50)]
ship += [box((1.05, Y0 + 0.17, 1.58), (0.36, 0.30, 0.52), MACHINE, 0.018)] + [box((1.05, Y0 + 0.335, 1.38 + 0.066 * i), (0.30, 0.05, 0.016), STEEL) for i in range(7)]                          # what cools it
ship += [pipe([(0.93 + 0.085 * i, Y0 + 0.08 + 0.02 * i, 0.60), (0.93 + 0.085 * i, Y0 + 0.08 + 0.02 * i, 0.95 + 0.05 * i), (0.95 + 0.075 * i, Y0 + 0.17, 1.20), (0.95 + 0.075 * i, Y0 + 0.17, 1.36)], r, stuff, 8) for i, (r, stuff) in enumerate(((0.026, "copper"), (0.020, DARK), (0.020, DARK), (0.026, STEEL)))]
ship += [pipe([(0.63, Y0 + 0.20, 1.76), (0.63, Y0 + 0.20, 1.86), (0.80, Y0 + 0.12, 1.92), (1.05, Y0 + 0.14, 1.92), (1.05, Y0 + 0.16, 1.80)], 0.018, "copper", 8), box((1.06, Y0 + 0.09, 1.02), (0.36, 0.03, 0.05), STEEL, 0.006)]
ship += [box((0.84, 0.44, z), (0.92, 0.06, 0.08), LOWER, 0.012) for z in (1.16, 1.70)]

# ---- lamps on the skin, an antenna, something to hold on to
EMBER = (3.4, 2.7, 1.9)
def lamp(m, strong=1.0, cone=62):
    ship.extend(small_lamp(m, 0.072))
    at, way = lamp_of(m, 0.072)
    lamps.append((tuple(at), tuple(way), cone, tuple(strong * c for c in EMBER)))
lamp(down("box", -0.62, -1.05)), lamp(down("side", 1.95, -1.80)), lamp(down("side", 2.00, 0.30)), lamp(on["low"].up(0.55, -0.55), 1.2), lamp(on["low"].up(-1.05, 0.35), 1.2)
def whip(m, high):
    """An antenna: a foot, and a rod that leans back a little."""
    return [moved(lathe([(0, 0.0), (0.030, 0.0), (0.026, 0.030), (0.012, 0.055), (0, 0.055)][::-1], 10, (0, 0, 0), STEEL), m @ Matrix.Rotation(-math.pi / 2, 4, "X")), moved(pipe([(0, 0.04, 0), (0, high, 0.22 * high)], 0.0055, DARK, 6), m)]
ship += whip(down("hood", SX - 0.22, 0.02), 0.72) + whip(down("hood", SX + 0.18, 0.16), 0.40)
# where one climbs in: two steps in its side, and a rail along the glass; and before it a lamp that turns, which a raider searches with. Both stand so high that he sees them from the seat: of the slope below he sees nothing
ship += [t for z in (-2.05, -1.72) for t in grip(on["side"].hit((9, -0.12, z), (-1, 0, 0), (0, 0, 1)), 0.24, 0.055)]
along = lambda z: (on["side"].down(1.545, z) @ Vector((0, 0.150, 0)))
ship += [pipe([tuple(on["side"].down(1.545, -1.78) @ Vector((0, -0.01, 0))), tuple(along(-1.72)), tuple(along(-1.16)), tuple(on["side"].down(1.545, -1.10) @ Vector((0, -0.01, 0)))], 0.021, STEEL, 10, 0.07)]
for z in (-1.78, -1.44, -1.10):
    m = on["side"].down(1.545, z)
    ship += [moved(box((0, 0.008, 0), (0.090, 0.018, 0.110), SHADE, 0.006), m)] + ([pipe([tuple(m @ Vector((0, -0.01, 0))), tuple(m @ Vector((0, 0.150, 0)))], 0.015, STEEL, 8)] if -1.7 < z < -1.2 else [])
def searchlight(x, z, high=0.29, r=0.105):
    """On a post with a fork: a drum with a lens, a guard before it, and its cable."""
    foot = on["side"].down(x, z).translation
    at = foot + Vector((0, high, 0))
    out = [lathe([(0, -0.03), (0.075, -0.03), (0.075, 0.012), (0.045, 0.022), (0.026, 0.030), (0.024, high - r - 0.045), (0, high - r - 0.045)][::-1], 16, (0, 0, 0), LOWER)]
    moved(out[0], Matrix.Translation(foot) @ Matrix.Rotation(-math.pi / 2, 4, "X"))
    out += [box(at + Vector((0, -r - 0.034, 0)), (2 * r + 0.085, 0.026, 0.070), LOWER, 0.006)] + [box(at + Vector((s * (r + 0.030), -0.05, 0)), (0.022, r + 0.085, 0.060), LOWER, 0.006) for s in (1, -1)]
    turn = Matrix.Translation(at) @ Matrix.Rotation(-0.10, 4, "X")
    out += [moved(lathe([(0, 0.150), (0.055, 0.150), (0.090, 0.115), (r, 0.060), (r, -0.085), (r + 0.010, -0.090), (r + 0.010, -0.118), (r - 0.012, -0.118), (r - 0.018, -0.070), (0, -0.070)][::-1], 24, (0, 0, 0), SHADE), turn), moved(lathe([(0, -0.072), (r - 0.022, -0.072), (r - 0.022, -0.080), (0, -0.088)], 20, (0, 0, 0), STEEL), turn), moved(lathe([(0, -0.090), (0.040, -0.088), (0.040, -0.084), (0, -0.084)], 12, (0, 0, 0), LAMP), turn)]
    out += [moved(box((0, y, -0.116), (2 * r - 0.02 - 1.1 * abs(y), 0.007, 0.007), STEEL), turn) for y in (-0.05, 0.0, 0.05)] + [moved(box((0, 0.094, 0.030 * k), (0.11, 0.050, 0.010), SHADE), turn) for k in (-1, 0, 1, 2)]
    return out + [pipe([tuple(foot + Vector((0.05, -0.01, 0.05))), tuple(foot + Vector((0.05, 0.10, 0.09))), tuple(at + Vector((0.03, -0.05, 0.20))), tuple(at + Vector((0, 0, 0.148)))], 0.009, DARK, 6, 0.05)]
ship += searchlight(1.585, -1.99)
lamps.append(((1.585, 0.73, -2.20), (0, -0.10, -1), 26, (4.6, 4.2, 3.4)))
# the lamps in its chin, and an eye beside them
ship += [box((0.72, -0.545, -3.40), (1.06, 0.20, 0.30), LOWER, 0.020), box((0.52, -0.545, -3.555), (0.42, 0.085, 0.03), LAMP, 0.008), box((0.52, -0.545, -3.545), (0.48, 0.135, 0.03), STEEL, 0.010)] + lens(T(1.02, -0.545, -3.55) @ Matrix.Rotation(-math.pi / 2, 4, "X"), 0.055)
lamps.append(((0.24, 0.740, -1.60), (-0.34, 0.16, 1), 84, (0.26, 0.21, 0.15)))         # what lights the box for whoever sits beside it; from his own seat he sees the one in cockpit.cpp
lamps.append(((0.52, -0.545, -3.66), (0, -0.22, -1), 44, (2.6, 2.3, 1.8)))
ship += [box((-2.335, 0.30, 2.00), (0.03, 0.10, 0.16), RED, 0.008), box((2.03, -0.16, 1.60), (0.03, 0.08, 0.14), RED, 0.008, Matrix.Rotation(0.66, 4, "Y"))]


def patch(m, w, l, high=0.007, turn=0.0, c=0.03):
    """A sheet over a hole that somebody has shot into it, with a screw in each corner and between."""
    q = m @ Matrix.Rotation(turn, 4, "Y")
    p = outline(w, l, c)
    ship.append(tagged(slab_on(q, p, high, SHELL, 0.003), "patch"))
    for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1), (0, -1), (0, 1)):
        ship.append(moved(lathe([(0, 0.006), (0.011, 0.005), (0.014, 0.0), (0, 0.0)][::-1], 6, (0, 0, 0), STEEL), q @ T(a * (w / 2 - 0.035), high, b * (l / 2 - 0.035)) @ Matrix.Rotation(-math.pi / 2, 4, "X")))
patch(on["box"].hit((-9, 0.10, 0.60), (1, 0, 0), (0, 0, 1)), 0.52, 0.66), patch(down("side", 0.62, -3.44), 0.50, 0.30, turn=0.05), patch(on["side"].hit((9, -0.14, 0.95), (-1, 0, 0), (0, 0, 1)), 0.30, 0.50, turn=-0.04)
# what runs along the corner between the two, right beside his shoulder; and the beam below that holds them together
ship += [pipe([(0.185, 0.628, -1.72), (0.185, 0.628, 0.46), (0.185, 0.628, 2.02), (0.185, 0.54, 2.20)], 0.022, STEEL, 10), pipe([(0.232, 0.618, -1.60), (0.232, 0.618, 2.06), (0.232, 0.55, 2.20)], 0.013, "copper", 8), pipe([(0.262, 0.614, -1.50), (0.262, 0.614, 0.52)], 0.009, DARK, 6)]
ship += [box((0.215, 0.622, z), (0.125, 0.056, 0.035), LOWER, 0.008) for z in (-1.55, -1.02, -0.48, 0.06, 0.62, 1.18, 1.74)] + [box((0.215, 0.640, -1.74), (0.13, 0.080, 0.12), MACHINE, 0.012), box((0.215, 0.668, -1.685), (0.070, 0.022, 0.020), STEEL, 0.004), box((0.215, 0.668, -1.673), (0.052, 0.012, 0.006), LAMP)]
ship += [tagged(box((0.07, -1.00, -0.25), (0.26, 0.08, 4.3), SHADE, 0.020), "strap")]
ship += [bolt_ for z in np.arange(-2.2, 1.9, 0.45) for bolt_ in [moved(lathe([(0, 0.016), (0.022, 0.014), (0.028, 0.0), (0, 0.0)][::-1], 6, (0, 0, 0), STEEL), T(0.07, -1.04, float(z)) @ Matrix.Rotation(math.pi / 2, 4, "X"))]]

# ---- in the gap below the plates: pipes along both outer sides, held by clamps
for points in ([(2.01, -0.30, -1.55), (2.01, -0.30, 1.10)], [(-2.215, -0.30, -1.15), (-2.215, -0.30, 1.90)]):
    a, b = (Vector(p) for p in points)
    ship += [pipe([tuple(a), tuple(b)], 0.024, STEEL, 8), pipe([tuple(a + Vector((0, -0.06, 0.1))), tuple(b + Vector((0, -0.06, -0.1)))], 0.016, "copper", 6)] + [box(a.lerp(b, k), (0.06, 0.17, 0.05), LOWER, 0.008) for k in (0.06, 0.28, 0.5, 0.72, 0.94)]

# ---------------------------------------------------------------- its one engine: a pump, ribs that carry heat away, plates over the mouth, and two vanes that steer its fire
ring = lambda z, more, drop=0.0: (z, EW + more, EH + more, EC + 0.6 * more)
ship += [tagged(tube_of(round_it, [(1.60, 0.84, 0.68, 0.32), (2.18, 0.84, 0.68, 0.32), (2.24, EW, EH, EC), (3.06, EW, EH, EC), (3.10, EW - 0.02, EH - 0.02, EC - 0.01), (3.60, 0.90, 0.755, 0.36), (3.645, 0.885, 0.74, 0.355), (3.62, 0.862, 0.717, 0.345), (3.15, 0.79, 0.645, 0.31), (2.72, 0.66, 0.52, 0.25), (2.50, 0.60, 0.46, 0.22)], LOWER), "engine")]
ship += [box((EX, EY, 2.53), (1.16, 0.88, 0.03), FIRE)]
ship += [box((EX, EY + y, 3.16), (1.56, 0.026, 0.46), STEEL, 0.006) for y in (-0.235, 0.235)]
for z in (2.66, 2.80, 2.94):
    ship.append(tube_of(round_it, [(z, EW - 0.01, EH - 0.01, EC), (z, EW + 0.045, EH + 0.045, EC + 0.02), (z + 0.045, EW + 0.045, EH + 0.045, EC + 0.02), (z + 0.045, EW - 0.01, EH - 0.01, EC)], STEEL))
ship.append(tube_of(round_it, [(2.30, EW - 0.01, EH - 0.01, EC), (2.30, EW + 0.055, EH + 0.055, EC + 0.02), (2.48, EW + 0.055, EH + 0.055, EC + 0.02), (2.48, EW - 0.01, EH - 0.01, EC)], MACHINE))         # the collar by which it is held, with four lugs
ship += [box((EX + x, EY + y, 2.39), size, LOWER, 0.014) for x, y, size in ((-0.62, 0.935, (0.16, 0.16, 0.13)), (0.50, 0.935, (0.16, 0.16, 0.13)), (-1.10, 0.16, (0.16, 0.16, 0.13)), (1.10, 0.16, (0.16, 0.16, 0.13)))]
corners = round_it(EW, EH, EC)
for i in range(8):                                                          # a plate on each side of its mouth, with a small ram
    a, b = Vector((*corners[i], 0)), Vector((*corners[(i + 1) % 8], 0))
    m_, t_ = (a + b) / 2, (b - a).normalized()
    out = Vector((m_.x - EX, m_.y - EY, 0)).normalized()
    out = (out - t_ * out.dot(t_)).normalized()
    wide = (b - a).length * 0.90 - 0.05
    lean_ = Vector((0, 0, 1)) - 0.17 * out
    f_ = Matrix((t_, lean_.normalized().cross(t_), lean_.normalized())).transposed().to_4x4()
    f_.translation = m_ + Vector((0, 0, 3.34))
    if f_.col[1].xyz.dot(out) < 0:
        f_ = f_ @ Matrix.Rotation(math.pi, 4, "Z")
    ship.append(moved(box((0, 0.012, 0), (wide, 0.030, 0.42), MACHINE, 0.008), f_))
    ship.append(pipe([tuple(m_ + 0.035 * out + Vector((0, 0, 3.00))), tuple(m_ + 0.015 * out + Vector((0, 0, 3.24)))], 0.018, STEEL, 8))
ship += [pipe([(EX + 0.60, EY - 0.86, 2.30), (EX + 0.66, EY - 0.90, 2.60), (EX + 0.66, EY - 0.90, 2.98), (EX + 0.60, EY - 0.80, 3.16)], 0.030, "copper", 8), pipe([(EX - 0.95, EY - 0.62, 2.34), (EX - 1.00, EY - 0.66, 2.62), (EX - 1.00, EY - 0.66, 2.96), (EX - 0.90, EY - 0.56, 3.14)], 0.024, DARK, 8)]

# ---------------------------------------------------------------- the holes
small = lambda m: m @ Matrix.Scale(SIZE, 4)
cut(box_, holes["box"] + gaps["box"] + [hole(LASER, HW, HL, HD, 0.4)])
cut(side, holes["side"] + gaps["side"] + [hole(GUN, HW, HL, HD, 0.4), copy(tub)])
for body_, tools in ((keel, [holes["low"][1], holes["low"][2], scoop]), (chin, [holes["low"][0], hole(GUN, HW, HL, HD, 0.4), tub])):
    cut(body_, tools)
cut(hood, hood_hole)
ship += [box_, side, keel, chin, hood, *rim(small(LASER), HW / SIZE, HL / SIZE), *rim(small(GUN), HW / SIZE, HL / SIZE)]

# ---------------------------------------------------------------- what moves: the doors; its weapons are those of others, smaller (arms.gltf, fighter.gltf, gyrfalcon.gltf)
takes("laser", LASER_ := (0.28, 0.27, 0.28, 0.95, 1.03), 0.50, 0.215, 0.0, HW, HL, HD, 0.045), takes("gun", CANNON, 0.38, 0.165, 0.10, HW, HL, HD, 0.045)
parts, hangs = {}, {}
for s_, n in ((1, "right"), (-1, "left")):
    for what, m in (("laser", LASER), ("gun", GUN)):
        parts[f"{what}_door_{n}"] = [tagged(moved(t, Matrix.Scale(SIZE, 4)), what) for t in door(s_, HW / SIZE, HL / SIZE)]
        hangs[f"{what}_door_{n}"] = m @ T(s_ * HW / 2, 0, 0)

# ---------------------------------------------------------------- its paint
OWN, PRIMER, YELLOW, LIGHTER = ((0.205, 0.235, 0.196), 0.46, 0.1), ((0.150, 0.066, 0.038), 0.62, 0.0), ((0.390, 0.270, 0.055), 0.56, 0.0), ((0.270, 0.300, 0.262), 0.40, 0.1)
COLOURS = {SHELL: BONE[:2], SHADE: SOOT[:2], LINE: ((0.120, 0.116, 0.104), 0.46), LOWER: ((0.040, 0.041, 0.043), 0.50), SEAM: ((0.028, 0.028, 0.028), 0.62)}
BURNT = [((1.08, 0.08, 3.6), 1.5, 0.9), ((1.08, 0.6, 2.6), 0.8, 0.55), ((0.95, 0.6, -2.3), 0.34, 0.30), ((1.73, 0.3, 0.95), 0.34, 0.30), ((1.90, 0.40, -1.75), 0.42, 0.55)]
HANDS = [((1.80, 0.3, -0.72), 0.9), ((2.02, 0.84, -0.42), 0.9), ((1.30, 0.55, -1.9), 0.8), ((0.84, 0.3, 1.3), 1.0), ((0.60, 0.12, 2.3), 0.6)]


def drawn(own):
    d = skin.Plan()
    d.SCALE, d.WIDE, d.HIGH, d.LOW, d.FRONT, d.BACK = 220.0, 3.0, 1.6, -1.4, -4.2, 4.2
    if own:
        plated.lettered(d, "top", "words", "GNAT", (-1.00, 0.20), 0.24, 0), plated.lettered(d, "top", "words", "17", (0.70, -2.72), 0.20, 0), plated.lettered(d, "top", "warn", "HOT", (-0.03, 0.47), 0.085, 90)
    return d


def its_paint(t, own=False):
    look = plated.Look(t)
    p, n = t.at, t.normal
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    is_ = {k: t.tag == k for k in ("box", "side", "low", "hood", "patch", "laser")}
    def plane_field(w, at, normal, seed, size, lines=(), **more):
        """Plates on one flat side of a body: across it and along the ship."""
        normal = Vector(normal).normalized()
        along = Vector((0, 0, 1)) - normal * normal.z
        along = along.normalized() if along.length > 0.5 else Vector((0, 1, 0))
        across = along.cross(normal)
        a, b = np.array(across, np.float32), np.array(along, np.float32)
        m = w & (n @ np.array(normal, np.float32) > 0.93)
        if m.any():
            u, v = p[m] @ a, p[m] @ b
            plated.field(look, m, lambda q: q @ a, lambda q: q @ b, (float(u.min()), float(u.max()), float(v.min()), float(v.max())), seed, size, lines, **more)
    for i, (at, normal) in enumerate(around(BOX) + BOX_ENDS):
        plane_field(is_["box"], at, normal, 30 + i, (0.75, 1.95), [("v", -0.02)] if abs(normal[2]) < 0.1 else [], screws=0.5)
    for i, (at, normal) in enumerate(around(SIDE) + SIDE_ENDS):
        plane_field(is_["side"], at, normal, 52 + i, (0.70, 1.80), [("v", -1.92)] if abs(normal[2]) < 0.1 else [], screws=0.5)
    for i, normal in enumerate(((0, -1, 0), (1, 0, 0), (-1, 0, 0), (0.62, -0.78, 0), (-0.67, -0.74, 0), (0, 0, 1))):
        plane_field(is_["low"], None, normal, 70 + i, (0.80, 2.2), things=0.7)
    for i, normal in enumerate(((0, 1, 0), (0, 0.93, 0.37), (0.94, 0.34, 0), (-0.94, 0.34, 0))):
        plane_field(is_["hood"], None, normal, 90 + i, (0.5, 1.2), things=0.3)
    coat, over = plated.Coat(len(p)), plated.over
    for s, paint in COLOURS.items():
        coat.put(t.is_stuff(s), (*paint, 0.15))
    first, band = (OWN, YELLOW) if own else (BONE, RED_)
    shell_ = t.is_stuff(SHELL)
    coat.put(shell_, first)
    band_ = (shell_ & is_["box"]) * over(z, 0.58) * (1 - over(z, 0.78))
    if own:
        # One mark, on its back only, and half of it is gone; plates from other ships; and a door that is newer than all the rest.
        from surface import rough_noise, step
        left_of_it = step(0.34, 0.50, rough_noise(p * np.array((5.0, 5.0, 1.4), np.float32), 77, 3))
        coat.put(band_ * (n[:, 1] > 0.5) * left_of_it, band)
        for place, paint in (((-0.70, 0.45, -2.38), BONE), ((-2.32, 0.10, -0.55), BONE), ((1.62, 0.42, -1.75), PRIMER), ((-1.30, 1.12, -0.60), LIGHTER)):
            here = look.plate[np.argmin(np.linalg.norm(p - np.array(place, np.float32), axis=1))]
            coat.put(shell_ & (look.plate == here) & (here > 0), paint)
        coat.put(shell_ & is_["patch"] & (x < 0), PRIMER), coat.put(shell_ & is_["patch"] & (x > 1.5), BONE)
    else:
        coat.put(band_, band)
        coat.put((shell_ & is_["box"]) * over(z, 2.02), SOOT), coat.put(shell_ & is_["patch"] & (x < 0), SOOT), coat.put(shell_ & is_["patch"] & (x > 1.5), PRIMER)
    coat.put(shell_ & is_["side"] & (np.abs(x - SX) < 0.47 + 0.065 * (z + 3.2)) & (z > -3.25) & (z < -1.0), SOOT)          # below the glass nothing may shine
    return plated.finished(look, coat.colour, coat.rough, coat.metal, (~t.is_stuff(LOWER)).astype(np.float32) * 0.6 + 0.4, drawn(own), (0.05, 0.44), (band[0], band[0]), BURNT, HANDS, worn=1.6 if own else 1.35)


skin.CLOSER += [((0.1, 0.8, -0.4), 1.3, 1.8)]
block_ = solid([(Vector(a) - 0.05 * Vector(n), n) for a, n in around([(-2.0, 0.85), (-0.1, 0.85), (-0.1, -0.7), (-2.0, -0.7)])] + [((0, 0, 1.6), (0, 0, -1)), ((0, 0, 3.6), (0, 0, 1))], LOWER, crease=0)
finish("gnat", WHAT, ship, parts, [], ((SHELL, SHADE, LINE, LOWER, SEAM), COLOURS, its_paint, hangs), int(os.environ.get("VKPLAY_SHEET", "2048")), glass=[glass], lamps=lamps, inside=seated, solid=[*whole, block_], single=[(LASER, HW, HL), (GUN, HW, HL)],
       also={"own": lambda t: its_paint(t, True)})
