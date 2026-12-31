"""A glTF file out of bodies whose materials repeat: the picture of each is laid on from the side that a face looks to most, in metres, so nothing is baked and a rivet is as large on a cockpit as on a
station. Used by cockpit.py and corvette.py, inside Blender.

A material: name, colour, metal, rough (factors on the pictures), picture (three files: _base, _normal, _orm) or None, metres that it repeats after, emission (r, g, b, strength) or None.
"""
import json
import os

import numpy as np

from shapes import SUBSTANCES
from yard import corner_normals, triangles_of


class File:
    def __init__(self):
        self.data, self.views, self.accessors, self.meshes, self.nodes = bytearray(), [], [], [], []

    def put(self, a, kind, target, normalized=False, stride=None, bounds=False, as_type=None):
        a = np.ascontiguousarray(a)
        while len(self.data) % 4:
            self.data.append(0)
        view = {"buffer": 0, "byteOffset": len(self.data), "byteLength": a.nbytes, "target": target}
        if stride:
            view["byteStride"] = stride
        self.data += a.tobytes()
        self.views.append(view)
        code = {np.dtype(np.float32): 5126, np.dtype(np.uint32): 5125, np.dtype(np.uint16): 5123, np.dtype(np.int16): 5122, np.dtype(np.int8): 5120}[a.dtype]
        one = {"bufferView": len(self.views) - 1, "componentType": code, "count": len(a), "type": as_type or kind}
        if normalized:
            one["normalized"] = True
        if bounds:
            one["min"], one["max"] = [float(x) for x in a.min(axis=0)], [float(x) for x in a.max(axis=0)]
        self.accessors.append(one)
        return len(self.accessors) - 1

    def primitive(self, v, n, g, uv, material):
        """Corners, three to a triangle; those that are alike are kept once. g: which way the picture runs, and its hand."""
        q = np.concatenate((np.round(v * 65536).astype(np.int64), np.round(n * 32767).astype(np.int64), np.round(g * 127).astype(np.int64), np.round(uv * 65536).astype(np.int64)), axis=1)
        _, some, back = np.unique(q, axis=0, return_index=True, return_inverse=True)
        normal = np.zeros((len(some), 4), np.int16)
        normal[:, :3] = np.round(n[some] * 32767)
        return {"attributes": {"POSITION": self.put(v[some].astype(np.float32), "VEC3", 34962, bounds=True), "NORMAL": self.put(normal, "VEC4", 34962, True, 8, as_type="VEC3"),
                               "TANGENT": self.put(np.round(g[some] * 127).astype(np.int8), "VEC4", 34962, True), "TEXCOORD_0": self.put(uv[some].astype(np.float32), "VEC2", 34962)},
                "indices": self.put(back.reshape(-1).astype(np.uint32), "SCALAR", 34963), "material": material}

    def mesh(self, name, primitives):
        self.meshes.append({"name": name, "primitives": primitives})
        self.nodes.append({"name": name, "mesh": len(self.meshes) - 1})


def boxed(v, n, long):
    """The picture is laid on from whichever side a triangle looks to most. Returns uv and tangent."""
    f = n.reshape(-1, 3, 3).sum(axis=1)
    side = np.abs(f).argmax(axis=1)
    sign_ = np.sign(f[np.arange(len(f)), side])
    side, sign_ = np.repeat(side, 3), np.repeat(sign_, 3)
    u, w = np.zeros((len(v), 3)), np.zeros((len(v), 3))
    u[side == 0, 2], w[side == 0, 1] = -sign_[side == 0], 1
    u[side == 1, 0], w[side == 1, 2] = 1, -sign_[side == 1]
    u[side == 2, 0], w[side == 2, 1] = sign_[side == 2], 1
    uv = np.stack(((v * u).sum(axis=1) / long, -(v * w).sum(axis=1) / long), axis=1)
    g = u - n * (u * n).sum(axis=1)[:, None]
    g /= np.maximum(np.linalg.norm(g, axis=1), 1e-9)[:, None]
    hand = np.sign((np.cross(n, g) * w).sum(axis=1))
    return uv, np.concatenate((g, np.where(hand < 0, -1, 1)[:, None]), axis=1)


