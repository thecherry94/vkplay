"""Tests of the book converter:  python tools/book/test_book.py"""
import re
import sys
import tempfile
import time
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import book_diagram  # noqa: E402
import book_markdown as md  # noqa: E402
import book_math  # noqa: E402
import build_book  # noqa: E402
import make_diagrams  # noqa: E402
import renumber  # noqa: E402
from book_highlight import highlight  # noqa: E402

PNG = b"\x89PNG\r\n\x1a\n\0\0\0\rIHDR" + (64).to_bytes(4, "big") + (32).to_bytes(4, "big") + b"\x08\x02\0\0\0"
SECTIONS = "\n\n".join(f"## {s}\n\nText." for s in ("Why", "The idea"))
CODE = """#include <vector>
// book-begin: outer
    int a = 1;   // <b>not bold</b> & "quoted"
    // book-begin: inner
    if (a < 2) {
        a = 2;
    }
    // book-end: inner
// book-end: outer
"""


class Host:
    """Stands in for the book while single pieces of Markdown are tested."""

    def __init__(self):
        self.problems = []

    def problem(self, line, text):
        self.problems.append((line, text))

    def link(self, label, target, line):
        return f'<a href="{target}">{label}</a>'

    def inline_reference(self, kind, target, line):
        return f"[{kind} {target}]"

    def block_reference(self, kind, target, line):
        return f"[[{kind} {target}]]"

    def take_pending(self):
        return ""

    def formula(self, source, line, block):
        return md.formula(source, line, block, self.problem)


def convert(text):
    host = Host()
    return md.Renderer(host).chapter(text), host.problems


