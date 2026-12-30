"""The Sparrow's own paint on the fighter's hull: few large areas of colour with sharp borders, thin joints, lacquer that shows the lamps, and wear only where hands, boots and air are. Before, she had the
fighter's paint with twenty years of dirt over it ("It is much cleaner and realistic looking", Philipp about a picture of Elite, 2026-12-30: docs/superpowers/plans/2026-12-30-a-cleaner-look.md).
  VKPLAY_KEEP=<kept> blender ... --python tools/space/fighter.py -- <a folder for nothing>      once after a change to the fighter's shape, 5 minutes
  blender --background --factory-startup --python tools/space/paint_sparrow.py -- <kept> <out folder> [paint=0..3]      15 seconds
writes sparrow_hull_{base,orm,normal}.png and sparrow_frame_{...}.png. tools/space/kin.py puts them on the ship.
"""
import os
import pickle
import sys
import time

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import paint_fighter
import shapes
import surface
from surface import BARE, DIRT, PLAIN, PRIMER, SOOT, Texels, mix, noise, rivets, rough_noise, step

# Linear colours: most of her, the large areas, the thin line between them, letters on the light and on the strong colour.
PAINTS = [{"light": (0.56, 0.545, 0.50), "strong": (0.215, 0.030, 0.012), "line": (0.030, 0.031, 0.034)},           # bone and brick red
          {"light": (0.56, 0.545, 0.50), "strong": (0.012, 0.070, 0.062), "line": (0.56, 0.20, 0.02)},             # bone and deep green, an orange line
          {"light": (0.34, 0.355, 0.37), "strong": (0.52, 0.17, 0.012), "line": (0.028, 0.029, 0.032)},            # light grey and orange
          {"light": (0.050, 0.054, 0.060), "strong": (0.56, 0.40, 0.045), "line": (0.45, 0.45, 0.44)}]             # graphite and yellow
DARK, GAP = (0.034, 0.036, 0.040), (0.13, 0.13, 0.13)         # what lies in a groove gets little light anyway: as black as on the fighter it is a line of ink


def regions(p, n, fins, wings, pods):
    """How far inside a strong area a point lies, in metres; below 0: outside. Borders run at a slant across everything, as if they were one stroke."""
    x, y, z = np.abs(p[:, 0]), p[:, 1], p[:, 2]
    hull = np.minimum(np.minimum(0.10 + 0.030 * (z + 8.0) - y, z + 8.25), 5.4 - z)                # below a line that rises from the chin to the engines
    spine = np.minimum(np.minimum(y - 0.62, z - 1.9 + 0.9 * x), 6.1 - z)
    pod = np.minimum(z - 0.95 - 0.55 * y, 5.6 - z)                                                 # the rear half of each engine
    wing = np.minimum(x - 4.75 - 0.10 * (z - 3), 9.0 - x)
    fin = 2.62 - 0.10 * (z - 6) - y                                                                # all of it but the tip: the number stands on one colour
    return np.where(fins, fin, np.where(wings, wing, np.where(pods, pod, np.maximum(hull, spine))))


