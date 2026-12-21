# vkplay — plain-Vulkan playground

Goal (Philipp, 2026-12-21): "a highly efficient performant game engine
capable of reliably rendering bleeding edge graphics that rivals the likes
of Cyberpunk 2077, Crimson Desert", rendering capabilities first. We climb
there from a triangle, one step at a time, in plain Vulkan. Mostly built
by Claude; Philipp steers.

## The loop

Build, render to a PNG, look at the PNG. Never ask Philipp "does it look
right?" — check it yourself.

```powershell
scripts/build.ps1                 # debug build (works from any PowerShell)
scripts/build.ps1 -Test           # build + all tests
scripts/build.ps1 -Preset release -Test
build/debug/vkplay.exe --scene triangle --validate --screenshot C:/path/shot.png   # then Read the PNG
build/debug/vkplay.exe --selftest # visible window: resize, minimise, restore, close
build/debug/vkplay.exe            # interactive window, Esc closes
build/debug/vkplay.exe --help     # all options and the list of scenes
```

From Git Bash: `powershell -NoProfile -ExecutionPolicy Bypass -File scripts/build.ps1 -Test`.

- `--screenshot` uses a hidden window, renders `--frames` frames (default 3)
  at `--size` (default 1280x720) with a fixed 1/60 s time step, and exits.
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

## Two halves

`src/base` is the foundation. It owns the window, the GPU context, the
swapchain, synchronisation, screenshots and the self-test, and knows
nothing about any scene. `src/scenes` is the project side: one folder per
scene, each with its own code, shaders and tests. `src/main.cpp` looks the
scene up by name and hands it to `app_run`.

A scene implements `Scene` (`src/base/scene.h`): `create`, `draw`,
`destroy`. Each frame it gets a command buffer and the display image as a
colour attachment (layout `COLOR_ATTACHMENT_OPTIMAL`, contents undefined)
and records its own Vulkan calls; it must fill the whole image. The
foundation does the barriers around it, blits the image to the window and
reads it back for screenshots.

Adding a scene `foo`:

1. `src/scenes/foo/` with `foo_scene.{h,cpp}` (a `make_foo_scene()`
   factory), its `.slang` shaders, an image check, and a `CMakeLists.txt`
   modelled on `src/scenes/triangle/CMakeLists.txt`.
2. `add_subdirectory(foo)` in `src/scenes/CMakeLists.txt`.
3. One entry in `src/scenes/scenes.cpp`.

Anything two scenes need goes into `src/base`, not from one scene into
another.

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
- Nothing may wait for keyboard input; every run Claude starts must end by
  itself.
- Commit locally as each step works. There is no remote.

## Layout

| Path | What |
|------|------|
| `src/main.cpp` | Parse options, pick the scene, call `app_run` |
| `src/base/app.*` | Window, main loop, screenshot mode |
| `src/base/presenter.*` | Per-frame command buffers and sync; acquire → record → blit → present |
| `src/base/swapchain.*` | Create / recreate / destroy the swapchain |
| `src/base/display_image.*` | The offscreen image scenes draw into (`R8G8B8A8_SRGB`), pixel read-back |
| `src/base/scene.h` | The `Scene` interface and `SceneFrame` |
| `src/base/gpu.*` | Instance, validation, GPU selection, device, queue, VMA allocator, `gpu_run_commands` |
| `src/base/shader.*`, `vk_util.*` | `shader_load`; `image_barrier` |
| `src/base/selftest.*` | The `--selftest` script |
| `src/base/options.*`, `log.*`, `image_io.*`, `platform.*` | Command line, logging, PNG writing, executable directory |
| `src/base/tests/` | Unit tests of the foundation |
| `src/scenes/scenes.*` | The list of scenes by name |
| `src/scenes/triangle/` | Step 0: `triangle_scene.cpp`, `triangle.slang`, `check_triangle.cpp` (asserts the PNG) |
| `tests/` | `run_expect.cmake` (exit code + output check), `build_env_test.ps1` |
| `cmake/Shaders.cmake` | `vkplay_compile_shaders` |
| `docs/superpowers/specs`, `plans` | Design and plan per roadmap step |

## Known gaps (from the step-0 review, not yet fixed)

- The self-test asserts frame count and phase only, not that the swapchain
  size actually changed or that a minimised window was seen.
- Screenshot mode has no time limit of its own.
- `--gpu 2000` is read as an index, so it does not match the RTX 2000 by name.
- Some Vulkan results are unchecked (`vkAllocateCommandBuffers` in
  `gpu_run_commands`, begin/end command buffer).
- The swapchain falls back silently to a non-sRGB format if no sRGB one is offered.
- `Shaders.cmake` tracks only the entry `.slang`; add `-depfile` once
  shaders import modules.
- No `glfwSetErrorCallback`; interactive `scene_time` jumps after a pause;
  all tests share one `vkplay.log`; a bad screenshot path is only noticed
  after rendering.

## Machine

Windows 11, NVIDIA RTX 2000 Ada Laptop GPU (8 GB, hardware ray tracing),
Intel Arc integrated GPU as second device. The discrete GPU is picked by
default; `--gpu <index|name>` overrides, `--list-gpus` shows both.
RenderDoc is installed for frame inspection.

## Roadmap

| Step | What | Status |
|------|------|--------|
| 0 | Toolchain, self-checking loop, triangle | done (tag `step-0-foundation`) |
| 1 | Interactive core: meshes, depth, fly camera, textures, Dear ImGui | next (design in `docs/superpowers/specs`) |
| 2 | Real scenes, rasterized: glTF, physically based materials, one table of all textures, HDR rendering with tone mapping, G-buffer with motion vectors; GPU timers and a benchmark mode | |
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
