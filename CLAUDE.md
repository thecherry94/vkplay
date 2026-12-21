# vkplay — plain-Vulkan playground

Goal (Philipp, 2026-12-21): "a highly efficient performant game engine
capable of reliably rendering bleeding edge graphics that rivals the likes
of Cyberpunk 2077, Crimson Desert", rendering capabilities first. We climb
there from a triangle, one step at a time, in plain Vulkan. Mostly built
by Claude; Philipp steers.

## Where we are (handoff, written 2026-12-21)

Steps 0 and 1 are done, reviewed and tagged (`step-1-interactive-core`);
30 of 30 tests passed in debug and release on the Windows laptop. Work
continues on another machine. Read this section first.

**Next: the Linux port. Decision by Philipp (2026-12-21), in his words:
"we will port this project to work from a containerized environment
running Nobara."** His home machine runs Nobara (Fedora-based) and most
further work will happen there. This comes before roadmap step 2.

Nothing of the port is built yet. What exists:

- `docs/superpowers/specs/2026-12-21-cross-platform-design.md`: a design
  Claude wrote *before* that decision. Philipp has **not** approved it.
  It assumed native builds on Windows and Linux, with a Fedora container
  only for checking Linux from Windows. It must be revised around the
  container decision before anything is planned or built. Its list of
  what is Windows-only today, and its verified facts, still hold.

Ask Philipp at the start of the next session (none of this is known):

1. What "containerized environment running Nobara" means concretely:
   which tool (distrobox, toolbox, podman, docker), which image, and
   whether the host is the Nobara machine itself.
2. Whether the container gets the real GPU and the desktop's display, so
   the interactive window and `--selftest` run in it, or whether only
   headless rendering is expected there.
3. Whether the native Windows build stays supported next to it.
4. Which GPU the home machine has (it sets the performance targets, and
   ray tracing from step 3 on needs hardware support).
5. Whether Claude may push finished, tested work without asking each
   time. So far every push was asked for individually.

Claude's notes for that conversation, not decisions: Nobara is
Fedora-based, so a Fedora image may be the practical base if no Nobara
image exists (not checked). Whatever the container is, `--screenshot`
should stop needing a window (see the design), because a container may
have no display. The first build with GCC will probably surface small
errors MSVC accepted.

On the Windows laptop the folder is still `C:\misc\vulkan-test`;
Philipp wants it renamed to `vkplay` (close Claude Code first, delete
`build/` afterwards). On a new machine, clone it as `vkplay`.

## The loop

Build, render to a PNG, look at the PNG. Never ask Philipp "does it look
right?" — check it yourself.

```powershell
scripts/build.ps1                 # debug build (works from any PowerShell)
scripts/build.ps1 -Test           # build + all tests
scripts/build.ps1 -Preset release -Test
build/debug/vkplay.exe --validate --screenshot C:/path/shot.png   # then Read the PNG
build/debug/vkplay.exe --camera 0,1.5,-5,180,-12 --screenshot C:/path/back.png
build/debug/vkplay.exe --selftest # visible window: resize, minimise, restore, close
build/debug/vkplay.exe            # interactive window, Esc closes
build/debug/vkplay.exe --help     # all options and the list of scenes
```

From Git Bash: `powershell -NoProfile -ExecutionPolicy Bypass -File scripts/build.ps1 -Test`.

- `--screenshot` uses a hidden window, renders `--frames` frames (default 3)
  at `--size` (default 1280x720) with a fixed 1/60 s time step, and exits.
- `--scene <name>` picks the scene; the default is the first in
  `src/scenes/scenes.cpp` (currently `shapes`).
- `--camera x,y,z,yaw,pitch` places the camera (metres, degrees). Look at
  a scene from several sides before calling it right. The UI panel shows
  the current pose in the same form, so Philipp can hand over a view.
- `--ui` draws the UI panel in a screenshot too (off by default, so image
  tests see the scene alone).
