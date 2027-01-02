"""Holograms drawn beforehand, for displays: weapons, wares, stations, and ships that are for sale, as lines of light with faint faces (src/scenes/space/holo.h; book, "Ships made of light").

    blender --background --factory-startup --python tools/space/holo_pictures.py -- assets [only=lance,plates] [look=<folder>]

Writes assets/ui/holo.png, all of them in squares side by side, grey: how much light; and assets/ui/holo.txt, which square is what. look: each picture by itself into that folder as well; then, and with only=, nothing else is written.
A minute and a half, 1.5 GB, on the processor. The lines are found by the rule of src/scenes/space/hologram_lines.slang, which draws ships live: whoever changes how they look changes both."""
import json
import math
import os
import random
import struct
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

CELL = 384                                  # pixels of a square
FINER = 4                                   # so many are drawn for each of them, both ways
ACROSS = 7                                  # squares in a row
FIT = 0.97                                  # of the square for whatever is in it

# ---- What there is ------------------------------------------------------------------------------
# kind: ship, weapon, ware, place; name: what the game calls it (kArmsForSale, kWareNames, kOwn, system.txt), in small letters; from where one looks: degrees around it, 0 is from ahead, and above; then where its meshes are.
SLID = (0, 0, -1.45)                        # a barrel that has come out of its gun (kBarrelSlides in mounts.cpp)
SHIPS = {"sparrow": ("kin.gltf", ["sparrow", "sparrow_lid_right_outer", "sparrow_lid_right_inner", "sparrow_lid_left_outer", "sparrow_lid_left_inner", "sparrow_hatch_right", "sparrow_hatch_left"]),
         "harrier": ("harrier.gltf", ["harrier", "harrier_glass", ("harrier_turner", (4.28, -0.22, -9.62)), ("harrier_turner", (-4.28, -0.22, -9.62))]), "gyrfalcon": ("gyrfalcon.gltf", ["gyrfalcon", "gyrfalcon_glass"]),
         "shrike": ("shrike.gltf", ["shrike", "shrike_glass"]), "buzzard": ("buzzard.gltf", ["buzzard", "buzzard_glass"]), "petrel": ("corvettes.gltf", ["petrel_armed"]), "gnat": ("gnat.gltf", ["gnat_own", "gnat_glass", "gnat_covers"])}
WEAPONS = {"beam laser": ("gyrfalcon.gltf", ["arm_beam"]), "pulse laser": ("arms.gltf", ["arm_pulse"]), "lance": ("arms.gltf", ["arm_lance"]),
           "autocannon": ("fighter/fighter.gltf", ["fighter_gun", ("fighter_barrel", SLID)]), "scatter gun": ("arms.gltf", ["arm_scatter", ("arm_scatter_barrel", SLID)]), "rail gun": ("arms.gltf", ["arm_rail", ("arm_rail_barrel", (0, 0, -1.2))]),
           "seekers": ("arms.gltf", ["arm_seekers"]), "swarm": ("arms.gltf", ["arm_swarm"]), "torpedoes": ("arms.gltf", ["arm_torpedo"]), "heavy gun": ("shrike.gltf", ["shrike_gun"])}
PLACES = {"kestrel": ("station/station.gltf", ["station"]), "mine": ("mine.gltf", ["mine"]), "shipyard": ("shipyard.gltf", ["shipyard"]), "nest": ("nest.gltf", ["nest"]),
          "harbour": ("outposts.gltf", ["harbour", "harbour_town"]), "quay": ("outposts.gltf", ["quay"], lambda p: p[:, 2] < 60)}        # without the two lamps that hang far before it; by their files; all others are in outposts.gltf under that name
WARES = ["ore", "ice", "plates", "fuel", "food", "parts"]


def places(system):
    """(name, file) of every station in system.txt."""
    for line in open(system, encoding="utf-8"):
        words = line.split("#")[0].split()
        if len(words) > 1 and words[0] in ("place", "post"):
            yield words[1].lower(), next(w[5:] for w in words if w.startswith("file="))


