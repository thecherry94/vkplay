"""What ships out of facets.py share, and what is on none of the hulls by itself: slabs, ports, grilles, the lift and the gun of a bay, and how a file is written. A hull, its engines and its seat belong to one ship alone."""
import math
import os
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from facets import *
from shapes import body, box, cut, lathe, loft, mirrored, moved, pipe
from tiled import File, Materials, primitives_of, write

SHELL, LINE, LOWER, DARK, STEEL, MACHINE, FIRE, LAMP, RED, GLASS, SHADE, SEAM = "paint", "orange", "metal", "dark", "steel", "duct", "glow", "light", "red", "glass", "rubber", "seat"


INSIDE = {"gap", "blanket", "helmet", "visor", "edge", "heat", LOWER, MACHINE, DARK, STEEL, LAMP, "bay", "copper"}        # what cabin.py, and the walls around it, are made of


def stuffs(shell, shade, line, **more):
    """Its materials: two paints and a line of a third; everything else is the same on all of them."""
    all_ = {SHELL: ("shell", shell, 0, 1.0, "lacquer", 5.0, None), SHADE: ("shade", shade, 0, 1.0, "lacquer", 5.0, None), LINE: ("line", line, 0, 1.0, "lacquer", 5.0, None), LOWER: ("lower", (0.055, 0.057, 0.062), 0, 1.0, "lacquer", 4.0, None),
            DARK: ("composite", (0.020, 0.021, 0.023), 0, 0.75, None, 1, None), STEEL: ("steel", (0.33, 0.325, 0.32), 1, 0.62, "sheet", 2.6, None), "bay": ("bay", (0.045, 0.047, 0.05), 0, 0.8, "sheet", 2.0, None),
            FIRE: ("fire", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (0.35, 0.62, 1.0, 26.0)), LAMP: ("lamp", (0.02, 0.02, 0.02), 0, 0.5, None, 1, (1.0, 0.86, 0.66, 10.0)), RED: ("red lamp", (0.02, 0, 0), 0, 0.5, None, 1, (1.0, 0.07, 0.03, 14.0)),
            GLASS: ("canopy", (0.010, 0.013, 0.016), 0, 0.07, None, 1, None)}
    return {**all_, **more}


def both(new):
    return new + [mirrored(t) for t in new]


def slab(root, tip, thick0, thick1, split_at=(), paint=None):
    b = bmesh.new(); st = b.faces.layers.int.new("strip")
    ring = []
    for (x, y, line), t in ((root, thick0), (tip, thick1)):
        ring.append([b.verts.new((x, y + s * (t if 0 < i < len(line) - 1 else t * 0.25), z)) for s in (1, -1) for i, z in enumerate(line)])
    n = len(root[2])
    for s in (0, 1):
        for i in range(n - 1):
            f = b.faces.new([ring[0][s * n + i], ring[0][s * n + i + 1], ring[1][s * n + i + 1], ring[1][s * n + i]]); f[st] = 100 * s + i
    for i in (0, n - 1):
        b.faces.new([ring[0][i], ring[1][i], ring[1][n + i], ring[0][n + i]])[st] = 999
    for r in ring:
        b.faces.new(r[:n] + r[n:][::-1])[st] = 999
    bmesh.ops.recalc_face_normals(b, faces=b.faces)
    if b.calc_volume(signed=True) < 0: bmesh.ops.reverse_faces(b, faces=b.faces)
    for q in split_at:
        bmesh.ops.bisect_plane(b, geom=list(b.verts) + list(b.edges) + list(b.faces), dist=1e-4, plane_co=q[0], plane_no=Vector(q[1]).normalized())
    plates(b, paint or (lambda k, m, nn: SHELL if k == 0 and m.x < 10.2 else LINE if k == 0 else LOWER), 0.016, 0.022, "seat")
    return thing(b)

