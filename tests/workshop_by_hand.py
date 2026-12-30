"""Into the workshop and out again as somebody does it who plays: in a real window on a virtual screen, with keys and a mouse. The tests with settings go in by a door of their own, and would not notice a key that does nothing.
Linux only, drawn by the processor.

    xvfb-run -a -s "-screen 0 800x600x24" python3 workshop_by_hand.py <vkplay> <folder for its files>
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
# A pilot of its own, with money, who lies in a berth at Kestrel already: flying there would take minutes at two pictures a second. What is saved lies beside the assets, so these are a link here.
pilot = out / "saves" / "pilot.txt"
pilot.parent.mkdir(exist_ok=True)
pilot.write_text("pilot 1\narms 0 0 0\ncredits 20000.00\npower 2 2 2\nfuel 4.000\nat 0 Kestrel\nend\n")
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


wait("a berth", "in a berth at Kestrel", 1, 90)
key("4"), key("Return")
wait("4, then Enter: down into the workshop", "workshop: down")
wait("the ship stands", "workshop: on its supports")
key("s")
wait("S: the next place", "workshop: looks at Gun")
key("d"), key("s"), key("s")                # each gun is there twice: one that aims for itself, one that does not
wait("D and S: another gun comes out", "workshop: the hatch holds Scatter gun")
key("Return")
wait("Enter: it is his", "workshop: says yes")
key("s"), key("s")
wait("S: the next one", "workshop: the hatch holds Rail gun")
key("a")
wait("A: his own again", "workshop: the hatch holds Scatter gun", 1)


def down_to(place):
    """S, one place at a time, until the program says that it looks at this one: he passes over others that have been there before."""
    for _ in range(12):
        seen = re.findall(r"workshop: looks at (.+)", said.read_text(errors="replace"))
        if seen and seen[-1].strip() == place:
            return print(f"  ok S, again and again: {place}", flush=True)
        key("s")
        wait("S: one further", "workshop: looks at ", len(seen))
    fails(f"S does not lead to {place}")


down_to("Practice fight")
key("d"), key("Return")
wait("D and Enter: out among the rocks", "practice: begins")
key("h")
wait("H: enough of that", "practice: over")
wait("the ship stands again", "workshop: on its supports", 1)
key("a")
# The pointer, from the middle over the list at the left: a click on whatever place lies there.
steps = iter(range(60))


def click():
    if next(steps, None) is None:
        fails("no click has reached a place")
    xtst.XTestFakeRelativeMotionEvent(display, -4, 1, 0), x11.XFlush(display), time.sleep(0.1)
    for down in (1, 0):
        xtst.XTestFakeButtonEvent(display, 1, down, 0), x11.XFlush(display), time.sleep(0.15)


wait("a click: a place further down", "workshop: looks at ", told("workshop: looks at "), also=click)
down_to("Ships")
key("d"), key("Return")
wait("D and Enter: the corvette is his", "The Petrel is yours")
key("Return")
wait("Enter: he goes aboard", "workshop: left", 1)            # once he went out to practise
key("5"), key("Return")
wait("5, then Enter: off from the quay", "casts off")
wait("and out", "is out of its berth")
key("Escape")
code = app.wait(30)
if "petrel 1 1 39000" not in pilot.read_text():
    sys.exit("FAIL he is not in his corvette in what is kept of him")
if not re.search(r"^guns 0 0 \d+ 1 0 \d+ 0$", pilot.read_text(), re.M):
    sys.exit("FAIL the scatter gun is not among what is kept of him")
sys.exit(f"FAIL exit code {code}" if code else 0)
