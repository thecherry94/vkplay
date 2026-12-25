"""One program on the graphics card at a time, and a look at the driver afterwards.

    python tools/run/card.py [--limit seconds] -- <program> [arguments]

Waits until nobody else who uses this file is on the card and until memory is
free, runs the program, stops it when it takes too long, and then reads the
system's log: a driver that had to restart says so there and nowhere else.
Windows and Linux, nothing but Python's own library.

Exit code: the program's own, or one of the five below. After 99 stop and look:
two programs of ours have reset the driver before (2026-12-22).
"""
import argparse
import ctypes
import datetime
import os
import pathlib
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import time

UNFINISHED_BUILD, NOTHING_TO_RUN, NO_MEMORY, TOO_SLOW, DRIVER_EVENT = 95, 96, 97, 98, 99
WINDOWS = os.name == "nt"
LOCK = pathlib.Path(tempfile.gettempdir()) / "vkplay-card.lock"
# GB. On 2026-12-23 thousands of hanging helpers of NVIDIA's driver had filled
# the memory, and a test lost the device.
LEAST_FREE, LEAST_COMMIT = 3.0, 12.0


class Lock:
    """Held by one process at a time. The system lets go of it when its holder ends, however that happens."""

    def __init__(self, path=LOCK, patience=float("inf")):
        self.path, self.patience, self.file = path, patience, None

    def __enter__(self):
        self.file = open(self.path, "a+")
        end = time.monotonic() + self.patience
        while not self._try():
            if time.monotonic() > end:
                self.file.close()
                raise TimeoutError(f"{self.path} is still held by another program")
            time.sleep(0.2)
        return self

    def _try(self):
        try:
            if WINDOWS:
                import msvcrt
                self.file.seek(0)
                msvcrt.locking(self.file.fileno(), msvcrt.LK_NBLCK, 1)
            else:
                import fcntl
                fcntl.flock(self.file, fcntl.LOCK_EX | fcntl.LOCK_NB)
            return True
        except OSError:
            return False

    def __exit__(self, *_):
        if WINDOWS:
            import msvcrt
            self.file.seek(0)
            msvcrt.locking(self.file.fileno(), msvcrt.LK_UNLCK, 1)
        self.file.close()
        time.sleep(0.5)         # who waits looks five times a second; a series of runs would always be first again


def free_memory():
    """GB of memory that is free, and GB that programs may still ask for."""
    if WINDOWS:
        class Status(ctypes.Structure):
            _fields_ = [("length", ctypes.c_ulong), ("load", ctypes.c_ulong)] + [
                (name, ctypes.c_ulonglong) for name in ("total", "free", "commit", "commit_free", "virtual", "virtual_free", "extended")]
        status = Status(length=ctypes.sizeof(Status))
        ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(status))
        return status.free / 2**30, status.commit_free / 2**30
    sizes = {line.split(":")[0]: int(line.split()[1]) / 2**20 for line in open("/proc/meminfo") if len(line.split()) > 1}
    free = sizes["MemAvailable"]
    return free, free + sizes.get("SwapFree", 0)


def kernel_faults(lines):
    """What Linux's drivers write when a card has hung or was reset. Xid: NVIDIA's error numbers."""
    return [line for line in lines if re.search(r"NVRM: Xid|(amdgpu|i915|xe)\b.*(reset begin|GPU HANG|ring .* timeout)", line)]


WINDOWS_LOG = r"""
$t = [datetime]::Parse('%s')
Get-WinEvent -FilterHashtable @{LogName='System';StartTime=$t} -EA SilentlyContinue |
    ? { $_.ProviderName -match 'nvlddmkm|igfx' -or $_.Id -eq 4101 } | %% { "$($_.TimeCreated) $($_.ProviderName) $($_.Id)" }
# Windows files old reports again now and then; the name of the dump says when it really happened.
Get-WinEvent -FilterHashtable @{LogName='Application';ProviderName='Windows Error Reporting';StartTime=$t} -EA SilentlyContinue |
    ? { $_.Message -match 'LiveKernelEvent' } |
    ? { -not ($_.Message -match '-(\d{8}-\d{4})[^\\]*\.dmp') -or [datetime]::ParseExact($Matches[1],'yyyyMMdd-HHmm',$null) -ge $t.AddMinutes(-1) } |
    %% { "$($_.TimeCreated) LiveKernelEvent" }
exit 0      # "nothing found" counts as an error otherwise
"""


