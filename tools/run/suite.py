"""All tests of a build: those without a GPU side by side, the others one by one.

    python tools/run/suite.py <build folder> cpu [-j 6]       tests that never start a program on the GPU
    python tools/run/suite.py <build folder> gpu [--block 40] the rest, in blocks, through card.py
    python tools/run/suite.py <build folder> list             how many there are of each
    also: -R / -E <regular expression>, as in ctest

`ctest -j6` over everything would start several renderers on the card at once,
and names alone do not tell which tests do: a test may need a picture that
another one renders first. So this asks ctest for commands and fixtures.
Between two blocks other programs that use card.py get their turn. What failed
is in <build folder>/test-out/suite-*.txt.
"""
import argparse
import json
import pathlib
import re
import subprocess
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import card


def split(tests):
    """Names of the tests that never start a program on the GPU, and of the others."""
    def alone(t):
        words = " ".join(t.get("command", [])).lower().replace("\\", "/")
        return bool(re.search(r"/vkplay(\.exe)?(?![/\w.-])", words)) or "gpu_" in t["name"] or "_gpu" in t["name"] or "ctest" in words

    def values(t, name):
        return next((p["value"] for p in t.get("properties", []) if p["name"] == name), [])

    needs = {t["name"] for t in tests if alone(t)}
    makers = {}
    for t in tests:
        for fixture in values(t, "FIXTURES_SETUP"):
            makers.setdefault(fixture, set()).add(t["name"])
    grown = True
    while grown:
        more = {t["name"] for t in tests if t["name"] not in needs and
                any(makers.get(f, set()) & needs for f in values(t, "FIXTURES_REQUIRED"))}
        needs |= more
        grown = bool(more)
    return [t["name"] for t in tests if t["name"] not in needs], [t["name"] for t in tests if t["name"] in needs]


def blocks(names, size):
    return [names[i:i + size] for i in range(0, len(names), size)]


def ctest_of(build):
    """The one that belongs to the CMake which made the build; it need not be on the path."""
    found = re.search(r"^CMAKE_CTEST_COMMAND:\w+=(.+)$", (build / "CMakeCache.txt").read_text(errors="replace"), re.MULTILINE)
    return found.group(1).strip() if found else "ctest"


def tests_of(build, only, without):
    command = [ctest_of(build), "--test-dir", build, "--show-only=json-v1"] + (["-R", only] if only else []) + (["-E", without] if without else [])
    return json.loads(subprocess.run(command, capture_output=True, text=True, check=True).stdout)["tests"]


def report(log, what, code):
    text = log.read_text(errors="replace")
    result = re.search(r".*tests passed.*", text)
    print(f"{what}: {result.group(0).strip() if result else 'no result'}" + (f" (code {code})" if code else ""), flush=True)
    for line in re.findall(r"^\s+\d+ - .*\((?:Failed|Timeout|SEGFAULT|Not Run|Exception.*)\)", text, re.MULTILINE):
        print("   " + line.strip(), flush=True)


def main():
    parser = argparse.ArgumentParser(description="All tests of a build.")
    parser.add_argument("build", type=pathlib.Path)
    parser.add_argument("which", choices=("cpu", "gpu", "list"))
    parser.add_argument("-j", type=int, default=6, help="tests side by side (cpu only)")
    parser.add_argument("--block", type=int, default=40, help="tests per block (gpu only)")
    parser.add_argument("-R", help="only these")
    parser.add_argument("-E", help="not these")
    asked = parser.parse_args()
    if (asked.build / "tests-old").is_file():
        sys.exit(f"{asked.build}: only the demos were built here, the tests are older than the shaders. Build all of it first.")
    without, needs = split(tests_of(asked.build, asked.R, asked.E))
    print(f"{len(without)} tests without a GPU, {len(needs)} with", flush=True)
    if asked.which == "list":
        return 0
    out = asked.build / "test-out"
    out.mkdir(exist_ok=True)
    worst = 0
    parts = [without] if asked.which == "cpu" else blocks(needs, asked.block)
    for number, names in enumerate(parts):
        if not names:
            continue
        chosen, log = out / f"suite-{asked.which}-{number}.names", out / f"suite-{asked.which}-{number}.txt"
        chosen.write_text("\n".join(names) + "\n", newline="\n")
        command = [ctest_of(asked.build), "--test-dir", asked.build, "--output-on-failure", "--tests-from-file", chosen.resolve(),
                   "-j", asked.j if asked.which == "cpu" else 1]
        command = [str(word) for word in command]
        with open(log, "w") as file:
            if asked.which == "cpu":
                code = subprocess.run(command, stdout=file, stderr=subprocess.STDOUT).returncode
            else:
                with card.Lock():
                    code = card.run(command, limit=3600, out=file)
        report(log, f"{asked.which} {number + 1} of {len(parts)}", code)
        worst = max(worst, code)
        if code in (card.DRIVER_EVENT, card.NO_MEMORY, card.UNFINISHED_BUILD):
            break
    return worst


if __name__ == "__main__":
    sys.exit(main())