def painted(t, baked, names, colours, log):
    normal, shape = t.of(t.spread(baked[0])) * 2 - 1, t.of(t.spread(baked[1]))
    wide, edge, near = shape[:, 0], np.clip(shape[:, 1] * 3.2, 0, 1), shape[:, 2]
    p, n, many = t.at, t.normal, len(t.at)
    n1, n2, n3 = rough_noise(p * 1.4, 1, 3), rough_noise(p * 9, 5, 3), rough_noise(p * 34, 9, 2)
    paint = t.is_stuff("paint")
    fins, wings = t.is_part("fin", "fin cap"), t.is_part("wing", "humps", "wing tip") | (t.is_part("armour") & (np.abs(p[:, 0]) > 3.35))
    pods = ~fins & ~wings & (np.abs(p[:, 0]) > 1.36)
    layer = {}
    for name in ("graphite", "light", "ink", "red", "bare", "joint"):
        body, wing, fin = (d.seen(t, name) for d in names)
        layer[name] = np.where(fins, fin, np.where(wings, wing, body))
    layer["joint"][t.is_part("foot", "wing tip", "humps", "fin cap", "frames", "hoop", "collar", "gun house", "deck")] = 0
    for name in ("graphite", "light", "ink", "red"):
        layer[name][~fins & ~wings & t.is_part("frames", "hoop", "gun house", "deck", "foot", "lip")] = 0
    # Words only where they lie flat before the eye: thrown onto a slope they are smeared, and half of them ends at an edge.
    cut = ~fins & ~wings & (p[:, 2] > -2.75) & (p[:, 2] < -1.45) & (p[:, 1] > 0.38) & (p[:, 1] < 0.75)      # DANGER, INTAKE: an edge runs through them
    flat = ~cut & (fins | wings | (n[:, 1] > 0.86) | (np.abs(n[:, 0]) > 0.86))
    for name in ("light", "ink", "red"):
        layer[name] = layer[name] * flat
    dark = np.maximum(layer["graphite"], t.is_part("frames", "hoop", "collar", "gun house", "ribs' plates", "humps").astype(np.float32))
    inner = t.is_part("armour") & (np.abs(np.abs(p[:, 0]) - 2.3) < 0.61) & (p[:, 2] < 1.7) & (n[:, 1] < -0.3)     # the lids from inside: seen from far that they are open
    inner |= t.is_part("armour") & (np.abs(p[:, 0]) < 0.43) & (p[:, 1] < -0.8) & (n[:, 1] > 0.3)
    layer["joint"][inner] = 0

    # Large areas. A plate differs from its neighbour by a hair, as when it was sprayed on another day; more would be a patchwork.
    tone = t.share_per_plate(3)
    inside = regions(p, n, fins, wings, pods)
    strong = step(-0.004, 0.004, inside)
    line = step(0.062, 0.054, np.abs(inside + 0.060)) * step(0.01, 0.02, np.abs(inside + 0.060) * 0 + 1)
    colour = np.tile(np.array(colours["light"], np.float32), (many, 1))
    colour = mix(colour, colours["strong"], strong)
    colour = mix(colour, colours["line"], line * (1 - strong))
    colour = mix(colour, DARK, dark)
    colour[inner] = np.array((0.52, 0.13, 0.015), np.float32)
    colour *= (0.965 + 0.07 * tone)[:, None]
    on_strong = np.where((strong + dark)[:, None] > 0.5, np.array((0.62, 0.61, 0.57), np.float32), np.array((0.030, 0.030, 0.034), np.float32))
    # What is written on her: one colour, whichever is read best there.
    words = np.maximum(np.maximum(layer["light"], layer["ink"]), layer["red"]) * ~inner
    colour = colour + (on_strong - colour) * (words * 0.95)[:, None]
    rough = 0.20 + 0.05 * (n1 - 0.5) + 0.10 * dark + 0.03 * (tone - 0.5)
    metal = np.zeros(many, np.float32)

    # Worn at edges only, and most where the air meets her.
    front = np.clip(-n[:, 2] - 0.25, 0, 1)
    want = edge * (1.02 + 0.35 * front) + (n1 - 0.5) * 0.30 + (n2 - 0.5) * 0.55 + (n3 - 0.5) * 0.20 - 0.70
    bare = np.maximum(step(0.02, 0.08, want), step(0.4, 0.6, layer["bare"]))
    colour = mix(colour, PRIMER, step(-0.05, 0.0, want) * 0.6)
    colour = mix(colour, np.array(BARE) * 0.95, bare)
    rough, metal = rough + (0.30 + 0.12 * (n2 - 0.5) - rough) * bare, metal + bare

    for name, (c, r, m) in PLAIN.items():
        which = t.is_stuff(name)
        if name == "paint" or not which.any():
            continue
        colour[which] = np.array(GAP if name == "gap" else c, np.float32) * (0.92 + 0.16 * n2[which])[:, None]
        rough[which], metal[which] = r + 0.08 * (n1[which] - 0.5), m
    mouth = t.is_part("pod") & t.is_stuff("duct")
    colour[mouth] = np.array((0.46, 0.46, 0.44), np.float32) * (1 - 0.55 * step(-1.9, -1.0, p[mouth, 2]))[:, None]
    rough[mouth], metal[mouth] = 0.35, 0
    helmet = t.is_stuff("helmet")
    colour[helmet & (np.abs(p[:, 0]) < 0.028)] = np.array(colours["strong"], np.float32)
    petals = t.is_part("petals", "throat", "ribs") & t.is_stuff("heat", "steel", "duct")
    if petals.any():                                                    # steel that has been hot: straw, then blue, then soot at the very end
        z = np.clip((p[:, 2] - 5.6) / 3.0 + (n1 - 0.5) * 0.06, 0, 1)
        stops = np.array((0, 0.30, 0.55, 0.70, 0.82, 0.93, 1.0))
        ramp = np.array(((0.40, 0.39, 0.37), (0.42, 0.38, 0.31), (0.40, 0.29, 0.17), (0.20, 0.17, 0.18), (0.14, 0.17, 0.23), (0.12, 0.115, 0.115), (0.05, 0.047, 0.047)))
        burnt = np.stack([np.interp(z, stops, ramp[:, k]) for k in range(3)], 1).astype(np.float32) * (1.10 + 0.25 * n2)[:, None]
        outside, throat = petals & ~t.is_part("throat"), t.is_part("throat")
        colour[outside], rough[outside], metal[outside] = burnt[outside], (0.28 + 0.25 * step(0.85, 1, z))[outside], 1.0
        colour[throat] = np.array((0.17, 0.155, 0.145), np.float32)

    # Dirt: only where no cloth gets to, and soot behind what burns.
    dirt = np.clip(step(0.45, 1.0, 1 - near) * 0.55 + step(0.55, 1.0, 1 - wide) * 0.18, 0, 0.7) * np.where(t.is_stuff("visor", "helmet"), 0.1, 1.0)
    colour, rough, metal = mix(colour, DIRT, dirt), rough + 0.22 * dirt, metal * (1 - 0.7 * dirt)
    soot, x = np.zeros(many, np.float32), np.stack((np.abs(p[:, 0]), p[:, 1], p[:, 2]), 1)
    flow = rough_noise(p * np.array((9, 9, 0.9), np.float32), 13, 3)
    for at, r, much in paint_fighter.BURNT:
        d = x - np.array(at, np.float32)
        d[:, 2] = np.where(d[:, 2] > 0, d[:, 2] * 0.45, d[:, 2])
        soot = np.maximum(soot, much * np.exp(-(np.linalg.norm(d, axis=1) / (0.8 * r)) ** 2 * 1.4) * (0.5 + 0.7 * flow))
    soot = np.clip(soot * np.where(t.is_part("petals", "throat"), 0.15, 0.7), 0, 0.8)
    colour, rough, metal = mix(colour, SOOT, soot), rough + 0.3 * soot, metal * (1 - 0.8 * soot)

    # Height: thin joints and a few rows of rivets. No dents: a lacquered plate is flat, and a lamp in it shows every wave.
    heads = rivets(t, paint & (t.share_per_plate(6) < 0.30) & ~t.is_part("frames", "hoop", "humps", "wing tip"))
    joint = layer["joint"] * paint * step(0.03, 0.05, t.edge)
    colour = mix(colour, colour * 0.30, joint * 0.75)
    rough = rough + 0.15 * joint
    sx, sy = t.slopes((-0.0030 * joint + 0.0010 * heads).astype(np.float32))
    up = np.maximum(normal[:, 2], 0.2)
    lean = np.stack((normal[:, 0] / up - np.clip(sx, -1, 1), normal[:, 1] / up - np.clip(sy, -1, 1), np.ones(many, np.float32)), 1)
    unlit = np.linalg.norm(normal, axis=1) < 0.3
    lean[unlit] = (0, 0, 1)
    lean /= np.linalg.norm(lean, axis=1)[:, None]
    ao = np.where(unlit, 1, np.clip(0.35 + 0.65 * wide, 0, 1) * (0.5 + 0.5 * near))
    log(f"painted {many / 1e6:.1f} million pixels")
    return colour, np.clip(rough, 0.06, 0.95), np.clip(metal, 0, 1), ao, lean


