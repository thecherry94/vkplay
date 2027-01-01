"""Six sets of proportions for one idea: six towns on six towers around the harbour's mouth. Nothing but masses in grey, each from three quarters, from the side and from ahead, at one scale.

  bash out/draw/draft.sh docs/superpowers/research/stations/drawn/kestrel2/masses.py        writes out/draw/kestrel/masses.jpg; ONLY=0,2 those alone

The axis is z, the mouth looks along -z and lies at z = -150 as in the first drawing; the harbour's drum reaches from there to 442 and cannot get smaller."""
import os, subprocess, sys
sys.path[:0] = [os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "kestrel")]
from kit import *

A = 1000.0                                      # what y counts from in a bay: y = A - radius
TINTS = {"light": 0.52, "mid": 0.30, "dim": 0.14, "hole": 0.015, "town": 0.40}
NAMES_ = list(TINTS)


class Mass(Bits):
    def radial(self, sections, stuff="mid"):
        """Something that stands on the axis and looks outwards. sections: (radius, half along the ring, half along the axis, corners, middle along the axis)."""
        self.rings([[(x, A - r, zc + z) for x, z in oct_(w, h, c)] for r, w, h, c, zc in sections], stuff)
        return self

    def put(self, m=None):
        global NAMES, NUMBER
        mesh = bpy.data.meshes.new("m")
        mesh.from_pydata(self.v, [], self.f)
        for n in NAMES_:
            mesh.materials.append(grey(n))
        mesh.polygons.foreach_set("material_index", [NAMES_.index(s) for s in self.s])
        o = bpy.data.objects.new("m", mesh)
        if m:
            o.matrix_world = m
        bpy.context.scene.collection.objects.link(o)
        return o


def grey(name):
    m = bpy.data.materials.get("m " + name)
    if m:
        return m
    m = bpy.data.materials.new("m " + name)
    m.use_nodes = True
    n, l = m.node_tree.nodes, m.node_tree.links
    n.clear()
    d, o = n.new("ShaderNodeBsdfDiffuse"), n.new("ShaderNodeOutputMaterial")
    d.inputs[0].default_value = (TINTS[name],) * 3 + (1,)
    l.new(d.outputs[0], o.inputs[0])
    return m


def six(b, turn=0.0, z=0.0, n=6):
    first = b.put(bay(turn, A, z))
    out = [first]
    for i in range(1, n):
        o = bpy.data.objects.new("m", first.data)
        o.matrix_world = bay(turn + 360 * i / n, A, z)
        bpy.context.scene.collection.objects.link(o)
        out.append(o)
    return out


def arc(b, profile, half, stuff, closed=True, steps=None):
    """A piece of a ring: profile (radius, z), half as long in degrees as it is."""
    k = steps or max(2, round(half / 2.5))
    rows = []
    for i in range(k + 1):
        a = math.radians(-half + 2 * half * i / k)
        rows.append([(r * math.sin(a), A - r * math.cos(a), z) for r, z in profile])
    b.rings(rows, stuff, closed, closed)


def harbour(well=None, proud=0):
    b = Mass()
    b.turned([(0.1, 441), (150, 442), (160, 425), (160, -120), (150, -150), (128, -150), (122, -140)], 48, "mid")
    for z in range(-76, 420, 74):
        b.turned([(160, z - 3), (170, z), (170, z + 6), (160, z + 9)], 48, "light")
    plate_with_hole(b, 122, 95, 50, 24, -141, "light"), tunnel(b, 95, 50, 24, -141, -60, "hole"), plate_with_hole(b, lambda a: (0, 0), 95, 50, 24, -61, "hole")
    return [b.put()]


def tanks(z, r, many, size, long_):
    b = Mass()
    for k in range(many):
        a = 2 * math.pi * (k + 0.5) / many
        e = long_ / 2
        b.turned([(0.1, z - e), (size * 0.7, z - e + size * 0.12), (size, z - e + size * 0.5), (size, z + e - size * 0.5), (size * 0.7, z + e - size * 0.12), (0.1, z + e)], 20, "light", (r * math.cos(a), r * math.sin(a), 0))
    return [b.put()]


