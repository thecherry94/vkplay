"""The Markdown used in docs/book, to HTML.

Not all of Markdown: the parts the chapters use (headings, paragraphs,
lists, tables, quotes, indented and fenced code, emphasis, code spans, links)
plus our references {{code:}}, {{file:}}, {{figure:}}, {{diagram:}} and
$formulas$.

Two promises:
- Text never becomes markup. HTML in a chapter is shown, not obeyed.
- What cannot be understood is reported with its line number. It never
  disappears silently and never swallows the rest of the chapter.
"""
import html
import re

import book_math
from book_highlight import highlight

REFERENCE = re.compile(r"\{\{(code|file|figure|diagram): ([^{}\n]+)\}\}")
_ITEM = re.compile(r"^( {0,3})([-*+]|\d{1,9}[.)])( +|$)")
_HEADING = re.compile(r"^ {0,3}(#{1,6})(?:[ \t]+(.*?))?(?:[ \t]+#+)?[ \t]*$")
_FENCE = re.compile(r"^( {0,3})(`{3,}|~{3,})[ \t]*([^`]*)$")
_RULE = re.compile(r"^ {0,3}(?:(?:\*[ \t]*){3,}|(?:-[ \t]*){3,}|(?:_[ \t]*){3,})$")
_DELIMITER_ROW = re.compile(r"^ {0,3}\|?[ \t]*:?-+:?[ \t]*(?:\|[ \t]*:?-+:?[ \t]*)*\|?[ \t]*$")
_COMMAND = re.compile(r"^(?:build/|scripts/|cmake |echo |python3? |git |ctest|powershell|pwsh |check_\w+ |\./|\$ )")
_MATH_SIGNS = re.compile(r"[·×−√∑∫≈≤≥]| = ")
_MAX_DEPTH = 20
_TICKS = re.compile(r"`+")
_MARKS = re.compile(r"\*+|_+")


# ---- Blocks -----------------------------------------------------------------

def _split_row(line):
    """Cells of a table row. A pipe inside a cell is written \\| (as on GitHub)."""
    line = line.strip()
    if line.startswith("|"):
        line = line[1:]
    if line.endswith("|") and not line.endswith("\\|"):
        line = line[:-1]
    return [c.strip().replace("\\|", "|") for c in re.split(r"(?<!\\)\|", line)]


def _starts_block(line):
    """Whether this line ends a paragraph above it without a blank line."""
    if _HEADING.match(line) or _FENCE.match(line) or _RULE.match(line) or re.match(r"^ {0,3}>", line):
        return True
    item = _ITEM.match(line)
    return bool(item and item.group(3) and line[item.end():].strip() and
                (item.group(2) in "-*+" or item.group(2)[:-1] == "1"))


def _indent(line):
    return len(line) - len(line.lstrip(" "))


