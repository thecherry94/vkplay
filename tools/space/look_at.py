"""Pictures of a finished ship, from its glTF file, by Cycles on the processor.
  blender --background --factory-startup -t 4 --python tools/space/look_at.py -- <file.gltf> <out folder or .jpg> [views=game,front,wing,cockpit] [size=960x540] [samples=24] [sheet=1]
"""
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector

VIEWS = {   # where the camera is, what it looks at, how wide it sees (degrees, up and down), all in the game's axes
    "game": ((0, 8.5, 34), (0, 1.0, -20), 60),
    "chase": ((7, 8.5, 23), (0, 0, 0.5), 32),
    "chase2": ((-7.6, 7.4, 21), (0.15, 0.1, 0.3), 29),
    "front": ((-9.5, 5.0, -18), (0, -0.1, 0.0), 34),
    "front2": ((11, 6.5, -17), (0, 0, 0.5), 34),
    "wing": ((5.6, 4.2, -3.2), (2.6, 0.1, 1.9), 48),
    "wing2": ((-5.8, 3.6, 7.6), (-2.2, 0.2, 2.6), 48),
    "cockpit": ((1.9, 2.3, -8.0), (0, 0.85, -4.2), 38),
    "cockpit2": ((-1.7, 2.6, -5.9), (0, 0.9, -4.1), 46),
    "nozzle": ((4.6, 1.9, 12.6), (1.9, 0.1, 7.4), 38),
    "back": ((5.2, 4.2, 11.5), (0.4, 0.4, 3.0), 50),
    "top": ((0, 30, 0.01), (0, 0, 0), 38),
    "below": ((8, -9, -12), (0, 0, 0), 38),
    "nose": ((3.0, 1.4, -11.5), (0, -0.2, -7.4), 40),
    "side": ((26, 1.5, -0.5), (0, 0.3, -0.5), 38),
    "deck": ((2.2, 4.6, 8.4), (0.9, 0.8, 2.6), 46),
    "belly": ((3.4, -4.2, -6.4), (0, -1.1, -1.9), 40),
    "belly2": ((-3.2, -3.4, 3.4), (0, -1.1, -1.8), 42),
    "hero": ((8.6, 4.6, 14.5), (0.4, 0.1, 0.4), 40),
}


# The same for a larger ship: every distance times so much (big=2).
def larger(by):
    for name, (at, to, wide) in VIEWS.items():
        VIEWS[name] = tuple(by * x for x in at), tuple(by * x for x in to), wide


def game(p):                                    # Blender's importer turns y up into z up
    return Vector((p[0], -p[2], p[1]))


def open_scene(path, fill=0.8):
    for thing in list(bpy.data.objects):
        bpy.data.objects.remove(thing)
    bpy.ops.import_scene.gltf(filepath=path)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.render.threads_mode, scene.render.threads = "FIXED", 4
    scene.cycles.max_bounces, scene.cycles.use_denoising = 6, True
    scene.cycles.denoiser = "OPENIMAGEDENOISE"
    for m in bpy.data.materials:                # thin panes: Blender would bend light as solid glass does
        if m.name.startswith("glass"):
            t, l = m.node_tree.nodes, m.node_tree.links
            t.clear()
            out, mix, clear, shine, edge = (t.new(n) for n in ("ShaderNodeOutputMaterial", "ShaderNodeMixShader", "ShaderNodeBsdfTransparent", "ShaderNodeBsdfGlossy", "ShaderNodeFresnel"))
            clear.inputs[0].default_value = (0.72, 0.80, 0.80, 1)
            shine.inputs["Roughness"].default_value = 0.03
            edge.inputs[0].default_value = 1.5
            l.new(edge.outputs[0], mix.inputs[0]), l.new(clear.outputs[0], mix.inputs[1]), l.new(shine.outputs[0], mix.inputs[2]), l.new(mix.outputs[0], out.inputs[0])

    names = [i.name for i in scene.view_settings.bl_rna.properties["view_transform"].enum_items]
    if "AgX" not in names:                      # this Blender did not find its colours (it says so at the start) and reads sRGB pictures as if they were linear
        for m in bpy.data.materials:
            tree = m.node_tree
            for link in list(tree.links) if tree else []:
                if link.from_node.type == "TEX_IMAGE" and link.from_node.image and link.from_node.image.colorspace_settings.name != "Non-Color" and link.from_socket.name == "Color":
                    if "orm" in link.from_node.image.name or "normal" in link.from_node.image.name:
                        continue
                    source, target = link.from_socket, link.to_socket
                    curve = tree.nodes.new("ShaderNodeGamma")
                    curve.inputs["Gamma"].default_value = 2.2
                    tree.links.new(source, curve.inputs["Color"]), tree.links.new(curve.outputs["Color"], target)

    def sun(way, strength, colour, size):
        light = bpy.data.lights.new("sun", "SUN")
        light.energy, light.color, light.angle = strength, colour, math.radians(size)
        thing = bpy.data.objects.new("sun", light)
        thing.rotation_euler = (-game(way)).to_track_quat("-Z", "Y").to_euler()
        scene.collection.objects.link(thing)
        return thing
    sun((-0.62, 0.62, 0.40), 5.2, (1.0, 0.95, 0.87), 0.6)               # `way`: where it stands
    sun((0.35, -0.9, 0.1), fill, (0.35, 0.55, 1.0), 40)
    world = bpy.data.worlds.new("space")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.0006, 0.0008, 0.0014, 1)
    scene.world = world
    camera = bpy.data.objects.new("camera", bpy.data.cameras.new("camera"))
    camera.data.sensor_fit = "VERTICAL"
    scene.collection.objects.link(camera)
    scene.camera = camera
    return scene


