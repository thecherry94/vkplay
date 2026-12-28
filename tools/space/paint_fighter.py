"""The fighter's paint: off-white over primer over metal, worn blue on wings, fins and collars, graphite, a little orange; what is written on it; and its years."""
import math
import os

import numpy as np
from PIL import Image, ImageDraw

import shapes
import surface
from surface import BARE, DIRT, PLAIN, PRIMER, SOOT, Drawing, Texels, mix, noise, rivets, rough_noise, step

WHITE, BLUE, GRAPHITE, GREY, ORANGE = (0.43, 0.415, 0.37), (0.030, 0.071, 0.150), (0.046, 0.048, 0.053), (0.165, 0.17, 0.17), (0.50, 0.125, 0.016)


def drawings():
    """What is painted where. body: hull and engines; wing, fin: theirs."""
    body, wing, fin = Drawing(), Drawing(), Drawing()
    # --- hull, from above
    body.area("top", "graphite", [(-0.62, -9.8), (0.62, -9.8), (0.62, -8.30), (-0.62, -8.30)])
    body.area("top", "graphite", [(-0.17, -8.3), (0.17, -8.3), (0.34, -6.32), (-0.34, -6.32)])
    for s in (1, -1):
        body.area("top", "blue", [(s * 0.0, -2.62), (s * 1.4, -2.62), (s * 1.4, -1.35), (s * 0.0, -1.35)])
        body.area("top", "orange", [(s * 0.0, -1.35), (s * 1.42, -1.35), (s * 1.42, -1.23), (s * 0.0, -1.23)])
        body.area("top", "blue", [(s * 1.35, 4.10), (s * 3.4, 4.10), (s * 3.4, 5.15), (s * 1.35, 5.15)])          # collars around the engines
        body.area("top", "blue", [(s * 1.4, -2.9), (s * 3.3, -2.9), (s * 3.3, -1.45), (s * 1.4, -1.45)])
        body.area("top", "orange", [(s * 1.4, -1.45), (s * 3.3, -1.45), (s * 3.3, -1.36), (s * 1.4, -1.36)])
        body.area("top", "graphite", [(s * 0.0, 6.15), (s * 1.2, 6.15), (s * 1.2, 7.35), (s * 0.0, 7.35)])
        body.area("top", "bare", [(s * 0.0, 7.35), (s * 1.2, 7.35), (s * 1.2, 8.3), (s * 0.0, 8.3)])
        for x, z, w, l in ((2.75, 0.75, 0.40, 0.10), (2.30, 6.60, 0.9, 0.06), (0.70, 7.05, 0.34, 0.06), (0.86, -2.05, 0.26, 0.06), (0.0, 6.30, 0.22, 0.05), (0.80, 1.30, 0.40, 0.05), (0.80, 3.22, 0.40, 0.05)):
            body.area("top", "vent", [(s * x - w / 2, z), (s * x + w / 2, z), (s * x + w / 2, z + l), (s * x - w / 2, z + l)])
        wing.area("top", "vent", [(s * 3.55, 3.38), (s * 4.29, 3.38), (s * 4.29, 3.44), (s * 3.55, 3.44)])
    for view in ("right", "left"):
        for z, y, h in ((-4.17, 0.36, 0.16), (-3.1, -0.44, 0.26), (-7.3, 0.10, 0.2), (-7.2, -0.40, 0.2)):
            body.area(view, "vent", [(z, y - h / 2), (z + 0.05, y - h / 2), (z + 0.05, y + h / 2), (z, y + h / 2)])
        body.area(view, "graphite", [(-9.8, -1), (-8.30, -1), (-8.30, 1), (-9.8, 1)])
        body.area(view, "blue", [(-8.3, -0.12), (-6.35, 0.02), (-2.62, 0.18), (-2.62, 1.2), (-1.35, 1.2), (-1.35, -0.14), (-2.4, -0.14), (-6.35, -0.24), (-8.3, -0.31)])
        body.area(view, "orange", [(-1.35, -1.2), (-1.23, -1.2), (-1.23, 1.5), (-1.35, 1.5)])
        body.area(view, "blue", [(-3.0, -1.2), (-1.45, -1.2), (-1.45, 1.0), (-3.0, 1.0)], 0)
        body.area(view, "graphite", [(6.15, -1.2), (7.35, -1.2), (7.35, 1.4), (6.15, 1.4)])
        body.area(view, "bare", [(7.35, -1.2), (8.6, -1.2), (8.6, 1.4), (7.35, 1.4)])
        # words
        body.text(view, "light", "31", (-5.62, -0.13), 0.20, 0)
        body.text(view, "ink", "TERN", (-4.32, -0.33), 0.17, 0, slant=0.2)
        body.text(view, "ink", "RESCUE >", (-5.05, 0.44), 0.050)
        body.text(view, "ink", "CUT HERE", (-3.6, -0.62), 0.045)
        body.text(view, "red", "DANGER", (-2.12, 0.62), 0.075)
        body.text(view, "ink", "INTAKE", (-2.12, 0.51), 0.060)
        body.text(view, "ink", "PRESS VALVE 4", (-3.86, 0.40), 0.032)
        body.text(view, "ink", "GROUND", (-5.75, -0.18 - 0.42), 0.036)
        for k in range(5):                                              # small marks below the canopy
            body.spot(view, "light", (-4.1 + 0.11 * k, 0.12), 0.032)
            body.spot(view, "blue", (-4.1 + 0.11 * k, 0.12), 0.016)
        body.text(view, "ink", "K 4117 - 09", (4.75, 0.02), 0.075)
        body.text(view, "red", "HOT", (5.33, 0.35), 0.09)
    body.text("top", "light", "TERN", (0.0, -1.62), 0.085)
    body.text("top", "ink", "HOIST", (0.0, 1.85), 0.045)
    body.text("top", "ink", "AIR LOCK OFF", (0.0, 2.42), 0.030)
    for s in (1, -1):
        body.text("top", "light", "K-31", (s * 2.3, 4.64), 0.30, 0, 0.18)
        body.text("top", "ink", "NO STEP", (s * 2.30, 3.05), 0.075)
        body.text("top", "ink", "PURGE", (s * 2.30, 2.05), 0.055)
        body.text("top", "ink", "NO STEP", (s * 1.18, 2.4), 0.055, 90 * s)
        body.text("top", "ink", "LINE 2 - 40 BAR", (s * 0.80, 3.62), 0.030)
        body.text("top", "ink", "COOLANT", (s * 0.80, 1.44), 0.035)
        body.text("top", "red", "HOT", (s * 2.02, 5.34), 0.10)
        body.text("top", "red", "HOT", (s * 2.62, 5.34), 0.10)
        body.line("top", "ink", [(s * 1.92, -0.52), (s * 1.92, 1.1)], 0.02)
    # --- wings
    for s in (1, -1):
        wing.area("top", "blue", [(s * 4.52, 0.8), (s * 7.3, 3.0), (s * 7.3, 7.0), (s * 5.62, 7.0), (s * 5.62, 3.22), (s * 4.52, 2.35)])
        wing.area("top", "orange", [(s * 5.50, 3.12), (s * 5.62, 3.22), (s * 5.62, 7.0), (s * 5.50, 7.0)])
        wing.area("top", "graphite", [(s * 3.0, 4.72), (s * 4.52, 4.92), (s * 4.52, 7), (s * 3.0, 7)], 0)
        wing.area("bottom", "blue", [(s * 5.62, 0.8), (s * 7.3, 3.0), (s * 7.3, 7.0), (s * 5.62, 7.0)])
        wing.area("top", "bare", [(s * 3.0, -1.6), (s * 3.0, -0.80), (s * 4.55, 1.40), (s * 6.92, 3.66), (s * 7.1, 3.0), (s * 4.55, 0.7)])
        wing.area("bottom", "bare", [(s * 3.0, -1.6), (s * 3.0, -0.80), (s * 4.55, 1.40), (s * 6.92, 3.66), (s * 7.1, 3.0), (s * 4.55, 0.7)])
        wing.text("top", "ink", "NO STEP", (s * 5.03, 5.28), 0.085, -8 * s)
        wing.text("top", "ink", "NO STEP", (s * 3.9, 5.2), 0.085, -5 * s)
        wing.text("top", "light", "NO STEP", (s * 6.2, 5.88), 0.075, -12 * s)
        wing.text("top", "ink", "RADIATOR - DO NOT COVER", (s * 3.93, 3.52), 0.040)
        wing.text("top", "ink", "FUEL CELL 2", (s * 5.05, 3.44), 0.040)
        wing.line("top", "ink", [(s * 3.46, 1.95), (s * 3.46, 3.45), (s * 4.36, 3.45)], 0.018)
        for k in range(9):                                              # hatching where nobody may stand
            b = 4.80 + 0.10 * k
            wing.line("top", "orange", [(s * 3.12, b), (s * 3.30, b + 0.10)], 0.035)
    wing.text("top", "ink", "31", (5.03, 4.42), 0.52, 0, 0.17)
    wing.text("top", "ink", "K", (-5.03, 4.42), 0.52, 0, 0.17)
    # --- fins: the side one looks at is drawn once for each side, so both have it
    for view in ("right", "left"):
        fin.area(view, "blue", [(2.0, 0.0), (9.0, 0.0), (9.0, 3.4), (2.0, 3.4)])
        fin.area(view, "light", [(2.0, 1.02), (9.0, 1.02), (9.0, 1.17), (2.0, 1.17)])
        fin.area(view, "orange", [(2.0, 1.20), (9.0, 1.20), (9.0, 1.25), (2.0, 1.25)])
        fin.area(view, "bare", [(2.75, 0.25), (3.05, 0.25), (6.62, 3.05), (6.2, 3.05)])
        fin.text(view, "light", "31", (6.30, 1.92), 0.62, 0, 0.17)
        fin.text(view, "light", "K 4117", (7.42, 1.45), 0.11)
        fin.text(view, "light", "NO PUSH", (7.62, 2.35), 0.05)
        fin.text(view, "ink", "LANTERN SQN", (5.35, 1.095), 0.075)
    # --- joints too fine for the shape, and lids
    c = 0
    for s in (1, -1):
        for corners in ((0.10, -1.35, 0.50, 1.35), (0.56, -1.33, 1.06, -0.26), (1.08, 1.4, 1.4, 4.1), (0.05, 6.2, 0.50, 7.3)):
            c += 1
            surface.split(body, "top", "joint", (min(s * corners[0], s * corners[2]), corners[1], max(s * corners[0], s * corners[2]), corners[3]), 100 + c, 0.25)
        for corners in ((1.55, -2.5, 3.1, -0.6), (1.5, 1.4, 3.2, 2.6), (1.5, 2.64, 3.2, 4.08), (1.5, 4.14, 3.2, 5.1)):
            c += 1
            surface.split(body, "top", "joint", (min(s * corners[0], s * corners[2]), corners[1], max(s * corners[0], s * corners[2]), corners[3]), 100 + c, 0.36)
        for corners in ((3.05, 0.0, 3.38, 4.7), (4.55, 2.9, 5.6, 4.9), (5.65, 3.2, 6.7, 5.3), (3.42, -0.2, 4.5, 1.0), (4.6, 5.0, 5.0, 6.0), (5.1, 5.2, 6.0, 6.2)):
            c += 1
            surface.split(wing, "top", "joint", (min(s * corners[0], s * corners[2]), corners[1], max(s * corners[0], s * corners[2]), corners[3]), 100 + c, 0.30)
        surface.split(wing, "bottom", "joint", (min(s * 3.1, s * 6.7), 0.5, max(s * 3.1, s * 6.7), 5.4), 150, 0.45)
        surface.split(body, "bottom", "joint", (min(s * 1.4, s * 3.1), -1.5, max(s * 1.4, s * 3.1), 5.5), 151, 0.5)
    surface.split(body, "bottom", "joint", (-0.65, -7.0, 0.65, 6.0), 152, 0.4)
    for view, seed in (("right", 160), ("left", 161)):
        for corners in ((-8.2, -0.45, -6.4, 0.2), (-6.3, -0.5, -4.2, 0.35), (-4.2, -0.62, -1.4, 0.5), (-1.3, -0.7, 5.0, 0.6)):
            seed += 10
            surface.split(body, view, "joint", corners, seed, 0.28)
        surface.split(fin, view, "joint", (3.4, 1.3, 8.2, 2.7), 210, 0.36)
    # --- where dirt comes from: every groove, every slit
    for d in (body, wing, fin):
        for line, wide in shapes.LINES:
            for (p, n), (q, _) in zip(line, line[1:]):
                view = ("top" if n[1] > 0 else "bottom") if abs(n[1]) > 0.5 else "side"
                for s in (1, -1):
                    if view == "side":
                        d.line("right" if s * n[0] > 0 else "left", "seam", [(p[2], p[1]), (q[2], q[1])], 0.02)
                    else:
                        d.line(view, "seam", [(s * p[0], p[2]), (s * q[0], q[2])], 0.02)
        for view in ("top", "bottom", "right", "left"):
            d.smear(view, "seam", "streak", 7, 1.3)
            d.smear(view, "vent", "smoke", 8, 2.2)
            chance = np.random.default_rng(31 + len(view))
            w, h = d.size(view)
            for _ in range(420):                                        # tiny strikes, scratches
                x, y = chance.random() * w, chance.random() * h
                r = (0.35 + 1.5 * chance.random() ** 3)
                d.pen(view, "strike").ellipse((x - r, y - r, x + r, y + r), fill=255)
            for _ in range(150):
                x, y, long, lean = chance.random() * w, chance.random() * h, 20 + 90 * chance.random() ** 2, chance.normal() * 0.25
                a = (x + long * lean, y + long) if view in ("top", "bottom") else (x + long, y + long * lean)
                d.pen(view, "scratch").line((x, y, *a), fill=int(90 + 160 * chance.random()), width=1)
    return body, wing, fin