def port(p, n, r=0.17):
    m = Vector(n).to_track_quat("Z", "Y").to_matrix().to_4x4(); m.translation = Vector(p)
    return [moved(lathe([(0.30 * r, -0.06), (0.62 * r, 0.0), (0.72 * r, 0.05), (r, 0.05), (1.12 * r, 0.0), (1.12 * r, -0.08)], 20, (0, 0, 0), STEEL), m), moved(lathe([(0, -0.05), (0.32 * r, -0.05)], 12, (0, 0, 0), DARK), m)]
def slats(p, n, along, many, long_, step):
    z = Vector(n).normalized(); x = Vector(along).normalized(); y = z.cross(x).normalized(); x = y.cross(z)
    m = Matrix((x, y, z)).transposed().to_4x4(); m.translation = Vector(p)
    return [moved(box((0, 0, 0.0), (many * step + 0.16, long_ + 0.16, 0.05), DARK, 0.01), m)] + [moved(box(((k - (many - 1) / 2) * step, 0, 0.03), (step * 0.45, long_, 0.07), STEEL, 0.01), m) for k in range(many)]


def lift(high):
    """What it stands on: a plate, a column with a ram at each side."""
    return [box((0, -high + 0.03, 0.05), (0.66, 0.06, 0.70), LOWER, 0.01), lathe([(0, -0.02), (0.10, -0.02), (0.10, high * 0.5), (0.14, high * 0.5), (0.14, high - 0.05)], 16, (0, 0, 0), STEEL)]

def big_gun(long_, r=0.25, house=1.9):
    """The heavy gun: a housing, a jacket, a barrel. Its origin is the front of the housing; the muzzle is long_ ahead."""
    out = [block([(0.0, chamfered(0.24, 0.24, 0.08)), (0.20, chamfered(0.33, 0.30, 0.11)), (house - 0.25, chamfered(0.33, 0.30, 0.11)), (house, chamfered(0.24, 0.22, 0.08))], LOWER, 0.014, 0.018)]
    out += [lathe([(r + 0.07, 0.05), (r + 0.07, -0.42 * long_), (r + 0.02, -0.44 * long_), (r - 0.05, -0.44 * long_)], 32, (0, 0, 0), STEEL)]
    out += [lathe([(r + 0.075, z), (r + 0.115, z - 0.03), (r + 0.115, z - 0.13), (r + 0.075, z - 0.16)], 32, (0, 0, 0), DARK) for z in np.arange(-0.16, -0.40 * long_, -0.24)]
    out += [lathe([(r - 0.045, -0.40 * long_), (r - 0.06, -long_ + 0.55), (0.12, -long_ + 0.55), (0.12, -long_ + 1.2), (0, -long_ + 1.2)], 32, (0, 0, 0), STEEL)]
    out += [lathe([(r - 0.055, -long_ + 0.62), (r + 0.03, -long_ + 0.56), (r + 0.03, -long_ + 0.02), (r, -long_), (0.12, -long_), (0.12, -long_ + 0.7)], 32, (0, 0, 0), STEEL)]
    out += [box((s * (r + 0.02), 0, -long_ + z), (0.05, 0.20, 0.11), DARK, 0.01) for s in (1, -1) for z in (0.17, 0.36)]
    out += [box((s * 0.335, 0.02, house / 2), (0.05, 0.12, house * 0.6), STEEL, 0.01) for s in (1, -1)]
    return out


# What lies in these holes is in arms.gltf and fighter.gltf and can be exchanged; here only how large it is, all three of each kind together, measured in those files: half its width, how far down, how far up, ahead, back.
LASER, CANNON, RACK = (0.28, 0.27, 0.28, 0.95, 1.03), (0.22, 0.21, 0.22, 2.18, 1.65), (0.44, 0.49, 0.40, 1.50, 1.46)


def takes(name, size, times, depth, back, wide, long_, deep, under=0.10):
    """Whether something of this size lies in its hole: its middle so deep below the skin and so far back of the middle of the hole."""
    w, low, up, ahead, behind = (times * x for x in size)
    room = {"side": wide / 2 - w, "end": long_ / 2 - max(ahead - back, behind + back), "below": deep - depth - max(low, up), "under the doors": depth - max(low, up) - under}
    print("FITS" if min(room.values()) > 0.01 else "DOES NOT FIT", name, " ".join(f"{k} {100 * v:.0f} cm" for k, v in room.items()))
    if min(room.values()) <= 0.01:
        raise RuntimeError(f"{name} does not fit")


