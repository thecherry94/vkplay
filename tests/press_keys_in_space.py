"""Flies with real keys and a real mouse in a real window on a virtual screen: the way from the hand to the ship (read_controls in src/base/app.cpp). Linux only, drawn by the processor.

    xvfb-run -a -s "-screen 0 800x600x24" python3 press_keys_in_space.py <vkplay> <folder for its files>
"""
import ctypes
import math
import os
import pathlib
import subprocess
import sys
import time

program, out = sys.argv[1], pathlib.Path(sys.argv[2])
out.mkdir(parents=True, exist_ok=True)
trace = out / "trace.csv"
trace.unlink(missing_ok=True)
x11, xtst = ctypes.CDLL("libX11.so.6"), ctypes.CDLL("libXtst.so.6")
x11.XOpenDisplay.restype = ctypes.c_void_p
x11.XStringToKeysym.restype = ctypes.c_ulong
x11.XKeysymToKeycode.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
display = ctypes.c_void_p(x11.XOpenDisplay(None))
if not display.value:
    sys.exit("no screen: start this with xvfb-run")


def key(name, down):
    xtst.XTestFakeKeyEvent(display, x11.XKeysymToKeycode(display, x11.XStringToKeysym(name.encode())), int(down), 0)
    x11.XFlush(display)


def rows():
    if not trace.exists():
        return []
    lines = trace.read_text().split("\n")[:-1]
    return [dict(zip(lines[0].split(","), map(float, line.split(",")))) for line in lines[1:]] if lines else []


def wait(what, until, seconds=90):
    end = time.monotonic() + seconds
    while time.monotonic() < end and app.poll() is None:
        found = rows()
        if len(found) > 5 and until(found):
            print(f"  ok {what}")
            return found[-1]
        time.sleep(0.1)
    app.kill()
    sys.exit(f"FAIL {what}; the last frame: {rows()[-1:]}")


def way(r, frames=8):
    """How it moves: metres a second along x, y and z, of the last frames. Seconds of the game, which stays behind the clock where a picture takes longer than a tenth of one."""
    a, b, passed = r[-frames], r[-1], sum(row["dt"] for row in r[-frames + 1:])
    return [(b[k] - a[k]) / max(passed, 1e-6) for k in "xyz"]


environment = {**os.environ, "VK_DRIVER_FILES": "/usr/share/vulkan/icd.d/lvp_icd.x86_64.json", "VK_LOADER_DRIVERS_DISABLE": "", "XDG_RUNTIME_DIR": str(out)}
for name in ("WAYLAND_DISPLAY", "WAYLAND_SOCKET", "XDG_SESSION_TYPE", "PULSE_SERVER"):
    environment.pop(name, None)
app = subprocess.Popen([program, "--scene", "space", "--set", "arena=1", "--set", "seed=1", "--size", "320x200", "--set", "renderer=0", "--set", "upscaler=0", "--set", "loud=0", "--trace", str(trace)], cwd=out, env=environment,
                       stdout=open(out / "vkplay.txt", "w"), stderr=subprocess.STDOUT)
wait("it draws, and nobody moves", lambda r: len(r) > 15 and math.hypot(*way(r)) < 1)
key("w", True)
wait("W: it flies ahead", lambda r: way(r)[2] < -60)
key("w", False)
before = rows()[-1]


def mouse(by):
    for _ in range(12):
        xtst.XTestFakeRelativeMotionEvent(display, by, 0, 0)
        x11.XFlush(display)
        time.sleep(0.03)


mouse(5)
wait("the mouse to the right: it turns that way", lambda r: r[-1]["look_x"] > 0.2 and way(r)[0] > 30)
# Back to the middle: a ship that turns where it stands takes the camera round with it, and that is what the trace tells of.
mouse(-5)
key("s", True)
wait("S: it comes to rest", lambda r: abs(r[-1]["look_x"]) < 0.2 and math.hypot(*way(r)) < 5)
key("s", False)


def tells(what, words):
    end = time.monotonic() + 60
    while time.monotonic() < end and app.poll() is None:
        if words in (out / "vkplay.txt").read_text():
            return print(f"  ok {what}")
        time.sleep(0.1)
    app.kill()
    sys.exit(f"FAIL {what}")


for words in ("weapons out", "weapons in"):
    key("f", True), time.sleep(0.2), key("f", False)
    tells(f"F: {words}", words)
key("Escape", True)
key("Escape", False)
code = app.wait(30)
sys.exit(f"FAIL exit code {code}" if code else 0)
