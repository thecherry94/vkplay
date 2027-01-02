"""Pictures of halls that do not exist yet, seen from inside: what ship_drawing.py is for ships in space. Its paints, its plates and its way to develop light; new here are a camera at a place, parts that are bent onto the wall of a drum and
repeated hundreds of times with their lamps, and haze. The haze is not traced: after the picture is drawn, the light of all lamps is summed up in a grid before the camera, as the game does it, which costs seconds and has no noise.

  VKPLAY_SHOT=pad VKPLAY_DRAFT=1 VKPLAY_BARE=1 blender --background --factory-startup --python <variant.py>
VKPLAY_DRAFT: small and quick; VKPLAY_BARE: everything in one plain grey, for judging the large order; VKPLAY_SHOT: which of the variant's pictures.

Axes: the drum lies along z, its mouth at +z. Parts are made in metres in a flat room: x along the round, y up, z along the axis; `Part(bent=r)` rolls it up afterwards onto a floor r metres from the axis, and `frame(degrees, z, r)` says where it goes."""
import contextlib
import json
import math
import os
import random
import resource
import subprocess
import sys
import time

import bpy
import numpy as np
from mathutils import Matrix, Vector

sys.path[:0] = [os.path.dirname(os.path.abspath(__file__)), os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "space")]
import ship_drawing as kit
from ship_drawing import box_mean, shown, wait_for_a_place

DRAFT, BARE, SHOT = (os.environ.get(k) for k in ("VKPLAY_DRAFT", "VKPLAY_BARE", "VKPLAY_SHOT"))
W, H = 1920, 1080
os.sched_setaffinity(0, set(os.sched_getaffinity(0)) - {0, 10, 11} or {0})                          # those are the desktop's
PLACE = None if DRAFT or os.environ.get("VKPLAY_HELD") else wait_for_a_place()                      # before anything is built, so that nobody waits with a full memory; VKPLAY_HELD: whoever called us has the place

# ---------------------------------------------------------------- what things are made of
# Painted plates as on our ships (ship_drawing.material), by name: colour, metal, roughness, how large the plates are (1: those of a fighter, 1 to 3 m).
PLATED = {"wall": ((0.27, 0.262, 0.245), 0.1, 0.50, 3.2), "wall dark": ((0.085, 0.088, 0.095), 0.2, 0.48, 3.6), "blue": ((0.030, 0.062, 0.135), 0.1, 0.42, 3.2), "deck": ((0.088, 0.088, 0.090), 0.25, 0.46, 3.0), "pad": ((0.115, 0.113, 0.110), 0.3, 0.36, 4.2),
          "street": ((0.105, 0.100, 0.094), 0.0, 0.62, 1.5), "rib": ((0.125, 0.125, 0.128), 0.3, 0.42, 2.2),
          "house": ((0.36, 0.325, 0.275), 0.0, 0.70, 2.6), "house 2": ((0.23, 0.215, 0.195), 0.0, 0.70, 2.6), "house 3": ((0.42, 0.41, 0.39), 0.0, 0.66, 2.6), "amber paint": ((0.50, 0.215, 0.020), 0.05, 0.48, 1.6)}
# Without plates: colour, metal, roughness, shine by itself.
PLAIN = {"slab": ((0.19, 0.187, 0.18), 0, 0.7, 0), "steel": ((0.26, 0.26, 0.265), 0.85, 0.42, 0),
         "iron": ((0.055, 0.056, 0.058), 0.4, 0.5, 0), "black": ((0.012, 0.012, 0.013), 0, 0.6, 0), "timber": ((0.17, 0.088, 0.040), 0, 0.6, 0), "white paint": ((0.56, 0.55, 0.52), 0, 0.55, 0), "copper": ((0.42, 0.20, 0.10), 1.0, 0.42, 0),
         "soil": ((0.045, 0.030, 0.020), 0, 0.95, 0), "bark": ((0.060, 0.042, 0.030), 0, 0.9, 0), "water": ((0.010, 0.020, 0.024), 0, 0.04, 0), "glass": ((0.012, 0.016, 0.020), 0, 0.07, 0), "skin": ((0.42, 0.25, 0.17), 0, 0.6, 0),
         "crate grey": ((0.25, 0.25, 0.245), 0.1, 0.5, 0), "crate blue": ((0.030, 0.075, 0.175), 0.1, 0.5, 0), "crate ochre": ((0.36, 0.185, 0.035), 0.1, 0.5, 0), "crate white": ((0.50, 0.49, 0.46), 0.1, 0.5, 0), "crate rust": ((0.21, 0.050, 0.026), 0.1, 0.5, 0),
         "lamp": ((1.0, 0.80, 0.56), 0, 1, 16), "lamp white": ((0.90, 0.95, 1.0), 0, 1, 20), "lamp blue": ((0.20, 0.50, 1.0), 0, 1, 7), "lamp amber": ((1.0, 0.50, 0.13), 0, 1, 9), "lamp red": ((1.0, 0.05, 0.03), 0, 1, 9), "strip": ((1.0, 0.74, 0.46), 0, 1, 3.2), "strip white": ((0.86, 0.93, 1.0), 0, 1, 3.2),
         "digits": ((1.0, 0.60, 0.24), 0, 1, 1.5), "sign blue": ((0.25, 0.55, 1.0), 0, 1, 1.4), "sign amber": ((1.0, 0.50, 0.16), 0, 1, 1.4), "sign white": ((0.95, 0.96, 1.0), 0, 1, 1.5), "screen": ((0.30, 0.62, 1.0), 0, 1, 0.8)}