def tail(z, quay=620, wide=150, kind=0):
    """What lies behind the harbour: the quay, tanks, radiators, the reactor; kind: which composition."""
    b = Mass()
    out = []
    if kind == 0:                               # two storeys of decks with sky between them, a ring of tanks, four fins, the reactor in its cage
        b.box((0, 0, z + quay / 2), (66, 46, quay), "dim")
        for s in (1, -1):
            for t in (1, -1):
                for k in range(3):
                    l = quay / 3
                    b.box((s * (wide / 2 + 44), t * 42, z + (k + 0.5) * l), (wide, 20, l - 26), "mid"), b.box((s * (wide / 2 + 44), t * 62, z + (k + 0.5) * l), (wide * 0.66, 22, l - 60), "town")
            for k in range(4):
                b.box((s * 60, 0, z + 20 + k * (quay - 40) / 3), (110, 120, 16), "dim")
        y = z + quay
        b.turned([(0.1, y), (70, y), (78, y + 10), (78, y + 34), (34, y + 44), (26, y + 60), (26, y + 260), (40, y + 268)], 24, "dim")
        out += tanks(y + 140, 62, 6, 32, 150)
        for k in range(4):
            a = math.pi * (k + 0.5) / 2
            for j in range(3):
                o = V((math.cos(a), math.sin(a), 0))
                b.beam(o * (110 + 84 * j), o * (186 + 84 * j), 150, 4, "light", (0, 0, 1)) if False else b.box(o * (150 + 84 * j) + V((0, 0, y + 330)), (78, 5, 150 - 12 * j), "light", axes=(o, V((0, 0, 1)).cross(o), V((0, 0, 1))))
            b.beam(V((0, 0, y + 330)), V((math.cos(a) * 190, math.sin(a) * 190, y + 330)), 10, 10, "dim")
        b.turned([(26, y + 250), (26, y + 420), (100, y + 424), (104, y + 440), (40, y + 450), (62, y + 466), (70, y + 486), (70, y + 570), (48, y + 596), (0.1, y + 600)], 28, "mid")
    elif kind == 1:                             # one thick body that gets thinner in steps, ships at both sides, a large pair of fins
        b.turned([(0.1, z), (110, z), (118, z + 14), (118, z + 190), (104, z + 204), (84, z + 210), (84, z + 400), (74, z + 410), (40, z + 420), (40, z + 560), (0.1, z + 560)], 12, "mid")
        for s in (1, -1):
            b.box((s * 190, 0, z + 200), (200, 26, 360), "light"), b.box((s * 190, 24, z + 200), (150, 24, 300), "town"), b.box((s * 190, -24, z + 200), (150, 24, 300), "town")
            b.box((0, s * 250, z + 490), (8, 380, 170), "light")
        b.turned([(40, z + 550), (40, z + 640), (110, z + 644), (112, z + 660), (50, z + 670), (76, z + 690), (76, z + 790), (50, z + 810), (0.1, z + 812)], 28, "mid")
    else:                                       # a spine with six long boxes around it, sky between, then the reactor
        b.turned([(0.1, z), (36, z), (36, z + 980), (0.1, z + 980)], 12, "dim")
        for k in range(4):
            a = math.pi * (k + 0.5) / 2
            o = V((math.cos(a), math.sin(a) * 0.72, 0))
            for j in range(2):
                b.box(o * 150 + V((0, 0, z + 150 + 300 * j)), (120, 66, 260), "mid"), b.box(o * 150 + V((0, math.copysign(40, o.y), z + 150 + 300 * j)), (92, 18, 210), "town"), b.beam(V((0, 0, z + 150 + 300 * j)), o * 140 + V((0, 0, z + 150 + 300 * j)), 24, 24, "dim")
        b.turned([(36, z + 620), (110, z + 624), (114, z + 640), (114, z + 700), (60, z + 716), (36, z + 720)], 24, "light")
        for k in range(6):
            a = math.pi * k / 3
            o = V((math.cos(a), math.sin(a), 0))
            b.box(o * 190 + V((0, 0, z + 800)), (270, 5, 110), "light", axes=(o, V((0, 0, 1)).cross(o), V((0, 0, 1))))
        b.turned([(36, z + 900), (88, z + 904), (90, z + 916), (50, z + 924), (68, z + 940), (68, z + 1030), (40, z + 1050), (0.1, z + 1052)], 24, "mid")
    return out + [b.put()]


