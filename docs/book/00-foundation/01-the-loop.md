# The loop: build, render, look

## Why

A renderer is judged by its pictures. If the only way to see a picture is
to open a window and have a person look at it, every change costs a
person's attention, and mistakes are found late. This project is built
mostly by an AI assistant, which cannot watch a window at all.

So before the first triangle, the program needs a way to be checked
without anyone watching: build with one command, render a picture into a
file, exit with a code that says whether anything went wrong.

## The idea

Three parts:

1. **One command builds everything** from a plain shell: compiler
   environment, third-party code, shaders, the program, the tests.
2. **A screenshot mode.** The program renders a
   fixed number of frames with a fixed time step, writes the last one as a
   PNG and exits. The picture can then be opened and looked at, or
   inspected by a small test program.
3. **Exit codes that mean something.** `0` everything fine, `1` a failure
   at run time, `2` a bad command line, `3` the Vulkan validation layers
   reported an error. (They are checkers between the program and the driver,
   see [Validation as a test](06-validation-as-a-test.md).) A run that drew the right picture but broke a Vulkan
   rule on the way is a failed run.

With these, "does it work?" becomes a command and a number.

## The details

**The compiler environment.** MSVC, Microsoft's compiler, only works in a shell that has loaded
its environment (paths to the compiler, the linker, the Windows SDK). The
build script loads it itself, so the build works from any PowerShell. It
finds Visual Studio with `vswhere`, asking only for installations that
contain the C++ tools.

**Tools installed after the shell started.** A shell keeps the `PATH` it
was started with. Right after installing CMake, an already open shell does
not find it. The script therefore reads `PATH` from the registry, but only
when a tool is actually missing (see [What went wrong](#what-went-wrong)).

**On Linux** neither problem exists. Compiler and tools are part of a
container image, the same on every computer, and `scripts/dev.sh build`
builds in it.

**Reproducible pictures.** Screenshot runs advance time by exactly 1/60 s
per frame instead of reading the clock, so an animated scene gives the
same picture on every run. The scene does not draw into the window but into
an *offscreen* image, one in the GPU's memory that is never shown directly. The
picture is read from there, so it has exactly the requested size even when
that is larger than the screen.

**Where files are found.** Compiled shaders are looked up relative to the
executable, not the working directory. The tests deliberately run from
another directory to keep it that way.

## In our code

The build script, first the tools, then the compiler environment:

{{code: scripts/build.ps1#registry-path}}

{{code: scripts/build.ps1#msvc-environment}}

Writing the picture, once the last frame is finished. (The two other file
formats came later, for tests.)

{{code: src/base/app.cpp#screenshot}}

What a frame consists of is the subject of [a later
chapter](04-frames-and-swapchain.md), and the loop that draws the frames of a
screenshot that of [Rendering without a
window](../02-real-scenes/01-without-a-window.md).

The exit code:

{{code: src/base/app.cpp#exit-codes}}

Tests of the whole program run it and compare exit code and output:

{{code: CMakeLists.txt#run-test}}

{{file: tests/run_expect.cmake}}

## Checking it

    scripts/build.ps1 -Test

builds and runs every test (on Linux: `scripts/dev.sh test debug`). The tests named `*_screenshot` render a
picture; their `*_content` partners load the PNG and check pixels.
`bad_usage`, `gpu_not_found` and `screenshot_bad_path` check the failing
exit codes.

By hand:

    build/debug/vkplay.exe --scene triangle --validate --screenshot shot.png
    echo $LASTEXITCODE

## What went wrong

**The build script made `PATH` longer on every run.** The first version
prepended the registry `PATH` unconditionally. In one PowerShell session
each build added about 1350 characters (4451 → 5808 → ...); after roughly
twenty builds the environment block would have exceeded Windows' limit and
the compiler would have stopped starting, with an error that says nothing
about `PATH`. A reviewer found it by reading; no test had run the script
twice. Fix: reload only when `cmake` or `ninja` is not found.
`tests/build_env_test.ps1` now runs the script twice and compares the
length of `PATH`.

**`vswhere` was not found by Visual Studio's own script.** Loading the
compiler environment printed `'vswhere.exe' is not recognized`: the
environment script calls `vswhere` by name and expects it on `PATH`. Fix:
append the installer directory to `PATH` before loading.

## Try it yourself

**1. Four runs, four codes.** With which exit code does each of these end? Write your four numbers down, then run them, and look at `$?` after each
(in PowerShell `$LASTEXITCODE`):

    vkplay --size banana
    vkplay --gpu no-such-gpu --list-gpus
    vkplay --validate --inject-error validation --list-gpus
    vkplay --list-gpus

**2. The same picture twice?** This is a scene from much later: a lane at night, where umbrellas sway and light is found with random numbers.
Run it twice, with another name for the second picture, and compare the files with `cmp a.png b.png`. How many bytes will differ?

    vkplay --model assets/models/night_alley/night_alley_moving.gltf \
        --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0 --set exposure=1.5 \
        --camera 0.1,1.15,4.9,0,-4 --size 640x360 --frames 30 --set renderer=2 --screenshot a.png

### Answers

**1.** 2, 1, 3 and 0: a command line that makes no sense, a run that failed, one that validation complained about, and one that is right. A script need not
read a word of the log.

**2.** None. In a screenshot every frame is a sixtieth of a second after the one before, however long it took, and the random numbers follow from the number of the frame.
So any difference between two pictures is a difference between two programs.

## Further reading

- CMake presets: <https://cmake.org/cmake/help/latest/manual/cmake-presets.7.html>
- `vswhere`: <https://github.com/microsoft/vswhere>
