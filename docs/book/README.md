# The book

Raw material for a book that teaches every technique in this renderer, from
the first triangle to real-time path tracing. It is written while the code
is written, so it describes what was actually built and what actually went
wrong, not a cleaned-up memory of it.

The format is plain Markdown plus four kinds of reference. A script of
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
- A chapter's file has the number of its place in its part; the build
  checks it. A new chapter in the middle: put its line where it belongs, with
  any number, and run `python3 tools/book/renumber.py`. It renames the
  files after it, and the links between chapters follow. Do the same after merging a
  branch that still knows old numbers.
- Because these numbers change, everything outside `docs/book` names a
  chapter by its title: (book, "Wind over land").
- `00-front` holds the foreword and the introduction. They teach no
  technique, so the sections below do not apply to them.
- `captions.md` has a caption and a description for every figure and every
  diagram.
- One folder per roadmap step (`00-foundation`, `01-interactive-core`, ...),
  one numbered file per technique. Step 5 has two, `05-real-time` and
  `05b-air-fire-water-glass`, which are parts 5 and 5b.
- `figures/` holds the pictures. Every figure is a screenshot made by the
  program; the chapter gives the command that produced it.
- `diagrams/` holds drawings, the one exception to that rule: for what no
  screenshot can show, such as an order in time, a coordinate system or a
  curve. See *Diagrams* below.
- A git tag per step (`step-0-foundation`, ...) marks the code state that
  step's chapters describe.

## Chapter sections

Every chapter has these, in this order (except in `00-front`), and all but the
tasks are required:

| Section | What goes in |
|---------|--------------|
| Why | The problem, and what breaks or is missing without the technique |
| The idea | The technique in plain words, no code |
| The details | The parts that need care: maths, Vulkan rules, numbers |
| In our code | Where it lives, by reference to the real code |
| Checking it | Which test proves it, and how to look at it yourself |
| What went wrong | Mistakes really made while building it, and how they showed |
| Try it yourself | One to three small tasks, where there is something worth trying. See *Tasks* below |
| Further reading | Specification sections, papers, articles |

## References instead of pasted code

Chapters never contain copies of our code. They point at it:

    {{code: src/base/presenter.cpp#frame}}      a named region of a file
    {{file: src/scenes/triangle/triangle.slang}} a whole file
    {{figure: figures/00-triangle.png}}          a screenshot under docs/book
    {{diagram: diagrams/pinhole.svg}}            a drawing under docs/book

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

## Tasks

*Try it yourself* is for somebody who has the program in front of them. It has
one to three tasks and ends with the answers. Two good ones are better than three with a weak third:

    ## Try it yourself

    **1. Three balls.** Run this and say what is wrong with the picture before
    you read on.

        vkplay --scene model --size 640x360 \
            --set break=7 --screenshot x.png

    **2. Fewer candidates.** What will ... cost? Measure it with 8, and then with
    `light_candidates=1`:

        vkplay ...

    ### Answers

    **1.** The balls have no shadow, since ...

    **2.** ...

On the page the answers are folded, in the printed version they stand at the end
of the book. The build refuses a section without answers, or with other numbers
there than above.

What we have and others do not are the deliberate mistakes (`--set break=N`), a switch for nearly
every technique, tests that print what they find, and a reference that is right. So a task
is one of these, the first ones being the better ones:

- **See.** Run it with a mistake, and say what is wrong before you read on.
- **Predict, then measure.** What happens to the time or to the noise if this is switched off?
- **Calculate**, by hand or with a few lines of code, and compare with what a test or a tool prints.
- **Change a line**, at most once in a chapter, since a build takes minutes, and only where that teaches more than
  a setting would: say which line, what to look at, and how to take it back.

And these hold for each:

- It works as it is written. Whoever writes it has run every command once, and the answer says what
  came out, with the numbers and the card.
- A command can be copied: it is the one for the first run, and the sentence before it says what to change
  for the second. A line that goes on ends with a backslash.
- It is small: a picture of 640×360, a few frames, no window, and it ends by itself.
- It needs nothing that comes later in the book, or says so.
- It never lets the card read wrong addresses, stale structures or damaged models.
- The answer takes one or two sentences. If it teaches something that the chapter does not say, it
  belongs into the chapter.
- No busywork. A chapter with nothing worth trying has no such section.

## Diagrams

Draw what words do badly: an order in time, directions at a surface, nested
boxes, a curve. One idea per drawing. If a sentence does it, write the
sentence.

**Calculated, not sketched.** A curve is the formula from the shader, a
reflected ray leaves at the angle at which it came, an example point goes
through the real matrices. `tools/book/make_diagrams.py` draws the diagrams
that need this and prints the numbers the chapters quote; the test
`book_converter` fails when a committed drawing is not what the script
draws. A diagram that only arranges words may be written by hand.

**One look for all.** A drawing is 440 units wide (`viewBox="0 0 440
height"`), so that its labels are as large as the text on a wide screen and
readable on a telephone. It carries no colours and fonts of its own. It
says what a thing *is* with these classes, and `book.css` does the rest, in
light and dark:

| Class | Meaning |
|-------|---------|
| `light` (orange) | light, the sun, the camera as a thing in the scene |
| `view` (blue) | the direction to the viewer; what the drawing is about |
| `normal` (green) | normals |
| none, `quiet`, `faint` | surfaces and main lines; remarks and axes; grids |
| `line`, `thin`, `dash` | an outline; a finer one; a dashed one |
| `solid`, `wash`, `paper` | filled; filled lightly; filled with the page's colour |
| `small`, `strong`, `slant` | text: 14 instead of 16 units; bold; for the letters of directions |
| `middle`, `end` | text: centred on its x, or ending there |

A chart with three curves uses the same three colours in the order blue,
orange, green, and names each curve. `fill="#rrggbb"` is allowed only where
the colour itself is the subject. Styles, scripts, links, pictures and ids
are refused (`tools/book/book_diagram.py`), because the drawing becomes part
of the page.

Every diagram needs a line in `captions.md`: a caption that says what to
see, and a description that gives the same information to somebody who
cannot see it.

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
- Give numbers: sizes, formats, limits, timings measured on this machine. Say which
  state of the program they belong to when a later change has made others of them.
- What is still to be measured or photographed gets a paragraph that begins with GAP and
  says what is missing.
