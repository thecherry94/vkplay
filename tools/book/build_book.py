"""Turns docs/book into a book: static HTML pages and one file for printing.

    python tools/book/build_book.py              writes build/book
    python tools/book/build_book.py --out DIR    writes somewhere else

Python 3.9 or newer, standard library only, no network. Open
build/book/index.html afterwards. Any problem in the sources (a reference
that does not resolve, a missing figure, a broken link, a code block that
is never closed) is listed with file and line; then nothing is written and
the exit code is 1.
"""
import argparse
import base64
import html
import json
import posixpath
import re
import shutil
import struct
import subprocess
import sys
from html.parser import HTMLParser
from pathlib import Path

import book_diagram
import book_markdown as md
from book_highlight import highlight, language_of

TITLE = "From a triangle to path tracing"
SUBTITLE = "Real-time rendering in plain Vulkan, written down while it was built"

HERE = Path(__file__).resolve().parent
FOLD_ABOVE = 60          # listings longer than this are folded ...
FOLD_KEEP = 32           # ... after this many lines
STAMP = ".vkplay-book"   # marks a folder this script may empty

# Emphasised words that are not terms. The glossary is made from the bold and
# italic words of "Why", "The idea" and "The details"; these would be noise.
NOT_TERMS = set("""acquired after and and its neighbours before began both checker choice clips directions drawing enters error format
greater id interpolated largest later left light materials meshes metal mirrored near none number output present-ready opaque picture
point points recording reflect reflected required records renderer resources rotations sample scene seen smaller smooth
squared sponza damaged helmet top twice validation view which why without would""".split()) | {
    "and its neighbours", "ask the shader", "between two keys", "damaged helmet", "earlier frames", "metal-rough spheres",
    "khronos pbr neutral", "in a mirror", "mirrored things", "neighbouring pixels", "per frame", "per object", "random numbers",
    "exposure in stops", "roughness and metalness", "sampling point", "towards the camera", "writes down"}
NOT_TERM_STARTS = {"a", "an", "the", "one", "not", "what", "two", "nothing", "state", "per", "every", "front", "our"}


# ---- The sources -------------------------------------------------------------

class Chapter:
    def __init__(self, path, title, part, number):
        self.path = path                      # as written in toc.md
        self.title = title                    # HTML
        self.part = part
        self.number = number                  # "1.3", or "" for the front matter
        self.page = path[:-3].replace("/", "-") + ".html"
        self.key = "ch-" + path[:-3].replace("/", "-")
        self.source = ""
        self.listings = []                    # Listing objects in reading order


class Part:
    def __init__(self, title, number):
        self.title = title
        self.number = number                  # "5" or "5b", None for the front matter
        self.step = re.match(r"\d*", number or "")[0]    # of the program: "5" for both
        self.figure = None
        self.chapters = []
        self.tag = None


class Listing:
    def __init__(self, path, region, numbers, text, anchor):
        self.path, self.region = path, region
        self.numbers, self.text = numbers, text
        self.anchor = anchor
        self.age = ""                         # "", "changed" or "new" since the chapter's tag


class ReferenceProblem(Exception):
    pass


def _marker(kind, region):
    return re.compile(r"^[ \t]*(?://|#)[ \t]*book-" + kind + ": " + region + r"[ \t]*$")


ANY_MARKER = _marker("(?:begin|end)", "[a-z0-9-]+")


def extract(source, path, region):
    """Line numbers and text of a region (or a whole file, region None),
    without marker lines and without the common indentation."""
    lines = source.lstrip("\ufeff").replace("\r\n", "\n").split("\n")
    first, last = 0, len(lines)
    if region is not None:
        places = []
        for kind in ("begin", "end"):
            pattern = _marker(kind, region)
            found = [n for n, line in enumerate(lines) if pattern.match(line)]
            if len(found) != 1:
                raise ReferenceProblem(f"'{path}' has {len(found)} marker lines 'book-{kind}: {region}', expected 1")
            places.append(found[0])
        first, last = places[0] + 1, places[1]
        if last < first:
            raise ReferenceProblem(f"in '{path}' the end marker of region '{region}' comes before its begin marker")
    kept = [(n + 1, line.rstrip().expandtabs(4)) for n, line in enumerate(lines[first:last], first)
            if not ANY_MARKER.match(line)]
    while kept and not kept[0][1]:
        kept.pop(0)
    while kept and not kept[-1][1]:
        kept.pop()
    if not kept:
        raise ReferenceProblem(f"'{path}'" + (f" region '{region}'" if region else "") + " is empty")
    indent = min(len(line) - len(line.lstrip()) for _, line in kept if line)
    return [n for n, _ in kept], "\n".join(line[indent:] for _, line in kept)


def png_size(data):
    if data[:8] != b"\x89PNG\r\n\x1a\n" or len(data) < 24:
        return None
    return struct.unpack(">II", data[16:24])


