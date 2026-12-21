# The book

Raw material for a book that teaches every technique in this renderer, from
the first triangle to real-time path tracing. It is written while the code
is written, so it describes what was actually built and what actually went
wrong, not a cleaned-up memory of it.

Nothing here is generated yet. The format is plain Markdown plus three
kinds of reference, so that any generator (or a small script of our own)
can turn it into pages later.

## Layout

- `toc.md` lists the chapters in reading order.
- One folder per roadmap step (`00-foundation`, `01-interactive-core`, ...),
  one numbered file per technique.
- `figures/` holds the pictures. Every figure is a screenshot made by the
  program; the chapter gives the command that produced it.
- A git tag per step (`step-0-foundation`, ...) marks the code state that
  step's chapters describe.

## Chapter sections

Every chapter has these, in this order:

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

## Rules for writing

- Write the chapter in the same task as the code.
- When a mistake teaches something, add it to *What went wrong* in the same
  commit as the fix. A later session will not remember it.
- Explain the technique, not the file. The code reference shows the file.
- Give numbers: sizes, formats, limits, timings measured on this machine.
