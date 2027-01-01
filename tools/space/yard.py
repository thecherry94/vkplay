"""From bodies to a model for the game: hidden faces out, normals, charts, baking, and the glTF file.

A ship is built once, for x >= 0, and mirrored here. `share` says how a part gets its other side:
  centre  it has none (it lies across the middle)
  both    each side has a texture of its own
  half    both sides use the same texture
  auto    what looks up has its own, what looks down is shared
A part that moves (`moves`: the name of a mesh of its own, `pivots`: around what it turns) is cut, baked and seen as if the rest were not there, and the rest as if it were not: a lid does not
darken the bay under it, and behind a barrel that slides away there is a wall.
A part with tile=True is small: its faces take a piece of plain worn stuff from a strip of the second sheet instead of a chart.
"""
import json
import math
import os
import struct

import bmesh
import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

from shapes import NUMBER, SUBSTANCES

PRIMITIVES = ["hull", "frame", "glass", "glow", "light"]
STRIP = 88 / 2048            # height of the strip of plain stuffs at the bottom of the second sheet
CELLS = len(SUBSTANCES)


MOST_WRONG = 0.005           # square metres, on a ship of any size: a false face of 10 x 10 cm is twice that


def laid_flat(n, looks):
    """The areas of triangles (n: half their cross product) as seen along the normals of the faces they were cut out of. One that crosses itself in its middle has no normal: then as they are."""
    return np.where(np.linalg.norm(looks, axis=1) > 0.5, np.abs((n * looks).sum(axis=1)), np.linalg.norm(n, axis=1))


def folded(thing):
    """How much its faces of four corners lie over themselves, whichever way one cuts them in two: where a sleeve bends they do, and may. One with a dent in it has a way that fits."""
    c = [thing.data.vertices[i].co[:] for p in thing.data.polygons if len(p.vertices) == 4 for i in p.vertices]
    c = np.array(c, float).reshape(-1, 4, 3)
    half = lambda i, j, k: np.cross(c[:, j] - c[:, i], c[:, k] - c[:, i]) / 2
    own = half(0, 1, 2) + half(0, 2, 3)
    flat = np.linalg.norm(own, axis=1)
    looks = np.where(flat > 1e-12, 1, 0)[:, None] * own / np.maximum(flat, 1e-20)[:, None]
    both = [sum(laid_flat(half(*q), looks) for q in way) - flat for way in (((0, 1, 2), (0, 2, 3)), ((1, 2, 3), (1, 3, 0)))]
    return np.where(np.minimum(*both) > 1e-7, np.maximum(*both), 0).sum()


def triangles_of(thing):
    """Its triangles. Corners that are nearly the same are joined before, and faces on one plane merged, which saves many. But a face with a hole in it, or what is left of a flat ring, is now and then filled by that across its middle.
    That shows in the area: then less is joined. If nothing helps, a face crosses itself, and whoever made it has to know. VKPLAY_FALSE_FACES=tell goes on all the same and names every one of them."""
    before, may, least = sum(p.area for p in thing.data.polygons), folded(thing), None
    for joined_, merged, way in ((True, 0.4, "BEAUTY"), (True, 0.4, "EAR_CLIP"), (False, 0.4, "BEAUTY"), (True, 0.05, "BEAUTY"), (False, 0.05, "BEAUTY"), (False, 0, "BEAUTY"), (False, 0, "EAR_CLIP")):
        b = bmesh.new()
        b.from_mesh(thing.data)
        if joined_:
            bmesh.ops.remove_doubles(b, verts=b.verts, dist=2e-4)
            bmesh.ops.dissolve_degenerate(b, edges=b.edges, dist=2e-4)
        if merged:
            bmesh.ops.dissolve_limit(b, angle_limit=math.radians(merged), verts=b.verts, edges=b.edges, delimit={"MATERIAL"})
        b.normal_update()
        whose = b.faces.layers.int.new("whose")
        for i, f in enumerate(b.faces):
            f[whose] = i
        own, looks = np.array([f.calc_area() for f in b.faces]), np.array([f.normal[:] for f in b.faces], float).reshape(-1, 3)
        many, middles = np.array([len(f.verts) for f in b.faces], int), [f.calc_center_median() for f in b.faces]
        bmesh.ops.triangulate(b, faces=b.faces, quad_method="BEAUTY", ngon_method=way)
        b.verts.index_update()
        v = np.array([p.co[:] for p in b.verts], float).reshape(-1, 3)
        t = np.array([[c.index for c in f.verts] for f in b.faces], int).reshape(-1, 3)
        m, of = np.array([f.material_index for f in b.faces], int), np.array([f[whose] for f in b.faces], int)
        b.free()
        n = np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]]) / 2
        # Each triangle laid flat along its face: together they cover it once, also where it is bent.
        over = np.abs(np.bincount(of, laid_flat(n, looks[of]), len(own)) - own)
        much = abs(own.sum() - before) + max(0.0, over.sum() - may)
        good = np.linalg.norm(n, axis=1) > 1e-8
        if much <= MOST_WRONG:
            return v, t[good], m[good]
        if least is None or much < least[0]:
            k = int(over.argmax())
            least = (much, many[k], middles[k], (v, t[good], m[good]))
    says = f"no triangles for a part of {thing.get('tag') or 'no name'}: {1e4 * least[0]:.0f} cm2 are wrong, most of it in a face of {least[1]} corners at " + " ".join(f"{x:.2f}" for x in least[2])
    if os.environ.get("VKPLAY_FALSE_FACES") != "tell":
        raise RuntimeError(says + " (VKPLAY_FALSE_FACES=tell goes on, and names all others as well)")
    print("FALSE FACE:", says)
    return least[3]


