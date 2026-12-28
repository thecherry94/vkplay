"""The raiders' paint: red over black, chipped and burnt, with three pale strokes of a claw; plates that came from other people's ships."""
import os

import numpy as np
from PIL import Image, ImageDraw

import surface
from surface import BARE, DIRT, PLAIN, SOOT, Drawing, mix, noise, rivets, rough_noise, step

RED, BLACK, BONE, OCHRE, GREY, UNDER = (0.180, 0.0175, 0.0075), (0.034, 0.032, 0.033), (0.47, 0.41, 0.29), (0.42, 0.17, 0.022), (0.115, 0.115, 0.115), (0.115, 0.060, 0.036)
STOLEN = ((0.40, 0.39, 0.35), (0.035, 0.080, 0.155), (0.10, 0.135, 0.085), (0.42, 0.17, 0.022))     # the paint of those they were taken from
FIRE = [1.0, 0.30, 0.075]
LAYERS = ("red", "black", "ochre", "bone", "ink", "bare", "joint", "streak", "smoke", "strike", "scratch")


def canvas(wide, front, back, high, low, scale=150.0):
    return type("Canvas", (Drawing,), dict(WIDE=wide, FRONT=front, BACK=back, HIGH=high, LOW=low, SCALE=scale))()


# book-begin: claw-mark
def claw_mark(d, view, at, long, lean=0.35, side=1, layer="bone"):
    """Three strokes next to each other, each broad where the claw went in and thin where it left."""
    a, b = at
    for k, (l, w) in enumerate(((0.80, 0.066), (1.0, 0.080), (0.72, 0.060))):
        x, l, w = a + side * (k - 1) * 0.165 * long, l * long, w * long
        y0 = b + (k - 1) * 0.10 * long
        d.area(view, layer, [(x - side * 0.5 * lean * l, y0 - l / 2), (x + 0.5 * w, y0 - 0.12 * l), (x + side * 0.5 * lean * l, y0 + l / 2), (x - 0.5 * w, y0 - 0.02 * l)])
# book-end: claw-mark


def wear(drawings, unit, seed=41):
    """Strikes, scratches, and what the slits and joints leave behind them."""
    import shapes
    for d in drawings:
        for line, wide in shapes.LINES:
            for (p, n), (q, _) in zip(line, line[1:]):
                view = ("top" if n[1] > 0 else "bottom") if abs(n[1]) > 0.5 else "side"
                if view == "side":
                    d.line("right" if n[0] > 0 else "left", "seam", [(p[2], p[1]), (q[2], q[1])], 0.02 * unit)
                    d.line("left" if n[0] > 0 else "right", "seam", [(p[2], p[1]), (q[2], q[1])], 0.02 * unit)
                else:
                    for s in (1, -1):
                        d.line(view, "seam", [(s * p[0], p[2]), (s * q[0], q[2])], 0.02 * unit)
        for view in ("top", "bottom", "right", "left"):
            d.smear(view, "seam", "streak", 7, 1.5 * unit)
            d.smear(view, "vent", "smoke", 8, 2.4 * unit)
            chance = np.random.default_rng(seed + len(view))
            w, h = d.size(view)
            for _ in range(650):
                x, y, r = chance.random() * w, chance.random() * h, 0.4 + 2.2 * chance.random() ** 3
                d.pen(view, "strike").ellipse((x - r, y - r, x + r, y + r), fill=255)
            for _ in range(260):
                x, y, long, lean = chance.random() * w, chance.random() * h, 20 + 130 * chance.random() ** 2, chance.normal() * 0.3
                a = (x + long * lean, y + long) if view in ("top", "bottom") else (x + long, y + long * lean)
                d.pen(view, "scratch").line((x, y, *a), fill=int(90 + 160 * chance.random()), width=1 if chance.random() < 0.8 else 2)


