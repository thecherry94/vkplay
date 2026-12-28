"""Changes the computer in the middle of the work. Everything travels through the branches on GitHub.

    python tools/run/switch.py                       how the branches here stand to those on GitHub
    python tools/run/switch.py leave [where it stopped]      saves all of this branch, half-finished or not, and sends it off
    python tools/run/switch.py arrive [branch]       fetches it on the other computer, and says what has to be made anew there

It never overwrites anything: what is not saved stays as it is, and if both computers have gone on with the same branch it stops and says so.
Nothing half-finished goes to main. A computer is called after `git config vkplay.computer`, without it "laptop" on Windows and "PC at home" elsewhere.
"""
import argparse
import pathlib
import subprocess
import sys

LARGEST_NEW = 5 << 20       # bytes: larger new files are taken along only by somebody who adds them on purpose
# What has to be made anew when files of these folders have changed.
MADE_FROM = [
    (("src/", "cmake/", "CMakeLists.txt", "tools/", "docker/"), "build: scripts/build.ps1 on Windows, scripts/dev.sh build on Linux"),
    (("assets/models/night_alley", "assets/models/town", "tools/night_alley", "tools/people", "tools/person", "tools/cloth"), "the people, if they are here: fetch-person.cmake, then fetch-people.cmake (docs/linux.md)"),
    (("tools/land/",), "land, lake and world: show makes them by itself at the next start"),
    (("docs/superpowers/memory/",), "Claude's own notes: copy docs/superpowers/memory over them"),
]
parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
parser.add_argument("what", nargs="?", choices=["leave", "arrive"])
parser.add_argument("word", nargs="?", default="")
parser.add_argument("--at", default=str(pathlib.Path(__file__).resolve().parents[2]), help=argparse.SUPPRESS)
args = parser.parse_args()


def git(*words, may_fail=False):
    done = subprocess.run(["git", "-C", args.at, *words], capture_output=True, text=True, encoding="utf-8", stdin=subprocess.DEVNULL)
    if done.returncode and not may_fail:
        stop(f"git {words[0]} failed:\n{(done.stderr or done.stdout).strip()}")
    return done.stdout.strip() if done.returncode == 0 else None


def stop(why):
    print(why, file=sys.stderr)
    sys.exit(1)


def apart(branch):
    """How many commits only this computer has, and how many only GitHub has. None: GitHub does not have the branch."""
    counts = git("rev-list", "--left-right", "--count", f"{branch}...origin/{branch}", may_fail=True)
    return tuple(int(n) for n in counts.split()) if counts else None


def both(branch, here, there):
    stop(f"both computers have gone on with '{branch}': {here} commits are only here, {there} only on GitHub. Nothing is lost and nothing was changed. Merge origin/{branch} by hand.")


def leave():
    branch = git("branch", "--show-current") or stop("no branch is checked out")
    files = [f for f in git("ls-files", "-z", "--others", "--exclude-standard").split("\0") if f]
    large = [f for f in files if (pathlib.Path(args.at) / f).stat().st_size > LARGEST_NEW]
    if large:
        stop("new and large, so not taken along unasked: " + ", ".join(large) + ". Add them by `git add`, or move them to out/.")
    if git("status", "--porcelain"):
        if branch == "main":
            stop("there is unsaved work on main, and main holds only what is finished: git switch -c <branch> first")
        computer = git("config", "vkplay.computer", may_fail=True) or ("laptop" if sys.platform == "win32" else "PC at home")
        git("add", "-A")
        git("commit", "-q", "-m", f"left on {computer}: {args.word or 'in the middle of it'}")
    git("fetch", "-q", "origin")
    here, there = apart(branch) or (1, 0)
    if there and here:
        both(branch, here, there)
    if here:
        git("push", "-q", "-u", "origin", branch)
    print(f"'{branch}' is on GitHub as it is here. On the other computer: python tools/run/switch.py arrive {branch}")
    others = [f"{b} ({n[0]})" for b in git("for-each-ref", "--format=%(refname:short)", "refs/remotes/origin").splitlines() if "/" in b
              for b in [b.split("/", 1)[1]] if b not in ("HEAD", branch) and git("rev-parse", "-q", "--verify", f"refs/heads/{b}", may_fail=True) for n in [apart(b)] if n and n[0]]
    if others:
        print("not sent: commits on " + ", ".join(others))


def arrive():
    git("fetch", "-q", "origin")
    was, branch = git("rev-parse", "HEAD"), args.word or git("branch", "--show-current")
    if git("status", "--porcelain"):
        stop("there is unsaved work here, which stays as it is. Send it off (leave) or put it away first.")
    if git("rev-parse", "-q", "--verify", f"refs/remotes/origin/{branch}", may_fail=True) is None:
        stop(f"GitHub has no branch '{branch}'")
    here, there = apart(branch) or (0, 0)       # (0, 0) also if this computer does not have it yet
    if here and there:
        both(branch, here, there)
    git("switch", "-q", branch)
    if there:
        git("merge", "-q", "--ff-only", f"origin/{branch}")
    print(f"'{branch}' is here. Its last commits:\n" + git("log", "-5", "--format=  %h %cr: %s"))
    changed = git("diff", "--name-only", was, "HEAD").splitlines()
    print(f"{len(changed)} files are different from what was here before.")
    for folders, what in MADE_FROM:
        if any(f.startswith(folders) for f in changed):
            print("  to be made anew, " + what)


def tell():
    git("fetch", "-q", "origin")
    print("on '" + (git("branch", "--show-current") or "no branch") + "'" + (", with unsaved work" if git("status", "--porcelain") else ""))
    for branch in git("for-each-ref", "--format=%(refname:short)", "--sort=-committerdate", "refs/heads", "--count=40").splitlines():
        n = apart(branch)
        if n and any(n):
            print(f"  {branch}: {n[0]} commits only here, {n[1]} only on GitHub")


{"leave": leave, "arrive": arrive, None: tell}[args.what]()
