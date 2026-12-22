# The book

Raw material for a book that teaches every technique in this renderer, from
the first triangle to real-time path tracing. It is written while the code
is written, so it describes what was actually built and what actually went
wrong, not a cleaned-up memory of it.

The format is plain Markdown plus three kinds of reference. A script of
our own, `tools/book/build_book.py`, turns it into pages.

## Building it

    scripts/book.ps1              # Windows; -Open shows the result
    python3 tools/book/build_book.py    # the same anywhere else

Python 3.9 or newer is all it needs: no packages, no network. The result
is `build/book/index.html`, which opens with a double click, and
`build/book/print.html`, the whole book in one file, from which the
browser prints or saves a PDF.

A reference that does not resolve, a missing figure, a broken link, a
code block that is never closed or a table row with too many cells stops
the build with a list of files and lines. The test `book_builds` builds
the book, `book_converter` tests the script on small and hostile examples.
Fonts and their licences: `tools/book/fonts/README.md`.

## Layout

- `toc.md` lists the chapters in reading order. The title must be the
  chapter's own. A `{{figure: ...}}` under a part's heading is the part's
  picture on the title page.
- `00-front` holds the foreword and the introduction. They teach no
  technique, so the sections below do not apply to them.
- `captions.md` has a caption and a description for every figure.
- One folder per roadmap step (`00-foundation`, `01-interactive-core`, ...),
  one numbered file per technique.
- `figures/` holds the pictures. Every figure is a screenshot made by the
  program; the chapter gives the command that produced it.
- A git tag per step (`step-0-foundation`, ...) marks the code state that
  step's chapters describe.

## Chapter sections

Every chapter has these, in this order (except in `00-front`):

| Section | What goes in |
|---------|--------------|
| Why | The problem, and what breaks or is missing without the technique |
| The idea | The technique in plain words, no code |
| The details | The parts that need care: maths, Vulkan rules, numbers |
| In our code | Where it lives, by reference to the real code |
| Checking it | Which test proves it, and how to look at it yourself |
| What went wrong | Mistakes really made while building it, and how they showed |
| Further reading | Specification sections, papers, articles |

## References instead of pasted code

Chapters never contain copies of our code. They point at it:

    {{code: src/base/presenter.cpp#frame}}      a named region of a file
    {{file: src/scenes/triangle/triangle.slang}} a whole file
    {{figure: figures/00-triangle.png}}          a picture under docs/book

A region is marked in the source by two comment lines:

    // book-begin: frame
    ...
    // book-end: frame

(`#` instead of `//` in CMake and PowerShell.) Region names use lowercase
letters, digits and dashes, and are unique within a file. Regions may
overlap.

The test `book_references` (`tests/book_check.cmake`) fails when a
reference does not resolve, when a chapter is missing from `toc.md`, or
when a chapter lacks one of the sections. Moving or renaming code therefore
means moving its markers in the same commit.

Each stands on a line of its own, with an empty line before and after.
Inside a sentence, `{{code:}}` and `{{file:}}` become a link, and the
listing follows the paragraph, folded.

## What the Markdown can do

Headings, paragraphs, lists, tables, quotes, `code`, **bold**, *italic*,
links to web pages and to other chapters (`[text](../folder/chapter.md)`,
also with `#section`). HTML is shown as text, never obeyed. A pipe inside a
table cell is written `\|`.

Lines indented by four spaces are commands, program output or formulas. A
block in which every line has an ` = ` or a sign such as · × √ is set as a
formula: single letters slanted, `x_clip` with a small "clip", lines
aligned at the equals signs. Fractions, sums and integrals can be written
in TeX, `$...$` in a line or between two lines `$$`; `book_math.py` lists
the commands it knows. A dollar sign that could be mistaken for one is
written `\$`.

**Bold** or *italic* on a new term in *Why*, *The idea* or *The details*
puts it into the glossary, with the sentence it stands in. So that sentence
should explain it. A word that is only stressed goes into the list
`NOT_TERMS` in `build_book.py`.

## Rules for writing

- Write the chapter in the same task as the code.
- When a mistake teaches something, add it to *What went wrong* in the same
  commit as the fix. A later session will not remember it.
- Explain the technique, not the file. The code reference shows the file.
- Give numbers: sizes, formats, limits, timings measured on this machine.