def parse_blocks(lines, problem, depth=0):
    """`lines` is a list of (number, text). Returns blocks as tuples (kind, line, ...)."""
    if depth > _MAX_DEPTH:
        problem(lines[0][0], "lists or quotes nested too deeply")
        return [("paragraph", lines[0][0], "\n".join(t for _, t in lines))]
    blocks = []
    i = 0
    while i < len(lines):
        number, line = lines[i]
        if not line.strip():
            i += 1
            continue

        if _indent(line) >= 4:                                      # indented code
            body = []
            while i < len(lines) and (not lines[i][1].strip() or _indent(lines[i][1]) >= 4):
                body.append(lines[i][1][4:])
                i += 1
            while body and not body[-1].strip():
                body.pop()
            blocks.append(("code", number, "\n".join(body), None))
            continue

        fence = _FENCE.match(line)
        if fence:
            mark, info = fence.group(2), fence.group(3).strip()
            body = []
            i += 1
            closed = False
            while i < len(lines):
                text = lines[i][1]
                if re.match(r"^ {0,3}" + re.escape(mark[0]) + "{%d,}[ \t]*$" % len(mark), text):
                    closed = True
                    i += 1
                    break
                body.append(text[min(_indent(text), len(fence.group(1))):])
                i += 1
            if not closed:
                problem(number, f"code block opened with {mark} is never closed")
            blocks.append(("code", number, "\n".join(body), info))
            continue

        heading = _HEADING.match(line)
        if heading:
            blocks.append(("heading", number, len(heading.group(1)), heading.group(2) or ""))
            i += 1
            continue

        if _RULE.match(line):
            blocks.append(("rule", number))
            i += 1
            continue

        if re.match(r"^ {0,3}>", line):
            inner = []
            while i < len(lines) and re.match(r"^ {0,3}>", lines[i][1]):
                inner.append((lines[i][0], re.sub(r"^ {0,3}> ?", "", lines[i][1])))
                i += 1
            blocks.append(("quote", number, parse_blocks(inner, problem, depth + 1)))
            continue

        if line.strip() == "$$":
            body = []
            i += 1
            while i < len(lines) and lines[i][1].strip() != "$$":
                body.append(lines[i][1])
                i += 1
            if i == len(lines):
                problem(number, "formula opened with $$ is never closed")
            i += 1
            blocks.append(("math", number, "\n".join(body)))
            continue

        if _ITEM.match(line):
            i, block = _parse_list(lines, i, problem, depth)
            blocks.append(block)
            continue

        if "|" in line and i + 1 < len(lines) and "|" in lines[i + 1][1] and _DELIMITER_ROW.match(lines[i + 1][1]):
            i, block = _parse_table(lines, i, problem)
            blocks.append(block)
            continue

        body = [line.strip()]
        i += 1
        while i < len(lines) and lines[i][1].strip() and not _starts_block(lines[i][1]):
            body.append(lines[i][1].strip())
            i += 1
        blocks.append(("paragraph", number, "\n".join(body)))
    return blocks


def _parse_list(lines, i, problem, depth):
    number, first = lines[i]
    marker = _ITEM.match(first).group(2)
    ordered = marker not in "-*+"
    items = []
    loose = False
    while i < len(lines):
        item = _ITEM.match(lines[i][1])
        if not item or _RULE.match(lines[i][1]):
            break
        mark = item.group(2)
        if (mark not in "-*+") != ordered or mark[-1] != marker[-1]:
            break
        spaces = len(item.group(3))
        width = len(item.group(1)) + len(mark) + (spaces if 1 <= spaces <= 4 else 1)
        inner = [(lines[i][0], lines[i][1][width:])]
        i += 1
        blank = False
        while i < len(lines):
            text = lines[i][1]
            if not text.strip():
                blank = True
                inner.append((lines[i][0], ""))
            elif _indent(text) >= width:
                loose = loose or blank
                blank = False
                inner.append((lines[i][0], text[width:]))
            elif not blank and not _ITEM.match(text) and not _starts_block(text):
                inner.append((lines[i][0], text.strip()))           # lazy continuation
            else:
                break
            i += 1
        if blank and i < len(lines) and _ITEM.match(lines[i][1]):
            following = _ITEM.match(lines[i][1]).group(2)
            if (following not in "-*+") == ordered and following[-1] == marker[-1]:
                loose = True
        items.append(parse_blocks(inner, problem, depth + 1))
    start = int(marker[:-1]) if ordered else None
    return i, ("list", number, start, loose, items)


def _parse_table(lines, i, problem):
    number, header_line = lines[i]
    header = _split_row(header_line)
    delimiter = _split_row(lines[i + 1][1])
    if len(header) != len(delimiter):
        problem(number, f"table head has {len(header)} cells, the line below it {len(delimiter)}")
    align = []
    for cell in delimiter:
        align.append("center" if cell.startswith(":") and cell.endswith(":") else
                     "right" if cell.endswith(":") else "")
    columns = len(header)
    align = (align + [""] * columns)[:columns]
    rows = []
    i += 2
    while i < len(lines) and lines[i][1].strip() and "|" in lines[i][1]:
        row = _split_row(lines[i][1])
        if len(row) > columns:
            problem(lines[i][0], f"table row has {len(row)} cells, the head has {columns}"
                                 " (write \\| for a pipe inside a cell)")
        rows.append((lines[i][0], (row + [""] * columns)[:columns]))
        i += 1
    return i, ("table", number, header, align, rows)


# ---- Inline text -------------------------------------------------------------

