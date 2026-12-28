"""Plain colours instead of textures, to judge shapes: every stuff one flat field."""
import os

import numpy as np
from PIL import Image

from yard import CELLS, PRIMITIVES, strip_uv

COLOURS = {"paint": (200, 197, 186, 0.5, 0), "metal": (150, 150, 152, 0.4, 1), "dark": (45, 46, 50, 0.6, 0), "heat": (120, 105, 95, 0.4, 1), "gap": (18, 18, 20, 0.8, 0), "rubber": (25, 25, 26, 0.7, 0), "copper": (170, 110, 70, 0.4, 1),
           "blanket": (190, 170, 110, 0.5, 0), "orange": (200, 90, 20, 0.5, 0), "red": (160, 25, 20, 0.5, 0), "seat": (62, 64, 56, 0.8, 0), "helmet": (215, 215, 210, 0.3, 0), "visor": (20, 16, 10, 0.08, 0), "bay": (60, 62, 60, 0.6, 0.5),
           "steel": (112, 114, 118, 0.42, 1), "duct": (70, 66, 62, 0.5, 1), "glass": (5, 6, 8, 0.05, 0), "glow": (5, 5, 5, 0.5, 0), "light": (5, 5, 5, 0.5, 0), "edge": (150, 148, 140, 0.45, 0.7)}


def finish(ship, out, log):
    os.makedirs(out, exist_ok=True)
    base, orm = np.zeros((16, CELLS * 8, 3), np.uint8), np.zeros((16, CELLS * 8, 3), np.uint8)
    for i, c in enumerate(COLOURS.values()):
        base[:, i * 8:i * 8 + 8] = c[:3]
        orm[:, i * 8:i * 8 + 8] = (255, int(c[3] * 255), int(c[4] * 255))
    Image.fromarray(base).save(os.path.join(out, "base.png"))
    Image.fromarray(orm).save(os.path.join(out, "orm.png"))
    ship.a["uv"] = strip_uv(ship.a["at"], ship.a["stuff"])
    ship.twins()
    plain = {"pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicRoughnessTexture": {"index": 1}}}
    materials = [dict(plain, name=n) for n in PRIMITIVES]
    materials[2] = {"name": "glass", "pbrMetallicRoughness": {"baseColorFactor": [0.8, 0.9, 0.9, 1], "metallicFactor": 0, "roughnessFactor": 0.05}, "extensions": {"KHR_materials_transmission": {"transmissionFactor": 0.9}}}
    materials[3] = {"name": "glow", "pbrMetallicRoughness": {"baseColorFactor": [0.02, 0.02, 0.02, 1]}, "emissiveFactor": [0.12, 0.38, 1], "extensions": {"KHR_materials_emissive_strength": {"emissiveStrength": 12}}}
    materials[4] = {"name": "light", "pbrMetallicRoughness": {"baseColorFactor": [0.02, 0.02, 0.02, 1]}, "emissiveFactor": [1, 0.7, 0.3], "extensions": {"KHR_materials_emissive_strength": {"emissiveStrength": 3}}}
    total, points = ship.write(out, materials, ["base.png", "orm.png"])
    counts = {n: int((ship.a["sheet"] == i).sum()) for i, n in enumerate(PRIMITIVES)}
    log(f"{total} triangles, {points} corners, {counts}")
    names, many = np.unique(ship.a["part"], return_counts=True)
    log(", ".join(f"{ship.names[i]} {k}" for i, k in sorted(zip(names, many), key=lambda x: -x[1])))
    at = ship.a["at"].reshape(-1, 3)
    log(f"from {at.min(axis=0).round(2)} to {at.max(axis=0).round(2)}")
    a = ship.a
    face = np.linalg.norm(np.cross(a["at"][:, 1] - a["at"][:, 0], a["at"][:, 2] - a["at"][:, 0]), axis=1) / 2
    charted = ~a["tile"] & (a["sheet"] < 2)
    half = ~a["shared"] & (a["share"] >= 2)
    log("square metres with a chart: " + ", ".join(f"{n} {face[charted & (a['part'] == i)].sum():.1f}" for i, n in enumerate(ship.names) if (charted & (a["part"] == i)).any()))
