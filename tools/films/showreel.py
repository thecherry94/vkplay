"""A film of our scenes, shot by shot, at the full quality that a window has no time for.

    python tools/films/showreel.py preview [shot ...]      small and quick: one strip of pictures per shot
    python tools/films/showreel.py render  [shot ...]      2560x1440 at 60 pictures a second
    python tools/films/showreel.py join                    puts together what is there (render does that, too)

Every shot is a run of its own with a flight of the camera, written out without compression, encoded by ffmpeg and
then deleted. The best shots come first and the film is joined again after each of them, so that it can be
interrupted at any time. Needs a release build with Ray Reconstruction, ffmpeg, and Pillow for previews.
Everything goes to build/showreel; the film is showreel.mp4 there.
"""
import argparse
import pathlib
import shutil
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools/run"))
import card

OUT = ROOT / "build/showreel"
LANE, COURT = ROOT / "assets/models/night_alley", ROOT / "assets/models/showcase"
FPS = 60
EARLIER = 0.75          # seconds rendered before a shot begins: until then the picture gathers light

NIGHT = ["--model", LANE / "night_alley_walker.gltf", "--environment", LANE / "night_sky.hdr"]
RAIN = ["sun_strength=0", "exposure=1", "auto_exposure=1", "exposure_strength=0.3", "bloom=0.05", "fog=0.04", "fog_height=6", "steam=1", "rain=1"]
DAY = ["--model", COURT / "showcase.gltf"]
SUN = ["sun_azimuth=62", "sun_elevation=60", "sun_size=0.53", "bloom=0.05"]

# In the order of the film. scene, settings, where the clock starts (the walker is at z = 5.35 - clock), seconds, and
# the way of the camera: second, x, y, z, yaw, pitch. fade: "in", "out".
SHOTS = {
    "court": (DAY, SUN + ["exposure=1.5"], 0, 6, [(0, 4.35, 1.65, 3.85, 48, -3), (6, 3.3, 1.6, 3.2, 58, -2)], "in"),
    "pool": (DAY, SUN + ["exposure=1.4"], 0, 5, [(0, -0.9, 0.75, 3.3, -20, -18), (5, 0.5, 0.7, 3.3, -8, -15)], ""),
    "vat": (DAY, SUN + ["exposure=1.4"], 0, 5, [(0, 0.0, 1.4, -1.0, 20, -9), (5, 0.45, 1.3, -1.7, 34, -11)], "out"),
    "puddle": (NIGHT, RAIN, 1.35, 8, [(0, 0.24, 0.34, 3.62, 9, 0), (8, 0.02, 0.42, 2.72, 3, 1)], "in"),
    "follow": (NIGHT, RAIN, 4.2, 9, [(0, 0.05, 1.05, 4.2, 6, 0), (9, 0.10, 1.5, -4.6, 5, 1)], ""),
    "bar": (NIGHT, RAIN, 5.2, 7, [(0, 0.80, 1.45, 0.4, 46, -4), (7, 0.55, 1.4, -1.3, 62, -4)], ""),
    "cat": (NIGHT, RAIN, 14, 6, [(0, 1.02, 1.16, 4.15, -16, -1), (6, 1.46, 1.27, 3.72, -8, -1)], ""),
    "vending": (NIGHT, RAIN, 9, 5, [(0, -0.15, 1.35, 0.2, -33, -3), (5, 0.10, 1.4, -0.75, -45, -4)], ""),
    "workshop": (NIGHT, RAIN, 12, 7, [(0, 0.15, 1.5, -4.4, -58, -2), (7, 0.45, 1.5, -6.3, -80, -3)], ""),
    "umbrellas": (NIGHT, RAIN, 17, 6, [(0, 0.3, 1.5, -3.2, 10, 20), (6, 0.15, 1.6, -5.4, 4, 27)], ""),
    "back": (NIGHT, RAIN, 21, 9, [(0, -0.60, 1.65, -9.2, -152, 6), (9, -0.30, 0.46, -12.3, -173, 3)], "out"),
}
FIRST_THE_BEST = ["follow", "puddle", "cat", "back", "bar", "workshop", "umbrellas", "vending", "pool", "court", "vat"]


def program(name):
    found = next((p for p in (ROOT / "build").glob(f"*release*/{name}*") if p.stem == name and p.suffix in ("", ".exe")), None)
    return found or sys.exit(f"no release build of {name} below {ROOT / 'build'}")