def longer():
    """1. As before, with a smaller hub and long towers: round collar in steps, towers that taper in three pieces, one tube from town to town."""
    out = harbour() + tail(470, kind=0)
    b = Mass()
    b.turned([(176, -70), (262, -70), (286, -46), (286, 50), (262, 74), (176, 74)], 36, "mid"), b.turned([(176, -96), (226, -96), (226, -70)], 36, "light")
    out.append(b.put())
    b = Mass()
    b.radial([(262, 78, 66, 18, 0), (330, 58, 50, 14, 0), (344, 46, 42, 12, 0), (560, 40, 36, 10, 0), (566, 36, 32, 9, 0), (770, 30, 28, 8, 0), (800, 44, 40, 10, 0), (850, 72, 70, 14, 0)])
    arc(b, [(1000, -100), (1018, -60), (1018, 60), (1000, 100), (960, 108), (960, -108)], 13, "light"), arc(b, [(960, -92), (960, 92), (910, 80), (910, -80)], 12, "town"), arc(b, [(910, -70), (910, 70), (870, 56), (870, -56)], 8, "town"), arc(b, [(870, -50), (870, 50), (830, 40), (830, -40)], 4.5, "town")
    arc(b, [(978, -13), (978, 13), (952, 13), (952, -13)], 30, "dim")
    return out + six(b)


def leaning():
    """2. Each town stands on two legs: the tower in front with its lifts, a stay behind it that comes from the drum's far end."""
    out = harbour() + tail(470, kind=2)
    b = Mass()
    b.turned([(172, -128), (212, -128), (240, -104), (240, 0), (212, 20), (172, 20)], 36, "mid"), b.turned([(172, 340), (214, 340), (226, 352), (226, 410), (214, 424), (172, 424)], 36, "mid")
    out.append(b.put())
    b = Mass()
    b.radial([(222, 66, 54, 14, -56), (300, 50, 44, 12, -40), (320, 42, 38, 10, -36), (560, 34, 32, 9, 14), (790, 26, 26, 8, 62), (830, 50, 50, 12, 70)])
    for s in (1, -1):
        b.radial([(215, 20, 24, 5, 382), (806, 10, 12, 3, 130)], "dim") if s > 0 else None
    b.radial([(500, 10, 120, 3, 140), (512, 10, 120, 3, 140)], "dim")
    arc(b, [(1000, -60), (1020, -20), (1020, 180), (1000, 220), (955, 236), (955, -76)], 14, "light"), arc(b, [(955, -52), (955, 212), (900, 190), (900, -30)], 13, "town"), arc(b, [(900, 0), (900, 160), (845, 130), (845, 30)], 6, "town")
    arc(b, [(980, 66), (980, 94), (952, 94), (952, 66)], 30, "dim")
    return out + six(b)


