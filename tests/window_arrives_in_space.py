"""Do all stations come if the game is played, in a window? What a window decides by itself, such as textures by distance, no run without one sees: on 2026-12-30 the harbour stayed away for that, with all tests passed.
Linux only, on a virtual screen, drawn by the processor.

    xvfb-run -d -s "-screen 0 800x600x24" python3 window_arrives_in_space.py <vkplay> <folder for its files>
"""
import os
import pathlib
import re
import subprocess
import sys
import time

program, out = pathlib.Path(sys.argv[1]).resolve(), pathlib.Path(sys.argv[2]).resolve()
out.mkdir(parents=True, exist_ok=True)
environment = {**os.environ, "VK_DRIVER_FILES": "/usr/share/vulkan/icd.d/lvp_icd.x86_64.json", "VK_LOADER_DRIVERS_DISABLE": "", "XDG_RUNTIME_DIR": str(out)}
for name in ("WAYLAND_DISPLAY", "WAYLAND_SOCKET", "XDG_SESSION_TYPE", "PULSE_SERVER"):
    environment.pop(name, None)
said = out / "vkplay.txt"
app = subprocess.Popen([program, "--scene", "space", "--size", "320x200", "--set", "renderer=0", "--set", "upscaler=0", "--set", "loud=0", "--set", "save=0"], env=environment, cwd=out, stdout=open(said, "w"), stderr=subprocess.STDOUT)
wanted = ["station", "rook", "wren", "siskin", "plover", "dipper", "heron", "swift", "linnet", "harbour", "harbour_town"]
end = time.monotonic() + 200
try:
    while True:
        text = said.read_text(errors="replace")
        refused = re.findall(r"\[warn\].*(?:does not arrive|could not come).*", text)
        missing = [w for w in wanted if f"({w})" not in text]
        if refused:
            sys.exit(f"FAIL {len(refused)} did not come, the first: {refused[0]}")
        if not missing:
            print(f"ok: all {len(wanted)} are there")
            break
        if app.poll() is not None or time.monotonic() > end:
            sys.exit(f"FAIL not there: {missing}; the program {'has ended' if app.poll() is not None else 'is still at it'}")
        time.sleep(0.2)
finally:
    app.kill()
    app.wait()
