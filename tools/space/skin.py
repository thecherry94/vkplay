"""A ship's own picture. Hulls out of flat planes (facets.py) can be laid flat without stretching: every plate gets a place on one sheet, and each pixel of it knows where on the ship it lies. So paint, letters, wear and soot go
where they belong and not where a tile repeats. Used by hull_kit.finish; what is painted where says the ship's own file."""
import math

import bpy
import numpy as np

import surface
from shapes import NUMBER, SUBSTANCES
from surface import DIRT, PRIMER, SOOT, BARE, Drawing, Texels, mix, rivets, rough_noise, step
from yard import corner_normals, triangles_of

# What a small ship of flat plates says before it is painted. Its rounded edges run along all of it as one strip: narrower than this (metres) they belong to the plate beside them, or they would get one plain colour across every line of paint.
NARROW = [0.0]
CLOSER = []                         # (place, radius, times): plates whose middle is that close to there get so many times more pixels a metre, such as those beside a seat
SWATCH = 0.012                      # of the sheet: one colour for each stuff, for what is too small for a place of its own


class Sheet:
    def __init__(self, stuffs, size=4096, least=0.018):
        self.stuffs, self.size, self.least = [s for s in stuffs], size, least
        self.rows = dict(own=[], normal=[], at=[], turned=[], stuff=[], vertex=[], owner=[], twin=[], thing=[])
        self.names, self.many, self.things, self.tags = [], 0, 0, []

    def take(self, name, things, m=None, limit=40, leave=(), twins=False, alone=None):
        """The painted triangles of these; m: from their frame into the ship's. twins: the left side is the mirror image of all this and shares its places on the sheet, but for those triangles that alone(middles, normals) names, such
        as those with letters."""
        self.names.append(name)
        self.more(things, m, limit, leave, twins, alone)

    def take_more(self, things, m=None, limit=40, leave=()):
        """Of the same mesh as the last ones, but there once only."""
        self.more(things, m, limit, leave, False, None)

    def more(self, things, m, limit, leave, twins, alone):
        m = np.eye(4) if m is None else np.array(m)
        for thing in things:
            v, t, s = triangles_of(thing)
            self.tags.append(thing.get("tag", ""))
            if len(t) == 0:
                self.things += 1
                continue
            n = corner_normals(v, t, limit)
            w = np.isin(s, [NUMBER[x] for x in self.stuffs if x not in leave])
            def put(own, normal, stuff, vertex, twin):
                k = len(own)
                self.rows["own"].append(own), self.rows["normal"].append(normal)
                self.rows["at"].append(own @ m[:3, :3].T + m[:3, 3]), self.rows["turned"].append(normal @ m[:3, :3].T)
                self.rows["stuff"].append(stuff), self.rows["vertex"].append(vertex), self.rows["owner"].append(np.full(k, len(self.names) - 1)), self.rows["twin"].append(np.full(k, twin)), self.rows["thing"].append(np.full(k, self.things))
            if w.any():
                own, normal, stuff, vertex = v[t[w]], n[w], s[w], t[w] + self.many
                single = np.full(len(own), not twins)
                if twins and alone is not None:
                    face = np.cross(own[:, 1] - own[:, 0], own[:, 2] - own[:, 0])
                    single = alone(own.mean(axis=1), face / np.maximum(np.linalg.norm(face, axis=1), 1e-12)[:, None])
                put(own[~single], normal[~single], stuff[~single], vertex[~single], True)
                put(own[single], normal[single], stuff[single], vertex[single] + len(v), False)
                self.many += 2 * len(v)
                if twins and single.any():
                    flip = np.array((-1.0, 1, 1))
                    put(own[single][:, ::-1] * flip, normal[single][:, ::-1] * flip, stuff[single], vertex[single][:, ::-1] + self.many, False)
            self.many += len(v)
            self.things += 1

    def charts(self, log):
        a = self.a = {k: np.concatenate(v) for k, v in self.rows.items()}
        k = len(a["stuff"])
        at, vertex = a["at"], a["vertex"]
        f = np.cross(at[:, 1] - at[:, 0], at[:, 2] - at[:, 0])
        size = np.linalg.norm(f, axis=1) / 2
        unit = f / np.maximum(2 * size, 1e-12)[:, None]
        thin = 2 * size / np.maximum(np.linalg.norm(at[:, [1, 2, 0]] - at, axis=2).max(axis=1), 1e-12) < NARROW[0]
        edges = {}
        for i in range(k):
            for c in range(3):
                p, q = int(vertex[i, c]), int(vertex[i, (c + 1) % 3])
                edges.setdefault((min(p, q), max(p, q)), []).append(i)
        near = [[] for _ in range(k)]
        for ones in edges.values():
            if len(ones) == 2 and a["stuff"][ones[0]] == a["stuff"][ones[1]] and a["twin"][ones[0]] == a["twin"][ones[1]]:
                near[ones[0]].append(ones[1]), near[ones[1]].append(ones[0])
        chart, seeds = np.full(k, -1), []
        room = np.floor((at[:, :, 2].mean(axis=1) + 15) / 5.0).astype(int) if a["twin"].any() else np.zeros(k, int)       # a piece as long as the ship decides how small all others get
        for i in np.argsort(-size):                                   # the large ones first: what bends away from them by less than 72 degrees belongs to them, such as a rounded edge
            if chart[i] >= 0:
                continue
            number, n, heap = len(seeds), unit[i], [int(i)]
            seeds.append(i), chart.__setitem__(i, number)
            while heap:
                j = heap.pop()
                for o in near[j]:
                    if chart[o] < 0 and room[o] == room[j] and unit[o] @ n > 0.31 and (size[o] < 0.02 or thin[o] or unit[o] @ n > (0.96 if a["twin"].any() else 0.985)):
                        chart[o] = number
                        heap.append(o)
        whole = np.bincount(chart, size)
        n = unit[seeds][chart]
        z = np.array((0, 0, 1.0)) - n * n[:, 2:3]
        flat = np.linalg.norm(z, axis=1) < 0.25
        z[flat] = (np.array((0, 1.0, 0)) - n * n[:, 1:2])[flat]
        z /= np.linalg.norm(z, axis=1)[:, None]
        x = np.cross(n, z)
        uv = np.stack((np.einsum("ijk,ik->ij", at, x), np.einsum("ijk,ik->ij", at, z)), 2)          # metres, seen from outside with the nose up; rows run back along the ship
        low = np.full((len(seeds), 2), 1e9); high = -low
        np.minimum.at(low, np.repeat(chart, 3), uv.reshape(-1, 2)), np.maximum.at(high, np.repeat(chart, 3), uv.reshape(-1, 2))
        small = (whole < self.least) | (a["stuff"][seeds] == NUMBER["seat"]) | ((high - low).min(axis=1) < 0.05)
        self.tile = small[chart]
        a["island"], a["plate"] = chart + 1, chart + 1
        down = np.clip(-n[:, 1] - 0.2, 0, 1)
        weight = np.where(down > 0, 0.62, 1.0) * np.where(a["stuff"] == NUMBER["seat"], 0.55, 1.0)
        for place, radius, times in CLOSER:
            weight = weight * np.where(np.linalg.norm(at.mean(axis=1) - np.array(place), axis=1) < radius, times, 1.0)
        weight = (np.bincount(chart, weight * size) / np.maximum(whole, 1e-12))[chart]
        uv = uv * weight[:, None, None]
        big = np.flatnonzero(~self.tile)
        uv[big] = self.packed(uv[big], chart[big])
        r = np.random.default_rng(3).random((k, 2))
        for i, s in enumerate(self.stuffs):                            # the swatches at the lower end
            w = self.tile & (a["stuff"] == NUMBER[s])
            uv[w] = np.stack(((i + 0.2 + 0.6 * r[w, 0]) / len(self.stuffs), 1 - SWATCH * (0.3 + 0.4 * r[w, 1])), 1)[:, None]
        a["uv"], a["normal_own"], a["normal"] = uv, a["normal"], a["turned"]
        a["sheet"], a["tile"], a["part"] = np.zeros(k, int), self.tile, a["owner"]
        plain = np.abs(np.cross(uv[:, 1] - uv[:, 0], uv[:, 2] - uv[:, 0])) / 2
        a["dense"] = (np.sqrt(np.bincount(chart, plain) / np.maximum(whole, 1e-12)) * self.size)[chart]
        log(f"{k} painted triangles in {len(seeds)} pieces, {int((~small).sum())} with a place of their own, {plain[big].sum():.0%} of the sheet used, {np.median(a['dense'][big]):.0f} pixels a metre")

    def packed(self, uv, chart):
        k = len(uv)
        at = np.concatenate((uv / 60, np.zeros((k, 3, 1))), 2)
        mesh = bpy.data.meshes.new("sheet")
        ids, back = np.unique(np.column_stack((np.repeat(chart, 3), np.round(at.reshape(-1, 3)[:, :2] * 1e6).astype(int))), axis=0, return_inverse=True)
        places = np.zeros((len(ids), 3))
        places[back.reshape(-1)] = at.reshape(-1, 3)
        places[:, 2] = ids[:, 0]                                                                     # pieces must not touch
        mesh.from_pydata(places.tolist(), [], back.reshape(-1, 3).tolist())
        layer = mesh.uv_layers.new(name="UVMap")
        layer.uv.foreach_set("vector", (uv / 60).astype(np.float32).reshape(-1))
        t = bpy.data.objects.new("sheet", mesh)
        bpy.context.scene.collection.objects.link(t)
        for o in bpy.context.selected_objects:
            o.select_set(False)
        bpy.context.view_layer.objects.active = t
        t.select_set(True)
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.uv.select_all(action="SELECT")
        bpy.ops.uv.pack_islands(udim_source="CLOSEST_UDIM", rotate=True, rotate_method="ANY", scale=True, margin_method="FRACTION", margin=3.0 / self.size, shape_method="CONCAVE")
        bpy.ops.object.mode_set(mode="OBJECT")
        out = np.zeros(k * 6, np.float32)
        t.data.uv_layers.active.uv.foreach_get("vector", out)
        bpy.data.objects.remove(t)
        return out.reshape(k, 3, 2).astype(float) * np.array((1, 1 - SWATCH - 0.002))

    def texels(self):
        ship = type("Painted", (), {})()
        ship.a, ship.names = self.a, self.names
        t = Texels(ship, 0, self.size)
        t.tag = np.array(self.tags)[self.a["thing"][t.triangle]]
        return t

    def primitive(self, file, name, material):
        """What of the sheet belongs to this mesh."""
        a, w = self.a, self.a["owner"] == self.names.index(name)
        if not w.any():
            return None
        v, n, uv = a["own"][w], a["normal_own"][w], a["uv"][w]
        twin = a["twin"][w].astype(bool)
        if twin.any():                                                  # the left side: the same picture, seen in a mirror
            flip = np.array((-1.0, 1, 1))
            v, n, uv = (np.concatenate((x, y)) for x, y in ((v, v[twin][:, ::-1] * flip), (n, n[twin][:, ::-1] * flip), (uv, uv[twin][:, ::-1])))
        e1, e2, d1, d2 = v[:, 1] - v[:, 0], v[:, 2] - v[:, 0], uv[:, 1] - uv[:, 0], uv[:, 2] - uv[:, 0]
        det = d1[:, 0] * d2[:, 1] - d1[:, 1] * d2[:, 0]
        ok = np.abs(det) > 1e-14
        det = np.where(ok, det, 1)[:, None]
        along, down = (e1 * d2[:, 1:2] - e2 * d1[:, 1:2]) / det, (e2 * d1[:, 0:1] - e1 * d2[:, 0:1]) / det
        along[~ok] = (1, 0, 0.01)
        along, down = np.repeat(along, 3, 0), np.repeat(down, 3, 0)
        n, v = n.reshape(-1, 3), v.reshape(-1, 3)
        g = along - n * (along * n).sum(axis=1)[:, None]
        long_ = np.linalg.norm(g, axis=1)
        other = np.cross(n, np.where(np.abs(n[:, :1]) < 0.7, [[1.0, 0, 0]], [[0, 1.0, 0]]))
        g = np.where((long_ > 1e-6)[:, None], g / np.maximum(long_, 1e-9)[:, None], other / np.maximum(np.linalg.norm(other, axis=1), 1e-9)[:, None])
        hand = np.where((np.cross(n, g) * -down).sum(axis=1) < 0, -1.0, 1.0)            # up in the picture is where its rows get smaller
        return file.primitive(v, n, np.concatenate((g, hand[:, None]), 1), uv.reshape(-1, 2), material)