# Rows of rooms: how many of them are lit, how bright, how warm (0 cool, 1 warm). Each pane is one unit of u wide, each deck one unit of v high.
ROOMS = {"homes": (0.44, 0.72, 0.94), "few": (0.20, 0.60, 0.94), "offices": (0.50, 0.62, 0.35), "shops": (0.93, 1.5, 0.88), "works": (0.72, 0.9, 0.7)}
# Greens and things with a grain: two colours, size of the grain, roughness.
GRAINED = {"grass": ((0.022, 0.036, 0.012), (0.062, 0.072, 0.028), 0.16, 0.95), "leaf": ((0.030, 0.075, 0.016), (0.075, 0.13, 0.028), 1.5, 0.7), "leaf 2": ((0.060, 0.095, 0.018), (0.13, 0.15, 0.035), 1.5, 0.7), "leaf red": ((0.15, 0.040, 0.018), (0.24, 0.095, 0.025), 1.5, 0.7),
           "stain": ((0.030, 0.029, 0.028), (0.085, 0.083, 0.080), 0.25, 0.5), "gravel": ((0.16, 0.145, 0.12), (0.24, 0.22, 0.19), 3.0, 0.95)}


def nodes_of(name):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    n, l = m.node_tree.nodes, m.node_tree.links
    n.clear()
    p, out = n.new("ShaderNodeBsdfPrincipled"), n.new("ShaderNodeOutputMaterial")
    l.new(p.outputs[0], out.inputs[0])
    def num(how, *inputs, clamp=False):
        q = n.new("ShaderNodeMath")
        q.operation, q.use_clamp = how, clamp
        for i, x in enumerate(inputs):
            if isinstance(x, (int, float)):
                q.inputs[i].default_value = x
            else:
                l.new(x, q.inputs[i])
        return q.outputs[0]
    return m, n, l, p, num


def rooms(name, share, strong, warm):
    """Windows as rooms: lit or not by pairs of panes, brighter below the ceiling, dark bars between, something that stands in them."""
    m, n, l, p, num = nodes_of(name)
    at, who = n.new("ShaderNodeSeparateXYZ"), n.new("ShaderNodeObjectInfo")
    l.new(n.new("ShaderNodeUVMap").outputs[0], at.inputs[0])
    u, v = at.outputs[0], at.outputs[1]
    def dice(a, b, c):
        join, q = n.new("ShaderNodeCombineXYZ"), n.new("ShaderNodeTexWhiteNoise")
        q.noise_dimensions = "3D"
        for i, x in enumerate((a, b, c)):
            l.new(x, join.inputs[i]) if not isinstance(x, (int, float)) else setattr(join.inputs[i], "default_value", x)
        l.new(join.outputs[0], q.inputs["Vector"])
        return q.outputs[0]
    seed = num("FLOOR", num("MULTIPLY", who.outputs["Random"], 977.0))
    flat, deck, pane = num("FLOOR", num("DIVIDE", u, 3.0)), num("FLOOR", v), num("FLOOR", u)
    lit = num("LESS_THAN", dice(flat, deck, seed), share)
    bright = num("ADD", 0.30, num("MULTIPLY", 1.5, num("POWER", dice(flat, deck, num("ADD", seed, 31.0)), 2.0)))
    fu, fv = num("FRACT", u), num("FRACT", v)
    blind = num("MULTIPLY", dice(pane, deck, num("ADD", seed, 7.0)), 0.75)                         # a blind, pulled down as far as somebody wished
    ceiling = num("ADD", 0.28, num("MULTIPLY", 0.9, num("POWER", fv, 1.6)))
    open_ = num("ADD", 0.45, num("MULTIPLY", 0.55, num("GREATER_THAN", num("SUBTRACT", 1.0, fv), num("SUBTRACT", blind, 0.30))))
    things = num("SUBTRACT", 1.0, num("MULTIPLY", 0.65, num("MULTIPLY", num("LESS_THAN", fv, 0.42), num("GREATER_THAN", dice(num("FLOOR", num("MULTIPLY", u, 2.5)), deck, seed), 0.55))))
    bars = num("MULTIPLY", num("MULTIPLY", num("GREATER_THAN", fu, 0.055), num("LESS_THAN", fu, 0.945)), num("MULTIPLY", num("GREATER_THAN", fv, 0.03), num("LESS_THAN", fv, 0.97)))
    shine = num("MULTIPLY", num("MULTIPLY", num("MULTIPLY", lit, bright), num("MULTIPLY", ceiling, open_)), num("MULTIPLY", things, bars))
    mix = n.new("ShaderNodeMix")
    mix.data_type = "RGBA"
    l.new(num("LESS_THAN", dice(flat, deck, num("ADD", seed, 53.0)), warm), mix.inputs[0])
    mix.inputs[6].default_value, mix.inputs[7].default_value = (0.62, 0.82, 1.0, 1), (1.0, 0.58, 0.25, 1)
    p.inputs["Base Color"].default_value, p.inputs["Roughness"].default_value = (0.012, 0.014, 0.018, 1), 0.12
    l.new(mix.outputs[2], p.inputs["Emission Color"]), l.new(num("MULTIPLY", shine, 2.6 * strong), p.inputs["Emission Strength"])
    m.cycles.emission_sampling = "NONE"
    return m


