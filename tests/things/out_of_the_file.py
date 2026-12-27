"""Writes one object of a glTF scene as a file of its own, at the origin: python out_of_the_file.py <model.gltf> <name of the node> <out.gltf>

With what its materials need and nothing else, so that it can arrive in a scene while that runs (meshes.h).
"""
import json
import os
import sys


def main(model, name, out):
    with open(model, encoding="utf-8") as file:
        scene = json.load(file)
    there = os.path.relpath(os.path.dirname(os.path.abspath(model)), os.path.dirname(os.path.abspath(out))).replace(os.sep, "/")
    mesh = scene["meshes"][next(n["mesh"] for n in scene["nodes"] if n.get("name") == name and "mesh" in n)]
    own = {"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"name": name, "mesh": 0}], "meshes": [mesh]}
    if "extensionsUsed" in scene:
        own["extensionsUsed"] = scene["extensionsUsed"]

    def keep(kind, number):
        """The number that this accessor, texture ... has in the new file, which has only what somebody asked for."""
        kept = keep.numbers.setdefault(kind, {})
        if number not in kept:
            kept[number] = len(own.setdefault(kind, []))
            own[kind].append(json.loads(json.dumps(scene[kind][number])))
            follow(own[kind][-1], kind)
        return kept[number]

    keep.numbers = {}

    def follow(thing, kind):
        if kind == "accessors" and "bufferView" in thing:
            thing["bufferView"] = keep("bufferViews", thing["bufferView"])
        elif kind == "bufferViews":
            thing["buffer"] = keep("buffers", thing["buffer"])
        elif kind == "textures":
            for link, table in (("source", "images"), ("sampler", "samplers")):
                if link in thing:
                    thing[link] = keep(table, thing[link])
        elif kind in ("buffers", "images") and "uri" in thing and not thing["uri"].startswith("data:"):
            thing["uri"] = f"{there}/{thing['uri']}"
        elif kind == "materials":
            textures(thing)

    def textures(node):
        for key, value in node.items():
            if isinstance(value, dict):
                if "index" in value and key.endswith("Texture"):
                    value["index"] = keep("textures", value["index"])
                textures(value)

    for part in mesh["primitives"]:
        part["attributes"] = {word: keep("accessors", number) for word, number in part["attributes"].items()}
        if "indices" in part:
            part["indices"] = keep("accessors", part["indices"])
        if "material" in part:
            part["material"] = keep("materials", part["material"])
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    with open(out, "w", encoding="utf-8") as file:
        json.dump(own, file)


if __name__ == "__main__":
    main(*sys.argv[1:4])
