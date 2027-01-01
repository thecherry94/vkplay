"""holo.py -- <file.gltf> <mesh[,mesh]> <out.png> <around> <up> [size]: a ship or a part as lines of light on nothing (white, with how much of it in alpha), for mockups"""
import math, os, sys
import bpy, numpy as np
from mathutils import Matrix, Vector
src, names, out, around, up = sys.argv[sys.argv.index("--") + 1:][:5]
size = int(sys.argv[-1]) if sys.argv[-1].isdigit() and len(sys.argv[sys.argv.index("--") + 1:]) > 5 else 1200
for o in list(bpy.data.objects): bpy.data.objects.remove(o)
bpy.ops.import_scene.gltf(filepath=src)
names = names.split(",")
keep = [o for o in bpy.data.objects if o.type == "MESH" and any(o.name.split(".")[0] == n or o.data.name.split(".")[0] == n for n in names)]
print("MESHES", sorted({o.data.name for o in bpy.data.objects if o.type == "MESH"})[:60])
for o in bpy.data.objects:
    if o not in keep: o.hide_render = True
seen = set()
for o in keep:
    if o.data.name in seen: o.hide_render = True
    seen.add(o.data.name); w = o.matrix_world.copy(); o.parent = None; o.matrix_world = w
v = np.concatenate([np.array([(o.matrix_world @ q.co)[:] for q in o.data.vertices]) for o in keep])
mid, reach = Vector((v.min(0) + v.max(0)) / 2), float(np.linalg.norm(v.max(0) - v.min(0))) / 2
s = bpy.context.scene
cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); s.collection.objects.link(cam); s.camera = cam
a, e = math.radians(float(around)), math.radians(float(up))
to = Vector((math.sin(a) * math.cos(e), math.cos(a) * math.cos(e), math.sin(e)))
cam.location = mid + 5 * reach * to; cam.rotation_euler = to.to_track_quat("Z", "Y").to_euler()
cam.data.type, cam.data.ortho_scale, cam.data.clip_end = "ORTHO", 2.02 * reach, 20 * reach
r = s.render; r.engine, r.threads_mode, r.threads = "CYCLES", "FIXED", 3
s.cycles.device, s.cycles.samples, s.cycles.use_denoising = "CPU", 1, False
r.film_transparent, r.filter_size = True, 0.01
r.resolution_x = r.resolution_y = size * 2; r.resolution_percentage = 100
r.image_settings.file_format, r.image_settings.color_mode = "OPEN_EXR", "RGBA"
def pas(kind):
    m = bpy.data.materials.new(kind); m.use_nodes = True; n, l = m.node_tree.nodes, m.node_tree.links; n.clear()
    o_, em = n.new("ShaderNodeOutputMaterial"), n.new("ShaderNodeEmission")
    if kind == "n":
        g, q = n.new("ShaderNodeNewGeometry"), n.new("ShaderNodeVectorMath"); q.operation = "MULTIPLY_ADD"; q.inputs[1].default_value = q.inputs[2].default_value = (0.5,) * 3
        l.new(g.outputs["True Normal"], q.inputs[0]); l.new(q.outputs[0], em.inputs[0])
    else:
        c, q = n.new("ShaderNodeCameraData"), n.new("ShaderNodeMath"); q.operation = "DIVIDE"; q.inputs[1].default_value = 2 * reach
        l.new(c.outputs["View Distance"], q.inputs[0]); l.new(q.outputs[0], em.inputs[0])
    l.new(em.outputs[0], o_.inputs[0]); bpy.context.view_layer.material_override = m
    p = os.path.abspath(out) + "." + kind + ".exr"; r.filepath = p; bpy.ops.render.render(write_still=True)
    im = bpy.data.images.load(p); b = np.empty(len(im.pixels), np.float32); im.pixels.foreach_get(b); os.remove(p)
    return b.reshape(size * 2, size * 2, 4)
N, D = pas("n"), pas("d")
n, d, cov = N[..., :3], D[..., 0], N[..., 3]
turn = np.zeros_like(d); step = np.zeros_like(d)
for k in (0, 1):
    for q in (1, -1):
        turn = np.maximum(turn, np.abs(np.roll(n, q, k) - n).sum(2)); step = np.maximum(step, np.abs(np.roll(d, q, k) - d))
edge = np.clip(1.5 * (turn - 0.10), 0, 1) * 0.75
edge = np.maximum(edge, np.clip(70 * (step - 0.004), 0, 1)) * (cov > 0.5)
rim = np.maximum.reduce([np.abs(np.roll(cov, q, k) - cov) for k in (0, 1) for q in (1, -1, 2, -2)])
lines = np.maximum(edge, np.clip(rim, 0, 1))
facing = np.clip(1 - np.abs((n * 2 - 1) @ np.array(to[:], np.float32)), 0, 1)
fill = cov * (0.10 + 0.22 * facing)
al = np.maximum(lines, fill).reshape(size, 2, size, 2).mean((1, 3))
img = bpy.data.images.new("o", size, size, alpha=True); px = np.ones((size, size, 4), np.float32); px[..., 3] = al
img.pixels.foreach_set(px.ravel()); img.filepath_raw = os.path.abspath(out); img.file_format = "PNG"; img.save()