def grained(name, a, b, size, rough):
    m, n, l, p, num = nodes_of(name)
    at, grain, mix, who = n.new("ShaderNodeNewGeometry"), n.new("ShaderNodeTexNoise"), n.new("ShaderNodeMix"), n.new("ShaderNodeObjectInfo")
    grain.inputs["Scale"].default_value, grain.inputs["Detail"].default_value = size, 3
    l.new(at.outputs["Position"], grain.inputs["Vector"])
    mix.data_type = "RGBA"
    l.new(num("ADD", num("MULTIPLY", grain.outputs[0], 1.6), num("SUBTRACT", num("MULTIPLY", who.outputs["Random"], 0.5), 0.55), clamp=True), mix.inputs[0])
    mix.inputs[6].default_value, mix.inputs[7].default_value = (*a, 1), (*b, 1)
    l.new(mix.outputs[2], p.inputs["Base Color"])
    p.inputs["Roughness"].default_value = rough
    if name.startswith("leaf"):                                                                   # light comes through them
        p.inputs["Transmission Weight"].default_value = 0.0
        p.inputs["Subsurface Weight"].default_value = 0.0
    return m


def stuff(name):
    """The material of that name, made when somebody first asks for it."""
    m = bpy.data.materials.get(name)
    if m:
        return m
    if name in PLATED or name in PLAIN:
        colour, metal, rough, last = (PLATED if name in PLATED else PLAIN)[name]
        shines = last if name in PLAIN else 0
        if BARE and not shines:
            m, n, l, p, num = nodes_of(name)
            p.inputs["Base Color"].default_value, p.inputs["Roughness"].default_value = (0.22, 0.22, 0.22, 1), 0.6
            return m
        if name in PLATED:
            kit.plate_scale = last
            m = kit.material("paint", colour, metal, rough, 0)
            m.name = name
            n, l = m.node_tree.nodes, m.node_tree.links
            for q in [q for q in n if q.type == "BEVEL"]:                                          # far too dear in a hall, and nobody sees it from here
                n.remove(q)
            uv = n.new("ShaderNodeUVMap")                                                          # plates lie along the drum, not along the world
            for q in [q for q in n if q.type == "TEX_IMAGE"]:
                q.projection = "FLAT"
            for q in [q for q in n if q.type == "MAPPING" and q.outputs[0].links and q.outputs[0].links[0].to_node.type == "TEX_IMAGE"]:
                l.new(uv.outputs[0], q.inputs[0])
        else:
            m = kit.material(name, colour, metal, rough, shines)
            for q in [q for q in m.node_tree.nodes if q.type == "BEVEL"]:
                m.node_tree.nodes.remove(q)
        m.cycles.emission_sampling = "NONE"                                                        # whatever shall light something has a lamp of its own
        return m
    if name in ROOMS:
        return rooms(name, *ROOMS[name])
    if BARE:
        return stuff("wall")
    return grained(name, *GRAINED[name])


# ---------------------------------------------------------------- parts
FACES = np.array([[(-1, -1, 1), (1, -1, 1), (1, 1, 1), (-1, 1, 1)], [(1, -1, -1), (-1, -1, -1), (-1, 1, -1), (1, 1, -1)], [(1, -1, 1), (1, -1, -1), (1, 1, -1), (1, 1, 1)], [(-1, -1, -1), (-1, -1, 1), (-1, 1, 1), (-1, 1, -1)],
                  [(-1, 1, 1), (1, 1, 1), (1, 1, -1), (-1, 1, -1)], [(-1, -1, -1), (1, -1, -1), (1, -1, 1), (-1, -1, 1)]], float)


def turned(x=0, y=0, z=0, turn=0, tip=0, roll=0):
    return np.array(Matrix.Translation((x, y, z)) @ Matrix.Rotation(math.radians(turn), 4, "Y") @ Matrix.Rotation(math.radians(tip), 4, "X") @ Matrix.Rotation(math.radians(roll), 4, "Z"))


