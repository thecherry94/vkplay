"""Compares versions of the real-time renderer: calm, late, right, fast.

    measure.py same --old <folder>          the court, with nothing that moves: is it the same bit for bit?
    measure.py swim                         does noise crawl? ten views, camera at rest and walking
    measure.py shadow                       a shadow that glides over the street: how much of its change is missing?
    measure.py trails                       somebody's mirror image in a puddle: what is left of the old one?
    measure.py truth                        puddles against the reference: right, and as soft as they should be?
    measure.py time                         GPU time per pass at 1920x1080
    measure.py mask                         (CPU) makes puddle_mask.png anew, for `trails`
    measure.py selftest                     (CPU) are the numbers right? on pictures with known answers

Several steps may be named at once. What is compared are variants: a folder with
the programs of a release build, and settings if wanted.

    --new <folder>  default build/release       --old <folder>  a build from before a change
    --variant off=build/release:denoise_steps=59,rt_mirrors=0       as many as you like
    --upscaler 1 2 3   default 1 (ours); 2 is DLSS, 3 Ray Reconstruction; 0 none
    --seeds 4 --view lamps street --out build/measure --again (make reference pictures anew)

Needs a GPU but for the last two, Python 3.9 and Pillow. One program at a time
runs on the card (tools/run/card.py), and the first that fails ends it all. What
the numbers mean: tools/measure/README.md.
"""
import argparse
import json
import math
import os
import shutil
import statistics
import struct
import subprocess
import sys
from array import array
from pathlib import Path

try:
    from PIL import Image, ImageFilter
except ImportError:
    sys.exit("measure.py needs Pillow: python -m pip install pillow")

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / "tools/run"))
import card     # noqa: E402    one program on the card at a time, and a look at the driver's log afterwards

LANE_FOLDER = ROOT / "assets/models/night_alley"
NIGHT = ["--environment", str(LANE_FOLDER / "night_sky.hdr"), "--set", "sun_strength=0", "--set", "exposure=1.3"]
WALKER = ["--model", str(LANE_FOLDER / "night_alley_walker.gltf"), *NIGHT]      # the lane, and somebody walks through it
EMPTY = ["--model", str(LANE_FOLDER / "night_alley_moving.gltf"), *NIGHT]       # the same lane and wind, and nobody
COURT = ["--model", str(ROOT / "assets/models/showcase/showcase.gltf"), "--set", "sun_azimuth=62", "--set", "sun_elevation=40", "--set", "sun_size=0.53"]

# Name: scene, camera, its movement per frame, further settings.
VIEWS = {
    "lamps": (WALKER, "0.05,0.34,3.35,9.7,-34", "", ["time=2"]),                    # a puddle that mirrors lanterns
    "neon": (WALKER, "0.05,0.34,3.35,-4,-28", "", ["time=2"]),                      # one with a neon sign
    "lampswalk": (WALKER, "-0.25,0.34,3.35,9.7,-34", "move:0.01,0,0", ["time=2"]),
    "neonwalk": (WALKER, "-0.25,0.34,3.35,-4,-28", "move:0.01,0,0", ["time=2"]),
    "street": (WALKER, "0.1,1.15,4.9,0,-4", "move:0,0,-0.012", ["time=2"]),
    "shop": (WALKER, "-1.0,1.5,-2.9,-42,1", "turn:0.3", ["time=2"]),                # many lamps, glazed tiles
    "bar": (WALKER, "0.75,1.45,0.2,48,-14", "", ["time=7", "time=-1@1"]),           # somebody walks by, as in `shadow`
    "passer": (WALKER, "0.1,1.15,4.9,0,-4", "", ["time=7", "time=-1@1"]),           # the same walk from the end of the lane
    "wind": (EMPTY, "0.1,1.15,4.9,0,-4", "", []),                                   # the clock runs: lanterns sway
    "pool": (COURT, "0,0.75,3.3,0,-24", "move:0.02,0,0", ["exposure=1.4"]),
    "gallery": (COURT, "-4.3,1.6,-3.7,-125,-4", "turn:0.4", ["exposure=1.5"]),      # walls lit by small lamps
}
COURT_VIEWS = {     # nothing in the court can move
    "gallery": ("-4.3,1.6,-3.7,-125,-4", "turn:0.4", "1.5"),
    "court": ("4.2,1.65,3.75,50,-3", "orbit:0.25,5", "1.5"),
    "pool": ("-0.9,0.75,3.3,-20,-18", "move:0.02,0,0", "1.4"),
    "vat": ("0,1.35,-1.2,22,-10", "move:0.008,0,0.004", "1.4"),
}
SIZE = "640x360"
EXE = ".exe" if os.name == "nt" else ""