class Git:
    """The step tags of the repository. Without git the book still builds."""

    def __init__(self, repo):
        self.repo = repo
        self.tags = []           # (name, commit, date, subject), oldest step first
        out = self._run("for-each-ref", "refs/tags/step-*", "--format=%(refname:short)%00%(objectname)%00%(objecttype)")
        for line in (out or "").splitlines():
            name = line.split("\0")[0]
            info = self._run("log", "-1", "--format=%h%x00%cs%x00%s", name)
            if info and re.match(r"step-\d+(-|$)", name):
                self.tags.append((name, *info.strip().split("\0")))
        self.tags.sort(key=lambda t: int(re.match(r"step-(\d+)", t[0]).group(1)))
        self.files = {}

    def _run(self, *arguments):
        try:
            done = subprocess.run(["git", "-C", str(self.repo), *arguments], capture_output=True, timeout=30)
        except (OSError, subprocess.TimeoutExpired):
            return None
        return done.stdout.decode("utf-8", "replace") if done.returncode == 0 else None

    def file_at(self, tag, path):
        if (tag, path) not in self.files:
            self.files[tag, path] = self._run("show", f"{tag}:{path}")
        return self.files[tag, path]


class Book:
    def __init__(self, book_dir, repo_dir):
        self.dir = book_dir
        self.repo = repo_dir
        self.problems = []
        self.warnings = []
        self.parts = []
        self.captions = {}
        self.figures = {}            # target -> bytes
        self.diagrams = {}           # target -> SVG markup, or None if it was refused
        self.sources = {}
        self.first_shown = {}        # (path, region) -> (chapter, anchor)
        self.git = Git(repo_dir)
        self.read_captions()
        self.read_toc()
        for part in self.parts:
            for name, *_ in self.git.tags:
                if part.step and re.match(rf"step-{part.step}(-|$)", name):
                    part.tag = name
        self.chapters = [c for p in self.parts for c in p.chapters]
        self.by_path = {c.path: c for c in self.chapters}

    def problem(self, where, line, text):
        entry = f"{where}:{line}: {text}" if line else f"{where}: {text}"
        if entry not in self.problems:
            self.problems.append(entry)

    def read_text(self, path, where):
        try:
            return path.read_text(encoding="utf-8-sig")
        except OSError:
            self.problem(where, 0, "cannot be read")
        except UnicodeDecodeError:
            self.problem(where, 0, "is not UTF-8 text")
        return ""

    def read_toc(self):
        part = None
        seen = set()
        for number, line in enumerate(self.read_text(self.dir / "toc.md", "toc.md").splitlines(), 1):
            heading = re.match(r"^##\s+(.*?)\s*$", line)
            entry = re.match(r"^\s*(?:\d+[.)]|[-*])\s+\[(.+)\]\(([^()\s]+\.md)\)\s*$", line)
            figure = re.fullmatch(r"\{\{figure: ([^{}\n]+)\}\}", line.strip())
            if heading:
                title = heading.group(1)
                numbered = re.match(r"^Part (\d+[abc]?)\s*(?:[—–:-]\s*)?(.*)$", title)
                part = Part(numbered.group(2) if numbered else title, numbered.group(1) if numbered else None)
                self.parts.append(part)
            elif entry:
                if part is None:
                    self.problem("toc.md", number, "a chapter before the first '## ' heading")
                    continue
                title, path = entry.groups()
                if path in seen:
                    self.problem("toc.md", number, f"'{path}' is listed twice")
                    continue
                seen.add(path)
                place = len(part.chapters) + 1
                chapter = Chapter(path, md.typeset(title), part,
                                  f"{part.number}.{place}" if part.number is not None else "")
                if not re.fullmatch(r"[\w-]+/[\w-]+\.md", path) or not (self.dir / path).is_file():
                    self.problem("toc.md", number, f"names '{path}', which does not exist")
                    continue
                if not path.rsplit("/", 1)[1].startswith(f"{place:02}-"):
                    self.problem("toc.md", number, f"'{path}' is number {place} of its part: run tools/book/renumber.py")
                chapter.source = self.read_text(self.dir / path, path)
                part.chapters.append(chapter)
            elif figure and part:
                part.figure = figure.group(1).strip()
                self.load_figure(part.figure, "toc.md", number)
            elif line.strip() and not line.startswith("# "):
                self.problem("toc.md", number, f"not understood: '{line.strip()}'")
        for path in sorted(self.dir.glob("*/*.md")):
            name = path.relative_to(self.dir).as_posix()
            if name not in seen:
                self.problem(name, 0, "not listed in toc.md")
        if not seen:
            self.problem("toc.md", 0, "lists no chapters")

    def read_captions(self):
        """captions.md: a table with file, caption and description (alt text).
        A bare name is a picture in figures/, diagrams are written diagrams/x.svg."""
        path = self.dir / "captions.md"
        if not path.is_file():
            return
        for number, line in enumerate(self.read_text(path, "captions.md").splitlines(), 1):
            cells = md._split_row(line) if line.startswith("|") else []
            if len(cells) != 3 or not cells[0].endswith((".png", ".svg")):
                continue
            target = cells[0] if "/" in cells[0] else "figures/" + cells[0]
            self.captions[target] = (cells[1], cells[2])
            if not (self.dir / target).is_file():
                self.problem("captions.md", number, f"figure '{cells[0]}' does not exist")

    def inside(self, base, target):
        """The path of `target` below `base`, or None if it leads elsewhere."""
        if target.startswith("/") or "\\" in target or ":" in target or ".." in target.split("/"):
            return None
        return base / target

    def load_figure(self, target, where, line):
        if target in self.figures:
            return True
        path = self.inside(self.dir, target)
        if path is None or not path.is_file():
            self.problem(where, line, f"figure '{target}' does not exist")
            return False
        data = path.read_bytes()
        if not png_size(data):
            self.problem(where, line, f"figure '{target}' is not a PNG picture")
            return False
        self.figures[target] = data
        if target not in self.captions:
            self.warnings.append(f"figure '{target}' has no line in captions.md")
        return True

    def load_diagram(self, target, where, line):
        """The SVG of a diagram, checked and ready to stand inside a page."""
        if target not in self.diagrams:
            self.diagrams[target] = None
            path = self.inside(self.dir, target)
            if path is None or not re.fullmatch(r"diagrams/[\w-]+\.svg", target) or not path.is_file():
                self.problem(where, line, f"diagram '{target}' does not exist (expected diagrams/name.svg)")
                return None
            text, description = self.captions.get(target, ("", ""))
            if not text or not description:
                self.problem(where, line, f"diagram '{target}' needs a caption and a description in captions.md")
            try:
                self.diagrams[target] = book_diagram.to_markup(self.read_text(path, target), description or target)
            except book_diagram.DiagramError as error:
                self.problem(target, 0, str(error))
        return self.diagrams[target]

    def listing(self, kind, target, anchor):
        path, region = target, None
        if kind == "code":
            match = re.fullmatch(r"([^#]+)#([a-z0-9-]+)", target)
            if not match:
                raise ReferenceProblem(f"'{target}' is not of the form path#region")
            path, region = match.groups()
        if path not in self.sources:
            place = self.inside(self.repo, path)
            if place is None or not place.is_file():
                raise ReferenceProblem(f"file '{path}' does not exist")
            try:
                self.sources[path] = place.read_text(encoding="utf-8")
            except UnicodeDecodeError:
                raise ReferenceProblem(f"file '{path}' is not UTF-8 text") from None
        numbers, text = extract(self.sources[path], path, region)
        return Listing(path, region, numbers, text, anchor)

    def age(self, listing, tag):
        """Whether the code shown is still that of the chapter's tag."""
        if not tag:
            return ""
        old = self.git.file_at(tag, listing.path)
        if old is None:
            return "new"
        # The markers may be younger than the code, so look for the text itself.
        def bare(text):
            return "\n" + "\n".join(l.strip() for l in text.splitlines() if not ANY_MARKER.match(l)) + "\n"
        return "" if bare(listing.text) in bare(old) else "changed"