class Part:
    """Something that is built once and put in many places: faces, lamps, and other parts that stand on it."""

    def __init__(s, bent=None):
        s.bent, s.polys, s.lamps, s.kids, s.m, s.mesh = bent, [], [], [], np.eye(4), None

    @contextlib.contextmanager
    def at(s, x=0, y=0, z=0, turn=0, tip=0, roll=0):
        before = s.m
        s.m = before @ turned(x, y, z, turn, tip, roll)
        yield s
        s.m = before

    def add(s, p, what, uv=None):
        """p: (many, corners, 3)"""
        p = np.asarray(p, float)
        if uv is None:                                                                             # metres, from the side it faces
            n = np.abs(np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0])).argmax(1)
            uv = np.where((n == 0)[:, None, None], p[..., [2, 1]], np.where((n == 1)[:, None, None], p[..., [0, 2]], p[..., [0, 1]]))
        s.polys.append((p @ s.m[:3, :3].T + s.m[:3, 3], np.asarray(uv, float), what))

    def boxes(s, c, h, what, skip=()):
        c, h = np.atleast_2d(np.asarray(c, float)), np.atleast_2d(np.asarray(h, float))
        f = FACES[[i for i in range(6) if i not in skip]]
        s.add((c[:, None, None] + f[None] * h[:, None, None]).reshape(-1, 4, 3), what)

    def box(s, c, h, what, skip=()):
        """c: its middle, h: half its size. Long ones along the round are cut in pieces if they are to be bent."""
        n = int(math.ceil(h[0] / 3)) if s.bent and h[0] > 3 else 1
        if n == 1:
            return s.boxes([c], [h], what, skip)
        x = c[0] + h[0] * (2 * (np.arange(n) + 0.5) / n - 1)
        s.boxes(np.stack((x, np.full(n, c[1]), np.full(n, c[2])), 1), (h[0] / n, h[1], h[2]), what, (2, 3, *skip))
        s.boxes([c], [h], what, (0, 1, 4, 5, *skip))

    def prism(s, line, lo, hi, what, axis="y", caps=True):
        """line: corners in the plane across that axis: (x, z) for y, (x, y) for z, (z, y) for x."""
        line = np.asarray(line, float)
        def put(h):
            a = np.full(len(line), float(h))
            return np.stack({"y": (line[:, 0], a, line[:, 1]), "z": (line[:, 0], line[:, 1], a), "x": (a, line[:, 1], line[:, 0])}[axis], 1)
        a, b = put(lo), put(hi)
        s.add(np.stack((a, np.roll(a, -1, 0), np.roll(b, -1, 0), b), 1), what)
        if caps:
            s.add(np.stack((a, b)), what)

    def tube(s, a, b, r, what, r1=None, n=12, caps=True):
        a, b = np.asarray(a, float), np.asarray(b, float)
        w = (b - a) / np.linalg.norm(b - a)
        u = np.cross(w, (0, 1, 0) if abs(w[1]) < 0.9 else (1, 0, 0))
        u /= np.linalg.norm(u)
        t = 2 * np.pi * np.arange(n) / n
        ring = np.cos(t)[:, None] * u + np.sin(t)[:, None] * np.cross(w, u)
        p, q = a + ring * r, b + ring * (r if r1 is None else r1)
        v = np.array([t * r, 0 * t]).T
        s.add(np.stack((p, np.roll(p, -1, 0), np.roll(q, -1, 0), q), 1), what, np.stack((v, v + (2 * np.pi * r / n, 0), v + (2 * np.pi * r / n, np.linalg.norm(b - a)), v + (0, np.linalg.norm(b - a))), 1))
        if caps:
            s.add(np.stack((p, q)), what)

    def turned_round(s, line, what, n=24):
        """line: (radius, height), turned about y."""
        for (r0, y0), (r1, y1) in zip(line, line[1:]):
            s.tube((0, y0, 0), (0, y1 + (1e-4 if y0 == y1 else 0), 0), max(r0, 1e-3), what, max(r1, 1e-3), n, False)

    def hoop(s, line, what, a0=0, a1=360, steps=None):
        """line: (radius, z), turned about the axis of the drum; only in the world's own axes."""
        steps = steps or max(int(abs(a1 - a0) / 2), 1)
        a = np.radians(np.linspace(a0, a1, steps + 1))
        o = np.stack((np.cos(a), np.sin(a)), 1)
        v = 0.0
        for (r0, z0), (r1, z1) in zip(line, line[1:]):
            p = lambda r, z: np.column_stack((o * r, np.full(len(o), z)))
            p, q, w = p(r0, z0), p(r1, z1), v + math.hypot(r1 - r0, z1 - z0)
            u = a * max(r0, r1)
            t = lambda u, v: np.stack((u, np.full(len(u), v)), 1)
            s.add(np.stack((p[:-1], p[1:], q[1:], q[:-1]), 1), what, np.stack((t(u[:-1], v), t(u[1:], v), t(u[1:], w), t(u[:-1], w)), 1))
            v = w

    def panes(s, x0, x1, y, high, decks, what, pane=1.8, first=0):
        """Rows of rooms in the plane z = 0, looking along +z."""
        n = max(round((x1 - x0) / pane), 1)
        x = np.linspace(x0, x1, n + 1)
        for d in range(decks):
            lo, hi = y + d * high + 0.35, y + (d + 1) * high - 0.25
            f = lambda x, y: np.stack((x, np.full(n, y), np.zeros(n)), 1)
            g = lambda k, v: np.stack((k, np.full(n, v)), 1)
            k = np.arange(n) + 0.0
            s.add(np.stack((f(x[:-1], lo), f(x[1:], lo), f(x[1:], hi), f(x[:-1], hi)), 1), what, np.stack((g(k, d + first + 0.001), g(k + 0.9999, d + first + 0.001), g(k + 0.9999, d + first + 0.999), g(k, d + first + 0.999)), 1))

    def words(s, text, size, what, thick=0.0):
        """Letters in the plane z = 0, their middle at 0 0."""
        import glob
        f = sorted(glob.glob(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "build", "fonts-*", "Rajdhani-Bold.ttf")))
        c = bpy.data.curves.new("words", "FONT")
        c.body, c.size, c.align_x, c.align_y, c.resolution_u, c.extrude = text, size / 0.66, "CENTER", "CENTER", 3, thick / 2
        if f:
            c.font = bpy.data.fonts.load(os.path.abspath(f[0]), check_existing=True)
        o = bpy.data.objects.new("words", c)
        bpy.context.scene.collection.objects.link(o)
        m = o.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
        m.calc_loop_triangles()
        v, t = np.array([q.co[:] for q in m.vertices]), np.array([q.vertices[:] for q in m.loop_triangles])
        if len(t):
            v[:, :2] -= (v[:, :2].max(0) + v[:, :2].min(0)) / 2
            s.add(v[t], what)
        bpy.data.objects.remove(o)

    def lamp(s, p, colour, power, way=None, cone=100, size=0.25, seen=1.0):
        """A light, in watts. way: where to, for one with a cone of so many degrees. seen: how much of it the haze shows."""
        p = s.m[:3, :3] @ np.asarray(p, float) + s.m[:3, 3]
        s.lamps.append((p, None if way is None else s.m[:3, :3] @ np.asarray(way, float), colour, power, cone, size, seen))

    def put(s, other, x=0, y=0, z=0, turn=0, tip=0, roll=0, size=1.0):
        s.kids.append((other, s.m @ turned(x, y, z, turn, tip, roll) @ np.diag((size, size, size, 1))))

    def _roll(s, p):
        a = p[..., 0] / s.bent
        r = s.bent - p[..., 1]
        return np.stack((r * np.sin(a), s.bent - r * np.cos(a), p[..., 2]), -1)

    def _rolled(s, m):
        """Where something stands after the floor has been bent."""
        if not s.bent:
            return m
        a = m[0, 3] / s.bent
        t = np.eye(4)
        t[:2, :2] = ((math.cos(a), -math.sin(a)), (math.sin(a), math.cos(a)))
        q = t @ np.vstack((np.column_stack((m[:3, :3], np.zeros(3))), (0, 0, 0, 1)))
        q[:3, 3] = s._roll(m[:3, 3])
        return q

    def made(s):
        """Its mesh in Blender, once."""
        if s.mesh is None and s.polys:
            names = sorted({w for _, _, w in s.polys})
            p = [(s._roll(q) if s.bent else q).reshape(-1, 3) for q, _, _ in s.polys]
            many = np.concatenate([np.full(len(q), q.shape[1]) for q, _, _ in s.polys])
            v = np.concatenate(p).astype(np.float32)
            m = bpy.data.meshes.new("part")
            m.vertices.add(len(v)), m.loops.add(len(v)), m.polygons.add(len(many))
            m.vertices.foreach_set("co", v.ravel()), m.loops.foreach_set("vertex_index", np.arange(len(v), dtype=np.int32))
            m.polygons.foreach_set("loop_start", np.concatenate(((0,), np.cumsum(many)[:-1])).astype(np.int32))
            m.polygons.foreach_set("material_index", np.concatenate([np.full(len(q), names.index(w)) for q, _, w in s.polys]).astype(np.int32))
            for w in names:
                m.materials.append(stuff(w))
            m.uv_layers.new(name="uv").data.foreach_set("uv", np.concatenate([u.reshape(-1, 2) for _, u, _ in s.polys]).astype(np.float32).ravel())
            m.update(calc_edges=True)
            m.polygons.foreach_set("use_smooth", np.zeros(len(many), bool))
            s.mesh, s.polys, s.faces = m, [], int((many - 2).sum())
        return s.mesh


