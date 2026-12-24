#!/usr/bin/env python3
"""How light finds its way through a cloud: the numbers of light_through in src/base/shaders/clouds.slang.

    python3 tools/sky/cloud_light.py         fits them; needs numpy, two minutes on four cores

The truth: light that wanders by chance through an even layer of droplets, scattered as often as it likes and
never swallowed. Droplets send it forwards, with a mean cosine of 0.86. The shader cannot do that. It knows how much
cloud lies between a point and the sun and how much behind it, and adds up two things:
 - light that still remembers where it came from: a few terms, each for a cloud half as thick as the one before
   and spread wider (Wrenninge 2013);
 - light that has forgotten it and wanders. Of that there is the more, the closer the lit side is compared with the
   way out on the other side: a straight line from one side to the other (two-stream theory, Bohren 1987).
This program finds the numbers with which that comes closest, for thin and thick layers, a high and a low sun, seen
from below and from above. The first kind alone, whatever its numbers, stays more than 100 % off.
"""
import numpy as np

G = 0.86
THICK, SUNS = (2.0, 8.0, 30.0, 80.0), (0.9, 0.5, 0.2)
VIEWS = [(up, cosine, around) for up in (False, True) for cosine in (0.9, 0.4) for around in (0.0, 90.0, 180.0)]


def hg(g, c):
    return (1 - g * g) / (4 * np.pi * np.maximum(1 + g * g - 2 * g * c, 1e-6) ** 1.5)


def view_direction(up, cosine, around):
    """The way light travels to the eye. up: it leaves the layer at its upper side."""
    s, a = np.sqrt(1 - cosine * cosine), np.radians(around)
    return np.array([s * np.cos(a), s * np.sin(a), cosine if up else -cosine])


def by_chance(thick, sun, photons=60000, seed=1):
    """Light per unit of sunlight (on a surface facing the sun) towards each view. Depth 0 is the upper side."""
    random = np.random.default_rng(seed)
    d = np.tile([np.sqrt(1 - sun * sun), 0.0, -sun], (photons, 1))
    depth = np.zeros(photons)
    out = np.zeros(len(VIEWS))
    to_eye = [view_direction(*v) for v in VIEWS]
    for _ in range(4000):
        depth = depth - d[:, 2] * -np.log(1 - random.random(len(depth)))
        inside = (depth > 0) & (depth < thick)
        d, depth = d[inside], depth[inside]
        if len(depth) == 0:
            break
        for i, (up, cosine, _) in enumerate(VIEWS):
            way = depth if up else thick - depth
            out[i] += (hg(G, d @ to_eye[i]) * np.exp(-way / cosine)).sum() / cosine
        u = random.random(len(depth))
        k = (1 - G * G) / (1 - G + 2 * G * u)
        c = np.clip((1 + G * G - k * k) / (2 * G), -1, 1)
        s, phi = np.sqrt(1 - c * c), 2 * np.pi * random.random(len(depth))
        side = np.cross(d, np.where(np.abs(d[:, 2:]) > 0.9, [[1.0, 0, 0]], [[0, 0, 1.0]]))
        side /= np.linalg.norm(side, axis=1, keepdims=True)
        d = d * c[:, None] + s[:, None] * (np.cos(phi)[:, None] * side + np.sin(phi)[:, None] * np.cross(d, side))
        d /= np.linalg.norm(d, axis=1, keepdims=True)
    return out * sun / photons


NAMES = ("weaker", "wider", "wanders", "slows", "rim", "begins")


def light_through(p, before, behind, cosine, sun, orders=3):
    weaker, wider, wanders, slows, rim, begins = p
    total, thickness, strength, g = 0.0, 1.0, 1.0, G
    for _ in range(orders):
        total = total + strength * np.exp(-thickness * before) * hg(g, cosine)
        thickness, strength, g = thickness * 0.5, strength * weaker, g * wider
    # The way is measured across the layer, not along the light: whoever wanders takes the short way out.
    whole, rest = (before + behind) * sun, behind * sun
    line = (slows * rest + rim) / (slows * whole + 2 * rim)
    return total + wanders * sun * line * (1 - np.exp(-begins * whole / sun)) / (4 * np.pi)


def as_the_shader(p, thick, sun):
    """The walk of look_through through the same layer."""
    out = []
    edge = np.linspace(0, 1, 401) ** 2
    for view in VIEWS:
        way_total = thick / view[1]
        way, length = way_total * (edge[1:] + edge[:-1]) / 2, way_total * np.diff(edge)
        depth = way * view[1] if view[0] else thick - way * view[1]
        cosine = view_direction(*view) @ np.array([np.sqrt(1 - sun * sun), 0.0, -sun])
        out.append((np.exp(-way) * light_through(p, depth / sun, (thick - depth) / sun, cosine, sun) * length).sum())
    return np.array(out)


def main():
    cases = [(t, s) for t in THICK for s in SUNS]
    truth = np.array([by_chance(*c) for c in cases])
    again = np.array([by_chance(*c, seed=2) for c in cases])
    noise = np.sqrt((np.log(again / truth) ** 2).mean() / 2)
    off = lambda p: np.log(np.array([as_the_shader(p, *c) for c in cases]) / truth)
    score = lambda p: np.sqrt((off(p) ** 2).mean()) if (np.array(p) > 0).all() and p[0] < 1 and p[1] < 1 else 9.0
    print(f"truth: {truth.size} views, {noise:.1%} of noise")
    guess = np.array([0.5, 0.7, 3.0, 0.1, 0.7, 0.2])
    # Downhill with a simplex (Nelder and Mead 1965).
    points = [guess] + [guess * (1 + 0.25 * np.eye(6)[i]) for i in range(6)]
    values = [score(p) for p in points]
    for _ in range(500):
        order = np.argsort(values)
        points, values = [points[i] for i in order], [values[i] for i in order]
        middle = np.mean(points[:-1], 0)
        for stretch in (2.0, 1.0, -0.5):
            new = middle + stretch * (middle - points[-1])
            value = score(new)
            if value < values[-2 if stretch == 1.0 else 0 if stretch == 2.0 else -1]:
                points[-1], values[-1] = new, value
                break
        else:
            points = [points[0]] + [(p + points[0]) / 2 for p in points[1:]]
            values = [score(p) for p in points]
    best = points[int(np.argmin(values))]
    print("fitted: " + ", ".join(f"{n} {x:.3f}" for n, x in zip(NAMES, best)) + f": {np.exp(min(values)) - 1:.0%} off")
    ratio = np.exp(off(best))
    for i, (t, s) in enumerate(cases):
        print(f"  thickness {t:4.0f}, sun {s}: from below {np.round(ratio[i, :6], 2)}, from above {np.round(ratio[i, 6:], 2)}; brightness below {truth[i, 0]:.3f}")


if __name__ == "__main__":
    main()
