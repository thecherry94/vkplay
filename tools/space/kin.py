"""Ships that are kin of others: the same hulls with other paint or other parts on them, and one that is new and tiny.

    python3 tools/space/kin.py assets/models/space [--check]

Reads the fighter and writes kin.gltf and kin.bin: `sparrow`, the worn fighter that everybody begins with, and `gnat`,
six metres. Afterwards: tools/space/hulls.py assets only=gnat. The Sparrow's paint, kin/*.png, is from paint_sparrow.py. Needs numpy. The same input gives the same files.
"""
import json
import math
import os
import struct
import sys

import numpy as np

ROOT = sys.argv[1]
CHECK = "--check" in sys.argv


# ---------------------------------------------------------------- shapes

def plate(corners, thick, scale=0.10):
    """A flat piece with bevelled edges: `corners` go round it, seen from outside, which is where it is thick towards."""
    c = np.array(corners, float)
    n = np.cross(c[1] - c[0], c[2] - c[0])
    n /= np.linalg.norm(n)
    middle = c.mean(axis=0)
    bevel = min(0.35 * thick, 0.12)
    inner = middle + (c - middle) * (1 - bevel / np.linalg.norm(c - middle, axis=1, keepdims=True))
    rings = [(c - n * thick, None), (c - n * bevel, None), (inner, None)]
    faces = []
    k = len(c)
    for (low, _), (high, _) in zip(rings, rings[1:]):
        for i in range(k):
            j = (i + 1) % k
            faces.append([low[i], low[j], high[j], high[i]])
    faces.append(list(inner))
    faces.append(list((c - n * thick)[::-1]))
    return faces


def box(lo, hi):
    (a, b, c), (d, e, f) = lo, hi
    return [[(a, b, f), (d, b, f), (d, e, f), (a, e, f)], [(d, b, c), (a, b, c), (a, e, c), (d, e, c)], [(d, b, f), (d, b, c), (d, e, c), (d, e, f)], [(a, b, c), (a, b, f), (a, e, f), (a, e, c)],
            [(a, e, f), (d, e, f), (d, e, c), (a, e, c)], [(a, b, c), (d, b, c), (d, b, f), (a, b, f)]]


def tube(a, b, ra, rb, sides=14, caps=True):
    a, b = np.array(a, float), np.array(b, float)
    way = (b - a) / np.linalg.norm(b - a)
    side = np.cross(way, (0, 1, 0) if abs(way[1]) < 0.9 else (1, 0, 0))
    side /= np.linalg.norm(side)
    up = np.cross(side, way)
    ring = [math.cos(t) * side + math.sin(t) * up for t in np.linspace(0, 2 * math.pi, sides, endpoint=False)]
    low, high = [a + ra * r for r in ring], [b + rb * r for r in ring]
    faces = [[low[(i + 1) % sides], low[i], high[i], high[(i + 1) % sides]] for i in range(sides)]
    if caps:
        faces += [list(low), list(high[::-1])]
    return faces


def lofted(sections):
    """A hull through cross-sections (z, [(x, y) ...]) of as many corners each, closed at both ends. Corners go against the clock, seen from ahead (-z looks at one)."""
    rings = [[np.array([x, y, z], float) for x, y in pts] for z, pts in sections]
    k = len(rings[0])
    faces = [[a[i], a[(i + 1) % k], b[(i + 1) % k], b[i]] for a, b in zip(rings, rings[1:]) for i in range(k)]
    return faces + [rings[0][::-1], rings[-1]]


def outward(faces, middle):
    """Turns each face so that it looks away from there."""
    out = []
    for f in faces:
        f = np.array(f, float)
        n = np.cross(f[1] - f[0], f[2] - f[0])
        out.append(f if np.dot(n, f.mean(axis=0) - middle) >= 0 else f[::-1])
    return out


def mirrored(faces):
    return [np.array(f, float)[::-1] * (-1, 1, 1) for f in faces]


