"""Drawings of ships that do not exist yet, to talk about before anything is modelled. Philipp, 2027-01-01: "Can you create artistic illustrations of several variants for a new ship and present it to me before creating the actual in-game
model. Then we can have discussions based on your drawings."

A drawing is a rough body out of a few dozen parts, seen by Blender on the processor (the graphics card is left alone) and painted over: wide strokes, ink along the edges, a sky, and words beside it. Nothing of it goes into the game.

  blender --background --factory-startup --python <variant.py>        where variant.py is:
      import sys; sys.path[:0] = ["tools/draw", "tools/space"]
      from ship_drawing import *
      ship = [...]                                       # things out of shapes.py, facets.py, flowing.py; nose along -z, y up, metres
      draw("out/draw/gnat/a", ship, title="Gnat A", idea="One sentence.", length=7, size_of="a van", notes=[((x, y, z), "what that is"), ...], paints={...})
writes a.png (1920 x 1080). At most three run at a time (out/draw/slot*), and none while out/draw/pause exists.
"""
import fcntl
import math
import os
import random
import sys
import time

import bpy
import numpy as np
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "space"))
from shapes import SUBSTANCES, body, box, copy, cut, lathe, loft, mirrored, moved, pipe          # noqa: F401  (for the variants)

W, H = 1920, 1080
# What a part is of, by the names of shapes.py: colour and how metallic, how rough, how much it shines by itself.
PAINTS = {"paint": ((0.42, 0.40, 0.36), 0.0, 0.45, 0), "metal": ((0.10, 0.10, 0.11), 0.2, 0.5, 0), "dark": ((0.030, 0.031, 0.034), 0.2, 0.6, 0), "orange": ((0.55, 0.10, 0.03), 0.0, 0.45, 0), "rubber": ((0.055, 0.057, 0.062), 0.0, 0.6, 0),
          "steel": ((0.36, 0.37, 0.38), 0.9, 0.35, 0), "duct": ((0.16, 0.155, 0.15), 0.7, 0.5, 0), "copper": ((0.50, 0.22, 0.09), 0.9, 0.35, 0), "glass": ((0.03, 0.07, 0.10), 0.0, 0.05, 0), "glow": ((1.0, 0.45, 0.14), 0, 1, 14),
          "light": ((1.0, 0.92, 0.78), 0, 1, 10), "red": ((1.0, 0.08, 0.05), 0, 1, 8), "bay": ((0.05, 0.05, 0.055), 0.3, 0.6, 0)}


def wait_for_a_place():
    os.makedirs("out/draw", exist_ok=True)
    while True:
        if not os.path.exists("out/draw/pause"):
            for i in range(3 if not os.path.exists("out/draw/slow") else 1):
                f = open(f"out/draw/slot{i}", "w")
                try:
                    fcntl.flock(f, fcntl.LOCK_EX | fcntl.LOCK_NB)
                    return f
                except OSError:
                    f.close()
        time.sleep(2)


def material(name, colour, metal, rough, shines):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.use_nodes = True
    n, l = m.node_tree.nodes, m.node_tree.links
    n.clear()
    out = n.new("ShaderNodeOutputMaterial")
    if shines:
        e = n.new("ShaderNodeEmission")
        e.inputs["Color"].default_value, e.inputs["Strength"].default_value = (*colour, 1), shines
        l.new(e.outputs[0], out.inputs[0])
        return m
    p = n.new("ShaderNodeBsdfPrincipled")
    p.inputs["Metallic"].default_value, p.inputs["Roughness"].default_value = metal, rough
    at = n.new("ShaderNodeTexCoord")
    # plates of different size, each a little lighter or darker, and wear that runs back along the ship
    plates, wear = n.new("ShaderNodeTexBrick"), n.new("ShaderNodeTexNoise")
    turn = n.new("ShaderNodeMapping")
    turn.inputs["Rotation"].default_value = (0, math.radians(90), 0)
    l.new(at.outputs["Object"], turn.inputs[0]), l.new(turn.outputs[0], plates.inputs["Vector"])
    plates.inputs["Scale"].default_value = plate_scale
    plates.inputs["Mortar Size"].default_value, plates.inputs["Bias"].default_value = 0.008, 0.0
    plates.inputs["Brick Width"].default_value, plates.inputs["Row Height"].default_value = 1.15, 0.52
    c = np.array(colour)
    for key, k in (("Color1", 0.90), ("Color2", 1.10), ("Mortar", 0.35)):
        plates.inputs[key].default_value = (*np.clip(c * k, 0, 1), 1)
    wear.inputs["Scale"].default_value = 1.7 * plate_scale
    mix, ramp = n.new("ShaderNodeMix"), n.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].position, ramp.color_ramp.elements[1].position = 0.42, 0.72
    mix.data_type, mix.blend_type = "RGBA", "MULTIPLY"
    mix.inputs[0].default_value = 0.35
    l.new(at.outputs["Object"], wear.inputs["Vector"]), l.new(wear.outputs[0], ramp.inputs[0]), l.new(plates.outputs[0], mix.inputs[6]), l.new(ramp.outputs[0], mix.inputs[7]), l.new(mix.outputs[2], p.inputs["Base Color"])
    l.new(p.outputs[0], out.inputs[0])
    return m


