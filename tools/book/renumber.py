"""Gives every chapter of the book the number of its place.

    python3 tools/book/renumber.py

toc.md has the last word. Put a chapter's line where it belongs, whatever its number, and run this: the
files are renamed (with git mv), and the numbers in toc.md and all links between chapters follow. To move
a chapter into another part, write the folder of that part into its line.

Run it also after merging a branch that knows the old numbers. A link that leads nowhere finds its
chapter by the name behind the number, so no two chapters of the book may have the same name.
"""
import os
import re
import subprocess
import sys
from pathlib import Path

ENTRY = re.compile(r"^(\s*)\d+\.(\s+\[.+\]\()([^()\s]+\.md)(\)\s*)$")
LINK = re.compile(r"(\]\()([^()\s#]+\.md)(?=[)#])")


def bare(path):
    return re.sub(r"^\d+-", "", path.rsplit("/", 1)[-1])


def read(path):
    return path.read_bytes().decode("utf-8")


def write(path, text):
    if text != read(path):
        path.write_bytes(text.encode("utf-8"))


def rename(book, old, new):
    """With git, so that the index holds the move alone: `git commit` then `git commit -a` make two commits."""
    (book / new).parent.mkdir(parents=True, exist_ok=True)
    if subprocess.run(["git", "-C", str(book), "mv", old, new], capture_output=True).returncode != 0:
        (book / old).rename(book / new)          # not in git yet, or no git


def renumber(book):
    files = {}
    for path in sorted(book.glob("*/*.md")):
        path = path.relative_to(book).as_posix()
        if bare(path) in files:
            sys.exit(f"{path} and {files[bare(path)]} have the same name")
        files[bare(path)] = path

    lines, moves, place = [], {}, 0
    for line in read(book / "toc.md").split("\n"):
        entry = ENTRY.match(line)
        if line.startswith("## "):
            place = 0
        elif entry:
            place += 1
            indent, title, path, rest = entry.groups()
            if bare(path) not in files:
                sys.exit(f"toc.md: there is no chapter called {bare(path)}")
            new = f"{path.rsplit('/', 1)[0]}/{place:02}-{bare(path)}"
            if files[bare(path)] != new:
                moves[files[bare(path)]] = new
            files[bare(path)] = new
            line = f"{indent}{place}.{title}{new}{rest}"
        lines.append(line)

    # In two steps, since one chapter's new name may be another's old one.
    for n, old in enumerate(moves):
        rename(book, old, f"{old.rsplit('/', 1)[0]}/moving-{n}")
    for n, (old, new) in enumerate(moves.items()):
        rename(book, f"{old.rsplit('/', 1)[0]}/moving-{n}", new)
    write(book / "toc.md", "\n".join(lines))

    for path in sorted(book.rglob("*.md")):
        folder = path.parent.relative_to(book).as_posix()

        def mend(link):
            target = os.path.normpath(os.path.join(folder, link[2])).replace("\\", "/")
            if "://" in link[2] or (book / target).is_file() or bare(target) not in files:
                return link[0]
            return link[1] + os.path.relpath(files[bare(target)], folder).replace("\\", "/")

        write(path, LINK.sub(mend, read(path)))
    return moves


if __name__ == "__main__":
    for was, now in renumber(Path(__file__).resolve().parents[2] / "docs/book").items():
        print(f"{was} -> {now}")
