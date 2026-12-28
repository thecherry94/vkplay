"""Two computers and what lies between them, in a temporary folder: tools/run/switch.py."""
import pathlib
import subprocess
import sys
import tempfile

TOOL = pathlib.Path(__file__).resolve().parent / "switch.py"
wrong = 0


def git(where, *words):
    return subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@example.invalid", "-C", str(where), *words], check=True, capture_output=True, text=True).stdout.strip()


def switch(where, *words):
    done = subprocess.run([sys.executable, "-B", str(TOOL), *words, "--at", str(where)], capture_output=True, text=True, stdin=subprocess.DEVNULL)
    return done.returncode, done.stdout + done.stderr


def expect(ok, what):
    global wrong
    if not ok:
        wrong += 1
        print("WRONG:", what)


with tempfile.TemporaryDirectory() as folder:
    root = pathlib.Path(folder)
    git(root, "init", "-q", "--bare", "-b", "main", "between")
    first, second = root / "first", root / "second"

    def clone(name):
        git(root, "clone", "-q", str(root / "between"), name)
        for key, value in {"user.name": "t", "user.email": "t@example.invalid", "vkplay.computer": name}.items():
            git(root / name, "config", key, value)

    clone("first")
    git(first, "switch", "-q", "-C", "main")
    (first / "src").mkdir()
    (first / "a.cpp").write_text("1\n")
    git(first, "add", "."), git(first, "commit", "-qm", "begin"), git(first, "push", "-q", "-u", "origin", "main")
    clone("second")

    (first / "a.cpp").write_text("2\n")
    code, said = switch(first, "leave")
    expect(code != 0 and "main" in said, "half-finished work never goes to main: " + said)
    expect(git(first, "status", "--porcelain") != "", "and it is still there")

    git(first, "switch", "-q", "-c", "fight")
    (first / "src/new.cpp").write_text("new\n")
    code, said = switch(first, "leave", "half way through the shield")
    expect(code == 0, "leaving works: " + said)
    expect(git(first, "status", "--porcelain") == "", "nothing stays behind")
    expect("left on first: half way through the shield" in git(first, "log", "-1", "--format=%s", "origin/fight"), "it is on the way, and says from where")

    code, said = switch(second, "arrive", "fight")
    expect(code == 0 and (second / "src/new.cpp").exists() and (second / "a.cpp").read_text() == "2\n", "the other computer has all of it: " + said)
    expect("half way through the shield" in said, "and hears where it stopped")
    expect("build" in said.lower(), "and that it has to build")

    code, said = switch(second, "leave")
    expect(code == 0 and git(second, "log", "--oneline").count("\n") == 1, "without changes nothing is committed: " + said)

    (second / "a.cpp").write_text("3\n")
    git(first, "commit", "-q", "--allow-empty", "-m", "went on"), git(first, "push", "-q")
    code, said = switch(second, "arrive")
    expect(code != 0 and (second / "a.cpp").read_text() == "3\n", "arriving never touches work that is not saved: " + said)
    code, said = switch(second, "leave", "more")
    expect(code != 0 and "both" in said, "if both have gone on it says so: " + said)
    expect("more" in git(second, "log", "-1", "--format=%s") and "went on" in git(first, "log", "-1", "--format=%s", "origin/fight"), "and loses nothing, here or there")
    code, said = switch(second, "arrive")
    expect(code != 0 and "both" in said, "neither does arriving hide it: " + said)

    (first / "big.bin").write_bytes(b"0" * (6 << 20))
    code, said = switch(first, "leave")
    expect(code != 0 and "big.bin" in said, "a large new file is not taken along unasked: " + said)
    (first / "big.bin").unlink()
    code, said = switch(first)
    expect(code == 0 and "fight" in said, "without a word it only tells: " + said)

print("wrong:", wrong)
sys.exit(1 if wrong else 0)