class Markdown(unittest.TestCase):
    def html(self, text):
        markup, problems = convert(text)
        self.assertEqual(problems, [])
        return markup

    def test_html_is_text(self):
        for text in ("<script>alert(1)</script>", "a <img src=x onerror=y> b", "**<b>**", "- <i>", "> <u>",
                     "| <s> |\n|---|\n| <s> |", "`<code>`", "    <pre>", "```\n</code></pre><script>\n```",
                     "# <h1>\n\n## <h2>", "x &lt; y & z"):
            markup = self.html(text)
            allowed = r"</?(?:p|strong|ul|li|blockquote|div|table|thead|tbody|tr|td|th|code|pre|h2|a)\b"
            for tag in re.findall(r"<[^>]*>", markup):
                self.assertRegex(tag, allowed, text)
            self.assertNotRegex(markup, r"<(script|img|b|u|s|i)\b")

    def test_entities_are_not_decoded(self):
        self.assertIn("&amp;lt;", self.html("&lt;"))

    def test_emphasis(self):
        self.assertIn("<strong>a <em>b</em> c</strong>", self.html("**a *b* c**"))
        self.assertIn("<em>two\nlines</em>", self.html("*two\nlines*"))
        self.assertIn("2 * 3 * 4", self.html("2 * 3 * 4"))
        self.assertIn("vk_layer_x and y_z", self.html("vk_layer_x and y_z"))
        self.assertIn("<code>**</code>", self.html("`**`"))
        self.assertIn("<strong>a <code>x**y</code></strong>", self.html("**a `x**y`**"))
        self.assertIn("*a*", self.html(r"\*a\*"))

    def test_code_spans(self):
        self.assertIn("<code>a`b</code>", self.html("``a`b``"))
        self.assertIn("<code>{{code: x}}</code>", self.html("`{{code: x}}`"))

    def test_quotes_and_units(self):
        self.assertIn("“a” isn’t ‘b’", self.html("\"a\" isn't 'b'"))
        self.assertIn("16.6\u00a0ms", self.html("16.6 ms"))
        self.assertIn("262\u00a0144 rays", self.html("262 144 rays"))
        self.assertIn('<code>"a"</code>', self.html('`"a"`').replace("&quot;", '"'))
        self.assertIn("10<sup>−11</sup>", self.html("10⁻¹¹"))

    def test_lists(self):
        markup = self.html("- a\n  b\n- c\n    - d\n\ntext\n\n3. x\n4. y")
        self.assertEqual(markup.count("<ul>"), 2)
        self.assertIn('<ol start="3">', markup)
        self.assertIn("<p>text</p>", markup)
        self.assertIn("<li>a\nb</li>", markup)
        markup = self.html("- a\n\n  second paragraph\n\n- b")
        self.assertEqual(markup.count("<li>"), 2)
        self.assertEqual(markup.count("<ul"), 1)

    def test_a_number_starting_a_line_is_not_a_list(self):
        self.assertNotIn("<ol", self.html("It happened in\n1984. Nobody saw it."))

    def test_tables(self):
        markup = self.html("| a | b |\n|:-:|---|\n| 1 |\n| x \\| y | `z` |\n\nafter")
        self.assertIn('<td class="center">x | y</td>', markup)
        self.assertEqual(markup.count("<td"), 4)
        self.assertIn("<p>after</p>", markup)

    def test_odd_tables_are_reported(self):
        self.assertIn("3 cells", convert("| a | b |\n|---|---|\n| 1 | 2 | 3 |")[1][0][1])
        self.assertEqual(convert("x\n\n| a | b |\n|---|\n| 1 | 2 |")[1][0][0], 3)

    def test_unclosed_things_are_reported_where_they_begin(self):
        for text, line in (("a\n\n```cpp\nint x;\n", 3), ("a `b", 1), ("a\nb **c", 2), ("$$\nx", 1),
                           ("a {{code: b", 1), ("{{cdoe: a#b}}", 1), ("{{code:a#b}}", 1)):
            problems = convert(text)[1]
            self.assertTrue(problems, text)
            self.assertEqual(problems[0][0], line, text)

    def test_unclosed_fence_keeps_its_text(self):
        self.assertIn("int x;", convert("```\nint x;\n## not a heading")[0])

    def test_shorter_fence_inside_a_longer_one(self):
        self.assertIn("```\nx\n```", self.html("````\n```\nx\n```\n````"))

    def test_formulas_by_eye(self):
        self.assertIn("<i>x</i><sub>clip</sub>", self.html("    x_clip = x · f / a"))
        self.assertIn('class="remark"', self.html("    w = −z      (a remark)"))
        self.assertIn('class="shell"', self.html("    build/debug/vkplay.exe --size 1x1"))
        self.assertIn('class="plain"', self.html("    int a = b;"))

    def test_tex(self):
        markup = self.html(r"The sum $\sum_{i=1}^n \frac{a_i}{2}$ costs $5 or $6.")
        self.assertIn("<mfrac><msub><mi>a</mi><mi>i</mi></msub><mn>2</mn></mfrac>", markup)
        self.assertIn("costs $5 or $6.", markup)
        self.assertIn("munderover", markup)
        for bad in (r"\frac{a}", r"\nonsense", "{a", "a}", "a^b^c", r"\left( a", "", r"\text{a", "{" * 500):
            with self.assertRaises(book_math.MathError, msg=bad):
                book_math.to_mathml(bad)
        self.assertNotIn("<b>", book_math.to_mathml(r"\text{<b>} <"))

    def test_hostile_sizes_end_quickly(self):
        start = time.perf_counter()
        for text in ("*" * 20000, "`" * 9999 + "x", "[" * 3000, "**a " * 2000, "> " * 3000 + "x", "- " * 3000 + "x",
                     "|" * 5000 + "\n" + "|-" * 5000 + "|", "_a" * 5000, "a `" * 2001, "$" * 5000):
            convert(text)
        self.assertLess(time.perf_counter() - start, 20)