BURNT = [((0.40, 0.10, -7.55), 0.34, 0.9), ((0.42, -0.42, -7.45), 0.34, 0.9), ((3.6, -0.45, -6.5), 0.55, 0.9), ((3.6, -0.45, -3.2), 0.5, 0.45), ((7.02, -0.7, 6.3), 0.42, 0.9), ((0.0, 0.1, 8.1), 0.9, 0.9), ((2.3, -0.1, 7.1), 2.0, 0.80)]


def painted(t, baked, names, log):
    """All pixels of a sheet: colour, roughness, metal, how open, normal."""
    normal, shape = t.of(t.spread(baked[0])) * 2 - 1, t.of(t.spread(baked[1]))
    wide, edge, near = shape[:, 0], np.clip(shape[:, 1] * 3.2, 0, 1), shape[:, 2]
    p, n = t.at, t.normal
    many = len(p)
    n1, n2, n3 = rough_noise(p * 2.2, 1, 4), rough_noise(p * 11, 5, 3), rough_noise(p * 34, 9, 2)
    flow = rough_noise(p * np.array((9, 9, 0.9), np.float32), 13, 3)
    paint = t.is_stuff("paint")
    fins, wings = t.is_part("fin", "fin cap"), t.is_part("wing", "humps", "wing tip") | (t.is_part("armour") & (np.abs(p[:, 0]) > 3.35))
    foot = t.is_part("foot")
    layer = {}
    for name in ("blue", "graphite", "orange", "light", "ink", "red", "bare", "joint", "streak", "smoke", "strike", "scratch"):
        body, wing, fin = (d.seen(t, name) for d in names)
        layer[name] = np.where(fins, fin, np.where(wings, wing, body))
    layer["joint"][foot | t.is_part("wing tip", "humps", "fin cap", "frames", "hoop", "collar", "gun house", "deck")] = 0
    bodywork = ~fins & ~wings
    for name in ("blue", "graphite", "orange", "light", "ink", "red"):
        layer[name][bodywork & t.is_part("frames", "hoop", "gun house", "deck", "foot", "lip")] = 0
    layer["graphite"][t.is_part("frames", "hoop", "collar")] = 1
    layer["graphite"][t.is_part("deck")] = 0.0
    grey = t.is_part("deck", "foot").astype(np.float32)
    dark_plates = (t.is_part("armour") & (np.abs(p[:, 0]) > 1.4)) | t.is_part("gun house", "ribs' plates")
    layer["graphite"] = np.maximum(layer["graphite"], dark_plates * 0.86)
    layer["blue"][t.is_part("wing tip")] = 0
    layer["blue"][t.is_part("pod") & (p[:, 2] > 5.16)] = 0
    # --- paint, plate by plate
    tone, other = t.share_per_plate(3), t.share_per_plate(4)
    tone2 = t.share_per_plate(5, t.island)
    colour = np.tile(np.array(WHITE, np.float32), (many, 1))
    colour = mix(colour, GREY, grey)
    colour = mix(colour, GREY, ((other > 0.84) & (grey == 0)).astype(np.float32) * 0.80)
    blue = np.array(BLUE, np.float32) * (0.85 + 0.35 * tone)[:, None]
    faded = step(0.35, 0.85, n1) * 0.34
    colour = mix(colour, mix(blue, (0.115, 0.155, 0.205), faded), layer["blue"])
    colour = mix(colour, GRAPHITE, layer["graphite"])
    colour = mix(colour, ORANGE, layer["orange"])
    colour *= ((0.76 + 0.32 * tone + 0.06 * tone2) * (0.90 + 0.20 * n1))[:, None]
    swapped = paint & (other < 0.035) & (layer["graphite"] < 0.5) & (layer["blue"] < 0.5)
    colour[swapped] = np.array((0.215, 0.205, 0.13), np.float32)        # a plate from the store, never painted
    letters = lambda k: layer[k] * (0.72 + 0.28 * step(0.36, 0.50, n2))
    colour = mix(colour, (0.55, 0.54, 0.49), letters("light"))
    colour = mix(colour, (0.030, 0.030, 0.034), letters("ink") * 0.9)
    colour = mix(colour, (0.42, 0.030, 0.015), letters("red"))
    rough = 0.40 + 0.12 * (tone - 0.5) + 0.10 * (n1 - 0.5) + 0.12 * layer["graphite"]
    metal = np.zeros(many, np.float32)
    # book-begin: worn-through
    # --- worn through: at edges, in front, where boots and tools were
    front = np.clip(-n[:, 2] - 0.25, 0, 1)
    want = edge * 1.25 + front * 0.22 + (n1 - 0.5) * 0.55 + (n2 - 0.5) * 0.75 + (n3 - 0.5) * 0.25 + 0.24 * step(0.05, 0.0, t.edge) - 0.57
    want += layer["scratch"] * 0.70 * step(0.42, 0.6, n1) + layer["strike"] * 0.9
    through = np.maximum(step(0.02, 0.10, want), step(0.5, 1, layer["bare"]) * 0.0)
    rim = step(-0.10, 0.0, want)
    # book-end: worn-through
    colour = mix(colour, colour * 1.12 + 0.012, step(0.25, 0.9, edge) * 0.5)
    colour = mix(colour, PRIMER, rim * 0.75)
    bare = np.maximum(through, step(0.4, 0.6, layer["bare"]) * (1 - 0.22 * step(0.62, 0.70, n2 * 0.6 + n1 * 0.4) * step(0.01, 0.05, t.edge)))
    colour = mix(colour, np.array(BARE) * 0.9, bare)
    rough = rough + (0.34 + 0.22 * (n2 - 0.3) - rough) * bare
    metal = metal + bare
    tail = t.is_part("fuselage", "spine") * step(7.1, 8.1, p[:, 2]) * bare
    colour = mix(colour, (0.30, 0.20, 0.13), tail * (0.35 + 0.5 * flow))
    # --- what is not painted
    for name, (c, r, m) in PLAIN.items():
        which = t.is_stuff(name)
        if name == "paint" or not which.any():
            continue
        colour[which] = np.array(c, np.float32) * (0.82 + 0.36 * n2[which])[:, None]
        rough[which], metal[which] = r + 0.16 * (n1[which] - 0.5), m
        if m < 0.5 and name not in ("visor", "seat", "gap"):
            w = np.where(which, step(0.05, 0.14, edge * 0.8 + (n2 - 0.5) * 0.9 - 0.52), 0)
            colour, rough, metal = mix(colour, np.array(BARE) * 0.7, w), rough + (0.38 - rough) * w, metal + (1 - metal) * w
    mouth = t.is_part("pod") & t.is_stuff("duct")                       # intakes are white inside, and sooty farther in
    deep = step(-1.9, -1.0, p[:, 2])
    colour[mouth] = (np.array((0.44, 0.44, 0.42), np.float32) * (1 - 0.55 * deep * (0.5 + n1))[:, None])[mouth]
    rough[mouth], metal[mouth] = 0.42, 0
    helmet = t.is_stuff("helmet")
    colour[helmet & (np.abs(p[:, 0]) < 0.028)] = np.array(BLUE, np.float32)
    # --- heat: steel turns straw, then violet and blue, and the last hand's breadth is soot
    petals = t.is_part("petals", "throat", "ribs") & t.is_stuff("heat", "steel", "duct")
    if petals.any():
        z = np.clip((p[:, 2] - 5.6) / 3.0 + (n1 - 0.5) * 0.10 + (tone2 - 0.5) * 0.05, 0, 1)
        stops = np.array((0, 0.30, 0.50, 0.62, 0.72, 0.82, 0.93, 1.0))
        ramp = np.array(((0.36, 0.345, 0.32), (0.38, 0.33, 0.26), (0.42, 0.27, 0.13), (0.30, 0.13, 0.12), (0.13, 0.10, 0.22), (0.12, 0.16, 0.24), (0.12, 0.115, 0.115), (0.045, 0.042, 0.042)))
        burnt = np.stack([np.interp(z, stops, ramp[:, k]) for k in range(3)], 1).astype(np.float32) * (1.05 + 0.5 * n2)[:, None]
        outside = petals & ~t.is_part("throat")
        colour[outside], rough[outside], metal[outside] = burnt[outside], (0.33 + 0.25 * step(0.85, 1, z) + 0.12 * (n1 - 0.5))[outside], 1.0
        inside = t.is_part("throat")
        colour[inside] = (np.array((0.17, 0.155, 0.145), np.float32) * (0.7 + 0.6 * n2)[:, None])[inside]
    # --- dirt: in corners, behind joints, in patches
    hidden = step(0.25, 0.95, 1 - near) * 0.75 + step(0.35, 1.0, 1 - wide) * 0.30
    close = step(0.030, 0.0, t.edge) * step(0.35, 0.7, n1) * 0.55 * paint
    patches = step(0.50, 0.80, n1) * step(0.35, 0.65, flow) * 0.26
    under = np.clip(-n[:, 1], 0, 1) * 0.10
    dirt = np.clip(0.03 + hidden + close + patches + under + layer["streak"] * (0.65 + 0.75 * n1) + layer["smoke"] * 0.9, 0, 0.92) * np.where(t.is_stuff("visor", "helmet"), 0.15, 1.0)
    dirt = dirt * (0.70 + 0.6 * n2)
    colour = mix(colour, DIRT, np.clip(dirt, 0, 0.9))
    rough = rough + 0.26 * dirt
    metal = metal * (1 - 0.75 * np.clip(dirt * 1.2, 0, 1))
    # --- soot around small nozzles, muzzles and the tail
    soot = np.zeros(many, np.float32)
    x = np.stack((np.abs(p[:, 0]), p[:, 1], p[:, 2]), 1)
    for at, r, strong in BURNT:
        d = x - np.array(at, np.float32)
        d[:, 2] = np.where(d[:, 2] > 0, d[:, 2] * 0.45, d[:, 2])       # carried backwards
        soot = np.maximum(soot, strong * np.exp(-(np.linalg.norm(d, axis=1) / r) ** 2 * 1.4) * (0.55 + 0.9 * flow))
    soot *= np.where(t.is_part("petals", "throat"), 0.15, 1)
    soot = np.clip(soot * (0.7 + 0.6 * n2), 0, 0.93)
    colour = mix(colour, SOOT, soot)
    rough, metal = rough + 0.3 * soot, metal * (1 - 0.8 * soot)
    # --- height: fine joints, heads of rivets, dents, the step of worn paint
    heads = rivets(t, paint & (t.share_per_plate(6) < 0.55) & ~t.is_part("frames", "hoop", "humps", "wing tip"))
    joint = layer["joint"] * paint * step(0.03, 0.05, t.edge)
    colour = mix(colour, np.array(DIRT) * 0.45, joint * 0.80)
    colour = mix(colour, colour * 0.55, heads * 0.8)
    rough = rough + 0.2 * joint
    height = -0.0042 * joint + 0.0016 * heads - 0.0011 * bare * paint * step(0.0, 0.3, through) + 0.0042 * noise(p * 1.9, 77) + 0.0010 * noise(p * 5.3, 78)
    height -= 0.003 * layer["strike"] * paint
    sx, sy = t.slopes(height.astype(np.float32))
    up = np.maximum(normal[:, 2], 0.2)
    lean = np.stack((normal[:, 0] / up - np.clip(sx, -1, 1), normal[:, 1] / up - np.clip(sy, -1, 1), np.ones(many, np.float32)), 1)
    unlit = np.linalg.norm(normal, axis=1) < 0.3                       # the rim, where nothing was baked
    lean[unlit] = (0, 0, 1)
    lean /= np.linalg.norm(lean, axis=1)[:, None]
    ao = np.where(unlit, 1, np.clip(0.25 + 0.75 * wide, 0, 1) * (0.4 + 0.6 * near))
    log(f"painted {many / 1e6:.1f} million pixels")
    return colour, np.clip(rough, 0.06, 0.95), np.clip(metal, 0, 1), ao, lean