plate_scale = 0.5


def flat(name, node):
    """A material that shows a number instead of light: for finding edges."""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    n, l = m.node_tree.nodes, m.node_tree.links
    n.clear()
    out, e = n.new("ShaderNodeOutputMaterial"), n.new("ShaderNodeEmission")
    node(n, l, e)
    l.new(e.outputs[0], out.inputs[0])
    return m


def to_srgb(a):
    return np.where(a <= 0.0031308, 12.92 * a, 1.055 * np.maximum(a, 1e-9) ** (1 / 2.4) - 0.055)


def pixels(path):
    im = bpy.data.images.load(os.path.abspath(path), check_existing=False)
    a = np.empty(len(im.pixels), np.float32)
    im.pixels.foreach_get(a)
    a = a.reshape(im.size[1], im.size[0], 4)[::-1].copy()
    bpy.data.images.remove(im)
    return a


def box_mean(a, r):
    """The mean of the square around every pixel."""
    p = np.pad(a, ((r + 1, r), (r + 1, r)) + ((0, 0),) * (a.ndim - 2), mode="edge").cumsum(0).cumsum(1)
    k = 2 * r + 1
    return (p[k:, k:] - p[:-k, k:] - p[k:, :-k] + p[:-k, :-k]) / (k * k)


def strokes(a, r):
    """Kuwahara's filter: each pixel takes the colour of the calmest of the four squares beside it. What is left looks laid on with a wide brush."""
    a, q = np.pad(a, ((r, r), (r, r), (0, 0)), mode="edge"), r           # or what is at one edge comes in at the other
    grey = a.mean(axis=2)
    m, m1, m2 = box_mean(a.astype(np.float64), r // 2), box_mean(grey.astype(np.float64), r // 2), box_mean((grey ** 2).astype(np.float64), r // 2)
    v = np.maximum(m2 - m1 ** 2, 0)
    s = r // 2
    best, out = np.full(grey.shape, 1e9), np.zeros_like(a, dtype=np.float64)
    for dy in (-s, s):
        for dx in (-s, s):
            vs, ms = np.roll(v, (dy, dx), (0, 1)), np.roll(m, (dy, dx), (0, 1))
            k = vs < best
            best[k], out[k] = vs[k], ms[k]
    return out[q:-q, q:-q]


def noise(shape, step, rng):
    """Soft clouds, from a coarse grid of chance."""
    h, w = shape
    g = rng.random((h // step + 3, w // step + 3))
    y, x = np.arange(h) / step, np.arange(w) / step
    i, j = y.astype(int), x.astype(int)
    fy, fx = (y - i)[:, None], (x - j)[None]
    fy, fx = fy * fy * (3 - 2 * fy), fx * fx * (3 - 2 * fx)
    a, b, c, d = g[i][:, j], g[i][:, j + 1], g[i + 1][:, j], g[i + 1][:, j + 1]
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy


def sky(rng, tint):
    """A painted sky: clouds of two colours, a few stars, a limb of a planet. tint: (colour of the clouds, colour beside it, colour of the planet)."""
    y, x = np.mgrid[0:H, 0:W]
    c = sum(noise((H, W), s, rng) / (k + 1) for k, s in enumerate((420, 190, 80, 36)))
    c = (c - c.min()) / np.ptp(c)
    d = noise((H, W), 300, rng)
    base = np.array((0.018, 0.022, 0.034))
    a = base + (np.clip(c - 0.45, 0, 1) ** 1.6)[..., None] * 0.9 * (np.array(tint[0]) * d[..., None] + np.array(tint[1]) * (1 - d[..., None]))
    r, cx, cy = 1500, W * 1.02, H * 2.02
    far = np.hypot(x - cx, y - cy)
    inside, edge = np.clip((r - far) / 3, 0, 1), np.exp(-np.abs(far - r) / 26) * (far > r - 60)
    land = np.array(tint[2]) * (0.35 + 0.9 * noise((H, W), 130, rng) * noise((H, W), 47, rng))[..., None] * np.clip((r - far) / 420, 0.10, 0.5)[..., None]
    a = a * (1 - inside[..., None]) + land * inside[..., None] + edge[..., None] * np.array(tint[2]) * 0.55
    a = strokes(np.clip(a, 0, 1), 15)
    for _ in range(420):
        i, j, s = rng.integers(2, H - 3), rng.integers(2, W - 3), rng.random() ** 6
        if inside[i, j] < 0.1:
            a[i:i + 1 + (s > 0.15), j:j + 1 + (s > 0.15)] += 0.10 + 0.8 * s
    return np.clip(a, 0, 1)


def draw(path, ship, title, idea, length, size_of="", notes=(), paints=None, view=(-52, 20), side=True, seed=1, tint=((0.10, 0.24, 0.34), (0.34, 0.10, 0.07), (0.20, 0.36, 0.52)), sun=(-38, 42), plates=None, fov=32, shift=(0.03, 0.055)):
    """ship: all its things, both sides. view: from where, degrees around it (0 before its bow, negative at its left) and above it. notes: a place on the ship and a few words. paints: {substance: (colour, metal, rough, shines)} instead of PAINTS.
    plates: how many to a metre, about; else by its length. side: small drawings from the side, above and ahead at the lower edge. shift: moves the ship in the picture, in shares of it."""
    global plate_scale
    place = wait_for_a_place()                                       # noqa: F841  (kept until the program ends)
    plate_scale = plates or 5.0 / max(length, 4)
    for name, what in {**PAINTS, **(paints or {})}.items():
        material(name, *what)
    scene = bpy.context.scene
    for o in list(scene.objects):
        if o not in ship:
            bpy.data.objects.remove(o)
    low, high = np.full(3, 1e9), np.full(3, -1e9)
    for t in ship:
        v = np.array([(t.matrix_world @ p.co)[:] for p in t.data.vertices])
        low, high = np.minimum(low, v.min(axis=0)), np.maximum(high, v.max(axis=0))
        for p in t.data.polygons:
            p.use_smooth = False
        t.pass_index = random.Random(t.name).randrange(1, 250)
    middle, reach = Vector((low + high) / 2), float(np.linalg.norm(high - low)) / 2
    world = bpy.data.worlds.new("sky")
    scene.world, world.use_nodes = world, True
    world.node_tree.nodes["Background"].inputs[0].default_value, world.node_tree.nodes["Background"].inputs[1].default_value = (0.16, 0.24, 0.36, 1), 0.55
    def lamp(around, up, strong, colour, soft):
        l = bpy.data.lights.new("sun", "SUN")
        l.energy, l.color, l.angle = strong, colour, soft
        o = bpy.data.objects.new("sun", l)
        a, e = math.radians(around), math.radians(up)
        to = Vector((math.sin(a) * math.cos(e), math.sin(e), -math.cos(a) * math.cos(e)))
        o.rotation_euler = to.to_track_quat("Z", "Y").to_euler()
        scene.collection.objects.link(o)
    lamp(view[0] + sun[0], sun[1], 5.2, (1.0, 0.93, 0.82), 0.02), lamp(view[0] + 160, 18, 1.8, (0.45, 0.66, 1.0), 0.1)
    cam = bpy.data.objects.new("camera", bpy.data.cameras.new("camera"))
    scene.collection.objects.link(cam)
    scene.camera = cam
    r = scene.render
    r.engine, r.threads_mode, r.threads = "CYCLES", "FIXED", 3
    scene.cycles.device, scene.cycles.use_denoising, scene.cycles.max_bounces = "CPU", True, 4
    r.film_transparent, scene.view_settings.view_transform = True, "Standard"
    r.image_settings.file_format, r.image_settings.color_mode, r.image_settings.color_depth = "PNG", "RGBA", "16"
    normal = flat("normals", lambda n, l, e: (lambda g, m: (setattr(m, "operation", "MULTIPLY_ADD"), m.inputs[1].__setattr__("default_value", (0.5,) * 3), m.inputs[2].__setattr__("default_value", (0.5,) * 3), l.new(g.outputs["Normal"], m.inputs[0]), l.new(m.outputs[0], e.inputs[0])))(n.new("ShaderNodeNewGeometry"), n.new("ShaderNodeVectorMath")))
    deep = flat("depths", lambda n, l, e: (lambda c, m: (setattr(m, "operation", "DIVIDE"), m.inputs[1].__setattr__("default_value", 8 * reach), l.new(c.outputs["View Distance"], m.inputs[0]), l.new(m.outputs[0], e.inputs[0])))(n.new("ShaderNodeCameraData"), n.new("ShaderNodeMath")))
    def look(around, up, size, samples, name, ortho=None, moved_by=(0, 0)):
        a, e = math.radians(around), math.radians(up)
        to = Vector((math.sin(a) * math.cos(e), math.sin(e), -math.cos(a) * math.cos(e)))
        r.resolution_x, r.resolution_y, r.resolution_percentage = *size, 100
        cam.data.angle, cam.data.shift_x, cam.data.shift_y = math.radians(fov), -moved_by[0], -moved_by[1]
        cam.data.type = "ORTHO" if ortho else "PERSP"
        if ortho:
            cam.data.ortho_scale = ortho
        away = 3.4 * reach if ortho else 1.02 * reach / math.sin(math.radians(fov) * size[1] / size[0] / 2) * 0.70
        cam.location, cam.data.clip_end = middle + away * to, 20 * reach
        above = Vector((0, 1, 0)) if abs(up) < 80 else Vector((-1, 0, 0))                # from above the nose looks to the right, as it does from the side
        z = to.normalized()
        x = above.cross(z).normalized()
        cam.matrix_world = Matrix.Translation(cam.location) @ Matrix((x, z.cross(x), z)).transposed().to_4x4()
        out = []
        for what, override, many in (("light", None, samples), ("normals", normal, 1), ("depths", deep, 1)):
            bpy.context.view_layer.material_override = override
            scene.cycles.samples, scene.cycles.use_denoising = many, override is None
            r.filter_size = 1.2 if override is None else 0.01
            r.filepath = os.path.abspath(f"{path}_{name}_{what}.png")
            bpy.ops.render.render(write_still=True)
            out.append(pixels(r.filepath))
            os.remove(r.filepath)
        return out
    def inked(light, normals, depths, wide):
        """Painted and inked, with how much of each pixel is ship."""
        cover = light[..., 3:]
        c = light[..., :3]
        solid = np.where(cover > 0, c, 0)
        painted = strokes(np.clip(solid, 0, 1), 9 if wide else 3)
        painted = 0.62 * painted + 0.38 * np.clip(solid, 0, 1)
        n, d = normals[..., :3], depths[..., 0] * normals[..., 3]
        turn = sum(np.abs(np.roll(n, s, k) - n).sum(axis=2) for k in (0, 1) for s in (1,))
        step = sum(np.abs(np.roll(d, s, k) - d) for k in (0, 1) for s in (1,))
        ink = np.clip(1.3 * np.clip(turn - 0.18, 0, 1) + 90 * np.clip(step - 0.004, 0, 0.02), 0, 1)
        hull = np.abs(np.roll(cover[..., 0], 1, 0) - cover[..., 0]) + np.abs(np.roll(cover[..., 0], 1, 1) - cover[..., 0])
        ink = np.maximum(ink, np.clip(hull, 0, 1))
        if wide:
            ink = np.clip(1.5 * box_mean(ink, 1), 0, 1)
        return painted * (1 - 0.88 * ink[..., None]), np.maximum(cover, ink[..., None] * 0.9)
    rng = np.random.default_rng(seed)
    a = sky(rng, tint)
    painted, cover = inked(*look(*view, (W, H), 48, "main", moved_by=shift), True)
    glow = np.clip(painted - 0.75, 0, 1)
    a = a * (1 - cover) + painted * cover
    a += 1.1 * box_mean(box_mean(glow * cover, 14), 14)
    from bpy_extras.object_utils import world_to_camera_view
    where = [(world_to_camera_view(scene, cam, Vector(p)), words) for p, words in notes]
    a *= (0.94 + 0.12 * noise((H, W), 3, rng))[..., None]                       # the tooth of the paper
    strip = []
    if side:
        for around, up, name in ((90, 0, "side"), (0, 90, "above"), (0, 0, "ahead")):
            strip.append(inked(*look(around, up, (520, 260), 16, name, ortho=2.75 * reach), False))
    np.savez_compressed(path + ".npz", a=(255 * np.clip(to_srgb(np.clip(a, 0, 1)), 0, 1)).astype(np.uint8), **{f"s{i}": (255 * np.clip(to_srgb(np.clip(p, 0, 1)), 0, 1)).astype(np.uint8) for i, (p, c) in enumerate(strip)},
                        **{f"c{i}": (255 * np.clip(c[..., 0], 0, 1)).astype(np.uint8) for i, (p, c) in enumerate(strip)}, where=np.array([(p.x * W, (1 - p.y) * H) for p, _ in where]).reshape(-1, 2))
    import json
    import subprocess
    with open(path + ".json", "w") as f:
        json.dump({"title": title, "idea": idea, "length": length, "size": [round(float(x), 1) for x in high - low], "size_of": size_of, "notes": [w for _, w in where]}, f)
    subprocess.run([os.environ.get("PYTHON", "python3"), os.path.join(os.path.dirname(os.path.abspath(__file__)), "lettering.py"), path], check=True)
