# Windows and Linux — one project, one loop

Date: 2026-12-21
Status: NOT approved; to be revised (see the decision below)

> **Decision by Philipp, 2026-12-21, after reading the summary of this
> design:** "we will port this project to work from a containerized
> environment running Nobara."
>
> This document was written before that decision and does not implement
> it: it proposes native builds on Windows and Linux, with a Fedora
> container used only to check Linux from the Windows laptop (its
> approach 2; a container-first workflow is its rejected approach 3).
> Revise it around the decision before planning. What "containerized
> environment running Nobara" means in detail is not settled; the open
> questions are listed in `CLAUDE.md` under "Where we are". The sections
> "Where it stands" and the verified facts remain valid.
Builds on: steps 0 and 1 (tag `step-1-interactive-core`)

## Intent

Philipp will do most of the further work at home on Nobara Linux (a
Fedora-based distribution) and wants to move between that machine and
this Windows laptop easily. Today the project builds on Windows only.

## Where it stands (checked 2026-12-21)

Windows-only today:

- The build and setup scripts are PowerShell and load MSVC.
- CMake passes MSVC-only compiler flags and a Windows-only define to volk.
- `src/base/platform.cpp` uses the Windows API.
- The shader compiler and the Vulkan headers are taken from the Vulkan
  SDK installed on this machine (`%VULKAN_SDK%\Bin`).
- Screenshot mode opens a hidden window and presents to it. That needs a
  desktop session; on Wayland a hidden window may never be allowed to
  present, so the run could hang.
- The self-test minimises and restores its window, which a Wayland
  application cannot do to itself.

Not checked, because nothing has compiled it yet: what GCC or Clang
reject in our C++ that MSVC accepts.

Useful facts: Docker and WSL 2 are installed here, so Linux can be built
and tested on this machine. Current Fedora ships Mesa 25, whose software
renderer (lavapipe) implements Vulkan 1.4. The Vulkan headers and the
Slang compiler are published per platform at the versions we use
(`vulkan-sdk-1.4.370.0`, Slang `v2026.23.1`).

## Goals

1. On either system: clone, run one setup script once, then one command
   builds and tests. Same preset names, same options, same test names.
2. The same toolchain inputs on both: Vulkan headers, shader compiler and
   libraries pinned in CMake, not taken from whatever is installed.
3. Screenshots need no window and no desktop: they work in a terminal
   session, a container, and CI.
4. Linux is checked from this Windows machine before Philipp is home, and
   Windows keeps being checked when work happens on Linux.
5. Moving between machines is `git pull` / `git push` and nothing else.

## Non-goals

- macOS, ARM, other compilers than MSVC on Windows and GCC on Linux
  (Clang should work; it is not tested).
- Bit-identical pictures across GPUs. Image checks keep their tolerances.
- Packaging or installing the program.

## Anti-goals

- Two build systems or two sets of instructions that drift apart.
- A Linux port that "should work" but has never run.
- `#ifdef` scattered through the renderer. Platform differences live in
  `platform.cpp`, the CMake files and the scripts.

## Approaches

1. **Minimal port.** Fix the Windows-only spots, add a shell script,
   find out at home whether it works. Least work now; but unverified
   until then, screenshots still need a desktop, and each machine keeps
   its own SDK version.
2. **Port, pinned inputs, headless screenshots, checked on both (chosen).**
   More work once; afterwards both systems are first-class and neither
   can silently break.
3. **Develop inside a Linux container everywhere.** One environment, but
   on Windows it gives up the real GPU, the window and RenderDoc.

Philipp asked for it to be easy from both; Claude picked 2.

## Decisions (all Claude's calls)

**Build**
- CMake picks warning flags and defines per compiler; nothing else
  differs. Presets stay `debug` / `release`.
- Vulkan headers come from `FetchContent` at the same tag as volk. The
  Slang compiler is downloaded by CMake for the platform at a pinned
  version with a checksum. The Vulkan SDK is then needed only for the
  validation layers on Windows; on Linux they are a distribution package.
- `scripts/build.sh` mirrors `scripts/build.ps1` (`--preset`, `--test`,
  `--clean`). `scripts/setup-toolchain.sh` installs what Fedora / Nobara
  needs with `dnf` (compiler, CMake, Ninja, validation layers, the
  libraries GLFW builds against) and says what it will do before doing it.

**Code**
- `platform.cpp` gets a Linux half. Whatever GCC rejects is fixed in
  place, not hidden behind conditionals.

**Headless screenshots**
- `--screenshot` no longer creates a window or a swapchain on any
  system: it renders into the display image and reads it back. One path
  for both systems, no vsync limit (which the path tracer will need), no
  dependence on a desktop. The window path stays covered by `--selftest`.
- `--selftest` needs a display. Where there is none it reports "skipped"
  with its own exit code and the test counts as skipped, not passed. On
  Wayland the minimise phase is skipped and logged.

**Checking both systems**
- `docker/fedora/Dockerfile`: current Fedora with GCC and lavapipe. One
  command builds the project in it and runs all tests that need no
  display. This is how Linux is verified from Windows.
- GitHub Actions on every push: Windows (build and unit tests; hosted
  runners have no Vulkan GPU) and the Fedora container (build and the
  full headless suite on lavapipe). Free for a public repository.
- On the Nobara machine itself the first session runs setup, the tests
  and `--selftest` on the real GPU, and records the machine in `CLAUDE.md`.

**Working across machines**
- GitHub is the meeting point: work is pushed when a task is finished and
  its tests pass. This replaces the rule "commit locally, there is no
  remote" and needs Philipp's standing permission to push.
- `CLAUDE.md` gets a section per machine and the commands for both systems.

**Book**
- The chapter on the loop is extended for two systems; a new chapter
  covers rendering without a window.

## Done when

- `scripts/build.ps1 -Test` passes on Windows as before.
- The Fedora container builds with GCC and passes every test that needs
  no display, on lavapipe, with validation.
- A screenshot can be made in a session without any display.
- CI is green for both systems.
- `CLAUDE.md` and the book describe both.
- Open until Philipp is home: the first run on the Nobara machine's GPU
  and `--selftest` under its desktop.

## Left to the builder

- Exact compiler flags; how CMake fetches and verifies the Slang binaries.
- The shape of the windowless frame loop and how GPU selection works
  without a surface.
- Package names in the setup script; the Fedora version in the Dockerfile.
- CI details (caching the fetched dependencies, job layout).
- Whether tolerances in image checks need widening for lavapipe, each
  change justified by measured values.