# ---- Running programs ------------------------------------------------------------
class Variant:
    def __init__(self, name, folder, settings):
        self.name, self.folder, self.settings = name, Path(folder).resolve(), settings

    def program(self, name):
        path = self.folder / (name + EXE)
        if not path.exists():
            sys.exit(f"{path} is missing: --new and --old name the folder of a build (scripts/build.ps1 -Preset release)")
        return path


def run(folder, command, seconds=90, on_card=True):
    """What it says. A failure ends everything: a GPU in trouble should not get the next program."""
    folder.mkdir(parents=True, exist_ok=True)
    os.chdir(folder)        # programs leave their log where they are started; all paths here are absolute
    command = [str(c) for c in command]
    with open(folder / "said.txt", "w+b") as out:
        if on_card:
            with card.Lock():
                code = card.run(command, seconds, out)
        else:
            code = subprocess.run(command, stdin=subprocess.DEVNULL, stdout=out, stderr=subprocess.STDOUT, timeout=seconds).returncode
        out.seek(0)
        said = out.read().decode("utf-8", "replace")
    if code:
        sys.exit(f"exit code {code}: {' '.join(command)}\n{said[-2000:]}")
    return said


def sets(*settings):
    return [word for s in settings for word in ("--set", s)]


def picture(out, variant, scene, camera, file, settings=(), more=(), seconds=90):
    # The variant's own settings come last, so that they win.
    return run(out, [variant.program("vkplay"), *scene, "--camera", camera, *more, *sets(*settings, *variant.settings), "--screenshot", file], seconds)


# ---- Reading pictures --------------------------------------------------------------
def write_pfm(file, w, h, rgb):
    """rgb: floats, first row on top."""
    rows = [rgb[y * w * 3:(y + 1) * w * 3] for y in range(h)]
    with open(file, "wb") as f:
        f.write(f"PF\n{w} {h}\n-1.0\n".encode())
        for row in reversed(rows):
            f.write(struct.pack(f"<{w * 3}f", *row))


def brightness(file):
    """Of a .pfm in linear light: width, height, one number per pixel, first row on top."""
    with open(file, "rb") as f:
        if f.readline().strip() != b"PF":
            sys.exit(f"{file} is no colour .pfm")
        w, h = map(int, f.readline().split())
        little = float(f.readline()) < 0
        a = array("f")
        a.frombytes(f.read(w * h * 12))
    if little != (sys.byteorder == "little"):
        a.byteswap()
    flat = [0.2126 * r + 0.7152 * g + 0.0722 * b for r, g, b in zip(a[0::3], a[1::3], a[2::3])]
    return w, h, [v for y in range(h - 1, -1, -1) for v in flat[y * w:(y + 1) * w]]


def smooth(v, w, h):
    """Means of 5 x 5 pixels; 0 at the edge."""
    out = [0.0] * len(v)
    columns = [sum(v[y * w + x] for y in range(5)) for x in range(w)]
    for y in range(2, h - 2):
        if y > 2:
            columns = [c + v[(y + 2) * w + x] - v[(y - 3) * w + x] for x, c in enumerate(columns)]
        total = sum(columns[:5])
        for x in range(2, w - 2):
            if x > 2:
                total += columns[x + 2] - columns[x - 3]
            out[y * w + x] = total / 25
    return out


