"""Tests of card.py and suite.py. Nothing here starts a program on the GPU."""
import datetime
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile
import time
import unittest

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import card
import suite


def test(name, command, **properties):
    return {"name": name, "command": command, "properties": [{"name": k, "value": v} for k, v in properties.items()]}


class WhichTestsNeedTheCard(unittest.TestCase):
    def setUp(self):
        self.tests = [
            test("maths", ["C:/b/test_camera.exe"]),
            test("picture", ["C:/b/vkplay.exe", "--screenshot", "x.png"]),
            test("picture_linux", ["/b/vkplay", "--screenshot", "x.png"]),
            test("picture_by_script", ["cmake", "-DPROGRAM=C:/b/vkplay.exe", "-P", "x.cmake"]),
            test("gpu_pbr", ["C:/b/test_pbr.exe"]),
            test("look_at_it", ["C:/b/check_shapes.exe", "x.png"], FIXTURES_REQUIRED=["shot"]),
            test("shot", ["C:/b/vkplay.exe"], FIXTURES_SETUP=["shot"]),
            test("look_again", ["C:/b/compare.exe"], FIXTURES_REQUIRED=["looked"]),
            test("looked", ["C:/b/check_shapes.exe"], FIXTURES_SETUP=["looked"], FIXTURES_REQUIRED=["shot"]),
        ]

    def test_only_what_never_starts_it(self):
        without, needs = suite.split(self.tests)
        self.assertEqual(without, ["maths"])
        self.assertEqual(len(needs), 8)

    def test_a_folder_called_vkplay_is_no_program(self):
        without, _ = suite.split([test("maths", ["/home/me/vkplay/build/test_camera"])])
        self.assertEqual(without, ["maths"])

    def test_blocks(self):
        self.assertEqual(suite.blocks(["a", "b", "c"], 2), [["a", "b"], ["c"]])


class OneProgramAtATime(unittest.TestCase):
    def test_second_waits_for_the_first(self):
        with tempfile.TemporaryDirectory() as folder:
            lock = pathlib.Path(folder) / "card.lock"
            script = ("import sys, time; sys.path.insert(0, sys.argv[1]); import card, pathlib\n"
                      "with card.Lock(pathlib.Path(sys.argv[2])): print(time.time(), flush=True); time.sleep(0.5); print(time.time())")
            both = [subprocess.Popen([sys.executable, "-c", script, str(HERE), str(lock)], stdout=subprocess.PIPE, text=True) for _ in range(2)]
            times = sorted([float(x) for x in p.communicate(timeout=30)[0].split()] for p in both)
            self.assertLessEqual(times[0][1], times[1][0])

    def test_a_series_lets_others_in(self):
        with tempfile.TemporaryDirectory() as folder:
            lock = pathlib.Path(folder) / "card.lock"
            script = ("import sys, time; sys.path.insert(0, sys.argv[1]); import card, pathlib\n"
                      "for i in range(6):\n"
                      "    with card.Lock(pathlib.Path(sys.argv[2])): print(time.time(), flush=True); time.sleep(0.3)")
            series = subprocess.Popen([sys.executable, "-c", script, str(HERE), str(lock)], stdout=subprocess.PIPE, text=True)
            series.stdout.readline()
            with card.Lock(lock, patience=30):
                mine = time.time()
            runs = [float(x) for x in series.communicate(timeout=60)[0].split()]
            self.assertLess(mine, runs[1], "waited for more than two runs of a series")

    def test_free_again_when_its_holder_dies(self):
        with tempfile.TemporaryDirectory() as folder:
            lock = pathlib.Path(folder) / "card.lock"
            script = ("import sys, time; sys.path.insert(0, sys.argv[1]); import card, pathlib\n"
                      "held = card.Lock(pathlib.Path(sys.argv[2])); held.__enter__(); print('held', flush=True); time.sleep(60)")
            holder = subprocess.Popen([sys.executable, "-c", script, str(HERE), str(lock)], stdout=subprocess.PIPE, text=True)
            self.assertEqual(holder.stdout.readline().strip(), "held")
            holder.kill()
            holder.wait(10)
            holder.stdout.close()
            with card.Lock(lock, patience=10):
                pass


