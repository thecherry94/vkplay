"""Draws the diagrams of the book whose geometry follows from a formula.

    python tools/book/make_diagrams.py          writes docs/book/diagrams/*.svg

Nothing here is placed by eye that could be calculated: curves are the
formulas of the shaders, reflections leave at the angle they arrived, and the
example point of the coordinate spaces goes through the real matrices. The
numbers a caption or a chapter quotes are printed at the end. A test compares
the committed files with this script's output.

Diagrams that only arrange words may be written by hand; the rules for both
are in docs/book/README.md.
"""
import json
import math
import random
import re
from pathlib import Path

import reservoirs

WIDTH = 440
FACTS = {}          # name -> value, for the text of the book


# ---- Drawing -------------------------------------------------------------------

def num(value):
    text = f"{value:.1f}"
    return text[:-2] if text.endswith(".0") else text


def polar(degrees, length=1.0):
    """A direction in the picture: 0 is straight up, positive to the right."""
    a = math.radians(degrees)
    return math.sin(a) * length, -math.cos(a) * length


class Drawing:
    def __init__(self, height):
        self.height = height
        self.rows = []

    def add(self, markup):
        self.rows.append(markup)

    def path(self, points, kind="line", closed=False, **more):
        data = "M" + "L".join(f"{num(x)} {num(y)}" for x, y in points) + ("Z" if closed else "")
        extra = "".join(f' {k.replace("_", "-")}="{v}"' for k, v in more.items())
        self.add(f'<path class="{kind}" d="{data}"{extra}/>')

    def line(self, x1, y1, x2, y2, kind="line"):
        self.path([(x1, y1), (x2, y2)], kind)

    def arrow(self, x1, y1, x2, y2, color="", kind="line", head=9):
        length = math.hypot(x2 - x1, y2 - y1)
        ux, uy = (x2 - x1) / length, (y2 - y1) / length
        bx, by = x2 - ux * head, y2 - uy * head
        side = head * 0.42
        self.line(x1, y1, bx, by, f"{kind} {color}".strip())
        self.path([(x2, y2), (bx - uy * side, by + ux * side), (bx + uy * side, by - ux * side)],
                  f"solid {color}".strip(), True)

    def box(self, x, y, w, h, kind="line", round_=0, **more):
        extra = "".join(f' {k.replace("_", "-")}="{v}"' for k, v in more.items())
        corner = f' rx="{round_}"' if round_ else ""
        self.add(f'<rect class="{kind}" x="{num(x)}" y="{num(y)}" width="{num(w)}" height="{num(h)}"{corner}{extra}/>')

    def dot(self, x, y, r=4, kind="solid"):
        self.add(f'<circle class="{kind}" cx="{num(x)}" cy="{num(y)}" r="{num(r)}"/>')

    def text(self, x, y, words, kind=""):
        words = words.replace("&", "&amp;").replace("<", "&lt;")
        name = f' class="{kind}"' if kind else ""
        self.add(f'<text{name} x="{num(x)}" y="{num(y)}">{words}</text>')

    def arc(self, cx, cy, r, start, end, kind="line thin"):
        steps = max(2, int(abs(end - start) / 3))
        self.path([(cx + polar(start + (end - start) * i / steps, r)[0],
                    cy + polar(start + (end - start) * i / steps, r)[1]) for i in range(steps + 1)], kind)

    def svg(self):
        return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {WIDTH} {self.height}">\n' +
                "\n".join(self.rows) + "\n</svg>\n")


def srgb(linear):
    """0 to 1, linear light, to the stored 8-bit value."""
    v = 12.92 * linear if linear <= 0.0031308 else 1.055 * linear ** (1 / 2.4) - 0.055
    return round(255 * v)


# ---- The formulas of src/base/shaders/pbr.slang ------------------------------------

def alpha_of(roughness):
    return max(roughness, 0.045) ** 2


def d_ggx(cos_nh, alpha):
    a2 = alpha * alpha
    return a2 / (math.pi * (cos_nh * cos_nh * (a2 - 1) + 1) ** 2)


def v_smith(nv, nl, alpha):
    a2 = alpha * alpha
    return 0.5 / (nl * math.sqrt(nv * nv * (1 - a2) + a2) + nv * math.sqrt(nl * nl * (1 - a2) + a2))


def f_schlick(f0, cosine):
    return f0 + (1 - f0) * (1 - cosine) ** 5


def f_exact(index, cosine):
    """Fresnel's equations for light without polarisation entering from air."""
    t = math.sqrt(1 - (1 - cosine * cosine) / (index * index))
    s = (cosine - index * t) / (cosine + index * t)
    p = (t - index * cosine) / (t + index * cosine)
    return (s * s + p * p) / 2


def brdf_in_plane(light, view, roughness, base):
    """(diffuse, specular) of a non-metal; both angles in degrees from the normal, right is positive."""
    nl, nv = math.cos(math.radians(light)), math.cos(math.radians(view))
    half = (light + view) / 2
    a = alpha_of(roughness)
    specular = (f_schlick(0.04, math.cos(math.radians(view - half))) *
                d_ggx(math.cos(math.radians(half)), a) * v_smith(nv, nl, a))
    diffuse = base * (1 - f_schlick(0.04, nl)) * (1 - f_schlick(0.04, nv)) * 21 / (20 * math.pi * 0.96)
    return diffuse, specular


def program_map():
    """Which file calls which, from the command line to the picture (main.cpp, app.cpp). Files of the
    foundation are blue, those of a scene orange."""
    d = Drawing(540)
    high, gap = 44, 22

    def file(x, y, w, name, what, color="view"):
        d.box(x, y, w, high, "solid paper", 4), d.box(x, y, w, high, f"wash {color}", 4), d.box(x, y, w, high, f"line {color}", 4)
        d.text(x + w / 2, y + 18, name, "strong middle"), d.text(x + w / 2, y + 36, what, "small middle")

    y = lambda row: 2 + row * (high + gap)
    file(60, y(0), 320, "main.cpp", "reads the options, finds the scene", "quiet")
    d.arrow(220, y(0) + high, 220, y(1) - 2)
    file(60, y(1), 320, "app.cpp", "opens GPU and window, lets the scene load")
    top = y(2) - 4
    d.box(1, top, WIDTH - 2, y(8) + 8 - top, "line thin dash quiet", 6)
    d.text(220, top + 17, "in every frame", "small quiet middle")
    shift = 22                                      # below the frame's title
    row = lambda n: y(n) + shift
    d.arrow(150, y(1) + high, 116, row(2) - 2), d.arrow(290, y(1) + high, 324, row(2) - 2)
    file(12, row(2), 204, "presenter.cpp", "a window")
    file(224, row(2), 204, "headless.cpp", "no window")
    d.arrow(116, row(2) + high, 150, row(3) - 2), d.arrow(324, row(2) + high, 290, row(3) - 2)
    file(60, row(3), 320, "app.cpp, record_frame", "camera, image, panel; asks the scene to draw")
    d.arrow(220, row(3) + high, 220, row(4) - 2)
    file(12, row(4), 416, "triangle, shapes or model: _scene.cpp", "records what is to be drawn", "light")
    d.arrow(116, row(4) + high, 116, row(5) - 2, "quiet"), d.arrow(324, row(4) + high, 324, row(5) - 2, "quiet")
    file(12, row(5), 204, "src/base/*.cpp", "one module for each task")
    file(224, row(5), 204, "*.slang", "what the GPU calculates", "light")
    d.arrow(116, row(5) + high, 150, row(6) - 2), d.arrow(324, row(5) + high, 290, row(6) - 2)
    file(60, row(6), 320, "display_image.cpp", "the finished picture")
    d.arrow(150, row(6) + high, 116, row(7) - 2), d.arrow(290, row(6) + high, 324, row(7) - 2)
    file(12, row(7), 204, "presenter.cpp", "to the window")
    file(224, row(7), 204, "image_io.cpp", "into a file, after the last")
    return d


# ---- Part 0 ----------------------------------------------------------------------

def draw_call():
    """Above: how a command reaches the GPU. Below: what the GPU makes of it."""
    d = Drawing(296)
    d.text(0, 14, "CPU", "strong")
    d.text(312, 14, "GPU", "strong")
    d.box(0, 24, 84, 52, "line", 4)
    d.text(42, 47, "program", "middle")
    d.text(42, 65, "records", "small quiet middle")
    d.box(118, 24, 134, 78, "line view", 4)
    d.text(185, 43, "command buffer", "small middle")
    for row, words in enumerate(("set pipeline", "draw 3 corners")):
        d.box(126, 51 + 23 * row, 118, 20, "wash view", 2)
        d.text(185, 65 + 23 * row, words, "small middle")
    d.box(312, 24, 128, 52, "line", 4)
    d.text(376, 47, "queue", "middle")
    d.text(376, 65, "works in order", "small quiet middle")
    d.arrow(86, 50, 116, 50)
    d.arrow(254, 50, 310, 50)
    d.text(282, 41, "submit", "small quiet middle")

    # The triangle of triangle.slang on a small image. A pixel is covered if
    # its centre is inside.
    corners = [(0.0, -0.5), (0.5, 0.5), (-0.5, 0.5)]
    columns, rows, cell = 12, 12, 10
    top = 146
    def edge(a, b, p):
        return (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0])
    area = edge(*corners)
    covered = []
    for y in range(rows):
        for x in range(columns):
            p = ((x + 0.5) / columns * 2 - 1, (y + 0.5) / rows * 2 - 1)
            w = [edge(corners[1], corners[2], p) / area, edge(corners[2], corners[0], p) / area,
                 edge(corners[0], corners[1], p) / area]
            if min(w) >= 0:
                covered.append((x, y, w))
    FACTS["draw-call: pixels covered of 144"] = len(covered)
    names = (("vertex shader", "3 corners"), ("rasterizer", "covered pixels"), ("fragment shader", "a colour for each"))
    for n, (name, what) in enumerate(names):
        left = n * 160
        for i in range(columns + 1):
            d.line(left + i * cell, top, left + i * cell, top + rows * cell, "line thin faint")
        for i in range(rows + 1):
            d.line(left, top + i * cell, left + columns * cell, top + i * cell, "line thin faint")
        shape = [(left + (x + 1) / 2 * columns * cell, top + (y + 1) / 2 * rows * cell) for x, y in corners]
        if n:
            for x, y, w in covered:
                color = "#" + "".join(f"{srgb(c):02x}" for c in w)
                if n == 1:
                    d.box(left + x * cell, top + y * cell, cell, cell, "wash view")
                else:
                    d.box(left + x * cell, top + y * cell, cell, cell, "", fill=color)
        if n < 2:
            d.path(shape, "line" + (" thin" if n else ""), True)
        if n == 0:
            for i, (x, y) in enumerate(shape):
                d.dot(x, y, 4)
                d.text(x + (9 if i < 2 else -9), y + (4 if i == 0 else 14), str(i), "small" + ("" if i < 2 else " end"))
        d.text(left + 60, top - 10, name, "small strong middle")
        d.text(left + 60, top + rows * cell + 20, what, "small quiet middle")
        if n < 2:
            d.arrow(left + 126, top + 60, left + 154, top + 60)
    return d


def frame_timeline():
    """Two frames in flight. Only the fence rule is applied: a frame may be
    recorded when the GPU has finished the one two before it."""
    record, draw, refresh = 6.0, 15.0, 1000 / 60
    count = 4
    cpu, gpu, shown = [], [], []
    for k in range(count):
        start = cpu[k - 1][1] if k else 0.0
        if k >= 2:
            start = max(start, gpu[k - 2][1])
        cpu.append((start, start + record))
        begin = max(cpu[k][1], gpu[k - 1][1] if k else 0.0)
        gpu.append((begin, begin + draw))
        at = math.ceil(gpu[k][1] / refresh) * refresh
        if k:
            at = max(at, shown[k - 1] + refresh)
        shown.append(at)
    FACTS["frame-timeline: recorded, drawn, shown"] = [
        tuple(round(v, 1) for v in (*cpu[k], *gpu[k], shown[k])) for k in range(count)]
    end = 71.0
    d = Drawing(262)
    left, scale = 64, 370 / end
    x = lambda t: left + t * scale
    rows = {"CPU": 34, "GPU": 98, "display": 162}
    high = 34
    for n in range(5):
        at = x(n * refresh)
        d.line(at, 20, at, 204, "line thin dash quiet")
        d.text(at, 220, num(n * refresh), "small quiet middle")
    d.text(434, 238, "milliseconds; a dashed line is a refresh of the display", "small quiet end")
    for name, y in rows.items():
        d.text(0, y + 22, name)
    colors = ("view", "light")
    for k in range(count):
        color = colors[k % 2]
        for name, (a, b) in (("CPU", cpu[k]), ("GPU", gpu[k]), ("display", (shown[k], shown[k] + refresh))):
            if a >= end:
                continue
            b = min(b, end)
            d.box(x(a), rows[name], x(b) - x(a), high, f"solid paper")
            d.box(x(a), rows[name], x(b) - x(a), high, f"wash {color}")
            d.box(x(a), rows[name], x(b) - x(a), high, f"line {color}")
            d.text((x(a) + x(b)) / 2, rows[name] + 22, str(k), "middle strong " + color)
        d.arrow(x(cpu[k][1]) - 1, rows["CPU"] + high, x(max(gpu[k][0], cpu[k][1])) + (1 if k < 1 else 3), rows["GPU"], "quiet",
                "line thin", 7)
        if shown[k] < end:
            d.arrow(x(gpu[k][1]), rows["GPU"] + high, x(shown[k]) + 2, rows["display"], "quiet", "line thin", 7)
    # The CPU's wait for the fence of the frame two before.
    a, b = cpu[1][1], cpu[2][0]
    d.box(x(a) + 1, rows["CPU"], x(b) - x(a) - 2, high, "line thin dash quiet")
    d.text((x(a) + x(b)) / 2, rows["CPU"] + 21, "waits", "small quiet middle")
    d.box(64, 250, 12, 10, "wash view"), d.box(64, 250, 12, 10, "line view thin")
    d.text(82, 260, "frame slot 0", "small")
    d.box(186, 250, 12, 10, "wash light"), d.box(186, 250, 12, 10, "line light thin")
    d.text(204, 260, "frame slot 1", "small")
    return d


def barrier():
    """A triangle is drawn, then its picture is copied, then the next triangle: without a barrier and
    with two. Rules: a stage begins `lag` after the one before it, each stage has units of its own, and
    these take one command after the other. The times are invented."""
    stages = (("vertex shader", 3.0), ("fragment shader", 9.0), ("colour output", 9.0))
    lag, copying, out = 2.0, 8.0, 2.0      # out: caches written out, the image rearranged
    rows = [name for name, _ in stages] + ["copy"]
    end, left, high = 36.0, 112, 20
    d = Drawing(292)
    x = lambda t: left + t * (WIDTH - 2 - left) / end

    def bar(top, row, a, b, color, words, kind="wash"):
        y = top + row * (high + 5)
        d.box(x(a), y, x(b) - x(a), high, f"{kind} {color}"), d.box(x(a), y, x(b) - x(a), high, f"line thin {color}")
        d.text((x(a) + x(b)) / 2, y + 15, words, f"small strong middle {color}")

    def drawn(start, free, wait=0.0):
        """When each stage of a triangle begins and ends; `free`: when its units have done the one before."""
        times, a, b = [], start - lag, 0.0
        for row, (_, long) in enumerate(stages):
            a = max(a + lag, free[row], wait if row == 2 else 0.0)
            b = max(a + long, b + lag)
            times.append((a, b))
        return times

    first = drawn(0.0, (0.0, 0.0, 0.0))
    for top, title in ((26, "nothing between them"), (166, "a barrier before the copy, and one after it")):
        d.text(0, top - 11, title, "small strong")
        for row, name in enumerate(rows):
            d.text(0, top + row * (high + 5) + 15, name, "small quiet")
        for row, (a, b) in enumerate(first):
            bar(top, row, a, b, "view", "1")
        if top < 100:
            bar(top, 3, 1.0, 1.0 + copying, "view", "1")
            d.text(x(1.0 + copying) + 8, top + 3 * (high + 5) + 15, "copies what is not there yet", "small")
            continue
        done = first[2][1]
        copy = (done + out, done + out + copying)
        bar(top, 3, *copy, "view", "1")
        second = drawn(first[1][1], [b for _, b in first], copy[1] + out)
        for row, (a, b) in enumerate(second):
            bar(top, row, a, b, "light", "2")
        for a, b in ((done, copy[0]), (copy[1], copy[1] + out)):
            d.box(x(a), top + 2 * (high + 5) - 3, x(b) - x(a), 2 * high + 11, "solid quiet")
        FACTS["barrier: copy, second triangle"] = (copy, second)
    d.text(WIDTH - 2, 286, "time →", "small quiet end")
    return d


# ---- Part 1 ----------------------------------------------------------------------

def coordinate_spaces():
    """The top right front corner of the cube in the scene "shapes", seen
    from the start position, through the matrices of camera.cpp."""
    eye, pitch, near, fov = (0.0, 1.5, 4.0), math.radians(-12), 0.1, math.radians(60)
    width, height = 960, 540
    f = 1 / math.tan(fov / 2)

    def to_view(p):
        x, y, z = (a - b for a, b in zip(p, eye))
        return x, y * math.cos(-pitch) - z * math.sin(-pitch), y * math.sin(-pitch) + z * math.cos(-pitch)

    def to_clip(v):
        return v[0] * f * height / width, -v[1] * f, near, -v[2]

    def to_picture(p):
        c = to_clip(to_view(p))
        return c[0] / c[3], c[1] / c[3], c[2] / c[3]

    local = (0.5, 0.5, 0.5)
    world = (0.5, 1.0, 0.5)
    view = to_view(world)
    clip = to_clip(view)
    ndc = to_picture(world)
    pixel = ((ndc[0] + 1) / 2 * width, (ndc[1] + 1) / 2 * height)
    FACTS["spaces: view"] = [round(v, 3) for v in view]
    FACTS["spaces: clip"] = [round(v, 3) for v in clip]
    FACTS["spaces: divided"] = [round(v, 4) for v in ndc]
    FACTS["spaces: pixel"] = [round(v, 1) for v in pixel]

    d = Drawing(560)
    step = 114
    tag = 214

    def row(n, name, values, note, how=None):
        y = n * step
        d.text(tag, y + 24, name, "strong")
        d.text(tag, y + 46, values, "view")
        d.text(tag, y + 65, note, "small quiet")
        if how:
            d.arrow(tag + 6, y + 76, tag + 6, y + 110, "quiet")
            d.text(tag + 18, y + 98, how, "small")

    fmt = lambda values, digits=2: "(" + ", ".join(f"{v:.{digits}f}".replace("-", "−") for v in values) + ")"
    row(0, "object", fmt(local, 1), "from the cube’s own middle", "object matrix: put in its place")
    row(1, "world", fmt(world, 1), "metres, from the scene’s origin", "view matrix: from the camera")
    row(2, "view", fmt(view), "the camera looks along −z", "projection matrix: the lens")
    row(3, "clip", fmt(clip), "a fourth number w: the distance", "the GPU divides by w")
    row(4, "picture", fmt(ndc[:2]) + f", depth {ndc[2]:.3f}", f"of 960 × 540: pixel ({pixel[0]:.0f}, {pixel[1]:.0f})")

    # Object: the cube from the side, x to the right, y up.
    def mark(x, y):
        d.dot(x, y, 4.5, "solid view")
    cx, cy, s = 100, 52, 56
    d.box(cx - s / 2, cy - s / 2, s, s, "wash quiet"), d.box(cx - s / 2, cy - s / 2, s, s)
    d.arrow(cx, cy, cx + 58, cy, "quiet", "line thin", 7), d.arrow(cx, cy, cx, cy - 48, "quiet", "line thin", 7)
    d.text(cx + 62, cy + 5, "x", "small quiet slant"), d.text(cx + 6, cy - 40, "y", "small quiet slant")
    mark(cx + s / 2, cy - s / 2)

    # World and view: from the right side, so the camera looks to the left.
    side = [(0.5, 0.0), (0.5, 1.0), (-0.5, 1.0), (-0.5, 0.0)]           # (z, y)
    scale = 34
    def camera(at, angle):
        x, y = at
        c, s_ = math.cos(angle), math.sin(angle)
        turn = lambda px, py: (x + px * c + py * s_, y - px * s_ + py * c)
        d.path([turn(0, 0), turn(-13, -7), turn(-13, 7)], "solid light", True)
        d.path([turn(0, -5), turn(12, -5), turn(12, 5), turn(0, 5)], "solid light", True)
    ground = step + 82
    to = lambda z, y: (26 + (z + 0.5) * scale, ground - y * scale)
    d.line(2, ground, 196, ground, "line quiet")
    d.path([to(*p) for p in side], "wash quiet", True), d.path([to(*p) for p in side], "line", True)
    d.dot(*to(0, 0), 2.5), d.text(to(0, 0)[0], ground + 15, "origin", "small quiet middle")
    camera(to(eye[2], eye[1]), pitch * -1)
    mark(*to(world[2], world[1]))

    base = 2 * step + 52
    seen = lambda z, y: (174 + to_view((0, y, z))[2] * scale, base - to_view((0, y, z))[1] * scale)
    d.line(4, base, 174, base, "line thin dash light")
    d.path([seen(*p) for p in side], "wash quiet", True), d.path([seen(*p) for p in side], "line", True)
    d.path([seen(-0.8, 0), seen(4.3, 0)], "line quiet")
    camera((174, base), 0)
    mark(174 + view[2] * scale, base - view[1] * scale)
    d.text(180, base + 24, "origin", "small quiet middle")

    # Clip: the division, written out.
    y = 3 * step
    for n, (name, a, b) in enumerate((("x", clip[0], ndc[0]), ("y", clip[1], ndc[1]), ("depth", clip[2], ndc[2]))):
        sign = lambda v, k: f"{v:.{k}f}".replace("-", "−")
        d.text(4, y + 34 + 23 * n, name, "small slant")
        d.text(192, y + 34 + 23 * n, f"{sign(a, 2)} ÷ {sign(clip[3], 2)} = {sign(b, 3)}", "small end")

    # The picture, with all edges of the cube through the same matrices.
    top, w = 4 * step + 2, 176
    h = w * height / width
    put = lambda p: (4 + (to_picture(p)[0] + 1) / 2 * w, top + (to_picture(p)[1] + 1) / 2 * h)
    d.box(4, top, w, h)
    faces = {"front": [(-.5, 0, .5), (.5, 0, .5), (.5, 1, .5), (-.5, 1, .5)],
             "top": [(-.5, 1, .5), (.5, 1, .5), (.5, 1, -.5), (-.5, 1, -.5)]}
    for corners in faces.values():
        d.path([put(p) for p in corners], "wash quiet", True), d.path([put(p) for p in corners], "line", True)
    mark(*put(world))
    return d


def pinhole():
    d = Drawing(164)
    focal = 1 / math.tan(math.radians(30))
    scale, x0, y0 = 76, 34, 108
    x, y = (lambda v: x0 + v * scale), (lambda v: y0 - v * scale)
    d.line(x(0), y(0), 436, y(0), "line thin dash quiet")
    # The image plane, one unit high above the axis.
    d.line(x(focal), y(0), x(focal), y(1), "line view")
    d.line(x(focal) - 5, y(1), x(focal) + 5, y(1), "line view"), d.line(x(focal) - 5, y(0), x(focal) + 5, y(0), "line view")
    d.text(x(focal), y(1) - 9, "image", "view middle")
    for distance, color in ((2.5, "light"), (5.0, "normal")):
        on_plane = focal / distance
        d.line(x(0), y(0), x(distance), y(1), f"line thin {color}")
        d.line(x(distance), y(0), x(distance), y(1), f"line {color}")
        d.dot(x(distance), y(1), 4, f"solid {color}")
        d.dot(x(focal), y(on_plane), 4, f"solid {color}")
        d.text(x(distance) + (-4 if distance < 3 else 12), y(1) - 9, "1 m high", f"small {color}" + ("" if distance < 3 else " end"))
        d.text(x(distance), y(0) + 20, f"w = {distance:g}", f"middle {color}")
        d.text(x(focal) - 9, y(on_plane) - 5, f"{on_plane:.2f}", f"small end {color}")
        FACTS[f"pinhole: height on the image at w = {distance:g}"] = round(on_plane, 3)
    d.path([(x(0) + 6, y(0)), (x(0) - 12, y(0) - 9), (x(0) - 12, y(0) + 9)], "solid", True)
    d.text(x(0) - 14, y(0) + 28, "eye")
    d.text(x0 + 236, 156, "distance along the viewing direction", "small quiet middle")
    return d


