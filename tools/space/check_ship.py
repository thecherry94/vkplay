"""Is a ship's file what the game needs? No Blender, only Python.
  python3 tools/space/check_ship.py assets/models/space/fighter/fighter.gltf [--catch]
--catch damages a copy in memory in every way it knows and expects to notice each.
"""
import copy
import json
import math
import os
import struct
import sys

# What the game fixes. engine: the place and the radius of its end; muzzle: where shots begin, on the mesh that ends there.
SHIPS = {"fighter": {"triangles": 130000, "primitives": 5, "bytes": 13e6, "low": (-7.21, -1.7, -9.5), "high": (7.21, 3.2, 8.61), "long": (17.8, 18.2), "engine": ((2.3, -0.1, 8.6), 0.75), "muzzle": (0, 0, -2.18)},
         "skua": {"triangles": 120000, "primitives": 5, "bytes": 12e6, "low": (-6.9, -2.2, -9.5), "high": (6.9, 2.2, 8.61), "long": (17.8, 18.2), "engine": ((2.3, -0.1, 8.6), 0.75), "muzzle": (1.4, -0.45, -6.6)},
         "marabou": {"triangles": 120000, "primitives": 5, "bytes": 12.5e6, "low": (-11.2, -4.45, -17.5), "high": (11.2, 4.9, 17.41), "long": (34.7, 35.1), "engine": ((7.4, -1.1, 16.6), 1.5), "muzzle": (3.2, -1.6, -15.0)}}
# What moves on them: meshes of their own, each around a point (tools/space/yard.py), and what is closest to that point. src/scenes/space/mounts.cpp asks for them by these names.
MOVES = {"fighter": {"fighter_gun": (0, -0.80, -1.497), "fighter_barrel": (0, -0.80, -1.497), "fighter_cradle": (0, -0.50, 0.25), "fighter_sled": (0, -0.574, -0.597), "fighter_hatch_right": (0.42, -1.119, -1.63), "fighter_hatch_left": (-0.42, -1.119, -1.63), "fighter_lid_right_outer": (2.90, 0.735, 0.42), "fighter_lid_right_inner": (1.70, 0.738, 0.42), "fighter_lid_left_outer": (-2.90, 0.735, 0.42), "fighter_lid_left_inner": (-1.70, 0.738, 0.42),
                     "fighter_arms": (0, 0.16, 1.40), "fighter_laser": (2.3, 0.34, 0.264)}, "skua": {"skua_gun": None}, "marabou": {"marabou_gun": None}}
KIND = {5120: ("b", 1), 5121: ("B", 1), 5122: ("h", 2), 5123: ("H", 2), 5125: ("I", 4), 5126: ("f", 4)}
WIDE = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}


def read(file, data, number):
    a = file["accessors"][number]
    v = file["bufferViews"][a["bufferView"]]
    letter, size = KIND[a["componentType"]]
    n = WIDE[a["type"]]
    step = v.get("byteStride", size * n)
    begin = v.get("byteOffset", 0) + a.get("byteOffset", 0)
    if a["count"] and begin + step * (a["count"] - 1) + size * n > min(len(data), v.get("byteOffset", 0) + v["byteLength"]):
        raise ValueError(f"accessor {number} runs past its bytes")
    top = {"b": 127, "h": 32767, "B": 255, "H": 65535}.get(letter, 1) if a.get("normalized") else 1
    unpack = struct.Struct(f"<{n}{letter}").unpack_from
    return [tuple(x / top for x in unpack(data, begin + step * i)) if top != 1 else unpack(data, begin + step * i) for i in range(a["count"])]


def png_size(path):
    with open(path, "rb") as f:
        head = f.read(26)
    return struct.unpack(">II", head[16:24]) if head[:8] == b"\x89PNG\r\n\x1a\n" else None


