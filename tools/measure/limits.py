"""How long our scenes may take. Whoever adds something to the picture pays for it with a saving elsewhere: before a push no scene is above its limit.

    scripts/dev.sh gpu python3 -B tools/measure/limits.py            all of them, about a minute
    scripts/dev.sh gpu python3 -B tools/measure/limits.py town land
    scripts/dev.sh gpu python3 -B tools/measure/limits.py land -- render_lines=540          with other settings than those of show.sh

The size is that of Philipp's monitor at home, the card his RTX 3080, the settings are those of scripts/show.sh. LIMITS holds milliseconds of the graphics card for the median
frame, with 3 % for a warm card. They only ever go down: after a saving, write the new time in here. (Before 540 lines were rendered instead of 720 they were 10.4 to 11.6.) 10 ms are
100 frames a second, but a game needs some of them for itself, so the goal is 8. Exit code 1: a scene is above its limit, also when measured a second time.
"""
import json
import subprocess
import sys
import time

from passes import ROOT

SIZE = "2560x1440"
GOAL = 8.0
LIMITS = {"lane": 6.6, "town": 7.3, "town-day": 7.0, "land": 6.5, "world": 6.4, "lake": 5.5, "space": 4.2}
OWN = {"space": ["arena=1", "bot=1", "seed=1"]}          # settings that a scene needs to go by itself
REST = 30           # seconds, before a scene above its limit is measured again: a card that has worked for long is up to 6 % slower
LARGEST = 4         # so many passes are named, the dearest first


def measure(scene, settings):
    file = ROOT / f"build/measure/limits/{scene}.json"
    file.parent.mkdir(parents=True, exist_ok=True)
    file.unlink(missing_ok=True)
    done = subprocess.run([ROOT / "scripts/show.sh", scene, "--size", SIZE, "--benchmark", file, *(word for s in OWN.get(scene, []) + settings for word in ("--set", s))], cwd=ROOT, stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=300)
    if done.returncode or not file.exists():
        sys.exit(f"{scene}: exit code {done.returncode}\n{(done.stdout + done.stderr)[-2000:]}")
    return {p["name"]: p["median_ms"] for p in json.loads(file.read_text(encoding="utf-8"))["passes"]}


def main():
    words, settings = sys.argv[1:], []
    if "--" in words:
        words, settings = words[:words.index("--")], words[words.index("--") + 1:]
    scenes = words or list(LIMITS)
    if unknown := [s for s in scenes if s not in LIMITS]:
        sys.exit(f"no limit for {', '.join(unknown)}; there are {', '.join(LIMITS)}")
    above = []
    print(f"{SIZE}      ms   limit   a second   most of it")
    for scene in scenes:
        times = measure(scene, settings)
        if times["frame"] > LIMITS[scene]:      # the card may have been hot
            time.sleep(REST)
            times = min(times, measure(scene, settings), key=lambda t: t["frame"])
        frame = times.pop("frame")
        times.pop("scene", None)                # all of the frame but the last step
        dearest = sorted(times.items(), key=lambda t: -t[1])[:LARGEST]
        print(f"{scene:10} {frame:7.2f} {LIMITS[scene]:7.1f} {1000 / frame:10.0f}   " + ", ".join(f"{name} {ms:.2f}" for name, ms in dearest) + ("   ABOVE ITS LIMIT" if frame > LIMITS[scene] else ""), flush=True)
        if frame > LIMITS[scene]:
            above.append(scene)
    print(f"The goal is {GOAL:g} ms.")
    if above:
        sys.exit(f"above the limit: {', '.join(above)}. First a saving, then the push.")


if __name__ == "__main__":
    main()