# ---- One chapter to HTML -------------------------------------------------------

class ChapterHost:
    """What the Markdown renderer asks for while it converts one chapter."""

    def __init__(self, book, chapter, printing):
        self.book, self.chapter, self.printing = book, chapter, printing
        self.prefix = chapter.key + "-" if printing else ""
        self.pending = []
        self.used = set()
        self.wanted_anchors = []      # (chapter, anchor, line), checked at the end
        self.given = None             # (id, HTML) of the answers, if they are to stand elsewhere

    def problem(self, line, text):
        self.book.problem(self.chapter.path, line, text)

    def formula(self, source, line, block):
        return md.formula(source, line, block, self.problem)

    def answers(self, name, markup):
        """Folded on a page. On paper nothing folds, so there they stand at the end of the book."""
        if self.printing:
            self.given = (name, markup)
            return f'<p class="answers"><a href="#{name}">Answers</a> at the end of the book</p>\n'
        return f'<details class="answers" id="{name}"><summary>Answers</summary>\n{markup}</details>\n'

    def address(self, chapter, anchor=""):
        if self.printing:
            return f"#{chapter.key}-{anchor or 'top'}"
        page = "" if chapter is self.chapter else chapter.page
        return page + (f"#{anchor}" if anchor else "") or chapter.page

    def link(self, label, target, line):
        if re.match(r"https?://", target):
            return f'<a class="outside" href="{html.escape(target)}">{label}</a>'
        if re.match(r"[a-zA-Z][\w+.-]*:", target) or target.startswith("//"):
            self.problem(line, f"link to '{target}': only http(s) and chapters are possible")
            return label
        path, _, anchor = target.partition("#")
        if path:
            folder = posixpath.dirname(self.chapter.path)
            path = posixpath.normpath(posixpath.join(folder, path))
            goal = self.book.by_path.get(path)
        else:
            goal = self.chapter
        if goal is None:
            hint = " (use {{file: path}} for source files)" if not target.endswith(".md") else ""
            self.problem(line, f"link to '{target}', which is not a chapter of the book{hint}")
            return label
        if anchor:
            self.wanted_anchors.append((goal, anchor, line))
        return f'<a href="{self.address(goal, anchor)}">{label}</a>'

    def anchor_for(self, kind, target):
        name = re.sub(r"[^\w]+", "-", target.rsplit("/", 1)[-1]).strip("-").lower()
        name = f"code-{name}"
        plain, n = name, 1
        while name in self.used:
            n += 1
            name = f"{plain}-{n}"
        self.used.add(name)
        return name

    def load(self, kind, target, line):
        try:
            listing = self.book.listing(kind, target, self.anchor_for(kind, target))
        except ReferenceProblem as error:
            self.problem(line, str(error))
            return None
        listing.age = self.book.age(listing, self.chapter.part.tag)
        self.chapter.listings.append(listing)
        return listing

    def inline_reference(self, kind, target, line):
        if kind in ("figure", "diagram"):
            self.problem(line, f"a {{{{{kind}:}}}} stands on a line of its own")
            return ""
        listing = self.load(kind, target, line)
        if not listing:
            return html.escape(target)
        self.pending.append(listing)
        return f'<a href="#{self.prefix}{listing.anchor}"><code>{html.escape(listing.path)}</code></a>'

    def take_pending(self):
        listings, self.pending = self.pending, []
        return "".join(self.show(l, folded=True) for l in listings)

    def block_reference(self, kind, target, line):
        if kind == "figure":
            return self.figure(target, line)
        if kind == "diagram":
            markup = self.book.load_diagram(target, self.chapter.path, line)
            under = md.typeset(self.book.captions.get(target, ("", ""))[0])
            return f'<figure class="picture diagram">{markup}<figcaption>{under}</figcaption></figure>\n' if markup else ""
        listing = self.load(kind, target, line)
        return self.show(listing) if listing else ""

    def figure(self, target, line):
        if not self.book.load_figure(target, self.chapter.path, line):
            return ""
        return figure_html(self.book, target, self.printing)

    def show(self, listing, folded=False):
        key = (listing.path, listing.region)
        first = self.book.first_shown.setdefault(key, (self.chapter, listing.anchor))
        repeated = first != (self.chapter, listing.anchor)
        lines = f"line {listing.numbers[0]}" if len(listing.numbers) == 1 else \
            f"lines {listing.numbers[0]} to {listing.numbers[-1]}"
        path = html.escape(listing.path).replace("/", "/<wbr>")
        notes = f'<span class="where"><span class="path">{path}</span> <span class="lines">{lines}</span></span>'
        if listing.age:
            what = "changed" if listing.age == "changed" else "added"
            text = f"{what} after step {self.chapter.part.step}"
            notes += f' <span class="age">{text}</span>' if self.printing else \
                f' <a class="age" href="states.html#part-{self.chapter.part.number}">{text}</a>'
        where = ""
        if repeated:
            chapter, anchor = first
            name = f"{chapter.number} {chapter.title}" if chapter.number else chapter.title
            where = f'shown in <a href="{self.address(chapter, anchor)}">{name}</a>' if chapter is not self.chapter \
                else f'shown <a href="#{self.prefix}{anchor}">above</a>'
        ident = f'id="{self.prefix}{listing.anchor}"'
        if repeated and self.printing:
            return f'<p class="repeat" {ident}>{notes} <span class="lines">{where}</span></p>\n'
        rows = [f'<span class="l" data-n="{n}">{row}\n</span>'
                for n, row in zip(listing.numbers, highlight(listing.text, language_of(listing.path)))]
        label = html.escape(f"{listing.path}, {lines}")
        width = len(str(listing.numbers[-1]))

        def pre(some, more=""):
            return (f'<pre class="src w{width}{more}" tabindex="0" role="region" aria-label="{label}"><code>' +
                    "".join(some) + "</code></pre>")

        caption = f"<figcaption>{notes}</figcaption>"
        if self.printing:
            return f'<figure class="code" {ident}>{caption}{pre(rows)}</figure>\n'
        if repeated or folded:
            also = f" (also {where})" if repeated else ""
            body = f"<details><summary>Show the code, {plural(len(rows), 'line')}</summary>{pre(rows)}</details>"
            caption = f"<figcaption>{notes}<span class=\"lines\">{also}</span></figcaption>"
            return f'<figure class="code folded" {ident}>{caption}{body}</figure>\n'
        if len(rows) > FOLD_ABOVE:
            rest = len(rows) - FOLD_KEEP
            return (f'<figure class="code" {ident}>{caption}{pre(rows[:FOLD_KEEP], " cut")}'
                    f'<details><summary>Show the other {rest} lines</summary>{pre(rows[FOLD_KEEP:], " rest")}'
                    "</details></figure>\n")
        return f'<figure class="code" {ident}>{caption}{pre(rows)}</figure>\n'