def faults(file, data, folder, say=lambda text: None):
    out = []
    name = file["nodes"][0].get("name")
    want = SHIPS.get(name)
    if want is None:
        return [f"the first object has the name of a ship, not {name}"]
    have = {n["name"]: n for n in file["nodes"][1:]}
    if set(have) != set(MOVES[name]):
        out.append(f"what moves is {sorted(have)}, not {sorted(MOVES[name])}")
    for thing, around in MOVES[name].items():
        if thing in have and max(abs(a - b) for a, b in zip(have[thing].get("translation", (0, 0, 0)), around or (0, 0, 0))) > 0.002:
            out.append(f"{thing} turns around {have[thing].get('translation')}, the game thinks around {around}")
    parts = [(p, 0) for p in file["meshes"][0]["primitives"]] + [(p, 3 if n["name"].endswith("_barrel") else 2 if n["name"].endswith("_gun") and "translation" not in n else 1) for n in file["nodes"][1:] for p in file["meshes"][n["mesh"]]["primitives"]]      # 1: it lies somewhere else in flight; 3: so does this, and its end is where shots come out
    if sum(k == 0 for _, k in parts) != want["primitives"]:
        out.append(f"not {want['primitives']} primitives, and the run of ships has places for {want['primitives']}")
    low, high, triangles, corners = [1e9] * 3, [-1e9] * 3, 0, 0
    end, mouth = [], []
    for p, moves in parts:
        what = file["materials"][p["material"]]["name"]
        have = p["attributes"]
        for need in ("POSITION", "NORMAL", "TANGENT", "TEXCOORD_0"):
            if need not in have:
                out.append(f"{what}: no {need}")
        if any(n not in have for n in ("POSITION", "NORMAL", "TANGENT", "TEXCOORD_0")):
            continue
        at, normal, tangent, uv = (read(file, data, have[n]) for n in ("POSITION", "NORMAL", "TANGENT", "TEXCOORD_0"))
        index = [i for (i,) in read(file, data, p["indices"])]
        if len({len(at), len(normal), len(tangent), len(uv)}) != 1 or len(index) % 3 or max(index) >= len(at):
            out.append(f"{what}: counts do not fit together")
            continue
        triangles, corners = triangles + len(index) // 3, corners + len(at)
        for q in at if moves in (0, 2) else ():
            for k in range(3):
                low[k], high[k] = min(low[k], q[k]), max(high[k], q[k])
            if q[2] > want["engine"][0][2] - 0.10:
                end.append(math.hypot(abs(q[0]) - want["engine"][0][0], q[1] - want["engine"][0][1]))
        for q in at if moves > 1 else ():
            if abs(q[2] - want["muzzle"][2]) < 0.02:
                mouth.append(math.hypot(abs(q[0]) - want["muzzle"][0], q[1] - want["muzzle"][1]))
        bad = sum(abs(math.sqrt(sum(c * c for c in n)) - 1) > 0.02 for n in normal)
        lost = sum(abs(math.sqrt(sum(c * c for c in t[:3])) - 1) > 0.03 or abs(abs(t[3]) - 1) > 0.02 or abs(sum(a * b for a, b in zip(n, t))) > 0.05 for n, t in zip(normal, tangent))
        if bad or lost:
            out.append(f"{what}: {bad} normals and {lost} tangents are not what they should be")
        turned = 0
        for i in range(0, len(index), 3):
            a, b, c = (at[k] for k in index[i:i + 3])
            u, v = [b[k] - a[k] for k in range(3)], [c[k] - a[k] for k in range(3)]
            face = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
            mean = [sum(normal[j][k] for j in index[i:i + 3]) for k in range(3)]
            turned += sum(x * y for x, y in zip(face, mean)) < 0
        if turned > len(index) // 3 // 200:
            out.append(f"{what}: {turned} triangles look the wrong way")
        say(f"  {what}: {len(index) // 3} triangles, {len(at)} corners")
    if triangles > want["triangles"]:
        out.append(f"{triangles} triangles, {want['triangles']} are allowed")
    if any(l < a or h > b for l, h, a, b in zip(low, high, want["low"], want["high"])) or not want["long"][0] <= high[2] - low[2] <= want["long"][1]:
        out.append(f"from {[round(x, 2) for x in low]} to {[round(x, 2) for x in high]}: not the size the game knows")
    if not end or not want["engine"][1] - 0.08 < max((r for r in end if r < 2 * want["engine"][1]), default=0) < want["engine"][1] + 0.08:
        out.append("the engines do not end where their flames begin")
    if not mouth or min(mouth) > 0.2:
        out.append("no muzzle where shots begin")
    total = 0
    for image in file["images"]:
        path = os.path.join(folder, image["uri"])
        size = png_size(path) if os.path.exists(path) else None
        if size is None or max(size) > 2048:
            out.append(f"{image['uri']}: missing, no PNG or too large")
        else:
            total += os.path.getsize(path)
    for t in [t for m in file["materials"] for t in (m.get("normalTexture"), m.get("emissiveTexture"), m["pbrMetallicRoughness"].get("baseColorTexture")) if t]:
        if t["index"] >= len(file["textures"]) or file["textures"][t["index"]]["source"] >= len(file["images"]):
            out.append("a texture that is not there")
    total += len(data) + len(json.dumps(file))
    if total > want["bytes"]:
        out.append(f"{total / 1e6:.1f} MB, {want['bytes'] / 1e6:.0f} are allowed")
    say(f"{name}: {triangles} triangles, {corners} corners, {len(parts)} primitives in {len(file['meshes'])} things, {len(file['images'])} pictures, {total / 1e6:.2f} MB; from {[round(x, 2) for x in low]} to {[round(x, 2) for x in high]}")
    return out