class Plan(Drawing):
    """Drawings as large as such a ship."""
    SCALE = 110.0
    WIDE, FRONT, BACK, HIGH, LOW = 13.8, -15.6, 18.0, 3.4, -2.6


def painted(t, colours, drawn, bays, burnt, seed=1):
    """colours: stuff -> linear colour. drawn: a Plan with the layers `words`, `line`, `joint`, `warn`. bays: places where hands and tools are, (place, radius). burnt: (place, radius, how much)."""
    p, n, many = t.at, t.normal, len(t.at)
    n1, n2, n3 = rough_noise(p * 0.7, 1, 4), rough_noise(p * 6, 5, 3), rough_noise(p * 30, 9, 2)
    flow = rough_noise(p * np.array((7, 7, 0.55), np.float32), 13, 3)              # runs back along the ship
    tone, other = t.share_per_plate(seed), t.share_per_plate(seed + 1)
    colour, rough = np.zeros((many, 3), np.float32), np.zeros(many, np.float32)
    for s, (c, r) in colours.items():
        w = t.is_stuff(s)
        colour[w], rough[w] = np.array(c, np.float32), r
    metal = np.zeros(many, np.float32)
    seam = t.is_stuff("seat")
    colour *= (0.955 + 0.09 * tone + 0.030 * (n1 - 0.5))[:, None]
    rough = rough + 0.09 * (other - 0.5) + 0.10 * (n1 - 0.5) + 0.05 * (flow - 0.5)
    layer = {k: drawn.seen(t, k) if any(k == key[1] for key in drawn.layers) else np.zeros(many, np.float32) for k in ("line", "warn", "words", "joint")}
    light = colour.mean(axis=1) > 0.16
    for k in ("line", "warn", "words"):
        layer[k] = layer[k] * ~seam * step(0.012, 0.022, t.edge)
    colour = mix(colour, colours["orange"][0], layer["line"])
    colour = mix(colour, (0.50, 0.035, 0.012), layer["warn"])
    colour = colour + (np.where(light[:, None], np.float32(0.035), np.float32(0.55)) - colour) * (0.93 * layer["words"])[:, None]
    # Worn where plates end, most where they look ahead; a chip shows primer, and metal in its middle.
    ahead = np.clip(-n[:, 2] + 0.15, 0, 1)
    fine = rough_noise(p * 75, 21, 2)
    want = step(0.030, 0.0, t.edge) * (0.55 + 0.40 * ahead) + 0.85 * (n1 - 0.5) + 0.40 * (n2 - 0.5) + 0.55 * (fine - 0.5) - 0.70
    want = np.where(seam | (t.dense < 40), -1, want)
    bare = step(0.0, 0.10, want)                                                     # polished rather than chipped: somebody looks after her
    colour, rough, metal = mix(colour, np.array(BARE) * np.float32(0.62), bare * 0.8), rough + (0.34 - rough) * bare, metal + 0.8 * bare
    # Used: hands and tools around what opens, streaks behind joints, soot behind what burns.
    x = np.stack((np.abs(p[:, 0]), p[:, 1], p[:, 2]), 1)
    hands = np.zeros(many, np.float32)
    for at, r in bays:
        hands = np.maximum(hands, np.exp(-(np.linalg.norm(x - np.array(at, np.float32), axis=1) / r) ** 2 * 1.6))
    dirt = np.clip(0.26 * hands * step(0.35, 0.8, n2) + 0.20 * step(0.55, 0.85, flow) * step(0.4, 0.7, n1) + 0.16 * step(0.10, 0.0, t.edge) * step(0.35, 0.75, n1), 0, 0.5)
    colour, rough = mix(colour, DIRT, dirt * 0.7), rough + 0.28 * dirt
    soot = np.zeros(many, np.float32)
    for at, r, much in burnt:
        d = x - np.array(at, np.float32)
        d[:, 2] = np.where(d[:, 2] > 0, d[:, 2] * 0.40, d[:, 2] * 1.3)
        soot = np.maximum(soot, much * np.exp(-(np.linalg.norm(d, axis=1) / r) ** 2 * 1.4) * (0.45 + 0.8 * flow))
    soot = np.clip(soot, 0, 0.8)
    colour, rough = mix(colour, SOOT, soot), rough + 0.30 * soot
    # Height: thin joints and rows of heads. A lacquered plate is flat, and a lamp in it would show every wave.
    joint = layer["joint"] * ~seam * step(0.03, 0.05, t.edge)
    heads = rivets(t, ~seam & (other < 0.55), inset=0.075, pitch=0.21, r=0.013)
    colour = mix(colour, colour * 0.25, joint * 0.85)
    colour = mix(colour, colour * 0.55, heads * 0.55)
    rough = rough + 0.2 * joint
    sx, sy = t.slopes((-0.0045 * joint - 0.0012 * heads).astype(np.float32))
    lean = np.stack((-np.clip(sx, -1, 1), np.clip(sy, -1, 1), np.ones(many, np.float32)), 1)
    lean /= np.linalg.norm(lean, axis=1)[:, None]
    return colour, np.clip(rough, 0.10, 0.95), np.clip(metal, 0, 1), lean