# ---- Meshes of the game ---------------------------------------------------------------------------
# Only corners and triangles, straight out of the file: Blender's own import would bring the pictures along, and those of the stations do not fit into the memory that this may take.
def read_mesh(file, wanted, keep=None):
    g = json.load(open(file, encoding="utf-8"))
    files = [open(os.path.join(os.path.dirname(file), b["uri"]), "rb").read() for b in g["buffers"]]

    def numbers(which):
        a = g["accessors"][which]
        v = g["bufferViews"][a["bufferView"]]
        data = files[v["buffer"]]
        kind, many = {5126: "<f4", 5125: "<u4", 5123: "<u2"}[a["componentType"]], {"VEC3": 3, "SCALAR": 1}[a["type"]]
        begin, size = v.get("byteOffset", 0) + a.get("byteOffset", 0), np.dtype(kind).itemsize * many
        stride = v.get("byteStride", size)
        if stride == size: return np.frombuffer(data, kind, a["count"] * many, begin).reshape(-1, many)
        rows = np.lib.stride_tricks.as_strided(np.frombuffer(data, np.uint8, offset=begin), (a["count"], size), (stride, 1))
        return np.frombuffer(rows.tobytes(), kind).reshape(-1, many)

    at, corners, first = [], [], 0
    for item in wanted:
        name, moved = (item, (0, 0, 0)) if isinstance(item, str) else item
        mesh = next(g["meshes"][n["mesh"]] for n in g["nodes"] if n.get("name") == name and "mesh" in n)
        for part in mesh["primitives"]:
            p = numbers(part["attributes"]["POSITION"]) + np.array(moved, np.float32)
            at.append(p), corners.append(numbers(part["indices"]).reshape(-1, 3).astype(np.int64) + first)
            first += len(p)
    at, corners = np.concatenate(at), np.concatenate(corners)
    if keep: corners = corners[keep(at)[corners].all(1)]
    return np.stack([at[:, 0], -at[:, 2], at[:, 1]], 1), corners           # up is z here


def from_triangles(at, corners):
    mesh = bpy.data.meshes.new("thing")
    mesh.vertices.add(len(at)), mesh.loops.add(3 * len(corners)), mesh.polygons.add(len(corners))
    mesh.vertices.foreach_set("co", at.astype(np.float32).ravel()), mesh.loops.foreach_set("vertex_index", corners.astype(np.int32).ravel())
    mesh.polygons.foreach_set("loop_start", np.arange(0, 3 * len(corners), 3, np.int32))
    mesh.update(calc_edges=True)
    return mesh


# ---- Wares ------------------------------------------------------------------------------------------
# Small models that are only for these pictures: one has to know each of them at the size of a thumb nail.
class Made:
    def __init__(self): self.bm = bmesh.new()

    def box(self, middle, size, turned=None):
        m = Matrix.Translation(middle) @ (turned or Matrix()) @ Matrix.Diagonal((*size, 1))
        bmesh.ops.create_cube(self.bm, size=1, matrix=m)

    def round(self, profile, at=Matrix(), many=48):
        """Turned around x: profile of (x, radius)."""
        rows = [[self.bm.verts.new(at @ Vector((x, r * math.cos(2 * math.pi * i / many), r * math.sin(2 * math.pi * i / many)))) for x, r in profile] for i in range(many)]
        for i in range(many):
            for k in range(len(profile) - 1):
                corners = list(dict.fromkeys((rows[i][k], rows[(i + 1) % many][k], rows[(i + 1) % many][k + 1], rows[i][k + 1])))
                self.bm.faces.new(corners)

    def rod(self, a, b, r, many=10):
        a, b = Vector(a), Vector(b)
        way = b - a
        self.round([(0, 0.0001), (0, r), (way.length, r), (way.length, 0.0001)], Matrix.Translation(a) @ way.to_track_quat("X", "Z").to_matrix().to_4x4(), many)

    def hull(self, points):
        new = [self.bm.verts.new(p) for p in points]
        out = bmesh.ops.convex_hull(self.bm, input=new, use_existing_faces=False)
        inner = [v for v in set(out["geom_interior"]) | set(out["geom_unused"]) if isinstance(v, bmesh.types.BMVert)]
        bmesh.ops.delete(self.bm, geom=inner, context="VERTS")
        bmesh.ops.dissolve_limit(self.bm, angle_limit=math.radians(4), verts=[v for v in new if v.is_valid], edges=list({e for v in new if v.is_valid for e in v.link_edges}))

    def done(self):
        mesh = bpy.data.meshes.new("ware")
        self.bm.to_mesh(mesh), self.bm.free()
        return mesh