def blocks(file):
    """Means of 8 x 8 pixels, one list per colour."""
    p = Image.open(file).convert("RGB")
    w, h = p.size[0] // 8 * 8, p.size[1] // 8 * 8
    return [struct.unpack(f"{w * h // 64}f", c.crop((0, 0, w, h)).convert("F").resize((w // 8, h // 8), Image.BOX).tobytes()) for c in p.split()]


# ---- The numbers -------------------------------------------------------------------
def swim_of(film_a, film_b, where=None):
    """Two films of the same with other random numbers differ by noise alone, and by that of both. where: one bool per block."""
    differences = []
    for a, b in zip(film_a, film_b):
        differences.append([(x - y) / math.sqrt(2) for p, q in zip(blocks(a), blocks(b)) for x, y, counts in
                            zip(p, q, where or [True] * len(p)) if counts])
    changes = [(x - y) ** 2 for before, now in zip(differences, differences[1:]) for x, y in zip(now, before)]
    return math.sqrt(sum(changes) / len(changes)) if changes else 0


def blocks_near(with_it, without, columns):
    """Blocks in which two films differ by more than 1.5 steps in their means, and those next to them: somebody is there, or their shadow."""
    def mean(film):
        frames = [blocks(file) for file in film]
        return [[sum(values) / len(frames) for values in zip(*(frame[c] for frame in frames))] for c in range(3)]
    a, b = mean(with_it), mean(without)
    differs = [max(abs(a[c][i] - b[c][i]) for c in range(3)) > 1.5 for i in range(len(a[0]))]
    return [any(differs[j * columns + i] for j in range(max(n // columns - 1, 0), min(n // columns + 2, len(differs) // columns))
                for i in range(max(n % columns - 1, 0), min(n % columns + 2, columns))) for n in range(len(differs))]


def figure_mask(with_it, without):
    """Where two pictures of base colours differ, and 3 pixels around it."""
    a, b = Image.open(with_it).convert("RGB"), Image.open(without).convert("RGB")
    differs = bytes(255 if abs(x[0] - y[0]) + abs(x[1] - y[1]) + abs(x[2] - y[2]) > 6 else 0
                    for x, y in zip(zip(*[iter(a.tobytes())] * 3), zip(*[iter(b.tobytes())] * 3)))
    return Image.frombytes("L", a.size, differs).filter(ImageFilter.MaxFilter(7)).tobytes()


def shadow_places(folder):
    """1 where the shadow has gone within the 15 frames, 2 where it has come, 0 elsewhere and on the figure."""
    w, h, now = brightness(folder / "truth_with_now.pfm")
    then, bare_now, bare_then = (brightness(folder / f"truth_{n}.pfm")[2] for n in ("with_then", "without_now", "without_then"))
    figure = [max(a, b) for a, b in zip(*(figure_mask(folder / f"figure_with_{t}.png", folder / f"figure_without_{t}.png") for t in ("now", "then")))]
    smoothed = [smooth(v, w, h) for v in (now, then, bare_now, bare_then)]
    kind = []
    for hidden, n, t, bn, bt in zip(figure, *smoothed):
        lit = (n / bn if bn > 1e-6 else 1) - (t / bt if bt > 1e-6 else 1)      # of the light there would be without anybody
        kind.append(0 if hidden or bn <= 0 else 1 if lit > 0.05 else 2 if lit < -0.05 else 0)
    Image.frombytes("L", (w, h), bytes((0, 255, 128)[k] for k in kind)).save(folder / "places.png")
    return kind, now, then


def missing(kind, place, now, then, films, stills):
    """How much of the change is not there yet, in per cent, and how sure that is. Films against the same moment held still."""
    total = lambda v: sum(x for x, k in zip(v, kind) if k == place)
    change = (total(now) - total(then)) / total(now)
    off = [(total(f) / total(s) - 1) / -change * 100 for f, s in zip(films, stills)]
    return 100 * change, statistics.mean(off), statistics.stdev(off) / math.sqrt(len(off)) if len(off) > 1 else 0


# ---- The steps ---------------------------------------------------------------------
def step_same(o):
    if len(o.variants) < 2:
        sys.exit("same: needs a second variant, --old <folder> or --variant")
    for name, (camera, path, exposure) in COURT_VIEWS.items():
        files = []
        for v in o.variants[:2]:
            files.append(o.out / "same" / f"{name}_{v.name}.pfm")
            picture(o.out / "same", v, COURT, camera, files[-1], ["renderer=2", f"upscaler={o.upscaler[0]}", f"exposure={exposure}"],
                    ["--size", SIZE, "--path", path, "--frames", "64"])
        print(f"{name:8} {'the same, bit for bit' if files[0].read_bytes() == files[1].read_bytes() else 'DIFFERENT'}", flush=True)


def step_swim(o):
    for name in o.view or VIEWS:
        scene, camera, path, settings = VIEWS[name]
        for u in o.upscaler:
            def record(v, folder, scene, seed):
                picture(folder, v, scene, camera, folder / f"f{seed}.png",
                        [*settings, "renderer=2", f"upscaler={u}", "quality=1", f"seed={seed}"],
                        ["--size", SIZE, "--frames", "64", "--record", "16", *(["--path", path] if path else [])])
                return [folder / f"f{seed}_{i:04d}.png" for i in range(48, 64)]
            near = None
            for v in o.variants:
                films = [record(v, o.out / "swim" / f"{name}_{u}_{v.name}", scene, seed) for seed in range(1, o.seeds + 1)]
                if near is None and scene is WALKER:    # the same for all variants: where the first differs from a lane with nobody in it
                    near = blocks_near(films[0], record(v, o.out / "swim" / f"{name}_{u}_nobody", EMPTY, 1), int(SIZE.split("x")[0]) // 8)
                pairs = list(zip(films[0::2], films[1::2]))
                swim = lambda where: statistics.mean(swim_of(a, b, where) for a, b in pairs)
                apart = f"   near the walker ({100 * sum(near) / len(near):.0f} %) {swim(near):.3f}, elsewhere {swim([not n for n in near]):.3f}" if near else ""
                print(f"{name:10} upscaler {u} {v.name:8} swim {swim(None):.3f}{apart}   (pairs: {' '.join(f'{swim_of(a, b):.3f}' for a, b in pairs)})", flush=True)


def step_shadow(o):
    """The walker passes the bar; 7.5 and 7.75 seconds after the start their shadow lies on its front and on the street."""
    folder, camera, size = o.out / "shadow", "0.75,1.45,0.2,48,-14", ["--size", SIZE]
    first = o.variants[0]
    plain = Variant("reference", first.folder, [])
    for who, scene in (("with", WALKER), ("without", EMPTY)):
        for when, time in (("then", "7.5"), ("now", "7.75")):
            truth, figure = folder / f"truth_{who}_{when}.pfm", folder / f"figure_{who}_{when}.png"
            if o.again or not truth.exists() or not figure.exists():
                picture(folder, plain, scene, camera, truth, [f"time={time}", "renderer=1", "fast=1", "samples=2000", "samples_per_frame=8"], size, 300)
                picture(folder, plain, scene, camera, figure, [f"time={time}", "view=1"], [*size, "--frames", "2"])
    kind, now, then = shadow_places(folder)
    for u in o.upscaler:
        for v in o.variants:
            films, stills = [], []
            common = ["renderer=2", f"upscaler={u}", "quality=0"]
            for seed in range(1, o.seeds + 1):
                film, still = folder / f"film_{u}_{v.name}_{seed}.pfm", folder / f"still_{u}_{v.name}_{seed}.pfm"
                picture(folder, v, WALKER, camera, film, ["time=7", "time=-1@1", *common, f"seed={seed}"], [*size, "--frames", "46"])
                picture(folder, v, WALKER, camera, still, ["time=7.75", *common, f"seed={seed}"], [*size, "--frames", "46"])
                films.append(brightness(film)[2])
                stills.append(brightness(still)[2])
            for place, word in ((1, "gone"), (2, "come")):
                change, share, unsure = missing(kind, place, now, then, films, stills)
                print(f"upscaler {u} {v.name:8} shadow just {word}: light changes by {change:+.1f} % in 15 frames, {share:.0f} % of that is missing, give or take {unsure:.0f}", flush=True)


def step_trails(o):
    cmake = shutil.which("cmake")
    if not cmake:
        sys.exit("trails: cmake is not in the PATH")
    for u in o.upscaler:
        for v in o.variants:
            folder = o.out / "trails" / f"{u}_{v.name}"
            settings = " ".join(["sun_strength=0", "exposure=1.3", "renderer=2", f"upscaler={u}", "quality=1", *v.settings])
            said = run(folder, [cmake, f"-DPROGRAM={v.program('vkplay').as_posix()}", f"-DCHECK={v.program('check_trails').as_posix()}",
                                f"-DMODEL={(LANE_FOLDER / 'night_alley_walker.gltf').as_posix()}", "-DPOSE=0.05,0.34,3.35,9.7,-34",
                                f"-DOPTIONS=--environment {(LANE_FOLDER / 'night_sky.hdr').as_posix()}", f"-DSETTINGS={settings}", f"-DSIZE={SIZE}", "-DALL=50",
                                "-DTILE=95", "-DSPEED=1", "-DFROM=4", f"-DMASK={(HERE / 'puddle_mask.png').as_posix()}", f"-DOUT={folder.as_posix()}",
                                "-P", ROOT / "src/scenes/model/trails.cmake"], 600)
            for line in said.splitlines():
                if "are left" in line or "frames late" in line:
                    print(f"upscaler {u} {v.name:8} {line.split(': ', 1)[-1].strip()}", flush=True)


def step_truth(o):
    folder = o.out / "truth"
    for name in ("lamps", "neon"):
        scene, camera, _, settings = VIEWS[name]
        reference = folder / f"{name}.pfm"
        if o.again or not reference.exists():
            picture(folder, Variant("reference", o.variants[0].folder, []), scene, camera, reference,
                    [*settings, "renderer=1", "fast=1", "samples=4000", "samples_per_frame=16"], ["--size", SIZE], 300)
        for v in o.variants:
            for seed in range(1, o.seeds + 1):
                file = folder / f"{name}_{v.name}_{seed}.pfm"
                picture(folder, v, scene, camera, file, [*settings, "renderer=2", "upscaler=0", f"seed={seed}"], ["--size", SIZE, "--frames", "40"])
                said = run(folder, [v.program("compare_light"), file, reference, "--exposure", "1.3", "--at-most", "1000"], on_card=False)
                print(f"{name:6} {v.name:8} seed {seed}: {next(l for l in said.splitlines() if 'error' in l)}", flush=True)


def step_time(o):
    folder = o.out / "time"
    for name in o.view or ("lamps", "street", "gallery"):
        scene, camera, _, settings = VIEWS[name]
        for u in o.upscaler:
            found = {v.name: {} for v in o.variants}
            for turn in range(3):       # in turns, since a warm laptop gets slower
                for v in o.variants:
                    file = folder / f"{name}_{u}_{v.name}_{turn}.json"
                    folder.mkdir(parents=True, exist_ok=True)
                    run(folder, [v.program("vkplay"), *scene, "--camera", camera, "--size", "1920x1080", "--frames", "200",
                                 *sets(*settings, "renderer=2", f"upscaler={u}", "quality=1", "scale=0.667", *v.settings), "--benchmark", file], 180)
                    for p in json.loads(file.read_text(encoding="utf-8"))["passes"]:
                        found[v.name].setdefault(p["name"], []).append(p["median_ms"])
            print(f"{name}, upscaler {u}: ms, the middle of three medians\n{'':24}" + "".join(f"{v.name:>10}" for v in o.variants))
            for p in dict.fromkeys(p for passes in found.values() for p in passes):
                row = [statistics.median(found[v.name][p]) if p in found[v.name] else None for v in o.variants]
                print(f"  {p:22}" + "".join(f"{x:10.3f}" if x is not None else f"{'-':>10}" for x in row), flush=True)


def step_mask(o):
    run(o.out / "mask", [o.variants[0].program("realtime_on_cpu"), LANE_FOLDER / "night_alley_walker.gltf", "0.05,0.34,3.35,9.7,-34", "--size", SIZE, "--frames", "46",
                         "--environment", LANE_FOLDER / "night_sky.hdr", *sets("from=4", "sun_strength=0"), "--mirrored-mask", HERE / "puddle_mask.png"], 3600, on_card=False)
    print(HERE / "puddle_mask.png")


def step_selftest(o):
    """Pictures with known answers: a shadow that is a third late, and noise of a known size."""
    folder = o.out / "selftest"
    folder.mkdir(parents=True, exist_ok=True)
    w, h = 96, 64
    # A shadow of half the light, 24 pixels wide, that has moved by 12. The figure stands in the upper left.
    light = lambda x, y, edge: 0.4 * (0.5 if edge <= x < edge + 24 else 1) * (1 + 0.3 * ((x // 3 + y // 3) % 2))
    field = lambda edge: [v for y in range(h) for x in range(w) for v in [light(x, y, edge)] * 3]
    for who in ("with", "without"):
        for when, edge in (("then", 30), ("now", 42)):
            write_pfm(folder / f"truth_{who}_{when}.pfm", w, h, field(edge if who == "with" else 1000))
            Image.frombytes("RGB", (w, h), bytes(200 if who == "with" and x < 8 and y < 8 else 50 for y in range(h) for x in range(w) for _ in range(3))).save(folder / f"figure_{who}_{when}.png")
    kind, now, then = shadow_places(folder)
    late = [n + (t - n) / 3 for n, t in zip(now, then)]
    wrong = 0

    def check(what, value, right, within):
        nonlocal wrong
        ok = abs(value - right) <= within
        wrong += not ok
        print(f"{what}: {value:.3f}, should be {right:.3f}{'' if ok else '   WRONG'}")

    for place, word in ((1, "gone"), (2, "come")):
        check(f"missing where a shadow has just {word}, per cent", missing(kind, place, now, then, [late], [now])[1], 100 / 3, 0.5)
        check(f"the same if nothing is late", missing(kind, place, now, then, [now], [now])[1], 0, 1e-6)
    check("pixels on the figure that were judged", sum(1 for i, k in enumerate(kind) if k and i % w < 11 and i // w < 11), 0, 0)
    # Films of grey blocks that go up and down by 4 in turns, the other film the other way: each block differs by 8, then -8.
    for film, sign in ((1, 1), (2, -1)):
        for i in range(4):
            Image.new("RGB", (32, 32), (100 + 4 * sign * (-1) ** i,) * 3).save(folder / f"f{film}_{i}.png")
    films = [[folder / f"f{film}_{i}.png" for i in range(4)] for film in (1, 2)]
    check("swim", swim_of(*films), 16 / math.sqrt(2), 1e-3)
    check("swim of a film against itself", swim_of(films[0], films[0]), 0, 1e-6)
    # Somebody in the upper left block of the first film's pictures: that block and its three neighbours count as near.
    for file in films[0]:
        with Image.open(file) as p:
            p.load()
        p.paste((200, 0, 0), (0, 0, 8, 8))
        p.save(file.with_name(f"near_{file.name}"))
    near = blocks_near([f.with_name(f"near_{f.name}") for f in films[0]], films[0], 4)
    check("blocks near somebody", sum(near[i] for i in (0, 1, 4, 5)) - sum(near) + 4, 4, 0)
    check("swim there alone", swim_of(*films, near), 16 / math.sqrt(2), 1e-3)
    if wrong:
        sys.exit(f"{wrong} wrong")
    print("all as it should be")


STEPS = {name[5:]: f for name, f in globals().items() if name.startswith("step_")}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("steps", nargs="+", choices=list(STEPS))
    parser.add_argument("--new", default=ROOT / "build/release")
    parser.add_argument("--old")
    parser.add_argument("--variant", action="append", default=[], metavar="NAME=FOLDER[:setting,...]")
    parser.add_argument("--upscaler", nargs="+", default=["1"], choices=["0", "1", "2", "3"])
    parser.add_argument("--view", nargs="+", choices=list(VIEWS), help="for swim and time")
    parser.add_argument("--seeds", type=int, default=4, help="an even number: films are compared in pairs")
    parser.add_argument("--out", type=Path, default=ROOT / "build/measure")
    parser.add_argument("--again", action="store_true", help="make the reference pictures anew: after any change to a scene or a material")
    o = parser.parse_args()
    o.out = o.out.resolve()
    if o.seeds < 2 or o.seeds % 2:
        parser.error("--seeds must be even")
    o.variants = [Variant("new", o.new, [])] + ([Variant("old", o.old, [])] if o.old else [])
    for text in o.variant:
        name, _, rest = text.partition("=")
        # A folder may begin with a drive letter; settings follow the last colon after that.
        folder, colon, settings = rest.rpartition(":")
        if not colon or (len(folder) == 1 and settings[:1] in "/\\"):
            folder, settings = rest, ""
        if not name or not folder:
            parser.error(f"--variant {text}: NAME=FOLDER or NAME=FOLDER:setting,...")
        o.variants.append(Variant(name, folder, [s for s in settings.split(",") if s]))
    for step in o.steps:
        print(f"== {step}", flush=True)
        STEPS[step](o)


if __name__ == "__main__":
    main()
