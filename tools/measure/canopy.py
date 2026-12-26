"""How much of the light that falls on a field comes back, and does it matter how finely the field is made?

A small piece of each kind (`make_land field`) is lit by sun and sky and followed by the path tracer's own shader on the processor
(`path_on_cpu`). What it sends to an eye above it, or at 20 degrees above the ground with the sun before and behind, is divided by what a white
sheet would send. No card is needed.

  canopy.py [--build build/linux-release] [--land assets/made/land] [--kind tall wheat ...] [--samples 24] [--check 0.1]

Printed for red, green and blue: a field of squares of 1 m, then the same out of squares of 4 and 8 m compared with it, and what the land is painted with
further out. --check: ends with 1 if one of them is further off than that.
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

KINDS = ["tall", "flowers", "lush", "dry", "buttercups", "sorrel", "lawn", "mown", "hay", "barley", "wheat", "maize"]
HIGH = [0.75, 0.70, 0.85, 0.5, 0.6, 0.7, 0.1, 0.1, 0.1, 0.8, 0.8, 0.9]      # metres, about where the eye should look at
SUN = 50.0          # degrees above the ground, a June afternoon
# Where the eye is, seen from the middle of the field's top, and where it looks. It sees 12 degrees.
VIEWS = {"above": (0, 17.0, 0, 0, -89.9), "sun behind": (0, 5.82, 16, 0, -20), "sun before": (0, 5.82, -16, 180, -20), "sun beside": (16, 5.82, 0, 90, -20)}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build", type=Path, default=Path("build/linux-release"))
    parser.add_argument("--land", type=Path, default=Path("assets/made/land"), help="where the pictures are")
    parser.add_argument("--kind", nargs="*", default=KINDS, choices=KINDS)
    parser.add_argument("--sizes", type=int, nargs="*", default=[0, 1, 2, 3], help="0: squares of 1 m, 1: of 4, 2: of 8, 3: what the land is painted with")
    parser.add_argument("--samples", type=int, default=24)
    parser.add_argument("--earth", action="store_true", help="below all of them; otherwise only below squares of 1 m, and what the land is painted with below the others")
    parser.add_argument("--check", type=float)
    options = parser.parse_args()
    worst = 0
    with tempfile.TemporaryDirectory() as folder:
        folder = Path(folder)
        try:
            os.symlink((options.land / "textures").resolve(), folder / "textures")
        except OSError:                             # Windows asks for a right to do that
            shutil.copytree(options.land / "textures", folder / "textures")
        exe = options.build.resolve()

        def light(kind, size, ground):
            name = KINDS[kind]
            subprocess.run([exe / "make_land", "field", str(kind), str(size), folder, *([str(c) for c in ground] if ground else [])], check=True, stdout=subprocess.DEVNULL)
            top = HIGH[kind] if size < 3 else 0
            eyes = "/".join(f"{x},{y + top},{z},{yaw},{pitch}" for x, y, z, yaw, pitch in VIEWS.values())
            text = subprocess.run([exe / "path_on_cpu", folder / f"field_{name}_{size}.gltf", eyes, folder / "seen.pfm", "--size", "32x32", "--set", "fov=12",
                                   "--set", f"samples={options.samples if size < 3 else 4}", "--set", "sun_azimuth=0", "--set", f"sun_elevation={SUN}"], check=True, capture_output=True, text=True).stdout
            return [[float(v) for v in found] for found in re.findall(r"mean light (\S+) (\S+) (\S+)", text)]

        white = light(0, 3, (0.5, 0.5, 0.5))[0]                 # it looks the same from everywhere
        print("share of the light that comes back, in per cent: red green blue")
        for name in options.kind:
            kind = KINDS.index(name)
            seen = [light(kind, size, None if size == 0 or options.earth else (2, 2, 2)) for size in options.sizes]
            for n, view in enumerate(VIEWS):
                got = [[50 * a / b for a, b in zip(one[n], white)] for one in seen]
                line = f"{name:11} {view:11}  " + " ".join(f"{v:5.1f}" for v in got[0])
                for size, other in list(zip(options.sizes, got))[1:]:
                    ratio = [a / b for a, b in zip(other, got[0])]
                    worst = max(worst, *(abs(r - 1) for r in ratio))
                    line += f"  | {['1 m', '4 m', '8 m', 'sheet'][size]} " + " ".join(f"{v:.2f}" for v in ratio)
                print(line, flush=True)
    if options.check is not None and worst > options.check:
        print(f"squares of one kind differ by {100 * worst:.0f} per cent in one colour, {100 * options.check:.0f} are allowed")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
