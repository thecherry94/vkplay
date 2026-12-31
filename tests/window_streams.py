"""Opens a real window on a virtual screen and lets it be for a while, as somebody would who has just started a large scene: do its textures arrive while it draws,
and does it survive another size and being minimised? What a run without a window cannot tell: there every frame waits for its textures, and nothing comes on by itself.
Linux only.

    xvfb-run -d -s "-screen 0 1920x1080x24" python3 window_streams.py <vkplay> <folder for its files> <seconds> [--card] <options of vkplay ...>

Without --card the processor draws. With STILLS=0.5,1,2 in the environment it also saves what the screen shows so many seconds after the first picture. Ends the program with Esc, and with force if that takes longer than a minute.
"""
import ctypes
import os
import pathlib
import re
import subprocess
import sys
import time

program, out, seconds, options = os.path.abspath(sys.argv[1]), pathlib.Path(sys.argv[2]).resolve(), float(sys.argv[3]), sys.argv[4:]
card = options[:1] == ["--card"]
options = options[card:]
out.mkdir(parents=True, exist_ok=True)
said, trace = out / "vkplay.txt", out / "trace.csv"
trace.unlink(missing_ok=True)

x11, xtst = ctypes.CDLL("libX11.so.6"), ctypes.CDLL("libXtst.so.6")
x11.XOpenDisplay.restype = ctypes.c_void_p
x11.XStringToKeysym.restype = x11.XDefaultRootWindow.restype = x11.XInternAtom.restype = ctypes.c_ulong
x11.XKeysymToKeycode.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
display = ctypes.c_void_p(x11.XOpenDisplay(None))
if not display.value:
    sys.exit("no screen: start this with xvfb-run")
x11.XSetErrorHandler(ctypes.CFUNCTYPE(ctypes.c_int, ctypes.c_void_p, ctypes.c_void_p)(lambda d, e: 0))


def window_named(name, inside=None):
    """The window of that title, or None: there is no window manager that would keep a list."""
    inside = inside or x11.XDefaultRootWindow(display)
    root, parent, children, count = ctypes.c_ulong(), ctypes.c_ulong(), ctypes.POINTER(ctypes.c_ulong)(), ctypes.c_uint()
    if not x11.XQueryTree(display, ctypes.c_ulong(inside), ctypes.byref(root), ctypes.byref(parent), ctypes.byref(children), ctypes.byref(count)):
        return None
    for i in range(count.value):
        title = ctypes.c_char_p()
        if x11.XFetchName(display, ctypes.c_ulong(children[i]), ctypes.byref(title)) and title.value and name in title.value.decode(errors="replace"):
            return children[i]
    return None


def frames():
    """How many the program has noted down."""
    return trace.read_bytes().count(b"\n") if trace.exists() else 0


def text():
    return said.read_text(errors="replace")


def fail(why):
    app.kill()
    sys.exit(f"FAIL {why}\n{text()[-3000:]}")


def wait(what, until, limit):
    end = time.monotonic() + limit
    while time.monotonic() < end:
        if app.poll() is not None:
            fail(f"{what}: it has ended with {app.returncode}")
        if until():
            print(f"  ok {what}", flush=True)
            return
        time.sleep(0.05)
    fail(what)


def still(name):
    """What the window shows, as a .ppm: row by row, blue, green, red and one byte that says nothing."""
    window = window_named("vkplay")
    root, x, y, width, height, border, depth = ctypes.c_ulong(), ctypes.c_int(), ctypes.c_int(), ctypes.c_uint(), ctypes.c_uint(), ctypes.c_uint(), ctypes.c_uint()
    x11.XGetGeometry(display, ctypes.c_ulong(window), *(ctypes.byref(v) for v in (root, x, y, width, height, border, depth)))
    x11.XGetImage.restype = ctypes.c_void_p
    picture = x11.XGetImage(display, ctypes.c_ulong(window), 0, 0, width.value, height.value, ctypes.c_ulong(0xFFFFFFFF), 2)
    # XImage begins: width, height, xoffset, format (int), then data (char*).
    data = ctypes.string_at(ctypes.cast(picture + 16, ctypes.POINTER(ctypes.c_void_p))[0], width.value * height.value * 4)
    rgb = bytearray(width.value * height.value * 3)
    rgb[0::3], rgb[1::3], rgb[2::3] = data[2::4], data[1::4], data[0::4]
    (out / name).write_bytes(b"P6 %d %d 255\n" % (width.value, height.value) + rgb)


def draws_on(what):
    before = frames()
    wait(what, lambda: frames() > before + 5, 60)


environment = {**os.environ, "XDG_RUNTIME_DIR": str(out)}
if not card:
    environment |= {"VK_DRIVER_FILES": "/usr/share/vulkan/icd.d/lvp_icd.x86_64.json", "VK_LOADER_DRIVERS_DISABLE": ""}
for name in ("WAYLAND_DISPLAY", "WAYLAND_SOCKET", "XDG_SESSION_TYPE"):          # only the virtual screen, never that of the person who works here
    environment.pop(name, None)
app = subprocess.Popen([program, *options, "--trace", str(trace)], cwd=out, env=environment, stdout=open(said, "w"), stderr=subprocess.STDOUT)
wait("it draws", lambda: frames() > (0 if os.environ.get("STILLS") else 5), 180)
begun = time.monotonic()
for at in filter(None, os.environ.get("STILLS", "").split(",")):
    time.sleep(max(begun + float(at) - time.monotonic(), 0))
    still(f"still_{float(at):04.1f}.ppm")
wait("the stream is on", lambda: "textures by distance: on" in text(), 5)
wait("all textures are there", lambda: "has arrived after" in text(), 120)
window = window_named("vkplay")
if not window:
    fail("no window of that name")
for width, height in ((700, 500), (1000, 600)):
    x11.XResizeWindow(display, ctypes.c_ulong(window), width, height)
    x11.XFlush(display)
    draws_on(f"another size, {width} x {height}")
# Minimised: what a window manager would write on it, as there is none here.
state = x11.XInternAtom(display, b"WM_STATE", 0)
for name, value in (("minimised", 3), ("and back", 1)):
    x11.XChangeProperty(display, ctypes.c_ulong(window), ctypes.c_ulong(state), ctypes.c_ulong(state), 32, 0, (ctypes.c_long * 2)(value, 0), 2)
    x11.XFlush(display)
    if value == 3:
        time.sleep(3)           # for whatever was on its way
        before = frames()
        time.sleep(5)
        if frames() > before:
            fail(f"minimised it goes on drawing: {frames() - before} frames in 5 seconds")
        print("  ok minimised, and it rests", flush=True)
    else:
        draws_on("and back")
end = time.monotonic() + seconds
while time.monotonic() < end and app.poll() is None:
    time.sleep(0.2)
for down in (1, 0):
    xtst.XTestFakeKeyEvent(display, x11.XKeysymToKeycode(display, x11.XStringToKeysym(b"Escape")), down, 0)
    x11.XFlush(display)
try:
    code = app.wait(60)
except subprocess.TimeoutExpired:
    fail("Esc does not end it")
for line in text().splitlines():
    if re.search(r"textures (by distance|on the way|before one)|first picture|frame \d+ took|Graphics|warn|error", line):
        print("  " + line[:330])
print(f"  {frames()} frames")
sys.exit(f"FAIL exit code {code}" if code else 0)