def ore():
    """Three lumps, broken out of a rock: many faces, and dents where more has broken off."""
    dice, m = random.Random(4), Made()
    for middle, size, many in (((-0.55, 0.15, 0.66), (0.98, 0.80, 0.78), 46), ((0.86, 0.45, 0.42), (0.60, 0.55, 0.50), 30), ((0.42, -0.86, 0.32), (0.52, 0.44, 0.38), 26)):
        ways = []
        for _ in range(4000):
            p = Vector([dice.gauss(0, 1) for _ in range(3)]).normalized()
            if len(ways) < many and all((p - o).length > 2.9 / math.sqrt(many) for o in ways): ways.append(p)
        ball = [m.bm.verts.new(p) for p in ways]
        faces = [f for f in bmesh.ops.convex_hull(m.bm, input=ball)["geom"] if isinstance(f, bmesh.types.BMFace)]
        dents = [Vector([dice.gauss(0, 1) for _ in range(3)]).normalized() for _ in range(5)]
        for v in ball:
            deep = sum(0.20 for d in dents if (v.co - d).length < 0.62)
            v.co = Vector(middle) + Vector([c * s for c, s in zip(v.co, size)]) * (dice.uniform(0.86, 1.10) - deep)
        assert faces
    return m.done()


def ice():
    """A block that somebody has sawn, with corners chipped off."""
    m, half, dice = Made(), (1.0, 0.74, 0.66), random.Random(5)
    bmesh.ops.create_cube(m.bm, size=2, matrix=Matrix.Diagonal((*half, 1)))
    for way, deep in (((1, 1, 1), 0.24), ((-1, 1, 1), 0.10), ((1, -1, 1), 0.13), ((1, 1, -1), 0.12), ((-1, 1, -1), 0.17), ((-1, -1, 1), 0.20), ((0.35, 1, 1), 0.075), ((1, 1, 0.15), 0.05)):
        n = Vector([w * dice.uniform(0.8, 1.2) for w in way]).normalized()
        farthest = sum(abs(a) * h for a, h in zip(n, half))
        cut = bmesh.ops.bisect_plane(m.bm, geom=m.bm.verts[:] + m.bm.edges[:] + m.bm.faces[:], plane_co=n * (farthest - deep), plane_no=n, clear_outer=True)
        bmesh.ops.contextual_create(m.bm, geom=[e for e in cut["geom_cut"] if isinstance(e, bmesh.types.BMEdge)])
    return m.done()


def plates():
    """A stack of rolled plates on two beams, and two straps around it."""
    dice, m = random.Random(3), Made()
    for y in (-0.62, 0.62): m.box((0, y, 0.07), (2.1, 0.16, 0.14))
    z = 0.14
    for _ in range(7):
        thick = 0.095
        m.box((dice.uniform(-0.05, 0.05), dice.uniform(-0.035, 0.035), z + thick / 2), (2.5, 1.7, thick))
        z += thick + 0.028
    top = z - 0.02
    for x in (-0.72, 0.72):
        for middle, size in (((x, 0, top + 0.012), (0.13, 1.84, 0.03)), ((x, 0.91, top / 2 + 0.06), (0.13, 0.03, top - 0.12)), ((x, -0.91, top / 2 + 0.06), (0.13, 0.03, top - 0.12))): m.box(middle, size)
        m.box((x, 0.28, top + 0.05), (0.22, 0.30, 0.09))           # its buckle
    return m.done()


