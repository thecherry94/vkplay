"""Skins for ships: charts, what is baked from the shape, drawings laid on from outside, wear, and the pictures.

The order: `charts` gives every large face a place on one of two sheets; `bake` asks Cycles how open a place is, where edges
are and how they would look rounded; `Texels` knows for each pixel of a sheet where on the ship it lies; a ship's own file
then says which paint is where (`Drawing`), `worn` makes it old, and `save` writes three pictures for each sheet.
"""
import math
import os

import bpy
import numpy as np
from PIL import Image, ImageDraw

import shapes
from shapes import NUMBER
from yard import STRIP

# ---------------------------------------------------------------- charts


def groups(first, second, many):
    """Which of `many` things hang together, if first[i] and second[i] do."""
    label = np.arange(many)
    while True:
        low = np.minimum(label[first], label[second])
        new = label.copy()
        np.minimum.at(new, first, low)
        np.minimum.at(new, second, low)
        new = new[new]
        if (new == label).all():
            return np.unique(label, return_inverse=True)[1].reshape(-1)
        label = new


def hang_together(keys):
    """Triangles that share a corner; keys: [triangles, 3] numbers of corners."""
    t = np.repeat(np.arange(len(keys)), 3)
    order = np.argsort(keys.reshape(-1), kind="stable")
    k, t = keys.reshape(-1)[order], t[order]
    same = k[1:] == k[:-1]
    return groups(t[1:][same], t[:-1][same], len(keys))


def charts(ship, size, log, smallest=0.010):
    a = ship.a
    a["uv"] = np.zeros((len(a["stuff"]), 3, 2))
    a["plate"], a["island"] = np.zeros(len(a["stuff"]), int), np.zeros(len(a["stuff"]), int)
    face = np.linalg.norm(np.cross(a["at"][:, 1] - a["at"][:, 0], a["at"][:, 2] - a["at"][:, 0]), axis=1) / 2
    ship.dense = {}
    for sheet, again in ((0, True), (1, True), (0, False), (1, False)):          # first to find what is too small for a chart of its own
        which = (a["sheet"] == sheet) & ~a["tile"]
        thing = ship.mesh(which, "charts")
        bpy.context.view_layer.objects.active = thing
        for other in bpy.context.selected_objects:
            other.select_set(False)
        thing.select_set(True)
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.uv.smart_project(angle_limit=math.radians(48), island_margin=0.0, area_weight=0.3, correct_aspect=False, scale_to_bounds=False)
        bpy.ops.object.mode_set(mode="OBJECT")
        k = len(thing.data.polygons)
        uv = np.zeros(k * 6, np.float32)
        layer = thing.data.uv_layers.active.uv
        layer.foreach_get("vector", uv)
        uv = uv.reshape(k, 3, 2).astype(float)
        # an island: triangles that share corners at the same place of the chart
        vertex = a["vertex"][which]
        key = np.column_stack((vertex.reshape(-1), np.round(uv.reshape(-1, 2) * 20000).astype(int)))
        key = np.unique(key, axis=0, return_inverse=True)[1].reshape(k, 3)
        island = hang_together(key)
        corner = uv.reshape(-1, 2)
        low, high = np.full((island.max() + 1, 2), 1e9), np.full((island.max() + 1, 2), -1e9)
        np.minimum.at(low, np.repeat(island, 3), corner), np.maximum.at(high, np.repeat(island, 3), corner)
        whole = np.bincount(island, face[which])
        scale = np.sqrt(whole / np.maximum(np.bincount(island, np.abs(np.cross(uv[:, 1] - uv[:, 0], uv[:, 2] - uv[:, 0])) / 2), 1e-12))
        small = (whole < smallest) | (whole / np.maximum((high - low).max(axis=1) * scale, 1e-6) < 0.034)          # splinters, and walls as thin as a finger
        if again and small.any():
            gone = np.flatnonzero(which)[small[island]]
            a["tile"][gone] = True
            a["stuff"][gone] = np.where(a["stuff"][gone] == NUMBER["paint"], NUMBER["edge"], a["stuff"][gone])
            a["sheet"][gone] = 1
            bpy.data.objects.remove(thing)
            continue
        a["island"][which] = island + 1 + 100000 * sheet
        a["plate"][which] = hang_together(vertex) + 1 + 100000 * sheet
        # every island at its true size, times how much it matters
        flat = np.abs(np.cross(uv[:, 1] - uv[:, 0], uv[:, 2] - uv[:, 0])) / 2
        true, now, matter = (np.bincount(island, w) for w in (face[which], flat, face[which] * a["weight"][which]))
        scale = np.sqrt(true / np.maximum(now, 1e-12)) * matter / np.maximum(true, 1e-12)
        uv *= scale[island][:, None, None] / 40
        layer.foreach_set("vector", uv.astype(np.float32).reshape(-1))
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.uv.select_all(action="SELECT")
        best = 0
        for turn, shape in (("ANY", "CONCAVE"), ("AXIS_ALIGNED", "CONCAVE"), ("ANY", "AABB"), ("AXIS_ALIGNED", "AABB")) if not again else ():       # the one that leaves the least empty
            bpy.ops.uv.pack_islands(udim_source="CLOSEST_UDIM", rotate=True, rotate_method=turn, scale=True, margin_method="FRACTION", margin=1.9 / 2048, shape_method=shape)
            bpy.ops.object.mode_set(mode="OBJECT")
            now = np.zeros(k * 6, np.float32)
            thing.data.uv_layers.active.uv.foreach_get("vector", now)
            q = now.reshape(k, 3, 2)
            filled = np.abs(np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0])).sum() / 2
            if filled > best and q.min() > -0.001 and q.max() < 1.001:
                best, chosen = filled, now
            bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.object.mode_set(mode="OBJECT")
        thing.data.uv_layers.active.uv.foreach_set("vector", chosen if best else uv.astype(np.float32).reshape(-1))
        uv = np.zeros(k * 6, np.float32)
        thing.data.uv_layers.active.uv.foreach_get("vector", uv)
        uv = uv.reshape(k, 3, 2).astype(float)
        if sheet == 1:                                                  # room for the strip of plain stuffs
            uv = uv * np.array((1, 1 - STRIP - 0.002)) + np.array((0, STRIP + 0.002))
        a["uv"][which] = uv
        flat = np.abs(np.cross(uv[:, 1] - uv[:, 0], uv[:, 2] - uv[:, 0])) / 2
        dense = np.sqrt(np.bincount(island, flat) / np.maximum(true, 1e-12)) * size
        a.setdefault("dense", np.zeros(len(a["stuff"])))[which] = dense[island]
        log(f"sheet {sheet}: {island.max() + 1} islands, {flat.sum():.0%} used, {np.median(dense[island]):.0f} pixels a metre")
        bpy.data.objects.remove(thing)
    strip = a["tile"] | (a["sheet"] >= 2)
    a["uv"][strip] = in_strip(a["at"][strip], a["vertex"][strip], a["stuff"][strip])