- `--assets <dir>` overrides the assets folder (default: `assets` beside
  the executable, then the source tree's).
- Exit codes: `0` ok, `1` runtime failure, `2` bad command line,
  `3` validation errors were reported. Treat `3` as a failed run.
- Validation (Debug builds, or `--validate`) includes synchronisation
  validation. `--inject-error validation|sync` commits a deliberate offence
  to prove the chain still ends in exit code 3; two tests rely on it.
- Each run writes `vkplay.log` into the working directory. Validation
  messages are prefixed `vulkan:`.
- Set `DISABLE_VULKAN_OBS_CAPTURE=1` to silence the OBS layer's loader
  warnings (the tests do this).
- A fresh machine: `scripts/setup-toolchain.ps1` (needs UAC, Visual Studio closed).
- Interactive controls: hold the right mouse button to look, W A S D move,
  E / Q up and down, Shift 4x, mouse wheel changes speed, F1 hides the
  panel, Esc closes. Never start the interactive mode yourself: it does
  not end by itself.

## Two halves

`src/base` is the foundation and the engine in embryo. It owns the window,
the GPU context, the swapchain, synchronisation, the camera, the UI,
screenshots and the self-test, plus the reusable GPU helpers (buffers,
images and textures, meshes, pipelines). It knows nothing about any scene.
`src/scenes` is the project side: one folder per scene, each with its own
code, shaders and tests. `src/main.cpp` looks the scene up by name and
hands it to `app_run`.

A scene implements `Scene` (`src/base/scene.h`):

- `create(gpu, init)`: pipelines and resources; `init` has the target
  format and the assets folder.
- `resize(gpu, extent)`: after `create` and on every size change, GPU idle.
  The place for a depth buffer.
- `draw(frame)`: each frame it gets a command buffer, the display image as
  a colour attachment (layout `COLOR_ATTACHMENT_OPTIMAL`, contents
  undefined; it must fill all of it), the camera matrices, `dt`, and the
  frame slot (per-frame GPU data must exist once per slot).
- `ui()`: its own ImGui widgets inside the base's panel.
- `start_pose()`: where the camera starts.
- `destroy(gpu)`.

The foundation does the barriers around `draw`, draws the UI over the
result, blits the image to the window and reads it back for screenshots.

Adding a scene `foo`:

1. `src/scenes/foo/` with `foo_scene.{h,cpp}` (a `make_foo_scene()`
   factory), its `.slang` shaders, an image check, and a `CMakeLists.txt`
   modelled on `src/scenes/shapes/CMakeLists.txt`.
2. `add_subdirectory(foo)` in `src/scenes/CMakeLists.txt`.
3. One entry in `src/scenes/scenes.cpp`.

Anything two scenes need goes into `src/base`, not from one scene into
another. A capability enters `src/base` when a scene first needs it, as a
small module (plain structs, free functions); no structure ahead of need.

## Conventions

- Right-handed world, +Y up, metres. Yaw 0 looks along -Z; positive yaw
  turns left, positive pitch looks up; degrees. (glTF's conventions.)
- Depth is reversed: near plane = 1, infinitely far = 0, no far plane,
  near 0.1 m, `D32_SFLOAT`, clear 0, compare `GREATER_OR_EQUAL`.
- The projection matrix carries Vulkan's Y flip; viewports have positive
  height.
- Meshes are counter-clockwise seen from outside; pipelines cull back
  faces with `FRONT_FACE_COUNTER_CLOCKWISE`. Texture coordinate (0, 0) is
  the image's top-left corner.
- Colour textures are `R8G8B8A8_SRGB` with a full mip chain; shaders
  compute in linear light; the display image encodes on write.
- GLM matrices are copied to shaders unchanged: `slangc` runs with
  `-matrix-layout-column-major`, shaders write `mul(M, v)`.
- Uniform structs shared between C++ and Slang contain only `float4` and
  `float4x4` members, so no padding rules are involved.
- Do not name anything `near` or `far`: `windows.h` defines them as macros.

## Rules

- Vulkan 1.4 is the floor: dynamic rendering and synchronization2 only. No
  render passes, framebuffers or fallbacks for older drivers.
- Plain Vulkan C API through `volk`. No vk-bootstrap, no vulkan.hpp, no
  engine frameworks. Our own helpers stay small and readable.
- C++20, MSVC, CMake + Ninja. Third-party code via `FetchContent` at pinned
  versions (see `CMakeLists.txt`). `volk`'s tag follows the installed SDK.
- Includes are written from `src/`: `"base/gpu.h"`, `"scenes/scenes.h"`.
- Shaders are Slang, next to the scene that uses them, compiled by `slangc`
  at build time to `<exe dir>/shaders/<name>.spv` (file names must be unique
  across scenes); entry points keep their names. Load with `shader_load`.
- Test first: add the failing test (CTest entry, unit test or image check),
  watch it fail, then implement.
- Image checks assert colours at world points and find the pixels with the
  renderer's own camera maths (see `src/scenes/shapes/check_shapes.cpp`).
  When a check fails, look at the PNG before changing code: the test may
  be the one that is wrong.
- Third-party interfaces that change between releases (Dear ImGui's
  backends above all): read the header of the pinned version before
  writing against it.
- Nothing may wait for keyboard input; every run Claude starts must end by
  itself.
- Commit locally as each step works. The remote is
  `origin` = https://github.com/thecherry94/vkplay (public). Push only
  when Philipp asks, until he gives standing permission (see the handoff
  section).

## The book

Philipp wants a book that teaches every technique, generated later from
`docs/book`. The sources are written while the code is written:

- One folder per roadmap step, one Markdown chapter per technique, listed
  in `docs/book/toc.md`. Format and rules: `docs/book/README.md`.
- Fixed sections: Why, The idea, The details, In our code, Checking it,
  What went wrong, Further reading.
- Chapters never paste code. They refer to it: `{{code: path#region}}`
  (between `// book-begin: region` and `// book-end: region` in the
  source), `{{file: path}}`, `{{figure: figures/x.png}}`. The test
  `book_references` fails when a reference does not resolve; moving code
  means moving its markers in the same commit.
- Figures are screenshots made by the program; the chapter gives the command.
- Write the chapter in the same task as the code. Put real mistakes into
  *What went wrong* in the same commit as the fix, with the numbers seen.
- Check every number a chapter states against a measurement or a
  calculation before committing it.

## Layout

| Path | What |
|------|------|
| `src/main.cpp` | Parse options, pick the scene, call `app_run` |
| `src/base/app.*` | Window, main loop, camera input, screenshot mode |
| `src/base/presenter.*` | Per-frame command buffers and sync; acquire → record → blit → present |
| `src/base/swapchain.*` | Create / recreate / destroy the swapchain |
| `src/base/display_image.*` | The offscreen image scenes draw into (`R8G8B8A8_SRGB`, plus an UNORM view for the UI), pixel read-back |
| `src/base/scene.h` | The `Scene` interface, `SceneInit`, `SceneFrame` |
| `src/base/camera.*` | Pose, view and projection matrices, pose as text, fly controller (pure maths) |
| `src/base/gpu.*` | Instance, validation, GPU selection, device, queue, VMA allocator, `gpu_run_commands` |
| `src/base/pipeline.*` | `graphics_pipeline_create` from a short description |
| `src/base/buffer.*` | GPU buffers, staging upload, uniform writes |
| `src/base/image.*` | Images (depth buffers), textures with mip chain, the sampler |
| `src/base/mesh.h`, `mesh_data.cpp`, `mesh_gpu.cpp` | Vertex layout, generators (cube, sphere, plane), upload and draw |
| `src/base/ui.*` | Dear ImGui: setup, the base panel, drawing over the scene |
| `src/base/assets.*` | Finding the assets folder and files in it |
| `src/base/shader.*`, `vk_util.*` | `shader_load`; `image_barrier`, `set_viewport_scissor` |
| `src/base/selftest.*` | The `--selftest` script |
| `src/base/options.*`, `log.*`, `image_io.*`, `platform.*` | Command line, logging, PNG/JPEG reading and PNG writing, executable directory |
| `src/base/tests/` | Unit tests: options, camera, mesh generators and image reading |
| `src/scenes/scenes.*` | The list of scenes by name; the first is the default |
| `src/scenes/shapes/` | Step 1: textured cube and sphere on a checkered ground; `check_shapes.cpp`, `check_ui.cpp` |
| `src/scenes/triangle/` | Step 0: one triangle; `check_triangle.cpp` |
| `assets/` | Textures (later models). `uv_grid.png` is written by `tools/make_uv_grid` |
| `tools/` | Small programs that produce committed files |
| `tests/` | `run_expect.cmake` (exit code + output), `book_check.cmake`, `build_env_test.ps1` |
| `cmake/Shaders.cmake` | `vkplay_compile_shaders` |
| `docs/book/` | The book's sources |
| `docs/superpowers/specs`, `plans` | Design and plan per roadmap step |

## Known gaps (not yet fixed)

From the step-0 review:

- The self-test asserts frame count and phase only, not that the swapchain
  size actually changed or that a minimised window was seen.
- Screenshot mode has no time limit of its own.
- `--gpu 2000` is read as an index, so it does not match the RTX 2000 by name.
- Some Vulkan results are unchecked (`vkAllocateCommandBuffers` in
  `gpu_run_commands`, begin/end command buffer).
- The swapchain falls back silently to a non-sRGB format if no sRGB one is offered.
- `Shaders.cmake` tracks only the entry `.slang`; add `-depfile` once
  shaders import modules.
- No `glfwSetErrorCallback`; all tests share one `vkplay.log`; a bad
  screenshot path is only noticed after rendering.

From step 1:

- No test covers the glue from real mouse and key presses to the fly
  camera (`read_fly_input` in `app.cpp`), F1, or the wheel. The controller
  behind it is unit-tested.
- `texture_create` does not ask whether the format can be blitted with
  filtering (true for 8-bit sRGB on desktop GPUs; not for compressed formats).
- Scene UI values cannot be set from the command line, so a debug view
  such as "show normals" cannot be captured in a screenshot yet.
- Push descriptors per object are fine for a few objects only; step 2
  replaces them with one table of all textures.
- Nothing checks that per-frame uniform data exists once per frame slot
  (`SceneFrame::slot`): validation cannot see mapped-memory writes, and
  screenshots do not move the camera.
- `mesh_sphere`'s texture U runs right to left seen from outside (the
  cube's runs left to right); no unit test pins the U direction. Decide
  before a real texture goes on a sphere.
- The sphere has zero-area triangles at its poles: filter them when
  step 3 builds acceleration structures.
- The panel's frame time is wrong for its first reading and after
  un-minimising. Vulkan failures inside the UI backend are logged but do
  not fail the run.

## Machines

**Home machine:** Nobara Linux. GPU, desktop session and container setup
are not known yet; record them here in the first session there. The
project does not build on Linux yet.

**Windows laptop** (everything so far was built and tested here):

Windows 11, NVIDIA RTX 2000 Ada Laptop GPU (8 GB, hardware ray tracing),
Intel Arc integrated GPU as second device. The discrete GPU is picked by
default; `--gpu <index|name>` overrides, `--list-gpus` shows both.
RenderDoc is installed for frame inspection.

## Roadmap

| Step | What | Status |
|------|------|--------|
| 0 | Toolchain, self-checking loop, triangle | done (tag `step-0-foundation`) |
| 1 | Interactive core: meshes, depth, fly camera, textures, Dear ImGui | done (tag `step-1-interactive-core`) |
| 2 | Real scenes, rasterized: glTF, physically based materials, one table of all textures, HDR rendering with tone mapping, G-buffer with motion vectors; GPU timers and a benchmark mode | after the Linux port (see "Where we are") |
| 3 | Ray tracing bring-up: acceleration structures, ray-traced shadows, checked against the rasterizer | |
| 4 | Reference path tracer: slow but correct, the ground truth all real-time work is measured against | |
| 5 | Real-time path-traced lighting: reservoir resampling (ReSTIR) for lights and bounce light, denoising, temporal upscaling | |
| 6 | Dynamic worlds: skinned animation, moving objects, per-frame acceleration structure updates, many lights, transparency, particles | |
| 7 | Scale: GPU-driven culling, meshlets and levels of detail, streaming, large open scenes | |
| 8 | Environment: sky and time of day, volumetric fog and clouds, water | |
| 9 | Characters and camera: skin, hair, depth of field, motion blur, bloom, HDR output | |
| later | The rest of a game engine: gameplay, physics, audio, editor | |

From step 2 on, performance is checked the way images are: frame-time
numbers for a fixed scene, size and camera, and a regression fails.
Working target on this laptop GPU: 1080p output, 60 frames per second
rasterized, 30 or more path-traced with upscaling. `src/base` is the
engine in embryo: a capability enters it when a scene first needs it.

Each step gets its own short design in `docs/superpowers/specs` before it
is built. Notes for later steps from the review: the display image is sRGB
and cannot be a storage image, so ray-traced output needs a float
accumulation image plus a tone-map pass into it; ray tracing needs
`VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT`; screenshot mode is
vsync-limited, which matters once `--frames` means hundreds of samples.