class Highlighting(unittest.TestCase):
    def test_nothing_is_lost(self):
        import html
        samples = {
            "cpp": 'auto s = R"x(a\n)")x"; /* <i>\n */ #define A \'"\'\n"never closed\nint b = 0x1Fu;',
            "slang": "[shader(\"vertex\")]\nfloat4 main(uint id : SV_VertexID) : SV_Position { /* open",
            "cmake": 'set(A "${B};\n$<TARGET_FILE:x>") # c\n#[[ long\n ]] if(X)',
            "powershell": "param([switch]$A) # c\n@'\n$x\n'@\nif ($env:Path -eq \"a`\"b\") { }",
            "python": 'def f():\n    """doc\n    """\n    return \'a\' # c',
            "": "anything <at> all"}
        for language, text in samples.items():
            lines = highlight(text, language)
            self.assertEqual(len(lines), text.count("\n") + 1)
            self.assertEqual(html.unescape(re.sub(r"</?span[^>]*>", "", "\n".join(lines))), text, language)
            for line in lines:
                self.assertEqual(line.count("<span"), line.count("</span>"))


SVG = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 440 90">%s</svg>'


class Diagrams(unittest.TestCase):
    def test_shapes_and_text_pass(self):
        markup = book_diagram.to_markup(SVG % '<g class="view"><path class="line" d="M1 2 L3,-4e-1Z"/>'
                                        '<text x="1">a &lt; b</text></g><!-- a note -->', 'A "sketch"')
        self.assertIn('aria-label="A &quot;sketch&quot;"', markup)
        self.assertIn('<path class="line" d="M1 2 L3,-4e-1Z"></path><text x="1">a &lt; b</text>', markup)
        self.assertNotIn("note", markup)

    def test_everything_else_is_refused(self):
        for inside in ("<script>x</script>", "<style>x</style>", '<g id="a"/>', '<g onclick="x"/>', '<g style="x"/>',
                       '<image href="x.png"/>', "<foreignObject/>", '<a href="x"/>', '<g class="none"/>',
                       '<rect fill="red"/>', '<rect fill="url(#a)"/>', '<g transform="url(x:y)"/>', "<g>", "<svg/>",
                       '<use xmlns:l="http://www.w3.org/1999/xlink" l:href="#a"/>', "<g>" * 30 + "</g>" * 30):
            with self.assertRaises(book_diagram.DiagramError, msg=inside):
                book_diagram.to_markup(SVG % inside, "x")
        for whole in ("", "<p>x</p>", '<svg viewBox="0 0 440 9"/>', SVG.replace("440", "500") % "",
                      '<!DOCTYPE svg [<!ENTITY a "b">]>' + SVG % "&a;"):
            with self.assertRaises(book_diagram.DiagramError, msg=whole):
                book_diagram.to_markup(whole, "x")

    def test_computed_diagrams_are_up_to_date(self):
        """The committed drawings are what the formulas give today."""
        folder = Path(__file__).resolve().parents[2] / "docs/book/diagrams"
        for name, drawing in make_diagrams.all_diagrams().items():
            self.assertEqual((folder / name).read_text(encoding="utf-8"), drawing,
                             f"{name}: run tools/book/make_diagrams.py")