def plural(count, word):
    return f"{count} {word}" + ("" if count == 1 else "s")


def figure_html(book, target, printing, caption=True):
    data = book.figures[target]
    width, height = png_size(data)
    text, description = book.captions.get(target, ("", ""))
    description = description or text or Path(target).stem.replace("-", " ")
    source = "data:image/png;base64," + base64.b64encode(data).decode() if printing else \
        "figures/" + posixpath.basename(target)
    image = f'<img src="{source}" width="{width}" height="{height}" alt="{html.escape(description)}">'
    if not caption:
        return image
    under = f"<figcaption>{md.typeset(text)}</figcaption>" if text else ""
    return f'<figure class="picture">{image}{under}</figure>\n'


class Rendered:
    def __init__(self, book, chapter, printing):
        host = ChapterHost(book, chapter, printing)
        chapter.listings = []
        self.renderer = md.Renderer(host, host.prefix)
        self.body = self.renderer.chapter(chapter.source)
        self.host = host
        self.chapter = chapter
        if self.renderer.title is None:
            book.problem(chapter.path, 1, "no '# ' heading")
        elif self.renderer.title != chapter.title:
            book.problem(chapter.path, 1, f"is called '{md.plain(self.renderer.title)}', but "
                                          f"'{md.plain(chapter.title)}' in toc.md")
        self.anchors = {i for _, i, _ in self.renderer.sections} | {l.anchor for l in chapter.listings}