def torn(hull, seed):
    """The hull in eight pieces, two beside each other in four rows, cut a little askew and burnt: (things, where its middle was)."""
    rng = np.random.default_rng(seed)
    whole = bmesh.new()
    for t in hull:
        whole.from_mesh(t.data)
    z = [v.co.z for v in whole.verts]
    rows = np.linspace(min(z), max(z), 5)[1:-1]
    cuts = [(Vector((0, 0, float(r))), Vector((float(rng.uniform(-0.25, 0.25)), float(rng.uniform(-0.25, 0.25)), 1)).normalized()) for r in rows]
    middle = (Vector((0.02, 0, 0)), Vector((1, float(rng.uniform(-0.12, 0.12)), 0.05)).normalized())
    painted = {NUMBER[s] for s in (SHELL, SHADE, LINE, SEAM)}
    out = []
    for row in range(4):
        for side in (1, -1):
            b = whole.copy()
            planes = [(middle[0], middle[1] * side)] + ([(cuts[row - 1][0], cuts[row - 1][1])] if row else []) + ([(cuts[row][0], -cuts[row][1])] if row < 3 else [])
            for at, keeps in planes:
                new = bmesh.ops.bisect_plane(b, geom=[*b.verts, *b.edges, *b.faces], dist=1e-4, plane_co=at, plane_no=keeps, clear_inner=True)
                edges = [e for e in new["geom_cut"] if isinstance(e, bmesh.types.BMEdge)]
                made = bmesh.ops.holes_fill(b, edges=edges, sides=0)
                for f in made["faces"]:
                    f.material_index = NUMBER["bay"]
            for f in b.faces:
                f.material_index = NUMBER[SHELL if f.material_index in painted else "bay"]
            place = sum((v.co for v in b.verts), Vector()) / len(b.verts)
            bmesh.ops.translate(b, verts=b.verts, vec=-place)
            out.append(([thing(b)], place))
    whole.free()
    return out


def lamps_written(folder, name, lamps):
    """The lines of this ship in assets/game/hulls/lamps.txt; those of others stay. A ship that is written elsewhere, to be looked at, has its own beside it."""
    hulls = os.path.join(folder, "..", "..", "game", "hulls")
    path = os.path.join(hulls if os.path.isdir(hulls) else folder, "lamps.txt")
    head = ["# Lamps on the hulls of ships, a line for each: whose, its place in metres (x to the right, y up, -z ahead), where it shines (0 0 0: to all sides), half the angle of its cone in degrees, and its light a metre away: red, green, blue.",
            "# Written by the programs in tools/space that build these ships; shown by src/scenes/space/fight_shown.cpp."]
    old = [l for l in open(path).read().splitlines() if l and not l.startswith("#") and l.split()[0] != name] if os.path.exists(path) else []
    new = [f"{name:<10}" + " ".join(f"{x:8.3f}" for x in (*at, *way)) + f" {cone:4.0f} " + " ".join(f"{x:6.2f}" for x in light) for at, way, cone, light in lamps]
    with open(path, "w") as f:
        f.write("\n".join([*head, *old, *new]) + "\n")


