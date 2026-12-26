"""How much would better eyes and better skin bring, before anybody writes a shader for them?

    blender --background --factory-startup -t 4 --python tools/people/cycles_face.py -- <out folder> [clip=B] [only=today,walk] [film=120]

One of our people stands in our town, in the light of our lamps, and Blender's Cycles calculates the face as slowly as it
likes. Several times, each with one thing changed:
    today    as our renderer has it: one lobe of shine, no light below the skin, eyeballs that are plain balls
    cornea   the front of the eye is curved as a real one: 7.8 mm instead of some 17
    lobes    skin mirrors 2.8 % instead of 4, by a narrow and a wide lobe
    walk     light walks about below the skin: 1.8 mm for red, 1.0 green, 0.65 blue
    all      the three together
The camera is that of our films (60 degrees, 1920x1080), and all pictures get the curve of our tone mapper with the same exposure. So a
face is as many pixels wide as in a film. Look at them at that size. film=120: so many pictures, 60 a second, <what>_0000.png and so on, of the
head alone while it moves. Colours of Cycles and of our renderer cannot be compared:
glass, for one thing, is made simpler here.

Needs assets/downloaded/people (scripts/fetch-people.cmake). Blender runs without a window.
"""
import json
import math
import os
import sys
import tempfile
from pathlib import Path

import bpy
import numpy as np
from mathutils import Matrix, Vector
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
CAST = ROOT / "assets/downloaded/people"
TOWN = ROOT / "assets/models/town"
SIZE, SAMPLES = (1920, 1080), 1024
CROP = (480, 400)                       # pixels around the face
VARIANTS = ("today", "cornea", "lobes", "walk", "all")

# Who stands where: body, movement and its second, place and yaw of the feet; camera (as our --camera); exposure in stops; the sun, its height and
# where it stands (degrees, clockwise from our -z), or None for our night. The coordinates are ours: y up. B and C are places of tools/films/faces.py; S is a stall
# on the square, with many small lamps.
CLIPS = {
    "B": ("woman_boots", "idle_look_around_01", 0.4, (14.15, 0.112, -21.14), 45, (13.05, 1.72, -22.05, -130, -1), 1.5, None),
    "S": ("woman_leather", "idle_neutral_02", 1.0, (40.60, 0, -28.20), -52, (42.05, 1.60, -28.60, 103, 0), 1.5, None),
    "C": ("woman_boots", "idle_look_around_01", 0.4, (39.3, 0, -82.0), 0, (38.35, 1.66, -83.15, -140, -1), -0.8, (9.5, 182)),
}


def ours(x, y, z):
    """Our coordinates in Blender's, where z is up."""
    return Vector((x, -z, y))


# ---- The scene -----------------------------------------------------------------------

def load(file):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=str(file))
    return [o for o in bpy.data.objects if o not in before]


def one_person(body, movement):
    """The mesh of this body and its joints, in this movement. Without the 97 other movements the file is read much faster."""
    cast = json.loads((CAST / "people.gltf").read_text())
    joints = cast["skins"][next(n for n in cast["nodes"] if n.get("name") == body)["skin"]]["joints"]
    cast["animations"] = [a for a in cast["animations"] if a["name"] == movement and a["channels"][0]["target"]["node"] in joints]
    with tempfile.TemporaryDirectory() as folder:
        Path(folder, "one.gltf").write_text(json.dumps(cast))
        for name in ("people.bin", "textures"):
            os.symlink(CAST / name, Path(folder, name))
        everybody = load(Path(folder, "one.gltf"))
        for image in bpy.data.images:
            if folder in bpy.path.abspath(image.filepath):
                image.pack()
    mesh = next(o for o in everybody if o.name == body)
    rig = mesh.parent
    for o in everybody:
        if o not in (mesh, rig):
            bpy.data.objects.remove(o)
    return mesh, rig


def decode_colors():
    """Blender 5.2 of Fedora finds no colour management that it can read, and takes the numbers of our pictures for light."""
    for material in bpy.data.materials:
        tree = material.node_tree
        for wire in list(tree.links) if tree else []:
            if wire.from_node.type == "TEX_IMAGE" and wire.from_socket.name == "Color" and wire.from_node.image.colorspace_settings.name == "sRGB":
                gamma = tree.nodes.new("ShaderNodeGamma")
                gamma.inputs["Gamma"].default_value = 2.2
                tree.links.new(gamma.outputs[0], wire.to_socket)
                tree.links.new(wire.from_socket, gamma.inputs["Color"])