# ---- The glossary ---------------------------------------------------------------

def glossary(book):
    """Terms are the bold and italic words of the explaining sections. The
    entry is the sentence (or list item) that introduces them."""
    terms = {}

    def visit(blocks, chapter, in_item):
        for block in blocks:
            if block[0] == "list":
                for item in block[4]:
                    visit(item, chapter, True)
            elif block[0] == "quote":
                visit(block[2], chapter, in_item)
            elif block[0] == "paragraph":
                collect(block[2].replace("\n", " "), chapter, in_item)

    def collect(text, chapter, in_item):
        sentences = re.split(r"(?<=[.!?])\s+(?=[A-Z*(`])|(?<=[.!?]\*\*)\s+|(?<=[.!?]\))\s+", text)
        for match in re.finditer(r"(?<![*\w])(\*{1,2})([^*\s](?:[^*]*[^*\s])?)\1(?![*\w])", text):
            term = match.group(2)
            low = term.lower()
            if re.search(r"[.,:?!]$", term) or len(term) < 3 or len(term.split()) > 3 or not term[0].isalpha() \
                    or low in NOT_TERMS or low.split()[0] in NOT_TERM_STARTS:
                continue
            place = next((n for n, s in enumerate(sentences) if match.group() in s), None)
            home = text if place is None else sentences[place]
            if place and re.match(r"(?:This|That|These|Those|One such)\b", home):
                home = sentences[place - 1] + " " + home          # "This is called ..." needs what "this" is
            if in_item and text.index(match.group()) < 6:
                home = " ".join(sentences[:2])
            home = home[:1].upper() + home[1:]
            entry = terms.setdefault(low.rstrip("s") if low.endswith("ors") else low, [term, home, chapter, []])
            if chapter is not entry[2] and chapter not in entry[3]:
                entry[3].append(chapter)

    for chapter in book.chapters:
        front = chapter.part.number is None      # there, only lists define words
        section = None
        blocks = md.parse_blocks(list(enumerate(chapter.source.split("\n"), 1)), lambda *_: None)
        for block in blocks:
            if block[0] == "heading":
                if block[2] <= 2:                # a subsection belongs to its section
                    section = block[3]
            elif not front and section in ("Why", "The idea", "The details"):
                visit([block], chapter, False)
            elif front and block[0] == "list" and all(re.match(r"(?:\w+ ){0,2}\*\*", i[0][2]) for i in block[4]
                                                      if i and i[0][0] == "paragraph"):
                visit([block], chapter, False)
    result = []
    for term, text, chapter, also in terms.values():
        name = term if re.search(r"[A-Z]", term[1:]) else term[:1].upper() + term[1:]
        result.append((name, text, chapter, also))
    return sorted(result, key=lambda e: e[0].lower())


# ---- Pages -----------------------------------------------------------------------

def chapter_label(chapter):
    number = f'<span class="number">{chapter.number}</span> ' if chapter.number else ""
    return f"{number}<span>{chapter.title}</span>"


def part_label(part):
    return f"Part {part.number}: {md.typeset(part.title)}" if part.number is not None else md.typeset(part.title)


HEAD_SCRIPT = ("(function(d){d.classList.add('js');try{var t=localStorage.getItem('book-theme');"
               "if(t)d.dataset.theme=t}catch(e){}})(document.documentElement)")


