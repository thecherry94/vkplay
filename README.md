# vkplay

A renderer in plain Vulkan 1.4, C++20 and Slang, on the way from a first triangle to
photorealistic pictures in real time: path-traced light at 60 frames a second and more on
a laptop's RTX 2000 Ada. Every technique is explained in a book that grows with the code
(`docs/book`).

![The night lane in the rain, rendered in real time](docs/lane.jpg)

## See it

**Windows** (Visual Studio's compiler, CMake, Ninja and the Vulkan SDK; `scripts/setup-toolchain.ps1` installs them):

    scripts/build.ps1 -Preset release
    scripts/show.ps1

**Linux** (in a container; needs podman or docker and the graphics driver, see [docs/linux.md](docs/linux.md)):

    scripts/dev.sh check
    scripts/dev.sh build
    scripts/dev.sh show

Both open a night lane in the rain. `show court`, `show flight` and others are listed at the top of the scripts. Hold
the right mouse button to look, W A S D to walk, Shift runs, Space jumps, F
switches to flying, L is a torch, F11 takes all of the screen, Esc closes.

## Find your way

| | |
|---|---|
| `docs/book/toc.md` | the book: every technique, how it was checked, what went wrong |
| `CLAUDE.md` | conventions, commands and all settings |
| `docs/superpowers/plans` | what is done, what is open; the newest handover first |

Mostly built by Claude; Philipp steers. The scenes are our own. Test models by others and NVIDIA's DLSS are downloaded
by the build scripts and are not part of this repository.