def principled(material):
    return next((n for n in material.node_tree.nodes if n.type == "BSDF_PRINCIPLED"), None) if material and material.node_tree else None


def simple_glass():
    """Light of the lamps behind a shop window must get out. Cycles would only find it by luck if the pane could bend it."""
    for material in bpy.data.materials:
        p = principled(material)
        if not p or p.inputs["Transmission Weight"].default_value == 0:
            continue
        tree = material.node_tree
        clear, mirror, share, mix = (tree.nodes.new(f"ShaderNode{n}") for n in ("BsdfTransparent", "BsdfAnisotropic", "Fresnel", "MixShader"))
        clear.inputs["Color"].default_value = p.inputs["Base Color"].default_value
        mirror.inputs["Roughness"].default_value = 0
        output = next(n for n in tree.nodes if n.type == "OUTPUT_MATERIAL")
        tree.links.new(share.outputs[0], mix.inputs[0])
        tree.links.new(clear.outputs[0], mix.inputs[1])
        tree.links.new(mirror.outputs[0], mix.inputs[2])
        tree.links.new(mix.outputs[0], output.inputs["Surface"])


def surroundings(sun):
    world = bpy.data.worlds.new("sky")
    bpy.context.scene.world = world
    world.use_nodes = True
    tree = world.node_tree
    back = next(n for n in tree.nodes if n.type == "BACKGROUND")
    if sun is None:
        picture = tree.nodes.new("ShaderNodeTexEnvironment")
        picture.image = bpy.data.images.load(str(TOWN / "town_sky.hdr"))
        where, turn = tree.nodes.new("ShaderNodeTexCoord"), tree.nodes.new("ShaderNodeMapping")
        turn.inputs["Rotation"].default_value[2] = math.radians(90)
        tree.links.new(where.outputs["Generated"], turn.inputs[0])
        tree.links.new(turn.outputs[0], picture.inputs[0])
        tree.links.new(picture.outputs[0], back.inputs[0])
        return
    sky = tree.nodes.new("ShaderNodeTexSky")
    sky.sky_type = "MULTIPLE_SCATTERING"
    sky.sun_elevation, sky.sun_rotation = (math.radians(v) for v in sun)
    tree.links.new(sky.outputs[0], back.inputs[0])


# ---- The face --------------------------------------------------------------------------

def eyeballs(mesh, rig):
    """Centre, radius and direction of each eye, in the world, as it is now; and marks the corners that belong to them."""
    groups = {g.index: g.name.split(".")[0] for g in mesh.vertex_groups}      # men and women have joints of the same names: "LEye.001"
    holds = [max(v.groups, key=lambda g: g.weight) for v in mesh.data.vertices]
    mark = mesh.data.attributes.get("eye") or mesh.data.attributes.new("eye", "FLOAT", "POINT")
    out = []
    for name in ("LEye", "REye"):
        corners = [v.index for v, h in zip(mesh.data.vertices, holds) if groups[h.group] == name and h.weight > 0.9]
        for i in corners:
            mark.data[i].value = 1
        at = np.array([mesh.data.vertices[i].co for i in corners])
        # The ball that fits best: |p|^2 = 2 p.c + (r^2 - |c|^2).
        x = np.linalg.lstsq(np.c_[2 * at, np.ones(len(at))], (at ** 2).sum(1), rcond=None)[0]
        centre, radius = x[:3], math.sqrt(x[3] + x[:3] @ x[:3])
        ahead = Vector((0, 1, 0))                                      # as it was made, everybody looks along -z, which is y here
        bone = next(b for b in rig.pose.bones if b.name in mesh.vertex_groups and b.name.split(".")[0] == name)
        now = rig.matrix_world @ bone.matrix @ bone.bone.matrix_local.inverted() @ rig.matrix_world.inverted() @ mesh.matrix_world
        out.append((now @ Vector(centre), radius, (now.to_3x3() @ ahead).normalized()))
    return out


