"""The ship that is kin of another: the same hull with other paint on it.

    python3 tools/space/kin.py assets/models/space [--check]

Reads the fighter and writes kin.gltf: `sparrow`, the worn fighter that one can buy first. Its paint, kin/*.png, is from paint_sparrow.py. The same input gives the same files.
"""
import json
import os
import sys

ROOT = sys.argv[1]
CHECK = "--check" in sys.argv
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

    def parts_of(ship, which):
        """The primitives of a mesh of the fighter, out of its own file, with other paint."""
        with open(os.path.join(ROOT, ship, f"{ship}.gltf")) as f:
            old = json.load(f)
        buffer = len(g["buffers"])
        g["buffers"].append({"uri": f"{ship}/{old['buffers'][0]['uri']}", "byteLength": old["buffers"][0]["byteLength"]})
        mesh, out = next(m for m in old["meshes"] if which == m["name"]), []
        mats = {}
        for p in mesh["primitives"]:
            m = json.loads(json.dumps(old["materials"][p["material"]]))

            def fresh(slot):
                if slot:
                    slot["index"] = texture(f"{ship}/" + old["images"][old["textures"][slot["index"]]["source"]]["uri"])
            pbr = m.get("pbrMetallicRoughness", {})
            for slot in (pbr.get("baseColorTexture"), pbr.get("metallicRoughnessTexture"), m.get("normalTexture"), m.get("occlusionTexture"), m.get("emissiveTexture")):
                fresh(slot)
            if m["name"] in ("hull", "frame"):           # she has paint of her own on both sheets (paint_sparrow.py)
                mine = lambda kind: texture(f"kin/sparrow_{m['name']}_{kind}.png")
                pbr["baseColorTexture"]["index"], m["normalTexture"]["index"] = mine("base"), mine("normal")
                pbr["metallicRoughnessTexture"]["index"] = m["occlusionTexture"]["index"] = mine("orm")
            m["name"] = f"sparrow {m['name']}"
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

    for part in ("", *(f"_{lid}" for lid in LIDS)):
        name, prims = "sparrow" + part, parts_of("fighter", "fighter" + part)
        g["meshes"].append({"name": name, "primitives": prims})
        g["nodes"].append({"name": name, "mesh": len(g["meshes"]) - 1})
        g["scenes"][0]["nodes"].append(len(g["nodes"]) - 1)
        print(f"{name}: {sum(g['accessors'][p['indices']]['count'] for p in g['meshes'][-1]['primitives']) // 3} triangles, {len(g['meshes'][-1]['primitives'])} materials")
    g["extensionsUsed"] = sorted(used | {"KHR_materials_emissive_strength"})
    return g


files = {"kin.gltf": (json.dumps(build(), indent=1) + "\n").encode()}
if CHECK:
    wrong = [n for n, d in files.items() if open(os.path.join(ROOT, n), "rb").read() != d]
    print("\n".join(f"{n}: not what tools/space/kin.py writes" for n in wrong) or "as written")
    sys.exit(bool(wrong))
for n, d in files.items():
    with open(os.path.join(ROOT, n), "wb") as f:
        f.write(d)