PLACED = {"things": 0, "triangles": 0, "own": 0, "kinds": set()}
LAMPS = []                                                                                          # (place, way, colour, watts, cone, size, seen), in the world


def place(part, m=None):
    """Puts a part, its lamps and all that stands on it into the world."""
    m = np.eye(4) if m is None else np.asarray(m, float)
    mesh = part.made()
    if mesh:
        o = bpy.data.objects.new("thing", mesh)
        o.matrix_world = Matrix(m.tolist())
        bpy.context.scene.collection.objects.link(o)
        PLACED["things"] += 1
        PLACED["triangles"] += part.faces
        PLACED["own"] += part.faces if mesh.name not in PLACED["kinds"] else 0
        PLACED["kinds"].add(mesh.name)
    size = np.linalg.norm(m[:3, 0])
    for p, way, colour, power, cone, soft, seen in part.lamps:
        if part.bent:
            t = np.eye(4)
            t[:3, 3] = p
            t = part._rolled(t)
            p, way = t[:3, 3], None if way is None else t[:3, :3] @ way
        LAMPS.append((m[:3, :3] @ p + m[:3, 3], None if way is None else m[:3, :3] @ way / size, colour, power, cone, soft, seen))
    for other, where in part.kids:
        place(other, m @ part._rolled(where))


