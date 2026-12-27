"""Writes a glTF file that has the things of a script (--things) as ordinary objects, for whoever wants to compare: python into_the_file.py <model.gltf> <script.txt> <out.gltf>

The text files beside the model go along: its wind stands in one of them. Only what comes at 0 and stays. Whatever moves in the script rests in the file. The numbers are those of world_of in things_script.cpp, down to the last bit.
"""
import json
import math
import os
import shutil
import struct
import sys


def f32(x):
    return struct.unpack("f", struct.pack("f", x))[0]


def matrix(place, yaw, size):
    angle = f32(f32(yaw) * f32(0.01745329251994329576923690768489))
    c, s = f32(math.cos(angle)), f32(math.sin(angle))
    up = f32(c + f32(1 - c))
    columns = [[c, 0, -s, 0], [0, up, 0, 0], [s, 0, c, 0]]
    return [f32(x * f32(size)) for column in columns for x in column] + [f32(x) for x in place] + [1]


def main(model, script, out):
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    with open(model, encoding="utf-8") as file:
        scene = json.load(file)
    there = os.path.relpath(os.path.dirname(os.path.abspath(model)), os.path.dirname(os.path.abspath(out))).replace(os.sep, "/")
    for part in scene.get("buffers", []) + scene.get("images", []):
        if "uri" in part and not part["uri"].startswith("data:"):
            part["uri"] = f"{there}/{part['uri']}"
    for name in ("particles.txt", "steam.txt", "water.txt", "people.txt"):
        if os.path.exists(beside := os.path.join(os.path.dirname(model), name)):
            shutil.copyfile(beside, os.path.join(os.path.dirname(out), name))
    kinds = {}
    roots = scene["scenes"][scene.get("scene", 0)]["nodes"]
    with open(script, encoding="utf-8") as file:
        lines = [line.split("#")[0].split() for line in file]
    for words in lines:
        if words[:1] == ["run"]:
            kinds.update({name.replace("_", " "): words[1] for name in words[3:]})
        elif words[:1] == ["at"]:
            if words[1] != "0" or words[3] != "comes":
                sys.exit(f"only things that come at 0 and stay: {' '.join(words)}")
            name, numbers = words[4].replace("_", " "), [float(x) for x in words[5:]] + [0, 1, 1][len(words) - 8:]
            mesh = next(node["mesh"] for node in scene["nodes"] if node.get("name") == name and "mesh" in node)
            node = {"name": f"{name} of the script", "mesh": mesh, "matrix": matrix(numbers[:3], numbers[3], numbers[4])}
            if kinds[name] == "sways":
                node["extras"] = {"sways": numbers[5]}
            roots.append(len(scene["nodes"]))
            scene["nodes"].append(node)
    with open(out, "w", encoding="utf-8") as file:
        json.dump(scene, file)


if __name__ == "__main__":
    main(*sys.argv[1:4])