def damaged(file, data):
    """(what is wrong, file, data)"""
    def change(name, edit):
        f, d = copy.deepcopy(file), bytearray(data)
        edit(f, d)
        return name, f, bytes(d)
    first = file["meshes"][0]["primitives"][0]
    begin = lambda n: file["bufferViews"][file["accessors"][n]["bufferView"]]["byteOffset"]

    def turn(f, d):
        n = first["indices"]
        letter, size = KIND[file["accessors"][n]["componentType"]]
        for i in range(0, file["accessors"][n]["count"], 3):
            o = begin(n) + i * size
            a, b = d[o:o + size], d[o + size:o + 2 * size]
            d[o:o + size], d[o + size:o + 2 * size] = b, a
    yield change("a primitive too few", lambda f, d: f["meshes"][0]["primitives"].pop())
    yield change("no tangents", lambda f, d: f["meshes"][0]["primitives"][0]["attributes"].pop("TANGENT"))
    yield change("tangents of zero", lambda f, d: d.__setitem__(slice(begin(first["attributes"]["TANGENT"]), begin(first["attributes"]["TANGENT"]) + 400), bytes(400)))
    yield change("a corner far away", lambda f, d: struct.pack_into("<f", d, begin(first["attributes"]["POSITION"]), 99.0))
    yield change("turned inside out", turn)
    yield change("a picture that is not there", lambda f, d: f["images"][0].update(uri="nothing.png"))
    yield change("a barrel too few", lambda f, d: f["nodes"].pop())
    yield change("a lid hinged elsewhere", lambda f, d: f["nodes"][-1].update(translation=[0.0, 0.5, 0.0]))
    yield change("another name", lambda f, d: f["nodes"][0].update(name="figther"))
    yield change("bytes missing", lambda f, d: d.__delitem__(slice(len(d) // 2, None)))


if __name__ == "__main__":
    path = sys.argv[1]
    folder = os.path.dirname(os.path.abspath(path))
    with open(path) as f:
        file = json.load(f)
    with open(os.path.join(folder, file["buffers"][0]["uri"]), "rb") as f:
        data = f.read()
    found = faults(file, data, folder, print)
    for text in found:
        print("FAULT", text)
    if "--catch" in sys.argv:
        for name, f, d in damaged(file, data):
            try:
                noticed = set(faults(f, d, folder)) - set(found)
            except ValueError as e:
                noticed = {str(e)}
            print(f"{'noticed' if noticed else 'MISSED'}: {name}")
            if not noticed:
                found.append(name)
    sys.exit(1 if found else 0)