def painted(t, baked, look, log):
    """All pixels of a sheet: colour, roughness, metal, how open, normal. look: what the ship's own file says, see `drawings` there."""
    normal, shape = t.of(t.spread(baked[0])) * 2 - 1, t.of(t.spread(baked[1]))
    wide, edge, near = shape[:, 0], np.clip(shape[:, 1] * 3.2, 0, 1), shape[:, 2]
    p, n, u = t.at, t.normal, look["unit"]
    many = len(p)
    n1, n2, n3 = rough_noise(p * 2.2 / u, 1, 4), rough_noise(p * 11 / u ** 0.5, 5, 3), rough_noise(p * 34 / u ** 0.5, 9, 2)
    flow = rough_noise(p * np.array((9, 9, 0.9), np.float32) / u, 13, 3)
    paint = t.is_stuff("paint")
    wings = t.is_part(*look["wings"])
    layer = {name: np.where(wings, look["wing"].seen(t, name), look["body"].seen(t, name)) for name in LAYERS}
    layer["joint"][t.is_part("back", "gun house", "yokes", "blade", "deck")] = 0
    for part in look["plain"]:                                          # no drawing on these
        for name in ("red", "ochre", "bone", "ink"):
            layer[name][t.is_part(part)] = 0
    layer["red"] = np.maximum(layer["red"], t.is_part(*look["red"]) & (n[:, 1] > -0.35))
    layer["red"] = layer["red"] * (1 - layer["black"])
    tone, other, kind = t.share_per_plate(3), t.share_per_plate(4), t.share_per_plate(8)
    tone2 = t.share_per_plate(5, t.island)
    # --- black, then red over it, then what was painted by hand
    colour = np.tile(np.array(BLACK, np.float32), (many, 1))
    colour = mix(colour, GREY, (other > 0.72).astype(np.float32) * 0.75)
    red = np.array(RED, np.float32) * (0.72 + 0.50 * tone)[:, None]
    red = mix(red, (0.200, 0.060, 0.032), step(0.40, 0.90, n1) * 0.45)   # bleached
    colour = mix(colour, red, layer["red"])
    colour = mix(colour, np.array(OCHRE), layer["ochre"])
    colour *= ((0.80 + 0.26 * tone + 0.10 * tone2) * (0.86 + 0.28 * n1))[:, None]
    strange = paint & (other < look["stolen"]) & (layer["ochre"] < 0.5)
    for k, c in enumerate(STOLEN):
        which = strange & (kind >= k / 4) & (kind < (k + 1) / 4)
        colour[which] = np.array(c, np.float32) * (0.75 + 0.35 * n1[which])[:, None]
    for part, z0, z1, c in look.get("foreign", ()):                     # whole things that belong to somebody else
        which = t.is_part(part) & (p[:, 2] >= z0) & (p[:, 2] < z1)
        colour[which] = np.array(c, np.float32) * (0.75 + 0.35 * n1[which])[:, None]
    brushed = step(0.30, 0.46, n2 * 0.6 + n3 * 0.4)                     # laid on thinly, over dirt
    colour = mix(colour, BONE, layer["bone"] * (0.55 + 0.45 * brushed))
    colour = mix(colour, (0.022, 0.021, 0.022), layer["ink"] * 0.9 * brushed)
    rough = 0.50 + 0.14 * (tone - 0.5) + 0.14 * (n1 - 0.5) + 0.08 * layer["bone"]
    metal = np.zeros(many, np.float32)
    # --- worn: broader than on a ship that somebody looks after, and rust where it has been bare for long
    front = np.clip(-n[:, 2] - 0.2, 0, 1)
    want = edge * 1.30 + front * 0.30 + (n1 - 0.5) * 0.75 + (n2 - 0.5) * 0.80 + (n3 - 0.5) * 0.28 + 0.26 * step(0.05 * u, 0.0, t.edge) + 0.10 * t.is_part("shells", "back") - 0.54
    want += layer["scratch"] * 0.75 * step(0.40, 0.58, n1) + layer["strike"] * 0.9
    through, rim = step(0.02, 0.10, want), step(-0.16, 0.0, want)
    colour = mix(colour, UNDER, rim * 0.8 * paint)
    bare = np.maximum(through, step(0.4, 0.6, layer["bare"]) * (1 - 0.35 * step(0.55, 0.66, n2 * 0.6 + n1 * 0.4)))
    colour = mix(colour, np.array(BARE) * 0.72, bare)
    rough, metal = rough + (0.38 + 0.24 * (n2 - 0.3) - rough) * bare, metal + bare
    rust = bare * step(0.46, 0.70, n1 * 0.5 + n3 * 0.5) * 0.8
    colour, rough, metal = mix(colour, (0.15, 0.052, 0.018), rust), rough + 0.35 * rust, metal * (1 - 0.85 * rust)
    # --- what is not painted
    for name, (c, r, m) in PLAIN.items():
        which = t.is_stuff(name)
        if name == "paint" or not which.any():
            continue
        colour[which] = np.array(c, np.float32) * (0.72 + 0.40 * n2[which])[:, None]
        rough[which], metal[which] = r + 0.05 + 0.18 * (n1[which] - 0.5), m
    # --- heat runs along the nozzles, and a little of it along the drums
    hot = t.is_part("petals", "ribs", "drum") & t.is_stuff("heat", "steel")
    if hot.any():
        z = np.zeros(many, np.float32)
        for (x, y), end, s in look["engines"]:
            mine = np.hypot(np.abs(p[:, 0]) - x, p[:, 1] - y) < 1.4 * s
            z = np.where(mine, np.clip((p[:, 2] - (end - 3.0 * s)) / (3.0 * s) + (n1 - 0.5) * 0.12 + (tone2 - 0.5) * 0.08, 0, 1), z)
        stops = np.array((0, 0.30, 0.50, 0.62, 0.72, 0.82, 0.92, 1.0))
        ramp = np.array(((0.21, 0.20, 0.19), (0.26, 0.21, 0.16), (0.36, 0.21, 0.095), (0.27, 0.11, 0.095), (0.12, 0.085, 0.18), (0.10, 0.12, 0.17), (0.085, 0.08, 0.08), (0.032, 0.030, 0.030)))
        burnt = np.stack([np.interp(z, stops, ramp[:, k]) for k in range(3)], 1).astype(np.float32) * (0.75 + 0.6 * n2)[:, None]
        colour[hot], rough[hot], metal[hot] = burnt[hot], (0.36 + 0.25 * step(0.85, 1, z) + 0.16 * (n1 - 0.5))[hot], 1.0
    # --- dirt, and oil that ran backwards
    hidden = step(0.25, 0.95, 1 - near) * 0.80 + step(0.35, 1.0, 1 - wide) * 0.34
    close = step(0.035 * u, 0.0, t.edge) * step(0.30, 0.65, n1) * 0.6 * paint
    patches = step(0.46, 0.78, n1) * step(0.32, 0.62, flow) * 0.38
    dirt = np.clip(0.06 + hidden + close + patches + np.clip(-n[:, 1], 0, 1) * 0.12 + layer["streak"] * (0.75 + 0.8 * n1) + layer["smoke"], 0, 0.92) * (0.70 + 0.6 * n2)
    colour = mix(colour, np.array(DIRT) * 0.8, np.clip(dirt, 0, 0.88))
    rough, metal = rough + 0.24 * dirt, metal * (1 - 0.75 * np.clip(dirt * 1.2, 0, 1))
    soot = np.zeros(many, np.float32)
    x = np.stack((np.abs(p[:, 0]), p[:, 1], p[:, 2]), 1)
    for at, r, strong in look["burnt"]:
        d = x - np.array(at, np.float32)
        d[:, 2] = np.where(d[:, 2] > 0, d[:, 2] * 0.45, d[:, 2])
        soot = np.maximum(soot, strong * np.exp(-(np.linalg.norm(d, axis=1) / r) ** 2 * 1.4) * (0.55 + 0.9 * flow))
    # shots that hit and did not go through
    scars = np.zeros(many, np.float32)
    for at, r in look["scars"]:
        away = np.linalg.norm(p - np.array(at, np.float32), axis=1) / r * (1 + 0.5 * (n2 - 0.5))
        soot = np.maximum(soot, 0.95 * np.exp(-(away / 1.0) ** 2) * (0.6 + 0.6 * n1))
        scars = np.maximum(scars, step(0.42, 0.25, away))
    soot = np.clip(soot * np.where(t.is_part("petals", "throat"), 0.15, 1) * (0.7 + 0.6 * n2), 0, 0.93)
    colour, rough, metal = mix(colour, SOOT, soot), rough + 0.3 * soot, metal * (1 - 0.8 * soot)
    colour, metal = mix(colour, np.array((0.30, 0.20, 0.13)), scars * 0.7), np.maximum(metal, scars * 0.9)
    # --- height
    heads = rivets(t, paint & (t.share_per_plate(6) < 0.62), 0.040 * u, 0.13 * u, 0.0095 * u)
    joint = layer["joint"] * paint * step(0.03, 0.05, t.edge)
    colour = mix(mix(colour, np.array(DIRT) * 0.4, joint * 0.85), colour * 0.5, heads * 0.8)
    height = -0.0042 * u * joint + 0.0018 * u * heads - 0.0013 * bare * paint * step(0.0, 0.3, through) + 0.0060 * u * noise(p * 1.9 / u, 77) + 0.0018 * noise(p * 5.3, 78) - 0.012 * u * scars
    height -= 0.003 * layer["strike"] * paint
    sx, sy = t.slopes(height.astype(np.float32))
    up = np.maximum(normal[:, 2], 0.2)
    lean = np.stack((normal[:, 0] / up - np.clip(sx, -1, 1), normal[:, 1] / up - np.clip(sy, -1, 1), np.ones(many, np.float32)), 1)
    unlit = np.linalg.norm(normal, axis=1) < 0.3
    lean[unlit] = (0, 0, 1)
    lean /= np.linalg.norm(lean, axis=1)[:, None]
    ao = np.where(unlit, 1, np.clip(0.25 + 0.75 * wide, 0, 1) * (0.4 + 0.6 * near))
    log(f"painted {many / 1e6:.1f} million pixels")
    return colour, np.clip(rough + 0.2 * joint, 0.08, 0.95), np.clip(metal, 0, 1), ao, lean


