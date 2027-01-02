"""The very first start, by somebody who has never flown: he finds himself in the first night, holds Enter until it lets him go, and wakes up at Tarn with a debt. In a real window on a virtual screen, with real keys.
Linux only, drawn by the processor.

    xvfb-run -d -s "-screen 0 800x600x24" python3 new_pilot_by_hand.py <vkplay> <folder for its files>
"""
import ctypes
import os
import pathlib
import re
import subprocess
import sys
import time

program, out = pathlib.Path(sys.argv[1]).resolve(), pathlib.Path(sys.argv[2]).resolve()
out.mkdir(parents=True, exist_ok=True)
x11, xtst = ctypes.CDLL("libX11.so.6"), ctypes.CDLL("libXtst.so.6")
x11.XOpenDisplay.restype = ctypes.c_void_p
x11.XStringToKeysym.restype = ctypes.c_ulong
x11.XKeysymToKeycode.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
display = ctypes.c_void_p(x11.XOpenDisplay(None))
if not display.value:
    sys.exit("no screen: start this with xvfb-run")
environment = {**os.environ, "VK_DRIVER_FILES": "/usr/share/vulkan/icd.d/lvp_icd.x86_64.json", "VK_LOADER_DRIVERS_DISABLE": "", "XDG_RUNTIME_DIR": str(out)}
for name in ("WAYLAND_DISPLAY", "WAYLAND_SOCKET", "XDG_SESSION_TYPE", "PULSE_SERVER"):
    environment.pop(name, None)
said = out / "vkplay.txt"
settings = {"ambush": 0, "seed": 2, "renderer": 0, "upscaler": 0, "loud": 0}
pilot = out / "saves" / "pilot.txt"
pilot.parent.mkdir(exist_ok=True)
for old in pilot.parent.glob("pilot.txt*"):      # nobody has ever flown here; the copy that is kept beside it counts as well
    old.unlink()
assets = out / "assets"
if not assets.is_symlink():
    assets.symlink_to(pathlib.Path(__file__).resolve().parent.parent / "assets")
app = subprocess.Popen([program, "--scene", "space", "--assets", str(assets), "--size", "240x150", *(w for k, v in settings.items() for w in ("--set", f"{k}={v}"))], cwd=out, env=environment, stdout=open(said, "w"), stderr=subprocess.STDOUT)


def key(name):
    code = x11.XKeysymToKeycode(display, x11.XStringToKeysym(name.encode()))
    xtst.XTestFakeKeyEvent(display, code, 1, 0), x11.XFlush(display), time.sleep(0.25)
    xtst.XTestFakeKeyEvent(display, code, 0, 0), x11.XFlush(display), time.sleep(0.25)


def told(words):
    return said.read_text(errors="replace").count(words)


def fails(what):
    app.kill()
    sys.exit(f"FAIL {what}\n" + "\n".join(said.read_text(errors="replace").splitlines()[-8:]))


def wait(what, words, before=0, seconds=60, also=None):
    """Until the program has said it once more than before; `also` is done again and again meanwhile."""
    end = time.monotonic() + seconds
    while told(words) <= before:
        if time.monotonic() > end or app.poll() is not None:
            fails(what)
        if also:
            also()
        time.sleep(0.1)
    print(f"  ok {what}", flush=True)


wait("somebody who has never flown: the first night", "night: begins, for a new pilot", 0, 90)
if pilot.exists():
    fails("he is kept before he has begun")
time.sleep(4)
code = x11.XKeysymToKeycode(display, x11.XStringToKeysym(b"Return"))
pressed = 0


def holds():
    """Enter, for up to eight seconds; then he lets go and tries again, as anybody would. On 2026-12-31 the only press of this key was lost: very likely two tests shared a screen (own_screens.py)."""
    global pressed
    if time.monotonic() - pressed > 8:
        xtst.XTestFakeKeyEvent(display, code, 0, 0), x11.XFlush(display), time.sleep(0.3)
        xtst.XTestFakeKeyEvent(display, code, 1, 0), x11.XFlush(display)
        pressed = time.monotonic()


wait("Enter, held: that is enough of it", "night: over", 0, 60, also=holds)
xtst.XTestFakeKeyEvent(display, code, 0, 0), x11.XFlush(display)
wait("months later, at Tarn", "in a berth at Tarn", 0, 120)
time.sleep(3)
key("5"), key("Return")
wait("5, then Enter: off from there", "is out of its berth", 0, 60)
key("Escape")
code = app.wait(40)
kept = pilot.read_text() if pilot.exists() else ""
for line in ("owes 1500.00", "night 1", "credits 140.00", "fighter Gnat", "without Sparrow"):
    if line not in kept:
        sys.exit(f"FAIL '{line}' is not in what is kept of him:\n{kept[:600]}")
sys.exit(f"FAIL exit code {code}" if code else 0)