def cornea(tree, eyes):
    """The normal of a real eye, on a ball that is too large and has no cornea."""
    def vector(what, *values):
        node = tree.nodes.new("ShaderNodeVectorMath")
        node.operation = what
        for socket, value in zip(node.inputs if what != "SCALE" else (node.inputs[0], node.inputs["Scale"]), values):
            if isinstance(value, bpy.types.NodeSocket):
                tree.links.new(value, socket)
            else:
                socket.default_value = value
        return node.outputs["Value" if what in ("LENGTH", "DOT_PRODUCT", "DISTANCE") else "Vector"]

    def number(what, *values):
        node = tree.nodes.new("ShaderNodeMath" if what != "MAP" else "ShaderNodeMapRange")
        if what == "MAP":
            node.interpolation_type = "SMOOTHSTEP"
        else:
            node.operation = what
        for socket, value in zip(node.inputs, values):
            if isinstance(value, bpy.types.NodeSocket):
                tree.links.new(value, socket)
            else:
                socket.default_value = value
        return node.outputs[0]

    place = tree.nodes.new("ShaderNodeNewGeometry").outputs["Position"]
    out = []
    for centre, _, ahead in eyes:
        way = vector("SUBTRACT", place, centre)
        front = vector("SCALE", tuple(ahead), vector("DOT_PRODUCT", way, tuple(ahead)))
        side = vector("SUBTRACT", way, front)
        beside = vector("LENGTH", side)                                # metres from the middle of the pupil
        sine = number("MINIMUM", number("DIVIDE", beside, 0.0078), 0.85)
        cosine = number("SQRT", number("SUBTRACT", 1, number("MULTIPLY", sine, sine)))
        curved = vector("ADD", vector("SCALE", tuple(ahead), cosine), vector("SCALE", vector("NORMALIZE", side), sine))
        white = number("MAP", beside, 0.0055, 0.0066, 0, 1)            # the cornea ends here
        out.append((vector("DISTANCE", place, centre), vector("ADD", vector("SCALE", curved, number("SUBTRACT", 1, white)), vector("SCALE", vector("NORMALIZE", way), white))))
    first = number("LESS_THAN", out[0][0], out[1][0])
    return vector("NORMALIZE", vector("ADD", vector("SCALE", out[0][1], first), vector("SCALE", out[1][1], number("SUBTRACT", 1, first))))


def change_face(what, materials, eyes):
    """Rewires a fresh copy of the head's and the hands' materials."""
    for material in materials:
        tree, p = material.node_tree, principled(material)
        new = lambda kind: tree.nodes.new(f"ShaderNode{kind}")
        output = next(n for n in tree.nodes if n.type == "OUTPUT_MATERIAL")
        is_eye = new("Attribute")
        is_eye.attribute_name = "eye"
        eye = tree.nodes.new("ShaderNodeBsdfPrincipled")               # eyes stay as they are, whatever the skin becomes
        for wire in list(tree.links):
            if wire.to_node == p and wire.to_socket.name in ("Base Color", "Roughness", "Normal"):
                tree.links.new(wire.from_socket, eye.inputs[wire.to_socket.name])
        skin = p.outputs[0]
        if what in ("cornea", "all"):
            tree.links.new(cornea(tree, eyes), eye.inputs["Normal"])
        if what in ("walk", "all"):
            p.subsurface_method = "RANDOM_WALK"
            p.inputs["Subsurface Weight"].default_value = 1
            p.inputs["Subsurface Radius"].default_value = (1.8, 1.0, 0.65)
            p.inputs["Subsurface Scale"].default_value = 0.001
        if what in ("lobes", "all"):
            wide = tree.nodes.new("ShaderNodeBsdfPrincipled")
            for wire in list(tree.links):
                if wire.to_node == p and wire.to_socket.name != "Roughness":
                    tree.links.new(wire.from_socket, wide.inputs[wire.to_socket.name])
            wide.subsurface_method = p.subsurface_method
            for name in ("Weight", "Radius", "Scale"):
                wide.inputs[f"Subsurface {name}"].default_value = p.inputs[f"Subsurface {name}"].default_value
            rough = next(w.from_socket for w in tree.links if w.to_node == p and w.to_socket.name == "Roughness")
            for lobe, times in ((p, 0.75), (wide, 1.3)):               # Epic's numbers for skin: 85 % of the wide one
                scaled = new("Math")
                scaled.operation, scaled.inputs[1].default_value = "MULTIPLY", times
                tree.links.new(rough, scaled.inputs[0])
                tree.links.new(scaled.outputs[0], lobe.inputs["Roughness"])
                lobe.inputs["Specular IOR Level"].default_value = 0.5 * 2.8 / 4
            both = new("MixShader")
            both.inputs[0].default_value = 0.85
            tree.links.new(p.outputs[0], both.inputs[1])
            tree.links.new(wide.outputs[0], both.inputs[2])
            skin = both.outputs[0]
        choose = new("MixShader")
        tree.links.new(is_eye.outputs["Fac"], choose.inputs[0])
        tree.links.new(skin, choose.inputs[1])
        tree.links.new(eye.outputs[0], choose.inputs[2])
        tree.links.new(choose.outputs[0], output.inputs["Surface"])


