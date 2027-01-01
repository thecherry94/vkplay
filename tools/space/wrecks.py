"""What is left of our ships: each is torn into eight pieces, burnt, with an inner side and jagged edges. No Blender, only numpy.
  python3 tools/space/wrecks.py assets/models/space [--check]
writes wrecks.gltf and wrecks.bin beside the ships' folders; it uses their textures. The same input gives the same files; --check only compares.
"""
import json
import os
import struct
import sys

import numpy as np

SHIPS = {"fighter": 1.0, "skua": 1.0, "marabou": 1.8}       # and how coarse: a piece of the heavy ship is larger, and seen from farther away
PIECES = 8
CELLS, STRIP = 20, 88 / 2048                                # of the strip with plain stuffs on the sheet `frame`, see yard.py
KIND = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
WIDE = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}


def read(file, data, number):
    a = file["accessors"][number]
    v = file["bufferViews"][a["bufferView"]]
    kind, n = np.dtype(KIND[a["componentType"]]), WIDE[a["type"]]
    step, begin = v.get("byteStride", kind.itemsize * n), v.get("byteOffset", 0) + a.get("byteOffset", 0)
    rows = np.lib.stride_tricks.as_strided(np.frombuffer(data, np.uint8, offset=begin), (a["count"], kind.itemsize * n), (step, 1)).copy()
    out = rows.view(kind).reshape(a["count"], n)
    return out / float(np.iinfo(kind).max) if a.get("normalized") else out.astype(np.int64 if a["type"] == "SCALAR" else np.float64)


def noise(p):
    """Smooth, from -1 to 1 or so: a few waves across each other."""
    out = np.zeros(len(p))
    for k, (way, much) in enumerate((((1.1, 0.7, -0.4), 1.0), ((-0.6, 1.3, 0.9), 0.8), ((2.3, -1.1, 1.7), 0.6), ((-1.9, 2.9, 2.2), 0.45), ((4.1, 3.3, -3.7), 0.35))):
        out += much * np.sin(p @ np.array(way) + 1.7 * k)
    return out / 1.6


def large_things(at, least):
    """Which triangles belong to something that hangs together and is not small: pipes and bolts would only cost."""
    _, ids = np.unique(np.round(at.reshape(-1, 3), 4), axis=0, return_inverse=True)
    t = ids.reshape(-1, 3)
    root = np.arange(t.max() + 1)
    while True:                                             # every corner takes the least number that any of its triangles has, until nothing changes
        low = root[t].min(axis=1)
        new = root.copy()
        np.minimum.at(new, t.reshape(-1), np.repeat(low, 3))
        new = new[new]
        if (new == root).all():
            break
        root = new
    group = root[t[:, 0]]
    lo, hi = np.full((len(root), 3), 1e9), np.full((len(root), 3), -1e9)
    np.minimum.at(lo, group, at.min(axis=1)), np.maximum.at(hi, group, at.max(axis=1))
    return (np.sort(hi - lo, axis=1)[:, 1] > least)[group]


def finer(corners, longest):
    """Cuts every edge that is longer, at its middle, on both sides of it alike. corners: (triangles, 3, numbers), the place first."""
    while True:
        edge = np.linalg.norm(corners[:, [1, 2, 0], :3] - corners[:, :, :3], axis=2)
        worst = edge.argmax(axis=1)
        cut = edge[np.arange(len(edge)), worst] > longest
        if not cut.any():
            return corners
        c, k = corners[cut], worst[cut]
        rows = np.arange(len(c))
        a, b, o = c[rows, k], c[rows, (k + 1) % 3], c[rows, (k + 2) % 3]
        m = (a + b) / 2
        corners = np.concatenate((corners[~cut], np.stack((a, m, o), 1), np.stack((m, b, o), 1)))