class Mesh:
    def __init__(self):
        self.of = {}

    def add(self, material, faces, scale=0.125):
        p, n, t, uv, idx = self.of.setdefault(material, ([], [], [], [], []))
        for f in faces:
            f = np.array(f, float)
            normal = np.cross(f[1] - f[0], f[2] - f[0])
            if np.linalg.norm(normal) < 1e-9:
                normal = np.cross(f[2] - f[0], f[3 % len(f)] - f[0])
            if np.linalg.norm(normal) < 1e-9:
                continue
            normal /= np.linalg.norm(normal)
            along = np.cross((0, 1, 0) if abs(normal[1]) < 0.8 else (0, 0, 1), normal)
            along /= np.linalg.norm(along)
            across = np.cross(normal, along)
            first = len(p)
            for q in f:
                p.append(q), n.append(normal), t.append((*along, 1.0)), uv.append((float(np.dot(q, along)) * scale + 0.13, -float(np.dot(q, across)) * scale + 0.37))
            for i in range(1, len(f) - 1):
                idx.extend((first, first + i, first + i + 1))


def gnat():
    """Six metres: a seat before an engine, two guns beside the knees, four stubs with jets. Welded from what was there."""
    m = Mesh()
    six = lambda w, h, y=0.0: [(-w, y - 0.35 * h), (-0.55 * w, y - h), (0.55 * w, y - h), (w, y - 0.35 * h), (0.62 * w, y + h), (-0.62 * w, y + h)]
    m.add("plate", outward(lofted([(-2.9, six(0.22, 0.16, -0.18)), (-2.2, six(0.55, 0.42, -0.10)), (-1.0, six(0.82, 0.66)), (0.5, six(0.86, 0.72)), (1.3, six(0.70, 0.62))]), np.array([0, 0, -0.6])), 0.35)
    m.add("dark glass", outward(lofted([(-1.85, [(-0.34, 0.30), (0.34, 0.30), (0.24, 0.46), (-0.24, 0.46)]), (-1.1, [(-0.44, 0.52), (0.44, 0.52), (0.30, 0.98), (-0.30, 0.98)]), (-0.1, [(-0.42, 0.60), (0.42, 0.60), (0.26, 0.96), (-0.26, 0.96)])]), np.array([0, 0.6, -0.9])), 0.4)
    m.add("steel", tube((0, 0, 1.2), (0, 0, 2.7), 0.62, 0.50, 18), 0.5)
    m.add("steel", tube((0, 0, 2.6), (0, 0, 3.05), 0.46, 0.60, 18, caps=False), 0.5)
    m.add("steel", [f[::-1] for f in tube((0, 0, 2.62), (0, 0, 3.05), 0.40, 0.55, 18, caps=False)], 0.5)
    m.add("fire", outward([[np.array([0.42 * math.cos(t), 0.42 * math.sin(t), 2.74]) for t in np.linspace(0, 2 * math.pi, 18, endpoint=False)]], np.array([0, 0, 0.0])), 0.5)
    for s in (1, -1):
        turn = (lambda f: f) if s == 1 else mirrored
        m.add("steel", turn(tube((0.72, -0.24, -0.6), (0.72, -0.24, -3.05), 0.075, 0.06, 10)), 0.5)
        m.add("plate", turn(outward(box((0.56, -0.46, -1.2), (0.92, -0.06, 0.5)), np.array([0.74, -0.26, -0.35]))), 0.35)
        for y, up in ((0.35, 1.35), (-0.45, -1.25)):
            faces = [np.array(f, float) for f in box((0.6, -0.06, 0.4), (2.35, 0.06, 1.35))]
            faces = [f * (1, 1, 1) + np.stack([0 * f[:, 0], y + (f[:, 0] - 0.6) / 1.75 * (up - y), 0.5 * (f[:, 0] - 0.6) / 1.75], axis=1) for f in faces]
            m.add("accent" if y > 0 else "plate", turn(faces), 0.35)
            m.add("steel", turn(tube((2.35, up, 0.7), (2.35, up, 2.3), 0.15, 0.17, 12)), 0.5)
            m.add("fire", turn(outward([[np.array([2.35 + 0.12 * math.cos(t), up + 0.12 * math.sin(t), 2.31]) for t in np.linspace(0, 2 * math.pi, 12, endpoint=False)]], np.array([2.35, up, 0.0]))), 0.5)
        for a, b in (((0.70, 0.3, -1.6), (0.85, 0.3, 0.4)), ((0.60, -0.5, -1.4), (0.76, -0.55, 0.9))):
            m.add("steel", turn(tube(a, b, 0.05, 0.05, 8)), 0.5)
    m.add("steel", tube((0.25, 0.7, 0.4), (0.25, 1.75, 0.9), 0.02, 0.012, 6), 0.5)
    return m