def corner_normals(v, t, limit=35.0):
    """For every corner the mean of the faces around it that look nearly the same way, large ones count more."""
    n = np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]])
    area = np.linalg.norm(n, axis=1)
    unit = n / np.maximum(area, 1e-20)[:, None]
    corners = t.reshape(-1)
    order = np.argsort(corners, kind="stable")
    face = order // 3
    begins = np.r_[0, np.flatnonzero(np.diff(corners[order])) + 1]
    counts = np.diff(np.r_[begins, len(order)])
    out = np.zeros((len(order), 3))
    c = math.cos(math.radians(limit))
    for many in np.unique(counts):
        rows = begins[counts == many][:, None] + np.arange(many)
        f = face[rows]
        u, w = unit[f], n[f]
        like = np.einsum("kic,kjc->kij", u, u) > c
        out[order[rows]] = np.einsum("kij,kjc->kic", like, w)
    out /= np.maximum(np.linalg.norm(out, axis=1), 1e-20)[:, None]
    return out.reshape(-1, 3, 3)


class Smooth:
    """The normals of a surface before it was cut, so that long thin triangles beside a groove do not dent it."""

    def __init__(self, thing):
        v, t, _ = triangles_of(thing)
        self.v, self.t, self.n = v, t, corner_normals(v, t, 40)
        self.tree = BVHTree.FromPolygons([Vector(p) for p in v], [tuple(int(i) for i in f) for f in t])
        f = np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]])
        self.face = f / np.linalg.norm(f, axis=1)[:, None]

    def lay_on(self, v, t, normals):
        f = np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]])
        f /= np.maximum(np.linalg.norm(f, axis=1), 1e-20)[:, None]
        for k in range(len(t)):
            middle = v[t[k]].mean(axis=0)
            for c in range(3):
                p = v[t[k, c]]
                q, _, i, away = self.tree.find_nearest(Vector(p * 0.985 + middle * 0.015), 0.004)
                if i is None or self.face[i] @ f[k] < 0.9:
                    continue
                a, b, d = self.v[self.t[i]]
                m = np.column_stack((b - a, d - a))
                w = np.linalg.lstsq(m, np.array(q) - a, rcond=None)[0]
                n = (1 - w.sum()) * self.n[i, 0] + w[0] * self.n[i, 1] + w[1] * self.n[i, 2]
                normals[k, c] = n / np.linalg.norm(n)