class Running(unittest.TestCase):
    def test_code_is_passed_on(self):
        self.assertEqual(card.run([sys.executable, "-c", "raise SystemExit(7)"], limit=20, events=lambda since: []), 7)

    def test_program_beside_us(self):
        """build/release/vkplay.exe, as everybody writes it: Windows alone does not find that."""
        here = pathlib.Path.cwd()
        with tempfile.TemporaryDirectory() as folder:
            os.chdir(folder)
            try:
                pathlib.Path("build").mkdir()
                name = "build/program.exe" if card.WINDOWS else "build/program"
                if card.WINDOWS:
                    shutil.copy(r"C:\Windows\System32\whoami.exe", name)
                else:
                    pathlib.Path(name).write_text("#!/bin/sh\nexit 0\n")
                    os.chmod(name, 0o755)
                with open("out.txt", "w") as out:
                    self.assertEqual(card.run([name], limit=20, out=out, events=lambda since: []), 0)
            finally:
                os.chdir(here)

    def test_stopped_when_too_slow(self):
        self.assertEqual(card.run([sys.executable, "-c", "import time; time.sleep(30)"], limit=0.5, events=lambda since: []), card.TOO_SLOW)

    def test_driver_event_counts_more_than_success(self):
        self.assertEqual(card.run([sys.executable, "-c", ""], limit=20, events=lambda since: ["reset"]), card.DRIVER_EVENT)

    def test_no_memory_no_start(self):
        with tempfile.TemporaryDirectory() as folder:
            mark = pathlib.Path(folder) / "ran"
            code = card.run([sys.executable, "-c", f"open({str(mark)!r}, 'w')"], limit=20, events=lambda since: [], memory=lambda: (1.0, 1.0), patience=0)
            self.assertEqual(code, card.NO_MEMORY)
            self.assertFalse(mark.exists())

    def test_nothing_is_drawn_from_an_unfinished_build(self):
        """Neither its program nor a test that ctest or suite.py would start there; another folder's may run."""
        with tempfile.TemporaryDirectory() as folder:
            release, debug = pathlib.Path(folder) / "build/release", pathlib.Path(folder) / "build/debug"
            for build in (release, debug):
                build.mkdir(parents=True)
            (release / "unfinished").touch()
            started = [sys.executable, "-c", "raise SystemExit(7)"]
            for word, code in ((release / "vkplay.exe", card.UNFINISHED_BUILD), (release, card.UNFINISHED_BUILD), (debug, 7)):
                self.assertEqual(card.run([*started, str(word)], limit=20, events=lambda since: []), code, word)


class DriverLog(unittest.TestCase):
    def test_kernel_lines(self):
        lines = ["Dec 23 10:00:01 pc kernel: NVRM: Xid (PCI:0000:01:00): 109, pid=1, name=vkplay",
                 "Dec 23 10:00:02 pc kernel: amdgpu 0000:03:00.0: amdgpu: GPU reset begin!",
                 "Dec 23 10:00:03 pc kernel: i915 0000:00:02.0: [drm] GPU HANG: ecode 12",
                 "Dec 23 10:00:04 pc kernel: usb 1-2: reset high-speed USB device"]
        self.assertEqual(card.kernel_faults(lines), lines[:3])

    def test_can_be_read_here_or_says_so(self):
        found = card.driver_events(datetime.datetime.now())
        if card.WINDOWS:            # always possible there, also when nothing has happened
            self.assertIsInstance(found, list)
        else:
            self.assertTrue(found is None or isinstance(found, list))

    def test_memory_is_measured(self):
        free, commit = card.free_memory()
        self.assertGreater(free, 0.01)
        self.assertGreater(commit, 0.01)


if __name__ == "__main__":
    unittest.main()