def frame(degrees, z, r=140.0, turn=0):
    """The place on the wall of a drum: x along the round, y up (towards the axis), z along the axis."""
    a = math.radians(degrees)
    c, s = math.cos(a), math.sin(a)
    return np.array(((-s, -c, 0, r * c), (c, -s, 0, r * s), (0, 0, 1, z), (0, 0, 0, 1))) @ turned(turn=turn)


def taken_from(path, *names, size=1024):
    """Meshes of a model of the game, with their paint."""
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=os.path.abspath(path))
    found = []
    for o in set(bpy.data.objects) - before:
        if o.type == "MESH" and (o.data.name.split(".")[0] in names or o.name.split(".")[0] in names):
            p = Part()
            p.mesh, p.faces = o.data.copy(), sum(len(q.vertices) - 2 for q in o.data.polygons)
            p.mesh.transform(o.matrix_world)
            p.mesh.transform(Matrix(((1, 0, 0, 0), (0, 0, 1, 0), (0, -1, 0, 0), (0, 0, 0, 1))))      # Blender has turned it to z up
            found.append(p)
        bpy.data.objects.remove(o)
    for m in {m for p in found for m in p.mesh.materials if m}:
        m.cycles.emission_sampling = "NONE"
        n, l = m.node_tree.nodes, m.node_tree.links
        for q in n:
            if q.type == "TEX_IMAGE" and q.image and max(q.image.size) > size:                       # twelve pictures of 4096 would fill the memory
                q.image.scale(size, size)
        for q in [q for q in l if q.from_node.type == "TEX_IMAGE" and q.from_socket.name == "Color" and q.to_node.type not in ("NORMAL_MAP", "SEPARATE_COLOR", "SEPRGB")]:
            g, to = n.new("ShaderNodeGamma"), q.to_socket                                          # this Blender finds no colour spaces, and would take the paint for light
            g.inputs[1].default_value = 2.2
            l.new(q.from_socket, g.inputs[0]), l.new(g.outputs[0], to)
    return found


# ---------------------------------------------------------------- the picture
def haze_of(eye, axes, tan, far, thick, blue):
    """What the air adds in front of each pixel, and how much of what lies behind comes through. axes: right, up, ahead; tan: half the picture's size a metre away; far: distance to what each pixel shows.
    thick: share of light lost per metre. The light of every lamp is summed up in a grid of 144 x 81 x 44 cells before the camera; no cell knows what stands between it and a lamp."""
    nx, ny, nz = (96, 54, 36) if DRAFT else (144, 81, 44)
    edges = 1.5 * (700 / 1.5) ** (np.arange(nz + 1) / nz)
    edges[0] = 0
    t = ((edges[1:] + edges[:-1]) / 2).astype(np.float32)
    x, y = (2 * (np.arange(nx) + 0.5) / nx - 1) * tan[0], (1 - 2 * (np.arange(ny) + 0.5) / ny) * tan[1]
    way = x[None, :, None] * axes[0] + y[:, None, None] * axes[1] + axes[2]
    way = (way / np.linalg.norm(way, axis=2, keepdims=True)).astype(np.float32)
    inside = np.zeros((nz, ny, nx, 3), np.float32)
    lamps = sorted((q for q in LAMPS if q[6] > 0), key=lambda q: -q[3] * q[6] / (float(np.sum((q[0] - eye) ** 2)) + 900))[:160 if DRAFT else 280]
    for k in range(nz):
        p = (eye.astype(np.float32) + way * t[k]).reshape(-1, 3)
        soft = max(1.5, 0.35 * (edges[k + 1] - edges[k])) ** 2
        for part in range(0, len(lamps), 64):
            some = lamps[part:part + 64]
            at = np.array([q[0] for q in some], np.float32)
            d = p[:, None] - at[None]
            dd = np.einsum("ijk,ijk->ij", d, d)
            e = np.array([q[3] * q[6] for q in some], np.float32) / (4 * np.pi * (dd + soft))
            cones = np.array([q[1] is not None for q in some])
            if cones.any():
                to = np.array([np.zeros(3) if q[1] is None else np.asarray(q[1]) / np.linalg.norm(q[1]) for q in some], np.float32)
                edge = np.array([math.cos(math.radians(q[4] / 2)) for q in some], np.float32)
                c = np.einsum("ijk,jk->ij", d, to) / np.sqrt(dd + 1e-3)
                e = np.where(cones, e * np.clip((c - edge) / (0.35 * (1 - edge) + 1e-4), 0, 1) ** 2, e)
            inside[k] += (e @ np.array([q[2] for q in some], np.float32)).reshape(ny, nx, 3)
    inside = inside / (4 * np.pi) + np.asarray(blue, np.float32)
    # from the front to the back
    step = np.diff(edges).astype(np.float32)
    through = np.exp(-thick * edges).astype(np.float32)
    added = np.concatenate((np.zeros((1, ny, nx, 3), np.float32), np.cumsum(inside * (through[:-1] - through[1:])[:, None, None, None], 0)))
    # each pixel reads at its place and its distance
    h, w = far.shape
    gx, gy = np.clip((np.arange(w) + 0.5) / w * nx - 0.5, 0, nx - 1.001), np.clip((np.arange(h) + 0.5) / h * ny - 0.5, 0, ny - 1.001)
    d = np.minimum(far, edges[-1] * 0.999)
    k = np.clip(np.searchsorted(edges, d.ravel(), "right").reshape(h, w) - 1, 0, nz - 1)
    f = ((d - edges[k]) / step[k]).astype(np.float32)[..., None]
    ix, iy = gx.astype(int), gy.astype(int)
    fx, fy = (gx - ix).astype(np.float32)[None, :, None], (gy - iy).astype(np.float32)[:, None, None]
    out = 0
    for dz, wz in ((0, 1 - f), (1, f)):
        for dy, wy in ((0, 1 - fy), (1, fy)):
            for dx, wx in ((0, 1 - fx), (1, fx)):
                out = out + added[k + dz, iy[:, None] + dy, ix[None, :] + dx] * (wz * wy * wx)
    return out, np.exp(-thick * d)[..., None]


