"""Films of people at one to two metres, to judge faces by: 10 seconds each, 1920x1080, as fast as life.

    python3 tools/films/faces.py film today                          all four clips, into out/faces/<clip>_today.mp4
    python3 tools/films/faces.py film looks A B -- glances=1@240     two of them, with other settings (this one from the 240th picture on)
    python3 tools/films/faces.py film old A --program build/before/vkplay
    python3 tools/films/faces.py blind A today alive                 the same films without names, and key.txt

    A  a passer-by, 1.5 m away, in the light of the arcade
    B  somebody who stands before it and waits, while the camera drifts past
    C  a passer-by at half past five, with the low sun behind him
    D  the passer-by of A, while somebody walks beside him and looks at him all the time

Beside each film lies <clip>_<name>.png: twelve moments of the middle of the picture, pixel for pixel (--moments picks others).

A number after a name, "@240", counts pictures from 0.75 seconds before the clip begins.

Runs on Linux, outside of the container: scripts/dev.sh draws and waits for its turn on the card, ffmpeg makes the films. Needs a
release build and the people (scripts/dev.sh people).
"""
import argparse
import math
import pathlib
import random
import shutil
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
OUT = ROOT / "out/faces"
TOWN = "assets/models/town"
FPS, SECONDS = 60, 10
EARLIER = 0.75          # seconds before a clip begins: until then the picture gathers light

LENS = ["renderer=2", "upscaler=3", "bloom=0.05", "steam=1", "particles=1", "wind=1", "people=1"]
# As scripts/show.sh town.
NIGHT = (["--environment", f"{TOWN}/town_sky.hdr"], LENS + ["sun_strength=0", "exposure=1.5", "fog=0.04", "fog_height=6", "rain=1"])
# The town is narrow: on this day the sun is high enough at that hour to look down the long street, 9.5 degrees. North lies where it has to for that.
EVENING = ([], LENS + ["time_of_day=17.5", "day_speed=1", "day_of_year=96", "north=266.4", "clouds=0.2", "fog=0.003", "fog_height=6",
                       "exposure=0.8", "auto_exposure=1", "exposure_strength=0.5"])


def towards(camera, face):
    """Yaw and pitch from one place to another."""
    x, y, z = (b - a for a, b in zip(camera, face))
    return math.degrees(math.atan2(-x, -z)), math.degrees(math.atan2(y, math.hypot(x, z)))


def passing(camera, face_at):
    """Stands still and turns after somebody who walks past."""
    return [(t, camera, face_at(t)) for t in range(SECONDS + 1)]


def beside(face_at, away):
    """Walks along with somebody, always at the same place beside and before him."""
    return [(t, tuple(a + b for a, b in zip(face_at(t), away)), face_at(t)) for t in range(0, SECONDS + 1, 2)]


def around(face, distance, begin, end):
    """Drifts past somebody who stands there: from one direction, seen from the face, to another."""
    keys = []
    for t in range(0, SECONDS + 1, 2):
        yaw = math.radians(begin + (end - begin) * t / SECONDS)
        keys.append((t, (face[0] - distance * math.sin(yaw), face[1] + 0.04, face[2] - distance * math.cos(yaw)), face))
    return keys


# Name: light, clock at the beginning, keys of the camera: second, its place, where it looks.
CLIPS = {
    "A": (NIGHT, 45.4, passing((14.0, 1.76, -20.9), lambda t: (22.37 - 1.19 * t, 1.62, -19.4))),
    "B": (NIGHT, 25.5, around((14.2, 1.69, -21.1), 1.5, 15, 75)),
    "D": (NIGHT, 45.4, beside(lambda t: (22.37 - 1.19 * t, 1.64, -19.4), (-1.15, 0.05, -0.95))),
    "C": (EVENING, 8.5, passing((37.9, 1.65, -83.0), lambda t: (39.3, 1.69, -72.5 - 1.29 * t))),
}


def flight(keys, file):
    lines = []
    for t, camera, face in keys:
        yaw, pitch = towards(camera, face)
        if lines and yaw - before > 180: yaw -= 360
        if lines and yaw - before < -180: yaw += 360
        before = yaw
        lines.append(f"{t + EARLIER if lines else 0:.3f} {camera[0]:.3f} {camera[1]:.3f} {camera[2]:.3f} {yaw:.3f} {pitch:.3f}\n")
    file.write_text("".join(lines))