def in_strip(at, vertex, stuff):
    """Small things: each is laid into the cell of its stuff as a whole, from a slanting direction, so that its corners can be shared."""
    cells = len(shapes.SUBSTANCES)
    thing = hang_together(vertex) * cells + stuff
    names, thing = np.unique(thing, return_inverse=True)
    thing = thing.reshape(-1)
    p = np.stack((at @ np.array((0.83, 0.35, 0.44)), at @ np.array((-0.31, 0.90, -0.42))), axis=2)
    low, high = np.full((len(names), 2), 1e9), np.full((len(names), 2), -1e9)
    for c in range(3):
        np.minimum.at(low, thing, p[:, c]), np.maximum.at(high, thing, p[:, c])
    room = np.array((1 / cells, STRIP)) * 0.76
    size = np.maximum(high - low, 1e-5)
    scale = np.minimum(1 / 13.0, (room / size).min(axis=1))
    chance = np.modf(np.abs(low.sum(axis=1) * 91.7)[:, None] * np.array((1.0, 1.61803)))[0]
    begin = (room - size * scale[:, None]) * chance + np.array((0.12 / cells, 0.12 * STRIP))
    begin[:, 0] += names % cells / cells
    return (p - low[thing][:, None]) * scale[thing][:, None, None] + begin[thing][:, None]


# ---------------------------------------------------------------- what the shape says