def fuel():
    """A pressure tank that lies in a frame, as such tanks travel."""
    m, long, r = Made(), 1.28, 0.66
    profile = [(-long - 0.30 * math.cos(a), max(r * math.sin(a), 0.0001)) for a in np.linspace(0, math.pi / 2, 7)]
    profile += [(-long + 0.02, r + 0.035), (-long + 0.10, r + 0.035), (-long + 0.10, r)]
    half = [(x, q) for x, q in profile]
    body = half + [(-0.42, r), (-0.42, r + 0.04), (-0.34, r + 0.04), (-0.34, r), (0.34, r), (0.34, r + 0.04), (0.42, r + 0.04), (0.42, r)] + [(-x, q) for x, q in reversed(half)]
    m.round(body, Matrix.Translation((0, 0, 0.80)))
    x, y, top, w = 1.72, 0.80, 1.60, 0.11
    for sx in (-1, 1):
        for sy in (-1, 1): m.box((sx * x, sy * y, top / 2), (w, w, top))
        for z in (w / 2, top - w / 2): m.box((sx * x, 0, z), (w, 2 * y, w))
    for sy in (-1, 1):
        for z in (w / 2, top - w / 2): m.box((0, sy * y, z), (2 * x, w, w))
    for sx in (-1, 1): m.box((sx * 0.85, 0, 0.16), (0.14, 1.25, 0.22))          # what it lies on
    m.round([(0, 0.0001), (0, 0.17), (0.05, 0.17), (0.05, 0.12), (0.20, 0.12), (0.20, 0.0001)], Matrix.Translation((0, 0, 1.44)) @ Matrix.Rotation(-math.pi / 2, 4, "Y"), 24)
    m.round([(-0.03, 0.14), (-0.03, 0.19), (0.03, 0.19), (0.03, 0.14), (-0.03, 0.14)], Matrix.Translation((0, 0, 1.76)) @ Matrix.Rotation(math.pi / 2, 4, "Y"), 24)
    m.box((0, 0, 1.76), (0.30, 0.03, 0.03)), m.rod((0, 0, 1.6), (0, 0, 1.78), 0.03)
    return m.done()


def food():
    """A tray in which plants stand in rows, as they come out of a farm."""
    dice, m = random.Random(7), Made()
    x, y, high, w = 1.55, 0.95, 0.42, 0.07
    for sy in (-1, 1): m.box((0, sy * y, high / 2), (2 * x + w, w, high)), m.box((0, sy * (y + 0.03), high - 0.03), (2 * x + 0.2, 0.13, 0.06))
    for sx in (-1, 1): m.box((sx * x, 0, high / 2), (w, 2 * y, high)), m.box((sx * (x + 0.03), 0, high - 0.03), (0.13, 2 * y + 0.19, 0.06))
    m.box((0, 0, high - 0.12), (2 * x, 2 * y, 0.03))
    for column in range(3):
        for row in range(2):
            foot = Vector(((column - 1) * 1.0, (row - 0.5) * 0.92, high - 0.10))
            m.rod(foot, foot + Vector((0, 0, 0.62)), 0.035, 8)
            for ring, (many, long, up, above) in enumerate(((5, 0.62, 0.55, 0.0), (4, 0.56, 0.62, 0.30), (3, 0.44, 0.85, 0.58))):
                for i in range(many):
                    a = 2 * math.pi * (i + 0.5 * ring) / many + dice.uniform(-0.15, 0.15)
                    out, side = Vector((math.cos(a), math.sin(a), 0)), Vector((-math.sin(a), math.cos(a), 0))
                    spine, at, lean = [], foot + 0.02 * out + Vector((0, 0, above)), up
                    for k in range(7):
                        spine.append(at.copy())
                        at = at + long / 6 * (math.cos(lean) * out + math.sin(lean) * Vector((0, 0, 1)))
                        lean -= 0.24
                    wide = [0.03, 0.10, 0.16, 0.19, 0.18, 0.12, 0.0]
                    left = [m.bm.verts.new(p + side * q + Vector((0, 0, 0.35 * q))) for p, q in zip(spine, wide)]
                    middle = [m.bm.verts.new(p) for p in spine]
                    right = [m.bm.verts.new(p - side * q + Vector((0, 0, 0.35 * q))) for p, q in zip(spine, wide)]
                    for k in range(6):
                        for a_, b_ in ((left, middle), (middle, right)): m.bm.faces.new((a_[k], b_[k], b_[k + 1], a_[k + 1]))
    return m.done()