def film(clip, name, quality, more, program, moments):
    (words, settings), clock, keys = CLIPS[clip]
    folder = OUT / f"frames_{clip}_{name}"
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    flight(keys, folder / "flight.txt")
    frames, kept = round((SECONDS + EARLIER) * FPS), SECONDS * FPS
    inside = folder.relative_to(ROOT)
    command = ["scripts/dev.sh", *(["gpu", program] if program else ["run"]), "--model", "assets/downloaded/town_person/town_person.gltf", *words, "--flight", f"{inside}/flight.txt",
               "--size", "1920x1080", "--frames", str(frames), "--record", str(kept), "--screenshot", f"{inside}/f.ppm"]
    for setting in [*settings, f"quality={quality}", *more, f"time={clock - EARLIER}", "time=-1@1"]:
        command += ["--set", setting]
    with open(folder / "log.txt", "w") as log:
        code = subprocess.run(command, cwd=ROOT, stdout=log, stderr=subprocess.STDOUT).returncode
    if code:
        sys.exit(f"{clip}_{name}: code {code}, see {folder / 'log.txt'}")
    first, target = frames - kept, OUT / f"{clip}_{name}.mp4"
    subprocess.run(["nice", "ffmpeg", "-y", "-loglevel", "error", "-threads", "3", "-framerate", str(FPS), "-start_number", str(first), "-i", str(folder / "f_%04d.ppm"),
                    "-vf", "format=yuv420p", "-c:v", "libx264", "-preset", "medium", "-crf", "18", "-maxrate", "20M", "-bufsize", "20M", "-colorspace", "bt709",
                    "-color_primaries", "bt709", "-color_trc", "bt709", "-movflags", "+faststart", str(target)], check=True)
    sheet(folder, first, OUT / f"{clip}_{name}.png", moments)
    shutil.rmtree(folder)
    print(f"{target}: {target.stat().st_size / 1e6:.1f} MB", flush=True)


def sheet(folder, first, target, moments, wide=360, high=300):
    from PIL import Image
    picture = Image.new("RGB", (4 * wide, math.ceil(len(moments) / 4) * high))
    for i, second in enumerate(moments):
        frame = Image.open(folder / f"f_{first + round(second * FPS):04d}.ppm")
        left, top = (frame.width - wide) // 2, (frame.height - high) // 2
        picture.paste(frame.crop((left, top, left + wide, top + high)), (i % 4 * wide, i // 4 * high))
    picture.save(target)


def blind(clip, names):
    order = random.SystemRandom().sample(names, len(names))
    folder = OUT / "blind"
    folder.mkdir(exist_ok=True)
    for number, name in enumerate(order, 1):
        shutil.copy(OUT / f"{clip}_{name}.mp4", folder / f"{clip}{number}.mp4")
    with open(folder / "key.txt", "a") as key:
        key.write("".join(f"{clip}{number}: {name}\n" for number, name in enumerate(order, 1)))


def main():
    words, more = sys.argv[1:], []
    if "--" in words:
        words, more = words[:words.index("--")], words[words.index("--") + 1:]
    parser = argparse.ArgumentParser(description="Films of people at one to two metres.")
    parser.add_argument("what", choices=("film", "blind"))
    parser.add_argument("names", nargs="+", help="film: name of the films, then the clips; blind: clip, then names")
    parser.add_argument("--quality", type=int, default=3)
    parser.add_argument("--program", help="another vkplay than that of build/linux-release, such as build/before/vkplay")
    parser.add_argument("--moments", help="seconds for the pictures beside the film, such as 0.5,2.3,4,5.1")
    asked = parser.parse_args(words)
    OUT.mkdir(parents=True, exist_ok=True)
    if asked.what == "blind":
        return blind(asked.names[0], asked.names[1:])
    moments = [float(m) for m in asked.moments.split(",")] if asked.moments else [(25 + 50 * i) / FPS for i in range(12)]
    for clip in asked.names[1:] or CLIPS:
        film(clip, asked.names[0], asked.quality, more, asked.program, moments)


if __name__ == "__main__":
    main()