_SUPER = {**dict(zip("⁰¹²³⁴⁵⁶⁷⁸⁹", "0123456789")), "⁻": "−", "⁺": "+", "ⁿ": "n"}
_SUB = {**dict(zip("₀₁₂₃₄₅₆₇₈₉", "0123456789")), "₋": "−", "₊": "+"}
_SUPER_RUN = re.compile("[" + "".join(_SUPER) + "]+")
_SUB_RUN = re.compile("[" + "".join(_SUB) + "]+")
_UNIT = re.compile(r"(?<=\d) (?=(?:[kµmn]?m|m?s|µs|[KMG]i?B|[kMG]?Hz|m/s|bits?|bytes?|degrees?|%|°)(?![\w]))")


def _scripts(escaped):
    escaped = _SUPER_RUN.sub(lambda m: "<sup>" + "".join(_SUPER[c] for c in m.group()) + "</sup>", escaped)
    return _SUB_RUN.sub(lambda m: "<sub>" + "".join(_SUB[c] for c in m.group()) + "</sub>", escaped)


def typeset(text, before=""):
    """Plain text to HTML with real quotation marks and unbreakable units."""
    out = []
    previous = before[-1:]
    for c in text:
        opening = not previous or previous.isspace() or previous in "([{—–-/“‘"
        if c == '"':
            c = "“" if opening else "”"
        elif c == "'":
            c = "‘" if opening else "’"
        out.append(c)
        previous = c
    text = _UNIT.sub("\u00a0", "".join(out))
    text = re.sub(r"(?<=\d) × (?=\d)", "\u00a0×\u00a0", text)
    text = re.sub(r"(?<=\d) (?=\d{3}(?!\d))", "\u00a0", text)      # 262 144
    return _scripts(html.escape(text, quote=False))


def plain(markup):
    """The readable text of a piece of our own HTML."""
    return " ".join(html.unescape(re.sub(r"<[^>]*>", "", markup)).split())