# ---------------------------------------------------------------- the file

LIDS = ("lid_right_outer", "lid_right_inner", "lid_left_outer", "lid_left_inner", "hatch_right", "hatch_left")          # what opens on a fighter, in her paint


def build():
    g = {"asset": {"version": "2.0", "generator": "tools/space/kin.py"}, "scene": 0, "scenes": [{"nodes": []}], "nodes": [], "meshes": [], "materials": [], "samplers": [{"magFilter": 9729, "minFilter": 9987, "wrapS": 10497, "wrapT": 10497}],
         "textures": [], "images": [], "buffers": [], "bufferViews": [], "accessors": []}
    used = set()

    def texture(uri):
        for i, im in enumerate(g["images"]):
            if im["uri"] == uri:
                return i
        g["images"].append({"uri": uri, "name": uri[:-4].replace("/", " ")})
        g["textures"].append({"sampler": 0, "source": len(g["images"]) - 1})
        return len(g["images"]) - 1

    def material(name, **kind):
        g["materials"].append({"name": name, **kind})
        return len(g["materials"]) - 1

    def tiled(name, what, colour, metal, rough):
        return material(name, pbrMetallicRoughness={"baseColorFactor": [*colour, 1], "metallicFactor": metal, "roughnessFactor": rough, "baseColorTexture": {"index": texture(f"hull/{what}_base.png")},
                                                    "metallicRoughnessTexture": {"index": texture(f"hull/{what}_orm.png")}}, normalTexture={"index": texture(f"hull/{what}_normal.png")}, occlusionTexture={"index": texture(f"hull/{what}_orm.png")})

    def shines(name, colour, strength):
        return material(name, pbrMetallicRoughness={"baseColorFactor": [0.02, 0.02, 0.02, 1], "metallicFactor": 0, "roughnessFactor": 0.5}, emissiveFactor=colour, extensions={"KHR_materials_emissive_strength": {"emissiveStrength": strength}})
    raw = bytearray()
    g["buffers"].append({"uri": "kin.bin", "byteLength": 0})
    extra = {"plate": tiled("kin plate", "armour", (0.17, 0.165, 0.16), 1.0, 1.0), "steel": tiled("kin steel", "sheet", (0.42, 0.41, 0.40), 1.0, 1.0), "accent": tiled("kin accent", "armour", (0.52, 0.30, 0.05), 1.0, 1.0),
             "fire": shines("kin fire", [1.0, 0.36, 0.10], 7.0),
             "dark glass": material("kin dark glass", pbrMetallicRoughness={"baseColorFactor": [0.012, 0.014, 0.016, 1], "metallicFactor": 0, "roughnessFactor": 0.08})}

    def accessor(array, kind, target):
        array = np.asarray(array)
        while len(raw) % 4:
            raw.append(0)
        g["bufferViews"].append({"buffer": 0, "byteOffset": len(raw), "byteLength": array.nbytes, "target": target})
        raw.extend(array.tobytes())
        a = {"bufferView": len(g["bufferViews"]) - 1, "componentType": 5126 if array.dtype == np.float32 else 5125, "count": len(array), "type": kind}
        if kind == "VEC3" and target == 34962:
            a["min"], a["max"] = [float(x) for x in array.min(axis=0)], [float(x) for x in array.max(axis=0)]
        g["accessors"].append(a)
        return len(g["accessors"]) - 1

    def parts_of(ship, base_uri, orm_uri, which=None):
        """The primitives of a ship that there is, out of its own file, with other paint on its hull."""
        with open(os.path.join(ROOT, ship, f"{ship}.gltf")) as f:
            old = json.load(f)
        buffer = len(g["buffers"])
        g["buffers"].append({"uri": f"{ship}/{old['buffers'][0]['uri']}", "byteLength": old["buffers"][0]["byteLength"]})
        mesh, out = next(m for m in old["meshes"] if which in (None, m["name"])), []
        mats = {}
        for p in mesh["primitives"]:
            m = json.loads(json.dumps(old["materials"][p["material"]]))

            def fresh(slot):
                if slot:
                    slot["index"] = texture(f"{ship}/" + old["images"][old["textures"][slot["index"]]["source"]]["uri"])
            pbr = m.get("pbrMetallicRoughness", {})
            for slot in (pbr.get("baseColorTexture"), pbr.get("metallicRoughnessTexture"), m.get("normalTexture"), m.get("occlusionTexture"), m.get("emissiveTexture")):
                fresh(slot)
            if m["name"] == "hull" and ship != "fighter":
                pbr["baseColorTexture"]["index"] = texture(base_uri)
                if orm_uri:
                    pbr["metallicRoughnessTexture"]["index"] = m["occlusionTexture"]["index"] = texture(orm_uri)
            if ship == "fighter" and m["name"] in ("hull", "frame"):           # she has paint of her own on both sheets (paint_sparrow.py)
                mine = lambda kind: texture(f"kin/sparrow_{m['name']}_{kind}.png")
                pbr["baseColorTexture"]["index"], m["normalTexture"]["index"] = mine("base"), mine("normal")
                pbr["metallicRoughnessTexture"]["index"] = m["occlusionTexture"]["index"] = mine("orm")
            m["name"] = f"{os.path.basename(base_uri).split('_')[0]} {m['name']}"
            if p["material"] not in mats:
                known = [i for i, o in enumerate(g["materials"]) if o["name"] == m["name"]]
                if not known:
                    g["materials"].append(m)
                mats[p["material"]] = known[0] if known else len(g["materials"]) - 1
            used.update(old.get("extensionsUsed", []))

            def take(i):
                a = json.loads(json.dumps(old["accessors"][i]))
                view = json.loads(json.dumps(old["bufferViews"][a["bufferView"]]))
                view["buffer"] = buffer
                g["bufferViews"].append(view)
                a["bufferView"] = len(g["bufferViews"]) - 1
                g["accessors"].append(a)
                return len(g["accessors"]) - 1
            out.append({"attributes": {k: take(i) for k, i in p["attributes"].items()}, "indices": take(p["indices"]), "material": mats[p["material"]]})
        if old.get("extensionsRequired"):
            g["extensionsRequired"] = old["extensionsRequired"]
        return out

    def primitives(mesh, materials):
        out = []
        for name, (p, n, t, uv, idx) in mesh.of.items():
            out.append({"attributes": {"POSITION": accessor(np.array(p, np.float32), "VEC3", 34962), "NORMAL": accessor(np.array(n, np.float32), "VEC3", 34962), "TANGENT": accessor(np.array(t, np.float32), "VEC4", 34962),
                                       "TEXCOORD_0": accessor(np.array(uv, np.float32), "VEC2", 34962)}, "indices": accessor(np.array(idx, np.uint32), "SCALAR", 34963), "material": materials[name]})
        return out

    for name, prims in (("sparrow", lambda: parts_of("fighter", "sparrow_", None)), *((f"sparrow_{lid}", lambda lid=lid: parts_of("fighter", "sparrow_", None, f"fighter_{lid}")) for lid in LIDS),
                        ("gnat", lambda: primitives(gnat(), extra))):
        g["meshes"].append({"name": name, "primitives": prims()})
        g["nodes"].append({"name": name, "mesh": len(g["meshes"]) - 1})
        g["scenes"][0]["nodes"].append(len(g["nodes"]) - 1)
        print(f"{name}: {sum(g['accessors'][p['indices']]['count'] for p in g['meshes'][-1]['primitives']) // 3} triangles, {len(g['meshes'][-1]['primitives'])} materials")
    g["buffers"][0]["byteLength"] = len(raw)
    g["extensionsUsed"] = sorted(used | {"KHR_materials_emissive_strength"})
    return g, bytes(raw)


g, raw = build()
files = {"kin.gltf": (json.dumps(g, indent=1) + "\n").encode(), "kin.bin": raw}
if CHECK:
    wrong = [n for n, d in files.items() if open(os.path.join(ROOT, n), "rb").read() != d]
    print("\n".join(f"{n}: not what tools/space/kin.py writes" for n in wrong) or "as written")
    sys.exit(bool(wrong))
for n, d in files.items():
    with open(os.path.join(ROOT, n), "wb") as f:
        f.write(d)