def mipmaps():
    d = Drawing(352)
    # Above: an 8 x 8 picture and its averages.
    picture = ["########", "########", "##......", "######..", "######..", "##......", "##......", "##......"]
    level = [[1.0 if c == "#" else 0.0 for c in row] for row in picture]
    tile = 80
    for n in range(4):
        size = len(level)
        left, cell = n * (tile + 40), tile / size
        for y, row in enumerate(level):
            for x, value in enumerate(row):
                if value:
                    d.box(left + x * cell, 22 + y * cell, cell, cell, "solid", opacity=f"{value * 0.85:.3f}")
        d.box(left, 22, tile, tile, "line thin")
        d.text(left + tile / 2, 14, f"level {n}", "small strong middle")
        d.text(left + tile / 2, 120, f"{size} × {size}" if size > 1 else "1 texel", "small quiet middle")
        if n < 3:
            d.arrow(left + tile + 7, 62, left + tile + 34, 62, "quiet", "line thin", 7)
        level = [[(level[2 * y][2 * x] + level[2 * y][2 * x + 1] + level[2 * y + 1][2 * x] + level[2 * y + 1][2 * x + 1]) / 4
                  for x in range(size // 2)] for y in range(size // 2)]

    # Below: what one pixel of a 1280 x 720 picture covers on the floor of
    # "shapes" (64 texels per metre), 10 m away, seen from 1.5 m above.
    away, eye, texels = 10.0, 1.5, 64
    pixel = 2 * math.tan(math.radians(30)) / 720
    slant = math.hypot(away, eye)
    wide, long_ = slant * pixel * texels, slant * slant * pixel / eye * texels
    chosen = math.log2(long_)
    FACTS["mipmaps: footprint in texels (across, along), level"] = (round(wide, 2), round(long_, 2), round(chosen, 2))
    FACTS["mipmaps: footprint in mm"] = (round(wide / texels * 1000, 1), round(long_ / texels * 1000, 1))
    cell, top = 12, 176
    for n, name in enumerate(("one level for both directions", "samples along the strip")):
        left = n * 232
        d.text(left + 104, top - 16, name, "small strong middle")
        for i in range(17):
            d.line(left + 8 + i * cell, top, left + 8 + i * cell, top + 10 * cell, "line thin faint")
        for i in range(11):
            d.line(left + 8, top + i * cell, left + 200, top + i * cell, "line thin faint")
        cx, cy = left + 104, top + 5 * cell
        if n == 0:
            size = 2 ** round(chosen) * cell
            d.box(cx - size / 2, cy - size / 2, size, size, "wash light"), d.box(cx - size / 2, cy - size / 2, size, size, "line light")
        else:
            count = math.ceil(long_ / wide)
            FACTS["mipmaps: samples along the strip"] = count
            for i in range(count):
                x = cx + (i - (count - 1) / 2) * cell * long_ / count
                d.box(x - cell / 2, cy - cell / 2, cell, cell, "wash light"), d.box(x - cell / 2, cy - cell / 2, cell, cell, "line thin light")
        d.box(cx - long_ * cell / 2, cy - wide * cell / 2, long_ * cell, wide * cell, "line view")
    d.box(8, 316, 22, 11, "line view"), d.text(38, 326, "what one pixel covers: 1 texel wide, 7 long", "small")
    d.box(8, 336, 22, 11, "wash light"), d.box(8, 336, 22, 11, "line thin light")
    d.text(38, 346, "what is read and averaged for it", "small")
    return d


# ---- Part 2 ----------------------------------------------------------------------

def profile(slopes, width, left, base):
    """A chain of facets, equally wide, that starts and ends on the same height."""
    step = width / len(slopes)
    points = [(left, 0.0)]
    for s in slopes:
        points.append((points[-1][0] + step, points[-1][1] - step * math.tan(math.radians(s))))
    middle = (max(p[1] for p in points) + min(p[1] for p in points)) / 2
    return [(x, base + y - middle) for x, y in points]


def microfacets():
    d = Drawing(392)
    for n, (name, slopes) in enumerate((("smooth", (1.5, -2, 1, -1, 2, -1.5, 0.5, -0.5)),
                                        ("rough", (6, -17, -6, 14, -9, -8, 3, 17)))):
        left, base = n * 230, 104
        points = profile(slopes, 210, left, base)
        d.text(left + 105, 14, name, "strong middle")
        d.path(points + [(left + 210, base + 34), (left, base + 34)], "wash quiet", True)
        d.path(points)
        for i, s in enumerate(slopes):
            if i % 2 == 0:
                continue
            (ax, ay), (bx, by) = points[i], points[i + 1]
            mx, my = (ax + bx) / 2, (ay + by) / 2
            coming = polar(-45, 44)
            going = polar(45 - 2 * s, 58)                 # the facet's normal leans by -s
            d.line(mx + coming[0], my + coming[1], mx, my, "line thin light")
            d.arrow(mx, my, mx + going[0], my + going[1], "view", "line", 8)
    d.text(105, 158, "all go the same way", "small quiet middle")
    d.text(335, 158, "they spread out", "small quiet middle")

    # One facet: it sends l to v only if its own normal is halfway between.
    cx, cy, reach = 220, 344, 128
    light, view = -56, 24
    half = (light + view) / 2
    d.line(cx - 200, cy, cx + 200, cy, "line thin dash quiet")
    d.text(cx + 200, cy + 18, "the surface as a whole", "small quiet end")
    tilt = polar(half + 90, 62)
    d.line(cx - tilt[0], cy - tilt[1], cx + tilt[0], cy + tilt[1])
    d.text(cx - tilt[0] - 2, cy - tilt[1] + 20, "one facet", "small middle")
    for angle, name, color, length in ((light, "l", "light", reach), (half, "h", "", reach), (view, "v", "view", reach),
                                       (0, "n", "normal", reach)):
        x, y = polar(angle, length)
        if name == "l":
            d.arrow(cx + x, cy + y, cx, cy, color)
        else:
            d.arrow(cx, cy, cx + x, cy + y, color)
        lx, ly = polar(angle, length + 13)
        d.text(cx + lx, cy + ly + 5, name, f"slant strong middle {color}".strip())
    for a, b in ((light, half), (half, view)):
        d.arc(cx, cy, 46, a + 2, b - 2)
        mx, my = polar((a + b) / 2, 46)
        tx, ty = polar((a + b) / 2, 5)
        d.line(cx + mx - tx, cy + my - ty, cx + mx + tx, cy + my + ty, "line thin")
    d.text(cx - 150, cy - 84, "light", "small light end"), d.text(cx + 82, cy - 116, "viewer", "small view")
    return d


class Chart:
    """Axes with a grid. Curves are drawn in the chart's own units."""

    def __init__(self, drawing, left, top, width, height, x_range, y_range):
        self.d, self.left, self.top, self.w, self.h = drawing, left, top, width, height
        self.xr, self.yr = x_range, y_range

    def x(self, v):
        return self.left + (v - self.xr[0]) / (self.xr[1] - self.xr[0]) * self.w

    def y(self, v):
        return self.top + self.h - (v - self.yr[0]) / (self.yr[1] - self.yr[0]) * self.h

    def axes(self, x_ticks, y_ticks, x_text, y_text):
        for v in y_ticks:
            self.d.line(self.left, self.y(v), self.left + self.w, self.y(v), "line thin faint")
            self.d.text(self.left - 7, self.y(v) + 5, y_text(v), "small quiet end")
        for v in x_ticks:
            self.d.line(self.x(v), self.top + self.h, self.x(v), self.top + self.h + 5, "line thin quiet")
            self.d.text(self.x(v), self.top + self.h + 20, x_text(v), "small quiet middle")
        self.d.line(self.left, self.top + self.h, self.left + self.w, self.top + self.h, "line thin quiet")

    def curve(self, function, kind, steps=180):
        a, b = self.xr
        self.d.path([(self.x(v), self.y(function(v))) for v in (a + (b - a) * i / steps for i in range(steps + 1))], kind)


def ggx():
    d = Drawing(282)
    c = Chart(d, 46, 26, 384, 204, (0, 60), (0, 1))
    c.axes((0, 15, 30, 45, 60), (0, 0.25, 0.5, 0.75, 1), lambda v: f"{v}°", lambda v: f"{100 * v:.0f} %")
    peak = {r: d_ggx(1, alpha_of(r)) for r in (0.2, 0.4, 0.7)}
    for row, (roughness, color) in enumerate(((0.2, "view"), (0.4, "light"), (0.7, "normal"))):
        a = alpha_of(roughness)
        share = lambda v: d_ggx(math.cos(math.radians(v)), a) / peak[roughness]
        c.curve(share, f"line {color}")
        FACTS[f"ggx: roughness {roughness}: peak, angle of half the peak"] = (
            round(peak[roughness], 2), next(v / 100 for v in range(9000) if share(v / 100) < 0.5))
        d.line(218, 44 + 24 * row, 242, 44 + 24 * row, f"line {color}")
        d.text(250, 49 + 24 * row, f"roughness {roughness}, peak {peak[roughness]:.3g}", color)
    d.text(46, 14, "D, as a share of its peak", "small quiet")
    d.text(430, 272, "angle between the facet and the surface", "small quiet end")
    return d


def chosen_directions():
    """A piece of floor under an invented sky, seen from the side: twelve directions chosen evenly, and with
    the same twelve random numbers by brightness. The light is measured as the shader does it: light times
    cosine, divided by the chance per angle, and then the mean."""
    cells, width, count = 18, 10.0, 12
    sky = [1.0 + 0.5 * math.cos(math.radians(-85 + i * width)) for i in range(cells)]
    sky[13] = 40.0                                     # a sun, 40 to 50 degrees to the right
    whole = sum(sky)
    lit = lambda angle: sky[min(int((angle + 90) / width), cells - 1)] * math.cos(math.radians(angle))
    fine = [-90 + (i + 0.5) / 100 for i in range(18000)]
    right = sum(lit(a) for a in fine) / 100
    # The first dozen of random numbers that misses the sun when the directions are chosen evenly, as half of all do.
    seed, numbers, sun = 0, [0.75], (-90 + 13 * width, -90 + 14 * width)
    while any(sun[0] <= -90 + 180 * u < sun[1] for u in numbers):
        seed, state, numbers = seed + 1, seed + 1, []
        for _ in range(count):
            state = (state * 1103515245 + 12345) % 2 ** 31
            numbers.append(state / 2 ** 31)
    of_sun = sum(lit(a) for a in fine if sun[0] <= a < sun[1]) / 100 / right
    FACTS["chosen-directions: twelve chosen evenly miss the sun; they say then, and with one hit"] = (
        round((1 - 1 / cells) ** count, 3), round((1 - of_sun) * cells / (cells - 1), 3),
        round((1 - of_sun) * cells / (cells - 1) * (count - 1) / count + of_sun * cells / count, 3))

    def by_brightness(u):
        """The direction for a random number, and its chance per degree."""
        u *= whole
        for i, light in enumerate(sky):
            if u < light:
                return -90 + (i + u / light) * width, light / whole / width
            u -= light

    evenly = lambda u: (-90 + 180 * u, 1 / 180)
    d = Drawing(222)
    radius, floor = 74, 150
    for n, (name, choose) in enumerate((("chosen evenly", evenly), ("chosen by brightness", by_brightness))):
        cx = 108 + n * 224
        d.text(cx, 14, name, "small strong middle")
        d.box(cx - 100, floor, 200, 12, "wash quiet"), d.line(cx - 100, floor, cx + 100, floor)
        for i, light in enumerate(sky):
            a, b, out = -90 + i * width + 0.6, -90 + (i + 1) * width - 0.6, radius + 6 + light * 1.2
            corners = [polar(a, radius + 6), polar(a, out), polar(b, out), polar(b, radius + 6)]
            d.path([(cx + x, floor + y) for x, y in corners], "solid light", True)
        found = 0.0
        for u in numbers:
            angle, chance = choose(u)
            x, y = polar(angle, radius)
            d.arrow(cx, floor, cx + x, floor + y, "view", "line thin", 7)
            found += lit(angle) / chance / count
        d.dot(cx, floor, 3.5)
        d.text(cx, floor + 34, f"these twelve say {found / right * 100:.0f} %", "small middle")
        FACTS[f"chosen-directions: {name}, share of the right answer"] = round(found / right, 3)
        chances = [1 / 180 if n == 0 else sky[int((a + 90) / width)] / whole / width for a in fine]
        spread = math.sqrt(sum(lit(a) ** 2 / c for a, c in zip(fine, chances)) / 100 - right * right) / right
        FACTS[f"chosen-directions: {name}, noise of one sample"] = round(spread, 2)
        d.text(cx, floor + 54, f"noise of a single one: {spread:.1f}", "small quiet middle")
    return d


def two_ways():
    """The two ways to find light from the sky, on a matt and on a smooth surface: how likely each finds a
    direction (per solid angle; brdf_pdf in pbr_sample.slang, and the light's share for aiming), and the
    weights of the power heuristic (mis_weight in pathtrace.slang). A viewer 45 degrees to the left."""
    window, bright, sky = (5.0, 15.0), 100.0, 1.0       # degrees; a window a hundred times as bright as the rest
    size = 2 * math.pi * (1 - math.cos(math.radians(5)))       # of a round window 10 degrees across
    whole = sky * 2 * math.pi + (bright - sky) * size
    aimed = lambda a: (bright if window[0] <= a <= window[1] else sky) / whole

    def bounced(a, roughness, base, metal):
        nl, nv, alpha = math.cos(math.radians(a)), math.cos(math.radians(-45)), alpha_of(roughness)
        f0 = base if metal else 0.04
        mirrored, scattered = f_schlick(f0, nv), 0.0 if metal else base * (1 - f_schlick(0.04, nv))
        share = mirrored / (mirrored + scattered)
        g1 = 2 * nv / (nv + math.sqrt(alpha ** 2 + (1 - alpha ** 2) * nv * nv))
        facet = d_ggx(math.cos(math.radians((a - 45) / 2)), alpha) * g1 / (4 * nv)
        return share * facet + (1 - share) * nl / math.pi

    d = Drawing(344)
    d.text(34, 14, "how likely each way finds a direction, per solid angle", "small")
    low, high = -3, 2                                   # powers of ten
    for n, (name, surface) in enumerate((("matt wall", (0.9, 0.5, False)), ("smooth metal", (0.2, 0.9, True)))):
        left, wide = 34 + n * 212, 190
        chart = Chart(d, left, 48, wide, 130, (-90, 90), (low, high))
        d.text(left + wide / 2, 38, name, "small strong middle")
        for power in range(low, high + 1):
            d.line(left, chart.y(power), left + wide, chart.y(power), "line thin faint")
            if n == 0 and power % 2 == 0:
                d.text(left - 6, chart.y(power) + 5, {0: "1", 2: "100", -2: "0.01"}[power], "small quiet end")
        d.line(left, chart.y(low), left + wide, chart.y(low), "line thin quiet")
        steps = [-89.5 + i * 0.5 for i in range(359)]
        log = lambda v: max(low, min(high, math.log10(max(v, 1e-9))))
        d.path([(chart.x(a), chart.y(log(bounced(a, *surface)))) for a in steps], "line view")
        edge = [-90, window[0], window[0], window[1], window[1], 90]
        d.path([(chart.x(a), chart.y(log(v))) for a, v in zip(edge, [aimed(0)] * 2 + [aimed(10)] * 2 + [aimed(0)] * 2)], "line light")
        # The weights below: how much of a direction's light each way brings. Together 1.
        top, tall = 218, 56
        weight = lambda a: bounced(a, *surface) ** 2 / (bounced(a, *surface) ** 2 + aimed(a) ** 2)
        fine = sorted(steps + [window[0] - 0.01, window[0] + 0.01, window[1] - 0.01, window[1] + 0.01])
        border = [(chart.x(a), top + tall * (1 - weight(a))) for a in fine]
        d.path([(chart.x(-90), top)] + border + [(chart.x(90), top)], "wash light", True)
        d.path([(chart.x(-90), top + tall)] + border + [(chart.x(90), top + tall)], "wash view", True)
        d.path(border, "line thin")
        d.box(left, top, wide, tall, "line thin quiet")
        for a in (-45, 0, 45):
            d.line(chart.x(a), top + tall, chart.x(a), top + tall + 5, "line thin quiet")
            d.text(chart.x(a), top + tall + 20, f"{a}°".replace("-", "−"), "small quiet middle")
        FACTS[f"two-ways: {name}, weight of the bounce at the window, elsewhere (−30°), at 45°"] = tuple(round(weight(a), 3) for a in (10, -30, 45))
    d.text(34, 204, "how much each way counts, together 1", "small")
    d.box(34, 318, 14, 12, "wash light"), d.box(34, 318, 14, 12, "line light thin")
    d.text(54, 329, "aiming at the sky", "small")
    d.box(216, 318, 14, 12, "wash view"), d.box(216, 318, 14, 12, "line view thin")
    d.text(236, 329, "bouncing by the material", "small")
    return d


def film_noise():
    """The noise of one of our films by size and speed, and how well our two numbers hear each part of it."""
    # tools/films/spectrum.py: the passage of the court, our denoiser with DLSS at quality 1, two films with
    # different random numbers (2026-12-23). Per cent of the mean square.
    sizes = (2, 3, 4, 6, 8, 12, 16, 24, 32, 48, 64, 96, 128, 256)
    speeds = (0, 1, 2, 3, 5, 10, 20, 30)
    noise = ((2.01, 3.43, 9.51, 9.50, 14.24, 8.35, 8.41, 3.95, 3.65, 1.85, 1.31, 0.52, 0.80),
             (0.70, 1.03, 2.74, 2.59, 3.37, 1.93, 2.00, 0.90, 0.80, 0.37, 0.34, 0.10, 0.11),
             (0.35, 0.46, 1.14, 0.95, 1.17, 0.62, 0.53, 0.25, 0.19, 0.08, 0.06, 0.02, 0.03),
             (0.40, 0.40, 0.84, 0.66, 0.79, 0.41, 0.37, 0.16, 0.12, 0.05, 0.04, 0.02, 0.02),
             (0.47, 0.31, 0.49, 0.32, 0.34, 0.17, 0.14, 0.06, 0.05, 0.02, 0.01, 0.01, 0.01),
             (0.63, 0.25, 0.26, 0.13, 0.12, 0.05, 0.04, 0.02, 0.01, 0.01, 0.00, 0.00, 0.00),
             (0.74, 0.24, 0.20, 0.09, 0.07, 0.03, 0.02, 0.01, 0.01, 0.00, 0.00, 0.00, 0.00))
    shares = {"swim": (10.58, 13.98, 9.49, 14.10, 16.14, 17.72, 17.99), "seen": (75.41, 16.33, 4.68, 2.80, 0.73, 0.05, 0.00)}
    light, per_degree, broadest = 9.2, 2 * 0.6 * math.tan(math.radians(0.5)) * 1920 / 0.53, 0.5 / 1.5

    def swim(size, hertz):
        """Means of 8 x 8 pixels, and their change from frame to frame; the mean over all directions of the wave."""
        part = lambda v: 1 if v == 0 else math.sin(math.pi * v) / (math.pi * v)
        turned = [part(8 / size * math.cos(a)) * part(8 / size * math.sin(a)) for a in (math.pi / 2 * i / 24 for i in range(24))]
        return math.sqrt(sum(v * v for v in turned) / len(turned)) * 2 * math.sin(math.pi * hertz / 60)

    d = Drawing(474)
    left, cell, row = 58, 22, 20
    for top, name, words, hears in ((44, "swim", "what swim counts", swim),
                                    (268, "seen", "what an eye sees", lambda size, hertz: eye_sees(max(per_degree / size, broadest), hertz, light))):
        d.text(0, top - 30, words, "strong view")
        d.text(0, top - 8, "times a second", "small quiet")
        d.text(440, top - 8, "share of the number", "small quiet end")
        heard = [[hears(math.sqrt(a * b), (low + high) / 2) for a, b in zip(sizes, sizes[1:])] for low, high in zip(speeds, speeds[1:])]
        most = max(map(max, heard))
        for r, (low, high) in enumerate(zip(speeds, speeds[1:])):
            y = top + r * row
            d.text(left - 6, y + 15, f"{low}–{high}", "small quiet end")
            for i, value in enumerate(heard[r]):
                if value > 0.02 * most:
                    d.box(left + i * cell, y, cell, row, "solid view", opacity=f"{0.6 * value / most:.2f}")
                if noise[r][i] >= 0.05:
                    d.dot(left + (i + 0.5) * cell, y + row / 2, 2.5 * math.sqrt(noise[r][i]), "solid light")
            d.text(440, y + 15, f"{shares[name][r]:.0f} %", "small end")
        d.box(left, top, cell * 13, row * 7, "line thin quiet")
        for i in (0, 2, 4, 6, 8, 10, 12):
            d.text(left + i * cell, top + 7 * row + 17, str(sizes[i]), "small quiet middle")
    d.text(left + 13 * cell, 466, "pixels from one crest to the next", "small quiet end")
    FACTS["film-noise: per cent of swim and of seen from changes faster than 5 a second"] = tuple(round(sum(shares[n][4:])) for n in ("swim", "seen"))
    FACTS["film-noise: per cent of the noise, of swim and of seen from changes slower than 1 a second"] = (round(sum(noise[0])), *(round(shares[n][0]) for n in ("swim", "seen")))
    return d


def region_spread():
    """How often the z of a region has which value: noise alone, and the same with every
    region off by a little, half of them up and half down (compare.cpp)."""
    d = Drawing(250)
    c = Chart(d, 14, 34, 412, 160, (-5.4, 5.4), (0, 0.42))
    c.axes((-4, -2, 0, 2, 4), (), str, str)
    wrong, limit = 1.5, 4.35
    bell = lambda z: math.exp(-z * z / 2) / math.sqrt(2 * math.pi)
    c.curve(bell, "line view")
    c.curve(lambda z: (bell(z - wrong) + bell(z + wrong)) / 2, "line light")
    for side in (-1, 1):
        d.line(c.x(side * limit), 28, c.x(side * limit), c.top + c.h, "line thin dash")
        d.text(c.x(side * limit), 20, "limit", "small quiet middle")
    d.text(c.x(0.85), c.y(0.36), "noise alone,", "view")
    d.text(c.x(0.85), c.y(0.36) + 19, "spread 1", "view")
    d.text(c.x(2.1), c.y(0.21), f"all {wrong} off,", "light")
    d.text(c.x(2.1), c.y(0.21) + 19, f"spread {math.sqrt(1 + wrong ** 2):.1f}", "light")
    d.text(WIDTH - 14, 242, "difference of a region, in standard errors", "small quiet end")
    beyond = lambda z: math.erfc(z / math.sqrt(2)) / 2
    one = beyond(limit - wrong) + beyond(limit + wrong)
    FACTS["region-spread: chance that one of 64 such regions exceeds the limit"] = round(1 - (1 - one) ** 64, 3)
    return d


def hidden_facets():
    d = Drawing(236)
    slopes = (32, -38, 26, 34, -45, -20, 40, -30, 18, -30, 38, -28)
    points = profile(slopes, 440, 0, 156)
    height = lambda x: next(ay + (by - ay) * (x - ax) / (bx - ax)
                            for (ax, ay), (bx, by) in zip(points, points[1:]) if ax <= x <= bx)
    light, view = -66, 52                         # degrees from straight up
    def free(x, angle):
        dx, dy = polar(angle)
        px, py, t = x, height(x) - 0.05, 0.5
        while 0 <= px + dx * t <= 440 and t < 400:
            if py + dy * t > height(px + dx * t):
                return False
            t += 0.5
        return True
    d.path(points + [(440, 206), (0, 206)], "wash quiet", True)
    runs = []
    steps = 880
    for i in range(steps):
        x = (i + 0.5) / steps * 440
        lit, seen = free(x, light), free(x, view)
        state = "both" if lit and seen else "dark" if not lit else "hidden"
        if not runs or runs[-1][0] != state:
            runs.append([state, i / steps * 440, 0])
        runs[-1][2] = (i + 1) / steps * 440
    FACTS["hidden-facets: share lit and seen"] = round(sum(b - a for s, a, b in runs if s == "both") / 440, 2)
    styles = {"both": "line normal", "dark": "line", "hidden": "line dash view"}
    for state, a, b in runs:
        inner = [p for p in points if a < p[0] < b]
        run = [(a, height(a)), *inner, (b, height(b))]
        for lift in ((0, 1.2, 2.4) if state == "both" else (0,)):
            d.path([(x, y - lift) for x, y in run], styles[state])
    for start in (100, 164):
        x, y = polar(light, 88)
        d.arrow(start + x, 92 + y, start, 92, "light")
    for start in (276, 340):
        x, y = polar(view, 88)
        d.arrow(start, 92, start + x, 92 + y, "view")
    d.text(2, 40, "light", "light"), d.text(438, 30, "to the viewer", "view end")
    y = 228
    d.line(0, y - 5, 20, y - 5, "line normal"), d.line(0, y - 7, 20, y - 7, "line normal"), d.text(26, y, "lit and seen", "small")
    d.line(122, y - 5, 142, y - 5, "line"), d.text(148, y, "in shadow", "small")
    d.line(236, y - 5, 256, y - 5, "line dash view"), d.text(262, y, "lit, but hidden from view", "small")
    return d


def fresnel():
    d = Drawing(290)
    c = Chart(d, 50, 26, 380, 212, (0, 90), (0, 1))
    c.axes((0, 30, 60, 90), (0, 0.25, 0.5, 0.75, 1), lambda v: f"{v}°", lambda v: f"{100 * v:.0f} %")
    cosine = lambda v: math.cos(math.radians(v))
    c.curve(lambda v: f_schlick(0.34, cosine(v)), "line light")
    c.curve(lambda v: f_schlick(0.04, cosine(v)), "line view")
    c.curve(lambda v: f_exact(1.5, cosine(v)), "line thin dash")
    d.text(c.x(4), c.y(0.34) - 10, "metal, base colour 0.34", "light")
    d.text(c.x(4), c.y(0.04) - 10, "non-metal", "view")
    d.text(c.x(50), c.y(0.21), "exact, glass", "small end")
    d.line(c.x(51), c.y(0.22), c.x(66), c.y(f_exact(1.5, cosine(66))) - 3, "line thin quiet")
    d.text(50, 14, "F, the share of light reflected", "small quiet")
    d.text(430, 280, "angle between the light and the facet’s normal", "small quiet end")
    for v in (0, 60, 80):
        FACTS[f"fresnel at {v} deg: Schlick 0.04, exact 1.5, Schlick 0.34"] = tuple(
            round(100 * x, 1) for x in (f_schlick(0.04, cosine(v)), f_exact(1.5, cosine(v)), f_schlick(0.34, cosine(v))))
    FACTS["fresnel: largest difference Schlick - exact (percent points)"] = round(
        max(abs(f_schlick(0.04, cosine(v / 10)) - f_exact(1.5, cosine(v / 10))) for v in range(901)) * 100, 1)
    return d


def brdf_lobes():
    d = Drawing(250)
    light, base = -45, 0.5
    scale = 280
    for n, roughness in enumerate((0.35, 0.7)):
        cx, cy = 104 + n * 228, 150
        d.line(cx - 104, cy, cx + 104, cy)
        d.text(cx, cy + 32, f"roughness {roughness}", "middle")
        full, inner = [], []
        for i in range(-178, 179):
            v = i / 2
            diffuse, specular = brdf_in_plane(light, v, roughness, base)
            x, y = polar(v, (diffuse + specular) * scale)
            full.append((cx + x, cy + y))
            x, y = polar(v, diffuse * scale)
            inner.append((cx + x, cy + y))
        d.path(full, "wash view", True), d.path(full, "line view")
        d.path(inner, "line thin dash")
        x, y = polar(light, 112)
        d.arrow(cx + x, cy + y, cx, cy, "light")
        best = max(range(-178, 179), key=lambda i: sum(brdf_in_plane(light, i / 2, roughness, base)))
        FACTS[f"lobes: roughness {roughness}: strongest direction, value, diffuse there"] = (
            best / 2, *(round(v, 3) for v in (sum(brdf_in_plane(light, best / 2, roughness, base)),
                                              brdf_in_plane(light, best / 2, roughness, base)[0])))
    d.text(2, 62, "light", "light")
    d.box(2, 206, 24, 12, "wash view"), d.box(2, 206, 24, 12, "line view"), d.text(36, 217, "light leaving in each direction", "small")
    d.line(2, 236, 26, 236, "line thin dash"), d.text(36, 241, "of which scattered inside the material", "small")
    return d


def tangent_space():
    d = Drawing(284)
    # The surface lies flat; seen a little from above: u runs right, v
    # (down in the image) towards us, n up.
    cx, cy = 150, 134
    def at(u, v, n=0.0):
        return cx + 96 * u - 40 * v, cy + 44 * v - 112 * n
    d.path([at(-1, -1), at(1, -1), at(1, 1), at(-1, 1)], "wash quiet", True)
    for i in range(5):
        k = i / 2 - 1
        d.path([at(k, -1), at(k, 1)], "line thin quiet"), d.path([at(-1, k), at(1, k)], "line thin quiet")
    origin = at(0, 0)
    d.arrow(*origin, *at(1, 0), ""), d.text(at(1, 0)[0] + 8, origin[1] + 5, "tangent (along u)", "")
    d.arrow(*origin, *at(0, -1), ""), d.text(at(0, -1)[0] + 8, at(0, -1)[1] - 8, "bitangent (against v)", "small")
    d.arrow(*origin, *at(0, 0, 1), "normal"), d.text(at(0, 0, 1)[0] - 9, at(0, 0, 1)[1] + 6, "n", "normal slant strong end")
    stored = (204, 128, 230)
    lean = tuple(v / 255 * 2 - 1 for v in stored)
    FACTS["tangent-space: direction read from (204, 128, 230), its length"] = (
        *(round(v, 3) for v in lean), round(math.sqrt(sum(v * v for v in lean)), 3))
    tip = at(lean[0], -lean[1], lean[2])
    d.arrow(*origin, *tip, "view"), d.text(tip[0] + 8, tip[1] + 2, "the direction shaded with", "view")
    y = 210
    for color, name, what in (((128, 128, 255), "(128, 128, 255)", "straight out: a flat spot"),
                              (stored, "(204, 128, 230)", "0.6 along u, 0 against v, 0.8 out")):
        d.box(2, y, 26, 26, "", fill="#" + "".join(f"{c:02x}" for c in color)), d.box(2, y, 26, 26, "line thin")
        d.text(38, y + 18, name), d.text(158, y + 18, what, "small quiet")
        y += 40
    return d


def frame_pairs():
    d = Drawing(284)
    refresh = 1000 / 60
    even = [n * refresh for n in range(7)]
    pairs = [(n // 2) * 2 * refresh + (n % 2) * 1.0 for n in range(7)]
    for n, (name, drawn, color) in enumerate((("even", even, "view"), ("in pairs", pairs, "light"))):
        c = Chart(d, 26 + n * 226, 34, 186, 176, (0, 6), (0, 100))
        for v in range(7):
            d.line(c.x(v), c.top, c.x(v), c.top + c.h, "line thin faint")
            d.text(c.x(v), c.top + c.h + 18, str(v), "small quiet middle")
        d.line(c.left, c.top + c.h, c.left + c.w, c.top + c.h, "line thin quiet")
        d.text(c.left + c.w / 2, 16, name, "strong middle")
        if n:
            c.curve(lambda v: v * refresh, "line thin dash quiet", 1)
        stairs = []
        for i, t in enumerate(drawn):
            stairs += [(c.x(i), c.y(t)), (c.x(min(i + 1, 6)), c.y(t))]
        d.path(stairs, f"line {color}")
        for i, t in enumerate(drawn):
            d.dot(c.x(i), c.y(t), 4, f"solid {color}")
        d.text(c.left + c.w / 2, c.top + c.h + 36, "refresh of the display", "small quiet middle")
    d.text(4, 278, "upwards: how far the scene has moved in this picture", "small quiet")
    FACTS["frame-pairs: steps in ms"] = [round(b - a, 1) for a, b in zip(pairs, pairs[1:])]
    return d


def vertex_words():
    """A vertex before and after packing, and how a model of three parts lies in the buffer
    (vertex_pack.h): sizes to scale, in bytes above and below, in bits in the middle."""
    d = Drawing(318)
    byte = (WIDTH - 2) / 48

    def cell(x, y, w, words, color, high=26):
        d.box(x, y, w, high, f"wash {color}"), d.box(x, y, w, high, f"line thin {color}")
        d.text(x + w / 2, y + high / 2 + 5, words, "small middle")

    d.text(0, 14, "as it was loaded, 48 bytes", "small strong")
    x = 1.0
    for words, size, color in (("position", 12, "view"), ("u", 4, "light"), ("normal", 12, "normal"), ("v", 4, "light"),
                               ("tangent", 12, "normal"), ("side", 4, "normal")):
        cell(x, 24, size * byte, words, color)
        x += size * byte
    d.text(0, 84, "in the buffer, 12 bytes and 12 bytes", "small strong")
    cell(1, 94, 12 * byte, "position", "view")
    bit, x = 1.0 * 96 / 32, 1 + 12 * byte + 24
    for (parts, color, name) in (((("x", 16), ("y", 16)), "normal", "normal"), ((("x", 16), ("side", 1), ("y", 15)), "normal", "tangent"),
                                 ((("u", 16), ("v", 16)), "light", "texture")):
        for words, bits in parts:
            if bits == 1:
                d.box(x, 94, bits * bit, 26, "solid normal")
            else:
                cell(x, 94, bits * bit, words, color)
                d.text(x + bits * bit / 2, 136, str(bits), "small quiet middle")
            x += bits * bit
        d.text(x - 48, 154, name, "small middle")
        x += 5
    d.text(1 + 6 * byte, 136, "3 × 32 bits", "small quiet middle")
    d.text(0, 192, "a model of three parts, with 5, 3 and 4 vertices", "small strong")
    counts, words = (5, 3, 4), (3, 4, 3)       # the second part needs floats for its texture coordinates
    total = sum(counts) * 12 + sum(n * w * 4 for n, w in zip(counts, words))
    scale, x = (WIDTH - 2) / total, 1.0
    for n in counts:
        for _ in range(n):
            d.box(x, 202, 12 * scale, 26, "wash view"), d.box(x, 202, 12 * scale, 26, "line thin view")
            x += 12 * scale
    middle = x
    for part, (n, w) in enumerate(zip(counts, words)):
        first = x
        for _ in range(n):
            d.box(x, 202, w * 4 * scale, 26, "wash light"), d.box(x, 202, w * 4 * scale, 26, "line thin light")
            x += w * 4 * scale
        d.line(first + 1, 236, x - 1, 236, "line thin quiet")
        d.text((first + x) / 2, 252, f"part {part + 1}", "small quiet middle")
    d.line(2, 236, middle - 1, 236, "line thin quiet")
    d.text(middle / 2, 252, "all positions", "small quiet middle")
    d.arrow(middle / 2, 290, middle / 2, 260, "view", "line thin", 7)
    d.text(middle / 2, 306, "for depth, and for rays", "small view middle")
    d.text((middle + WIDTH) / 2, 306, "for shading", "small light middle")
    d.arrow((middle + WIDTH) / 2, 290, (middle + WIDTH) / 2, 260, "light", "line thin", 7)
    FACTS["vertex-words: bytes for the three parts"] = (sum(counts) * 48, total)
    return d


# ---- Part 3 ----------------------------------------------------------------------

def bounding_boxes():
    d = Drawing(392)
    triangles = [((26, 40), (66, 28), (52, 66)), ((74, 74), (108, 58), (104, 92)),
                 ((40, 126), (76, 118), (60, 152)), ((90, 138), (128, 130), (118, 166)),
                 ((222, 36), (262, 26), (250, 62)), ((276, 58), (314, 52), (298, 88)),
                 ((288, 116), (330, 106), (322, 146)), ((350, 132), (396, 120), (380, 162))]
    class Node:
        def __init__(self, ids, children=()):
            points = [p for i in ids for p in triangles[i]]
            pad = 4 + 4 * (len(ids) > 2) + 4 * (len(ids) > 4)
            self.ids, self.children = ids, children
            self.box = (min(p[0] for p in points) - pad, min(p[1] for p in points) - pad,
                        max(p[0] for p in points) + pad, max(p[1] for p in points) + pad)
            self.hit = self.tested = False
    leaves = [Node((i, i + 1)) for i in range(0, 8, 2)]
    halves = [Node((0, 1, 2, 3), leaves[:2]), Node((4, 5, 6, 7), leaves[2:])]
    root = Node(tuple(range(8)), halves)
    origin, target = (12, 196), (430, 84)
    step = (target[0] - origin[0], target[1] - origin[1])

    def meets_box(box):
        enter, leave = 0.0, 1.0
        for axis in (0, 1):
            a, b = sorted(((box[axis] - origin[axis]) / step[axis], (box[axis + 2] - origin[axis]) / step[axis]))
            enter, leave = max(enter, a), min(leave, b)
        return enter <= leave

    def meets_triangle(points):
        sides = [step[0] * (y - origin[1]) - step[1] * (x - origin[0]) for x, y in points]
        return min(sides) < 0 < max(sides)

    tested = []
    def walk(node):
        node.tested, node.hit = True, meets_box(node.box)
        if not node.hit:
            return
        for child in node.children:
            walk(child)
        if not node.children:
            tested.extend(node.ids)
    walk(root)
    nodes = [root, *halves, *leaves]
    met = [i for i in tested if meets_triangle(triangles[i])]
    assert met == [i for i in range(8) if meets_triangle(triangles[i])]      # the boxes must not lose a hit
    FACTS["bounding-boxes: boxes tested, triangles tested, met"] = (
        sum(n.tested for n in nodes), [i + 1 for i in tested], [i + 1 for i in met])

    for node in nodes:
        x0, y0, x1, y1 = node.box
        d.box(x0, y0, x1 - x0, y1 - y0, "line view" if node.hit else "line thin dash quiet", 2)
    for i, points in enumerate(triangles):
        d.path(points, "wash light" if i in met else "wash quiet", True)
        d.path(points, "line light" if i in met else "line thin", True)
        d.text(sum(p[0] for p in points) / 3, sum(p[1] for p in points) / 3 + 4.5, str(i + 1), "small middle")
    d.arrow(*origin, *target, "light")
    d.text(14, 214, "ray", "light")

    # The same boxes as a tree.
    top = [(220, 246), (116, 292), (324, 292), (60, 338), (172, 338), (268, 338), (380, 338)]
    for a, b in ((0, 1), (0, 2), (1, 3), (1, 4), (2, 5), (2, 6)):
        used = nodes[a].hit
        d.line(top[a][0], top[a][1] + 12, top[b][0], top[b][1] - 12, "line view" if used and nodes[b].hit else "line thin quiet")
    for node, (x, y) in zip(nodes, top):
        wide = 46 if node.children else 58
        d.box(x - wide / 2, y - 12, wide, 24, "wash view" if node.hit else "solid paper", 3)
        d.box(x - wide / 2, y - 12, wide, 24, "line view" if node.hit else "line thin dash quiet", 3)
        words = f"{node.ids[0] + 1}–{node.ids[-1] + 1}" if node.children else f"{node.ids[0] + 1}, {node.ids[1] + 1}"
        d.text(x, y + 5, words, "small middle" + ("" if node.hit else " quiet"))
    d.box(4, 368, 24, 12, "wash view"), d.box(4, 368, 24, 12, "line view"), d.text(36, 379, "box met: look inside", "small")
    d.box(214, 368, 24, 12, "line thin dash quiet"), d.text(246, 379, "box missed: skip it all", "small")
    return d


def frame_passes():
    d = Drawing(462)
    passes = [("Depth first", "draws triangles", None), ("G-buffer", "draws triangles", None),
              ("Lighting", "compute, sends rays", "light"), ("Tone mapping", "draws one triangle", None),
              ("Panel", "draws the UI", None)]
    high, gap = 50, 46
    y = lambda n: 24 + n * (high + gap)
    d.text(80, 12, "pass", "small quiet middle"), d.text(323, 12, "image it writes", "small quiet middle")
    for n, (name, how, color) in enumerate(passes):
        kind = color or "view"
        d.box(0, y(n), 160, high, f"wash {kind}", 4), d.box(0, y(n), 160, high, f"line {kind}", 4)
        d.text(80, y(n) + 21, name, "strong middle"), d.text(80, y(n) + 39, how, "small middle")
        if n:
            d.arrow(28, y(n) - gap + 2, 28, y(n) - 2, "quiet", "line thin", 8)
    def image(top, height, title, what=()):
        d.box(212, top, 222, height, "solid paper", 4), d.box(212, top, 222, height, "line", 4)
        d.text(323, top + 20, title, "middle")
        for i, words in enumerate(what):
            d.text(323, top + 38 + 17 * i, words, "small quiet middle")
    image(y(0), 28, "depth")
    image(y(1) - 24, 84, "G-buffer", ("base colour, metalness", "two normals", "roughness, occlusion"))
    image(y(2) - 10, 48, "HDR image", ("light, no upper limit",))
    image(y(3), 48, "display image", ("8 bits, sRGB",))
    d.arrow(162, y(0) + 14, 210, y(0) + 14)
    d.arrow(162, y(1) + 18, 210, y(1) + 18)
    d.arrow(210, y(1) + 50, 162, y(2) + 4, "quiet")
    d.arrow(162, y(2) + 20, 210, y(2) + 14)
    d.arrow(210, y(2) + 32, 162, y(3) + 4, "quiet")
    d.arrow(162, y(3) + 24, 210, y(3) + 24)
    d.arrow(162, y(4) + 20, 214, y(3) + 50)
    d.text(323, y(2) + 60, "+ emitted light, from the", "small quiet middle")
    d.text(323, y(2) + 76, "G-buffer pass", "small quiet middle")
    return d


def ray_offset():
    d = Drawing(236)
    sun = 36.4                                      # degrees above the ground, as in the shadow scene
    errors = (5.0, -4.5, 2.5, -7.0, 6.0, -3.0)      # rounding, enlarged: above (+) and below (-) the surface
    base, reach = 132, 74
    dx, dy = math.cos(math.radians(sun)), -math.sin(math.radians(sun))
    for n, (name, offset) in enumerate((("started where it was stored", 0.0), ("moved off along the normal", 11.0))):
        left = n * 232
        d.text(left + 104, 14, name, "small strong middle")
        d.box(left, base, 208, 34, "wash quiet"), d.line(left, base, left + 208, base)
        for i, error in enumerate(errors):
            x, y = left + 14 + i * 28, base - error - offset
            blocked = error + offset < 0
            if blocked:
                t = (y - base) / -dy
                d.line(x, y, x + dx * t, base, "line light")
                hx, hy = x + dx * t, base
                d.line(hx - 4, hy - 4, hx + 4, hy + 4), d.line(hx - 4, hy + 4, hx + 4, hy - 4)
            else:
                length = min(reach, (left + 206 - x) / dx)
                d.arrow(x, y, x + dx * length, y + dy * length, "light", "line thin", 7)
            if offset:
                d.line(x, base - error, x, y, "line normal")
                d.dot(x, base - error, 2, "solid quiet")
            d.dot(x, y, 3.2)
            d.box(left + 2 + i * 34, 178, 34, 22, "", fill="#3c3f4a" if blocked else "#e2ddcf"), d.box(left + 2 + i * 34, 178, 34, 22, "line thin")
        d.text(left + 104, 220, "speckles" if not offset else "evenly lit", "small quiet middle")
    return d


def rise_between(left, right, lean_left, lean_right, along):
    """`rise_of` of roundness.slang for a surface that bends one way only: two corners on a line, how far their normals lean, a place between them."""
    normals = [(math.sin(math.radians(g)), math.cos(math.radians(g))) for g in (lean_left, lean_right)]
    wide = right - left
    up = max(wide * normals[0][0], 0), max(-wide * normals[1][0], 0)
    touch = (left - along) * normals[0][0], (right - along) * normals[1][0]
    lowest = min(max(touch[0] + up[0], 0), max(touch[1] + up[1], 0))
    share = (right - along) / wide
    parabola = share * touch[0] + (1 - share) * touch[1]
    return min(max(lowest, parabola / 2), wide * math.dist(*normals) / 2)


def round_start():
    """A round thing of few triangles that the sun grazes: rays from the flat side, and from the smooth surface above it."""
    d = Drawing(176)
    half, radius, sun = 15.0, 500.0, -93.0        # degrees; the sun stands 3 degrees behind the flat side in the middle
    cx, cy = 220, 562
    at = lambda g, r=radius: (cx + polar(g, r)[0], cy + polar(g, r)[1])
    corners = [at(g) for g in (-3 * half, -half, half, 3 * half)]
    # The two outer sides reach beyond the drawing.
    share = (corners[1][0] - 4) / (corners[1][0] - corners[0][0])
    edge = [corners[1][k] + (corners[0][k] - corners[1][k]) * share for k in (0, 1)]
    outline = [edge, corners[1], corners[2], (440 - edge[0], edge[1])]
    d.path([*outline, (436, 172), (4, 172)], "wash quiet", True), d.path(outline)
    turn = math.degrees(math.asin(216 / radius))
    d.path([at(-turn + 2 * turn * i / 60) for i in range(61)], "line dash quiet")
    level, left, right = corners[1][1], corners[1][0], corners[2][0]
    rise = lambda x: rise_between(left - cx, right - cx, -half, half, x - cx)
    d.path([(left + (right - left) * i / 60, level - rise(left + (right - left) * i / 60)) for i in range(61)], "line view")
    for g in (-half, half):
        x, y = at(g)
        d.arrow(x, y, *at(g, radius + 44), "normal", "line thin", 7)
    to_sun = polar(sun)
    # A place whose normal, blended from the two, still faces the sun.
    x = cx - 62
    lean = half * 62 / (right - cx)
    d.dot(x, level, 3.2)
    dive = 58
    d.arrow(x, level, x + to_sun[0] * dive, level + to_sun[1] * dive, "light", "line thin", 7)
    d.line(x, level, x, level - rise(x), "line view"), d.dot(x, level - rise(x), 3.2, "solid view")
    d.arrow(x, level - rise(x), x + to_sun[0] * 152, level - rise(x) + to_sun[1] * 152, "light", "line", 9)
    d.text(6, level - rise(x) - 16, "to the sun", "small light")
    d.text(x - 50, level + 25, "from the triangle: into the thing itself", "small light")
    d.text(cx, level - rise(cx) - 10, "from here instead", "small view middle")
    d.text(434, 164, "the triangles", "small quiet end"), d.text(434, 24, "what they stand for", "small quiet end")
    FACTS["round-start: rise and height of the arc in the middle, in radii; at the place"] = (
        round(rise(cx) / radius, 4), round(1 - math.cos(math.radians(half)), 4), round(rise(x) / radius, 4))
    FACTS["round-start: degrees between sun and blended normal at the place, and sun and triangle"] = (round(-sun - lean, 1), -sun)
    return d


# What a core of the RTX 3080 has for its threads (NVIDIA, "Ampere GA102 GPU Architecture", pages 11 to 14).
CORE = {"quarters": 4, "registers": 256 * 1024, "shared": 48 * 1024, "slots": 16}
BUNDLE = 32


def bundles_on_a_core(group, registers, aside):
    """How many bundles of 32 threads have room on a core at once, for a shader in groups of so many threads, which gets
    so many registers of 4 bytes per thread and puts so many bytes per thread aside. By registers, by shared memory, and both.
    The registers lie in four quarters, and a bundle needs all of its own in one of them."""
    by_registers = CORE["quarters"] * (CORE["registers"] // CORE["quarters"] // (BUNDLE * 4 * registers))
    groups = CORE["shared"] // (group * aside) if aside else 10 ** 6
    by_shared = groups * -(-group // BUNDLE)
    return by_registers, by_shared, min(by_registers, by_shared)


def core_bundles():
    """The shader of the real-time paths on one core, before it was told to remember less and after."""
    d = Drawing(238)
    wide = 204.0
    for left, title, group, registers, aside in ((0, "before", 64, 128, 196), (236, "after", 32, 128, 0)):
        by_registers, by_shared, room = bundles_on_a_core(group, registers, aside)
        FACTS[f"core-bundles: {title}: by registers, by shared memory, room for"] = (by_registers, "no limit" if not aside else by_shared, room)
        per_group = group // BUNDLE
        d.text(left, 14, title, "strong")
        d.text(left, 33, f"groups of {group}, {aside or 'no'} bytes aside", "small quiet")
        # The slots, those of a group side by side.
        for i in range(CORE["slots"]):
            x, y = left + (i % 8) * 25.6 - (i % per_group) * 3, 46 + (i // 8) * 30
            d.box(x, y, 22, 24, "solid view" if i < room else "line thin quiet", 3)
        d.text(left, 124, f"{room} bundles of {BUNDLE} threads", "view")

        kilo = 1024.0
        used = room * BUNDLE * 4 * registers / kilo
        scale = wide / (CORE["registers"] / kilo)
        d.text(left, 150, f"registers: {num(used)} of {CORE['registers'] // 1024} KB", "small")
        d.box(left, 156, used * scale, 14, "solid view")
        d.box(left, 156, wide, 14, "line thin quiet")

        one = group * aside / kilo
        groups = room // per_group
        scale = wide / (CORE["shared"] / kilo)
        d.text(left, 196, f"shared memory: {num(one * groups)} of {CORE['shared'] // 1024} KB", "small")
        for i in range(groups if aside else 0):
            d.box(left + i * one * scale, 202, one * scale - 1.5, 14, "solid light")
        d.box(left, 202, wide, 14, "line thin quiet")
        if aside:
            d.box(left + groups * one * scale, 202, one * scale, 14, "line thin dash light")
            d.text(left + wide, 233, "a fourth group", "small light end")
            FACTS["core-bundles: KB a further group would need, and KB that are left"] = (round(one, 2), round(CORE["shared"] / kilo - groups * one, 2))
    return d


def one_of_32():
    """If each thread for itself has a certain chance of a detour, how often does a bundle have to make it?"""
    d = Drawing(276)
    c = Chart(d, 50, 26, 380, 190, (0, 50), (0, 1))
    c.axes((0, 10, 20, 30, 40, 50), (0, 0.25, 0.5, 0.75, 1), lambda v: f"{v} %", lambda v: f"{100 * v:.0f} %")
    bundle = lambda percent: 1 - (1 - percent / 100) ** BUNDLE
    c.curve(bundle, "line view")
    c.curve(lambda percent: percent / 100, "line thin dash quiet", 1)
    d.text(c.x(6), c.y(0.66), "a bundle of 32 takes it", "view")
    d.text(c.x(33), c.y(0.27), "a thread takes it", "quiet")
    for percent, words in ((2, "through a pane"), (45, "through the plane of one")):
        d.dot(c.x(percent), c.y(bundle(percent)), 4.5, "solid light")
        d.text(c.x(percent) + (9 if percent < 25 else 0), c.y(bundle(percent)) + (12 if percent < 25 else 20), words, "small light" + ("" if percent < 25 else " end"))
    for percent in (1, 2, 5, 10, 45):
        FACTS[f"one-of-32: {percent} % of the threads, per cent of the bundles"] = round(100 * bundle(percent), 1)
    d.text(50, 14, "how often a branch is taken", "small quiet")
    d.text(430, 266, "share of all threads that need it", "small quiet end")
    return d


def path_times():
    # One sample per pixel at 1280x720 in Sponza (nave), in ms: the RTX 2000 Ada, the RTX 3080.
    rows = (("the reference", 9.0, 4.9),
            ("bands side by side", 8.2, 4.2),
            ("fast: all parts that pay on this card", 5.7, 3.1),
            None,
            ("and early roulette: less time, but too much noise", 3.3, 1.6))
    d = Drawing(240)
    scale, y = 27.0, 12
    for row in rows:
        if row is None:
            d.line(0, y + 2, WIDTH, y + 2, "line thin dash quiet")
            y += 20
            continue
        name, *times = row
        d.text(0, y, name, "small")
        for i, (time, color) in enumerate(zip(times, ("view", "light"))):
            top = y + 7 + i * 15
            d.box(0, top, time * scale, 11, f"solid {color}")
            d.text(time * scale + 6, top + 10, f"{time:.1f}", "small quiet")
        y += 52
    d.box(318, 8, 12, 11, "solid view"), d.text(336, 18, "RTX 2000 Ada", "small")
    d.box(318, 28, 12, 11, "solid light"), d.text(336, 38, "RTX 3080", "small")
    return d


def frame_side_by_side():
    """What follows the paths in a frame, before and after the passes in the air ran beside them. In ms: the walk
    through the lane on the RTX 3080, 1920x1080 from 1280x720. `alone`: each pass measured with a barrier on either side."""
    alone = (("light in the steam", 0.10), ("light in the rain, and its drops", 0.13), ("rays of the fog", 0.23))
    waits = 0.07                                   # light and drops were two passes, one after the other
    together, picture, into = 0.28, 0.09, 0.16     # all three beside each other; compose; fog filter, fog mix and steam
    scale, high = 430 / 0.80, 17
    d = Drawing(398)

    def bar(start, time, y, color, words, label=None):
        """label: where the words begin, right behind the bar if nothing is said; below 0 they end before it."""
        d.box(start * scale, y, time * scale, high, f"solid {color}")
        if label is not None and label < 0:
            d.text(start * scale - 6, y + 13, words, "small end")
        else:
            d.text((label or start + time) * scale + 6, y + 13, words, "small")

    def wait(at, top, bottom):
        d.line(at * scale, top, at * scale, bottom, "line thin dash quiet")

    def axis(y):
        d.line(0, y, 0.8 * scale, y, "line thin quiet")
        for tenth in range(0, 9, 2):
            d.line(tenth / 10 * scale, y, tenth / 10 * scale, y + 5, "line thin quiet")
            d.text(tenth / 10 * scale, y + 20, num(tenth / 10), "small quiet" + ("" if tenth == 0 else " middle"))

    d.text(0, 14, "one after the other", "strong")
    y, at = 26, 0.0
    order = (("the picture is put together", picture, "view"), (alone[2][0], alone[2][1], "light"), ("fog and steam mixed in", into, "view"),
             (alone[0][0], alone[0][1], "light"), (alone[1][0], alone[1][1] + waits, "light"))
    for name, time, color in order:
        bar(at, time, y, color, name, -1 if at > 0.45 else None)
        at += time
        wait(at, y - 2, y + high + 6)
        y += high + 6
    before = at
    axis(y + 4)
    top = y + 44
    d.text(0, top + 14, "side by side", "strong")
    y = top + 26
    for name, time in alone:
        bar(0, time, y, "light", name, together)
        y += high + 6
    wait(together, top + 24, y + high)
    for name, time in (("the picture is put together", picture), ("fog and steam mixed in", into)):
        bar(together, time, y, "view", name, -1 if together > 0.3 else None)
        together += time
        y += high + 6
        wait(together, y - high - 8, y)
    axis(y + 4)
    d.text(440, y + 44, "milliseconds after the paths; a dashed line is a wait", "small quiet end")
    d.height = y + 50
    FACTS["frame-side-by-side: after the paths, ms, before and now"] = (round(before, 2), round(together, 2))
    return d


def bloom_chain():
    """The sizes of bloom_sizes and the shares that `lerp(own, blurrier, width)`
    leaves for each image, for 1920x1080."""
    d = Drawing(330)
    width, size, sizes = 0.8, (1920, 1080), []
    for _ in range(round(math.log2(min(size))) - 3):
        size = ((size[0] + 1) // 2, (size[1] + 1) // 2)
        sizes.append(size)
    shares = [(1 - width) * width ** i for i in range(len(sizes))]
    shares[-1] = width ** (len(sizes) - 1)
    FACTS["bloom-chain: share of each image"] = [round(share, 3) for share in shares]
    d.text(0, 14, "halve", "strong view")
    d.text(136, 14, "double and mix", "strong light")
    d.text(440, 14, "share of the glow", "small quiet end")
    y, scale, rows = 26, 100 / 960, []
    for w, h in sizes:
        rows.append((y, w * scale, h * scale))
        y += max(h * scale, 18) + 16
    for i, ((top, w, h), (sw, sh), share) in enumerate(zip(rows, sizes, shares)):
        h, w = max(h, 1.5), max(w, 1.5)
        d.box(52 - w / 2, top, w, h, "line view")
        d.box(186 - w / 2, top, w, h, "line light")
        d.text(248, top + 13, f"{sw} × {sh}", "small")
        d.box(340, top + 3, share * 220, 11, "solid light")
        d.text(346 + share * 220, top + 13, f"{100 * share:.0f} %", "small quiet")
        if i + 1 < len(rows):
            below = rows[i + 1][0]
            d.arrow(52, top + h + 2, 52, below - 2, "view", "line thin", 6)
            d.arrow(186, below - 2, 186, top + h + 2, "light", "line thin", 6)
    top, w, h = rows[-1]
    d.arrow(60, top + 1, 178, top + 1, "quiet", "line thin", 6)
    return d


def exposure_histogram():
    """The counting of auto_exposure.slang for an invented street at night:
    shadow, walls near lamps, the sky, lamps; and black corners."""
    d = Drawing(262)
    bins, per_stop, lowest = 128, 4, -16
    parts = ((0.07, -15.6, 0.3), (0.40, -9.2, 1.1), (0.34, -6.4, 1.0), (0.15, -7.9, 0.35), (0.04, 0.6, 1.2))
    counts = [sum(share / (spread * math.sqrt(2 * math.pi)) * math.exp(-((lowest + i / per_stop - middle) / spread) ** 2 / 2)
                  for share, middle, spread in parts) for i in range(bins)]
    total = sum(counts)
    start, end = 0.3 * total, 0.95 * total
    before = taken = mean = 0
    used = []
    for i, n in enumerate(counts):
        part = max(min(before + n, end) - max(before, start), 0)
        used.append(part)
        taken += part
        mean += part * (lowest + i / per_stop)
        before += n
    mean /= taken
    plain = math.log2(sum(n * 2 ** (lowest + i / per_stop) for i, n in enumerate(counts)) / total)
    FACTS["exposure-histogram: mean, plain average, all pixels' mean, as powers of two"] = (
        round(mean, 2), round(plain, 2), round(sum(n * (lowest + i / per_stop) for i, n in enumerate(counts)) / total, 2))
    highest = max(counts)
    c = Chart(d, 6, 44, 428, 168, (-16.5, 4.5), (0, highest))
    c.axes((-16, -12, -8, -4, 0, 4), (), lambda v: f"{v}".replace("-", "−"), lambda v: "")
    step = c.x(1 / per_stop) - c.x(0)
    for i, n in enumerate(counts):
        x = lowest + i / per_stop
        if x > 4.4 or n < highest * 0.002:
            continue
        d.box(c.x(x) - step / 2 + 0.4, c.y(n), step - 0.8, c.y(0) - c.y(n), "wash")
        if used[i] > 0:
            d.box(c.x(x) - step / 2 + 0.4, c.y(used[i]), step - 0.8, c.y(0) - c.y(used[i]), "solid view")
    for value, words, kind, place, row in ((mean, "mean of what counts", "view", "end", 14), (plain, "plain average", "light", "", 32)):
        d.line(c.x(value), row - 10, c.x(value), c.y(0), f"line dash {kind}")
        d.text(c.x(value) + (-7 if place else 7), row, words, f"small {kind} {place}".strip())
    d.text(c.x(-15.6), c.y(highest * 0.31) - 6, "black", "small quiet middle")
    d.text(c.x(0.6), c.y(highest * 0.09) - 4, "lamps", "small quiet middle")
    d.text(434, 254, "brightness of a pixel, in stops above or below 1", "small quiet end")
    return d


def eye_sees(cycles, hertz, light):
    """How well the eye sees waves of a size and a speed: the formula of tools/films/eye.py,
    which says where it is from. Written a second time; test_eye.py compares the two."""
    lg = math.log10

    def fits(area, turn):
        area /= 1 + (cycles / turn) ** 2
        return cycles * math.sqrt(area / (1 + area / (math.pi * 1.5 ** 2)))

    peak = 1.781 * (1 + 91.57 / light) ** -0.2567
    slow = 10 ** (-lg(cycles / peak) ** 2 / 2 ** 0.000213)
    if cycles < peak:
        slow = max(slow, 0.8998)
    slow *= 56.49 * (1 + 7.547 / light) ** -0.1445 * fits(157.1, 0.7023) * math.exp(-hertz ** 1.331 / 10.58)
    fast = 2748 * light ** 0.1934 * 10 ** (-lg(cycles / 0.0003167) ** 2 / 2 ** 2.676) * fits(3.816, 3.014)
    return slow + fast * math.exp(-(hertz ** 0.1898 - (2.415 * lg(light) + 4.704) ** 0.1898) ** 2 / 0.08448)


def eye_speeds():
    """What the eye sees of a pattern that comes and goes, by its speed, on a wall of 100 cd/m2."""
    d = Drawing(290)
    c = Chart(d, 46, 26, 384, 204, (-1, math.log2(30)), (0, 250))
    c.axes([math.log2(v) for v in (0.5, 1, 2, 4, 8, 15, 30)], (0, 50, 100, 150, 200, 250), lambda v: f"{2 ** v:.3g}", str)
    pixels = 2 * 0.6 * math.tan(math.radians(0.5)) * 1920 / 0.53        # per degree
    for size, color, x, y in ((10, "view", 0.2, 236), (40, "light", 3.05, 160), (3, "normal", 0.2, 72)):
        c.curve(lambda v: eye_sees(pixels / size, 2 ** v, 100), f"line {color}")
        d.text(c.x(x), c.y(y), f"{size} pixels wide", color)
        FACTS[f"eye-speeds: waves of {size} pixels at 1 and 30 per second"] = tuple(round(eye_sees(pixels / size, h, 100)) for h in (1, 30))
    d.text(46, 14, "sensitivity: 1 / the smallest contrast that is seen", "small quiet")
    d.text(430, 280, "times per second", "small quiet end")
    return d


def lamp_angles():
    # One strip lamp in three places, and the directions it covers seen from a point on the floor.
    d = Drawing(212)
    metre, floor, half = 66.0, 176, 17.0
    d.box(0, floor, WIDTH, 26, "wash quiet"), d.line(0, floor, WIDTH, floor)
    for n, (distance, turned, name) in enumerate(((1.0, 0.0, "1 m away"), (2.0, 0.0, "2 m away"), (1.0, 60.0, "1 m, turned by 60°"))):
        x = 72 + n * 148
        cx, cy = x, floor - distance * metre
        ex, ey = polar(90 - turned, half)
        ends = [(cx - ex, cy - ey), (cx + ex, cy + ey)]
        d.path([(x, floor)] + ends, "wash light", True)
        for end in ends:
            d.line(x, floor, *end, "line thin light")
        d.line(*ends[0], *ends[1], "line light")
        angles = sorted(math.degrees(math.atan2(px - x, floor - py)) for px, py in ends)
        d.arc(x, floor, 30, *angles, "line view")
        d.dot(x, floor, 3.2)
        factor = distance ** 2 / math.cos(math.radians(turned))
        d.text(x, 16, name, "small strong middle")
        d.text(x, floor + 18, f"density × {factor:.0f}", "small middle")
    return d


def a_trous():
    """The four passes of denoise.slang for one pixel, in one direction: who is read, and how much each counts in the end."""
    d = Drawing(268)
    step, middle, base, row = 11.6, 258, 62, 40
    passes = (1, 2, 4, 8)                                       # the spacing of each
    x = lambda i: middle + i * step
    read = [{0}]                                                # from the result back to the noisy picture
    for spacing in reversed(passes):
        read.append({i + s * spacing for i in read[-1] for s in (-1, 0, 1)})
    weights = {0: 1.0}
    for spacing in passes:
        spread = {}
        for i, w in weights.items():
            for s, share in ((-1, 0.25), (0, 0.5), (1, 0.25)):
                spread[i + s * spacing] = spread.get(i + s * spacing, 0) + w * share
        weights = spread
    reach = max(weights)
    for i, w in weights.items():
        h = 46 * w / max(weights.values())
        d.box(x(i) - 4, base - 8 - h, 8, h, "solid light")
    y = lambda level: base + (len(passes) - level) * row        # level 4: the noisy picture, 0: the result
    for level in range(len(passes)):
        spacing = passes[len(passes) - 1 - level]
        for i in sorted(read[level]):
            for s in (-1, 0, 1):
                d.line(x(i), y(level), x(i + s * spacing), y(level + 1), "line thin" + (" view" if level == 0 else " quiet"))
        d.text(0, (y(level) + y(level + 1)) / 2 + 5, f"{spacing} apart", "small quiet")
    for level, used in enumerate(read):
        for i in range(-reach, reach + 1):
            if level and i not in used:
                d.dot(x(i), y(level), 1.4, "solid faint")
        for i in sorted(used):
            d.dot(x(i), y(level), 4 if level == 0 else 3, "solid view" if level < 2 else "solid")
    d.text(0, 14, "how much each", "small light")
    d.text(0, 31, "counts in the end", "small light")
    d.text(middle, y(0) + 24, "one pixel of the result", "small view middle")
    FACTS["a-trous: pixels reached to each side, reads in two directions, pixels of the square"] = (reach, 9 * len(passes), (2 * reach + 1) ** 2)
    FACTS["a-trous: per cent that the middle counts, and the outermost, in one direction"] = (round(100 * weights[0], 1), round(100 * weights[reach], 2))
    return d


def alias_slots(powers):
    """The alias table of environment.cpp for these powers: each slot's own share, and who has the rest of it."""
    count, total = len(powers), sum(powers)
    share = [p * count / total for p in powers]
    own, other = [1.0] * count, list(range(count))
    small, large = [i for i in range(count) if share[i] < 1], [i for i in range(count) if share[i] >= 1]
    while small and large:
        s, l = small.pop(), large[-1]
        own[s], other[s] = share[s], l
        share[l] -= 1 - share[s]
        if share[l] < 1:
            small.append(large.pop())
    return own, other


def alias_table():
    """Five lamps and the table that chooses among them in one step."""
    powers = (1, 2, 3, 5, 9)
    own, other = alias_slots(powers)
    count, mean = len(powers), sum(powers) / len(powers)
    really = [(own[i] + sum(1 - own[s] for s in range(count) if other[s] == i and s != i)) / count for i in range(count)]
    assert all(abs(r - p / sum(powers)) < 1e-12 for r, p in zip(really, powers))
    d = Drawing(232)
    unit, floor, wide = 18.0, 194, 28
    kinds = ("wash view",) * 3 + ("wash normal", "wash light")
    names = ("view",) * 3 + ("normal", "light")
    d.text(0, 14, "five lamps", "strong")
    d.text(232, 14, "five slots, all alike", "strong")
    for i, p in enumerate(powers):
        x = 4 + i * 36
        d.box(x, floor - p * unit, wide, p * unit, kinds[i])
        d.text(x + wide / 2, floor + 18, str(i + 1), f"small middle {names[i]}")
        d.text(x + wide / 2, floor - p * unit - 5, str(p), "small quiet middle")
    d.line(0, floor - mean * unit, 182, floor - mean * unit, "line thin dash quiet")
    d.text(0, floor - mean * unit - 6, "mean", "small quiet")
    left, tall, broad = 236, mean * unit * 1.9, 34
    for i in range(count):
        x = left + i * 41
        h = own[i] * tall
        d.box(x, floor - h, broad, h, kinds[i])
        d.text(x + broad / 2, floor - h / 2 + 5, str(i + 1), f"middle {names[i]}")
        if own[i] < 1:
            d.box(x, floor - tall, broad, tall - h, kinds[other[i]])
            d.text(x + broad / 2, floor - h - (tall - h) / 2 + 5, str(other[i] + 1), f"middle {names[other[i]]}")
        d.box(x, floor - tall, broad, tall, "line thin")
        d.text(x + broad / 2, floor + 18, str(i + 1), "small quiet middle")
    number = 0.18
    slot = int(number * count)
    rest = number * count - slot
    x, y = left + slot * 41, floor - rest * tall
    d.line(x - 5, y, x + broad + 5, y, "line")
    d.dot(x - 5, y, 3.5)
    d.text(436, 230, f"{number} · {count} = {num(number * count)}: slot {slot + 1}, at {num(rest)}, lamp {other[slot] + 1 if rest > own[slot] else slot + 1}", "small end")
    FACTS["alias-table: own share and the other of each slot"] = [(round(o, 2), a + 1) for o, a in zip(own, other)]
    return d


def reservoir_family():
    """From whom two neighbours have their samples, if each pixel asks its own past and two pixels beside it in every frame."""
    d = Drawing(272)
    columns, frames, reach, step, row = 29, 6, 4, 15.0, 38
    draw = random.Random(4).random
    asked = [[[i, *(min(max(i + int(draw() * (2 * reach + 1)) - reach, 0), columns - 1) for _ in range(2))] for i in range(columns)] for _ in range(frames)]
    x, y = (lambda i: 10 + i * step), (lambda f: 30 + f * row)
    mine = {side: [set() for _ in range(frames)] for side in "ab"}
    first = columns // 2
    mine["a"][-1], mine["b"][-1] = {first}, {first + 1}
    for family in mine.values():
        for f in range(frames - 1, 0, -1):
            for i in family[f]:
                family[f - 1] |= set(asked[f][i])
    who = lambda f, i: ("normal" if i in mine["b"][f] else "view") if i in mine["a"][f] else "light" if i in mine["b"][f] else None
    for f in range(1, frames):
        for i in range(columns):
            if who(f, i):
                for source in sorted(set(asked[f][i])):
                    d.line(x(i), y(f), x(source), y(f - 1), f"line thin {who(f, i)}")
    for f in range(frames):
        for i in range(columns):
            if who(f, i):
                d.dot(x(i), y(f), 4.5, f"solid {who(f, i)}")
            else:
                d.dot(x(i), y(f), 2, "solid faint")
    d.text(0, 14, f"{frames - 1} frames ago", "small quiet")
    d.text(0, y(frames - 1) + 24, "now", "small quiet")
    left, right = x(first), x(first + 1)
    d.text(left - 8, y(frames - 1) + 24, "one pixel", "small view end")
    d.text(right + 8, y(frames - 1) + 24, "its neighbour", "small light")
    d.text(440, 14, "green: ancestors of both", "small normal end")
    a, b = mine["a"][0], mine["b"][0]
    FACTS["reservoir-family: ancestors in the first frame, of the one, of the other, of both"] = (len(a), len(b), len(a & b))
    return d


def reservoir_floor():
    """The floor of reservoirs.py as two ways to choose a lamp show it, in one frame and as a mean of 32."""
    floor = reservoirs.Floor(1)
    d = Drawing(454)
    x = lambda i: 6 + i * 428 / (reservoirs.PIXELS - 1)
    tall, most = 74, 3.2 * floor.mean
    top = 22
    for words, how, color in (("each pixel looks at 4 lamps", {}, "view"), ("and at its past and 4 neighbours", {"cap": 20, "neighbours": 4}, "light")):
        shown = reservoirs.film(floor, 32, **how)
        d.text(0, top - 8, words, f"strong {color}")
        for name, picture in (("one frame", shown[-1]), ("mean of 32 frames", [sum(v) / len(shown) for v in zip(*shown)])):
            y = lambda v: top + tall - min(v, most) / most * tall
            d.line(6, top + tall, 434, top + tall, "line thin faint")
            d.path([(x(i), y(v)) for i, v in enumerate(floor.truth)], "line thin quiet")
            d.path([(x(i), y(v)) for i, v in enumerate(picture)], f"line {color}")
            d.text(434, top + 8, name, "small quiet end")
            off = lambda n: 100 * math.sqrt(sum((sum(picture[i + k] - floor.truth[i + k] for k in range(n)) / n / floor.mean) ** 2 for i in range(0, len(picture), n)) / (len(picture) / n))
            FACTS[f"reservoir-floor: {words}, {name}: pixels and blocks of 16 are off by, per cent"] = (round(off(1)), round(off(16)))
            top += tall + 20
        top += 28
    d.text(434, 446, "12.8 metres of floor; thin: the truth", "small quiet end")
    return d


def path_rays():
    """The rays of one pixel in real time, each light asked on its own: what
    cs_paths and arriving_light in realtime_paths.slang send for three
    surfaces. Rays to the sun are parallel, rays to the lamp end at it."""
    d = Drawing(216)
    ground, wall = 184, 408
    eye, lamp = (16, 84), (226, 40)
    surfaces = [((138, ground), 0, ("sun", "sky", "lamp")), ((wall, 112), -90, ("sun", "lamp")), ((330, ground), 0, ("sun", "lamp"))]
    sun, sky, last = polar(-17, 70), polar(9, 74), polar(24, 100)
    d.line(0, ground, wall, ground)
    d.line(wall, ground, wall, 20)
    d.box(lamp[0] - 15, lamp[1] - 5, 30, 10, "solid light")
    d.text(lamp[0], lamp[1] - 12, "lamp", "small light middle")
    d.line(*eye, *surfaces[0][0], "line dash quiet")
    d.dot(*eye, 5)
    d.text(eye[0] - 6, eye[1] - 12, "camera", "small")
    rays = 0
    for i, ((x, y), _, lights) in enumerate(surfaces):
        for light in lights:
            if light == "lamp":
                length = math.hypot(lamp[0] - x, lamp[1] - y)
                share = 1 - 13 / length                             # up to just before the lamp
                d.arrow(x, y, x + (lamp[0] - x) * share, y + (lamp[1] - y) * share, "light", "line thin", 7)
            else:
                dx, dy = sun if light == "sun" else sky
                d.arrow(x, y, x + dx, y + dy, "light", "line thin", 7)
                if i == 0:
                    d.text(x + dx, y + dy - 6, light, "small light middle")
            rays += 1
        # Onwards: to the next surface, or a last look for what glows there.
        if i + 1 < len(surfaces):
            d.arrow(x, y, *surfaces[i + 1][0], "view")
        else:
            d.arrow(x, y, x + last[0], y + last[1], "view", "line dash")
        rays += 1
    for number, (x, y) in (("1", (138, ground + 22)), ("2", (wall + 16, 117)), ("3", (330, ground + 22))):
        d.text(x, y, number, "strong middle")
    for (x, y), _, _ in surfaces:
        d.dot(x, y, 4.5)
    FACTS["path-rays: at most, for one pixel"] = rays
    return d


def fog_ray():
    """One line of sight through the fog, from the side: where cs_scatter in
    fog.slang puts its points, and which of them the sun reaches."""
    d = Drawing(148)
    scale, left, ground = 13.0, 18, 140
    density, thinning = 0.05, 1 / 8.0                       # per metre at the ground; 1 / height
    eye, target = (0.0, 1.6), (31.0, 4.0)                   # metres: along the ground, up
    roof, thick, gap = 7.6, 0.45, (8.0, 17.0)
    sun = polar(-28)                                        # towards it, in the picture
    lean = sun[0] / -sun[1]                                 # metres sideways per metre up
    x, y = lambda m: left + m * scale, lambda m: ground - m * scale

    # The beam: from the gap's edges down to the ground.
    d.path([(x(gap[0]), y(roof)), (x(gap[1]), y(roof)), (x(gap[1] - lean * roof), y(0)), (x(gap[0] - lean * roof), y(0))], "wash light", True)
    d.line(x(-1), y(0), x(32), y(0))
    d.box(x(31), y(roof + thick), 0.8 * scale, (roof + thick) * scale, "solid quiet")
    for a, b in ((-1.0, gap[0]), (gap[1], 31.8)):
        d.box(x(a), y(roof + thick), (b - a) * scale, thick * scale, "solid quiet")

    way = math.hypot(target[0] - eye[0], target[1] - eye[1])
    climb = (target[1] - eye[1]) / way
    dense = density * math.exp(-eye[1] * thinning)
    k = climb * thinning
    whole = dense * (1 - math.exp(-k * way)) / k            # optical depth
    hidden = 1 - math.exp(-whole)
    d.line(x(eye[0]), y(eye[1]), x(target[0]), y(target[1]), "line view")
    count, lit = 9, 0
    for i in range(count):
        depth = -math.log(1 - hidden * (i + 0.5) / count)
        t = -math.log(1 - k * depth / dense) / k
        px, py = eye[0] + (target[0] - eye[0]) * t / way, eye[1] + climb * t
        at_roof = px + lean * (roof - py)
        sees = gap[0] < at_roof < gap[1]
        lit += sees
        top = roof + 2.4 if sees else roof
        d.line(x(px), y(py), x(px + lean * (top - py)), y(top), "line thin light" if sees else "line thin dash quiet")
        d.dot(x(px), y(py), 4, "solid light" if sees else "solid view")
    FACTS["fog-ray: opacity, points the sun reaches, of"] = (round(hidden, 2), lit, count)
    d.dot(x(eye[0]), y(eye[1]), 5)
    d.text(x(-0.9), y(eye[1]) + 18, "camera", "small")
    d.text(x(gap[0] - 0.6), y(roof + 2.0), "to the sun", "small light end")
    d.text(x(26), y(4.0) + 28, "line of sight", "small view middle")
    return d


def fog_lamp():
    """The same line of sight past a lamp, twice: nine places in the fog chosen
    by opacity, and nine chosen by the angle seen from the lamp (fog_lamps.slang)."""
    d = Drawing(236)
    scale, left = 25.0, 24
    way, density = 16.0, 0.05                               # metres; share per metre
    along, beside = 9.0, 1.6                                # the lamp: metres along the line, and off it
    x = lambda m: left + m * scale
    count = 9
    hidden = 1 - math.exp(-density * way)
    first, last = math.atan(-along / beside), math.atan((way - along) / beside)
    by_opacity = [-math.log(1 - hidden * (i + 0.5) / count) / density for i in range(count)]
    by_angle = [along + beside * math.tan(first + (last - first) * (i + 0.5) / count) for i in range(count)]
    for title, places, line in (("by opacity", by_opacity, 90), ("by angle", by_angle, 208)):
        lamp = line - beside * scale
        # What the lamp gives per metre of the line, times what gets through.
        bright = lambda t: math.exp(-density * t) * beside ** 2 / (beside ** 2 + (t - along) ** 2)
        steps = 120
        d.path([(x(0), line)] + [(x(way * i / steps), line - 34 * bright(way * i / steps)) for i in range(steps + 1)] + [(x(way), line)], "wash light", True)
        for t in places:
            d.line(x(along), lamp, x(t), line, "line thin light")
        d.line(x(0), line, x(way), line, "line view")
        for t in places:
            d.dot(x(t), line, 4, "solid view")
        d.dot(x(along), lamp, 6, "solid light")
        d.dot(x(0), line, 5)
        d.text(x(0) - 6, line - 46, title, "small")
        near = sum(1 for t in places if abs(t - along) < 2 * beside)
        FACTS[f"fog-lamp: {title}, places within {2 * beside} m of the lamp's foot, of {count}"] = near
    d.text(x(0) - 6, 90 + 18, "camera", "small")
    d.text(x(along) + 12, 90 - beside * scale + 4, "lamp", "small light")
    return d


# ---- Part 6 ----------------------------------------------------------------------

def keys_between():
    """The width of the growing cube in moving_scene.gltf: keys at 0, 2 and 4 s."""
    keys = ((0, 1.0), (2, 1.8), (4, 1.0))

    def around(t):
        i = 0 if t < 2 else 1
        (a, p), (b, q) = keys[i], keys[i + 1]
        return (t - a) / (b - a), p, q

    def step(t):
        return 1.0 if t >= 4 else around(t)[1]

    def linear(t):
        s, p, q = around(t)
        return p + (q - p) * s

    def cubic(t):                                   # Hermite; the slope is 0 at every key
        s, p, q = around(t)
        return (2 * s ** 3 - 3 * s ** 2 + 1) * p + (3 * s ** 2 - 2 * s ** 3) * q

    d = Drawing(262)
    c = Chart(d, 46, 40, 384, 168, (0, 4), (0.8, 2.0))
    c.axes((0, 1, 2, 3, 4), (1.0, 1.2, 1.4, 1.6, 1.8), lambda v: f"{v} s", lambda v: f"{v:.1f}")
    d.path([(c.x(0), c.y(1)), (c.x(2), c.y(1)), (c.x(2), c.y(1.8)), (c.x(4), c.y(1.8)), (c.x(4), c.y(1))], "line normal dash")
    c.curve(linear, "line light")
    c.curve(cubic, "line view")
    for t, value in keys:
        d.dot(c.x(t), c.y(value), 5)
    for i, (name, color) in enumerate((("cubic spline", "view"), ("linear", "light"), ("step", "normal"))):
        d.line(52 + 136 * i, 14, 74 + 136 * i, 14, f"line {color}" + (" dash" if name == "step" else ""))
        d.text(82 + 136 * i, 19, name, color)
    d.text(430, 252, "time; the dots are the keys", "small quiet end")
    FACTS["keys-between: at 0.5 s: step, linear, cubic"] = tuple(round(f(0.5), 3) for f in (step, linear, cubic))
    return d


def moving_slots():
    """Things that move, two frames in flight. Rules: the CPU may write a
    slot's memory when the GPU has finished the frame two before; the GPU
    changes the one shared table at the start of its frame."""
    record, build, draw = 5.0, 2.5, 14.0
    cpu, gpu = [], []
    for k in range(4):
        start = cpu[k - 1][1] if k else 0.0
        if k >= 2:
            start = max(start, gpu[k - 2][1])
        cpu.append((start, start + record))
        begin = max(cpu[k][1], gpu[k - 1][1] if k else 0.0)
        gpu.append((begin, begin + draw))
    end = 62.0
    left, scale, high = 96, 340 / end, 30
    x = lambda t: left + min(t, end) * scale
    d = Drawing(262)
    rows = (("CPU", 4), ("GPU", 44), ("slot 0", 118), ("slot 1", 158), ("table", 198))
    for name, y in rows:
        d.text(0, y + 20, name)
    colors = ("view", "light")

    def bar(y, a, b, words, color):
        if a >= end:
            return
        for kind in ("solid paper", f"wash {color}", f"line {color}"):
            d.box(x(a), y, x(b) - x(a), high, kind)
        d.text((x(a) + x(b)) / 2, y + 20, words, "middle strong " + color)

    for k in range(4):
        color = colors[k % 2]
        bar(4, *cpu[k], str(k), color)
        bar(44, *gpu[k], str(k), color)
        if gpu[k][0] < end:
            d.box(x(gpu[k][0]), 44, build * scale, high, f"solid {color}")
        bar(118 + 40 * (k % 2), cpu[k][0], gpu[k][1], str(k), color)
        bar(198, *gpu[k], str(k), color)
    d.text(left, 92, "filled: the copy and the rebuild, drawn too long", "small quiet")
    d.text(left, 250, "above: which frame is using that memory", "small quiet")
    FACTS["moving-slots: slot 0 is in use"] = [tuple(round(v, 1) for v in (cpu[k][0], gpu[k][1])) for k in (0, 2)]
    return d


def moved_depth():
    """A camera that stands still, a post that goes away: seen from above."""
    before, now = 2.0, 2.5
    scale, left = 150.0, 24
    d = Drawing(300)
    for n, (title, asked, verdict) in enumerate((("as if only the camera could move", now, "2.0 m is nearer: something else was in front, start again"),
                                                 ("less the way it has come", before, "2.0 m, as expected: the same thing, go on"))):
        top = n * 152
        y = top + 66
        d.text(0, top + 14, title, "strong")
        d.path([(left - 14, y - 9), (left - 14, y + 9), (left + 2, y)], "solid light", True)
        d.line(left + 2, y, left + now * scale, y, "line thin quiet")
        for distance, kind in ((before, "line dash quiet"), (now, "line")):
            d.box(left + distance * scale, y - 24, 14, 48, "solid paper")
            d.box(left + distance * scale, y - 24, 14, 48, kind)
        d.text(left + before * scale + 7, y - 31, "before", "small quiet middle")
        d.text(left + now * scale + 7, y - 31, "now", "small middle")
        d.arrow(left + before * scale + 18, y + 14, left + now * scale - 3, y + 14, "normal", "line", 8)
        d.dot(left + asked * scale, y, 5, "solid view")
        d.arrow(left + 2, y + 40, left + asked * scale, y + 40, "view", "line thin", 8)
        d.text(left + 8, y + 34, f"expected in the old picture: {asked:.1f} m", "small view")
        d.text(left + 8, y + 60, verdict, "small " + ("light" if n == 0 else "normal"))
    FACTS["moved-depth: expected is further than found by"] = f"{100 * (now / before - 1):.0f} %"
    return d


def skin_blend():
    """The column of tests/skin_scene cut open: where two joints put it, and the mean."""
    scale, foot, elbow, angle, radius = 150.0, 284, 0.8, 60, 0.2
    d = Drawing(300)

    def upper(y):
        return min(max((y - 0.6) / 0.4, 0), 1)

    def turned(x, y):
        a = math.radians(angle)
        return x * math.cos(a) + (y - elbow) * math.sin(a), elbow + (y - elbow) * math.cos(a) - x * math.sin(a)

    def blended(x, y):
        (tx, ty), w = turned(x, y), upper(y)
        return x + (tx - x) * w, y + (ty - y) * w

    def on(left, point):
        return left + point[0] * scale, foot - point[1] * scale

    heights = [1.6 * i / 32 for i in range(33)]
    for left, place, title in ((34, lambda x, y: (x, y), "undeformed"), (226, blended, "bent by 60 degrees")):
        outline = [on(left, place(-radius, y)) for y in heights] + [on(left, place(radius, y)) for y in reversed(heights)]
        d.path(outline, "solid paper", True)
        for y in heights[::2]:
            w = upper(y)
            d.line(*on(left, place(-radius, y)), *on(left, place(radius, y)), "line thin " + ("light" if w > 0.99 else "quiet" if w < 0.01 else "normal"))
        d.path(outline, "line", True)
        d.text(left - 34, 20, title, "strong")
        d.dot(*on(left, (0, 0)), 5, "solid quiet")
        d.dot(*on(left, (0, elbow)), 5, "solid light")
    d.text(74, foot - 0.25 * scale, "hangs on the foot", "small quiet")
    d.text(74, foot - 0.8 * scale + 4, "on both", "small normal")
    d.text(74, foot - 1.35 * scale, "on the upper joint", "small light")

    # One vertex on the outside of the bend, half and half.
    corner = (-radius, elbow)
    places = [on(226, corner), on(226, turned(*corner))]
    d.line(*places[0], *places[1], "line dash view")
    for p in places:
        d.dot(*p, 4, "solid quiet")
    middle = on(226, blended(*corner))
    d.dot(*middle, 5, "solid view")
    x, y = 290, foot - 0.36 * scale
    d.text(x, y, "one vertex:", "small view")
    d.text(x, y + 16, "where each joint would", "small")
    d.text(x, y + 30, "put it, and half way", "small")
    d.text(x, y + 44, "between the two", "small")
    d.line(x - 5, y - 6, middle[0] + 6, middle[1] + 5, "line thin view")
    reach = math.hypot(blended(*corner)[0], blended(*corner)[1] - elbow)
    for degrees in (60, 90, 180):
        FACTS[f"skin-blend: half way between two joints, {degrees} degrees apart, of the radius is left"] = f"{100 * math.cos(math.radians(degrees) / 2):.0f} %"
    assert abs(reach / radius - math.cos(math.radians(angle) / 2)) < 1e-9
    return d


def steam_cells():
    """A plume from the side: its density without billows (steam_density in
    steam_column.slang), the cells of its light, the steps of a line of sight."""
    d = Drawing(250)
    scale, ground, middle = 150.0, 236, 330
    radius, height = 0.17, 1.45                             # metres
    widens, sways = 2.0, 1.0                                # WIDENS and SWAYS
    x, y = lambda m: middle + m * scale, lambda m: ground - m * scale
    outer = lambda up: radius * (1 + (widens + sways) * up)
    column = lambda up: radius * (1 + widens * up)
    # The denser, the more layers of wash.
    soft = lambda v: v * v * (3 - 2 * v)
    fade = lambda up: soft(min(up / 0.06, 1)) * (1 - up) / (1 + widens * up)
    for level in (0.12, 0.3, 0.5, 0.7):
        ups = [i / 200 for i in range(201) if fade(i / 200) > level]
        # From the middle to where only `level` is left: soft(1 - x^2) = level / fade.
        def reach(share):
            low, high = 0.0, 1.0
            for _ in range(40):
                low, high = ((low + high) / 2, high) if soft((low + high) / 2) < share else (low, (low + high) / 2)
            return math.sqrt(1 - low)
        side = [column(u) * reach(level / fade(u)) for u in ups]
        d.path([(x(-s), y(u * height)) for s, u in zip(side, ups)] + [(x(s), y(u * height)) for s, u in reversed(list(zip(side, ups)))], "wash light", True)
    rows, columns = 16, 4
    for i in range(rows + 1):
        up = i / rows
        d.line(x(-outer(up)), y(up * height), x(outer(up)), y(up * height), "line thin quiet")
    for k in range(columns + 1):
        side = 2 * k / columns - 1
        d.line(x(side * outer(0)), y(0), x(side * outer(1)), y(height), "line thin quiet")
    # A line of sight, and where it enters and leaves the cone.
    eye, climb = (-1.95, 0.42), 0.10
    at = lambda t: (eye[0] + t, eye[1] + climb * t)
    opens = radius * (widens + sways) / height
    ends = [(-eye[0] + s * (radius + opens * eye[1])) / (1 - s * opens * climb) for s in (-1, 1)]
    d.line(x(eye[0]), y(eye[1]), x(at(3.6)[0]), y(at(3.6)[1]), "line view")
    steps, parts = 16, 4
    for i in range(steps):
        t = ends[0] + (ends[1] - ends[0]) * (i + 0.5) / steps
        d.dot(x(at(t)[0]), y(at(t)[1]), 3.4, "solid view" if (i // (steps // parts)) % 2 == 0 else "solid")
    FACTS["steam-cells: the line is inside the cone for, metres"] = round((ends[1] - ends[0]) * math.hypot(1, climb), 2)
    d.dot(x(eye[0]), y(eye[1]), 5)
    d.text(x(eye[0]) - 6, y(eye[1]) + 20, "camera", "small")
    d.text(x(-outer(0.86)) - 14, y(0.86 * height), "cells of light", "small quiet end")
    return d


def rain_walk():
    """Rain from above: the squares that a line of sight crosses, the row of
    drops in each, and the few that are close enough (cs_rain_rows in rain.slang)."""
    d = Drawing(264)
    square, scale = 0.25, 120.0                             # SQUARE; units per metre
    drop, reach, directions, rows_of_pixels = 0.003, 12, 8192, 1080     # DROP, TO, DIRECTIONS
    lens, focus, sway = 0.006, 4, 0.012                     # LENS, FOCUS, SWAY
    pixel = 2 * math.tan(math.radians(30)) / rows_of_pixels             # 60 degrees from top to bottom
    opens = 4 / directions

    def rain_random(x, z):
        m = 0xffffffff
        h = (x * 0x8da6b343 & m) ^ (z * 0xd8163841 & m)
        h = (h ^ (h >> 15)) * 0x2c1b3c6d & m
        h = (h ^ (h >> 12)) * 0x297a2d39 & m
        h ^= h >> 15
        return (h & 2047) / 2048, (h >> 11 & 2047) / 2048

    def row(x, z):
        u, v = rain_random(x, z)
        return (x + 0.1 + 0.8 * u) * square, (z + 0.1 + 0.8 * v) * square

    eye, turn = (0.2, 0.42), math.radians(21)
    way = (math.cos(turn), math.sin(turn))

    def walk(length):
        """The squares in their order: Amanatides and Woo."""
        cell = [math.floor(eye[0] / square), math.floor(eye[1] / square)]
        after = [((cell[k] + 1) * square - eye[k]) / way[k] for k in (0, 1)]
        at = 0
        while at < length:
            yield tuple(cell)
            k = 0 if after[0] < after[1] else 1
            at = after[k]
            after[k] += square / way[k]
            cell[k] += 1

    def met(x, z):
        px, pz = row(x, z)
        ahead = (px - eye[0]) * way[0] + (pz - eye[1]) * way[1]
        beside = abs((px - eye[0]) * way[1] - (pz - eye[1]) * way[0])
        wide = max(pixel * ahead * 1.27, drop + lens * max(1 - ahead / focus, 0))      # for those that look up or down the most, 1.1 / cos(30)
        return ahead > 0 and beside < wide + sway / 4 + opens * ahead

    across, down = 14, 8
    side = square * scale
    left, top = 10, 12
    x, y = lambda m: left + m * scale, lambda m: top + m * scale
    crossed = [c for c in walk(reach) if c[0] < across and c[1] < down]
    for cx, cz in crossed:
        d.box(left + cx * side, top + cz * side, side, side, "wash view")
    for i in range(across + 1):
        d.line(left + i * side, top, left + i * side, top + down * side, "line thin faint")
    for k in range(down + 1):
        d.line(left, top + k * side, left + across * side, top + k * side, "line thin faint")
    end = min((across * square - eye[0]) / way[0], (down * square - eye[1]) / way[1])
    d.line(x(eye[0]), y(eye[1]), x(eye[0] + way[0] * end), y(eye[1] + way[1] * end), "line view")
    for cx in range(across):
        for cz in range(down):
            px, pz = row(cx, cz)
            hit = (cx, cz) in crossed and met(cx, cz)
            d.dot(x(px), y(pz), 5 if hit else 2.2, "solid view" if hit else "solid quiet")
    d.dot(x(eye[0]), y(eye[1]), 5, "solid light")
    all_of_them = list(walk(reach))
    FACTS["rain-walk: squares in the drawing, rows met there"] = (len(crossed), sum(met(*c) for c in crossed))
    FACTS["rain-walk: squares within 12 m, rows met"] = (len(all_of_them), sum(met(*c) for c in all_of_them))
    return d


def ring_shift():
    """From the side: tilted water shows a lamp that level water shows
    somewhere else (find in rings_after.slang)."""
    d = Drawing(250)
    scale, left, water = 112.0, 14, 158
    x, y = lambda m: left + m * scale, lambda m: water - m * scale
    eye, ring, slope, away = (0.0, 1.15), 1.6, -0.15, 2.0       # metres; the slope of the water in the ring
    length = math.hypot(ring - eye[0], eye[1])
    way = ((ring - eye[0]) / length, -eye[1] / length)
    normal = (-slope / math.hypot(slope, 1), 1 / math.hypot(slope, 1))
    turn = 2 * (way[0] * normal[0] + way[1] * normal[1])
    towards = (way[0] - turn * normal[0], way[1] - turn * normal[1])
    lamp = (ring + away * towards[0], away * towards[1])
    image = (lamp[0], -lamp[1])
    found = eye[0] + (image[0] - eye[0]) * eye[1] / (eye[1] - image[1])
    d.box(0, water, WIDTH, 250 - water, "wash")
    d.line(0, water, WIDTH, water)
    d.line(x(eye[0]), y(eye[1]), x(ring), y(0), "line view")
    d.arrow(x(ring), y(0), x(lamp[0]) - 9 * towards[0], y(lamp[1]) + 9 * towards[1], "view")
    d.line(x(eye[0]), y(eye[1]), x(image[0]), y(image[1]), "line thin dash")
    d.line(x(lamp[0]), y(lamp[1]), x(image[0]), y(image[1]), "line thin dash quiet")
    tilt = 0.17
    d.line(x(ring - tilt), y(-slope * tilt), x(ring + tilt), y(slope * tilt))
    d.arrow(x(ring), y(0), x(ring + 0.32 * normal[0]), y(0.32 * normal[1]), "normal")
    d.arrow(x(found) - 6, water + 13, x(ring) + 6, water + 13, "light")
    d.dot(x(eye[0]), y(eye[1]), 5)
    d.dot(x(lamp[0]), y(lamp[1]), 6, "solid light")
    d.dot(x(image[0]), y(image[1]), 6, "wash light")
    d.dot(x(image[0]), y(image[1]), 6, "line light")
    d.dot(x(found), y(0), 4)
    d.text(x(eye[0]) + 10, y(eye[1]) + 2, "camera", "small")
    d.text(x(ring) - 10, water + 19, "ring", "small end")
    d.text(x(found) + 6, water - 9, "lamp in level water", "small")
    d.text(x(lamp[0]) + 1, y(lamp[1]) - 13, "lamp", "small middle")
    d.text(x(image[0]) - 13, y(image[1]) + 14, "its image", "small end")
    FACTS["ring-shift: the light is fetched from so far away, metres"] = round(found - ring, 2)
    return d


def pane_shares(index, cosine):
    """What a pane mirrors: exactly (pane_shares in glass.slang), with one mean
    share for both halves of the light, and with Schlick's fit for that mean."""
    t = math.sqrt(1 - (1 - cosine * cosine) / (index * index))
    halves = [((cosine - index * t) / (cosine + index * t)) ** 2, ((t - index * cosine) / (t + index * cosine)) ** 2]
    both = lambda f: 2 * f / (1 + f)
    return sum(both(f) for f in halves) / 2, both(sum(halves) / 2), both(f_schlick(0.04, cosine)), sum(halves) / 2


def pane():
    """How much light one face of glass throws back, and how much a pane does."""
    d = Drawing(290)
    c = Chart(d, 50, 26, 380, 212, (0, 90), (0, 1))
    c.axes((0, 30, 60, 90), (0, 0.25, 0.5, 0.75, 1), lambda v: f"{v}°", lambda v: f"{100 * v:.0f} %")
    at = lambda v: pane_shares(1.5, max(math.cos(math.radians(v)), 1e-6))
    c.curve(lambda v: at(v)[0], "line view")
    c.curve(lambda v: at(v)[3], "line light")
    d.text(c.x(60), c.y(0.36), "a pane, both faces", "view end")
    d.line(c.x(61), c.y(0.35), c.x(71), c.y(at(71)[0]) - 3, "line thin quiet")
    d.text(c.x(68), c.y(0.03) - 2, "one face", "light")
    d.text(50, 14, "share of the light that is thrown back", "small quiet")
    d.text(430, 280, "angle between the line of sight and the pane’s normal", "small quiet end")
    for v in (0, 45, 65, 75, 85):
        exact, mean, fit, face = at(v)
        FACTS[f"pane at {v} deg, percent: exact, one mean for both halves, Schlick's fit, one face"] = tuple(round(100 * x, 1) for x in (exact, mean, fit, face))
    tenths = [v / 10 for v in range(900)]
    FACTS["pane: Schlick's fit of one face against the exact share, least and most, percent"] = tuple(
        round(100 * f(f_schlick(0.04, math.cos(math.radians(v))) / f_exact(1.5, math.cos(math.radians(v))) - 1 for v in tenths), 1) for f in (min, max))
    FACTS["pane: one mean for both halves is too high by at most, percent of the share"] = round(100 * max(at(v)[1] / at(v)[0] - 1 for v in tenths), 1)
    return d


def sheet():
    """A pane as light sees it: where the ray meets its plane, two dot products
    give the place in the sheet's own space (panes_passed in pane_sheets.slang)."""
    d = Drawing(212)
    corner, a, b = (-1.1, 0.35, 3.4), (1.5, 0.0, -0.9), (0.0, 1.25, 0.0)        # a shop window, seen from the left
    dot = lambda p, q: sum(x * y for x, y in zip(p, q))
    cross = lambda p, q: (p[1] * q[2] - p[2] * q[1], p[2] * q[0] - p[0] * q[2], p[0] * q[1] - p[1] * q[0])
    along = lambda p, q, t: tuple(x + t * y for x, y in zip(p, q))
    area = math.sqrt(dot(cross(a, b), cross(a, b)))
    off = tuple(x / area for x in cross(a, b))
    across, up = (tuple(x / area for x in cross(b, off)), tuple(x / area for x in cross(off, a)))
    row = lambda r: (*r, -dot(r, corner))
    at = lambda r, p: dot(r[:3], p) + r[3]
    seen = lambda p: (128 + 250 * p[0] / p[2], 178 - 250 * (p[1] - 0.1) / p[2])

    pane = [corner, along(corner, a, 1), along(along(corner, a, 1), b, 1), along(corner, b, 1)]
    d.path([seen(p) for p in pane], "wash view", True)
    d.path([seen(p) for p in pane], "line thin quiet", True)
    d.arrow(*seen(pane[0]), *seen(pane[1]), "normal")
    d.arrow(*seen(pane[0]), *seen(pane[3]), "normal")
    origin, ray = (0.75, 0.1, 2.1), (-1.7, 2.1, 1.45)
    t = -at(row(off), origin) / dot(off, ray)
    hit = along(origin, ray, t)
    d.line(*seen(origin), *seen(hit), "line light")
    d.arrow(*seen(hit), *seen(along(origin, ray, 1.4 * t)), "light", "line dash")
    d.dot(*seen(origin), 4, "solid light")
    d.dot(*seen(hit), 4, "solid light")
    d.text(seen(origin)[0] + 2, seen(origin)[1] + 20, "origin", "small light middle")

    x, y = at(row(across), hit), at(row(up), hit)
    left, bottom, side = 270, 178, 130
    d.box(left, bottom - side, side, side, "wash view")
    d.box(left, bottom - side, side, side, "line thin quiet")
    d.line(left, bottom - side, left + side, bottom, "line dash quiet")
    d.arrow(left, bottom, left + side, bottom, "normal")
    d.arrow(left, bottom, left, bottom - side, "normal")
    d.dot(left + x * side, bottom - y * side, 4, "solid light")
    d.text(left + x * side, bottom - y * side - 11, f"{x:.2f}, {y:.2f}", "light middle")
    d.text(left - 6, bottom + 18, "0", "small quiet middle")
    d.text(left + side, bottom + 18, "1", "small quiet middle")
    d.text(left - 12, bottom - side + 6, "1", "small quiet middle")
    d.text(left + side / 2, bottom + 18, "across", "small normal middle")
    d.text(left - 8, bottom - side / 2 + 4, "up", "small normal end")
    d.text(128, 20, "in the world", "strong middle")
    d.text(left + side / 2, 20, "in the sheet’s own space", "strong middle")
    FACTS["sheet: the ray meets it at (across, up)"] = (round(x, 2), round(y, 2))
    return d


def rain_rooms():
    """How far the strongest gust carries rain in (rain_reach in rain_map.h):
    below an awning, below the lintel of a window, and below the roof if
    there were no wall. A street from the side, cut open."""
    d = Drawing(338)
    scale, left, ground = 60.0, 226, 314        # the front wall stands at x = 0
    x, y = lambda m: left + m * scale, lambda m: ground - m * scale
    reach = lambda falls: 0.1 + 0.12 * min(falls, 8)
    roof, ceiling, lintel, sill, wall, bench = 5.0, 2.6, 2.2, 0.9, 0.3, 0.8
    awning, edge, opposite = 2.5, -2.1, -3.2

    def solid(x0, y0, x1, y1):
        d.box(x(x0), y(y1), (x1 - x0) * scale, (y1 - y0) * scale, "wash")
        d.box(x(x0), y(y1), (x1 - x0) * scale, (y1 - y0) * scale)

    d.box(0, ground, WIDTH, 24, "wash")
    d.line(0, ground, WIDTH, ground)
    solid(-3.7, 0, opposite, 4.0)
    d.line(x(opposite), y(awning), x(edge), y(awning))
    solid(0, 0, wall, sill)
    solid(0, lintel, wall, roof)
    d.line(x(wall), y(ceiling), WIDTH, y(ceiling))
    d.line(x(0), y(roof), WIDTH, y(roof))
    d.path([(x(wall), y(bench)), (x(2.7), y(bench)), (x(2.7), y(0))])
    # Rain, and the last drops that get in below each edge.
    for m in (-1.7, -1.25, -0.8, -0.35):
        d.line(x(m - 0.12 * roof / 2), y(roof), x(m + 0.12 * roof / 2 - 0.05), y(0.06), "line thin quiet")
    d.line(x(edge), y(awning), x(edge - reach(awning)), y(0), "line view")
    d.line(x(0), y(lintel), x(reach(lintel - sill)), y(sill), "line view")
    d.line(x(0), y(roof), x(reach(roof - bench)), y(bench), "line thin dash light")
    # What gets wet.
    d.box(x(edge - reach(awning)), y(0) - 2, x(0) - x(edge - reach(awning)), 4, "solid view")
    d.box(x(0), y(sill) - 2, reach(lintel - sill) * scale, 4, "solid view")
    d.box(x(wall), y(bench) - 2, (reach(roof - bench) - wall) * scale, 4, "solid light")
    d.text(x(opposite) + 4, y(awning) - 8, "awning", "small")
    d.text(x(wall) + 8, y(lintel) + 5, "lintel", "small")
    d.text(x(wall) + 8, y(ceiling) - 8, "attic", "small quiet")
    d.text(x(wall) + 8, y(roof) + 18, "roof", "small")
    d.text(x(1.9), y(1.7), "dry", "strong")
    d.text(x(-1.45), y(0) + 18, "wet", "strong")
    d.text(x(opposite) + 8, y(0.12), "dry", "strong")
    d.text(x(0.7), y(bench) - 8, "wet, if there were", "small light")
    d.text(x(0.7), y(bench) + 17, "only a roof", "small light")
    FACTS["rain-rooms: gusts reach under an awning of 2.5 m, metres"] = round(reach(awning), 2)
    FACTS["rain-rooms: over a sill 1.3 m below its lintel, metres"] = round(reach(lintel - sill), 2)
    FACTS["rain-rooms: at the height of the bench, if there were only the roof, metres"] = round(reach(roof - bench), 2)
    return d


def worn_foot():
    """Where a wall meets the ground (looks_of and ground_at in base/ages.cpp
    and aged.slang): places a quarter of a metre apart, the height found below
    each, and what a wall in between takes for its ground. Heights are drawn
    twice as large as lengths."""
    d = Drawing(262)
    along, up, left, zero = 74.0, 148.0, 20, 212
    x, y = lambda m: left + m * along, lambda m: zero - m * up
    long, bottom, step, reach = 5.4, -0.15, 0.25, 0.34
    ground = [(0, 0.0), (1.55, 0.112), (3.40, 0.262), (3.90, 0.412)]      # from here on, this high: road, pavement, two steps
    height = lambda m: [h for start, h in ground if start <= m][-1]
    count = math.ceil(long / step) + 1
    found = [height(long * i / (count - 1)) for i in range(count)]

    def taken(m):                                       # ground_at
        place = min(max(m / long, 0), 1) * (count - 1)
        low = min(int(place), count - 2)
        a, b, part = found[low], found[low + 1], place - low
        return a + (b - a) * part if abs(a - b) < 0.05 else a if part < 0.5 else b

    d.box(x(0), y(1.35), long * along, (1.35 - bottom) * up, "wash")
    fine = [long * i / 540 for i in range(541)]
    d.path([(x(m), y(taken(m) + reach)) for m in fine] + [(x(m), y(taken(m))) for m in reversed(fine)], "wash view", True)
    d.path([(x(m), y(taken(m) + reach)) for m in fine], "line thin view")
    edge = [(x(0) - 14, y(0))]
    for (start, h), before in zip(ground[1:], ground):
        edge += [(x(start), y(before[1])), (x(start), y(h))]
    edge.append((x(long) + 14, y(ground[-1][1])))
    d.path(edge)
    d.line(x(0), y(bottom), x(long), y(bottom), "line thin dash light")
    for i, h in enumerate(found):
        d.dot(x(long * i / (count - 1)), y(h), 3, "solid view")
    d.text(x(0) + 8, y(1.35) + 20, "wall", "small")
    d.text(x(0.3), y(0) + 18, "road", "small")
    d.text(x(1.9), y(0.112) + 18, "pavement", "small")
    d.text(x(4.3), y(0.412) + 18, "steps", "small")
    d.text(x(0.1), y(0.62), "the foot, up to 34 cm", "small view")
    d.text(x(0), y(bottom) + 20, "here the box around the wall ends", "small light")
    worst = max(abs(taken(m) - height(m)) for m in fine if all(abs(m - s) > step / 2 for s, _ in ground[1:]))
    beside = max(abs(m - s) for m in fine for s, _ in ground[1:] if abs(m - s) < step and taken(m) != height(m))
    FACTS["worn-foot: places along 5.4 m of wall"] = count
    FACTS["worn-foot: error away from steps, mm"] = round(1000 * worst, 1)
    FACTS["worn-foot: a step is found at most so far beside its place, cm"] = round(100 * beside, 1)
    return d


def wet_film():
    """Why wet things are darker: light that leaves the ground below a film of
    water at a flat angle is sent down again (SENT_BACK in wet.slang)."""
    d = Drawing(236)
    n, top, ground, dry, wet = 1.33, 92, 186, 74, 268            # the film is drawn thick
    limit = math.degrees(math.asin(1 / n))
    d.box(150, top, WIDTH - 150, ground - top, "wash view")
    d.line(150, top, WIDTH, top, "line view")
    d.line(150, top, 150, ground, "line view")
    d.box(0, ground, WIDTH, 236 - ground, "wash")
    d.line(0, ground, WIDTH, ground)

    def leaves(x, y, degrees, length, kind="light"):
        dx, dy = polar(degrees, length)
        d.arrow(x, y, x + dx, y + dy, kind, head=7)

    # Dry: whatever leaves the ground is seen.
    dx, dy = polar(-35, 118)
    d.arrow(dry + dx, ground + dy, dry, ground, "light", head=7)
    for angle in (-66, -44, -22, 0, 22, 44, 66):
        leaves(dry, ground, angle, 46)
    # Wet: the same directions under water. Up to the limit they get out, bent.
    inside = math.degrees(math.asin(math.sin(math.radians(35)) / n))
    depth = ground - top
    enter = wet - math.tan(math.radians(inside)) * depth
    dx, dy = polar(-35, 70)
    d.arrow(enter + dx, top + dy, enter, top, "light", head=7)
    d.line(enter, top, wet, ground, "line light")
    for angle in (-22, 0, 22, 44):
        x = wet + math.tan(math.radians(angle)) * depth
        d.line(wet, ground, x, top, "line thin light")
        leaves(x, top, math.degrees(math.asin(n * math.sin(math.radians(angle)))), 40)
    for angle in (58, 66):
        half = math.tan(math.radians(angle)) * depth
        d.path([(wet, ground), (min(wet + half, WIDTH), top if wet + half <= WIDTH else ground - (WIDTH - wet) / math.tan(math.radians(angle)))], "line thin light")
        if wet + 2 * half < WIDTH + 170:
            end = min(wet + 2 * half, WIDTH - 2)
            d.arrow(wet + half, top, end, top + (end - wet - half) / math.tan(math.radians(angle)), "light", head=7) if wet + half < WIDTH else None
    d.text(8, 20, "dry", "strong")
    d.text(158, 20, "wet", "strong")
    d.text(156, top + 16, "water", "small view")
    d.text(8, ground + 32, "all of it is seen", "small")
    d.text(WIDTH - 6, ground + 32, "beyond %.0f degrees it goes down again" % limit, "small end")
    # The share of diffuse light that is sent back, by Fresnel's equations.
    steps, out = 20000, 0.0
    for i in range(steps):
        c = (i + 0.5) / steps
        s2 = n * n * (1 - c * c)
        if s2 < 1:
            t = math.sqrt(1 - s2)
            rs, rp = (n * c - t) / (n * c + t), (c - n * t) / (c + n * t)
            out += 2 * c * (1 - (rs * rs + rp * rp) / 2) / steps
    back = 1 - out
    FACTS["wet-film: angle beyond which nothing gets out, degrees"] = round(limit, 1)
    FACTS["wet-film: share of the light that is sent back"] = round(back, 4)
    for a in (0.05, 0.2, 0.5):
        FACTS[f"wet-film: a surface of {a} returns when wet"] = round((1 - back) * a / (1 - back * a), 3)
    return d


def shadow_split():
    """A place that somebody's shadow crosses in a third of a second, as two memories
    know it: a mean of all light, and a mean of what the shadow takes away."""
    def taken(frame):                               # the share that the shadow takes, 0.45 in its middle
        edge = lambda v: min(max(v, 0), 1) ** 2 * (3 - 2 * min(max(v, 0), 1))
        return 0.45 * edge((frame - 10) / 8) * (1 - edge((frame - 30) / 8))

    frames = range(81)
    whole_mean, share_mean, late, in_time = 1.0, 0.0, [], []
    for frame in frames:
        whole_mean += (1 - taken(frame) - whole_mean) / 24
        share_mean += (taken(frame) - share_mean) / 8
        late.append(whole_mean)
        in_time.append(1 - share_mean)
    d = Drawing(268)
    c = Chart(d, 46, 26, 384, 190, (0, 80), (0.4, 1.05))
    c.axes((0, 20, 40, 60, 80), (0.4, 0.6, 0.8, 1), str, lambda v: f"{100 * v:.0f} %")
    c.curve(lambda v: 1 - taken(v), "line")
    for values, color in ((late, "light"), (in_time, "view")):
        d.path([(c.x(frame), c.y(v)) for frame, v in zip(frames, values)], f"line {color}")
    d.line(c.x(0), c.y(1.02), c.x(80), c.y(1.02), "line dash normal")
    d.text(c.x(1), c.y(1.02) - 5, "without the shadow: nothing changes", "small normal")
    d.text(c.x(52), c.y(0.725), "all light in one", "small light")
    d.text(c.x(52), c.y(0.725) + 16, "mean of 24 frames", "small light")
    d.text(c.x(52), c.y(0.525), "only the share of", "small view")
    d.text(c.x(52), c.y(0.525) + 16, "the shadow, of 8", "small view")
    d.text(c.x(1), c.y(0.56), "as it is", "small")
    d.text(430, 258, "frames", "small quiet end")
    d.text(46, 14, "light at one place", "small quiet")
    dark = range(18, 31)
    FACTS["shadow-split: of the shadow is seen at its middle, all in one mean and apart, percent"] = tuple(
        round(100 * (1 - v[24]) / 0.45) for v in (late, in_time))
    FACTS["shadow-split: darkest, in truth, all in one mean, apart, percent of the light"] = tuple(
        round(100 * min(v)) for v in ([1 - taken(f) for f in dark], late, in_time))
    return d


def shadow_way():
    """Where a shadow was a frame ago: from the lamp through the place where the
    thing was, down to the plane of the ground (shadow_came in realtime_paths.slang)."""
    d = Drawing(262)
    ground, lamp, now, step = 226.0, (96.0, 34.0), (214.0, 122.0), 46.0
    before = (now[0] - step, now[1])
    hit = lambda p: (lamp[0] + (p[0] - lamp[0]) * (ground - lamp[1]) / (p[1] - lamp[1]), ground)
    d.line(0, ground, WIDTH, ground)
    for thing, kind, ray, word in ((before, "line dash quiet", "line thin dash quiet", "before"), (now, "line", "line light", "now")):
        d.line(*lamp, *hit(thing), ray)
        d.dot(*thing, 11, "solid paper")
        d.dot(*thing, 11, kind)
        d.text(thing[0] + (-18 if word == "before" else 18), thing[1] + 5, word, "small end quiet" if word == "before" else "small")
    d.dot(*lamp, 8, "solid light")
    d.text(lamp[0] - 16, lamp[1] + 5, "lamp", "light end")
    a, b = hit(before), hit(now)
    d.dot(*a, 5, "solid quiet")
    d.dot(*b, 5, "solid view")
    d.arrow(now[0] - 13, now[1], before[0] + 13, before[1], "normal", "line", 8)
    d.text(before[0] - 18, now[1] + 23, "its way back", "small normal end")
    d.arrow(b[0], ground + 14, a[0], ground + 14, "view", "line", 8)
    d.text((a[0] + b[0]) / 2, ground + 32, "the shadow’s way back", "small view middle")
    FACTS["shadow-way: the shadow goes farther than the thing by a factor of"] = round((b[0] - a[0]) / step, 2)
    return d


def through_drop(lean, way):
    """A direction (towards the pane, along it) after the round side of a drop that
    leans by `lean`, and after the flat one; None: it does not get out
    (through_drop in pane_drops.slang)."""
    def bend(way, normal, into):
        cosine = -(way[0] * normal[0] + way[1] * normal[1])
        k = 1 - (1 - cosine * cosine) / (into * into)
        if cosine <= 0 or k <= 0:
            return None
        return tuple(w / into + (cosine / into - math.sqrt(k)) * n for w, n in zip(way, normal))
    inside = bend(way, (-math.sqrt(1 - lean * lean), lean), 1.333)
    return inside, inside and bend(inside, (-1.0, 0.0), 1 / 1.333)


def stays_inside(slant):
    """The share of a drop in which light that comes at a slant does not get out through the flat side."""
    inside = count = 0
    for i in range(-50, 51):
        for j in range(-50, 51):
            x, y = 0.92 * i / 50, 0.92 * j / 50
            if i * i + j * j >= 2500:
                continue
            count += 1
            round_side, way = (x, y, math.sqrt(1 - x * x - y * y)), (math.sin(slant), 0.0, -math.cos(slant))
            cosine = -sum(a * b for a, b in zip(round_side, way))
            if cosine <= 0:                 # the far side, turned away
                continue
            turned = cosine / 1.333 - math.sqrt(1 - (1 - cosine * cosine) / 1.333 ** 2)
            bent = [w / 1.333 + turned * n for w, n in zip(way, round_side)]
            inside += 1.333 * math.hypot(bent[0], bent[1]) >= 1
    return inside / count


def drop_lens():
    """Level lines of sight through a drop on a pane, cut open: its surface is a
    piece of a ball, and at its rim it leans by a sine of 0.92."""
    d = Drawing(250)
    middle, radius, flat = 125.0, 74.0, 170.0
    ball = radius / 0.92
    centre = flat + ball * math.sqrt(1 - 0.92 ** 2)
    front = lambda y: centre - math.sqrt(ball * ball - y * y)
    rim = [(front(y), middle + y) for y in [radius * k / 40 for k in range(-40, 41)]]
    d.path([*rim], "wash view", True)
    d.path(rim, "line view")
    d.box(flat, 8, 12, 234, "wash")
    d.line(flat, 8, flat, 242, "line thin quiet")
    d.line(flat + 12, 8, flat + 12, 242, "line thin quiet")
    for share in (-0.95, -0.66, -0.36, 0.36, 0.66, 0.95):
        y = share * radius
        inside, out = through_drop(0.92 * share, (1.0, 0.0))
        start = (front(y), middle + y)
        d.line(40, start[1], *start, "line light")
        steps = (flat - start[0]) / inside[0]
        back = (flat, start[1] + steps * inside[1])
        d.line(*start, *back, "line light")
        if out is None:
            d.dot(*back, 4, "solid quiet")
            continue
        far = (WIDTH - 24 - flat - 12) / out[0]
        d.arrow(flat + 12, back[1], flat + 12 + far * out[0], back[1] + far * out[1], "light", "line", 7) if abs(back[1] + far * out[1] - middle) < 112 else d.line(
            flat + 12, back[1], flat + 12 + 105 * out[0] / abs(out[1]) * 1.0, back[1] + 105 * math.copysign(1, out[1]), "line light")
    d.text(8, middle + 5, "eye", "light")
    d.text(flat - 34, 24, "drop", "view end")
    d.text(flat + 20, 24, "glass", "small quiet")
    d.text(WIDTH - 6, 236, "the room", "small quiet end")
    crossing = []
    for share in (0.1, 0.36, 0.66):
        inside, out = through_drop(0.92 * share, (1.0, 0.0))
        y = share * radius
        back = y + (flat - front(y)) / inside[0] * inside[1]
        crossing.append(round(-back / (out[1] / out[0]) / radius, 1))
        FACTS[f"drop-lens: seen {share} from the middle to the rim, the line of sight turns by, degrees"] = round(math.degrees(math.atan2(-out[1], out[0])), 1)
    FACTS["drop-lens: lines cross behind the glass at, in radii of the drop"] = crossing
    inside, out = through_drop(0.92 * 0.999, (1.0, 0.0))
    FACTS["drop-lens: at the very rim light gets out as well, turned by, degrees"] = round(math.degrees(math.atan2(-out[1], out[0])))
    for slant in (30, 45, 60):
        FACTS[f"drop-lens: seen at {slant} degrees, light stays inside in this share of the drop, percent"] = round(100 * stays_inside(math.radians(slant)))
    return d


def pool_light():
    """The sun through waves: each ray bent by Snell's law at the slope where it comes in, and below it how much
    light the bottom gets, from how close neighbouring rays land."""
    d = Drawing(300)
    n, per_metre, deep, level, left, right = 1.333, 420.0, 0.45, 62.0, 14.0, WIDTH - 14.0
    length, steep = 0.27, 0.19                          # of the wave: metres, slope
    turn = 2 * math.pi / length
    height = lambda x: steep / turn * math.cos(turn * x)
    slope = lambda x: -steep * math.sin(turn * x)
    sun = (math.sin(math.radians(18)), -math.cos(math.radians(18)))      # the way it goes, y up

    def lands(x):
        lean = slope(x)
        size = math.hypot(lean, 1)
        nx, ny = -lean / size, 1 / size
        towards = -(sun[0] * nx + sun[1] * ny)
        inside = math.sqrt(1 - (1 - towards ** 2) / n ** 2)
        way = ((sun[0] + (towards - n * inside) * nx) / n, (sun[1] + (towards - n * inside) * ny) / n)
        return x + (height(x) + deep) * way[0] / -way[1]

    px = lambda x: left + x * per_metre
    py = lambda y: level - y * per_metre * 0.42
    width = (right - left) / per_metre
    d.path([(px(width * k / 200), py(height(width * k / 200) * 6)) for k in range(201)], "line view")
    d.line(left, py(-deep), right, py(-deep), "line")
    for k in range(-12, 60):
        x = k * 0.018
        land = lands(x)
        if not 0 <= x <= width:
            continue
        up = 46 / per_metre / 0.42
        d.line(px(x - up * math.tan(math.radians(18)) * 0.42), 10, px(x), py(height(x) * 6), "line thin light")
        if 0 <= land <= width:
            d.line(px(x), py(height(x) * 6), px(land), py(-deep), "line thin light")
    # How much light lands on each centimetre, against still water.
    bins, fine = 90, 24000
    count = [0.0] * bins
    for k in range(fine):
        x = -0.3 + (width + 0.6) * (k + 0.5) / fine
        at = lands(x) / width * bins
        if 0 <= at < bins:
            count[int(at)] += (width + 0.6) / fine / (width / bins)
    base, scale = 286.0, 15.0
    d.line(left, base - scale, right, base - scale, "line dash")
    d.path([(left + (k + 0.5) * (right - left) / bins, base - scale * min(c, 7.0)) for k, c in enumerate(count)], "line view")
    d.text(left + 4, 25, "sun", "light small")
    d.text(right - 2, py(-deep) - 6, "the ground", "quiet small end")
    d.text(right - 2, base - scale - 5, "as below still water", "quiet small end")
    FACTS["pool-light: mean light on the ground, brightest, darkest, times still water"] = (round(sum(count) / bins, 2), round(max(count), 1), round(min(count), 2))
    return d


def drip_times():
    """A string of drops: the height of each over time, and what a pixel asks
    that looks past it at one height (drip_at in drips.slang)."""
    d = Drawing(276)
    c = Chart(d, 52, 26, 366, 204, (0, 1.2), (0, 2.65))
    c.axes((0, 0.4, 0.8, 1.2), (0, 1, 2), lambda v: f"{v:g} s", lambda v: f"{v:g} m")
    top, now, at = 2.65, 0.95, 1.2
    falls = math.sqrt(2 * (top - at) / 9.81)
    starts = [-0.62, -0.49, -0.335, -0.22, -0.06, 0.07, 0.18, 0.33, 0.407, 0.60, 0.73, 0.88, 1.0, 1.11]
    for start in starts:
        points = [(start + t / 100, top - 4.905 * (t / 100) ** 2) for t in range(0, 74) if 0 <= start + t / 100 <= 1.2 and top - 4.905 * (t / 100) ** 2 >= 0]
        if len(points) > 1:
            d.path([(c.x(a), c.y(b)) for a, b in points], "line view" if abs(start + falls - now) < 0.02 else "line thin quiet")
    d.line(c.x(0), c.y(at), c.x(1.2), c.y(at), "line dash light")
    d.line(c.x(now), c.y(0), c.x(now), c.y(top), "line dash normal")
    d.dot(c.x(now), c.y(at), 5, "solid light")
    d.dot(c.x(now - falls), c.y(top), 5, "solid view")
    d.text(c.x(0) + 6, c.y(at) - 7, "the height at which a pixel looks", "small light")
    d.text(c.x(now), 14, "now", "normal middle")
    d.text(c.x(now - falls), 14, "let go", "view middle")
    d.arrow(c.x(now), c.y(0) - 9, c.x(now - falls), c.y(0) - 9, "view", "line", 8)
    d.text((c.x(now) + c.x(now - falls)) / 2, c.y(0) - 17, f"{falls:.2f} s", "small view middle")
    FACTS["drip-times: to fall from 2.65 to 1.2 m takes, s"] = round(falls, 2)
    FACTS["drip-times: to the ground, s; speed there, m/s"] = (round(math.sqrt(2 * top / 9.81), 2), round(math.sqrt(2 * top * 9.81), 1))
    return d


def glow_colors():
    """The light of something that glows, by its temperature: Planck's law at one wavelength for each colour (glow_of in
    sparks.slang), and the way of a spark from a fire along it (spark_light)."""
    d = Drawing(290)
    c = Chart(d, 44, 34, 372, 206, (1000, 1800), (0, 8))

    def planck(wave, kelvin):
        return (wave / 610e-9) ** -5 * (math.exp(0.014388 / (610e-9 * 1500)) - 1) / (math.exp(0.014388 / (wave * kelvin)) - 1)

    waves = {"red": 610e-9, "green": 550e-9, "blue": 465e-9}
    c.axes((1000, 1200, 1400, 1600, 1800), (0, 2, 4, 6, 8), lambda v: f"{v} K", lambda v: f"{v:g}")
    for kind, wave, words, at in (("line light", waves["red"], "red", 1660), ("line normal", waves["green"], "green", 1722), ("line view", waves["blue"], "blue", 1745)):
        c.d.path([(c.x(t), c.y(planck(wave, t))) for t in range(1000, 1801, 5) if planck(wave, t) <= 8], kind)
        d.text(c.x(at) - 12, c.y(planck(wave, at)) - 8, words, "small end " + kind.split()[1])
    for share, words in ((0, "born"), (0.5, "half its life"), (1, "goes out")):      # spark_light
        kelvin = 1750 - 620 * share ** 1.4
        d.line(c.x(kelvin), c.y(0), c.x(kelvin), c.y(8) + 4, "line dash quiet")
        d.text(c.x(kelvin), 24, words, "small middle")
        FACTS[f"glow-colors: a spark that {words}: K; red, green, blue"] = (round(kelvin), *(round(planck(w, kelvin), 3) for w in waves.values()))
    FACTS["glow-colors: red light at 1900 K, times that at 1500 K"] = round(planck(waves["red"], 1900), 1)
    return d


def bent_way():
    """One recorded stride after the other, on a straight street and on ours: where the feet stand, from above."""
    scale, stride = 34.0, 1.214                        # units a metre; metres that the recorded stride covers
    feet = ((0.59, 0.076), (1.18, -0.071))             # right and left foot within a stride, as recorded: metres ahead, and to the right
    d = Drawing(300)
    corners = [(-0.56, -9.2), (-1.20, -12.0), (-1.36, -14.0), (-1.50, -15.8), (-2.10, -17.0), (-3.5, -17.45), (-5.8, -17.5), (-10.8, -17.5)]   # x, z: walker.cpp

    def spline(p, t):                                  # as in tools/mesh_builder.cpp
        return tuple(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - e) * t * t + (3 * b - a - 3 * c + e) * t ** 3) for a, b, c, e in zip(*p))

    way = [spline([corners[max(i - 1, 0)], corners[i], corners[i + 1], corners[min(i + 2, len(corners) - 1)]], k / 60) for i in range(1, len(corners) - 2) for k in range(60)]
    along = [0.0]
    for a, b in zip(way, way[1:]):
        along.append(along[-1] + math.dist(a, b))

    def place(metres):
        i = min(max(next((k for k, m in enumerate(along) if m >= metres), len(along) - 1), 1), len(along) - 1)
        t = (metres - along[i - 1]) / (along[i] - along[i - 1])
        return tuple(a + (b - a) * t for a, b in zip(way[i - 1], way[i]))

    def heading(metres):                               # of the walk: a unit vector ahead
        a, b = place(max(metres - 0.25, 0.0)), place(min(metres + 0.25, along[-1] - 0.01))
        length = math.dist(a, b)
        return (b[0] - a[0]) / length, (b[1] - a[1]) / length

    def foot(x, y, ahead, kind):
        """A sole 30 cm long, drawn twice as wide as it is for the eye."""
        side, points = (-ahead[1], ahead[0]), []
        for k in range(20):
            a = 2 * math.pi * k / 20
            f, w = 0.15 * math.cos(a) * scale * 1.2, (0.060 + 0.014 * math.cos(a)) * math.sin(a) * scale * 1.2
            points.append((x + ahead[0] * f + side[0] * w, y + ahead[1] * f + side[1] * w))
        d.path(points, kind, True)

    total = min(along[-1] - 0.3, 5.3 * stride)
    left, bottom = 70, 262
    d.text(left, 20, "as recorded", "strong middle")
    d.line(left, bottom, left, bottom - total * scale, "line dash quiet")
    ours = lambda p: (416 + (p[0] - way[0][0]) * scale, bottom + (p[1] - way[0][1]) * scale)
    d.text(300, 20, "along our way", "strong middle")
    d.path([ours(place(total * k / 80)) for k in range(81)], "line dash quiet")
    marked = 4 * stride + feet[1][0]
    for n in range(6):
        for ahead, across in feet:
            m = n * stride + ahead
            if m > total:
                continue
            kind = "solid view" if m == marked else "solid quiet"
            foot(left + across * scale, bottom - m * scale, (0, -1), kind)
            x, z = place(m)
            fx, fz = heading(m)
            foot(*ours((x - fz * across, z + fx * across)), (fx, fz), kind)
    d.text(left + 14, bottom - marked * scale + 5, f"{marked:.2f} m", "small view")
    x, y = ours(place(marked))
    d.text(x, y + 34, f"{marked:.2f} m", "small view middle")
    d.text(left, bottom + 24, "straight ahead", "small quiet middle")
    d.text(300, bottom + 24, "around the corner", "small quiet middle")
    turned = math.degrees(math.atan2(-heading(marked)[0], -heading(marked)[1]))
    FACTS["bent-way: the marked step is turned by, degrees"] = round(turned)
    return d


def footfalls():
    """Which foot is on the ground when: a cat (tools/cat/main.cpp) and a person (tools/night_alley/walker.cpp), on the same clock."""
    d = Drawing(300)
    left, right, seconds = 118, 424, 2.5
    x = lambda t: left + (right - left) * t / seconds
    cat = [("right hind", 0.0, 0.65), ("right fore", 0.20, 0.69), ("left hind", 0.50, 0.65), ("left fore", 0.70, 0.69)]   # comes down, stands: in strides
    person = [("right", 0.0, 0.62), ("left", 0.5, 0.62)]
    top = 34
    for title, stride, feet, kind in (("a cat, 0.5 m/s", 0.8, cat, "solid view"), ("a person, 1 m/s", 1.25, person, "solid light")):
        d.text(left, top - 12, title, "strong")
        for name, down, stands in feet:
            d.text(left - 10, top + 12, name, "small end")
            d.line(left, top + 8, right, top + 8, "line thin faint")
            for n in range(-1, 5):
                a, b = max((n + down) * stride, 0.0), min((n + down + stands) * stride, seconds)
                if b > a:
                    d.box(x(a), top + 1, x(b) - x(a), 14, kind, 3)
            top += 24
        top += 34
    base = top - 22
    d.line(left, base, right, base, "line thin quiet")
    for i in range(6):
        d.line(x(i * 0.5), base, x(i * 0.5), base + 5, "line thin quiet")
        d.text(x(i * 0.5), base + 22, f"{num(i * 0.5)}", "small quiet middle")
    d.text((left + right) / 2, base + 42, "seconds", "small quiet middle")
    # How many paws carry the cat, and for how much of the time.
    counts = {}
    for i in range(2000):
        t = i / 2000
        n = sum(1 for _, down, stands in cat if (t - down) % 1 < stands)
        counts[n] = counts.get(n, 0) + 1
    FACTS["footfalls: per cent of the time on so many paws"] = {n: round(c / 20) for n, c in sorted(counts.items())}
    return d


def look_at_somebody():
    """Eyes and head of somebody who looks at a visitor, 40 degrees to the side, for 1.4 seconds: the formulas of src/base/glances.cpp."""
    d = Drawing(310)
    aside, lasts, seconds = 40.0, 1.4, 3.0
    left, right, top, bottom = 52, 424, 30, 230
    x = lambda t: left + (right - left) * t / seconds
    y = lambda degrees: bottom - (bottom - top) * (degrees + 30) / 80

    def ease(v):
        v = min(max(v, 0.0), 1.0)
        return v * v * v * (10 + v * (6 * v - 15))

    begins = 0.2                       # so that one sees how it was before
    share = lambda t, waits, takes: ease((t - begins - waits) / takes) * (1 - ease((t - begins - lasts - waits) / takes))
    head = lambda t: 35 * math.tanh(0.65 * aside / 35) * share(t, 0.2, 0.8)

    def eye(t):
        wanted, own = min(aside - head(t), 30), -head(t)
        return own + (wanted - own) * share(t, 0, 0.023 + 0.0027 * (wanted - own))

    for degrees in range(-20, 41, 20):
        d.line(left, y(degrees), right, y(degrees), "line thin faint")
        d.text(left - 8, y(degrees) + 5, str(degrees), "small quiet end")
    d.text(left - 40, top - 12, "degrees to the side", "small quiet")
    moments = [seconds * i / 600 for i in range(601)]
    d.path([(x(t), y(aside)) for t in (0, seconds)], "line thin dash quiet")
    d.text(right, y(aside) - 7, "the visitor", "small quiet end")
    for curve, kind in ((lambda t: head(t) + eye(t), "line normal"), (head, "line light"), (eye, "line view")):
        d.path([(x(t), y(curve(t))) for t in moments], kind)
    d.text(x(0.35), y(45), "where they look", "small normal")
    d.text(x(1.58), y(-14), "the eyes", "small view end")
    d.text(x(2.12), y(19), "the head", "small light")
    for i in range(7):
        d.line(x(i * 0.5), bottom, x(i * 0.5), bottom + 5, "line thin quiet")
        d.text(x(i * 0.5), bottom + 22, num(i * 0.5), "small quiet middle")
    d.text((left + right) / 2, bottom + 42, "seconds", "small quiet middle")
    there = next(t for t in moments if head(t) + eye(t) > aside - 1)
    FACTS["look-at-somebody: seconds until the look is there, the head's part in degrees"] = (round(there - begins, 2), round(max(map(head, moments)), 1))
    return d


def town_axes(d, top, bottom, left, right, most, ticks, unit):
    """1 to 64 copies, each step twice as many; upwards from 0 to `most`. Returns where a pair of numbers lies."""
    x = lambda copies: left + (right - left) * math.log2(copies) / 6
    y = lambda value: bottom - (bottom - top) * value / most
    d.line(left - 12, bottom, right + 12, bottom, "line thin quiet")
    for tick in ticks:
        d.line(left - 12, y(tick), right + 12, y(tick), "line thin faint")
        d.text(left - 18, y(tick) + 5, f"{tick:g}", "small quiet end")
    for copies in (1, 4, 16, 64):
        d.line(x(copies), bottom, x(copies), bottom + 5, "line thin quiet")
        d.text(x(copies), bottom + 20, str(copies), "small quiet middle")
    d.text((left + right) / 2, bottom + 40, "lanes", "small quiet middle")
    d.text(left - 18, top - 16, unit, "small quiet")
    return lambda copies, value: (x(copies), y(value))


# The night lane, counted by the program: triangles where they stand, and each part of a mesh once.
LANE_PLACED, LANE_ONCE, TRIANGLE_BYTES, MOST_TRIANGLES, MOST_IN_THE_WORLD = 457604, 317726, 96, 1 << 23, 1 << 20


def town_triangles():
    """The table of triangles in one piece over the number of lanes: one entry for each that stands
    in the world, until there are more than 2^23; or one for each of a mesh (compact_triangles.cpp)."""
    d = Drawing(300)
    mib = lambda triangles: triangles * TRIANGLE_BYTES / 2 ** 20
    at = town_axes(d, 40, 240, 66, 420, 800, (200, 400, 600, 800), "MiB")
    last = MOST_TRIANGLES / LANE_PLACED             # so many lanes fit
    steps = [2 ** (i / 8) for i in range(0, 49)]
    d.path([at(n, mib(n * LANE_PLACED)) for n in steps if n < last] + [at(last, mib(MOST_TRIANGLES))], "line light")
    x, y = at(last, mib(MOST_TRIANGLES))
    d.line(x, y, x, at(1, 110)[1], "line thin dash light")
    d.dot(x, y, 4, "solid light")
    beside = at(9, 0)[0] - 8
    d.text(beside, at(1, 520)[1], "one for each", "small light end")
    d.text(beside, at(1, 520)[1] + 18, "that stands somewhere", "small light end")
    d.text(x + 8, y + 40, f"lane {math.floor(last) + 1}:", "small light")
    d.text(x + 8, y + 58, "no table at all", "small light")
    share = MOST_IN_THE_WORLD / LANE_PLACED         # from here on repeated things are kept once
    d.path([at(n, mib(LANE_ONCE)) for n in (1, 64)], "line view")
    d.text(420, at(64, mib(LANE_ONCE))[1] - 8, "one for each of a mesh", "small view end")
    FACTS["town-triangles: MiB for one lane, each placed / once"] = (round(mib(LANE_PLACED), 1), round(mib(LANE_ONCE), 1))
    FACTS["town-triangles: the first lane that is too many; lanes up to which all lie in the world"] = (math.floor(last) + 1, round(share, 2))
    return d


def town_gbuffer():
    """What the G-buffer takes on an RTX 3080, 1280x720 pixels: measured (tools/measure/copies.py)."""
    drawn, traced = GBUFFER_DRAWN, GBUFFER_TRACED
    d = Drawing(300)
    at = town_axes(d, 40, 240, 66, 420, 3, (1, 2, 3), "ms")
    for values, color in ((drawn, "light"), (traced, "view")):
        d.path([at(n, v) for n, v in values.items()], f"line {color}")
        for n, v in values.items():
            d.dot(*at(n, v), 4, f"solid {color}")
    x, y = at(16, drawn[16])
    d.text(x - 8, y - 12, "every triangle in view drawn", "small light end")
    x, y = at(64, traced[64])
    d.text(x, y - 16, "one ray per pixel", "small view end")
    FACTS["town-gbuffer: 64 lanes, drawn / traced"] = (drawn[64], traced[64])
    return d


# Milliseconds, by the number of lanes.
GBUFFER_DRAWN = {1: 0.18, 4: 0.38, 16: 0.90, 64: 2.61}
GBUFFER_TRACED = {1: 0.28, 4: 0.28, 16: 0.28, 64: 0.28}


# What happens before the first picture of the lane, in milliseconds: name, how long. Measured with
# tools/measure/opening.py, RTX 3080 and six cores, everything in its cache.
OPENING_BEFORE = (("Vulkan", 195), ("the file", 221), ("where rain falls", 132), ("to the card", 99), ("where water drips", 74), ("shaders, lamps, the rest", 78),
                  ("triangles in one piece", 131), ("NVIDIA's network", 460), ("first frame", 40))
# And now: name, when it begins, how long.
OPENING_NOW = (("Vulkan", 0, 195), ("shaders", 215, 45), ("NVIDIA's network", 195, 355), ("the file", 195, 141), ("rain: where it falls and drips", 336, 167),
               ("lamps, triangles", 336, 25), ("to the card", 336, 175), ("first frame", 550, 40))


def opening_order():
    """The same work, one thing after the other and side by side: a row for each step."""
    left, scale, row, high = 4, 300 / 1440, 19, 13
    x = lambda ms: left + ms * scale
    d = Drawing(56 + row * (len(OPENING_BEFORE) + len(OPENING_NOW)))
    before, now = sum(length for _, length in OPENING_BEFORE), max(start + length for _, start, length in OPENING_NOW)

    def bar(y, start, length, words, color):
        for kind in ("solid paper", f"wash {color}", f"line thin {color}"):
            d.box(x(start), y, length * scale, high, kind)
        d.text(x(start + length) + 6, y + 11, words, "small")

    d.text(0, 16, f"before: {before} ms", "strong light")
    at, y = 0, 24
    for words, length in OPENING_BEFORE:
        bar(y, at, length, words, "light")
        at, y = at + length, y + row
    d.text(0, y + 18, f"now: {now} ms", "strong view")
    y += 26
    for words, start, length in OPENING_NOW:
        bar(y, start, length, words, "view")
        y += row
    FACTS["opening-order: before, now"] = (before, now)
    return d


def town_plan():
    """The plan of the quarter, read from the program that builds it: every row of fronts, the houses behind them, and the way
    of the camera (tools/town/houses.cpp, assets/models/town/flight.txt)."""
    root = Path(__file__).resolve().parents[2]
    source = (root / "tools/town/houses.cpp").read_text(encoding="utf-8")
    known = dict(re.findall(r"(k\w+) = (-?[\d.]+)f?[,;]", (root / "tools/town/town.h").read_text(encoding="utf-8")))
    known.update({"x0": known["kWestX1"], "sx0": known["kSquareX0"], "sx1": known["kSquareX1"], "lx0": known["kLongX0"], "lx1": known["kLongX1"]})
    number = lambda word: float(known.get(word.strip(), word.strip().rstrip("f")))
    pairs = lambda name: [[number(w) for w in m] for m in re.findall(name + r"\(\{([^,{}]+), ([^,{}]+)\}, \{([^,{}]+), ([^,{}]+)\}", source)]
    d = Drawing(424)
    scale = 1.68
    at = lambda x, z: (156 + scale * x, 354 + scale * z)
    deep = 9
    fronts, blocks = pairs("    row"), pairs("    behind")
    for x0, z0, x1, z1 in blocks:
        a, b = at(x0, z0), at(x1, z1)
        d.box(a[0], a[1], b[0] - a[0], b[1] - a[1], "wash faint")
    for x0, z0, x1, z1 in fronts:                      # whoever goes that way has the street on the right
        length = math.hypot(x1 - x0, z1 - z0)
        ux, uz = (x1 - x0) / length, (z1 - z0) / length
        corners = [at(x0, z0), at(x1, z1), at(x1 + uz * deep, z1 - ux * deep), at(x0 + uz * deep, z0 - ux * deep)]
        d.path(corners, "wash", True)
        d.line(*corners[0], *corners[1], "line")
    lane = [(-11.2, -16), (-2.2, -16), (-2.2, 6), (2.2, 6), (2.2, -16), (11.2, -16)]
    d.path([at(x, z) for x, z in lane], "line light")
    d.line(*at(-11.2, -21.5), *at(11.2, -21.5), "line light")
    for z in (float(known["kTrainZ0"]), float(known["kTrainZ1"])):
        d.line(*at(-60, z), *at(100, z), "line thin quiet")
    way = [tuple(map(float, line.split()[1:4:2])) for line in (root / "assets/models/town/flight.txt").read_text(encoding="utf-8").splitlines() if line.strip() and not line.startswith("#")]
    d.path([at(x, z) for x, z in way], "line thin dash view")
    d.dot(*at(*way[0]), 4, "solid view")
    for x, z, words, kind in ((-12, 37, "the lane", "small light"), (38, -11, "square", "small middle"), (56, -72, "long street", "small"), (-42, -111, "back street", "small"), (60, -140, "railway", "small quiet")):
        d.text(*at(x, z), words, kind)
    a, b = at(56, -200), at(106, -200)
    d.line(*a, *b, "line thin")
    d.text(a[0], a[1] - 8, "50 m", "small")
    total = sum(math.hypot(x1 - x0, z1 - z0) for x0, z0, x1, z1 in fronts)
    FACTS["town-plan: rows, metres of fronts"] = (len(fronts), round(total))
    return d


# ---- The sky --------------------------------------------------------------------

def sunlight_left(degrees, wave):
    """The share of sunlight of one colour (micrometres) that reaches the ground, the sun standing so high.
    The air is that of src/base/air.cpp: molecules, haze of optical depth 0.1, ozone."""
    earth, top, steps = 6360.0, 100.0, 2000
    up = math.sin(math.radians(degrees))
    way = -earth * up + math.sqrt(earth * earth * (up * up - 1) + (earth + top) ** 2)
    molecules, haze = 1.24062e-3 * wave ** -4, 0.1 / 1.2 * (wave / 0.55) ** -0.94
    ozone = {0.620: 40.225e-26, 0.530: 24.47e-26, 0.450: 1.949e-26}[wave] * 300 * 2.687e20 / 15
    lost = 0.0
    for i in range(steps):
        a, b = (i / steps) ** 2, ((i + 1) / steps) ** 2
        t = way * (a + b) / 2
        h = math.sqrt(earth * earth + t * t + 2 * earth * up * t) - earth
        lost += (molecules * math.exp(-h / 8) + haze * math.exp(-h / 1.2) + ozone * max(0, 1 - abs(h - 25) / 15)) * way * (b - a)
    return math.exp(-lost)


def sun_colours():
    """How much of the sun's light is left after its way through the air, over its height in the sky."""
    d = Drawing(300)
    left, right, top, bottom = 58, 424, 34, 240
    x = lambda degrees: left + (right - left) * degrees / 60
    y = lambda share: bottom - (bottom - top) * share
    d.line(left, bottom, right, bottom, "line thin quiet")
    for share in (0.25, 0.5, 0.75, 1.0):
        d.line(left, y(share), right, y(share), "line thin faint")
        d.text(left - 8, y(share) + 5, f"{share:.0%}", "small quiet end")
    for degrees in (0, 10, 20, 30, 40, 50, 60):
        d.line(x(degrees), bottom, x(degrees), bottom + 5, "line thin quiet")
        d.text(x(degrees), bottom + 20, str(degrees), "small quiet middle")
    d.text((left + right) / 2, bottom + 42, "height of the sun, degrees", "small quiet middle")
    # Each name beside its own curve, where the curves lie far enough apart: at so many degrees, so far above or below.
    for wave, color, name, words, off in ((0.450, "view", "blue light", 46, 22), (0.530, "normal", "green", 30, 18), (0.620, "light", "orange", 46, -9)):
        d.path([(x(i / 2), y(sunlight_left(i / 2, wave))) for i in range(121)], f"line {color}")
        d.text(x(words), y(sunlight_left(words, wave)) + off, name, f"small {color} middle")
    for degrees in (60, 5, 1):
        FACTS[f"sun-colours: orange, green, blue light left, sun at {degrees} degrees"] = tuple(round(sunlight_left(degrees, w), 3) for w in (0.620, 0.530, 0.450))
    return d


def cloud_maps():
    """Three maps of clouds take turns (cloud_turn, cloud_blend in src/base/clouds.cpp): how much each of them shows,
    over the number of the frame."""
    frames, shown = 256, 4 * 256
    d = Drawing(286)
    left, right, row, high = 84, 424, 74, 46
    x = lambda frame: left + (right - left) * frame / shown
    older, newer, making = 0, 1, 2
    share = {0: [], 1: [], 2: []}
    made = []
    for frame in range(shown):
        done = frame % frames
        if frame and done == 0:
            older, newer, making = newer, making, older
        blend = done / frames
        for m in share:
            share[m].append((1 - blend) if m == older else blend if m == newer else 0.0)
        if done == 0:
            made.append((making, frame))
    for m in share:
        base = 24 + row * m + high
        d.text(left - 14, base - high / 2 + 5, f"map {'ABC'[m]}", "small end")
        d.path([(x(0), base)] + [(x(f), base - high * s) for f, s in enumerate(share[m])] + [(x(shown), base)], "wash view", True)
        d.path([(x(f), base - high * s) for f, s in enumerate(share[m])], "line view")
        d.line(left, base, right, base, "line thin quiet")
    for m, frame in made:
        base = 24 + row * m + high
        d.box(x(frame) + 1, base - 15, x(frames) - x(0) - 2, 13, "wash light")
        d.text(x(frame + frames / 2), base - 20, "being made", "small light middle")
    base = 24 + row * 2 + high
    for i in range(5):
        d.line(x(i * frames), 14, x(i * frames), base + 8, "line thin faint")
        d.text(x(i * frames), base + 26, f"{i * frames}", "small quiet middle")
    d.text((left + right) / 2, base + 46, "frame", "small quiet middle")
    # What is shown is as old as the mean of both maps.
    FACTS["cloud-maps: seconds a map takes at 60 frames per second; oldest sky shown"] = (round(frames / 60, 2), round(2 * frames / 60, 2))
    return d


def cloud_square():
    """How many pixels of a picture 1920 wide a texel of the clouds' map covers, over the height in the sky: with rows and columns
    (2048 x 512) and as a square (cloud_map_place in src/base/shaders/cloud_map.slang)."""
    side, finer, pixel = 1536, 1.5, 2 * math.tan(math.radians(30)) / 1080
    d = Drawing(300)
    left, right, top, bottom = 58, 424, 30, 240
    x = lambda degrees: left + (right - left) * degrees / 80
    y = lambda pixels: bottom - (bottom - top) * pixels / 5
    d.line(left, bottom, right, bottom, "line thin quiet")
    for pixels in range(1, 6):
        d.line(left, y(pixels), right, y(pixels), "line thin faint")
        d.text(left - 8, y(pixels) + 5, str(pixels), "small quiet end")
    for degrees in range(0, 81, 20):
        d.line(x(degrees), bottom, x(degrees), bottom + 5, "line thin quiet")
        d.text(x(degrees), bottom + 20, str(degrees), "small quiet middle")
    d.text((left + right) / 2, bottom + 42, "height above the horizon, degrees", "small quiet middle")
    d.text(left - 8, 16, "pixels to a texel", "small quiet")
    quarter = math.pi / 2
    ring = lambda up: ((90 - up) / 90) ** finer
    rows_high = lambda up: quarter / 512 / pixel
    rows_wide = lambda up: 2 * math.pi / 2048 * math.cos(math.radians(up)) / pixel
    square_high = lambda up: 2 / side / (finer * ((90 - up) / 90) ** (finer - 1) / quarter) / pixel
    square_wide = lambda up: 2 * math.pi * math.cos(math.radians(up)) / (4 * side * ring(up)) / pixel
    for curve, kind in ((rows_high, "line light"), (rows_wide, "line light dash"), (square_high, "line view"), (square_wide, "line view dash")):
        d.path([(x(i), y(curve(i))) for i in range(81) if curve(i) <= 5], kind)
    d.text(x(41), y(rows_high(30)) - 9, "rows and columns", "small light middle")
    d.text(x(28), y(0.72), "square", "small view middle")
    for up in (0, 15, 30, 60):
        FACTS[f"cloud-square: pixels to a texel at {up} degrees, high and wide: rows and columns; square"] = tuple(round(c(up), 2) for c in (rows_high, rows_wide, square_high, square_wide))
    return d


def walker_rays():
    """The rays with which somebody on foot feels his way (walker_rays in src/base/walker.cpp), from the side: he stands
    before a kerb, a table and a wall."""
    d = Drawing(286)
    scale, left, ground = 122.0, 150, 262
    x, y = lambda m: left + m * scale, lambda m: ground - m * scale
    kerb, high, table, top, thick, wall = 0.33, 0.112, 0.60, 0.80, 0.035, 1.15
    heights, rings, body, reach = (0.40, 0.70, 1.05, 1.40, 1.70), (0.06, 0.12, 0.18, 0.24, 0.30, 0.38, 0.50, 0.68), 1.75, 1.3

    def solid(x0, y0, x1, y1):
        d.box(x(x0), y(y1), (x1 - x0) * scale, (y1 - y0) * scale, "wash")
        d.box(x(x0), y(y1), (x1 - x0) * scale, (y1 - y0) * scale)

    solid(-1.3, -0.12, kerb, 0)
    solid(kerb, -0.12, 2.45, high)
    solid(wall, high, 2.45, 2.05)
    solid(table, top - thick, wall, top)
    for h in heights:
        d.line(x(0), y(h), x(wall), y(h), "line thin view")
        d.dot(x(wall), y(h), 3, "solid view")
        d.line(x(0), y(h), x(-reach) + 4, y(h), "line thin view faint")
    for r in (0, *rings):
        hit = top if r >= table else high if r >= kerb else 0
        d.line(x(r), y(body), x(r), y(hit), "line thin light")
        d.dot(x(r), y(hit), 3, "solid light")
        if r:
            d.line(x(-r), y(body), x(-r), y(0), "line thin light")
            d.dot(x(-r), y(0), 3, "solid light")
    edge = top - 0.015
    d.line(x(0), y(edge), x(table), y(edge), "line normal")
    d.dot(x(table), y(edge), 4, "solid normal")
    d.dot(x(0), y(1.65), 5)
    d.text(x(0), y(1.65) - 22, "eyes", "small middle")
    d.text(x(wall) + 12, y(1.40) + 4, "outwards: walls", "small view")
    d.text(x(wall) + 12, y(1.05) + 4, "down: ground, and", "small light")
    d.text(x(wall) + 12, y(1.05) + 20, "what is too high", "small light")
    d.text(x(wall) + 12, y(edge) + 14, "one more: its edge", "small normal")
    return d


def kerb_ramp():
    """How high somebody stands who walks over a kerb: the mean of the ground around him (footing_at in
    src/base/walker.cpp), and the highest point below his feet."""
    d = Drawing(236)
    c = Chart(d, 46, 30, 382, 160, (-0.6, 0.6), (0, 14))
    c.axes((-0.6, -0.3, 0, 0.3, 0.6), (0, 5, 10), lambda v: f"{100 * v:.0f}", lambda v: f"{v} cm")
    kerb, radius, foot, steps = 11.2, 0.30, 0.18, 400

    def mean(at):
        above = all_of_it = 0
        for i in range(steps):
            off = (i + 0.5) / steps * 2 * radius - radius
            # The weight (1 - r2 / radius2)^2, added up along the kerb: a power of 5/2, up to a factor.
            share = (1 - (off / radius) ** 2) ** 2.5
            all_of_it += share
            above += share * (at + off > 0)
        return kerb * above / all_of_it

    d.path([(c.x(-0.6), c.y(0)), (c.x(-foot), c.y(0)), (c.x(-foot), c.y(kerb)), (c.x(0.6), c.y(kerb))], "line light dash")
    c.curve(mean, "line view")
    d.path([(c.x(-0.6), c.y(0)), (c.x(0), c.y(0)), (c.x(0), c.y(kerb)), (c.x(0.6), c.y(kerb))], "line thin")
    d.text(c.x(-foot) - 8, c.y(9.2), "the highest point", "small light end")
    d.text(c.x(-foot) - 8, c.y(9.2) + 16, "below his feet", "small light end")
    d.text(c.x(0.07), c.y(3.6), "the ground around", "small view")
    d.text(c.x(0.07), c.y(3.6) + 16, "him, on average", "small view")
    d.text(WIDTH - 14, 226, "his way over the kerb, cm", "small quiet end")
    reaches = lambda share: next(i / 1000 for i in range(-600, 601) if mean(i / 1000) >= share * kerb)
    FACTS["kerb-ramp: 90 % of the height within so many cm"] = round(100 * (reaches(0.95) - reaches(0.05)))
    FACTS["kerb-ramp: steepest, cm per cm"] = round(max(mean(i / 500 + 0.001) - mean(i / 500 - 0.001) for i in range(-150, 150)) / 0.2, 2)
    return d


def world_rim():
    """Where a town ends: concrete, a sheet of gravel and the meadow in section, at two places along the edge (rim_height in
    tools/land/world.cpp). Heights are drawn 20 times too large."""
    d = Drawing(300)
    concrete, meadow = -3.0, -20.0           # cm

    def sheet(out):
        """Without bumps; `out`: metres from the plate's edge."""
        if out < 0:
            share = min(-out / 4, 1)
            return concrete + 2.2 * (1 - share) - 8.5 * share
        return concrete + 2.2 - 36 * (out / 10) ** 1.15

    def crossing(bump, level, low, high):
        inside = lambda out: sheet(out) + bump > level
        for _ in range(40):
            middle = (low + high) / 2
            low, high = (middle, high) if inside(middle) == inside(low) else (low, middle)
        return low

    for top, bump, name in ((8, 2.5, "where it bulges by 2.5 cm"), (150, -1.5, "a few metres on, where it sags by 1.5 cm")):
        c = Chart(d, 16, top + 20, 408, 100, (-4.4, 9.8), (-38, 6))
        d.text(16, top + 12, name, "small quiet")
        rows = [i / 20 for i in range(-88, 197)]
        d.path([(c.x(-4.4), c.y(concrete)), (c.x(0), c.y(concrete)), (c.x(0), c.y(concrete) + 5), (c.x(-4.4), c.y(concrete) + 5)], "solid light", True)
        d.path([(c.x(o), c.y(meadow)) for o in (-4.4, 9.8)] + [(c.x(9.8), c.y(-38)), (c.x(-4.4), c.y(-38))], "wash view", True)
        d.line(c.x(-4.4), c.y(meadow), c.x(9.8), c.y(meadow), "line view")
        starts, ends = crossing(bump, concrete, -4, 0), crossing(bump, meadow, 0, 10)
        d.path([(c.x(o), c.y(sheet(o) + bump)) for o in rows if o >= -4], "line normal dash")
        d.path([(c.x(o), c.y(sheet(o) + bump)) for o in rows if starts <= o <= ends], "line normal")
        for at, level in ((starts, concrete), (ends, meadow)):
            d.dot(c.x(at), c.y(level), 4)
        d.text(c.x((starts + ends) / 2), c.y(2.5) - 4, f"gravel, {ends - starts:.1f} m", "small normal middle")
        FACTS[f"world-rim: bump {bump} cm: gravel from and to, metres"] = (round(starts, 1), round(ends, 1))
    d.text(20, 296, "concrete", "small light")
    d.text(WIDTH - 16, 296, "meadow", "small view end")
    return d


# The passes of a frame in the night lane, in the order in which they are recorded (src/scenes/model/model_scene.cpp): the name
# its timer has, what it reads and what it writes, by the numbers of FRAME_DATA; "*": it sends rays. A group shares one wait at its end.
FRAME_DATA = ("vertices, places, lamps", "structures for rays", "G-buffer", "guides", "noisy light", "light in the air", "picture, 960 × 540", "picture, 1920 × 1080", "glow", "what is shown")
FRAME_PASSES = (
    (("skins", "0", "0"), ("bent structures", "0", "1"), ("moving", "01", "01")),
    (("gbuffer", "0", "26"), ("guides*", "0126", "3")),
    (("paths*", "012", "4"), ("steam light*", "015", "5"), ("sparks move*", "01", "5"), ("rain light*", "015", "5"), ("fog rays*", "012", "5")),
    (("compose", "246", "6"), ("fog filter", "5", "5"), ("fog mix", "256", "6"), ("steam", "256", "6")),
    (("upscale", "36", "7"),),
    (("fire and sparks", "012357", "7"), ("rings", "237", "7"), ("pane drops", "27", "7"), ("rain", "257", "7")),
    (("bloom down", "7", "8"), ("bloom up", "8", "8"), ("tonemap", "78", "9")))


def frame_map():
    """Every pass of a frame, what it costs, and which images and buffers go from one to the next. The times are measured:
    tools/measure/passes.py writes frame_lane.json."""
    table = json.loads(Path(__file__).with_name("frame_lane.json").read_text(encoding="utf-8"))
    times = {name: ms for name, ms in table["ms"].items() if name not in ("frame", "scene", "ui", "all but upscale", "by the clock")}
    known = [name.rstrip("*") for group in FRAME_PASSES for name, *_ in group]
    absent = {"pane drops": "no pane is near"}           # in the place where the camera stands
    assert sorted([*times, *absent]) == sorted(known), sorted({*times, *absent} ^ set(known))
    row, bars, columns = 18, 120, [266 + 18.5 * i for i in range(10)]
    scale = 88 / max(times.values())
    top = 16 * len(FRAME_DATA) + 8
    d = Drawing(0)
    y, places, used = top, {}, {i: [] for i in range(10)}
    for g, group in enumerate(FRAME_PASSES):
        beside = [name.rstrip("*") for name, *_ in group][1:] if g == 2 else []
        if beside:                                       # one wait for all of them: no timer can tell what each takes, only how much longer all of it is
            more = sum(times[name] for name in beside)
            d.box(0, y - 3, 440, row * len(group) + 5, "wash", opacity="0.5")
            d.box(bars, y + row + 3, more * scale, row * len(beside) - 6, "solid light")
            d.text(bars + more * scale + 5, y + 2.5 * row + 11, f"{more:.2f} more,", "small quiet")
            d.text(bars + more * scale + 5, y + 3.5 * row + 9, "beside the paths", "small quiet")
        for name, reads, writes in group:
            rays, name = name.endswith("*"), name.rstrip("*")
            color, middle = "light" if rays else "view", y + row / 2
            d.text(0, y + 13, name, "small")
            if name in absent:
                d.text(bars + 5, y + 13, absent[name], "small quiet slant")
            elif name not in beside:
                d.box(bars, y + 3, max(times[name] * scale, 0.7), row - 6, f"solid {color}")
                d.text(bars + times[name] * scale + 5, y + 13, f"{times[name]:.2f}", "small quiet")
            places[name] = middle
            for i in sorted(set(map(int, reads + writes))):
                used[i].append((middle, str(i) in writes))
            y += row
        y += 9
    lines = Drawing(0)
    for i, (x, name) in enumerate(zip(columns, FRAME_DATA)):
        label = 12 + 16 * (len(FRAME_DATA) - 1 - i)
        lines.text(x - 6, label, name, "small end")
        lines.line(x, label - 8, x, used[i][0][0], "line thin faint")
        lines.line(x, used[i][0][0], x, max(at for at, _ in used[i]), "line thin quiet")
        for at, writes in used[i]:
            lines.dot(x, at, 4, "solid paper")
            lines.dot(x, at, 3.4, "solid" if writes else "line thin")
    d.rows += lines.rows
    d.dot(5, y + 8, 3.4)
    d.text(14, y + 12, "writes", "small quiet")
    d.dot(70, y + 8, 3.4, "line thin")
    d.text(79, y + 12, "only reads", "small quiet")
    d.text(440, y + 12, "milliseconds; orange: sends rays", "small quiet end")
    d.height = round(y + 18)
    group_time = lambda g: round(sum(times.get(name.rstrip("*"), 0) for name, *_ in FRAME_PASSES[g]), 2)
    FACTS["frame-map: ms of the seven groups, all passes, the whole frame"] = ([group_time(g) for g in range(7)], round(sum(times.values()), 2), table["ms"]["frame"])
    return d


def shared_ray():
    """One ray for two lights (one-ray in realtime_paths.slang): 160 pixels of a wall that a sun could give 8 and a lamp 2."""
    d = Drawing(0)
    sun, lamp, across, down, rng = 8.0, 2.0, 40, 4, random.Random(7)
    luck = [rng.random() for _ in range(across * down)]
    whole = sun + lamp
    d.text(0, 14, "Chance picks a place in the bar", "strong")
    d.box(0, 26, 440 * sun / whole, 20, "solid light")
    d.box(440 * sun / whole, 26, 440 * lamp / whole, 20, "solid view")
    d.text(440 * sun / whole / 2, 62, "the sun promises 8: in 8 of 10 cases, times 10/8", "small middle light")
    d.text(440, 78, "the lamp 2: in 2 of 10, times 10/2", "small end view")
    cell, y, results = 11, 122, {}
    for title, sun_arrives in (("Nothing is in the way", 1), ("The sun is hidden", 0)):
        exact = sun * sun_arrives + lamp
        d.text(0, y - 8, title, "strong")
        d.text(440, y - 8, f"right is {exact:.0f}", "small quiet end")
        for name, values in (("a ray for each light", [exact] * len(luck)),
                             ("one ray for both", [sun * sun_arrives * whole / sun if u * whole < sun else lamp * whole / lamp for u in luck])):
            for i, value in enumerate(values):
                d.box(i % across * cell, y + i // across * cell, cell - 1, cell - 1, "solid light", opacity=f"{0.06 + 0.94 * value / whole:.2f}")
            y += down * cell
            results[title, name] = round(sum(values) / len(values), 2)
            d.text(0, y + 14, name, "small quiet")
            d.text(440, y + 14, f"mean of these {across * down} pixels: {results[title, name]:.1f}", "small quiet end")
            y += 24
        y += 32
    FACTS["shared-ray: means"] = results
    d.height = round(y - 32)
    return d


def mirror_place():
    """Where one looks for the past of a pixel of water: on the water, or where the image stands. From the side; one step of the eye."""
    d = Drawing(300)
    scale, ground, left = 88, 176, 22
    x, y = lambda m: left + m * scale, lambda m: ground - m * scale
    before, now, lamp = (0.0, 1.5), (1.1, 1.5), (4.1, 1.15)
    image = (lamp[0], -lamp[1])
    water = now[0] + (image[0] - now[0]) * now[1] / (now[1] - image[1])         # where the pixel meets the water
    d.line(0, ground, 440, ground, "line view")
    d.text(0, ground + 17, "water", "small view")
    d.line(x(now[0]), y(now[1]), x(water), y(0), "line light")
    d.arrow(x(water), y(0), x(lamp[0]) - 5, y(lamp[1]) + 5, "light")
    d.line(x(water), y(0), x(image[0]), y(image[1]), "line dash light")
    d.line(x(before[0]), y(before[1]), x(image[0]), y(image[1]), "line dash")
    # What one saw a step ago in the same place of the water: from the old eye through it, and mirrored there.
    d.line(x(before[0]), y(before[1]), x(water), y(0), "line thin quiet")
    slope = before[1] / (water - before[0])
    other = (lamp[0], slope * (lamp[0] - water))
    d.arrow(x(water), y(0), x(other[0]), y(other[1]), "quiet", "line thin", 7)
    d.dot(x(lamp[0]), y(lamp[1]), 6, "solid light")
    d.dot(x(image[0]), y(image[1]), 6, "solid paper")
    d.dot(x(image[0]), y(image[1]), 6, "line light")
    d.dot(x(water), y(0), 3.5, "solid view")
    d.dot(x(now[0]), y(now[1]), 5)
    d.dot(x(before[0]), y(before[1]), 5, "solid paper")
    d.dot(x(before[0]), y(before[1]), 5, "line")
    d.text(x(now[0]) + 10, y(now[1]) - 4, "the eye now", "small")
    d.text(0, y(before[1]) - 14, "a step ago", "small")
    d.text(x(lamp[0]) + 4, y(lamp[1]) - 13, "lamp", "small light middle")
    d.text(440, ground - 7, "something else", "small quiet end")
    d.text(x(image[0]) - 14, y(image[1]) + 12, "the lamp's image", "small light end")
    angle = lambda eye, to: math.degrees(math.atan2(eye[1] - to[1], to[0] - eye[0]))
    FACTS["mirror-place: degrees between the image and the same place on the water, a step ago"] = round(angle(before, (water, 0)) - angle(before, image), 1)
    FACTS["mirror-place: metres below the lamp where the same water looked"] = round(lamp[1] - other[1], 2)
    return d


def tone_areas(x, strength, below, above):
    """`areas` of local_tone.slang: stops above middle grey, before and after."""
    bent = lambda d: 0 if d <= 0 else d * d / 3 if d < 1.5 else d - 0.75
    moved = lambda d: bent(d) - bent(d - 4.5)
    return x - strength * moved(x - above) + 0.6 * strength * moved(below - x)


def tone_remap(x, g, *curve):
    """`remap` there, counted from grey again: the picture bent for the brightness g."""
    d, area = x - g, tone_areas(x, *curve) - tone_areas(g, *curve)
    return tone_areas(g, *curve) + area + (d - area) * math.exp(-d * d / 4.5)


def area_curve():
    """The curve for areas, and what happens around two brightnesses, a meadow and a sky."""
    d = Drawing(376)
    curve = (0.5, 0.75, -0.75)
    c = Chart(d, 34, 30, 396, 300, (-7, 7), (-7, 7))
    ticks, text = (-6, -4, -2, 0, 2, 4, 6), lambda v: f"{v}".replace("-", "−")
    c.axes(ticks, ticks, text, text)
    steps = [i / 20 for i in range(-140, 141)]
    d.path([(c.x(x), c.y(x)) for x in steps], "line dash quiet")
    d.path([(c.x(x), c.y(tone_areas(x, *curve))) for x in steps], "line view")
    for g, name, side in ((-2.0, "meadow", "end"), (3.0, "sky", "")):
        d.path([(c.x(x), c.y(tone_remap(x, g, *curve))) for x in steps if abs(x - g) < 1.35], "line light")
        d.dot(c.x(g), c.y(tone_areas(g, *curve)), 4, "solid light")
        d.text(c.x(g) + (-12 if side else 12), c.y(tone_areas(g, *curve)) + (-9 if side else 20), name, f"small light {side}".strip())
    d.text(c.x(4.4), c.y(4.4) - 14, "as it was", "small quiet end")
    d.text(c.x(6.6), c.y(tone_areas(6.0, *curve)) + 8, "sun, lamps", "small view middle")
    d.text(434, 370, "light of a pixel, in stops above middle grey", "small quiet end")
    d.text(0, 14, "and as it is shown", "small quiet")
    FACTS["area-curve: stops shown for -6, -4, -2, 0, 2, 3, 4, 6 above grey"] = [round(tone_areas(x, *curve), 2) for x in (-6, -4, -2, 0, 2, 3, 4, 6)]
    FACTS["area-curve: slope at the meadow and at the sky, of areas and of what is near"] = [
        (round((tone_areas(g + 0.01, *curve) - tone_areas(g - 0.01, *curve)) / 0.02, 2), round((tone_remap(g + 0.01, g, *curve) - tone_remap(g - 0.01, g, *curve)) / 0.02, 2)) for g in (-2.0, 3.0)]
    return d


def tone_by_sun():
    """How much of tone by area a scene gets, by the height of its sun: local_tone_share in local_tone.cpp."""
    d = Drawing(236)
    smooth = lambda x, a, b: (lambda t: t * t * (3 - 2 * t))(max(0.0, min(1.0, (x - a) / (b - a))))
    share = lambda e: 1 - 0.6 * smooth(e, 12, 40)
    c = Chart(d, 46, 40, 384, 150, (-20, 60), (0, 1))
    c.axes((-20, 0, 12, 40, 60), (0, 0.4, 1), lambda v: f"{v}°".replace("-", "−"), lambda v: f"{100 * v:.0f} %")
    d.line(c.x(0), c.y(0), c.x(0), c.y(1) - 8, "line thin dash quiet")
    d.text(c.x(0), c.y(1) - 13, "horizon", "small quiet middle")
    c.curve(share, "line view", 400)
    for e, name, up in ((-11, "night", 0.85), (6, "low sun", 0.85), (50, "day", 0.5)):
        d.text(c.x(e), c.y(up), name, "small view middle")
    d.text(430, 230, "height of the sun", "small quiet end")
    d.text(0, 14, "share of local_tone", "small quiet")
    FACTS["tone-by-sun: share at 5, 12, 26, 35, 40, 60 degrees"] = [round(share(e), 2) for e in (5, 12, 26, 35, 40, 60)]
    return d


def halo():
    """An edge of four stops between a hill and the sky, along one line of blocks of the picture: pushed together with the help of a wide blur, and
    by local_tone.slang with its seven brightnesses."""
    count, curve = 256, (0.5, 0.75, -0.75)
    row = [(-1.5 if i < count // 2 else 2.5) + 0.25 * math.sin(i * 0.8) for i in range(count)]
    held = lambda v, i: v[max(0, min(len(v) - 1, i))]
    half = lambda v: [(held(v, 2 * i - 1) + 3 * held(v, 2 * i) + 3 * held(v, 2 * i + 1) + held(v, 2 * i + 2)) / 8 for i in range(len(v) // 2)]
    double = lambda v, n: [0.75 * held(v, i // 2) + 0.25 * held(v, i // 2 + (1 if i % 2 else -1)) for i in range(n)]
    # With a blur: how light an area is, is what is around it.
    reach, blurred = 26, []
    weights = [math.exp(-(k / reach) ** 2 / 2) for k in range(-3 * reach, 3 * reach + 1)]
    for i in range(count):
        blurred.append(sum(w * held(row, i + k - 3 * reach) for k, w in enumerate(weights)) / sum(weights))
    simple = [x + tone_areas(b, *curve) - b for x, b in zip(row, blurred)]
    # As the shader does it.
    levels, step, first = 6, 1.5, -4.5
    own = [row]
    while len(own) < levels:
        own.append(half(own[-1]))
    chains = []
    for k in range(7):
        g = first + k * step
        chain = [[tone_remap(x, g, *curve) for x in row]]
        while len(chain) < levels:
            chain.append(half(chain[-1]))
        chains.append(chain)

    def between(x, values):
        place = max(0.0, min(5.999, (x - first) / step))
        return values[int(place)] * (1 - place % 1) + values[int(place) + 1] * (place % 1)

    answer = None
    for i in range(levels - 2, -1, -1):
        n = len(own[i])
        wide = [double(chain[i + 1], n) for chain in chains]
        if answer is None:
            top = double(own[i + 1], n)
            answer = [tone_areas(t, *curve) + between(t, [wide[k][p] - tone_remap(t, first + k * step, *curve) for k in range(7)]) for p, t in enumerate(top)]
        else:
            answer = double(answer, n)
        answer = [a + between(own[i][p], [chains[k][i][p] - wide[k][p] for k in range(7)]) for p, a in enumerate(answer)]
    # How far an area is off beside its edge, without the waves: means over one wave, 8 blocks.
    mean = lambda v, i: sum(v[i:i + 8]) / 8
    off = lambda v: max(abs(mean(v, i) - mean(v, 8 if i < count // 2 else count - 16)) for i in range(8, count - 16) if not count // 2 - 9 < i < count // 2 + 1)
    FACTS["halo: stops off beside the edge, with a blur and as the shader does it"] = (round(off(simple), 2), round(off(answer), 2))
    FACTS["halo: stops between the areas, before and after"] = (4.0, round(mean(answer, count - 16) - mean(answer, 8), 2))
    d = Drawing(352)
    for top, values, name, kind in ((4, row, "as it was: a hill before the sky, 4 stops apart", ""), (120, simple, "with a wide blur", "light"), (236, answer, "as we do it", "view")):
        c = Chart(d, 6, top + 18, 428, 88, (0, count - 1), (-2.2, 3.2))
        d.line(6, c.y(-2.2), 434, c.y(-2.2), "line thin quiet")
        d.path([(c.x(i), c.y(v)) for i, v in enumerate(values)], f"line {kind}".strip())
        d.text(6, top + 12, name, f"small {kind}".strip())
    return d


def lamp_cells():
    """free_cells.slang: the three grids from above, to scale, and which lamps of a block are worth a look in its cells."""
    d = Drawing(262)
    size, cells = 512.0, 32                                     # metres and cells along a side of the coarsest
    left, top, scale = 14, 34, 200 / 512.0
    middle = (left + 100, top + 100)
    d.text(left + 100, 20, "from above", "small strong middle")
    for level, metres in enumerate((16.0, 4.0, 1.0)):
        half = metres * cells / 2 * scale
        if metres * scale >= 1.5:                               # finer lines would be a grey area
            for i in range(cells + 1):
                at = -half + i * metres * scale
                d.line(middle[0] + at, middle[1] - half, middle[0] + at, middle[1] + half, "faint")
                d.line(middle[0] - half, middle[1] + at, middle[0] + half, middle[1] + at, "faint")
        d.box(middle[0] - half, middle[1] - half, 2 * half, 2 * half, "line" if level < 2 else "solid view")
    d.text(middle[0], top + 218, "cells of 16 m, 4 m and 1 m", "small quiet middle")

    # A block of 4 x 4 x 4 cells of one metre, and lamps around it: the light that each brings at least and at most, as the shader has it.
    draw = random.Random(2)
    half_way, reach = 0.8660254, 1.5 * math.sqrt(3)
    weight = lambda bright, away: bright / max(away - half_way, 0.5 * half_way) ** 2
    lamps = [(10 ** draw.uniform(0, 1.3), draw.uniform(3, 60)) for _ in range(36)]
    ranges = [(weight(b, away + reach), weight(b, away - reach)) for b, away in lamps]
    beat = min(max(least for least, _ in ranges[k::8]) for k in range(8))
    ranges.sort(key=lambda r: -r[1])
    x0, x1, lo, hi = 250, 430, math.log10(min(r[0] for r in ranges)), math.log10(max(r[1] for r in ranges))
    x = lambda w: x0 + (x1 - x0) * (math.log10(w) - lo) / (hi - lo)
    d.text((x0 + x1) / 2, 20, "36 lamps, seen from a block", "small strong middle")
    for i, (least, most) in enumerate(ranges):
        y = top + 4 + i * 5.3
        d.box(x(least), y, x(most) - x(least), 3.4, "solid light" if most >= beat else "wash quiet")
    d.line(x(beat), top - 4, x(beat), top + 196, "line dash view")
    d.text(x(beat), top + 210, "eight bring more", "small view middle")
    d.text(x1, top + 224, "light, least to most", "small quiet end")
    FACTS["lamps of the block that its cells look at"] = sum(most >= beat for _, most in ranges)
    return d


def beam_angles():
    """fog_lamps.slang, add_beam: the piece of a line of sight in the cone of a lamp, in steps of equal angle."""
    d = Drawing(236)
    line, lamp, shines, cone, steps = 62, (150, 196), 24.0, 34.0, 6     # the lamp shines to the upper right
    beside = lamp[1] - line
    d.arrow(14, line, 428, line, "view")
    d.dot(14, line, 4.5, "solid light"), d.text(14, line - 14, "camera", "small")
    d.text(428, line - 14, "line of sight", "small view end")
    at = lambda angle: lamp[0] + beside * math.tan(math.radians(angle))
    first, last = shines - cone, shines + cone
    d.path([lamp, (at(first), line), (at(last), line)], "wash light", True)
    for i in range(steps + 1):
        angle = first + (last - first) * i / steps
        d.line(*lamp, at(angle), line, "line light" if i in (0, steps) else "line thin light")
    for i in range(steps):
        d.dot(at(first + (last - first) * (i + 0.5) / steps), line, 3.2, "solid light")
    d.line(*lamp, lamp[0], line, "line thin dash")
    d.text(lamp[0] - 24, line + 78, "h", "slant end")
    d.arc(*lamp, 46, first, last, "line view")
    d.dot(*lamp, 5, "solid light"), d.text(lamp[0], lamp[1] + 24, "lamp", "small middle")
    d.text(at(shines) + 44, line + 100, "steps of equal angle", "small")
    pieces = [at(first + (last - first) * (i + 1) / steps) - at(first + (last - first) * i / steps) for i in range(steps)]
    FACTS["beam: the longest step on the line to the shortest"] = round(max(pieces) / min(pieces), 1)
    return d


def berths():
    """Room for places that come and go: one large room, in which gaps decide, and two berths. Sizes in thousands of triangles; the same three places in both."""
    room, sizes, left, high = 800, {"A": 350, "B": 390, "C": 400}, 92, 24
    d = Drawing(226)
    x = lambda t: left + t * (WIDTH - 2 - left) / room
    colors = {"A": "view", "B": "light", "C": "normal"}

    def row(y, words, there):
        d.text(0, y + 16, words, "small quiet")
        d.box(x(0), y, x(room) - x(0), high, "line thin")
        for name, first in there:
            d.box(x(first), y, x(first + sizes[name]) - x(first), high, f"wash {colors[name]}"), d.box(x(first), y, x(first + sizes[name]) - x(first), high, f"line thin {colors[name]}")
            d.text((x(first) + x(first + sizes[name])) / 2, y + 16, f"{name}  {sizes[name]}", f"small strong middle {colors[name]}")

    d.text(0, 12, "one room of 800", "small strong")
    row(22, "A and B", [("A", 0), ("B", sizes["A"])])
    row(52, "A has gone", [("B", sizes["A"])])
    gaps = (sizes["A"], room - sizes["A"] - sizes["B"])
    d.text(x(gaps[0] / 2), 68, f"{gaps[0]} free", "small middle"), d.text(x(room) - 4, 68, f"{gaps[1]}", "small end")
    d.text(x(0), 94, f"{sum(gaps)} are free, and C with {sizes['C']} does not fit", "small")
    d.text(0, 130, "two berths of 400", "small strong")
    half = room / 2
    row(140, "A and B", [("A", 0), ("B", half)])
    row(170, "C for A", [("C", 0), ("B", half)])
    for y in (140, 170):
        d.line(x(half), y - 3, x(half), y + high + 3)
    d.text(x(0), 214, "whatever is no larger than a berth always fits", "small")
    FACTS["berths: free, and in a row"] = (sum(gaps), max(gaps))
    return d


DIAGRAMS = {
    "berths": berths,
    "opening-order": opening_order,
    "program-map": program_map, "draw-call": draw_call, "frame-timeline": frame_timeline, "barrier": barrier, "coordinate-spaces": coordinate_spaces, "pinhole": pinhole,
    "mipmaps": mipmaps, "microfacets": microfacets, "ggx": ggx, "hidden-facets": hidden_facets, "fresnel": fresnel,
    "brdf-lobes": brdf_lobes, "tangent-space": tangent_space, "frame-pairs": frame_pairs, "vertex-words": vertex_words,
    "bounding-boxes": bounding_boxes, "frame-passes": frame_passes, "ray-offset": ray_offset, "round-start": round_start,
    "core-bundles": core_bundles, "one-of-32": one_of_32,
    "path-times": path_times, "frame-side-by-side": frame_side_by_side, "frame-map": frame_map, "shared-ray": shared_ray, "mirror-place": mirror_place, "bloom-chain": bloom_chain, "exposure-histogram": exposure_histogram, "area-curve": area_curve, "tone-by-sun": tone_by_sun, "halo": halo, "lamp-angles": lamp_angles, "lamp-cells": lamp_cells, "beam-angles": beam_angles, "a-trous": a_trous, "alias-table": alias_table,
    "chosen-directions": chosen_directions, "two-ways": two_ways, "region-spread": region_spread, "eye-speeds": eye_speeds, "film-noise": film_noise,
    "path-rays": path_rays, "reservoir-family": reservoir_family, "reservoir-floor": reservoir_floor,
    "fog-ray": fog_ray, "fog-lamp": fog_lamp, "steam-cells": steam_cells, "rain-walk": rain_walk, "ring-shift": ring_shift, "wet-film": wet_film, "worn-foot": worn_foot, "pane": pane, "sheet": sheet, "rain-rooms": rain_rooms,
    "keys-between": keys_between, "moving-slots": moving_slots, "moved-depth": moved_depth, "skin-blend": skin_blend, "bent-way": bent_way, "footfalls": footfalls, "look-at-somebody": look_at_somebody,
    "shadow-split": shadow_split, "shadow-way": shadow_way,
    "pool-light": pool_light,
    "drop-lens": drop_lens, "drip-times": drip_times, "glow-colors": glow_colors,
    "town-triangles": town_triangles, "town-gbuffer": town_gbuffer, "town-plan": town_plan, "world-rim": world_rim,
    "sun-colours": sun_colours, "cloud-maps": cloud_maps, "cloud-square": cloud_square,
    "walker-rays": walker_rays, "kerb-ramp": kerb_ramp}


def all_diagrams():
    return {name + ".svg": draw().svg() for name, draw in DIAGRAMS.items()}


if __name__ == "__main__":
    folder = Path(__file__).resolve().parents[2] / "docs" / "book" / "diagrams"
    folder.mkdir(exist_ok=True)
    for file, drawing in all_diagrams().items():
        (folder / file).write_text(drawing, encoding="utf-8", newline="\n")
    for name, value in FACTS.items():
        print(f"{name}: {value}")