class Inline:
    """Converts running text. `host` resolves links and references."""

    def __init__(self, host):
        self.host = host

    def render(self, text, line, depth=0):
        out = []
        buffer = ""
        before = ""
        i = 0

        def flush():
            nonlocal buffer, before
            if buffer:
                out.append(typeset(buffer, before))
                before = buffer
                buffer = ""

        def emit(markup, last="x"):
            nonlocal before
            flush()
            out.append(markup)
            before = last

        def here():
            return line + text.count("\n", 0, i)

        while i < len(text):
            c = text[i]
            if c == "\\" and i + 1 < len(text) and text[i + 1] in "\\`*_{}[]()#+-.!|<>$~\"'":
                buffer += text[i + 1]
                i += 2
                continue
            if c == "`":
                run = _TICKS.match(text, i).group()
                end = re.compile(r"(?<!`)" + run + r"(?!`)").search(text, i + len(run))
                if not end:
                    self.host.problem(here(), f"{run} is never closed")
                    buffer += run
                    i += len(run)
                    continue
                code = text[i + len(run):end.start()].replace("\n", " ")
                if code.startswith(" ") and code.endswith(" ") and code.strip():
                    code = code[1:-1]
                emit(f"<code>{html.escape(code)}</code>")
                i = end.end()
                continue
            if text.startswith("{{", i):
                reference = REFERENCE.match(text, i)
                if not reference:
                    stray = text[i:].split("\n", 1)[0]
                    self.host.problem(here(), f"'{stray}' is not a reference (expected {{{{code: path#region}}}}, "
                                              "{{file: path}}, {{figure: path}} or {{diagram: path}})")
                    buffer += "{{"
                    i += 2
                    continue
                emit(self.host.inline_reference(reference.group(1), reference.group(2).strip(), here()))
                i = reference.end()
                continue
            if c == "$" and i + 1 < len(text) and not text[i + 1].isspace():
                end = re.compile(r"(?<![\s\\])\$(?!\d)").search(text, i + 2)
                if end:
                    emit(self.host.formula(text[i + 1:end.start()], here(), False))
                    i = end.end()
                    continue
            if c == "<":
                auto = re.compile(r"<(https?://[^\s<>]+)>").match(text, i)
                if auto:
                    shown = re.sub(r"([/.?=&_-])", "\\1\x00", re.sub(r"^https?://", "", auto.group(1)).rstrip("/"))
                    shown = html.escape(shown).replace("\x00", "<wbr>")
                    emit(f'<a class="outside" href="{html.escape(auto.group(1))}">{shown}</a>')
                    i = auto.end()
                    continue
            if c == "[" or text.startswith("![", i):
                picture = c == "!"
                link = self._link(text, i + picture)
                if link:
                    label, target, end = link
                    if picture:
                        self.host.problem(here(), "pictures are written {{figure: figures/name.png}}")
                    if depth > _MAX_DEPTH:
                        self.host.problem(here(), "nested too deeply")
                        return html.escape(text)
                    emit(self.host.link(self.render(label, here(), depth + 1), target, here()))
                    i = end
                    continue
            if c in "*_":
                strong = text.startswith(c * 2, i)
                mark = c * (2 if strong else 1)
                end = self._emphasis_end(text, i, mark)
                if end and depth <= _MAX_DEPTH:
                    tag = "strong" if strong else "em"
                    inner = self.render(text[i + len(mark):end], here(), depth + 1)
                    emit(f"<{tag}>{inner}</{tag}>", text[end - 1])
                    i = end + len(mark)
                    continue
                if strong and c == "*" and i + 2 < len(text) and text[i + 2].isalnum() and \
                        (i == 0 or not text[i - 1].isalnum()):
                    self.host.problem(here(), "** is never closed")
                buffer += mark
                i += len(mark)
                continue
            buffer += c
            i += 1
        flush()
        return "".join(out)

    @staticmethod
    def _link(text, i):
        level = 0
        j = i
        while j < len(text):
            if text[j] == "\\":
                j += 1
            elif text[j] == "[":
                level += 1
            elif text[j] == "]":
                level -= 1
                if level == 0:
                    break
            j += 1
        target = re.compile(r"\(\s*<?([^\s()<>]*(?:\([^\s()<>]*\)[^\s()<>]*)*)>?\s*\)").match(text, j + 1)
        if j >= len(text) or not target:
            return None
        return text[i + 1:j], target.group(1), target.end()

    @staticmethod
    def _emphasis_end(text, i, mark):
        after = i + len(mark)
        if after >= len(text) or text[after].isspace():
            return None
        if mark[0] == "_" and i and text[i - 1].isalnum():
            return None
        j = after
        while j < len(text):
            if text[j] == "\\":
                j += 2
                continue
            if text[j] == "`":                                      # skip code spans
                run = _TICKS.match(text, j).group()
                end = re.compile(r"(?<!`)" + run + r"(?!`)").search(text, j + len(run))
                j = end.end() if end else j + len(run)
                continue
            if text[j] == mark[0]:
                run = _MARKS.match(text, j).end() - j
                closes = not text[j - 1].isspace() and j > after
                if mark[0] == "_" and j + run < len(text) and text[j + run].isalnum():
                    closes = False
                if closes and (run == len(mark) or run == 3):
                    return j + (run - len(mark) if run == 3 and len(mark) == 2 else 0)
                j += run
                continue
            j += 1
        return None


# ---- Plain formulas ----------------------------------------------------------

def looks_like_formula(text):
    lines = [l for l in text.split("\n") if l.strip()]
    if any(_COMMAND.match(l) for l in lines) or re.search(r"[;{}`]|::|//|--", text):
        return False
    return bool(lines) and all(_MATH_SIGNS.search(l) for l in lines)


def _formula_part(text):
    """Single letters are variables and slanted; words and functions are not."""
    out = []
    for piece in re.split(r"([^\W\d]+(?:_\w+)?)", text):
        word = re.fullmatch(r"([^\W\d]+?)(?:_(\w+))?", piece)
        if not word:
            out.append(_scripts(html.escape(piece, quote=False)))
            continue
        name, below = word.groups()
        name = f"<i>{name}</i>" if len(name) == 1 else name
        out.append(name + (f"<sub>{below}</sub>" if below else ""))
    return "".join(out)