# book-begin: torn
def torn(at, unit, seed):
    """For each triangle the number of its piece, or -1: gone. Eight places far apart; each triangle goes to the nearest, as noise sees it, and where two are about as near it burnt away."""
    middle = at.mean(axis=1)
    flat = middle * np.array((1.0, 1.4, 0.8))
    seeds = [int(np.random.default_rng(seed).integers(len(at)))]
    while len(seeds) < PIECES:
        away = np.min([np.linalg.norm(flat - flat[s], axis=1) for s in seeds], axis=0)
        seeds.append(int(away.argmax()))
    places = flat[seeds]
    for _ in range(6):
        near = np.argmin(((flat[:, None] - places[None]) ** 2).sum(axis=2), axis=1)
        places = np.array([flat[near == k].mean(axis=0) if (near == k).any() else places[k] for k in range(PIECES)])
    way = np.stack([np.linalg.norm(flat - p, axis=1) + 0.55 * unit * noise(middle / unit * 1.6 + 5.0 * k) for k, p in enumerate(places)], 1)
    order = np.sort(way, axis=1)
    return np.where(order[:, 1] - order[:, 0] < (0.30 + 0.25 * noise(middle / unit * 2.3)) * unit, -1, way.argmin(axis=1))
# book-end: torn


def strip(at, stuff):
    """Places on the strip of plain stuffs, for faces without a texture of their own."""
    p = at[:, :, [0, 2]] + at[:, :, [1, 1]] * 0.6
    p = p - p.min(axis=1, keepdims=True)
    p = p / np.maximum(p.max(axis=(1, 2)), 1e-6)[:, None, None]
    return np.array(((stuff + 0.2) / CELLS, 1 - 0.2 * STRIP)) + p * np.array((0.6 / CELLS, -0.6 * STRIP))


def inner_side(outer, thick, stuff, least):
    """The same faces from the inside, and walls along every edge that was torn. Splinters (square metres, `least`) have none."""
    at, n = outer[:, :, :3], outer[:, :, 3:6]
    deep = at - n * thick
    def faces(a, look):
        out = np.zeros((len(a), 3, 12))
        out[:, :, :3], out[:, :, 3:6] = a, look
        side = np.cross(look, np.array((0.31, 0.90, 0.22)))
        out[:, :, 6:9], out[:, :, 9] = side / np.maximum(np.linalg.norm(side, axis=2), 1e-9)[:, :, None], 1
        out[:, :, 10:12] = strip(a, stuff)
        return out
    big = np.linalg.norm(np.cross(at[:, 1] - at[:, 0], at[:, 2] - at[:, 0]), axis=1) / 2 > least
    back = faces(deep[big][:, ::-1], -n[big][:, ::-1])
    _, ids = np.unique(np.round(at.reshape(-1, 3), 4), axis=0, return_inverse=True)
    t = ids.reshape(-1, 3)
    edges = np.stack((t, t[:, [1, 2, 0]]), 2).reshape(-1, 2)
    key = np.sort(edges, axis=1) @ np.array((t.max() + 1, 1))
    _, where, many = np.unique(key, return_inverse=True, return_counts=True)
    alone = np.flatnonzero(many[where.reshape(-1)] == 1)
    alone = alone[np.linalg.norm(at.reshape(-1, 3)[alone] - at[:, [1, 2, 0]].reshape(-1, 3)[alone], axis=1) > 6 * least ** 0.5 / 2]
    f, k = alone // 3, alone % 3
    a, b, c, d = at[f, k], at[f, (k + 1) % 3], deep[f, (k + 1) % 3], deep[f, k]
    walls = np.concatenate((np.stack((b, a, d), 1), np.stack((b, d, c), 1)))
    look = np.cross(walls[:, 1] - walls[:, 0], walls[:, 2] - walls[:, 0])
    size = np.linalg.norm(look, axis=1)
    walls, look = walls[size > 1e-9], look[size > 1e-9] / size[size > 1e-9][:, None]
    return np.concatenate((back, faces(walls, np.repeat(look[:, None], 3, axis=1))))