def finish(name, what, hull, parts, bays, skin=None, size=4096, twins=None, glass=None, lamps=(), solid=None, single=(), inside=None, closed=(), also={}):
    """hull: its things; parts: name -> things, each in its own frame. bays: (frame, how wide, how long) of the holes on its right side and in its middle: hulls.py measures the shape with all of them shut.
    twins: (what lies on its right side, what lies in its middle, which triangles share nothing): then the left side shares the sheet of the right one, and `hull` is all of it together. glass: panes that one looks through, a
    mesh of their own. lamps: for lamps.txt. solid: what is torn to pieces instead of the hull, if that is not closed. single: like bays, for holes that only one side has.
    closed: what moves by itself and belongs to its shape while it rests, as it lies then: measured with the hull.
    also: name -> who paints the same ship for somebody else: `<name>_<that>` and its doors, the same shapes with another picture of its colours.
    inside: whoever sits behind the glass and what is around him, as one sees it from outside: a mesh of its own, since from his own seat one sees cockpit_<name>.py's room in its place."""
    folder = sys.argv[sys.argv.index("--") + 1]
    file, out = File(), Materials()
    for k, w in what.items():
        out.stuff(k, (f"{name} {w[0]}", *w[1:]), "hull", "hull")
    for t in [*hull, *(o for p in parts.values() for o in p)]:
        t.data.validate()
    import fittings
    fittings.hidden(hull)
    sheet = None
    if skin:                                             # a picture of its own instead of a tile: (what is painted, colours, who paints, where parts hang)
        from skin import Sheet
        painted_, colours, paint, where = skin
        sheet = Sheet(painted_, size)
        if twins:
            sheet.take("", twins[0], twins=True, alone=twins[2]), sheet.take_more(twins[1])
        else:
            sheet.take("", hull)
        for n, things in parts.items():
            if n in where:
                sheet.take(n, things, where[n], leave=(LINE,))
        sheet.charts(print)
        out.put("skin", {"name": f"{name} skin", "pbrMetallicRoughness": {"baseColorTexture": out.picture(f"{name}/base.png", f"{name} base"), "metallicRoughnessTexture": out.picture(f"{name}/orm.png", f"{name} orm")},
                         "normalTexture": out.picture(f"{name}/normal.png", f"{name} normal")})
        paint_sheet(sheet, colours, paint, os.path.join(folder, name))
        for other, paints in also.items():
            first = out.materials[out.numbers["skin"]]
            out.put(f"skin {other}", {**first, "name": f"{name} skin {other}", "pbrMetallicRoughness": {**first["pbrMetallicRoughness"], "baseColorTexture": out.picture(f"{name}/{other}.png", f"{name} {other}")}})
            paint_sheet(sheet, colours, paints, os.path.join(folder, name), other)

    def made(n, things, limit):
        if not sheet or n not in sheet.names:
            return primitives_of(file, things, [], out.numbers, what, limit=limit)
        return [sheet.primitive(file, n, out.numbers["skin"])] + primitives_of(file, things, [], out.numbers, {k: w for k, w in what.items() if k not in painted_ or n and k == LINE}, limit=limit)
    all_ = made("", hull, 40 if skin else 20)
    burns = lambda p: p["material"] == out.numbers[FIRE]       # what burns in its engines is a mesh of its own: without it they are dead, and the card keeps the ship only once
    file.mesh(name, [p for p in all_ if not burns(p)])
    file.mesh(f"{name}_fire", [p for p in all_ if burns(p)])
    for n, things in parts.items():
        file.mesh(n if n.startswith("arm_") else f"{name}_{n}", made(n, things, 40 if skin else 20))
    for other in also:
        for m in [m for m in file.meshes if any(p["material"] == out.numbers["skin"] for p in m["primitives"])]:
            file.mesh(name + "_" + other + m["name"][len(name):], [{**p, "material": out.numbers[f"skin {other}"]} if p["material"] == out.numbers["skin"] else p for p in m["primitives"]])
    burnt = {SHELL: ("burnt shell", tuple(0.32 * c for c in what[SHELL][1]), 0, 1.0, "lacquer", 5.0, None), "bay": ("burnt machinery", (0.050, 0.047, 0.045), 0.3, 0.95, "machinery", 3.0, None)}
    for k, w in burnt.items():
        out.stuff(("burnt", k), (f"{name} {w[0]}", *w[1:]), "hull", "hull")
    for i, (things, place) in enumerate(torn(solid or hull, len(name))):
        file.mesh(f"wreck_{name}_{i}", primitives_of(file, things, [], {k: out.numbers[("burnt", k)] for k in burnt}, burnt, limit=20))
        file.meshes[-1]["extras"] = {"wreck_at": [round(x, 3) for x in place]}
    if glass:
        out.put("pane", {"name": f"{name} glass", "doubleSided": True, "pbrMetallicRoughness": {"baseColorFactor": [0.80, 0.86, 0.86, 1], "metallicFactor": 0, "roughnessFactor": 0.04},
                         "extensions": {"KHR_materials_transmission": {"transmissionFactor": 1}, "KHR_materials_ior": {"ior": 1.5}}})
        file.mesh(f"{name}_glass", [{**p, "material": out.numbers["pane"]} for p in primitives_of(file, glass, [], out.numbers, {GLASS: what[GLASS]}, limit=40)])
    if inside:
        at = inside[0].data.vertices[0].co                  # all ships have the same stuffs in there: they take each other's place
        inside = [*inside, *(box(at, (0.002, 0.002, 0.002), k) for k in sorted(INSIDE))]
        file.mesh(f"{name}_cabin", primitives_of(file, inside, [], out.numbers, what, needs=INSIDE))
    if lamps:
        lamps_written(folder, name, lamps)
        for other in also:
            lamps_written(folder, f"{name}_{other}", lamps)
    shut = [moved(box((0, -0.03, 0), (w, 0.08, l), SHELL), m) for m, w, l in bays]
    file.mesh(f"{name}_covers", primitives_of(file, both(shut) + [moved(box((0, -0.03, 0), (w, 0.08, l), SHELL), m) for m, w, l in single] + list(closed), [], out.numbers, what, limit=20))
    for m, w, l in [*bays, *single]:
        print("BAY", " ".join(f"{x:.4f}" for x in m.translation), "|", " ".join(f"{x:.5f}" for x in m.col[1][:3]), "|", w, l)
    write(file, out, folder, name, f"{name}.py")