def formula_block(text):
    """An indented formula: aligned at the equals signs, remarks to the right."""
    rows = []
    for line in text.split("\n"):
        if not line.strip():
            continue
        body, remark = (re.split(r" {3,}(?=\()", line.strip(), maxsplit=1) + [""])[:2]
        left, equals, right = body.partition(" = ")
        if not equals:
            left, right = "", left
        rows.append(f'<span class="row"><span class="lhs">{_formula_part(re.sub(" +", " ", left.strip()))}</span>'
                    f'<span class="eq">{" = " if equals else ""}</span>'
                    f'<span class="rhs">{_formula_part(re.sub(" +", " ", right.strip()))}</span>'
                    f'<span class="remark"> {typeset(remark)}</span></span>\n')
    return '<div class="formula" tabindex="0" role="group" aria-label="Formula">' + "".join(rows) + "</div>\n"


# ---- Whole chapters ------------------------------------------------------------

TASKS = "Try it yourself"        # the one section whose end is folded


def slug(text):
    words = re.sub(r"[^\w]+", "-", text.lower()).strip("-")
    return words or "section"


class Renderer:
    """Blocks to HTML. `host` provides problem(), link(), inline_reference(),
    block_reference(), take_pending(), formula() and answers()."""

    def __init__(self, host, prefix=""):
        self.host = host
        self.inline = Inline(host)
        self.prefix = prefix
        self.used = {}
        self.title = None
        self.headings = []       # (id, html) of the second-level headings
        self.sections = []       # [heading text, id, [plain text]] for the search

    def anchor(self, text):
        name = slug(text)
        self.used[name] = self.used.get(name, 0) + 1
        if self.used[name] > 1:
            name += f"-{self.used[name]}"
        return self.prefix + name

    def chapter(self, source):
        source = source.lstrip("\ufeff").replace("\r\n", "\n").replace("\t", "    ").replace("\x00", "\ufffd")
        lines = list(enumerate(source.split("\n"), 1))
        out, rest = [], parse_blocks(lines, self.host.problem)
        while rest:
            end = next((i for i, b in enumerate(rest[1:], 1) if b[0] == "heading" and b[2] <= 2), len(rest))
            section, rest = rest[:end], rest[end:]
            tasks = section[0][0] == "heading" and section[0][3] == TASKS
            out.append(self.tasks(section) if tasks else self.blocks(section))
        return "".join(out)

    def tasks(self, section):
        """The section with things to try. Its answers are put where nobody reads them by accident."""
        line = section[0][1]
        cut = next((i for i, b in enumerate(section) if b[0] == "heading" and b[3] == "Answers"), None)
        if cut is None:
            self.host.problem(line, f"'{TASKS}' has no '### Answers'")
            return self.blocks(section)
        numbers = [[m[1] for b in part if b[0] == "paragraph" for m in [re.match(r"\*\*(\d+)\.", b[2])] if m]
                   for part in (section[:cut], section[cut:])]
        if not numbers[0]:
            self.host.problem(line, f"'{TASKS}' has no tasks (paragraphs that begin with **1. ...**)")
        elif numbers[0] != numbers[1] or numbers[0] != [str(n + 1) for n in range(len(numbers[0]))]:
            self.host.problem(line, f"'{TASKS}' has tasks {', '.join(numbers[0])} and answers {', '.join(numbers[1]) or 'none'}")
        asked = self.blocks(section[:cut])
        name = self.anchor("Answers")
        self.sections.append(["Answers", name, []])
        return asked + self.host.answers(name, self.blocks(section[cut + 1:]))

    def note(self, markup):
        if self.sections:
            self.sections[-1][2].append(plain(markup))

    def blocks(self, blocks):
        return "".join(self.block(b) for b in blocks)

    def block(self, block):
        kind, line = block[0], block[1]
        if kind == "heading":
            markup = self.inline.render(block[3], line)
            if block[2] == 1:
                if self.title is not None:
                    self.host.problem(line, "a chapter has exactly one '# ' heading")
                self.title = markup
                self.sections.append(["", self.prefix + "top", []])
                return ""
            name = self.anchor(plain(markup))
            level = min(block[2], 6)
            if level == 2:
                self.headings.append((name, markup))
            self.sections.append([plain(markup), name, []])
            return f'<h{level} id="{name}"><a class="self" href="#{name}">{markup}</a></h{level}>\n'
        if kind == "paragraph":
            return self.paragraph(block[2], line)
        if kind == "code":
            return self.code(block[2], block[3], line)
        if kind == "math":
            return f'<div class="math" tabindex="0">{self.host.formula(block[2], line, True)}</div>\n'
        if kind == "rule":
            return "<hr>\n"
        if kind == "quote":
            return f"<blockquote>\n{self.blocks(block[2])}</blockquote>\n"
        if kind == "list":
            return self.list(block)
        return self.table(block)

    def paragraph(self, text, line):
        # References that stand alone become listings and figures.
        parts = text.split("\n")
        if all(REFERENCE.fullmatch(p) for p in parts):
            return "".join(self.host.block_reference(m.group(1), m.group(2).strip(), line + n)
                           for n, m in enumerate(REFERENCE.fullmatch(p) for p in parts))
        markup = self.inline.render(text, line)
        self.note(markup)
        # A paragraph that opens with a bold sentence has a run-in heading.
        kind = ' class="runin"' if re.match(r"<strong>(?:(?!</strong>).)*[.:?!]</strong>|"
                                            r"<strong>(?:(?!</strong>).)*</strong>[,.:]", markup) else ""
        return f"<p{kind}>{markup}</p>\n" + self.host.take_pending()

    def code(self, text, info, line):
        words = (info or "").split()
        language = words[0].lower() if words else ""
        if language == "math" or info is None and looks_like_formula(text):
            self.note(html.escape(text))
            return formula_block(text)
        self.note(html.escape(text))
        shell = info is None and any(_COMMAND.match(l) for l in text.split("\n"))
        if shell:
            rows = []
            for row in text.split("\n"):
                body, hash_, remark = row.partition("   #")
                row = html.escape(body) + (f'<span class="c">{html.escape(hash_ + remark)}</span>' if hash_ else "")
                rows.append(f'<span class="cmd">{row}\n</span>')
            return f'<pre class="shell" tabindex="0" aria-label="Commands"><code>{"".join(rows)}</code></pre>\n'
        return ('<pre class="plain" tabindex="0" aria-label="Example"><code>' + "\n".join(highlight(text, language)) +
                "</code></pre>\n")

    def list(self, block):
        _, _, start, loose, items = block
        tag = "ul" if start is None else "ol"
        first = f' start="{start}"' if start not in (None, 1) else ""
        out = [f"<{tag}{first}{' class=loose' if loose else ''}>\n"]
        for item in items:
            pieces = []
            for inner in item:
                markup = self.block(inner)
                if inner[0] == "paragraph" and not loose:
                    markup = re.sub(r"^<p(?: class=\"runin\")?>(.*?)</p>\n", r"\1", markup, count=1, flags=re.S)
                pieces.append(markup)
            out.append("<li>" + "".join(pieces) + "</li>\n")
        out.append(f"</{tag}>\n")
        return "".join(out)

    def table(self, block):
        _, line, header, align, rows = block
        # Columns of numbers read best against the right edge.
        for n in range(len(header)):
            cells = [r[n] for _, r in rows if r[n]]
            if not align[n] and cells and all(re.match(r"^[−\d][\d .,×]*(?:%|[µm]?m|ms|MiB|°)?$", c) for c in cells):
                align[n] = "right"

        def cell(tag, text, n, number):
            style = f' class="{align[n]}"' if align[n] else ""
            scope = ' scope="col"' if tag == "th" and text else ""
            tag = "td" if tag == "th" and not text else tag
            return f"<{tag}{scope}{style}>{self.inline.render(text, number)}</{tag}>"

        out = ['<div class="table" tabindex="0" role="group" aria-label="Table"><table>\n<thead><tr>']
        out += [cell("th", text, n, line) for n, text in enumerate(header)]
        out.append("</tr></thead>\n<tbody>\n")
        for number, row in rows:
            out.append("<tr>" + "".join(cell("td", text, n, number) for n, text in enumerate(row)) + "</tr>\n")
        out.append("</tbody></table></div>\n")
        markup = "".join(out)
        self.note(markup.replace("</t", " </t"))
        return markup + self.host.take_pending()


def formula(source, line, block, problem):
    try:
        return book_math.to_mathml(source, block)
    except book_math.MathError as error:
        problem(line, f"formula '{source.strip()}': {error}")
        return f"<code>{html.escape(source)}</code>"