def film(name, exe, size, quality, folder):
    """The pictures of one shot in `folder`; the first to be used is number EARLIER * FPS."""
    scene, settings, clock, seconds, way, _ = SHOTS[name]
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    flight = folder / "flight.txt"
    # The camera is on its way already when the shot begins, and still when it ends.
    speed = [(b - a) / (way[-1][0] - way[0][0]) for a, b in zip(way[0], way[-1])]
    before = [a - s * EARLIER for a, s in zip(way[0], speed)]
    after = [a + s for a, s in zip(way[-1], speed)]
    flight.write_text("".join(" ".join(f"{v:.5f}" for v in [p[0] - before[0], *p[1:]]) + "\n" for p in [before, *way, after]))
    frames, kept = round((seconds + EARLIER) * FPS), round(seconds * FPS)
    asked = settings + ["renderer=2", "upscaler=3", f"quality={quality}", f"time={clock}", "time=-1@1"]
    command = [exe, *scene, "--flight", flight, "--size", size, "--frames", frames, "--record", kept, "--screenshot", folder / "f.ppm"]
    command = [str(word) for word in command] + [word for setting in asked for word in ("--set", setting)]
    with card.Lock(), open(folder / "log.txt", "w") as log:
        code = card.run(command, limit=1200, out=log)
    if code:
        sys.exit(f"{name}: code {code}, see {folder / 'log.txt'}")
    return frames - kept, kept


def encode(name, folder, first, count, target):
    fade = SHOTS[name][5]
    filters = ["format=yuv420p"]
    if fade == "in":
        filters.insert(0, "fade=in:0:50")
    if fade == "out":
        filters.insert(0, f"fade=out:{count - 60}:60")
    unfinished = target.with_suffix(".part.mp4")
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-framerate", str(FPS), "-start_number", str(first), "-i", str(folder / "f_%04d.ppm"),
                    "-vf", ",".join(filters), "-c:v", "libx264", "-preset", "medium", "-crf", "16", "-colorspace", "bt709", "-color_primaries", "bt709",
                    "-color_trc", "bt709", "-movflags", "+faststart", str(unfinished)], check=True)
    unfinished.replace(target)


def join():
    there = [OUT / f"{name}.mp4" for name in SHOTS if (OUT / f"{name}.mp4").exists()]
    if not there:
        return
    (OUT / "list.txt").write_text("".join(f"file '{p.name}'\n" for p in there))
    unfinished = OUT / "showreel.part.mp4"
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-f", "concat", "-i", str(OUT / "list.txt"), "-c", "copy", "-movflags", "+faststart",
                    str(unfinished)], check=True)
    unfinished.replace(OUT / "showreel.mp4")
    print(f"{OUT / 'showreel.mp4'}: {len(there)} of {len(SHOTS)} shots", flush=True)


def strip(name, folder, first, count):
    from PIL import Image
    pictures = [Image.open(folder / f"f_{first + round(i * (count - 1) / 5):04d}.ppm") for i in range(6)]
    w, h = pictures[0].size
    sheet = Image.new("RGB", (2 * w, 3 * h))
    for i, picture in enumerate(pictures):
        sheet.paste(picture, (i % 2 * w, i // 2 * h))
    sheet.save(OUT / f"preview_{name}.png")
    print(OUT / f"preview_{name}.png", flush=True)


def main():
    parser = argparse.ArgumentParser(description="A film of our scenes.")
    parser.add_argument("what", choices=("preview", "render", "join"))
    parser.add_argument("shots", nargs="*", help=", ".join(SHOTS))
    parser.add_argument("--size", default="2560x1440")
    asked = parser.parse_args()
    if unknown := set(asked.shots) - set(SHOTS):
        parser.error(f"no such shot: {', '.join(unknown)}")
    OUT.mkdir(parents=True, exist_ok=True)
    if asked.what != "join":
        exe = program("vkplay")
        for name in [n for n in FIRST_THE_BEST if not asked.shots or n in asked.shots]:
            folder = OUT / f"frames_{name}"
            if asked.what == "preview":
                strip(name, folder, *film(name, exe, "640x360", 1, folder))
            else:
                encode(name, folder, *film(name, exe, asked.size, 0, folder), OUT / f"{name}.mp4")
                join()
            shutil.rmtree(folder)
    else:
        join()


if __name__ == "__main__":
    main()