def blades():
    """3. Towers as blades: broad along the axis, slim from ahead. Their roots run over the whole hub as ribs, and forwards into a well around the mouth."""
    out = harbour() + tail(470, kind=0)
    b = Mass()
    b.turned([(172, 300), (236, 292), (262, 250), (270, -60), (296, -250), (284, -262), (268, -250), (262, -214), (240, -210), (234, -178), (208, -174), (202, -140), (172, -136)], 36, ("dim", "mid", "mid", "mid", "light", "light", "dim", "light", "dim", "light", "dim", "light"))
    out.append(b.put())
    b = Mass()
    wing = lambda r, x, z0, z1, c: (r, x, (z1 - z0) / 2, c, (z0 + z1) / 2)
    b.radial([wing(262, 46, -256, 330, 12), wing(330, 34, -210, 262, 10), wing(420, 28, -150, 190, 9), wing(620, 23, -100, 120, 8), wing(800, 20, -72, 84, 7), wing(850, 34, -84, 96, 9)], "light")
    arc(b, [(985, -140), (1010, -90), (1010, 90), (985, 140), (940, 150), (940, -150)], 12.5, "light"), arc(b, [(940, -130), (940, 130), (890, 112), (890, -112)], 11.5, "town"), arc(b, [(890, -100), (890, 100), (845, 84), (845, -84)], 5, "town")
    arc(b, [(962, -14), (962, 14), (936, 14), (936, -14)], 30, "dim")
    return out + six(b)


def boats():
    """4. Towns as long as ships, lying along the axis, each on two towers. Seen from the side it is all length."""
    out = harbour() + tail(470, kind=1)
    b = Mass()
    b.turned([(174, -60), (226, -60), (236, -48), (236, 20), (226, 32), (174, 32)], 36, "mid"), b.turned([(174, 250), (226, 250), (236, 262), (236, 330), (226, 342), (174, 342)], 36, "mid")
    out.append(b.put())
    b = Mass()
    for z in (-14, 296):
        b.radial([(222, 50, 40, 12, z), (300, 34, 32, 9, z), (640, 24, 24, 7, z), (690, 44, 40, 10, z)])
    arc(b, [(880, -250), (900, -200), (900, 470), (880, 520), (820, 560), (820, -290)], 9, "light"), arc(b, [(820, -250), (820, 510), (766, 470), (766, -210)], 8, "town"), arc(b, [(766, -130), (766, 400), (715, 360), (715, -90)], 5, "town")
    for z in (-14, 296):
        arc(b, [(846, z - 12), (846, z + 12), (822, z + 12), (822, z - 12)], 30, "dim")
    return out + six(b)


def crown():
    """5. The towers lean forward: one flies in between the towns, and the mouth lies at the bottom."""
    out = harbour() + tail(470, kind=2)
    b = Mass()
    b.turned([(174, -40), (250, -60), (300, -30), (300, 90), (240, 170), (174, 190)], 36, "mid")
    out.append(b.put())
    b = Mass()
    b.radial([(262, 74, 76, 16, 30), (340, 54, 56, 13, -14), (360, 44, 46, 11, -24), (560, 36, 38, 9, -130), (780, 28, 30, 8, -244), (830, 48, 54, 12, -268)])
    arc(b, [(990, -380), (1012, -330), (1012, -220), (990, -170), (945, -160), (945, -390)], 13.5, "light"), arc(b, [(945, -368), (945, -182), (895, -200), (895, -350)], 12.5, "town"), arc(b, [(895, -336), (895, -214), (845, -230), (845, -320)], 6, "town")
    arc(b, [(970, -288), (970, -262), (944, -262), (944, -288)], 30, "dim")
    return out + six(b)


def ring_():
    """6. Towns so long that they nearly close the ring; twelve slim towers in pairs."""
    out = harbour() + tail(470, kind=0)
    b = Mass()
    b.turned([(174, -96), (232, -96), (250, -78), (250, 96), (232, 114), (174, 114)], 36, "mid")
    out.append(b.put())
    b = Mass()
    for s in (1, -1):
        rows = []
        for r, x, w, h, c in ((236, 34, 30, 60, 9), (320, 50, 20, 40, 7), (900, 150, 14, 24, 5), (950, 156, 24, 40, 7)):
            rows.append([(s * x + p, A - r, q) for p, q in oct_(w, h, c)])
        b.rings(rows if s > 0 else rows, "mid")
    arc(b, [(1080, -66), (1096, -36), (1096, 36), (1080, 66), (1040, 74), (1040, -74)], 20, "light"), arc(b, [(1040, -60), (1040, 60), (1000, 50), (1000, -50)], 19, "town"), arc(b, [(1000, -44), (1000, 44), (965, 34), (965, -34)], 12, "town")
    arc(b, [(1064, -10), (1064, 10), (1044, 10), (1044, -10)], 30, "dim")
    return out + six(b)