def parts():
    """A shaft, and on it a gear wheel, a bearing taken apart, and a seal."""
    m = Made()

    def ring(x0, x1, inner, outer): m.round([(x0, inner), (x0, outer), (x1, outer), (x1, inner), (x0, inner)], many=64)

    points = [(2 * math.pi * (i + f) / 22, r) for i in range(22) for f, r in ((0, 1.35), (0.22, 1.35), (0.34, 1.62), (0.66, 1.62), (0.78, 1.35))]
    rows = [[m.bm.verts.new((x, r * math.cos(a), r * math.sin(a))) for a, r in line] for x in (-3.5, -2.6) for line in (points, [(a, 0.55) for a, _ in points])]
    for i in range(len(points)):
        j = (i + 1) % len(points)
        for a, b in ((0, 2), (3, 1), (1, 0), (2, 3)): m.bm.faces.new((rows[a][i], rows[a][j], rows[b][j], rows[b][i]))
    ring(-2.6, -2.35, 0.55, 0.85)
    m.round([(-1.35, 1.25), (-1.35, 1.6), (-1.28, 1.66), (-0.62, 1.66), (-0.55, 1.6), (-0.55, 1.25), (-0.75, 1.25), (-0.8, 1.32), (-1.1, 1.32), (-1.15, 1.25), (-1.35, 1.25)], many=64)
    ring(0.15, 0.35, 1.02, 1.12), ring(0.65, 0.85, 1.02, 1.12)
    for i in range(11):
        a = 2 * math.pi * i / 11
        bmesh.ops.create_uvsphere(m.bm, u_segments=16, v_segments=10, radius=0.235, matrix=Matrix.Translation((0.5, 1.07 * math.cos(a), 1.07 * math.sin(a))))
    m.round([(1.4, 0.55), (1.4, 0.9), (1.6, 0.9), (1.65, 0.82), (1.95, 0.82), (2.0, 0.9), (2.2, 0.9), (2.2, 0.55), (1.4, 0.55)], many=64)
    ring(2.75, 2.95, 0.55, 1.3), ring(2.95, 3.1, 0.55, 0.75)
    for x0, x1, r in ((-4.4, -3.5, 0.42), (-2.35, -1.35, 0.42), (-0.55, 0.4, 0.42), (0.6, 1.4, 0.42), (2.2, 2.75, 0.42), (3.1, 4.5, 0.42), (4.5, 4.75, 0.3)): m.round([(x0, 0.0001), (x0, r), (x1, r), (x1, 0.0001)], many=64)
    return m.done()


