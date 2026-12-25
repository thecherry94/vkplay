# How to read this book

## What you need to know

**Programming.** You should be able to read C++: structs, functions,
pointers, `std::vector`. Nothing here needs templates or class
hierarchies. The shaders are written in Slang, which looks like C with
vectors built in.

**Mathematics.** School geometry, sine and cosine, and some idea of
vectors and matrices. Three things carry most of the book. The *dot
product* of two vectors of length one is the cosine of the angle between
them. Their *cross product* is a third vector at right angles to both. And
a 4×4 matrix can turn, scale and move a point in one multiplication. If
those sentences are familiar, you know enough to start. Part 2 speaks of averages over all directions. You can follow the
argument there without calculus; from part 4 on, some will help.

**Vulkan.** No earlier knowledge is assumed, but this is not a reference.
The chapters explain what an object is for and which rule about it is
easily broken. For the complete rules, each chapter ends with the places
to look.

## The words that come before the first chapter

A few words are used from the first page on:

- The **GPU** draws; the **CPU** tells it what to draw. They work at the
  same time, and much of Vulkan is about keeping them out of each other's
  way.
- The **driver** is the GPU maker's software between the program and the
  GPU. Vulkan is the language spoken to it.
- A **frame** is one finished picture out of a moving sequence. At 60
  frames per second each may take 16.7 milliseconds.
- To **rasterize** is to find the pixels a triangle covers. The small
  piece of a triangle that falls on one pixel is a **fragment**.
- To **trace a ray** is to ask what a straight line meets first. Parts 0
  to 2 only rasterize; rays begin in [part 3](../03-first-rays/01-acceleration-structures.md).
- A **pass** is one stretch of the work on a frame: it reads what earlier
  passes have made and fills an image or two. The first triangle needs a
  single pass, a street at night more than twenty.
- A **texel** is one pixel of an image that is laid onto a surface.
- **sRGB** is the usual way to store colours in 8 bits. Its numbers are
  not proportional to light: half of the light is stored as 188 of 255,
  not as 128. A value that *is* proportional to light is called
  **linear**. Many wrong pictures come from mixing up the two.

The program itself has two halves. The *foundation* (`src/base`) holds
what every picture needs: the window, the GPU, files, tests, later the
light. A *scene* (`src/scenes`) is what is drawn with it. There are three.
`triangle` belongs to part 0 and `shapes` to part 1. `model` shows any 3D
model from a file and is the one that everything from part 2 on is about.
Which file does what is on [A map of the program](03-a-map-of-the-program.md).

## How a chapter is built

Every chapter from part 0 on has the same seven sections. *Why* states
the problem. *The idea* explains the technique without code. *The
details* holds the parts that need care, *In our code* the listings,
*Checking it* the proof, *What went wrong* the mistakes, and *Further
reading* the sources.

This allows three ways of reading:

- **For the ideas:** read *Why* and *The idea* of every chapter, then
  *What went wrong*. That makes a short book of its own.
- **To learn it properly:** read everything in order, with the program
  built. Before you open a listing, say to yourself what you expect to
  find in it.
- **To look something up:** use the search and the glossary.

A paragraph that begins with GAP names a measurement or a picture that is still
missing.

If a chapter's *Details* become too much, go on to *Checking it* and come back
later. From part 4 on there is more mathematics everywhere. Before that, three
chapters are clearly harder than their neighbours:
[Synchronisation](../00-foundation/05-synchronisation.md), [Physically based
materials](../02-real-scenes/02-physically-based-materials.md) and
[Acceleration structures](../03-first-rays/01-acceleration-structures.md).
Nobody understands synchronisation on the first reading.

## The two kinds of picture

A *screenshot* was made by the program, and the command that made it stands
beside it. A *diagram* is drawn, but not by eye: its curves come from the
formulas in the shaders, and its rays leave at the angle at which they
arrived. The colours mean the same in all of them. Orange is light or
where it comes from, blue is the viewer or the thing the diagram is about,
green is a surface's normal. Where a diagram has to tell apart things that
are none of these, its labels say so.

## The code beside the text

The listings show the program as it is today, not as it was when the
chapter was written. Early chapters therefore contain a few lines that
only later chapters explain. Pass over them. Parts 0 to 3 are finished, and
each has a tag in the repository that brings back the code of that time.
Listings that have changed since then are marked. For example

    git switch --detach step-1-interactive-core

shows the program as part 1 describes it. A **step** is a stage of the program, a **part** is the piece of the book
about it. They carry the same number. Only step 5 was too much for one part, so there is a part 5 and a part 5b.

## Trying it yourself

The program runs on Windows 11 and on Linux. It needs a graphics card that
supports Vulkan 1.4 and ray tracing. (Up to the tag of step 2 it did without
the rays.) On Windows a script installs the tools (it asks for administrator
rights), another one builds everything:

    scripts/setup-toolchain.ps1
    scripts/build.ps1

Then draw a picture, or fly through a scene:

    build/debug/vkplay.exe --scene shapes --screenshot shot.png
    build/debug/vkplay.exe --scene shapes

Hold the right mouse button to look around, move with W A S D, leave with
Esc. To see first where all of this leads, make a release build
(`scripts/build.ps1 -Preset release`) and start `scripts/show.ps1`: a lane on a
rainy night, lit by the paths of part 5. The commands beside the screenshots in this book work the same way. Later chapters
write only the program's name, such as `vkplay`: the programs are in `build/debug` and, much
faster, in `build/release`. A command that goes on in an indented line is one command.

On Linux everything but the graphics driver lives in a container. `docs/linux.md` in
the repository says how to set that up. Then one script does the rest:

    scripts/dev.sh build debug
    scripts/dev.sh run debug --scene shapes --screenshot out/shot.png
    scripts/dev.sh run debug --scene shapes

So where the book writes `build/debug/vkplay.exe`, write `scripts/dev.sh run debug`, and for
`build/release/vkplay.exe` just `scripts/dev.sh run`. `scripts/dev.sh show` opens the lane. Paths must lie inside the project; the folder
`out/` is there for your pictures.

Many chapters end with one to three small tasks, *Try it yourself*. They were made with a release build, and need a minute or two each. The answers are folded.
Their commands can be copied: a line that goes on ends with a backslash, as the shells of Linux and Git Bash want it (PowerShell wants a backtick there).
To see what a test prints, call it by its name: `ctest --test-dir build/release -V -R rain_rings_on_cpu`, and on Linux
`scripts/dev.sh shell ctest --test-dir build/linux-release -V -R rain_rings_on_cpu`.

But the best exercise needs no preparation: break something. Turn a sign around,
leave a line out, and guess what the picture will do before you look. Keep to
colours, angles and positions, though. A mistake in an address, a size or an
index can stop the whole graphics driver, as [Acceleration
structures](../03-first-rays/01-acceleration-structures.md#what-went-wrong)
tells.

## Conventions

- Lengths are in metres, angles in degrees unless a formula says
  otherwise. Up is +Y, and a camera that has not been turned looks along
  −Z.
- Colours written like (39, 39, 48) are stored 8-bit values, red, green
  and blue. Colours written with a decimal point are linear light.
- *n* is the direction a surface faces, *l* the direction to the light,
  *v* the direction to the viewer, all of length one. n · l is their dot
  product.
- GPU times were measured on a laptop with an NVIDIA RTX 2000 Ada and an
  Intel Arc graphics chip, from part 5 on also on a desktop computer with an
  RTX 3080; the chapter says which. Expect other numbers and similar
  proportions.
