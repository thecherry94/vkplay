"""Presses real keys in a real window on a virtual screen, and looks at where the camera goes: the way from the
keyboard to the walker (src/base/app.cpp), which no other test covers. Linux only, and drawn by the processor.

    xvfb-run -a -s "-screen 0 800x600x24" python3 press_keys.py <vkplay> <model> <folder for its files>
"""
import ctypes
import os
import pathlib
import subprocess
import sys
import time

program, model, out = sys.argv[1], sys.argv[2], pathlib.Path(sys.argv[3])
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


known, seen = [], 0         # what the program has written so far, and how many bytes of it have been read


def rows():
    global seen
    if not trace.exists():
        return known
    with open(trace, "rb") as file:
        file.seek(seen)
        text = file.read()
    text = text[:text.rfind(b"\n") + 1]        # whole lines only
    seen += len(text)
    for line in text.decode().splitlines():
        if line.startswith("time"):
            known.append(line.split(","))
        else:
            known.append(dict(zip(known[0], map(float, line.split(",")))))
    return known[1:]


def wait(what, until, seconds=60):
    """Until the last thing the program wrote about its camera is as it should be."""
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        if app.poll() is not None:
            break
        found = rows()
        if found and until(found):
            print(f"  ok {what}")
            return found[-1]
        time.sleep(0.05)
    last = rows()[-1:]
    app.kill()
    sys.exit(f"FAIL {what}; the last frame: {last}")


def press(name, what, until):
    key(name, True)
    row = wait(what, until)
    key(name, False)
    return row


# A window looks for a Wayland desktop first, and in some containers there is one: that of the person who works here. A
# folder without its socket leaves only the virtual screen.
environment = {**os.environ, "VK_DRIVER_FILES": "/usr/share/vulkan/icd.d/lvp_icd.x86_64.json", "VK_LOADER_DRIVERS_DISABLE": "", "XDG_RUNTIME_DIR": str(out)}
for name in ("WAYLAND_DISPLAY", "WAYLAND_SOCKET", "XDG_SESSION_TYPE"):
    environment.pop(name, None)
app = subprocess.Popen([program, "--model", model, "--camera", "0.1,1.15,2.0,39,-14", "--size", "640x400", "--set", "renderer=0",
                        "--on-foot", "--trace", str(trace)], cwd=out, env=environment, stdout=open(out / "vkplay.txt", "w"), stderr=subprocess.STDOUT)
xtst.XTestFakeMotionEvent(display, -1, 600, 300, 0)         # over the window, beside its panel
x11.XFlush(display)
start = wait("it draws, and the camera stays where it was put", lambda r: len(r) > 20 and all(abs(x["y"] - 1.15) < 1e-3 for x in r))
walked = press("w", "W: he gets up and walks", lambda r: r[-1]["y"] > 1.6 and abs(r[-1]["z"] - start["z"]) + abs(r[-1]["x"] - start["x"]) > 1)
rest = wait("he stands", lambda r: len(r) > 9 and abs(r[-1]["x"] - r[-9]["x"]) < 1e-3 and 1.6 < r[-1]["y"] < 1.9)
press("space", "Space: he jumps", lambda r: any(x["y"] > rest["y"] + 0.25 for x in r if x["time"] > rest["time"]))
wait("and lands", lambda r: abs(r[-1]["y"] - rest["y"]) < 0.01)
press("c", "C: he kneels", lambda r: r[-1]["y"] < rest["y"] - 0.45)
press("l", "L: the torch", lambda r: "torch on" in (out / "vkplay.txt").read_text(errors="replace"))
press("f", "F", lambda r: True)
high = press("e", "E: he flies up", lambda r: r[-1]["y"] > 4)
time.sleep(0.5)
wait("and stays there", lambda r: r[-1]["y"] > high["y"] - 0.01)
press("f", "F: he falls", lambda r: r[-1]["y"] < high["y"] - 1)
wait("and stands again", lambda r: len(r) > 9 and abs(r[-1]["y"] - r[-9]["y"]) < 1e-3 and 1.6 < r[-1]["y"] < 1.9)
before = rows()[-1]
xtst.XTestFakeButtonEvent(display, 3, 1, 0)
x11.XFlush(display)
wait("the right mouse button", lambda r: r[-1]["looking"] == 1)
for _ in range(20):
    xtst.XTestFakeRelativeMotionEvent(display, 5, -2, 0)
    x11.XFlush(display)
    time.sleep(0.02)
wait("and the mouse: he looks to the right and up", lambda r: r[-1]["yaw"] < before["yaw"] - 5 and r[-1]["pitch"] > before["pitch"] + 2)
xtst.XTestFakeButtonEvent(display, 3, 0, 0)


def says(what, words, times):
    """Until the program has written these words so often, and draws on."""
    end = time.monotonic() + 60
    while (out / "vkplay.txt").read_text().count(words) < times:
        if app.poll() is not None or time.monotonic() > end:
            app.kill()
            sys.exit(f"FAIL {what}")
        time.sleep(0.05)
    frames = len(rows())
    wait(what, lambda r: len(r) > frames + 5)


# Twice, and back in between: the second time it has to find the window's own size again.
for times in (1, 2):
    press("F11", "F11", lambda r: True)
    says("and he has all of the screen", "drawing 800x600", times)
    press("F11", "F11 again", lambda r: True)
    says("and his window", "drawing 640x400", times + 1)
key("Escape", True)
key("Escape", False)
code = app.wait(30)
sys.exit(f"FAIL exit code {code}" if code else 0)