# ---- From a mesh to a picture ------------------------------------------------------------------------
def passes(mesh, around, up, behind):
    """How each pixel faces the eye, and how near it is, from -1 to 1 in the ball around the thing; where there is something. behind: of what looks away from the eye only, as if one could see through the front."""
    for o in list(bpy.data.objects): bpy.data.objects.remove(o)
    thing = bpy.data.objects.new("thing", mesh)
    s = bpy.context.scene
    s.collection.objects.link(thing)
    at = np.empty(3 * len(mesh.vertices), np.float32)
    mesh.vertices.foreach_get("co", at)
    at = at.reshape(-1, 3)
    a, e = math.radians(around), math.radians(up)
    to = Vector((math.sin(a) * math.cos(e), math.cos(a) * math.cos(e), math.sin(e)))
    turned = to.to_track_quat("Z", "Y").to_matrix()
    seen = at @ np.array(turned, np.float32)                                    # as the eye sees it: right, up, towards it
    low, high = seen.min(0), seen.max(0)
    half = float(max(high[0] - low[0], high[1] - low[1])) / 2 / FIT                     # it does not turn, so it may fill its square
    middle = turned @ Vector([float(c) for c in (low + high) / 2])
    deep = max(half, float(high[2] - low[2]) / 2)
    cam = bpy.data.objects.new("eye", bpy.data.cameras.new("eye"))
    s.collection.objects.link(cam)
    s.camera = cam
    cam.location, cam.rotation_euler = middle + 3 * deep * to, turned.to_euler()
    cam.data.type, cam.data.ortho_scale, cam.data.clip_start, cam.data.clip_end = "ORTHO", 2 * half, 0.01 * deep, 10 * deep
    r = s.render
    r.engine, r.threads_mode, r.threads = "CYCLES", "FIXED", 4
    s.cycles.device, s.cycles.samples, s.cycles.use_denoising, s.cycles.max_bounces, s.cycles.transparent_max_bounces = "CPU", 1, False, 0, 64
    r.film_transparent, r.filter_size, s.cycles.pixel_filter_type = True, 0.01, "BOX"
    r.resolution_x = r.resolution_y = CELL * FINER
    r.resolution_percentage = 100
    r.image_settings.file_format, r.image_settings.color_mode, r.image_settings.color_depth = "OPEN_EXR", "RGBA", "32"
    m = bpy.data.materials.new("says")
    m.use_nodes = True
    n, l = m.node_tree.nodes, m.node_tree.links
    n.clear()
    out, light, all_, geometry, view, eye, split = (n.new("ShaderNode" + k) for k in ("OutputMaterial", "Emission", "CombineXYZ", "NewGeometry", "VectorTransform", "CameraData", "SeparateXYZ"))
    view.vector_type, view.convert_from, view.convert_to = "NORMAL", "WORLD", "CAMERA"
    l.new(geometry.outputs["True Normal"], view.inputs[0]), l.new(view.outputs[0], split.inputs[0])
    l.new(split.outputs[0], all_.inputs[0]), l.new(split.outputs[1], all_.inputs[1]), l.new(eye.outputs["View Z Depth"], all_.inputs[2])
    l.new(all_.outputs[0], light.inputs[0])
    last = light.outputs[0]
    if behind:                                                                  # which side is the front is not known of every mesh, so: the last thing that the eye would meet
        mix, clear, farther = n.new("ShaderNodeMixShader"), n.new("ShaderNodeBsdfTransparent"), None
        l.new(geometry.outputs["Backfacing"], mix.inputs[0]), l.new(clear.outputs[0], mix.inputs[1]), l.new(light.outputs[0], mix.inputs[2])
        last = mix.outputs[0]
    l.new(last, out.inputs[0])
    bpy.context.view_layer.material_override = m
    file = os.path.join(bpy.app.tempdir, "pass.exr")
    r.filepath = file
    bpy.ops.render.render(write_still=True)
    image = bpy.data.images.load(file)
    image.colorspace_settings.name = "Non-Color"
    p = np.empty(len(image.pixels), np.float32)
    image.pixels.foreach_get(p)
    bpy.data.images.remove(image), bpy.data.materials.remove(m), os.remove(file)
    p = p.reshape(CELL * FINER, CELL * FINER, 4)
    there = p[..., 3] > 0.5
    x, y = p[..., 0], p[..., 1]                                                 # of a back face Blender turns the normal to the eye by itself
    return np.stack([x, y, np.sqrt(np.clip(1 - x * x - y * y, 0, 1))], -1) * there[..., None], np.where(there, (3 * deep - p[..., 2]) / half, -9), there


def beside(a, across, by, outside=0):
    """The same picture, moved: what lies `by` pixels farther right (1) or up (0); outside is nothing."""
    out = np.roll(a, -by, across)
    edge = [slice(None)] * a.ndim
    edge[across] = slice(-by, None) if by > 0 else slice(None, -by)
    out[tuple(edge)] = outside
    return out


def lines(n, near, there, outline=True):
    """Between neighbours: what hologram_lines.slang calls `between`. Nothing moves here, so what is on a thing may be drawn stronger than on a ship that turns. The lines are as wide as those there, for more pixels."""
    step, edge = 2 / (CELL * FINER), np.zeros(near.shape, np.float32)
    flat = np.maximum(n[..., 2], 0.05)
    for across in (0, 1):
        slope = n[..., 1 - across] / flat                                       # x to the right, y up
        for by in (1, -1):
            q, far, also = beside(n, across, by), beside(near, across, by, -9), beside(there, across, by)
            other = q[..., 1 - across] / np.maximum(q[..., 2], 0.05)
            apart = np.minimum(np.abs(far - (near - slope * by * step)), np.abs(near - (far + other * by * step)))
            line = np.maximum(0.75 * np.clip(1.9 * (0.5 * np.linalg.norm(n - q, axis=-1) - 0.08), 0, 1), np.clip(35 * (apart - 0.008), 0, 1))
            edge = np.maximum(edge, np.where(there & also, line, (there != also) * float(outline)))
    wide = edge
    for by, much in ((1, 1.0), (2, 0.5)):
        for across in (0, 1):
            for side in (by, -by): wide = np.maximum(wide, much * beside(edge, across, side))
    return wide


