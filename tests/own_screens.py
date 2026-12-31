"""Four virtual screens that are asked for at the same moment must be four. With `xvfb-run -a` they were one: it looks for a free number first and takes it later, so two tests that began together shared a screen.
Keys of the one went to the other, and whoever ended first took the screen away from the rest (2026-12-31 and 2027-01-01).

    python3 own_screens.py xvfb-run -d -s "-screen 0 800x600x24"
"""
import subprocess
import sys

asked = [subprocess.Popen([*sys.argv[1:], "sh", "-c", "echo screen $DISPLAY; sleep 1"], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True) for _ in range(4)]
said = [a.communicate(timeout=40)[0] for a in asked]
screens = {line.split()[1] for s in said for line in s.splitlines() if line.startswith("screen :")}
print(f"{len(screens)} screens for {len(asked)}: {' '.join(sorted(screens))}")
sys.exit(0 if len(screens) == len(asked) and not any(a.returncode for a in asked) else "FAIL some of them share a screen:\n" + "".join(said))