def between_paints():
    out = []
    for a, b in ((RED, BONE), (RED, BLACK), (BLACK, BONE), (RED, np.array(BARE) * 0.72), (BLACK, np.array(BARE) * 0.72), (OCHRE, BLACK)):
        for k in (0.2, 0.4, 0.6, 0.8):
            out.append(surface.srgb((np.array(a) + (np.array(b) - np.array(a)) * k) * 0.92))
    return out


def lights_picture(size=256):
    """Red, amber, and the bottom of an engine: a ring of burners around a hot middle."""
    image = Image.new("RGB", (size, size), 0)
    pen, c = ImageDraw.Draw(image), size // 4
    for (i, j), colour in {(0, 0): (255, 14, 6), (1, 0): (255, 96, 14), (2, 0): (255, 200, 120)}.items():
        pen.rectangle((i * c, j * c, i * c + c - 1, j * c + c - 1), fill=colour)
    y, x = np.mgrid[0:2 * c, 0:2 * c]
    r, a = np.hypot(x - c + 0.5, y - c + 0.5) / c, np.arctan2(y - c + 0.5, x - c + 0.5)
    cells = 0.5 + 0.5 * np.cos(r * 30) * np.cos(a * 12)
    glow = np.clip((1.05 - 0.66 * r) * (0.45 + 0.55 * cells), 0, 1)
    full = np.asarray(image).copy()
    full[2 * c:4 * c, 0:2 * c] = (np.stack((glow ** 0.95, glow ** 1.15, glow ** 1.6), -1) * 255).astype(np.uint8)
    return Image.fromarray(full)