def page(book, title, body, current=None, headings=(), kind=""):
    side = ['<nav class="side" aria-label="Contents">']
    for part in book.parts:
        inside = current is not None and current.part is part
        side.append(f'<details{" open" if inside or current is None and part is book.parts[0] else ""}>'
                    f"<summary>{part_label(part)}</summary><ol>")
        for chapter in part.chapters:
            here = ' aria-current="page"' if chapter is current else ""
            side.append(f'<li><a href="{chapter.page}"{here}>{chapter_label(chapter)}</a>')
            if chapter is current and headings:
                side.append('<ol class="sections">' + "".join(
                    f'<li><a href="#{i}">{markup}</a></li>' for i, markup in headings) + "</ol>")
            side.append("</li>")
        side.append("</ol></details>")
    here = lambda name: ' aria-current="page"' if kind == name else ""
    side.append(f'<ul class="extra"><li><a href="glossary.html"{here("glossary")}>Glossary</a></li>'
                f'<li><a href="states.html"{here("states")}>The code, step by step</a></li>'
                '<li><a href="print.html">Print version</a></li></ul></nav>')
    full = html.escape(md.plain(title)) + (" | " + html.escape(TITLE) if kind != "cover" else "")
    return f"""<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="color-scheme" content="light dark">
<title>{full}</title>
<script>{HEAD_SCRIPT}</script>
<link rel="stylesheet" href="assets/book.css">
<script defer src="assets/book.js"></script>
</head>
<body class="{kind}">
<a class="skip" href="#top">Skip to the text</a>
<header class="bar">
<a class="home" href="index.html">{html.escape(TITLE)}</a>
<div class="tools">
<a class="contents" href="index.html#contents">Contents</a>
<button type="button" id="search-open" aria-keyshortcuts="/">Search <kbd>/</kbd></button>
<button type="button" id="theme"></button>
</div>
</header>
{"".join(side)}
<main id="top" tabindex="-1">
{body}
</main>
<dialog id="search" aria-label="Search the book">
<form method="dialog"><input type="search" id="search-text" placeholder="Search text and code" aria-label="Search text and code" autocomplete="off" spellcheck="false">
<button>Close</button></form>
<p id="search-state" role="status"></p>
<ol id="search-results"></ol>
</dialog>
</body>
</html>
"""


def chapter_page(book, rendered):
    chapter = rendered.chapter
    place = book.chapters.index(chapter)
    before = book.chapters[place - 1] if place else None
    after = book.chapters[place + 1] if place + 1 < len(book.chapters) else None
    number = f'<span class="number">{chapter.number}</span> ' if chapter.number else ""
    links = []
    if before:
        links.append(f'<a rel="prev" href="{before.page}"><span class="way">Previous</span> '
                     f"{chapter_label(before)}</a>")
    if after:
        links.append(f'<a rel="next" href="{after.page}"><span class="way">Next</span> {chapter_label(after)}</a>')
    body = (f'<article>\n<h1>{number}{chapter.title}</h1>\n{rendered.body}</article>\n'
            f'<nav class="turn" aria-label="Previous and next chapter">{"".join(links)}</nav>')
    title = f"{chapter.number} {chapter.title}" if chapter.number else chapter.title
    return page(book, title, body, chapter, rendered.renderer.headings, "chapter")


def cover_page(book):
    front = [p for p in book.parts if p.number is None]
    out = [f'<div class="title"><h1>{html.escape(TITLE)}</h1><p>{html.escape(SUBTITLE)}</p></div>',
           '<div id="contents">']
    for part in book.parts:
        picture = figure_html(book, part.figure, False, False) if part.figure in book.figures else ""
        rows = "".join(f'<li><a href="{c.page}">{chapter_label(c)}</a></li>' for c in part.chapters)
        kind = "part front" if part in front else "part"
        out.append(f'<section class="{kind}"><div class="words"><h2>{part_label(part)}</h2><ol>{rows}</ol></div>'
                   f"{picture}</section>")
    out.append("</div>")
    out.append('<p class="keys">Keys: <kbd>←</kbd> <kbd>→</kbd> turn the page, <kbd>/</kbd> searches, '
               "<kbd>c</kbd> comes back to these contents.</p>")
    return page(book, TITLE, "\n".join(out), kind="cover")


def glossary_html(book, entries, address):
    class Host:
        problem = staticmethod(lambda *_: None)
        link = staticmethod(lambda label, *_: label)
        inline_reference = staticmethod(lambda kind, target, line: html.escape(target))
        formula = staticmethod(lambda source, line, block: md.formula(source, line, block, lambda *_: None))

    inline = md.Inline(Host())
    out = ['<dl class="glossary">']
    for name, text, chapter, also in entries:
        text = re.sub(r"\*{1,2}([^*]+)\*{1,2}", r"\1", text)
        places = ", ".join(f'<a href="{address(c)}">{chapter_label(c)}</a>' for c in [chapter, *also])
        out.append(f'<div><dt>{md.typeset(name)}</dt><dd>{inline.render(text, 0)} '
                   f'<span class="places">{places}</span></dd></div>')
    return "\n".join(out) + "\n</dl>"