def primitives_of(file, things, signs, numbers, stuffs, plates=None, corners=None, needs=None, limit=40):
    """stuffs: substance -> material; signs: (four corners, name) with their place on the picture of plates by `corners`. needs: the substances this mesh must have, all of them, since things that take each other's place need equally many."""
    rows = {}
    for thing in things:
        v, t, m = triangles_of(thing)
        if len(t) == 0:
            continue
        n = corner_normals(v, t, limit)
        for k in np.unique(m):
            rows.setdefault(SUBSTANCES[k], []).append((v[t[m == k]].reshape(-1, 3), n[m == k].reshape(-1, 3)))
    assert needs is None or set(rows) == set(needs), (set(rows), needs)
    out = []
    for stuff in stuffs:
        if stuff in rows:
            v, n = (np.concatenate([r[i] for r in rows[stuff]]) for i in (0, 1))
            uv, g = boxed(v, n, stuffs[stuff][5])
            out.append(file.primitive(v, n, g, uv, numbers[stuff]))
    if signs:
        v, n, g, uv = [], [], [], []
        for c, name in signs:
            c = [np.array(p) for p in c]
            u0, v0, u1, v1 = corners(name)
            face = np.cross(c[1] - c[0], c[3] - c[0])
            along = (c[1] - c[0]) / np.linalg.norm(c[1] - c[0])
            for i in (0, 1, 2, 0, 2, 3):
                v.append(c[i]), n.append(face / np.linalg.norm(face)), g.append((*along, 1.0)), uv.append(((u0, v1), (u1, v1), (u1, v0), (u0, v0))[i])
        out.append(file.primitive(np.array(v), np.array(n), np.array(g), np.array(uv), numbers[plates]))
    return out


class Materials:
    """The lists of materials, textures and images of a file, and which number a material has."""

    def __init__(self):
        self.materials, self.textures, self.images, self.numbers = [], [], [], {}

    def picture(self, uri, name):
        if uri not in [i["uri"] for i in self.images]:
            self.images.append({"uri": uri, "name": name}), self.textures.append({"sampler": 0, "source": len(self.images) - 1})
        return {"index": [i["uri"] for i in self.images].index(uri)}

    def put(self, key, material):
        self.numbers[key] = len(self.materials)
        self.materials.append(material)

    def stuff(self, key, what, folder, prefix):
        name, colour, metal, rough, pic, _, light = what
        m = {"name": name, "pbrMetallicRoughness": {"baseColorFactor": [*colour, 1], "metallicFactor": metal, "roughnessFactor": rough}}
        if pic:
            m["pbrMetallicRoughness"]["baseColorTexture"] = self.picture(f"{folder}/{pic}_base.png", f"{prefix} {pic} base")
            m["pbrMetallicRoughness"]["metallicRoughnessTexture"] = self.picture(f"{folder}/{pic}_orm.png", f"{prefix} {pic} orm")
            m["normalTexture"] = self.picture(f"{folder}/{pic}_normal.png", f"{prefix} {pic} normal")
        if light:
            m["emissiveFactor"], m["extensions"] = list(light[:3]), {"KHR_materials_emissive_strength": {"emissiveStrength": light[3]}}
        self.put(key, m)


def write(file, kinds, folder, name, program):
    out = {"asset": {"version": "2.0", "generator": f"vkplay tools/space/{program}"}, "scene": 0, "scenes": [{"nodes": list(range(len(file.nodes)))}], "nodes": file.nodes, "meshes": file.meshes, "materials": kinds.materials,
           "samplers": [{"magFilter": 9729, "minFilter": 9987, "wrapS": 10497, "wrapT": 10497}], "textures": kinds.textures, "images": kinds.images, "buffers": [{"uri": f"{name}.bin", "byteLength": len(file.data)}],
           "bufferViews": file.views, "accessors": file.accessors, "extensionsUsed": ["KHR_mesh_quantization", "KHR_materials_emissive_strength", *(["KHR_materials_transmission", "KHR_materials_ior"] if any("KHR_materials_transmission" in m.get("extensions", {}) for m in kinds.materials) else [])], "extensionsRequired": ["KHR_mesh_quantization"]}
    with open(os.path.join(folder, f"{name}.gltf"), "w") as f:
        f.write(json.dumps(out, indent=1) + "\n")
    with open(os.path.join(folder, f"{name}.bin"), "wb") as f:
        f.write(file.data)
    for m in file.meshes:
        print(m["name"], len(m["primitives"]), "materials,", sum(file.accessors[p["indices"]]["count"] for p in m["primitives"]) // 3, "triangles")
    print(f"{len(file.data) / 1e6:.1f} MB")