def between_paints():
    """Colours on the way from one paint to another."""
    letters, ink = (0.50, 0.49, 0.445), (0.030, 0.030, 0.034)
    out = []
    for a, b in ((BLUE, letters), (BLUE, WHITE), (WHITE, ink), (ORANGE, WHITE), (ORANGE, BLUE), (GRAPHITE, WHITE)):
        for k in (0.2, 0.4, 0.6, 0.8):
            out.append(surface.srgb((np.array(a) + (np.array(b) - np.array(a)) * k) * 0.94))
    return out


def lights_picture(size=256):
    """Small pictures that glow, 4 x 4 of them: lamps, strips, screens, the bottom of an engine."""
    image = Image.new("RGB", (size, size), 0)
    pen, c = ImageDraw.Draw(image), size // 4
    flat = {(0, 0): (255, 18, 10), (1, 0): (20, 255, 70), (2, 0): (255, 240, 215), (3, 0): (105, 150, 130), (0, 1): (255, 120, 20)}
    for (i, j), colour in flat.items():
        pen.rectangle((i * c, j * c, i * c + c - 1, j * c + c - 1), fill=colour)
    amber, cyan, dim = (255, 150, 40), (90, 220, 255), (40, 70, 80)
    rng = np.random.default_rng(9)
    for k in range(3):                                                  # screens
        x, y = (k + 1) * c, c
        pen.rectangle((x, y, x + c - 1, y + c - 1), fill=(2, 8, 12))
        if k == 0:
            for r in (26, 17, 8):
                pen.ellipse((x + 32 - r, y + 32 - r, x + 32 + r, y + 32 + r), outline=cyan if r == 26 else dim)
            pen.line((x + 6, y + 32, x + 58, y + 32), fill=dim), pen.line((x + 32, y + 6, x + 32, y + 58), fill=dim)
            for _ in range(5):
                a, b = rng.integers(14, 50, 2)
                pen.rectangle((x + a, y + b, x + a + 2, y + b + 2), fill=amber)
        elif k == 1:
            for r in range(9):
                pen.rectangle((x + 5, y + 5 + 6 * r, x + 5 + int(rng.integers(12, 50)), y + 7 + 6 * r), fill=amber if r % 4 == 1 else cyan)
        else:
            for r in range(6):
                h = int(rng.integers(12, 44))
                pen.rectangle((x + 6 + 9 * r, y + 56 - h, x + 11 + 9 * r, y + 56), fill=cyan if r != 3 else amber)
            pen.line((x + 4, y + 58, x + 60, y + 58), fill=dim)
    # the engine's bottom, 2 x 2 cells: a grid of burners, brightest in the middle
    y, x = np.mgrid[0:2 * c, 0:2 * c]
    r = np.hypot(x - c + 0.5, y - c + 0.5) / c
    a = np.arctan2(y - c + 0.5, x - c + 0.5)
    cells = 0.5 + 0.5 * np.cos(r * 38) * np.cos(a * 16)
    glow = np.clip((1.05 - 0.62 * r) * (0.52 + 0.48 * cells), 0, 1)
    full = np.asarray(image).copy()
    full[2 * c:4 * c, 0:2 * c] = (np.stack((glow ** 1.6, glow ** 1.12, glow ** 0.95), -1) * 255).astype(np.uint8)
    return Image.fromarray(full)