def draw(mesh, around, up, clear):
    n, near, there = passes(mesh, around, up, False)
    light = np.maximum(lines(n, near, there), there * (0.10 + 0.22 * (1 - n[..., 2])))
    if clear:                                                                   # ice: one sees its edges on the other side
        light = np.maximum(light, there * np.minimum(0.6 * lines(*passes(mesh, around, up, True), outline=False) + 0.10, 1))
    small = light.reshape(CELL, FINER, CELL, FINER).mean((1, 3))
    # Where lines stand closer than one can tell them apart, as in the lattice of a mast, there would be a plain white patch. There they get darker, so that what is large stays ahead of what is small.
    around_it = small
    for across in (0, 1): around_it = sum(beside(around_it, across, by) for by in range(-4, 5) if by) / 9 + around_it / 9
    small = small / (1 + 1.3 * np.clip(around_it - 0.35, 0, 1))
    return np.round(255 * np.clip(small, 0, 1)).astype(np.uint8)


def write_png(file, grey):
    """Grey, 8 bits; the first row of `grey` is the lowest, as in Blender."""
    import zlib
    rows = grey[::-1]
    raw = b"".join(b"\x02" + (rows[i] - (rows[i - 1] if i else np.zeros_like(rows[0]))).astype(np.uint8).tobytes() for i in range(len(rows)))     # each row as the difference to the one above: mostly 0

    def chunk(kind, data): return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    with open(file, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", rows.shape[1], rows.shape[0], 8, 0, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    assets, more = args[0], dict(a.split("=", 1) for a in args[1:])
    space, only = os.path.join(assets, "models", "space"), set(more["only"].split(",")) if "only" in more else None
    wanted = [("weapon", name, 38 if "gun" in name or name == "autocannon" else 52, 20, where) for name, where in WEAPONS.items()] + [("ware", name, 38, 27, name) for name in WARES]
    wanted += [("place", name, 35, 20, PLACES.get(file, ("outposts.gltf", [file]))) for name, file in places(os.path.join(assets, "game", "system.txt"))]
    wanted += [("ship", name, 38, 20, where) for name, where in SHIPS.items()]
    drawn = []
    for kind, name, around, up, where in wanted:
        if only is not None and name not in only: continue
        mesh = globals()[where]() if kind == "ware" else from_triangles(*read_mesh(os.path.join(space, where[0]), *where[1:]))
        picture = draw(mesh, around, up, name == "ice")
        bpy.data.meshes.remove(mesh)
        print(f"DRAWN {kind} {name}: {100 * (picture > 0).mean():.0f} % of its square, mean {picture[picture > 0].mean():.0f}", flush=True)
        if "look" in more: write_png(os.path.join(more["look"], f"{kind}_{name.replace(' ', '_')}.png"), picture)
        drawn.append((kind, name, picture))
    if only is not None or "look" in more: return
    rows = (len(drawn) + ACROSS - 1) // ACROSS
    sheet = np.zeros((rows * CELL, ACROSS * CELL), np.uint8)
    for i, (_, _, picture) in enumerate(drawn):
        x, y = i % ACROSS * CELL, (rows - 1 - i // ACROSS) * CELL
        sheet[y:y + CELL, x:x + CELL] = picture
    os.makedirs(os.path.join(assets, "ui"), exist_ok=True)
    write_png(os.path.join(assets, "ui", "holo.png"), sheet)
    with open(os.path.join(assets, "ui", "holo.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write(f"# Which square of holo.png is what, from the left and the top: kind, name, column, row. Written by tools/space/holo_pictures.py.\nsize {CELL}\n")
        for i, (kind, name, _) in enumerate(drawn): f.write(f"{kind} {name.replace(' ', '_')} {i % ACROSS} {i // ACROSS}\n")
    print("WRITTEN", len(drawn), "pictures")


main()