def build(folder):
    data, views, accessors, meshes, nodes, materials, images, textures = bytearray(), [], [], [], [], [], [], []

    def put(rows, kind, target, normalized=False, stride=0, bounds=False):
        while len(data) % 4:
            data.append(0)
        view = {"buffer": 0, "byteOffset": len(data), "byteLength": rows.nbytes, "target": target}
        if stride:
            view["byteStride"] = stride
        data.extend(rows.tobytes())
        views.append(view)
        code = {np.dtype(v): k for k, v in KIND.items()}[rows.dtype]
        a = {"bufferView": len(views) - 1, "componentType": code, "count": len(rows), "type": kind}
        if normalized:
            a["normalized"] = True
        if bounds:
            a["min"], a["max"] = [float(x) for x in rows.min(axis=0)], [float(x) for x in rows.max(axis=0)]
        accessors.append(a)
        return len(accessors) - 1

    total, places = 0, []
    for number, (name, unit) in enumerate(SHIPS.items()):
        with open(os.path.join(folder, name, f"{name}.gltf")) as f:
            ship = json.load(f)
        with open(os.path.join(folder, name, f"{name}.bin"), "rb") as f:
            bytes_ = f.read()
        first = len(materials)
        for k, sheet in enumerate(("hull", "frame")):
            for kind in ("base", "orm", "normal"):
                textures.append({"sampler": 0, "source": len(images)})
                images.append({"uri": f"{name}/{sheet}_{kind}.png", "name": f"{name} {sheet} {kind}"})
            t = len(textures) - 3
            materials.append({"name": f"burnt {name} {sheet}", "pbrMetallicRoughness": {"baseColorFactor": [0.38, 0.35, 0.33, 1], "baseColorTexture": {"index": t}, "metallicRoughnessTexture": {"index": t + 1}},
                              "normalTexture": {"index": t + 2}, "occlusionTexture": {"index": t + 1}})
        parts = []
        for k in (0, 1):
            p = ship["meshes"][0]["primitives"][k]
            assert ship["materials"][p["material"]]["name"] == ("hull", "frame")[k]
            rows = np.concatenate([read(ship, bytes_, p["attributes"][n]) for n in ("POSITION", "NORMAL", "TANGENT", "TEXCOORD_0")], axis=1)
            parts.append(rows[read(ship, bytes_, p["indices"])[:, 0].reshape(-1, 3)])
        for k in (0, 1):
            c = parts[k][large_things(parts[k][:, :, :3], (0.9 if k == 0 else 1.7) * unit)]
            # The walls of grooves and slits have no texture of their own, only the strip, and are thin: without them one looks into a dark slit all the same.
            plain = c[:, :, 11].min(axis=1) > 1 - STRIP if k == 1 else np.zeros(len(c), bool)
            area = np.linalg.norm(np.cross(c[:, 1, :3] - c[:, 0, :3], c[:, 2, :3] - c[:, 0, :3]), axis=1) / 2
            parts[k] = finer(c[~(plain & (area < 0.012 * unit ** 2))], 1.3 * unit)
        every = np.concatenate(parts)
        print(name, [len(p) for p in parts])
        piece = torn(every[:, :, :3], unit, 40 + number)
        split = np.split(piece, [len(parts[0])])
        for k in range(PIECES):
            outer = [parts[i][split[i] == k] for i in (0, 1)]
            inside = inner_side(np.concatenate(outer), 0.06 * unit, 3, 0.004 * unit ** 2)            # 3: heat
            sheets = [outer[0], np.concatenate((outer[1], inside))]
            middle = np.concatenate([s[:, :, :3].reshape(-1, 3) for s in sheets]).mean(axis=0)
            places.append(f"{name:<8} {middle[0]:7.3f} {middle[1]:7.3f} {middle[2]:7.3f}")
            primitives = []
            for i, s in enumerate(sheets):
                rows = s.reshape(-1, 12).copy()
                rows[:, :3] -= middle
                n = rows[:, 3:6] / np.maximum(np.linalg.norm(rows[:, 3:6], axis=1), 1e-9)[:, None]
                g = rows[:, 6:9] - n * (rows[:, 6:9] * n).sum(axis=1)[:, None]
                g /= np.maximum(np.linalg.norm(g, axis=1), 1e-9)[:, None]
                normal = np.zeros((len(rows), 4), np.int16)
                normal[:, :3] = np.round(n * 32767)
                tangent = np.concatenate((np.round(g * 127), np.where(rows[:, 9:10] < 0, -127, 127)), axis=1).astype(np.int8)
                uv = np.round(np.clip(rows[:, 10:12], 0, 1) * 65535).astype(np.uint16)
                whole = np.concatenate((np.round(rows[:, :3] * 4096).astype(np.int64), normal, tangent, uv), axis=1)
                _, some, back = np.unique(whole, axis=0, return_index=True, return_inverse=True)
                place, normal, tangent, uv = rows[some, :3].astype(np.float32), normal[some], tangent[some], uv[some]
                index = back.reshape(-1).astype(np.uint16 if len(some) < 65535 else np.uint32)
                at_normal = put(normal, "VEC4", 34962, True, 8)
                accessors[at_normal]["type"] = "VEC3"
                primitives.append({"attributes": {"POSITION": put(place, "VEC3", 34962, bounds=True), "NORMAL": at_normal, "TANGENT": put(tangent, "VEC4", 34962, True), "TEXCOORD_0": put(uv, "VEC2", 34962, True)},
                                   "indices": put(index, "SCALAR", 34963), "material": first + i})
                total += len(index) // 3
            meshes.append({"name": f"wreck_{name}_{k}", "primitives": primitives})
            nodes.append({"name": f"wreck_{name}_{k}", "mesh": len(meshes) - 1})
    file = {"asset": {"version": "2.0", "generator": "vkplay tools/space/wrecks.py"}, "scene": 0, "scenes": [{"nodes": list(range(len(nodes)))}], "nodes": nodes, "meshes": meshes, "materials": materials,
            "samplers": [{"magFilter": 9729, "minFilter": 9987, "wrapS": 10497, "wrapT": 10497}], "textures": textures, "images": images,
            "buffers": [{"uri": "wrecks.bin", "byteLength": len(data)}], "bufferViews": views, "accessors": accessors, "extensionsUsed": ["KHR_mesh_quantization"], "extensionsRequired": ["KHR_mesh_quantization"]}
    # Ships out of flat planes tear themselves (hull_kit.py); where their pieces were stands beside each of them.
    for name in ("shrike", "gyrfalcon", "buzzard", "harrier", "lancer", "bulwark", "gnat"):
        with open(os.path.join(folder, f"{name}.gltf")) as f:
            for m in json.load(f)["meshes"]:
                if m["name"].startswith("wreck_"):
                    places.append(f"{name:<9}" + " ".join(f"{x:7.3f}" for x in m["extras"]["wreck_at"]))
    table = ("# Where each piece of a broken ship was in it, in metres (x to the right, y up, -z ahead): put together there, the eight of them are the ship. Written by tools/space/wrecks.py; whoever flies which\n"
             "# hull is said in src/game/sim/wrecks.cpp.\n" + "\n".join(places) + "\n")
    return (json.dumps(file, indent=1) + "\n").encode(), bytes(data), total, table.encode()


if __name__ == "__main__":
    folder = sys.argv[1]
    text, data, total, table = build(folder)
    files = ((os.path.join(folder, "wrecks.gltf"), text), (os.path.join(folder, "wrecks.bin"), data), (os.path.join(folder, "..", "..", "game", "hulls", "wrecks.txt"), table))
    if "--check" in sys.argv:
        same = [open(n, "rb").read() == b for n, b in files]
        print("as written" if all(same) else "the ships have changed: run tools/space/wrecks.py")
        sys.exit(0 if all(same) else 1)
    for n, b in files:
        with open(n, "wb") as f:
            f.write(b)
    print(f"{total} triangles, {len(data) / 1e6:.1f} MB")