def bake(ship, size, samples, log):
    """For each sheet: rounded edges as a normal map, and three numbers: open to all sides within 1.5 m, edge, open within 12 cm."""
    a = ship.a
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.render.threads_mode, scene.render.threads = "FIXED", 4
    scene.cycles.use_denoising = False
    scene.render.bake.margin = 0
    scene.render.bake.use_clear = True
    charted = ~a["tile"] & (a["sheet"] < 2)
    solid = a["sheet"] != 2
    real = a["at"]
    a["at"] = real + np.outer(a["moves"], (0, 40.0, 0))[:, None]         # what moves, each far away from everything else
    others = ship.mesh(solid & ~charted, "others")
    twin = ship.with_mirror(a, a["shared"] & solid)
    mine, ship.a = ship.a, {k: v[len(a["stuff"]):] for k, v in twin.items()}
    mirror = ship.mesh(np.ones(len(ship.a["stuff"]), bool), "mirror")
    ship.a = mine
    out = []
    things = [ship.mesh(charted & (a["sheet"] == s), f"bake {s}", a["uv"]) for s in (0, 1)]
    for s, thing in enumerate(things):
        material = bpy.data.materials.new(f"bake {s}")
        material.use_nodes = True
        t, l = material.node_tree.nodes, material.node_tree.links
        t.clear()
        target, picture = t.new("ShaderNodeOutputMaterial"), t.new("ShaderNodeTexImage")
        plain, bevel = t.new("ShaderNodeBsdfDiffuse"), t.new("ShaderNodeBevel")
        bevel.samples, bevel.inputs["Radius"].default_value = 8, 0.013
        l.new(bevel.outputs[0], plain.inputs["Normal"])
        light, three = t.new("ShaderNodeEmission"), t.new("ShaderNodeCombineColor")
        # an edge: where the surface, rounded with 3 cm, looks elsewhere than it does
        soft, sharp, lean, less = t.new("ShaderNodeBevel"), t.new("ShaderNodeNewGeometry"), t.new("ShaderNodeVectorMath"), t.new("ShaderNodeMath")
        soft.samples, soft.inputs["Radius"].default_value = 8, 0.030
        lean.operation, less.operation = "DOT_PRODUCT", "SUBTRACT"
        less.inputs[0].default_value = 1
        l.new(soft.outputs[0], lean.inputs[0]), l.new(sharp.outputs["Normal"], lean.inputs[1]), l.new(lean.outputs["Value"], less.inputs[1]), l.new(less.outputs[0], three.inputs[1])
        for i, away in ((0, 1.5), (2, 0.12)):
            open_ = t.new("ShaderNodeAmbientOcclusion")
            open_.samples = 4
            open_.inputs["Distance"].default_value = away
            l.new(open_.outputs["AO"], three.inputs[i])
        l.new(three.outputs[0], light.inputs["Color"])
        thing.data.materials.append(material)
        result = []
        for kind, shader, many in (("NORMAL", plain, samples // 2), ("EMIT", light, samples)):
            l.new(shader.outputs[0], target.inputs[0])
            image = bpy.data.images.new(f"{kind} {s}", size, size, alpha=True, float_buffer=True, is_data=True)
            picture.image = image
            t.active = picture
            for other in bpy.context.selected_objects:
                other.select_set(False)
            thing.select_set(True)
            bpy.context.view_layer.objects.active = thing
            scene.cycles.samples = many
            bpy.ops.object.bake(type=kind, normal_space="TANGENT", margin=0, use_clear=True) if kind == "NORMAL" else bpy.ops.object.bake(type=kind, margin=0, use_clear=True)
            pixels = np.empty(size * size * 4, np.float32)
            image.pixels.foreach_get(pixels)
            result.append(pixels.reshape(size, size, 4)[..., :3].copy())
            bpy.data.images.remove(image)
        out.append(result)
        log(f"baked sheet {s}")
    for thing in [others, mirror, *things]:
        bpy.data.objects.remove(thing)
    a["at"] = real
    return out


# ---------------------------------------------------------------- pixels

def noise(p, seed=0):
    """Smooth random numbers from 0 to 1 in space, one cell a unit."""
    table = np.random.default_rng(1234 + seed).random((32, 32, 32)).astype(np.float32)
    p = np.asarray(p, np.float32) + 400.0
    i = np.floor(p).astype(np.int32)
    f = p - i
    f = f * f * (3 - 2 * f)
    i &= 31
    j = (i + 1) & 31
    x0, y0, z0, x1, y1, z1 = i[:, 0], i[:, 1], i[:, 2], j[:, 0], j[:, 1], j[:, 2]
    fx, fy, fz = f[:, 0], f[:, 1], f[:, 2]
    line = lambda y, z: table[x0, y, z] * (1 - fx) + table[x1, y, z] * fx
    return (line(y0, z0) * (1 - fy) + line(y1, z0) * fy) * (1 - fz) + (line(y0, z1) * (1 - fy) + line(y1, z1) * fy) * fz


def rough_noise(p, seed=0, octaves=4):
    total, weight = 0, 0
    turn = np.array(((0.36, 0.48, -0.8), (-0.8, 0.6, 0.0), (0.48, 0.64, 0.6)), np.float32)      # each octave turned, or its grid shows
    for o in range(octaves):
        p = p @ turn
        total = total + noise(p * 2.03**o, seed + o) * 0.55**o
        weight += 0.55**o
    return total / weight


def step(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


class Texels:
    """All pixels of one sheet that show something: where they lie on the ship (place, normal), of what they are, how far the next edge of their chart is."""

    def __init__(self, ship, sheet, size, rim=5):
        a = ship.a
        self.size = size
        which = np.flatnonzero((a["sheet"] == sheet) & ~a["tile"])
        uv = a["uv"][which] * size - 0.5
        low, high = np.ceil(uv.min(axis=1) - 0.01).astype(int), np.floor(uv.max(axis=1) + 0.01).astype(int)
        low, high = np.maximum(low, 0), np.minimum(high, size - 1)
        span = np.maximum(high - low + 1, 0)
        owner = np.full(size * size, -1, np.int32)
        e1, e2 = uv[:, 1] - uv[:, 0], uv[:, 2] - uv[:, 0]
        det = e1[:, 0] * e2[:, 1] - e1[:, 1] * e2[:, 0]
        ok = np.abs(det) > 1e-12
        many = span[:, 0] * span[:, 1] * ok
        for part in np.array_split(np.argsort(many), max(1, int(many.sum() // 6e6))):
            part = part[many[part] > 0]
            if len(part) == 0:
                continue
            k = many[part]
            tri = np.repeat(part, k)
            n = np.arange(k.sum()) - np.repeat(np.cumsum(k) - k, k)
            x, y = low[tri, 0] + n % span[tri, 0], low[tri, 1] + n // span[tri, 0]
            rx, ry = x - uv[tri, 0, 0], y - uv[tri, 0, 1]
            b = (rx * e2[tri, 1] - ry * e2[tri, 0]) / det[tri]
            c = (ry * e1[tri, 0] - rx * e1[tri, 1]) / det[tri]
            inside = (b >= -1e-4) & (c >= -1e-4) & (b + c <= 1 + 1e-4)
            owner[y[inside] * size + x[inside]] = tri[inside]
        owner = owner.reshape(size, size)
        # the distance to where the island ends, in pixels
        island = np.where(owner >= 0, a["island"][which][owner], 0)
        away = np.full((size, size), 99.0, np.float32)
        for dy, dx in ((0, 1), (1, 0), (0, -1), (-1, 0)):
            away[np.roll(island, (dy, dx), (0, 1)) != island] = 0.5
        for _ in range(16):
            for dy, dx, d in ((0, 1, 1), (1, 0, 1), (0, -1, 1), (-1, 0, 1), (1, 1, 1.414), (1, -1, 1.414), (-1, 1, 1.414), (-1, -1, 1.414)):
                away = np.minimum(away, np.roll(away, (dy, dx), (0, 1)) + d)
        self.covered = owner >= 0
        for _ in range(rim):                                            # a rim, so that nothing foreign bleeds in
            for dy, dx in ((0, 1), (1, 0), (0, -1), (-1, 0)):
                near = np.roll(owner, (dy, dx), (0, 1))
                owner = np.where((owner < 0) & (near >= 0), near, owner)
        self.index = np.flatnonzero(owner.reshape(-1) >= 0)
        tri = owner.reshape(-1)[self.index]
        y, x = np.divmod(self.index, size)
        rx, ry = x - uv[tri, 0, 0], y - uv[tri, 0, 1]
        b = np.clip((rx * e2[tri, 1] - ry * e2[tri, 0]) / det[tri], -4, 4)
        c = np.clip((ry * e1[tri, 0] - rx * e1[tri, 1]) / det[tri], -4, 4)
        w = np.stack((1 - b - c, b, c), 1)
        t = self.triangle = which[tri]
        self.at, self.normal = np.zeros((len(t), 3), np.float32), np.zeros((len(t), 3), np.float32)
        for i in range(0, len(t), 250_000):                             # in pieces: the three corners of every pixel's triangle take a lot of room
            k = slice(i, i + 250_000)
            self.at[k] = np.einsum("ij,ijk->ik", w[k], a["at"][t[k]])
            normal = np.einsum("ij,ijk->ik", np.clip(w[k], 0, 1), a["normal"][t[k]])
            self.normal[k] = normal / np.linalg.norm(normal, axis=1)[:, None]
        self.stuff, self.part, self.plate, self.island = a["stuff"][t], a["part"][t], a["plate"][t], a["island"][t]
        self.dense = a["dense"][t].astype(np.float32)
        self.edge = away.reshape(-1)[self.index] / self.dense           # metres
        self.names = ship.names

    def is_part(self, *names):
        return np.isin(self.part, [self.names.index(n) for n in names if n in self.names])

    def is_stuff(self, *names):
        return np.isin(self.stuff, [NUMBER[n] for n in names])

    def of(self, picture):
        return picture.reshape(-1, picture.shape[-1])[self.index] if picture.ndim == 3 else picture.reshape(-1)[self.index]

    def spread(self, picture, by=6):
        """Baked numbers carried over the rim of each island."""
        out, known = picture.copy(), self.covered & (np.abs(picture).sum(axis=-1) > 1e-6)
        for _ in range(by):
            for dy, dx in ((0, 1), (1, 0), (0, -1), (-1, 0)):
                near = np.roll(known, (dy, dx), (0, 1)) & ~known
                out[near] = np.roll(out, (dy, dx), (0, 1))[near]
                known = known | near
        return out

    def picture(self, values, empty):
        out = np.empty((self.size * self.size,) + np.shape(empty), np.float32)
        out[:] = empty
        out[self.index] = values
        return out.reshape((self.size, self.size) + np.shape(empty))

    def slopes(self, height):
        """How the surface leans if it is `height` metres higher here and there."""
        n = self.size
        full = self.picture(height, np.float32(np.nan))
        island = np.zeros(n * n, np.int64)
        island[self.index] = self.island
        island = island.reshape(n, n)
        out = []
        for axis in (1, 0):
            up, down = np.roll(full, -1, axis), np.roll(full, 1, axis)
            up = np.where(np.roll(island, -1, axis) == island, up, full)
            down = np.where(np.roll(island, 1, axis) == island, down, full)
            out.append(self.of((up - down) / 2) * self.dense)
        return np.nan_to_num(out[0]), np.nan_to_num(out[1])

    def share_per_plate(self, seed, of=None):
        """A random number from 0 to 1 for each plate."""
        return np.random.default_rng(seed).random(300000).astype(np.float32)[self.plate if of is None else of]


# ---------------------------------------------------------------- drawings

STROKES = {     # our own letters, on a field 4 wide and 6 high, y down; cut corners, as a stencil has
    "A": "06 01 10 30 41 46/04 44", "B": "00 30 41 42 33 03/33 44 45 36 06 00", "C": "41 30 10 01 05 16 36 45", "D": "00 30 41 45 36 06 00", "E": "40 00 06 46/03 33", "F": "40 00 06/03 33",
    "G": "41 30 10 01 05 16 36 45 43 23", "H": "00 06/40 46/03 43", "I": "20 26", "J": "40 45 36 16 05", "K": "00 06/40 03 46", "L": "00 06 46", "M": "06 00 23 40 46", "N": "06 00 46 40",
    "O": "10 30 41 45 36 16 05 01 10", "P": "06 00 30 41 42 33 03", "Q": "10 30 41 45 36 16 05 01 10/24 46", "R": "06 00 30 41 42 33 03/23 46", "S": "41 30 10 01 02 13 33 44 45 36 16 05", "T": "00 40/20 26",
    "U": "00 05 16 36 45 40", "V": "00 03 26 43 40", "W": "00 06 23 46 40", "X": "00 46/40 06", "Y": "00 23 40/23 26", "Z": "00 40 06 46", "0": "10 30 41 45 36 16 05 01 10", "1": "11 20 26", "2": "01 10 30 41 42 06 46",
    "3": "00 40 23 33 44 45 36 16 05", "4": "36 30 04 44", "5": "40 00 02 32 43 45 36 06", "6": "30 10 01 05 16 36 45 43 33 03", "7": "00 40 16", "8": "10 30 41 42 33 13 02 01 10/13 04 05 16 36 45 44 33", "9": "43 13 02 01 10 30 41 45 36 16",
    "-": "13 33", ".": "26 26", "/": "06 40", ">": "10 43 16", "<": "30 03 36", "+": "21 25/03 43", " ": ""}


class Drawing:
    """Pictures as big as the ship, seen from above, from below, from the right and from the left. What is drawn in metres lands on whatever looks that way.

    From above: (x, z). From the sides: (z, y); letters there can be read from outside."""
    SCALE = 150.0
    WIDE, FRONT, BACK, HIGH, LOW = 7.6, -9.8, 9.0, 3.4, -1.8

    def __init__(self):
        self.layers = {}

    def size(self, view):
        s = self.SCALE
        return (int(2 * self.WIDE * s), int((self.BACK - self.FRONT) * s)) if view in ("top", "bottom") else (int((self.BACK - self.FRONT) * s), int((self.HIGH - self.LOW) * s))

    def pixel(self, view, a, b):
        s = self.SCALE
        if view == "top":
            return (a + self.WIDE) * s, (b - self.FRONT) * s
        if view == "bottom":
            return (self.WIDE - a) * s, (b - self.FRONT) * s
        return ((self.BACK - a) if view == "right" else (a - self.FRONT)) * s, (self.HIGH - b) * s

    def pen(self, view, layer):
        if (view, layer) not in self.layers:
            image = Image.new("L", self.size(view), 0)
            self.layers[view, layer] = image, ImageDraw.Draw(image)
        return self.layers[view, layer][1]

    def area(self, view, layer, points, value=255):
        self.pen(view, layer).polygon([self.pixel(view, *p) for p in points], fill=value)

    def line(self, view, layer, points, wide, value=255):
        self.pen(view, layer).line([self.pixel(view, *p) for p in points], fill=value, width=max(1, round(wide * self.SCALE)), joint="curve")

    def spot(self, view, layer, at, r, value=255):
        x, y = self.pixel(view, *at)
        r *= self.SCALE
        self.pen(view, layer).ellipse((x - r, y - r, x + r, y + r), fill=value)

    def text(self, view, layer, words, at, high, turn=0.0, thick=0.16, value=255, middle=True, slant=0.0):
        """`at`: its middle (or its beginning), `high` in metres, turned by degrees against the clock."""
        pen, unit = self.pen(view, layer), high * self.SCALE / 6
        long = (len(words) * 5.4 - 1.4) * unit
        ox, oy = self.pixel(view, *at)
        c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        w = max(1, round(thick * high * self.SCALE))
        for i, letter in enumerate(words):
            for stroke in STROKES[letter].split("/"):
                pts = []
                for p in stroke.split():
                    x = (i * 5.4 + int(p[0])) * unit - (long / 2 if middle else 0)
                    y = (int(p[1]) - 3) * unit
                    x -= slant * y
                    pts.append((ox + x * c + y * s, oy - x * s + y * c))
                if pts:
                    pen.line(pts, fill=value, width=w, joint="curve")
                    for x, y in (pts[0], pts[-1]):
                        pen.rectangle((x - w / 2 + 0.5, y - w / 2 + 0.5, x + w / 2 - 0.5, y + w / 2 - 0.5), fill=value)

    def smear(self, view, layer, into, seed, long=0.7):
        """What sits in `layer` is carried backwards, in streaks."""
        source, _ = self.layers.get((view, layer), (None, None))
        if source is None:
            return
        rows = np.asarray(source, np.float32) / 255
        if view == "right":
            rows = rows[:, ::-1]
        if view in ("right", "left"):
            rows = rows.T
        c = np.random.default_rng(seed)
        k = rows.shape[1]
        def uneven(wide):
            coarse = c.random((rows.shape[0] // 60 + 2, k // wide + 2)).astype(np.float32)
            return np.asarray(Image.fromarray(coarse).resize((k, rows.shape[0]), Image.BICUBIC))
        strong = np.clip(uneven(5) * 1.9 - 0.65, 0, 1) * np.clip(uneven(40) * 1.9 - 0.3, 0, 1)
        hold = np.exp(-1 / (long * self.SCALE * (0.15 + 1.2 * uneven(3) ** 2)))
        out = np.zeros_like(rows)
        now = np.zeros(k, np.float32)
        for i in range(rows.shape[0]):
            now = np.maximum(now * hold[i], rows[i] * strong[i])
            out[i] = now
        if view in ("right", "left"):
            out = out.T
        if view == "right":
            out = out[:, ::-1]
        image = Image.fromarray((out * 255).astype(np.uint8))
        self.layers[view, into] = image, ImageDraw.Draw(image)

    def seen(self, t, layer):
        """The layer at each pixel of a sheet, 0 to 1, from the side it looks to."""
        out = np.zeros(len(t.at), np.float32)
        steep = np.abs(t.normal[:, 1])
        for view, which in (("top", (steep > 0.5) & (t.normal[:, 1] > 0)), ("bottom", (steep > 0.5) & (t.normal[:, 1] < 0)), ("right", (steep <= 0.5) & (t.normal[:, 0] > 0)), ("left", (steep <= 0.5) & (t.normal[:, 0] <= 0))):
            if (view, layer) not in self.layers or not which.any():
                continue
            p = t.at[which]
            x, y = self.pixel(view, p[:, 0], p[:, 2]) if view in ("top", "bottom") else self.pixel(view, p[:, 2], p[:, 1])
            picture = np.asarray(self.layers[view, layer][0], np.float32) / 255
            h, w = picture.shape
            x, y = np.clip(x - 0.5, 0, w - 1.01), np.clip(y - 0.5, 0, h - 1.01)
            i, j = x.astype(int), y.astype(int)
            f, g = x - i, y - j
            out[which] = (picture[j, i] * (1 - f) + picture[j, i + 1] * f) * (1 - g) + (picture[j + 1, i] * (1 - f) + picture[j + 1, i + 1] * f) * g
        return out


def split(drawing, view, layer, corners, seed, smallest=0.35, wide=0.012, value=255, lids=0.35):
    """Joints within a rectangle (a0, b0, a1, b1), cut again and again at odd places."""
    c = np.random.default_rng(seed)

    def cut(a0, b0, a1, b1, deep):
        w, l = a1 - a0, b1 - b0
        if deep == 0 or max(w, l) < 2 * smallest or (deep < 3 and c.random() < 0.22):
            if c.random() < lids and min(w, l) > 0.28:
                m = 0.05 + 0.05 * c.random()
                a, b, p, q = a0 + m, b0 + m, a1 - m, b1 - m
                drawing.line(view, layer, [(a + 0.03, b), (p - 0.03, b), (p, b + 0.03), (p, q - 0.03), (p - 0.03, q), (a + 0.03, q), (a, q - 0.03), (a, b + 0.03), (a + 0.03, b)], wide * 0.8, value)
            return
        at = 0.3 + 0.4 * c.random()
        if w > l * (0.75 + 0.5 * c.random()):
            m = a0 + w * at
            drawing.line(view, layer, [(m, b0), (m, b1)], wide, value)
            cut(a0, b0, m, b1, deep - 1), cut(m, b0, a1, b1, deep - 1)
        else:
            m = b0 + l * at
            drawing.line(view, layer, [(a0, m), (a1, m)], wide, value)
            cut(a0, b0, a1, m, deep - 1), cut(a0, m, a1, b1, deep - 1)
    cut(*corners, 5)


# ---------------------------------------------------------------- wear

def mix(a, b, share):
    return a + (np.asarray(b, np.float32) - a) * share[:, None]


def rivets(t, which, inset=0.040, pitch=0.13, r=0.0085):
    """Rows of heads along the edges of plates: 1 on a head."""
    full = t.picture(t.edge, np.float32(0))
    gx = t.of((np.roll(full, -2, 1) - np.roll(full, 2, 1)))
    gy = t.of((np.roll(full, -2, 0) - np.roll(full, 2, 0)))
    # how the ship's axes run along the sheet
    run = []
    for axis in range(3):
        p = t.picture(t.at[:, axis], np.float32(0))
        run.append((t.of(np.roll(p, -1, 1) - np.roll(p, 1, 1)), t.of(np.roll(p, -1, 0) - np.roll(p, 1, 0))))
    away = np.stack([np.abs(dx * gx + dy * gy) for dx, dy in run], 1)
    along_z = away[:, 2] < 0.5 * np.maximum(away[:, 0], away[:, 1])
    across = np.where(np.abs(t.normal[:, 1]) > 0.6, t.at[:, 0], t.at[:, 1])
    s = np.where(along_z, t.at[:, 2], across)
    d = np.hypot((np.modf(s / pitch + 100)[0] - 0.5) * pitch, t.edge - inset)
    return np.where(which, 1 - step(r * 0.7, r * 1.25, d), 0).astype(np.float32)


PLAIN = {
    "edge": ((0.30, 0.29, 0.27), 0.45, 0.7),   # colour (linear), roughness, metal: what a stuff is where nothing happened to it
    "metal": ((0.46, 0.45, 0.43), 0.36, 1.0), "dark": ((0.030, 0.031, 0.034), 0.56, 0.0), "heat": ((0.30, 0.255, 0.22), 0.40, 1.0), "gap": ((0.012, 0.012, 0.012), 0.85, 0.0), "rubber": ((0.018, 0.018, 0.019), 0.72, 0.0),
    "copper": ((0.52, 0.27, 0.14), 0.38, 1.0), "blanket": ((0.44, 0.36, 0.20), 0.42, 0.0), "orange": ((0.52, 0.13, 0.015), 0.5, 0.0), "red": ((0.36, 0.02, 0.012), 0.45, 0.0), "seat": ((0.13, 0.125, 0.085), 0.85, 0.0),
    "helmet": ((0.62, 0.62, 0.60), 0.28, 0.0), "visor": ((0.030, 0.018, 0.006), 0.08, 0.0), "bay": ((0.13, 0.14, 0.125), 0.62, 0.0), "steel": ((0.27, 0.275, 0.28), 0.40, 1.0), "duct": ((0.12, 0.112, 0.105), 0.55, 0.85),
    "glass": ((0.02, 0.022, 0.025), 0.05, 0.0), "glow": ((0.02, 0.02, 0.02), 0.5, 0.0), "light": ((0.02, 0.02, 0.02), 0.4, 0.0), "paint": ((0.5, 0.5, 0.47), 0.45, 0.0)}
BARE, PRIMER, DIRT, SOOT = (0.50, 0.49, 0.47), (0.20, 0.17, 0.085), (0.052, 0.045, 0.036), (0.012, 0.011, 0.011)


def strip_picture(size):
    """The plain stuffs side by side, a little uneven."""
    cells, tall = len(shapes.SUBSTANCES), int(round(STRIP * size))
    y, x = np.mgrid[0:tall, 0:size]
    p = np.stack((x.reshape(-1), y.reshape(-1), np.zeros(tall * size)), 1) * 2048 / size
    cell = np.minimum(p[:, 0] * cells / 2048, cells - 1).astype(int)
    colour = np.array([PLAIN[n][0] for n in shapes.SUBSTANCES], np.float32)[cell]
    rough = np.array([PLAIN[n][1] for n in shapes.SUBSTANCES], np.float32)[cell]
    metal = np.array([PLAIN[n][2] for n in shapes.SUBSTANCES], np.float32)[cell]
    spots = rough_noise(p / 26, 60, 3)
    clean = np.isin(cell, [NUMBER[n] for n in ("glass", "visor", "gap", "light", "glow", "helmet")])
    grime = np.where(clean, 0, step(0.42, 0.75, spots) * 0.65)
    return mix(colour * (0.82 + 0.36 * spots)[:, None], DIRT, grime).reshape(tall, size, 3), (rough + 0.25 * grime).reshape(tall, size), (metal * (1 - 0.5 * grime)).reshape(tall, size)


def srgb(x):
    x = np.clip(x, 0, 1)
    return np.where(x <= 0.0031308, 12.92 * x, 1.055 * np.maximum(x, 1e-9) ** (1 / 2.4) - 0.055)


def save(folder, name, picture, levels, how="grid", extra=()):
    """8 bits a channel, but with fewer different values, so that the file stays small: at most `levels` a channel, or so many colours in a table. The first row of a file is the top of the sheet.
    `extra`: colours the table must have, such as those between two paints, which are rare and yet make an edge smooth."""
    p = np.clip(picture[::-1], 0, 1)
    if how == "table":
        whole = Image.fromarray(np.round(p * 255).astype(np.uint8))
        some = whole.resize((1024, 1024), Image.NEAREST).quantize(levels - len(extra), Image.Quantize.MEDIANCUT, kmeans=2)
        table = some.getpalette()[:3 * (levels - len(extra))] + [int(round(255 * float(x))) for c in extra for x in c]
        some = Image.new("P", (1, 1))
        some.putpalette(table + table[:3] * (256 - len(table) // 3))
        image = whole.quantize(palette=some, dither=Image.Dither.NONE)
        image.save(os.path.join(folder, name), optimize=True)
        return os.path.getsize(os.path.join(folder, name))
    if how == "normal":                                                 # 128 means straight up, exactly
        k = (levels - 1) // 2
        q = np.clip(np.round((p * 2 - 1) * k) * (127 // k) + 128, 0, 255)
    else:
        q = np.round(p * (np.array(levels) - 1)) * 255 / (np.array(levels) - 1)
    image = Image.fromarray(np.round(q).astype(np.uint8))
    path = os.path.join(folder, name)
    image.save(path, optimize=True, compress_level=9)
    return os.path.getsize(path)


def finish(ship, out, size, log, paint, between, lights, place_lights, fire):
    """The two sheets, painted by `paint(texels, sheet)`, the lamps' picture, the materials and the glTF file. between: colours to be kept for soft edges; fire: the light of its engines."""
    files, total = [], 0
    for sheet, name in ((0, "hull"), (1, "frame")):
        t = Texels(ship, sheet, size)
        log(f"pixels of sheet {sheet} found")
        colour, rough, metal, ao, lean = paint(t, sheet)
        base = t.picture(srgb(colour), np.full(3, 0.35, np.float32))
        orm = t.picture(np.stack((ao, rough, metal), 1), np.array((1, 0.5, 0), np.float32))
        normal = t.picture(lean * 0.5 + 0.5, np.array((0.5, 0.5, 1), np.float32))
        if sheet == 1:
            c, r, m = strip_picture(size)
            k = c.shape[0]
            base[:k], normal[:k] = srgb(c), (0.5, 0.5, 1)
            orm[:k] = np.stack((np.ones_like(r), r, m), -1)
        for kind, picture, levels, how in (("base", base, 256, "table"), ("orm", orm, 176, "table"), ("normal", normal, 63, "normal")):
            files.append(f"{name}_{kind}.png")
            bytes_ = save(out, files[-1], picture, levels, how, between if kind == "base" else ())
            total += bytes_
            log(f"{files[-1]}: {bytes_ / 1e6:.2f} MB")
    lights.save(os.path.join(out, "lights.png"), optimize=True)
    files.append("lights.png")
    place_lights(ship)
    ship.twins()

    def sheet_of(name, first):
        return {"name": name, "pbrMetallicRoughness": {"baseColorTexture": {"index": first}, "metallicRoughnessTexture": {"index": first + 1}}, "normalTexture": {"index": first + 2}, "occlusionTexture": {"index": first + 1}}

    def glows(name, strength, tint):
        return {"name": name, "pbrMetallicRoughness": {"baseColorFactor": [0.02, 0.02, 0.022, 1], "metallicFactor": 0, "roughnessFactor": 0.4}, "emissiveTexture": {"index": 6}, "emissiveFactor": tint,
                "extensions": {"KHR_materials_emissive_strength": {"emissiveStrength": strength}}}
    materials = [sheet_of("hull", 0), sheet_of("frame", 3),
                 {"name": "glass", "pbrMetallicRoughness": {"baseColorFactor": [0.012, 0.016, 0.02, 1], "metallicFactor": 0, "roughnessFactor": 0.06}, "doubleSided": True},      # dark: the engine has no thin glass yet on things that come and go
                 glows("glow", 24, fire), glows("light", 5, [1, 1, 1])]
    many, points = ship.write(out, materials, files)
    log(f"{many} triangles, {points} corners, pictures {total / 1e6:.1f} MB, the shape {os.path.getsize(os.path.join(out, ship.name + '.bin')) / 1e6:.1f} MB")
