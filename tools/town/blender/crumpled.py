"""Things of the town that have to fall, sag or crumple, made by Blender's cloth and written as a plain list of triangles.

    blender --background --factory-startup --threads 2 --python tools/town/blender/crumpled.py -- assets/models/town/crumpled.txt

Our own mesh code (tools/mesh_builder.h) is right for whatever has a formula. A tarpaulin over crates has none: it is where it
is because it fell there. So each thing here is a sheet with something under it, some seconds of gravity, and then as few
triangles as keep its folds. No picture is rendered, and nothing is random but what has a seed.

The file: for each thing a line `thing <name> <vertices> <triangles>`, then `x y z u v` in metres for every vertex, y up, and
three numbers for every triangle. make_town reads it, computes the normals and gives it a material. Made with Blender 5.2.2.
"""
import math
import random
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector


def empty_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.gravity = (0, 0, -9.81)


def add(name, mesh):
    thing = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(thing)
    return thing


def box(size, place, turned=0.0):
    """A box to fall on, with round edges so that cloth does not catch."""
    mesh = bpy.data.meshes.new("box")
    b = bmesh.new()
    bmesh.ops.create_cube(b, size=1)
    bmesh.ops.scale(b, verts=b.verts, vec=size)
    bmesh.ops.bevel(b, geom=b.edges[:], offset=0.02, segments=2, affect="EDGES")
    b.to_mesh(mesh)
    b.free()
    thing = add("box", mesh)
    thing.matrix_world = Matrix.Translation(place) @ Matrix.Rotation(math.radians(turned), 4, "Z")
    collide(thing)
    return thing


def floor():
    mesh = bpy.data.meshes.new("floor")
    mesh.from_pydata([(-6, -6, 0), (6, -6, 0), (6, 6, 0), (-6, 6, 0)], [], [(0, 1, 2, 3)])
    thing = add("floor", mesh)
    collide(thing)
    return thing


def collide(thing):
    thing.modifiers.new("Collision", "COLLISION")
    thing.collision.thickness_outer = 0.008
    thing.collision.cloth_friction = 12


def sheet(name, wide, long, cells, height, seed=1):
    """A sheet lying in the air, its pattern in metres; a little uneven, so that it does not fall like a board."""
    nx, ny = cells, max(int(cells * long / wide), 2)
    chance = random.Random(seed)
    mesh = bpy.data.meshes.new(name)
    points = [((i / nx - 0.5) * wide, (j / ny - 0.5) * long, height + chance.uniform(-0.004, 0.004)) for j in range(ny + 1) for i in range(nx + 1)]
    faces = [(j * (nx + 1) + i, j * (nx + 1) + i + 1, (j + 1) * (nx + 1) + i + 1, (j + 1) * (nx + 1) + i) for j in range(ny) for i in range(nx)]
    mesh.from_pydata(points, [], faces)
    layer = mesh.uv_layers.new(name="UV")
    for loop in mesh.loops:
        x, y, _ = points[loop.vertex_index]
        layer.data[loop.index].uv = (x + wide / 2, y + long / 2)
    return add(name, mesh)