def states_page(book):
    out = ["<article><h1>The code, step by step</h1>",
           "<p>The listings in this book are cut from the source as it is now, so that they can never be out of date. "
           "The program has grown since the early chapters were written, and some listings contain things that are "
           "explained only later. Each finished step has a tag in the repository that brings back the code its chapters "
           "describe:</p>"]
    if not book.git.tags:
        out.append("<p>This copy was built without the repository’s history, so the tags cannot be listed.</p>")
    known = {name: (commit, date, subject) for name, commit, date, subject in book.git.tags}
    for part in book.parts:
        if part.number is None or not part.chapters:
            continue
        out.append(f'<section id="part-{part.number}"><h2>{part_label(part)}</h2>')
        if part.tag:
            commit, date, _ = known[part.tag]
            out.append(f"<p>Tag <code>{part.tag}</code>, commit <code>{commit}</code>, {date}.</p>"
                       f'<pre class="shell" tabindex="0" aria-label="Commands"><code><span class="cmd">git switch --detach '
                       f"{part.tag}\n</span></code></pre>")
        elif book.git.tags:
            out.append("<p>This step has no tag yet: it is still being built. The listings show its current state.</p>")
        out.append('<table class="states"><thead><tr><th scope="col">Chapter</th>'
                   '<th scope="col">Listings that differ from the tag</th></tr></thead><tbody>')
        for chapter in part.chapters:
            seen = {}
            for listing in chapter.listings:
                if listing.age:
                    name = listing.path.rsplit("/", 1)[-1] + (f", {listing.region}" if listing.region else "")
                    seen.setdefault(name, f'<a href="{chapter.page}#{listing.anchor}">{html.escape(name)}</a>')
            text = "; ".join(seen.values()) or ("none" if part.tag else "")
            out.append(f'<tr><td><a href="{chapter.page}">{chapter_label(chapter)}</a></td><td>{text}</td></tr>')
        out.append("</tbody></table></section>")
    out.append("<p>To see one file as it was, without switching: <code>git show &lt;tag&gt;:&lt;path&gt;</code>. "
               "<code>git switch main</code> returns to today’s code.</p></article>")
    return page(book, "The code, step by step", "\n".join(out), kind="states")


def print_page(book, rendered, entries, css):
    toc = []
    body = []
    by_part = {}
    for one in rendered:
        by_part.setdefault(id(one.chapter.part), []).append(one)
    for part in book.parts:
        rows = "".join(f'<li><a href="#{c.key}-top">{chapter_label(c)}</a></li>' for c in part.chapters)
        toc.append(f"<h2>{part_label(part)}</h2><ol>{rows}</ol>")
        for n, one in enumerate(by_part.get(id(part), [])):
            chapter = one.chapter
            number = f'<span class="number">{chapter.number}</span> ' if chapter.number else ""
            over = f'<p class="partname">{part_label(part)}</p>' if n == 0 and part.number is not None else ""
            body.append(f'<article id="{chapter.key}-top">{over}<h1>{number}{chapter.title}</h1>\n{one.body}</article>')
    answers = "".join(f'<section id="{one.host.given[0]}"><h2><a href="#{one.chapter.key}-top">{chapter_label(one.chapter)}</a></h2>\n'
                      f"{one.host.given[1]}</section>" for one in rendered if one.host.given)
    if answers:
        body.append(f'<article id="answers"><h1>Answers</h1>\n{answers}</article>')
    words = glossary_html(book, entries, lambda c: f"#{c.key}-top")
    return f"""<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>{html.escape(TITLE)}</title>
<style>{css}</style>
</head>
<body class="print">
<main>
<p class="hint">This is the whole book in one file. Print it, or save it as a PDF, from the browser’s print dialog. <a href="index.html">Back to the pages</a></p>
<div class="title"><h1>{html.escape(TITLE)}</h1><p>{html.escape(SUBTITLE)}</p></div>
<nav class="toc" aria-label="Contents"><h1>Contents</h1>{"".join(toc)}</nav>
{"".join(body)}
<article id="glossary"><h1>Glossary</h1>{words}</article>
</main>
</body>
</html>
"""


def search_index(rendered, entries):
    rows = []
    for one in rendered:
        chapter = one.chapter
        title = (chapter.number + " " if chapter.number else "") + md.plain(chapter.title)
        for heading, anchor, texts in one.renderer.sections:
            address = chapter.page + ("" if anchor == "top" else "#" + anchor)
            rows.append([address, title, heading, " ".join(texts), 0])
        for listing in chapter.listings:
            rows.append([f"{chapter.page}#{listing.anchor}", title, listing.path,
                         " ".join(listing.text.split()), 1])
    return "window.BOOK_INDEX=" + json.dumps(rows, ensure_ascii=False, separators=(",", ":")) + ";\n"


# ---- Checking the result ------------------------------------------------------------

class _Page(HTMLParser):
    VOID = {"meta", "link", "img", "input", "hr", "br", "wbr"}

    def __init__(self):
        super().__init__(convert_charrefs=True)
        self.ids, self.links, self.faults, self.stack = set(), [], [], []

    def handle_starttag(self, tag, attributes):
        named = dict(attributes)
        if "id" in named:
            if named["id"] in self.ids:
                self.faults.append(f"id '{named['id']}' twice")
            self.ids.add(named["id"])
        for key in ("href", "src"):
            if key in named:
                self.links.append(named[key])
        if tag == "img" and not named.get("alt"):
            self.faults.append("picture without a description")
        if tag not in self.VOID:
            self.stack.append(tag)

    def handle_endtag(self, tag):
        if tag in self.VOID:
            return
        if not self.stack or self.stack.pop() != tag:
            self.faults.append(f"unbalanced </{tag}>")