class Ship:
    def __init__(self, name):
        self.name, self.parts = name, []
        self.moving, self.pivots = [], {}                   # names of what moves, and the point of each that becomes its origin

    def add(self, thing, part, sheet="hull", share="centre", tile=False, skin=None, weight=1.0, limit=35.0, moves=None):
        if moves and moves not in self.moving:
            self.moving.append(moves)
        for one in thing if isinstance(thing, (list, tuple)) else [thing]:
            self.parts.append(dict(thing=one, part=part, sheet=sheet, share=share, tile=tile, skin=skin, weight=weight, limit=limit, moves=self.moving.index(moves) + 1 if moves else 0))

    # ------------------------------------------------------------ all triangles in one place
    def gather(self, cull=True, log=print):
        names = []
        rows = dict(at=[], normal=[], stuff=[], part=[], tile=[], weight=[], sheet=[], share=[], vertex=[], moves=[])
        many = 0
        for p in self.parts:
            v, t, m = triangles_of(p["thing"])
            if len(t) == 0:
                continue
            n = corner_normals(v, t, p["limit"])
            if p["skin"] is not None:
                p["skin"].lay_on(v, t, n)
            if p["part"] not in names:
                names.append(p["part"])
            k = len(t)
            rows["at"].append(v[t]), rows["normal"].append(n), rows["stuff"].append(m)
            rows["part"].append(np.full(k, names.index(p["part"])))
            rows["tile"].append(np.full(k, p["tile"])), rows["weight"].append(np.full(k, p["weight"]))
            rows["sheet"].append(np.full(k, PRIMITIVES.index(p["sheet"])))
            rows["share"].append(np.full(k, ["centre", "both", "half", "auto"].index(p["share"])))
            rows["vertex"].append(t + many)
            rows["moves"].append(np.full(k, p["moves"]))
            many += len(v)
            bpy.data.objects.remove(p["thing"])         # or it would lie in the light when we bake
        a = {k: np.concatenate(v) for k, v in rows.items()}
        self.names, self.vertices = names, many
        for special in ("glass", "glow", "light"):
            a["sheet"][a["stuff"] == NUMBER[special]] = PRIMITIVES.index(special)
        a["tile"][a["stuff"] == NUMBER["gap"]] = True
        face = np.cross(a["at"][:, 1] - a["at"][:, 0], a["at"][:, 2] - a["at"][:, 0])               # what looks down, or lies deep in a duct, needs less of the texture
        up = face[:, 1] / np.maximum(np.linalg.norm(face, axis=1), 1e-20)
        a["weight"] = a["weight"] * np.where(up < -0.3, 0.62, np.where(up < 0.2, 0.85, 1.0)) * np.where(np.isin(a["stuff"], [NUMBER["duct"], NUMBER["dark"], NUMBER["bay"]]), 0.5, 1.0)
        a["sheet"][a["tile"] & (a["sheet"] == 0)] = 1
        log(f"built: {len(a['stuff'])} triangles on the right side and the middle")
        if cull:
            seen = np.ones(len(a["stuff"]), bool)
            for group in range(len(self.moving) + 1):
                own = a["moves"] == group
                seen[own] = self.seen({k: v[own] for k, v in a.items()})
            a = {k: v[seen] for k, v in a.items()}
            log(f"can be seen: {len(a['stuff'])}")
        self.a = a

    def seen(self, a):
        solid = a["stuff"] != NUMBER["glass"]
        at = a["at"][solid]
        twin = at[a["share"][solid] != 0] * np.array((-1, 1, 1))
        every = np.concatenate((at, twin))
        tree = BVHTree.FromPolygons([Vector(p) for p in every.reshape(-1, 3)], [(3 * i, 3 * i + 1, 3 * i + 2) for i in range(len(every))])
        # directions spread evenly over a half ball
        golden = math.pi * (3 - math.sqrt(5))
        many = 28
        local = [(math.sqrt(1 - ((i + 0.5) / many) ** 2) * math.cos(golden * i), math.sqrt(1 - ((i + 0.5) / many) ** 2) * math.sin(golden * i), (i + 0.5) / many) for i in range(many)][::-1]
        out = np.ones(len(a["stuff"]), bool)
        for k, tri in enumerate(a["at"]):
            if not solid[k]:
                continue
            n = Vector(np.cross(tri[1] - tri[0], tri[2] - tri[0])).normalized()
            u = n.orthogonal().normalized()
            w = n.cross(u)
            middle = tri.mean(axis=0)
            points = [Vector(middle)] + [Vector(0.12 * middle + 0.88 * c) for c in tri] + [Vector(0.52 * tri[i] + 0.44 * tri[i - 1] + 0.04 * tri[i - 2]) for i in range(3)]
            found = False
            for p in points:
                o = p + n * 0.0015
                for x, y, z in local:
                    if tree.ray_cast(o, u * x + w * y + n * z, 30)[0] is None:
                        found = True
                        break
                if found:
                    break
            out[k] = found
        return out

    # ------------------------------------------------------------ both sides
    def sides(self):
        """Adds the other side of everything that has a texture of its own there; what shares one comes at the end (`twins`)."""
        a = self.a
        face = np.cross(a["at"][:, 1] - a["at"][:, 0], a["at"][:, 2] - a["at"][:, 0])
        up = face[:, 1] / np.maximum(np.linalg.norm(face, axis=1), 1e-20) > 0.15
        own = (a["share"] == 1) | ((a["share"] == 3) & up)
        own &= ~a["tile"] & (a["sheet"] < 2)
        a["shared"] = (a["share"] != 0) & ~own
        self.a = self.with_mirror(a, own)

    @staticmethod
    def with_mirror(a, which):
        most = a["vertex"].max() + 1
        b = {k: v[which].copy() for k, v in a.items()}
        b["at"] = b["at"][:, ::-1] * np.array((-1, 1, 1))
        b["normal"] = b["normal"][:, ::-1] * np.array((-1, 1, 1))
        b["vertex"] = b["vertex"][:, ::-1] + most
        if "uv" in b:
            b["uv"] = b["uv"][:, ::-1]
        b["shared"][:] = False
        return {k: np.concatenate((v, b[k])) for k, v in a.items()}

    def twins(self):
        self.a = self.with_mirror(self.a, self.a["shared"])

    # ------------------------------------------------------------ meshes in Blender
    def mesh(self, which, name, uv=None):
        """Triangles as a Blender object, their numbers in the same order."""
        a = self.a
        ids, back = np.unique(a["vertex"][which].reshape(-1), return_inverse=True)
        places = np.zeros((len(ids), 3))
        places[back.reshape(-1)] = a["at"][which].reshape(-1, 3)
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(places.tolist(), [], back.reshape(-1, 3).tolist())
        assert len(mesh.polygons) == int(np.count_nonzero(which)) and mesh.loops[-1].vertex_index == back.reshape(-1)[-1]
        mesh.polygons.foreach_set("use_smooth", [True] * len(mesh.polygons))
        layer = mesh.uv_layers.new(name="UVMap")
        if uv is not None:
            layer.uv.foreach_set("vector", uv[which].astype(np.float32).reshape(-1))
        mesh.normals_split_custom_set(a["normal"][which].reshape(-1, 3).tolist())
        thing = bpy.data.objects.new(name, mesh)
        bpy.context.scene.collection.objects.link(thing)
        return thing

    # ------------------------------------------------------------ the file
    def write(self, folder, materials, images):
        """Five primitives of one mesh, with tangents by MikkTSpace. `materials`: glTF dictionaries in the order of PRIMITIVES; `images`: file names."""
        a = self.a
        data, views, accessors, primitives = bytearray(), [], [], []

        def put(array, kind, target, bounds=False, stride=0):
            while len(data) % 4:
                data.append(0)
            raw = array.tobytes()
            views.append({"buffer": 0, "byteOffset": len(data), "byteLength": len(raw), "target": target})
            data.extend(raw)
            if stride:
                views[-1]["byteStride"] = stride
            what = {"bufferView": len(views) - 1, "componentType": {"f": 5126, "H": 5123, "I": 5125, "h": 5122, "b": 5120}[array.dtype.char], "count": int(array.shape[0]), "type": kind}
            if array.dtype.char in "hb" or kind == "VEC2":
                what["normalized"] = True
            if bounds:
                what["min"], what["max"] = [float(x) for x in array.min(axis=0)], [float(x) for x in array.max(axis=0)]
            accessors.append(what)
            return len(accessors) - 1

        total, points, meshes = 0, 0, []
        for group, number in ((g, n) for g in range(len(self.moving) + 1) for n in range(len(PRIMITIVES))):
            name = PRIMITIVES[number]
            if number == 0:
                primitives, pivot = [], np.array(self.pivots.get(self.moving[group - 1], (0, 0, 0)) if group else (0, 0, 0), float)
                meshes.append({"name": self.moving[group - 1] if group else self.name, "primitives": primitives})
            which = (a["sheet"] == number) & (a["moves"] == group)
            if not which.any():
                continue
            thing = self.mesh(which, name, a["uv"])
            mesh = thing.data
            mesh.calc_tangents(uvmap="UVMap")
            k = len(mesh.loops)
            tangent, sign = np.zeros(k * 3, np.float32), np.zeros(k, np.float32)
            mesh.loops.foreach_get("tangent", tangent), mesh.loops.foreach_get("bitangent_sign", sign)
            tangent = tangent.reshape(-1, 3)
            normal = a["normal"][which].reshape(-1, 3)
            tangent = tangent - normal * np.sum(tangent * normal, axis=1)[:, None]
            long = np.linalg.norm(tangent, axis=1)
            other = np.cross(normal, np.where(np.abs(normal[:, :1]) < 0.7, [[1.0, 0, 0]], [[0, 1.0, 0]]))
            long = np.where(np.repeat(a["tile"][which], 3), 0, long)                        # their normal map is flat: any tangent will do, so one that corners can share
            sign = np.where(np.repeat(a["tile"][which], 3), 1, sign)
            tangent = np.where(long[:, None] > 1e-4, tangent / np.maximum(long, 1e-9)[:, None], other / np.linalg.norm(other, axis=1)[:, None])
            uv = a["uv"][which].reshape(-1, 2)
            row = np.column_stack((np.round(a["at"][which].reshape(-1, 3) - pivot, 5), np.round(normal, 3), np.round(tangent, 2), np.where(sign < 0, -1, 1), np.round(uv, 6)))
            _, first, back = np.unique(row, axis=0, return_index=True, return_inverse=True)
            again = np.empty(len(first), int)                                           # in the order in which the triangles need them
            order = np.argsort(np.array([0]) if len(first) == 1 else first)
            again[order] = np.arange(len(first))
            first, back = first[order], again[back.reshape(-1)]
            place = (a["at"][which].reshape(-1, 3)[first] - pivot).astype(np.float32)
            short = lambda x: np.round(np.clip(x, -1, 1) * 32767).astype(np.int16)          # KHR_mesh_quantization: 28 bytes a corner instead of 48
            t4 = np.round(np.column_stack((tangent[first], np.where(sign[first] < 0, -1, 1))) * 127).astype(np.int8)
            n4 = short(np.column_stack((normal[first], np.zeros(len(first)))))
            uv = np.round(np.clip(np.column_stack((uv[first, 0], 1 - uv[first, 1])), 0, 1) * 65535).astype(np.uint16)
            primitives.append({"attributes": {"POSITION": put(place, "VEC3", 34962, True), "NORMAL": put(n4, "VEC3", 34962, stride=8),
                                              "TANGENT": put(t4, "VEC4", 34962), "TEXCOORD_0": put(uv, "VEC2", 34962)},
                               "indices": put(back.astype(np.uint16 if len(first) < 65535 else np.uint32), "SCALAR", 34963), "material": number})
            total, points = total + k // 3, points + len(first)
            bpy.data.objects.remove(thing)
        used = sorted({x for m in materials for x in ("KHR_materials_transmission", "KHR_materials_emissive_strength") if x in m.get("extensions", {})})
        file = {"asset": {"version": "2.0", "generator": "vkplay tools/space"}, "scene": 0, "scenes": [{"nodes": list(range(len(meshes)))}],
                "nodes": [{"name": m["name"], "mesh": i, **({"translation": [round(float(x), 5) for x in self.pivots[m["name"]]]} if m["name"] in self.pivots else {})} for i, m in enumerate(meshes)],
                "meshes": meshes, "materials": materials,
                "samplers": [{"magFilter": 9729, "minFilter": 9987, "wrapS": 10497, "wrapT": 10497}],
                "textures": [{"sampler": 0, "source": i} for i in range(len(images))], "images": [{"uri": i, "name": i.rsplit(".", 1)[0]} for i in images],
                "buffers": [{"uri": f"{self.name}.bin", "byteLength": len(data)}], "bufferViews": views, "accessors": accessors}
        file["extensionsUsed"] = used + ["KHR_mesh_quantization"]
        file["extensionsRequired"] = ["KHR_mesh_quantization"]
        os.makedirs(folder, exist_ok=True)
        with open(os.path.join(folder, f"{self.name}.bin"), "wb") as f:
            f.write(data)
        with open(os.path.join(folder, f"{self.name}.gltf"), "w") as f:
            json.dump(file, f, indent=1)
            f.write("\n")
        return total, points