def falls(thing, frames, stiff=8.0, heavy=0.35, pinned=None, pressure=None, shrink=0.0):
    """Lets it fall for so many frames and keeps the shape it then has."""
    cloth = thing.modifiers.new("Cloth", "CLOTH")
    s = cloth.settings
    s.quality, s.mass, s.air_damping = 8, heavy, 1.5
    s.tension_stiffness = s.compression_stiffness = 25
    s.shear_stiffness, s.bending_stiffness = 12, stiff
    s.tension_damping = s.compression_damping = 10
    s.bending_damping = 1
    if pinned:
        group = thing.vertex_groups.new(name="held")
        group.add(pinned, 1.0, "REPLACE")
        s.vertex_group_mass = "held"
    if pressure is not None:
        s.use_pressure, s.uniform_pressure_force = True, pressure
    s.shrink_min = shrink
    c = cloth.collision_settings
    c.collision_quality, c.distance_min, c.use_self_collision, c.self_distance_min = 4, 0.006, True, 0.004
    scene = bpy.context.scene
    scene.frame_start, scene.frame_end = 1, frames
    cloth.point_cache.frame_start, cloth.point_cache.frame_end = 1, frames
    for frame in range(1, frames + 1):
        scene.frame_set(frame)
    settled = bpy.data.meshes.new_from_object(thing.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    settled.transform(thing.matrix_world)
    return settled


def fewer(mesh, triangles):
    """As few triangles as asked for; those in the folds go last."""
    thing = add("fewer", mesh)
    modifier = thing.modifiers.new("Triangulate", "TRIANGULATE")
    modifier = thing.modifiers.new("Decimate", "DECIMATE")
    count = sum(len(p.vertices) - 2 for p in mesh.polygons)
    modifier.ratio = min(triangles / count, 1)
    done = bpy.data.meshes.new_from_object(thing.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    return done


def written(name, mesh, out):
    """Blender's z is up; ours is y, and its -y is our z."""
    layer = mesh.uv_layers.active
    numbers, vertices, triangles = {}, [], []
    mesh.calc_loop_triangles()
    for t in mesh.loop_triangles:
        corner = []
        for vertex, loop in zip(t.vertices, t.loops):
            u, v = layer.data[loop].uv if layer else (0, 0)
            key = (vertex, round(u, 4), round(v, 4))
            if key not in numbers:
                numbers[key] = len(vertices)
                p = mesh.vertices[vertex].co
                vertices.append((p.x, p.z, -p.y, u, v))
            corner.append(numbers[key])
        triangles.append(corner)
    out.append(f"thing {name} {len(vertices)} {len(triangles)}")
    out.extend(" ".join(f"{x:.4f}".rstrip("0").rstrip(".") for x in v) for v in vertices)
    out.extend(" ".join(map(str, t)) for t in triangles)
    size = [max(v[k] for v in vertices) - min(v[k] for v in vertices) for k in range(3)]
    print(f"{name}: {len(vertices)} vertices, {len(triangles)} triangles, {size[0]:.2f} x {size[1]:.2f} x {size[2]:.2f} m, lowest {min(v[1] for v in vertices):.3f}")


# ---- The things ----------------------------------------------------------------------------

def tarpaulin(name, boxes, wide, long, seed, out, triangles=1500):
    """Over crates that wait for the morning; it lies on the ground around them."""
    empty_scene()
    floor()
    for size, place, turned in boxes:
        box(size, place, turned)
    top = max(place[2] + size[2] / 2 for size, place, _ in boxes)
    cloth = sheet(name, wide, long, 64, top + 0.06, seed)
    written(name, fewer(falls(cloth, 75, stiff=6, heavy=0.45), triangles), out)


def sagging_roof(name, wide, long, held, drop, seed, out, triangles=700):
    """A sheet tied at some points: a roof over a stall, with a belly where water has stood."""
    empty_scene()
    cloth = sheet(name, wide, long, 48, 0, seed)
    n = 48 + 1
    rows = len(cloth.data.vertices) // n
    pinned = []
    for k, vertex in enumerate(cloth.data.vertices):
        i, j = k % n, k // n
        x, y = i / (n - 1), j / (rows - 1)
        if any(abs(x - hx) < 0.012 and abs(y - hy) < 0.02 for hx, hy, _ in held):
            pinned.append(k)
        lift = sum(h * max(1 - math.hypot(x - hx, y - hy) * 1.4, 0) for hx, hy, h in held)
        vertex.co.z += lift - drop * math.sin(math.pi * x) * math.sin(math.pi * y)
    written(name, fewer(falls(cloth, 60, stiff=3, heavy=0.3, pinned=pinned, shrink=-0.03), triangles), out)


def sack(name, radius, high, seed, out, triangles=900):
    """A sack of thin plastic, full of soft things: a ball that is blown up, too large for itself, tied at its neck."""
    empty_scene()
    floor()
    chance = random.Random(seed)
    filling = bpy.data.meshes.new("filling")
    b = bmesh.new()
    bmesh.ops.create_icosphere(b, subdivisions=3, radius=1)
    for v in b.verts:
        bump = 1 + 0.10 * math.sin(v.co.x * 5 + seed) + 0.09 * math.sin(v.co.y * 6 + seed * 2) + 0.05 * chance.uniform(-1, 1)
        v.co = Vector((v.co.x * radius * bump, v.co.y * radius * bump, (v.co.z * 0.5 + 0.5) * high * 0.80 + 0.012))
    b.to_mesh(filling)
    b.free()
    collide(add("filling", filling))
    # The skin: a wide tube closed below, whose upper end is drawn together.
    around, up = 56, 34
    points, faces = [], []
    for j in range(up + 1):
        t = j / up
        z = -0.0 + t * (high + 0.16)
        narrow = 1.0 if t < 0.62 else 1 - 0.93 * min((t - 0.62) / 0.22, 1) if t < 0.86 else 0.10 + 0.9 * (t - 0.86)
        for i in range(around):
            a = i / around * 2 * math.pi
            r = radius * 1.17 * narrow * (1 + 0.05 * math.sin(9 * a + seed) * t + 0.02 * chance.uniform(-1, 1))
            points.append((r * math.cos(a), r * math.sin(a), max(z, 0.012) + (0.03 if j == 0 else 0)))
    for j in range(up):
        for i in range(around):
            faces.append((j * around + i, j * around + (i + 1) % around, (j + 1) * around + (i + 1) % around, (j + 1) * around + i))
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(points, [], faces)
    layer = mesh.uv_layers.new(name="UV")
    for face in mesh.polygons:
        for loop in face.loop_indices:
            k = mesh.loops[loop].vertex_index
            layer.data[loop].uv = ((k % around) / around * 1.6 if not (k % around == 0 and any(mesh.loops[l].vertex_index % around == around - 1 for l in face.loop_indices)) else 1.6, k // around / up)
    skin = add(name, mesh)
    neck = [k for k in range(len(points)) if 0.80 < (k // around) / up < 0.88]
    written(name, fewer(falls(skin, 70, stiff=0.6, heavy=0.12, pinned=neck, shrink=-0.05), triangles), out)


def main():
    out = []
    tarpaulin("tarpaulin low", [((0.62, 0.44, 0.34), (-0.25, 0.05, 0.17), 6), ((0.55, 0.42, 0.34), (0.36, -0.02, 0.17), -9), ((0.50, 0.40, 0.30), (0.02, 0.02, 0.49), 14)], 1.9, 1.5, 3, out)
    tarpaulin("tarpaulin high", [((0.60, 0.50, 1.10), (-0.02, 0.0, 0.55), 4), ((0.50, 0.46, 0.55), (0.52, 0.06, 0.275), -12)], 2.1, 1.9, 5, out)
    sagging_roof("awning tied", 2.7, 2.1, [(0, 0, 0.0), (1, 0, 0.0), (0, 1, 0.32), (1, 1, 0.32), (0.5, 1, 0.34), (0.5, 0, -0.02)], 0.16, 7, out)
    sagging_roof("awning torn", 2.7, 2.1, [(0, 0, 0.05), (1, 0, -0.10), (0, 1, 0.30), (0.66, 1, 0.36), (1, 1, 0.28), (0.40, 0.45, 0.42)], 0.05, 9, out)
    for seed, (radius, high) in enumerate([(0.27, 0.46), (0.24, 0.38), (0.30, 0.52)]):
        sack(f"sack {seed}", radius, high, seed + 1, out)
    with open(sys.argv[sys.argv.index("--") + 1], "w", encoding="ascii") as file:
        file.write("\n".join(out) + "\n")


main()