def place_lights(ship):
    """Which small picture each lamp shows, by where it is."""
    a = ship.a
    c = 0.25
    for sheet in (3, 4):
        which = np.flatnonzero(a["sheet"] == sheet)
        at = a["at"][which]
        middle = at.mean(axis=1)
        name = np.array(ship.names)[a["part"][which]]
        uv = np.zeros((len(which), 3, 2))
        for k in range(len(which)):
            m, part = middle[k], name[k]
            if sheet == 3:                                              # 2.3, -0.1 is the middle of the engine
                d = at[k][:, :2] - np.array((2.3 if m[0] > 0 else -2.3, -0.1))
                uv[k] = np.array((0.25, 0.25)) + d / 0.62 * 0.235
                continue
            if part == "cockpit" and m[1] > 1.2:
                uv[k] = np.array((2.3 * c, 1 - 0.7 * c)) + np.array(((0, 0), (0.3, 0), (0, 0.3))) * c
                continue
            if part == "cockpit":
                box = 1 if abs(m[0]) < 0.14 else 2 if m[0] > 0 else 3
                if m[2] > -4.8:
                    box = 2 if m[0] > 0 else 3
                lo = {1: (-0.13, 0.37), 2: (0.19, 0.385), 3: (-0.39, 0.385)}[box]
                size = (0.26, 0.20) if box == 1 else (0.20, 0.17)
                q = (at[k][:, :2] - np.array(lo)) / np.array(size) if m[2] <= -4.8 else (at[k][:, [0, 2]] - np.array((0.395 if m[0] > 0 else -0.525, -4.68))) / np.array((0.13, 0.26))
                uv[k] = np.array((box * c, 0.5)) + np.clip(q, 0.02, 0.98) * c
                continue
            cell = (1, 0) if part == "tip lamp" and m[0] > 0 else (0, 0) if part == "tip lamp" else (2, 0) if part == "tail lamp" else (3, 0) if part == "strip lamps" else (0, 0) if part == "beacon above" else (0, 1)
            uv[k] = np.array(((cell[0] + 0.3) * c, 1 - (cell[1] + 0.7) * c)) + np.array(((0, 0), (0.3, 0), (0, 0.3))) * c
        a["uv"][which] = uv


