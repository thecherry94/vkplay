"""Opens a real window on a virtual screen, in which somebody walks through a scene that grows (src/base/growing.h), while the thread that chooses the squares is slow on
purpose. In a window no frame may wait for that: the squares come later. And when somebody has stood still for a while they are those that a run without a window has at that place.
Linux only, drawn by the processor.

    xvfb-run -a -s "-screen 0 800x600x24" python3 window_grows.py <vkplay> <model> <folder for its files> [mistake]

917 (the usual one): the squares are only ready when five frames have asked for them in vain. 918: choosing takes half a second from the moment a frame asks,
and the window waits for it, which this test has to notice.
"""
import ctypes
import os
import pathlib
import re
import subprocess
import sys
import time

program, model, out = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), pathlib.Path(sys.argv[3]).resolve()
mistake = sys.argv[4] if len(sys.argv) > 4 else "917"
out.mkdir(parents=True, exist_ok=True)
said, trace, way = out / "vkplay.txt", out / "trace.csv", out / "way.txt"
trace.unlink(missing_ok=True)
# Five metres of a path in four seconds, and then nothing more: the last line is so far away that the flight does not begin again.
way.write_text("0  7 3 19  170 -12\n4  6 3 14  190 -12\n4.5  6 3 14  190 -12\n100000  6 3 14  190 -12\n")

x11, xtst = ctypes.CDLL("libX11.so.6"), ctypes.CDLL("libXtst.so.6")
x11.XOpenDisplay.restype = ctypes.c_void_p
x11.XStringToKeysym.restype = ctypes.c_ulong
x11.XKeysymToKeycode.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
display = ctypes.c_void_p(x11.XOpenDisplay(None))
if not display.value:
    sys.exit("no screen: start this with xvfb-run")

environment = {**os.environ, "XDG_RUNTIME_DIR": str(out), "VK_DRIVER_FILES": "/usr/share/vulkan/icd.d/lvp_icd.x86_64.json", "VK_LOADER_DRIVERS_DISABLE": ""}
for name in ("WAYLAND_DISPLAY", "WAYLAND_SOCKET", "XDG_SESSION_TYPE"):          # only the virtual screen, never that of the person who works here
    environment.pop(name, None)
common = [program, "--model", model, "--size", "240x136", "--set", "renderer=0", "--set", "view_rays=0", "--set", "upscaler=0", "--set", "wind=0", "--set", "shadow_rays=0",
          "--set", "grow_fine=5", "--set", "grow_middle=10", "--set", "grow_far=14"]


def rows():
    """What has been noted down of each frame: whole lines only."""
    if not trace.exists():
        return []
    head, *lines = trace.read_text().rpartition("\n")[0].splitlines() or [""]
    return [dict(zip(head.split(","), map(float, line.split(",")))) for line in lines]


def fail(why):
    app.kill()
    sys.exit(f"FAIL {why}\n{said.read_text(errors='replace')[-3000:]}")


def grown(text):
    found = re.search(r"grown around the camera: (\d+) things now.*chosen anew (\d+) times.* a frame ([\d.]+) ms to wait for it.*late in (\d+) frames; around (\S+) (\S+) they are ([0-9a-f]+)", text)
    if not found:
        fail("it does not say what has grown")
    return found.groups()


app = subprocess.Popen([*common, "--flight", str(way), "--set", f"break={mistake}", "--trace", str(trace)], cwd=out, env=environment, stdout=open(said, "w"), stderr=subprocess.STDOUT)
end, still_since = time.monotonic() + 400, None
while still_since is None or time.monotonic() - still_since < 2:
    if app.poll() is not None or time.monotonic() > end:
        fail("nobody has got to the end of the way")
    last = rows()[-20:]             # so many frames, or squares that are late might still be on their way
    there = len(last) == 20 and all(abs(r["x"] - 6) < 1e-3 and abs(r["z"] - 14) < 1e-3 for r in last)
    still_since = (still_since or time.monotonic()) if there else None
    time.sleep(0.1)
for down in (1, 0):
    xtst.XTestFakeKeyEvent(display, x11.XKeysymToKeycode(display, x11.XStringToKeysym(b"Escape")), down, 0)
    x11.XFlush(display)
try:
    if app.wait(60):
        fail(f"exit code {app.returncode}")
except subprocess.TimeoutExpired:
    fail("Esc does not end it")
things, steps, waited, late, x, z, sum_there = grown(said.read_text(errors="replace"))
print(f"  in a window: {len(rows())} frames, chosen anew {steps} times, late in {late} frames, a frame has waited {waited} ms; {things} things around {x} {z}: {sum_there}")
if float(waited) > 5:
    fail("a frame has waited for whoever chooses the squares")
if int(late) < 10 or int(steps) < 4:
    fail("the squares were never late, so this says nothing")

alone = subprocess.run([*common, "--camera", f"{x},3,{z},190,-12", "--frames", "2", "--screenshot", str(out / "alone.png")], cwd=out, env=environment, capture_output=True, text=True, timeout=240)
things_alone, *_, sum_alone = grown(alone.stdout + alone.stderr)
print(f"  without one, at that place: {things_alone} things: {sum_alone}")
if sum_alone != sum_there:
    fail("other squares stand there than in a run without a window")