def develop(light):
    """Linear light to a picture: a little glow of the lens, and Hable's curve. By hand, since not every Blender finds its own colour management."""
    from PIL import Image
    light = np.clip(np.nan_to_num(light), 0, 60)
    tall, wide = (n // 4 * 4 for n in light.shape[:2])
    small = np.minimum(light[:tall, :wide], 20).reshape(tall // 4, 4, wide // 4, 4, 3).mean(axis=(1, 3))
    glow = 0
    for share in (0.006, 0.025):
        r = light.shape[0] * share / 4
        k = np.exp(-0.5 * (np.arange(-int(3 * r) - 1, int(3 * r) + 2) / r) ** 2)
        soft = small
        for axis in (0, 1):
            soft = np.apply_along_axis(lambda row: np.convolve(row, k / k.sum(), "same"), axis, soft)
        glow = glow + np.stack([np.asarray(Image.fromarray(soft[..., c].astype(np.float32)).resize((light.shape[1], light.shape[0]), Image.BICUBIC)) for c in range(3)], -1)
    light = light * 0.95 + 0.025 * glow
    curve = lambda x: (x * (0.22 * x + 0.03) + 0.002) / (x * (0.22 * x + 0.30) + 0.06) - 0.002 / 0.06
    shown = np.clip(curve(light * 1.9) / curve(11.2), 0, 1)
    shown = np.where(shown <= 0.0031308, 12.92 * shown, 1.055 * np.maximum(shown, 1e-9) ** (1 / 2.4) - 0.055)
    return Image.fromarray((shown * 255 + 0.5).astype(np.uint8))


def shoot(scene, view, path, size, samples, exposure=0.0):
    at, to, wide = VIEWS[view]
    camera = scene.camera
    camera.location = game(at)
    look = game(to) - game(at)
    camera.rotation_euler = look.to_track_quat("-Z", "Y").to_euler() if view != "top" else Matrix.Rotation(0, 3, "X").to_euler()
    camera.data.angle = math.radians(wide)
    camera.data.clip_start = 0.05
    scene.render.resolution_x, scene.render.resolution_y = size
    scene.render.resolution_percentage = 100
    scene.cycles.samples = samples
    kind = scene.render.image_settings
    kind.file_format, kind.color_depth = "OPEN_EXR", "16"
    scene.render.filepath = path + ".exr"
    bpy.ops.render.render(write_still=True)
    picture = bpy.data.images.load(path + ".exr")
    light = np.empty(size[0] * size[1] * 4, np.float32)
    picture.pixels.foreach_get(light)
    bpy.data.images.remove(picture)
    os.remove(path + ".exr")
    develop(light.reshape(size[1], size[0], 4)[::-1, :, :3] * 2 ** exposure).save(path, quality=93)


if __name__ == "__main__":
    words = sys.argv[sys.argv.index("--") + 1:]
    wish = dict(w.split("=", 1) for w in words[2:])
    size = tuple(int(x) for x in wish.get("size", "960x540").split("x"))
    larger(float(wish.get("big", 1)))
    scene = open_scene(words[0], float(wish.get("fill", 0.8)))
    samples = int(wish.get("samples", 24))
    if "sheet" in wish:                         # four views in one picture
        from PIL import Image
        whole = Image.new("RGB", (1920, 1080))
        for i, view in enumerate(wish.get("views", "chase2,front,wing2,cockpit2").split(",")):
            part = f"{words[1]}.{i}.jpg"
            shoot(scene, view, part, (956, 536), samples, float(wish.get("exposure", 0.55)))
            whole.paste(Image.open(part), ((i % 2) * 964, (i // 2) * 544))
            os.remove(part)
        whole.save(words[1], quality=93)
    else:
        os.makedirs(words[1], exist_ok=True)
        for view in wish.get("views", "game,front,wing,cockpit").split(","):
            shoot(scene, view, os.path.join(words[1], f"{view}.jpg"), size, samples, float(wish.get("exposure", 0.3)))