def split_lamps(ship):
    """Lamps at the wing tips differ from side to side, so each side has its own."""
    a = ship.a
    own = a["shared"] & (a["sheet"] == 4)
    ship.a = ship.with_mirror(a, own)
    ship.a["shared"][np.flatnonzero(own)] = False


def finish(ship, out, size, log):
    os.makedirs(out, exist_ok=True)
    split_lamps(ship)
    surface.charts(ship, size, log)
    baked = surface.bake(ship, size, 16, log)
    paints = drawings()
    log("drawn")
    files, total = [], 0
    for sheet, name in ((0, "hull"), (1, "frame")):
        t = Texels(ship, sheet, size)
        log(f"pixels of sheet {sheet} found")
        colour, rough, metal, ao, lean = painted(t, baked[sheet], paints, log)
        base = t.picture(surface.srgb(colour), np.full(3, 0.35, np.float32))
        orm = t.picture(np.stack((ao, rough, metal), 1), np.array((1, 0.5, 0), np.float32))
        normal = t.picture(lean * 0.5 + 0.5, np.array((0.5, 0.5, 1), np.float32))
        if sheet == 1:
            c, r, m = surface.strip_picture(size)
            k = c.shape[0]
            base[:k], normal[:k] = surface.srgb(c), (0.5, 0.5, 1)
            orm[:k] = np.stack((np.ones_like(r), r, m), -1)
        for kind, picture, levels, how in (("base", base, 256, "table"), ("orm", orm, 176, "table"), ("normal", normal, 63, "normal")):
            files.append(f"{name}_{kind}.png")
            bytes_ = surface.save(out, files[-1], picture, levels, how, between_paints() if kind == "base" else ())
            total += bytes_
            log(f"{files[-1]}: {bytes_ / 1e6:.2f} MB")
    lights_picture().save(os.path.join(out, "lights.png"), optimize=True)
    files.append("lights.png")
    place_lights(ship)
    ship.twins()

    def sheet(name, first):
        return {"name": name, "pbrMetallicRoughness": {"baseColorTexture": {"index": first}, "metallicRoughnessTexture": {"index": first + 1}}, "normalTexture": {"index": first + 2}, "occlusionTexture": {"index": first + 1}}

    def glows(name, strength, tint):
        return {"name": name, "pbrMetallicRoughness": {"baseColorFactor": [0.02, 0.02, 0.022, 1], "metallicFactor": 0, "roughnessFactor": 0.4}, "emissiveTexture": {"index": 6}, "emissiveFactor": tint,
                "extensions": {"KHR_materials_emissive_strength": {"emissiveStrength": strength}}}
    materials = [sheet("hull", 0), sheet("frame", 3),
                 {"name": "glass", "pbrMetallicRoughness": {"baseColorFactor": [0.62, 0.72, 0.72, 1], "metallicFactor": 0, "roughnessFactor": 0.04}, "doubleSided": True, "extensions": {"KHR_materials_transmission": {"transmissionFactor": 0.92}}},
                 glows("glow", 24, [0.16, 0.42, 1.0]), glows("light", 5, [1, 1, 1])]
    many, points = ship.write(out, materials, files)
    log(f"{many} triangles, {points} corners, pictures {total / 1e6:.1f} MB, the shape {os.path.getsize(os.path.join(out, ship.name + '.bin')) / 1e6:.1f} MB")