def place_lights(engines):
    def place(ship):
        a, c = ship.a, 0.25
        for sheet in (3, 4):
            which = np.flatnonzero(a["sheet"] == sheet)
            at, name = a["at"][which], np.array(ship.names)[a["part"][which]]
            uv = np.zeros((len(which), 3, 2))
            for k in range(len(which)):
                m = at[k].mean(axis=0)
                if sheet == 3:
                    (x, y), _, s = min(engines, key=lambda e: np.hypot(abs(m[0]) - e[0][0], m[1] - e[0][1]) / e[2])
                    uv[k] = 0.25 + (at[k][:, :2] - np.array((x if m[0] > 0 else -x, y))) / (0.62 * s) * 0.235
                    continue
                cell = 0 if name[k] in ("tip lamp", "beacon below", "beacon above") else 2 if name[k] == "work lamp" else 1
                uv[k] = np.array(((cell + 0.3) * c, 1 - 0.7 * c)) + np.array(((0, 0), (0.3, 0), (0, 0.3))) * c
            a["uv"][which] = uv
    return place


def finish(ship, out, size, log):
    os.makedirs(out, exist_ok=True)
    surface.charts(ship, size, log)
    baked = surface.bake(ship, size, 16, log)
    look = ship.look()
    wear({id(look[k]): look[k] for k in ("body", "wing")}.values(), look["unit"])
    log("drawn")
    surface.finish(ship, out, size, log, lambda t, sheet: painted(t, baked[sheet], look, log), between_paints(), lights_picture(), place_lights(look["engines"]), FIRE)