def check_pages(files):
    """Every link in the finished pages must lead somewhere."""
    faults = []
    pages = {}
    for name, content in files.items():
        if name.endswith(".html"):
            one = pages[name] = _Page()
            one.feed(content)
            one.close()
            faults += [f"{name}: {f}" for f in one.faults]
            if one.stack:
                faults.append(f"{name}: never closed: {one.stack}")
    for name, one in pages.items():
        for link in one.links:
            if re.match(r"(https?|data):", link):
                continue
            target, _, anchor = link.partition("#")
            target = target or name
            if target not in files:
                faults.append(f"{name}: link to '{link}', which does not exist")
            elif anchor and anchor not in pages[target].ids:
                faults.append(f"{name}: link to '{link}', but there is no such place")
    return faults


# ---- Putting it together --------------------------------------------------------------

def build(book_dir, repo_dir):
    """Returns (files, problems, warnings); files maps names to text or bytes."""
    book = Book(book_dir, repo_dir)
    rendered = [Rendered(book, chapter, False) for chapter in book.chapters]
    anchors = {one.chapter: one.anchors for one in rendered}
    for one in rendered:
        for goal, anchor, line in one.host.wanted_anchors:
            if anchor not in anchors[goal]:
                book.problem(one.chapter.path, line, f"link to '{goal.path}#{anchor}': no such section")
    if book.problems:
        return {}, book.problems, book.warnings

    entries = glossary(book)
    css = (HERE / "book.css").read_text(encoding="utf-8")
    script = (HERE / "book.js").read_text(encoding="utf-8")
    files = {"index.html": cover_page(book), "states.html": states_page(book)}
    for one in rendered:
        files[one.chapter.page] = chapter_page(book, one)
    files["glossary.html"] = page(
        book, "Glossary", "<article><h1>Glossary</h1>\n<p>Every term where it is first explained, in the words of that "
        "chapter.</p>\n" + glossary_html(book, entries, lambda c: c.page) + "</article>", kind="glossary")
    index = search_index(rendered, entries)

    fonts = {f.name: f.read_bytes() for f in sorted((HERE / "fonts").iterdir())}
    inlined = re.sub(r"url\(fonts/([\w.-]+)\)",
                     lambda m: "url(data:font/woff2;base64," + base64.b64encode(fonts[m.group(1)]).decode() + ")", css)
    files["print.html"] = print_page(book, [Rendered(book, c, True) for c in book.chapters], entries, inlined)
    files["assets/book.css"] = css
    files["assets/book.js"] = script
    files["assets/search-index.js"] = index
    for name, data in fonts.items():
        files["assets/fonts/" + name] = data
    for target, data in book.figures.items():
        name = "figures/" + posixpath.basename(target)
        if files.get(name, data) != data:
            book.problem(target, 0, "two figures have the same file name")
        files[name] = data
    return files, book.problems + check_pages(files), book.warnings


def write(files, out):
    """Replaces the contents of `out`, but only of a folder that is ours."""
    if out.exists() and any(out.iterdir()) and not (out / STAMP).is_file():
        raise SystemExit(f"build_book.py: '{out}' is not empty and was not written by this script; nothing changed")
    if out.exists():
        for entry in out.iterdir():
            shutil.rmtree(entry) if entry.is_dir() else entry.unlink()
    out.mkdir(parents=True, exist_ok=True)
    (out / STAMP).write_text("Written by tools/book/build_book.py, which empties this folder.\n", encoding="utf-8")
    for name, content in files.items():
        path = out / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(content if isinstance(content, bytes) else content.encode("utf-8"))


def main(arguments=None):
    for stream in (sys.stdout, sys.stderr):
        if hasattr(stream, "reconfigure"):
            stream.reconfigure(encoding="utf-8", errors="replace")
    root = HERE.parent.parent
    parser = argparse.ArgumentParser(description="Build the book from docs/book.")
    parser.add_argument("--book", type=Path, default=root / "docs" / "book", help="the sources (docs/book)")
    parser.add_argument("--repo", type=Path, default=root, help="where {{code:}} paths start (the repository)")
    parser.add_argument("--out", type=Path, default=root / "build" / "book", help="the result (build/book)")
    options = parser.parse_args(arguments)
    files, problems, warnings = build(options.book.resolve(), options.repo.resolve())
    for text in warnings:
        print("note: " + text)
    if problems:
        print(f"the book was not built, {plural(len(problems), 'problem')}:", file=sys.stderr)
        for text in problems:
            print("  " + text, file=sys.stderr)
        return 1
    write(files, options.out.resolve())
    chapters = sum(1 for name in files if name.endswith(".html")) - 4
    print(f"book ok: {plural(chapters, 'chapter')}, open {options.out.resolve() / 'index.html'}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