class WholeBook(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory(prefix="book_test_")
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.put("src/a.cpp", CODE)
        self.put("src/long.cpp", "\n".join(f"int v{n};" for n in range(200)))
        self.put("book/toc.md", "# Contents\n\n## Part 0 — One\n\n{{figure: figures/a.png}}\n\n"
                                "1. [First](00-x/01-a.md)\n2. [Second](00-x/02-b.md)\n")
        (self.root / "book/figures").mkdir()
        (self.root / "book/figures/a.png").write_bytes(PNG)
        self.put("book/captions.md", "| a.png | A *caption* | What it <shows> |\n")
        self.first("{{code: src/a.cpp#outer}}")
        self.put("book/00-x/02-b.md", f"# Second\n\n{SECTIONS}\n\n{{{{code: src/a.cpp#outer}}}}\n")

    def put(self, name, text):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8", newline="\n")

    def first(self, text):
        self.put("book/00-x/01-a.md", f"# First\n\n{SECTIONS}\n\n{text}\n")

    def build(self):
        return build_book.build(self.root / "book", self.root)

    def pages(self):
        files, problems, _ = self.build()
        self.assertEqual(problems, [])
        return files

    def refuse(self, text, *expected):
        self.first(text)
        files, problems, _ = self.build()
        self.assertTrue(problems, text)
        self.assertEqual(files, {})
        for fragment in expected:
            self.assertIn(fragment, "\n".join(problems))
        self.assertIn("00-x/01-a.md:11:", problems[0])

    def test_listing(self):
        page = self.pages()["00-x-01-a.html"]
        self.assertIn("lines 3 to 7", page)
        self.assertNotIn("book-begin", page)
        self.assertNotIn("<b>not", page)
        numbers = re.findall(r'data-n="(\d+)"', page)
        self.assertEqual(numbers, ["3", "5", "6", "7"])      # the marker on line 4 is gone, its number is not reused
        self.assertIn('data-n="6">    ', page)                # common indentation removed, the rest kept

    def test_repeated_listing_is_folded_and_points_back(self):
        page = self.pages()["00-x-02-b.html"]
        self.assertIn("figure class=\"code folded\"", page)
        self.assertRegex(page, r'shown in <a href="00-x-01-a\.html#code-a-cpp-outer">0\.1 First</a>')

    def test_long_file_is_folded(self):
        self.first("{{file: src/long.cpp}}")
        self.assertIn(f"Show the other {200 - build_book.FOLD_KEEP} lines", self.pages()["00-x-01-a.html"])

    def test_reference_inside_a_sentence(self):
        self.first("See {{code: src/a.cpp#inner}}, or do not.")
        page = self.pages()["00-x-01-a.html"]
        self.assertIn('See <a href="#code-a-cpp-inner"><code>src/a.cpp</code></a>, or', page)
        self.assertLess(page.index("or do not"), page.index('id="code-a-cpp-inner"'))

    def test_figure(self):
        self.first("{{figure: figures/a.png}}")
        files = self.pages()
        self.assertIn('width="64" height="32" alt="What it &lt;shows&gt;"', files["00-x-01-a.html"])
        self.assertEqual(files["figures/a.png"], PNG)
        self.assertIn("data:image/png;base64,", files["print.html"])

    def test_diagram(self):
        self.put("book/diagrams/d.svg", SVG % '<text x="1" y="9">w = 2</text>')
        self.refuse("{{diagram: diagrams/d.svg}}", "needs a caption")
        self.put("book/captions.md", "| diagrams/d.svg | A caption | What it <shows> |\n")
        self.first("{{diagram: diagrams/d.svg}}")
        files = self.pages()
        for name in ("00-x-01-a.html", "print.html"):
            self.assertIn('role="img" aria-label="What it &lt;shows&gt;"><text x="1" y="9">w = 2</text></svg>'
                          "<figcaption>A caption</figcaption>", files[name])
        self.refuse("{{diagram: diagrams/none.svg}}", "does not exist")
        self.refuse("{{diagram: src/a.cpp}}", "does not exist")
        self.refuse("In a line {{diagram: diagrams/d.svg}}", "line of its own")
        self.put("book/diagrams/d.svg", SVG % "<script/>")
        self.first("{{diagram: diagrams/d.svg}}")
        self.assertIn("<script> is not allowed", "\n".join(self.build()[1]))

    def test_print_file_stands_alone(self):
        text = self.pages()["print.html"]
        for link in re.findall(r'(?:src|href)="([^"]*)"|url\(([^)]*)\)', text):
            link = "".join(link)
            self.assertRegex(link, r"^(data:|#|https?:|index\.html$)")

    def test_links_between_chapters(self):
        self.first("[there](02-b.md), [idea](02-b.md#the-idea), [here](#why)")
        files = self.pages()
        self.assertIn('href="00-x-02-b.html#the-idea"', files["00-x-01-a.html"])
        self.assertIn('href="#ch-00-x-02-b-the-idea"', files["print.html"])

    def test_problems_stop_the_build(self):
        self.refuse("{{code: src/a.cpp#none}}", "0 marker lines")
        self.refuse("{{code: src/a.cpp}}", "path#region")
        self.refuse("{{code: src/none.cpp#x}}", "does not exist")
        self.refuse("{{file: ../secret.txt}}", "does not exist")
        self.refuse("{{figure: figures/none.png}}", "does not exist")
        self.refuse("[x](03-none.md)", "not a chapter")
        self.refuse("[x](02-b.md#nowhere)", "no such section")
        self.refuse("[x](javascript:alert(1))", "only http(s)")
        self.refuse("[x](../../src/a.cpp)", "{{file: path}}")
        self.refuse("```\nopen", "never closed")
        self.refuse("$\\bogus$", "not supported")

    def test_all_problems_are_listed(self):
        self.first("{{file: x}}\n\n[a](b.md)")
        self.assertEqual(len(self.build()[1]), 2)

    def test_toc_and_folder_must_agree(self):
        self.put("book/00-x/03-c.md", "# Third\n")
        self.assertIn("00-x/03-c.md: not listed in toc.md", self.build()[1])
        self.put("book/00-x/02-b.md", "# Other name\n")
        self.assertIn("is called 'Other name'", "\n".join(self.build()[1]))

    def test_a_part_may_have_a_letter(self):
        """A step of the program that fills two parts: 0 and 0b."""
        self.put("book/00b-y/01-c.md", f"# Third\n\n{SECTIONS}\n")
        toc = (self.root / "book/toc.md").read_text(encoding="utf-8")
        self.put("book/toc.md", toc + "\n## Part 0b — Two\n\n1. [Third](00b-y/01-c.md)\n")
        self.assertIn('<span class="number">0b.1</span> <span>Third</span>', self.pages()["index.html"])

    def test_file_numbers_are_places(self):
        toc = (self.root / "book/toc.md").read_text(encoding="utf-8")
        lines = toc.splitlines()
        self.put("book/toc.md", "\n".join([*lines[:-2], lines[-1], lines[-2]]) + "\n")
        self.first("[there](02-b.md#why)")
        problems = "\n".join(self.build()[1])
        self.assertIn("'00-x/02-b.md' is number 1", problems)
        self.assertIn("renumber.py", problems)

        renumber.renumber(self.root / "book")
        files, problems, _ = self.build()
        self.assertEqual(problems, [])
        self.assertIn('href="00-x-01-b.html#why"', files["00-x-02-a.html"])
        self.assertTrue((self.root / "book/toc.md").read_text(encoding="utf-8").endswith(
            "1. [Second](00-x/01-b.md)\n2. [First](00-x/02-a.md)\n"))

    def test_renumbering_moves_between_parts_and_mends_links(self):
        """The folder in toc.md counts, whatever the number. A link of old finds its chapter by its name."""
        self.first("[there](07-b.md#why), [itself](01-a.md), [page](https://example.org/09-b.md)")
        toc = (self.root / "book/toc.md").read_text(encoding="utf-8")
        self.put("book/toc.md", toc.replace("2. [Second](00-x/02-b.md)", "\n## Part 1 — Two\n\n5. [Second](01-y/02-b.md)"))
        renumber.renumber(self.root / "book")
        self.assertIn("[there](../01-y/01-b.md#why), [itself](01-a.md), [page](https://example.org/09-b.md)",
                      (self.root / "book/00-x/01-a.md").read_text(encoding="utf-8"))
        self.assertEqual(self.build()[1], [])
        before = {p: p.read_bytes() for p in self.root.rglob("*.md")}
        renumber.renumber(self.root / "book")
        self.assertEqual(before, {p: p.read_bytes() for p in self.root.rglob("*.md")})

    def test_renumbering_refuses_what_it_cannot_know(self):
        self.put("book/01-y/01-b.md", "# Third\n")
        with self.assertRaisesRegex(SystemExit, "same name"):
            renumber.renumber(self.root / "book")
        (self.root / "book/01-y/01-b.md").unlink()
        self.put("book/toc.md", "## Part 0 — One\n\n1. [First](00-x/01-a.md)\n2. [None](00-x/02-none.md)\n")
        with self.assertRaisesRegex(SystemExit, "no chapter"):
            renumber.renumber(self.root / "book")
        self.assertTrue((self.root / "book/00-x/02-b.md").is_file())

    TASKS = ("## Try it yourself\n\n**1. What is wrong?** Run\n\n    vkplay --set break=1\n\nand look.\n\n**2. Count.** How many?\n\n"
             "### Answers\n\n**1.** The *sign* is gone.\n\n**2.** Seven.\n\n## Further reading\n\nA book.")

    def test_answers_are_folded_on_the_page_and_at_the_end_in_print(self):
        self.first(self.TASKS)
        files = self.pages()
        page = files["00-x-01-a.html"]
        answers = re.search(r'<details class="answers" id="answers"><summary>Answers</summary>(.*?)</details>', page, re.S)
        self.assertIn("The <em>sign</em> is gone.", answers[1])
        self.assertNotIn("What is wrong?", answers[1])
        self.assertNotIn("A book.", answers[1])
        self.assertIn('id="try-it-yourself"', page)
        whole = files["print.html"]
        chapter, end = whole.split('<article id="answers">')
        self.assertNotIn("sign", chapter)
        self.assertIn('<a href="#ch-00-x-01-a-answers">', chapter)
        self.assertIn('id="ch-00-x-01-a-answers"', end)
        self.assertIn("The <em>sign</em> is gone.", end)
        self.assertLess(end.index("Seven."), end.index('<article id="glossary">'))

    def test_a_book_without_tasks_has_no_page_of_answers(self):
        self.assertNotIn('id="answers"', self.pages()["print.html"])

    def test_every_task_has_its_answer(self):
        for wrong, told in ((self.TASKS.replace("### Answers", "Answers:"), "has no '### Answers'"),
                            (self.TASKS.replace("**2.** Seven.", "Seven."), "tasks 1, 2 and answers 1"),
                            (self.TASKS.replace("**2. Count.**", "**3. Count.**"), "tasks 1, 3 and answers 1, 2"),
                            (self.TASKS.replace("**1. What is wrong?** ", "").replace("**2. Count.** ", ""), "no tasks")):
            self.first(wrong)
            self.assertIn(told, "\n".join(self.build()[1]))

    def test_search_index_is_a_script_and_complete(self):
        import json
        self.first("A rare word: xylophone </script>.")
        script = self.pages()["assets/search-index.js"]
        rows = json.loads(script[len("window.BOOK_INDEX="):].rstrip().rstrip(";"))
        self.assertTrue(any("xylophone" in r[3] and r[1] == "0.1 First" for r in rows))
        self.assertTrue(any(r[4] and "int a = 1;" in r[3] for r in rows))

    def test_glossary(self):
        self.first("Text.\n\n## The details\n\nBefore. A **fence** lets the CPU wait. After.\n\n**A run-in head.** More.\n\n"
                   "### Below\n\nA **semaphore** orders work.")
        page = self.pages()["glossary.html"]
        self.assertIn("<dt>Fence</dt><dd>A fence lets the CPU wait. ", page)
        self.assertNotIn("run-in", page)
        self.assertIn("<dt>Semaphore</dt>", page)

    def test_foreign_folder_is_left_alone(self):
        self.put("out/precious.txt", "keep me")
        with self.assertRaises(SystemExit):
            build_book.write({"index.html": "x"}, self.root / "out")
        self.assertTrue((self.root / "out/precious.txt").is_file())
        build_book.write({"index.html": "x", "old.html": "x"}, self.root / "new")
        build_book.write({"index.html": "y"}, self.root / "new")
        self.assertFalse((self.root / "new/old.html").exists())


if __name__ == "__main__":
    unittest.main()