def driver_events(since):
    """What the graphics drivers have logged since then. None: the log cannot be read here (in a container, say)."""
    if WINDOWS:
        command = ["powershell", "-NoProfile", "-NonInteractive", "-Command", WINDOWS_LOG % since.strftime("%Y-%m-%d %H:%M:%S")]
    elif shutil.which("journalctl"):
        command = ["journalctl", "-k", "--no-pager", "--since", since.strftime("%Y-%m-%d %H:%M:%S")]
    else:
        return None
    done = subprocess.run(command, capture_output=True, text=True, errors="replace")
    if done.returncode != 0:
        return None
    lines = [line for line in done.stdout.splitlines() if line.strip()]
    return lines if WINDOWS else kernel_faults(lines)


def unfinished_build(command):
    """The build folder named in the command whose last build failed or still goes on: build.ps1 and dev.sh leave a mark there.
    Its shaders may be newer than its program, and then the card reads wrong addresses."""
    for word in command:
        path = pathlib.Path(word)
        for folder in (path, *path.parents):
            if (folder / "unfinished").is_file():
                return folder
    return None


def stop(process):
    """The program and all it has started: a test driver's death alone would leave the renderer running."""
    if WINDOWS:
        subprocess.run(["taskkill", "/T", "/F", "/PID", str(process.pid)], capture_output=True)
    else:
        try:
            os.killpg(process.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
    process.wait()


def run(command, limit=600.0, out=None, events=driver_events, memory=free_memory, patience=1800.0):
    """Runs it as described above. out: a file for what it prints; otherwise it prints as usual."""
    if folder := unfinished_build(command):
        print(f"card: the last build in {folder} failed or is not finished, not started. Build again first")
        return UNFINISHED_BUILD
    end = time.monotonic() + patience
    while memory()[0] < LEAST_FREE or memory()[1] < LEAST_COMMIT:
        if time.monotonic() >= end:
            print("card: too little memory is free ({:.1f} GB, {:.1f} GB to ask for), not started".format(*memory()))
            return NO_MEMORY
        time.sleep(10)
    environment = dict(os.environ, DISABLE_VULKAN_OBS_CAPTURE="1")
    since = datetime.datetime.now()
    if pathlib.Path(command[0]).is_file():
        command = [str(pathlib.Path(command[0]).resolve()), *command[1:]]       # Windows finds no build/release/x.exe
    process = subprocess.Popen(command, stdout=out, stderr=subprocess.STDOUT if out else None, env=environment, start_new_session=not WINDOWS)
    try:
        code = process.wait(limit)
    except subprocess.TimeoutExpired:
        print(f"card: stopped after {limit:g} s")
        stop(process)
        code = TOO_SLOW
    except BaseException:
        stop(process)
        raise
    if events is driver_events:
        time.sleep(2)       # the log is written a little later
    found = events(since)
    if found is None:
        print("card: the driver's log cannot be read here, look at it yourself (journalctl -k | grep Xid)")
    elif found:
        print("card: THE DRIVER REPORTS TROUBLE, stop here:", *found, sep="\n  ")
        return DRIVER_EVENT
    return code


def main():
    parser = argparse.ArgumentParser(description="One program on the graphics card at a time.")
    parser.add_argument("--limit", type=float, default=600, help="seconds after which it is stopped")
    parser.add_argument("command", nargs=argparse.REMAINDER, help="-- program arguments")
    asked = parser.parse_args()
    command = asked.command[1:] if asked.command[:1] == ["--"] else asked.command
    if not command:
        parser.print_help()
        return NOTHING_TO_RUN
    with Lock():
        return run(command, asked.limit)


if __name__ == "__main__":
    sys.exit(main())