def draw(path, title, idea, eye, to, notes=(), fov=62, up=(0, 1, 0), bright=0.19, haze=0.0016, air=(0.008, 0.017, 0.034), glow=1.0, measures="a drum, 280 m across and 560 m long", samples=72, shade=True):
    """eye, to: where the camera is and what it looks at. fov: degrees from the lower to the upper edge. bright: the mean of the picture on the screen; the exposure follows from it. haze: share of light lost per metre. air: what the haze
    shines without any lamp. measures: what stands at the upper right."""
    began = time.time()
    scene = bpy.context.scene
    for o in list(scene.objects):
        if o.name.split(".")[0] in ("Cube", "Light", "Camera"):
            bpy.data.objects.remove(o)
    world = bpy.data.worlds.new("nothing")
    scene.world, world.use_nodes = world, True
    world.node_tree.nodes["Background"].inputs[1].default_value = 0
    known = {}
    for p, way, colour, power, cone, soft, _ in LAMPS:
        key = (way is None, tuple(colour), power, cone, soft)
        if key not in known:
            q = known[key] = bpy.data.lights.new("lamp", "POINT" if way is None else "SPOT")
            q.energy, q.color, q.shadow_soft_size = power, colour, soft
            if way is not None:
                q.spot_size, q.spot_blend = math.radians(cone), 0.6
        o = bpy.data.objects.new("lamp", known[key])
        o.matrix_world = Matrix.Translation(Vector(p.tolist())) @ ((-Vector(way.tolist())).to_track_quat("Z", "Y").to_matrix().to_4x4() if way is not None else Matrix())
        scene.collection.objects.link(o)
    eye, ahead = np.asarray(eye, float), np.asarray(to, float) - np.asarray(eye, float)
    ahead /= np.linalg.norm(ahead)
    right = np.cross(ahead, up)
    right /= np.linalg.norm(right)
    above = np.cross(right, ahead)
    cam = bpy.data.objects.new("camera", bpy.data.cameras.new("camera"))
    scene.collection.objects.link(cam)
    scene.camera = cam
    tan = (math.tan(math.radians(fov / 2)) * W / H, math.tan(math.radians(fov / 2)))
    cam.data.angle_x, cam.data.clip_start, cam.data.clip_end = 2 * math.atan(tan[0]), 0.1, 3000
    cam.matrix_world = Matrix(np.vstack((np.column_stack((right, above, -ahead, eye)), (0, 0, 0, 1))).tolist())
    r = scene.render
    r.engine, r.threads_mode, r.threads = "CYCLES", "FIXED", 3
    c = scene.cycles
    c.device, c.use_denoising, c.max_bounces, c.diffuse_bounces, c.glossy_bounces, c.caustics_reflective, c.caustics_refractive = "CPU", True, 2 if DRAFT else 4, 2 if DRAFT else 3, 1 if DRAFT else 2, False, False
    c.sample_clamp_indirect, c.use_light_tree, c.samples, c.use_adaptive_sampling, c.adaptive_threshold, c.texture_limit_render = 6, True, 10 if DRAFT else samples, True, 0.03, "1024"
    c.debug_use_compact_bvh, c.use_auto_tile = True, False
    c.time_limit = 120 if DRAFT else 105                                                              # for each half
    r.use_simplify = True
    r.resolution_x, r.resolution_y, r.resolution_percentage = (800, 450, 100) if DRAFT else (W, H, 100)
    i = r.image_settings
    i.media_type = "MULTI_LAYER_IMAGE"
    i.file_format, i.exr_codec, i.color_depth = "OPEN_EXR_MULTILAYER", "NONE", "32"
    scene.view_layers[0].use_pass_z = True
    print(f"HALL {PLACED['things']} things of {len(PLACED['kinds'])} kinds, {PLACED['own'] / 1e6:.2f} M triangles in memory, {PLACED['triangles'] / 1e6:.2f} M placed, {len(LAMPS)} lamps, built in {time.process_time():.0f} s", flush=True)
    import OpenImageIO as oiio
    def drawn(x0, x1):
        """The columns x0 to x1 of the picture: light and depth."""
        r.filepath = os.path.abspath(path + "_light.exr")
        r.use_border, r.use_crop_to_border = (x0, x1) != (0, r.resolution_x), True
        r.border_min_x, r.border_max_x, r.border_min_y, r.border_max_y = (x0 + 0.5 * (x0 > 0)) / r.resolution_x, min((x1 + 0.5) / r.resolution_x, 1), 0, 1
        bpy.ops.render.render(write_still=True)
        print(f"HALL drawn after {time.time() - began:.0f} s, {resource.getrusage(resource.RUSAGE_SELF).ru_maxrss / 1e6:.2f} GB at most", flush=True)
        f = oiio.ImageInput.open(r.filepath)
        a = np.asarray(f.read_image(0, 0, 0, 4, "float"))
        names = f.spec(0, 0).channelnames
        a = np.maximum(a[..., [names.index(next(q for q in names if q.endswith("." + k))) for k in "RGB"]], 0).astype(np.float32)
        f.seek_subimage(1, 0)
        z = np.asarray(f.read_image(1, 0, 0, 1, "float"))[..., 0]
        f.close()
        os.remove(r.filepath)
        assert z.shape == (r.resolution_y, x1 - x0), z.shape
        return a, z
    if DRAFT:
        a, z = drawn(0, r.resolution_x)
    else:                                                                                           # in two halves: taking the noise out of all of it at once needs more memory than we may have
        (a0, z0), (a1, z1) = drawn(0, 1000), drawn(920, 1920)
        k = np.linspace(0, 1, 80, dtype=np.float32)[None, :, None]
        a, z = np.concatenate((a0[:, :920], a0[:, 920:] * (1 - k) + a1[:, :80] * k, a1[:, 80:]), 1), np.concatenate((z0[:, :960], z1[:, 40:]), 1)
    h, w = z.shape
    x, y = np.meshgrid((2 * (np.arange(w) + 0.5) / w - 1) * tan[0], (1 - 2 * (np.arange(h) + 0.5) / h) * tan[1])
    added, through = haze_of(eye, (right, above, ahead), tan, np.minimum(z, 2000) * np.sqrt(1 + x * x + y * y), haze, air)
    lit = a * through + added * glow
    if DRAFT:
        lit = lit[((np.arange(H) + 0.5) * h / H).astype(int)][:, ((np.arange(W) + 0.5) * w / W).astype(int)]
    def developed(k):
        hot = np.clip(lit * k - 1.1, 0, 14)
        spill = sum(box_mean(box_mean(hot, n), n) * s for n, s in ((3, 0.10), (14, 0.07), (60, 0.045)))
        return np.clip(shown((lit * k + spill).astype(np.float64)), 0, 1)
    low, high = 0.02, 50.0
    for _ in range(11):                                                                             # the exposure that gives the wanted mean
        k = math.sqrt(low * high)
        low, high = (k, high) if developed(k)[::4, ::4].mean() < bright else (low, k)
    b = developed(k)
    grey = b @ (0.2126, 0.7152, 0.0722)
    print(f"HALL exposure {k:.3g}, mean {b.mean():.3f}, median {np.median(grey):.3f}, below 0.1: {(grey < 0.1).mean():.0%}, above 0.6: {(grey > 0.6).mean():.1%}, {time.time() - began:.0f} s", flush=True)
    if shade:                                                                                       # a little darker behind the words
        v, u = np.mgrid[0:b.shape[0], 0:b.shape[1]]
        b = b * (1 - 0.72 * np.clip(1 - v / 300, 0, 1) ** 0.8 * np.clip(1.5 - u / 760, 0, 1))[..., None]
    where = []
    for p, _ in notes:
        d = np.asarray(p, float) - eye
        where.append(((d @ right / (d @ ahead) / tan[0] + 1) / 2 * W, (1 - d @ above / (d @ ahead) / tan[1]) / 2 * H))
    np.savez_compressed(path + ".npz", a=(255 * b + 0.5).astype(np.uint8), where=np.array(where).reshape(-1, 2))
    with open(path + ".json", "w") as q:
        json.dump({"title": title, "idea": idea, "length": 0, "size": (0, 0, 0), "size_of": "", "measures": measures, "notes": [w for _, w in notes]}, q)
    subprocess.run([os.environ.get("PYTHON", "python3"), os.path.join(os.path.dirname(os.path.abspath(__file__)), "lettering.py"), path], check=True)