def strip_uv(at, stuff):
    """Faces without a chart: laid flat into the cell of their stuff, at the true size where they fit."""
    n = np.cross(at[:, 1] - at[:, 0], at[:, 2] - at[:, 0])
    n /= np.maximum(np.linalg.norm(n, axis=1), 1e-20)[:, None]
    u = at[:, 1] - at[:, 0]
    u /= np.maximum(np.linalg.norm(u, axis=1), 1e-20)[:, None]
    w = np.cross(n, u)
    rel = at - at[:, :1]
    p = np.stack((np.einsum("kij,kj->ki", rel, u), np.einsum("kij,kj->ki", rel, w)), axis=2)
    low, high = p.min(axis=1), p.max(axis=1)
    wide, tall = 1 / CELLS, STRIP
    room = np.array((wide, tall)) * 0.80
    size = np.maximum(high - low, 1e-6)
    scale = np.minimum(1 / 13.0, (room / size).min(axis=1))              # 13 m of the ship along a sheet's side
    size = size * scale[:, None]
    spare = room - size
    chance = np.modf(np.abs(at.sum(axis=(1, 2)) * 91.7)[:, None] * np.array((1.0, 1.61803)))[0]     # somewhere in the cell, always the same place
    begin = np.column_stack((stuff * wide + 0.1 * wide, np.full(len(at), 0.1 * tall))) + spare * chance
    return (p - low[:, None]) * scale[:, None, None] + begin[:, None]