def freed_at_once():
    """Blender's allocator keeps what has been freed, for the next time. With sheets of 16 million pixels that is a third of all it holds, and computers have other things to do."""
    import ctypes
    try:
        tbb = ctypes.CDLL("libtbbmalloc.so.2")
        tbb.scalable_allocation_mode.argtypes = [ctypes.c_int, ctypes.c_ssize_t]
        tbb.scalable_allocation_mode(1, 1), tbb.scalable_allocation_mode(2, 1 << 20)           # a soft limit of nothing; whatever is larger than a megabyte goes back to the system
    except (OSError, AttributeError):
        pass                                                            # another system, another allocator: then it takes more


def paint_sheet(sheet, colours, paint, folder, only=None):
    """only: nothing but a picture of its colours, under this name."""
    freed_at_once()
    from surface import save, srgb
    os.makedirs(folder, exist_ok=True)
    t = sheet.texels()
    colour, rough, metal, lean = paint(t)
    base, orm = t.picture(srgb(colour), np.full(3, 0.35, np.float32)), t.picture(np.stack((np.ones_like(rough), rough, metal), 1), np.array((1, 0.5, 0), np.float32))
    normal = t.picture(lean * 0.5 + 0.5, np.array((0.5, 0.5, 1), np.float32))
    from skin import SWATCH
    k = int(math.ceil(SWATCH * sheet.size))
    for i, s in enumerate(sheet.stuffs):
        x = slice(int(i * sheet.size / len(sheet.stuffs)), int((i + 1) * sheet.size / len(sheet.stuffs)))
        base[-k:, x], orm[-k:, x], normal[-k:, x] = srgb(np.array(colours[s][0], np.float32)[None])[0], (1, colours[s][1], 0), (0.5, 0.5, 1)
    c = [np.array(colours[s][0]) for s in sheet.stuffs]
    between = [srgb((c[i] + (c[j] - c[i]) * f)[None].astype(np.float32))[0] for i in range(len(c)) for j in range(i) for f in (0, 0.33, 0.67, 1)][:60]
    for kind, picture, levels, how in ((only or "base", base, 256, "table"), *(() if only else (("orm", orm, 176, "table"), ("normal", normal, 63, "normal")))):
        print(f"{kind}: {save(folder, kind + '.png', picture[::-1], levels, how, between if picture is base else ()) / 1e6:.1f} MB")        # rows run down here


def begin():
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o)