# ---- The picture -------------------------------------------------------------------------

def tonemapped(light, stops):
    """The neutral curve of src/base/shaders/tonemap.slang."""
    c = np.maximum(light, 0) * 2.0 ** stops
    low = c.min(-1, keepdims=True)
    c = c - np.where(low < 0.08, low - 6.25 * low * low, 0.04)
    peak, start = np.maximum(c.max(-1, keepdims=True), 1e-9), 0.76
    d = 1 - start
    new = 1 - d * d / (peak + d - start)
    bent = c * new / peak
    bent = bent + (new - bent) * (1 - 1 / (0.15 * (peak - new) + 1))
    c = np.clip(np.where(peak < start, c, bent), 0, 1)
    return (np.where(c <= 0.0031308, 12.92 * c, 1.055 * c ** (1 / 2.4) - 0.055) * 255 + 0.5).astype(np.uint8)


def beside(out):
    """All pictures there are, one next to the other, as beside.png: the head alone, pixel for pixel."""
    there = [Image.open(out / f"{what}.png") for what in VARIANTS if (out / f"{what}.png").exists()]
    wide, high = 224, 280
    left, top = (CROP[0] - wide) // 2, int(CROP[1] * 0.42 - high * 0.45)
    row = Image.new("RGB", (wide * len(there), high))
    for i, picture in enumerate(there):
        row.paste(picture.crop((left, top, left + wide, top + high)), (i * wide, 0))
    row.save(out / "beside.png")


def draw(file):
    scene = bpy.context.scene
    scene.render.filepath = str(file)
    bpy.ops.render.render(write_still=True)
    picture = bpy.data.images.load(str(file))
    picture.colorspace_settings.is_data = True
    light = np.empty(len(picture.pixels), np.float32)
    picture.pixels.foreach_get(light)
    return light.reshape(picture.size[1], picture.size[0], 4)[::-1, :, :3]