ALL = [longer, leaning, blades, boats, crown, ring_]


def scene_up():
    sc = bpy.context.scene
    for o in list(sc.objects):
        bpy.data.objects.remove(o)
    w = bpy.data.worlds.new("w")
    sc.world, w.use_nodes = w, True
    w.node_tree.nodes["Background"].inputs[0].default_value = (0.5, 0.55, 0.62, 1)
    w.node_tree.nodes["Background"].inputs[1].default_value = 0.30
    r = sc.render
    r.engine, r.threads_mode, r.threads = "CYCLES", "FIXED", 4
    sc.cycles.device, sc.cycles.use_denoising, sc.cycles.max_bounces, sc.cycles.samples = "CPU", True, 3, int(os.environ.get("SAMPLES", "20"))
    r.film_transparent = True
    r.image_settings.file_format, r.image_settings.color_mode, r.image_settings.color_depth = "OPEN_EXR", "RGBA", "16"
    cam = bpy.data.objects.new("camera", bpy.data.cameras.new("camera"))
    sc.collection.objects.link(cam)
    sc.camera = cam
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    sun.data.energy, sun.data.angle = 4.2, 0.01
    sc.collection.objects.link(sun)
    return sc, cam, sun


def look(sc, cam, sun, eye, to, size, fov=None, ortho=None, light=(-0.55, 0.62, -0.56)):
    e, t = V(eye), V(to)
    z = (e - t).normalized()
    x = V((0, 1, 0)).cross(z).normalized()
    cam.matrix_world = Matrix.Translation(e) @ Matrix((x, z.cross(x), z)).transposed().to_4x4()
    cam.data.type, cam.data.clip_end = ("ORTHO" if ortho else "PERSP"), 20000
    if ortho:
        cam.data.ortho_scale = ortho
    else:
        cam.data.angle = math.radians(fov)
    sun.rotation_euler = V(light).to_track_quat("Z", "Y").to_euler()
    sc.render.resolution_x, sc.render.resolution_y, sc.render.resolution_percentage = *size, 100
    sc.render.filepath = os.path.abspath("out/draw/kestrel/mass.exr")
    bpy.ops.render.render(write_still=True)
    a = pixels(sc.render.filepath)
    os.remove(sc.render.filepath)
    c = a[..., 3:]
    return (255 * np.clip(shown(np.maximum(a[..., :3], 0)) * c + 0.055 * (1 - c), 0, 1) + 0.5).astype(np.uint8)


if __name__ == "__main__":
    only = [int(i) for i in os.environ.get("ONLY", "0,1,2,3,4,5").split(",")]
    made = {}
    for i in only:
        sc, cam, sun = scene_up()
        ALL[i]()
        made[f"q{i}"] = look(sc, cam, sun, (-1750, 640, -2150), (60, -20, 180), (640, 480), fov=46)
        made[f"s{i}"] = look(sc, cam, sun, (-5000, 0, 480), (0, 0, 480), (640, 480), ortho=2500, light=(-0.6, 0.7, -0.35))
        made[f"a{i}"] = look(sc, cam, sun, (0, 0, -5000), (0, 0, 0), (480, 480), ortho=2300, light=(-0.5, 0.6, -0.62))
        print("KESTREL", ALL[i].__name__, flush=True)
    np.savez("out/draw/kestrel/masses.npz", **made)
    words_ = "|".join(ALL[i].__doc__.split("\n")[0] for i in only)
    subprocess.run(["python3", os.path.join(os.path.dirname(os.path.abspath(__file__)), "sheet.py"), "out/draw/kestrel/masses.npz", os.environ.get("TO", "out/draw/kestrel/masses.jpg"), words_], check=True)
