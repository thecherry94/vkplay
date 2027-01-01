"""Are our ships alike? Each one as a black shape from above, from the side and from ahead, all brought to the same length, and how much of two of them is the same.
  python3 tools/space/outlines.py assets/models/space <picture.png> [name=file.gltf:mesh[,mesh...] ...] [limit=0.80]
Philipp, 2026-12-31: "Every ship needs a unique silhouette and memorable features." Two ships that share more than `limit` of their area from two of the three sides are too alike; exit code 1. No card, no Blender."""
import json
import os
import sys

import numpy as np
from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from wrecks import read

SHIPS = {"sparrow": ("fighter/fighter.gltf", ["fighter"]), "harrier": ("harrier.gltf", ["harrier"]), "gyrfalcon": ("gyrfalcon.gltf", ["gyrfalcon"]), "shrike": ("shrike.gltf", ["shrike"]), "buzzard": ("buzzard.gltf", ["buzzard"]), "skua": ("skua/skua.gltf", ["skua"]), "marabou": ("marabou/marabou.gltf", ["marabou"]),
         "lancer": ("lancer.gltf", ["lancer", "lancer_covers"]), "gnat": ("gnat.gltf", ["gnat", "gnat_covers"]), "bulwark": ("bulwark.gltf", ["bulwark", "bulwark_covers"]), "caracara": ("corvettes.gltf", ["caracara"]), "goshawk": ("corvettes.gltf", ["goshawk"]), "osprey": ("corvettes.gltf", ["osprey"]), "petrel": ("corvettes.gltf", ["petrel"])}
SIZE = 160
VIEWS = (("above", 0, 2), ("side", 2, 1), ("ahead", 0, 1))


def triangles(path, meshes):
    with open(path) as f:
        file = json.load(f)
    files = [open(os.path.join(os.path.dirname(path), b["uri"]), "rb").read() for b in file["buffers"]]
    data = lambda a: files[file["bufferViews"][file["accessors"][a]["bufferView"]].get("buffer", 0)]
    out = []
    for m in file["meshes"]:
        if m["name"] in meshes:
            for p in m["primitives"]:
                v, i = p["attributes"]["POSITION"], p["indices"]
                out.append(read(file, data(v), v)[read(file, data(i), i)[:, 0]].reshape(-1, 3, 3))
    assert out, (path, meshes)
    return np.concatenate(out)


def shape(t, across, up):
    """Black where it is, scaled so that the longest of all its three sizes fills the picture."""
    low, high = t.reshape(-1, 3).min(axis=0), t.reshape(-1, 3).max(axis=0)
    scale = (SIZE - 4) / (high - low).max()
    p = (t - (low + high) / 2) * scale
    flip = -1 if up == 1 else 1
    q = np.stack([p[:, :, across], flip * p[:, :, up]], axis=2) + SIZE / 2
    im = Image.new("L", (SIZE, SIZE), 0)
    d = ImageDraw.Draw(im)
    for a in q:
        d.polygon([tuple(c) for c in a], fill=255, outline=255)
    return np.array(im) > 0


def main():
    args = [a for a in sys.argv[3:]]
    limit = next((float(a[6:]) for a in args if a.startswith("limit=")), 0.80)
    ships = {k: (os.path.join(sys.argv[1], f), m) for k, (f, m) in SHIPS.items() if os.path.exists(os.path.join(sys.argv[1], f))}
    for a in args:
        if ":" in a:
            name, rest = a.split("=", 1)
            path, meshes = rest.rsplit(":", 1)
            ships[name] = (path, meshes.split(","))
    seen = {}
    for name, (path, meshes) in ships.items():
        t = triangles(path, meshes)
        seen[name] = [shape(t, a, b) for _, a, b in VIEWS]
    names, bad = list(seen), []
    print(f"{'the most alike pairs':<26}above  side ahead")
    rows = []
    for i, a in enumerate(names):
        for b in names[i + 1:]:
            same = [np.logical_and(x, y).sum() / np.logical_or(x, y).sum() for x, y in zip(seen[a], seen[b])]
            rows.append((sorted(same)[1], a, b, same))             # the second largest counts: alike from two sides
    for much, a, b, same in sorted(rows, reverse=True)[:14]:
        print(f"{a + ' - ' + b:<26}{same[0]:5.2f} {same[1]:5.2f} {same[2]:5.2f}{'   TOO ALIKE' if much > limit else ''}")
        bad += [1] if much > limit else []
    out = Image.new("L", (len(names) * (SIZE + 10), 3 * (SIZE + 6) + 16), 235)
    d = ImageDraw.Draw(out)
    for i, n in enumerate(names):
        d.text((i * (SIZE + 10) + 6, 2), n, fill=0)
        for k, s in enumerate(seen[n]):
            out.paste(Image.fromarray(np.where(s, 20, 235).astype(np.uint8)), (i * (SIZE + 10) + 5, 16 + k * (SIZE + 6)))
    out.save(sys.argv[2])
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