def main():
    words = sys.argv[sys.argv.index("--") + 1:]
    wish, began = dict(w.split("=", 1) for w in words[2:]), time.time()
    log = lambda what: print(f"[{time.time() - began:6.1f} s] {what}", flush=True)
    with open(words[0], "rb") as f:
        kept = pickle.load(f)
    shapes.LINES[:] = kept["lines"]
    surface.PLAIN["gap"] = (GAP, 0.7, 0.0)
    names, colours = paint_fighter.drawings(), PAINTS[int(wish.get("paint", 0))]
    log("drawn")
    size = kept["size"]
    os.makedirs(words[1], exist_ok=True)
    for sheet, name in ((0, "sparrow_hull"), (1, "sparrow_frame")):
        t = Texels.__new__(Texels)
        t.__dict__.update(kept["sheets"][sheet])
        colour, rough, metal, ao, lean = painted(t, kept["baked"][sheet], names, colours, log)
        base = t.picture(surface.srgb(colour), np.full(3, 0.35, np.float32))
        orm = t.picture(np.stack((ao, rough, metal), 1), np.array((1, 0.5, 0), np.float32))
        normal = t.picture(lean * 0.5 + 0.5, np.array((0.5, 0.5, 1), np.float32))
        if sheet == 1:
            c, r, m = surface.strip_picture(size)
            k = c.shape[0]
            base[:k], normal[:k] = surface.srgb(c), (0.5, 0.5, 1)
            orm[:k] = np.stack((np.ones_like(r), r, m), -1)
        light, strong = np.array(colours["light"]), np.array(colours["strong"])
        between = [surface.srgb(a + (b - a) * k) for a, b in ((light, strong), (light, np.array(colours["line"])), (strong, np.array(colours["line"]))) for k in (0, 0.25, 0.5, 0.75, 1)]
        for kind, picture, levels, how in (("base", base, 256, "table"), ("orm", orm, 176, "table"), ("normal", normal, 63, "normal")):
            log(f"{name}_{kind}: {surface.save(words[1], f'{name}_{kind}.png', picture, levels, how, between if kind == 'base' else ()) / 1e6:.2f} MB")


main()
