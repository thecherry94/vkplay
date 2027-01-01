"""Pictures of ships that do not exist yet, to talk about before anything is modelled. Philipp, 2027-01-01: "Can you create artistic illustrations of several variants for a new ship and present it to me before creating the actual in-game
model. Then we can have discussions based on your drawings." And about the first ones, with ink along the edges and wide strokes: "The designs are too stylized and many details are too exaggerated."

So a picture is what a photograph of the ship in the game would be: a rough body out of a few dozen parts, in the paints and with the plates of our ships (plate_sheet.py), one hard sun, a planet's faint light from the other side, lamps on the
hull, and the game's own sky behind it. Blender draws it on the processor; the graphics card is left alone. Nothing of it goes into the game.

  blender --background --factory-startup --python <variant.py>        where variant.py is:
      import sys; sys.path[:0] = ["tools/draw", "tools/space"]
      from ship_drawing import *
      ship = [...]                                       # things out of shapes.py, facets.py, flowing.py; nose along -z, y up, metres
      draw("out/draw/gnat/a", ship, title="Gnat A", idea="One sentence.", length=7, size_of="a van", notes=[((x, y, z), "what that is"), ...], paints={...})
writes a.png (1920 x 1080). VKPLAY_DRAFT=1: small and quick, for looking at a shape; VKPLAY_VIEW=140,20: from there instead, as <path>_140.png. At most three run at a time (out/draw/slot*), and none while out/draw/pause exists.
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
# What a part is of, by the names of shapes.py: colour, how metallic, how rough, how much it shines by itself. The colours are those of our raiders; the Watch is grey and blue, Kestrel's ships light grey.
PAINTS = {"paint": ((0.245, 0.228, 0.195), 0.25, 0.42, 0), "metal": ((0.046, 0.046, 0.047), 0.25, 0.46, 0), "dark": ((0.022, 0.022, 0.023), 0.2, 0.50, 0), "orange": ((0.225, 0.026, 0.014), 0.2, 0.44, 0), "rubber": ((0.03, 0.03, 0.032), 0.0, 0.7, 0),
          "steel": ((0.34, 0.34, 0.34), 0.95, 0.36, 0), "duct": ((0.16, 0.155, 0.15), 0.8, 0.45, 0), "copper": ((0.42, 0.20, 0.10), 1.0, 0.42, 0), "glass": ((0.02, 0.025, 0.03), 0.0, 0.05, 0), "glow": ((1.0, 0.40, 0.11), 0, 1, 18),
          "light": ((1.0, 0.78, 0.52), 0, 1, 30), "red": ((1.0, 0.05, 0.03), 0, 1, 14), "bay": ((0.040, 0.040, 0.040), 0.1, 0.8, 0), "seat": ((0.03, 0.03, 0.03), 0, 0.8, 0), "helmet": ((0.5, 0.5, 0.48), 0, 0.4, 0), "visor": ((0.02, 0.02, 0.02), 0.5, 0.1, 0),
          "heat": ((0.20, 0.12, 0.08), 0.9, 0.4, 0), "gap": ((0.006, 0.006, 0.006), 0, 0.9, 0), "blanket": ((0.45, 0.33, 0.12), 0.9, 0.4, 0), "edge": ((0.40, 0.39, 0.37), 0.9, 0.35, 0)}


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


LAMPS = []                         # (place, where to, how far it reaches): said by `lamp`


def lamp(m, size=0.10, reach=3.0):
    """A small lamp on the skin that shines back along it. m: where, from Skin.hit (detail.py): y out of the skin, z along it. Returns its things."""
    from flowing import lamp_of, small_lamp
    LAMPS.append((*lamp_of(m, size), reach))
    return small_lamp(m, size)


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
    p.inputs["Metallic"].default_value, p.inputs["Roughness"].default_value, p.inputs["Base Color"].default_value = metal, rough, (*colour, 1)
    if name == "glass":                                                          # thin, a little tinted: what lies behind it shows
        through, either, facing = n.new("ShaderNodeBsdfTransparent"), n.new("ShaderNodeMixShader"), n.new("ShaderNodeFresnel")
        through.inputs[0].default_value, facing.inputs["IOR"].default_value = (0.42, 0.46, 0.50, 1), 1.9
        l.new(facing.outputs[0], either.inputs[0]), l.new(through.outputs[0], either.inputs[1]), l.new(p.outputs[0], either.inputs[2]), l.new(either.outputs[0], out.inputs[0])
        return m
    l.new(p.outputs[0], out.inputs[0])
    at = n.new("ShaderNodeNewGeometry").outputs["Position"]
    edge = n.new("ShaderNodeBevel")                                              # no edge is as sharp as a knife: it catches light
    edge.samples, edge.inputs["Radius"].default_value = 4, 0.022 * plate_scale
    l.new(edge.outputs[0], p.inputs["Normal"])
    if name not in ("paint", "metal", "orange", "dark"):
        return m
    where, sheet, parts = n.new("ShaderNodeMapping"), n.new("ShaderNodeTexImage"), n.new("ShaderNodeSeparateColor")
    sheet.image = bpy.data.images.load(os.path.abspath("out/draw/plates.png"), check_existing=True)
    sheet.image.colorspace_settings.name = "Non-Color"
    sheet.projection, sheet.projection_blend = "BOX", 0.0
    where.inputs["Scale"].default_value = (1 / (16.0 * plate_scale),) * 3
    where.inputs["Location"].default_value = (0.5, 0.13, 0.31)
    l.new(at, where.inputs[0]), l.new(where.outputs[0], sheet.inputs[0]), l.new(sheet.outputs[0], parts.inputs[0])
    def sum_of(how, a, b, clamp=False):
        q = n.new("ShaderNodeMath")
        q.operation, q.use_clamp = how, clamp
        for i, x in enumerate((a, b)):
            if isinstance(x, (int, float)):
                q.inputs[i].default_value = x
            else:
                l.new(x, q.inputs[i])
        return q.outputs[0]
    # dirt that runs back along the ship, hardly to be seen, and large soft differences
    def spots(scale, along, detail):
        q, t = n.new("ShaderNodeMapping"), n.new("ShaderNodeTexNoise")
        q.inputs["Scale"].default_value = (scale, scale, scale * along)
        t.inputs["Scale"].default_value, t.inputs["Detail"].default_value = 1.0, detail
        l.new(at, q.inputs[0]), l.new(q.outputs[0], t.inputs["Vector"])
        return t.outputs[0]
    streaks, clouds = spots(2.2 / plate_scale, 0.07, 4), spots(0.5 / plate_scale, 1.0, 3)
    tone = sum_of("MULTIPLY", sum_of("DIVIDE", parts.outputs[0], 0.8), sum_of("SUBTRACT", 1.16, sum_of("ADD", sum_of("MULTIPLY", streaks, 0.22), sum_of("MULTIPLY", clouds, 0.12))))
    shade = n.new("ShaderNodeVectorMath")
    shade.operation = "SCALE"
    shade.inputs[0].default_value = colour
    l.new(tone, shade.inputs["Scale"]), l.new(shade.outputs[0], p.inputs["Base Color"])
    l.new(sum_of("ADD", rough - 0.5 - 0.06, sum_of("ADD", parts.outputs[2], sum_of("MULTIPLY", clouds, 0.12)), True), p.inputs["Roughness"])
    bump = n.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value, bump.inputs["Distance"].default_value = 0.8, 0.010 * plate_scale
    l.new(parts.outputs[1], bump.inputs["Height"]), l.new(edge.outputs[0], bump.inputs["Normal"]), l.new(bump.outputs[0], p.inputs["Normal"])
    return m


plate_scale = 1.0


def pixels(path):
    im = bpy.data.images.load(os.path.abspath(path), check_existing=False)
    a = np.empty(len(im.pixels), np.float32)
    im.pixels.foreach_get(a)
    a = a.reshape(im.size[1], im.size[0], 4)[::-1].copy()
    bpy.data.images.remove(im)
    return a


def shown(a):
    """Light as a screen shows it: the curve of the game (Khronos' neutral one, tonemap.slang), then sRGB."""
    low = a.min(axis=2, keepdims=True)
    a = a - np.where(low < 0.08, low - 6.25 * low * low, 0.04)
    peak = a.max(axis=2, keepdims=True)
    start = 0.8 - 0.04
    d = 1 - start
    new = 1 - d * d / np.maximum(peak + d - start, 1e-6)
    grey = 1 - 1 / (0.15 * np.maximum(peak - new, 0) + 1)
    b = a * new / np.maximum(peak, 1e-6)
    a = np.clip(np.where(peak < start, a, b * (1 - grey) + new * grey), 0, 1)
    return np.where(a <= 0.0031308, 12.92 * a, 1.055 * np.maximum(a, 1e-9) ** (1 / 2.4) - 0.055)


def box_mean(a, r):
    """The mean of the square around every pixel."""
    p = np.pad(a, ((r + 1, r), (r + 1, r)) + ((0, 0),) * (a.ndim - 2), mode="edge").cumsum(0).cumsum(1)
    k = 2 * r + 1
    return (p[k:, k:] - p[:-k, k:] - p[k:, :-k] + p[:-k, :-k]) / (k * k)


def sky(seed):
    """A picture of the game's own sky (out/draw/sky/*.png), or stars on black as long as there is none."""
    import glob
    found = sorted(glob.glob("out/draw/sky/*.png"))
    if found:
        return pixels(found[seed % len(found)])[..., :3].astype(np.float64)
    rng = np.random.default_rng(seed)
    a = np.full((H, W, 3), 0.012)
    for _ in range(900):
        i, j, s = rng.integers(2, H - 3), rng.integers(2, W - 3), rng.random() ** 8
        a[i, j] += 0.12 + 0.85 * s
        if s > 0.4:
            a[i, j + 1] += 0.3 * s
            a[i + 1, j] += 0.3 * s
    return np.clip(a, 0, 1)


def draw(path, ship, title, idea, length, size_of="", notes=(), paints=None, view=(-52, 20), side=True, seed=0, sun=(-28, 40), fill=(0.55, 0.68, 1.0), plates=None, fov=28, shift=(0.03, 0.03), eye=None, measures="", samples=110):
    """ship: all its things, both sides. view: from where, degrees around it (0 before its bow, negative at its left) and above it. sun: where the sun stands, counted from there. notes: a place on the ship and a few words.
    paints: {substance: (colour, metal, rough, shines)} instead of PAINTS. plates: how large they are, 1 as on a fighter of 26 m; else by its length. fill: the colour of the planet's faint light from the other side.
    side: small pictures from the side, above and ahead at the lower edge. shift: moves the ship in the picture, in shares of it. seed: which sky.
    For places that are larger than a ship: eye=((x, y, z), (x, y, z)): the camera stands at the first place and looks at the second, instead of `view` (which VKPLAY_VIEW brings back). measures: words instead of its length, width and height.
    samples: how often each pixel is looked at."""
    global plate_scale
    draft = bool(os.environ.get("VKPLAY_DRAFT"))
    if os.environ.get("VKPLAY_VIEW"):                                # "140,20": from somewhere else, to look at the other side; written beside the picture
        view = tuple(float(q) for q in os.environ["VKPLAY_VIEW"].split(","))
        path, side, eye = f"{path}_{view[0]:g}", False, None
    place = None if draft else wait_for_a_place()                    # noqa: F841  (kept until the program ends)
    plate_scale = plates or min(max((length / 26) ** 0.6, 0.55), 4)
    for name, what in {**PAINTS, **(paints or {})}.items():
        material(name, *what)
    scene = bpy.context.scene
    for o in list(scene.objects):
        if o not in ship:
            bpy.data.objects.remove(o)
    low, high = np.full(3, 1e9), np.full(3, -1e9)
    for t in ship:
        v = np.empty(3 * len(t.data.vertices))
        t.data.vertices.foreach_get("co", v)
        v = v.reshape(-1, 3) @ np.array(t.matrix_world.to_3x3()).T + np.array(t.matrix_world.translation)
        low, high = np.minimum(low, v.min(axis=0)), np.maximum(high, v.max(axis=0))
    middle, reach = Vector((low + high) / 2), float(np.linalg.norm(high - low)) / 2
    world = bpy.data.worlds.new("sky")
    scene.world, world.use_nodes = world, True
    back = world.node_tree.nodes["Background"]
    back.inputs[0].default_value = (0.30, 0.42, 0.62, 1)
    lit = []
    def shines(around, up, strong, colour, soft):
        q = bpy.data.lights.new("sun", "SUN")
        q.energy, q.color, q.angle = strong, colour, soft
        o = bpy.data.objects.new("sun", q)
        a, e = math.radians(around), math.radians(up)
        o.rotation_euler = Vector((math.sin(a) * math.cos(e), math.sin(e), -math.cos(a) * math.cos(e))).to_track_quat("Z", "Y").to_euler()
        scene.collection.objects.link(o)
        lit.append(o)
    def light(around, photo):
        """photo: one hard sun and next to nothing else; if not, soft light from everywhere, in which a shape can be read."""
        for o in lit:
            bpy.data.objects.remove(o)
        lit.clear()
        back.inputs[1].default_value = 0.030 if photo else 0.55
        shines(around + sun[0], sun[1], 7.5 if photo else 4.0, (1.0, 0.95, 0.88), 0.006), shines(around + 150, -25, 0.50 if photo else 0.8, fill, 0.9)
    for at, way, far in LAMPS:
        q = bpy.data.lights.new("lamp", "SPOT")
        q.energy, q.color, q.spot_size, q.spot_blend, q.shadow_soft_size = 26 * far * far / 9, (1.0, 0.72, 0.42), math.radians(95), 0.8, 0.05
        o = bpy.data.objects.new("lamp", q)
        o.matrix_world = Matrix.Translation(at) @ (-Vector(way)).to_track_quat("Z", "Y").to_matrix().to_4x4()
        scene.collection.objects.link(o)
    cam = bpy.data.objects.new("camera", bpy.data.cameras.new("camera"))
    scene.collection.objects.link(cam)
    scene.camera = cam
    r = scene.render
    r.engine, r.threads_mode, r.threads = "CYCLES", "FIXED", 3
    scene.cycles.device, scene.cycles.use_denoising, scene.cycles.max_bounces = "CPU", True, 5
    r.film_transparent = True
    r.image_settings.file_format, r.image_settings.color_mode, r.image_settings.color_depth = "OPEN_EXR", "RGBA", "16"
    def look(around, up, size, samples, name, ortho=None, moved_by=(0, 0), eye=None):
        if eye:
            d = (Vector(eye[0]) - Vector(eye[1])).normalized()
            around, up = math.degrees(math.atan2(d.x, -d.z)), math.degrees(math.asin(d.y))
        a, e = math.radians(around), math.radians(up)
        to = Vector((math.sin(a) * math.cos(e), math.sin(e), -math.cos(a) * math.cos(e)))
        r.resolution_x, r.resolution_y, r.resolution_percentage = *size, 100
        cam.data.angle, cam.data.shift_x, cam.data.shift_y = math.radians(fov), -moved_by[0], -moved_by[1]
        cam.data.type = "ORTHO" if ortho else "PERSP"
        if ortho:
            cam.data.ortho_scale = ortho
        away = 3.4 * reach if ortho else 1.02 * reach / math.sin(math.radians(fov) * size[1] / size[0] / 2) * 0.70
        cam.location, cam.data.clip_end = Vector(eye[0]) if eye else middle + away * to, 20 * reach
        above = Vector((0, 1, 0)) if abs(up) < 80 else Vector((-1, 0, 0))                # from above the nose looks to the right, as it does from the side
        z = to.normalized()
        x = above.cross(z).normalized()
        cam.matrix_world = Matrix.Translation(cam.location) @ Matrix((x, z.cross(x), z)).transposed().to_4x4()
        light(around if abs(up) < 80 else -60, ortho is None)
        scene.cycles.samples = samples
        r.filepath = os.path.abspath(f"{path}_{name}.exr")
        bpy.ops.render.render(write_still=True)
        out = pixels(r.filepath)
        os.remove(r.filepath)
        return np.maximum(out[..., :3], 0), np.clip(out[..., 3:], 0, 1)
    size = (W // 2, H // 2) if draft else (W, H)
    a, cover = look(*view, size, 24 if draft else samples, "main", moved_by=shift, eye=eye)
    if draft:
        a, cover = (np.repeat(np.repeat(q, 2, 0), 2, 1) for q in (a, cover))
    # what is very bright spills a little, as it does in the game's lens
    hot = np.clip(a - 1.2, 0, 12)
    spill = sum(box_mean(box_mean(hot, k), k) * f for k, f in ((4, 0.10), (20, 0.08), (70, 0.05)))
    a = np.clip(sky(seed) * (1 - cover) + shown(a + spill) * np.maximum(cover, np.clip(4 * spill, 0, 1)), 0, 1)
    from bpy_extras.object_utils import world_to_camera_view
    where = [(world_to_camera_view(scene, cam, Vector(p)), words) for p, words in notes]
    strip = []
    if side:
        for around, up, name in ((90, 0, "side"), (0, 90, "above"), (0, 0, "ahead")):
            p, c = look(around, up, (728, 364), 12 if draft else 32, name, ortho=2.5 * reach)
            strip.append((shown(p), c))
    byte = lambda q: (255 * np.clip(q, 0, 1) + 0.5).astype(np.uint8)
    np.savez_compressed(path + ".npz", a=byte(a), **{f"s{i}": byte(p) for i, (p, c) in enumerate(strip)}, **{f"c{i}": byte(c[..., 0]) for i, (p, c) in enumerate(strip)}, where=np.array([(p.x * W, (1 - p.y) * H) for p, _ in where]).reshape(-1, 2))
    import json
    import subprocess
    with open(path + ".json", "w") as f:
        json.dump({"title": title, "idea": idea, "length": length, "size": [round(float(x), 1) for x in high - low], "size_of": size_of, "measures": measures, "notes": [w for _, w in where]}, f)
    subprocess.run([os.environ.get("PYTHON", "python3"), os.path.join(os.path.dirname(os.path.abspath(__file__)), "lettering.py"), path], check=True)
