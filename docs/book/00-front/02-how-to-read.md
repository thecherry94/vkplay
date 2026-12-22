# How to read this book

## What you need to know

**Programming.** You should be able to read C++: structs, functions,
pointers, `std::vector`. Nothing here needs templates or class
hierarchies. The shaders are written in Slang, which looks like C with
vectors built in.

**Mathematics.** School geometry, sine and cosine, and some idea of
vectors and matrices. Two things carry most of the book: the *dot
product* of two vectors of length one is the cosine of the angle between
them, and a 4×4 matrix can turn, scale and move a point in one
multiplication. If those two sentences are familiar, you know enough to
start. Part 2 speaks of averages over all directions. You can follow the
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
- A **texel** is one pixel of an image that is laid onto a surface.
- **sRGB** is the usual way to store colours in 8 bits. Its numbers are
  not proportional to light: half of the light is stored as 188 of 255,
  not as 128. A value that *is* proportional to light is called
  **linear**. Many wrong pictures come from mixing up the two.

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
later. Three chapters are clearly harder than those before them: [Frames and
the swapchain](../00-foundation/04-frames-and-swapchain.md), [Physically based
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
only later chapters explain. Pass over them. Listings that have changed
since their part was finished are marked, and each finished part has a tag
in the repository that brings back the code of that time, for example

    git switch --detach step-1-interactive-core

A **step** is a stage of the program, a **part** is the piece of the book
about it. They carry the same number.

## Trying it yourself

The program is built on Windows 11 with a graphics card that supports
Vulkan 1.4; from part 3 on the card must also support ray tracing. A
script installs the tools (it asks for administrator rights), another one
builds everything:

    scripts/setup-toolchain.ps1
    scripts/build.ps1

Then draw a picture, or fly through a scene:

    build/debug/vkplay.exe --scene shapes --screenshot shot.png
    build/debug/vkplay.exe --scene shapes

Hold the right mouse button to look around, move with W A S D, leave with
Esc. The commands beside the screenshots in this book work the same way. Later chapters
write only the program's name, such as `vkplay`: the programs are in `build/debug` and, much
faster, in `build/release`. A command that goes on in an indented line is one command.

The best exercise needs no preparation: break something. Turn a sign around,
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
  Intel Arc graphics chip. Expect other numbers and similar proportions.