def main():
    words = sys.argv[sys.argv.index("--") + 1:]
    asked = dict(w.split("=", 1) for w in words[1:])
    out = Path(words[0]).resolve()
    out.mkdir(parents=True, exist_ok=True)
    body, movement, second, place, yaw, camera, stops, sun = CLIPS[asked.get("clip", "B")]

    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    load(TOWN / "town.gltf")
    for material in bpy.data.materials:                              # as in our lamps, only the front of a surface glows; a sampled back would only add noise
        if (p := principled(material)) and p.inputs["Emission Strength"].default_value > 0:
            material.cycles.emission_sampling = "FRONT"
    simple_glass()
    surroundings(sun)
    mesh, rig = one_person(body, movement)
    decode_colors()
    stand = bpy.data.objects.new("stand", None)
    scene.collection.objects.link(stand)
    rig.parent = stand
    stand.location, stand.rotation_euler = ours(*place), (0, 0, math.radians(yaw))
    scene.render.fps = 30
    scene.frame_set(int(second * 30), subframe=second * 30 % 1)
    bpy.context.view_layer.update()

    x, y, z, turn, tilt = (float(v) for v in asked["camera"].split(",")) if "camera" in asked else camera
    eye = bpy.data.objects.new("camera", bpy.data.cameras.new("camera"))
    scene.collection.objects.link(eye)
    scene.camera = eye
    eye.data.sensor_fit, eye.data.angle, eye.data.clip_start = "VERTICAL", math.radians(60), 0.05
    eye.matrix_world = Matrix.Translation(ours(x, y, z)) @ Matrix.Rotation(math.radians(turn), 4, "Z") @ Matrix.Rotation(math.radians(90 + tilt), 4, "X")
    bpy.context.view_layer.update()

    scene.render.engine = "CYCLES"
    scene.cycles.samples, scene.cycles.use_adaptive_sampling = int(asked.get("samples", SAMPLES)), False
    scene.cycles.use_denoising, scene.cycles.denoiser = True, "OPENIMAGEDENOISE"
    scene.cycles.max_bounces, scene.cycles.transparent_max_bounces = 6, 32
    scene.cycles.use_light_tree, scene.cycles.sample_clamp_indirect = True, 0
    scene.render.resolution_x, scene.render.resolution_y = SIZE
    scene.render.image_settings.file_format, scene.render.image_settings.color_depth = "OPEN_EXR", "32"
    scene.view_settings.view_transform = "Standard"

    eyes = eyeballs(mesh, rig)
    middle = sum((e[0] for e in eyes), Vector()) / 2
    seen = eye.matrix_world.inverted() @ middle
    pixels = SIZE[1] / 2 / math.tan(math.radians(30)) / -seen.z      # per metre there
    px, py = SIZE[0] / 2 + seen.x * pixels, SIZE[1] / 2 - seen.y * pixels
    print(f"the eyes are {(eye.location - middle).length:.2f} m away, at {px:.0f} {py:.0f}; {pixels / 1000:.2f} pixels per mm")
    frames, crop = int(asked.get("film", 0)), (260, 240) if "film" in asked else CROP
    left, top = np.clip(px - crop[0] / 2, 0, SIZE[0] - crop[0]), np.clip(py - crop[1] * 0.42, 0, SIZE[1] - crop[1])
    scene.render.use_border = scene.render.use_crop_to_border = True
    scene.render.border_min_x, scene.render.border_max_x = left / SIZE[0], (left + crop[0]) / SIZE[0]
    scene.render.border_min_y, scene.render.border_max_y = 1 - (top + crop[1]) / SIZE[1], 1 - top / SIZE[1]

    skin = [i for i, m in enumerate(mesh.data.materials) if m and m.name.split(".")[0].endswith((" head", " hands"))]
    given = {i: mesh.data.materials[i] for i in skin}
    stops += float(asked.get("stops", 0))
    scene.render.use_persistent_data = frames > 0
    for frame in range(frames):
        moment = (second + frame / 60) * 30
        scene.frame_set(int(moment), subframe=moment % 1)
        bpy.context.view_layer.update()
        eyes = eyeballs(mesh, rig)
        for what in asked["only"].split(","):
            if (target := out / f"{what}_{frame:04d}.png").exists():
                continue
            for i in skin:
                mesh.data.materials[i] = given[i].copy()
            change_face(what, [mesh.data.materials[i] for i in skin], eyes)
            scene.cycles.seed = frame
            Image.fromarray(tonemapped(draw(out / "now.exr"), stops)).save(target)
            for left_over in [m for m in bpy.data.materials if m.users == 0 and m not in given.values()]:
                bpy.data.materials.remove(left_over)
            for left_over in [i for i in bpy.data.images if i.name.startswith("now.exr")]:
                bpy.data.images.remove(left_over)
    for what in asked.get("only", ",".join(VARIANTS)).split(",") if not frames else ():
        for i in skin:
            mesh.data.materials[i] = given[i].copy()
        change_face(what, [mesh.data.materials[i] for i in skin], eyes)
        light = draw(out / f"{what}.exr")
        np.save(out / f"{what}.npy", light)
        Image.fromarray(tonemapped(light, stops)).save(out / f"{what}.png")
        print(f"{what}: {out / what}.png", flush=True)
    if not frames:
        beside(out)


if __name__ == "__main__":
    main()
