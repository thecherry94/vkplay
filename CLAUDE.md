# vkplay — plain-Vulkan playground

Goal: climb from a triangle to real-time photo-realistic rendering, one
step at a time, in plain Vulkan. Mostly built by Claude; Philipp steers.

## The loop

Build, render to a PNG, look at the PNG. Never ask Philipp "does it look
right?" — check it yourself.

```powershell
scripts/build.ps1                 # debug build (works from any PowerShell)
scripts/build.ps1 -Test           # build + all tests
scripts/build.ps1 -Preset release -Test
build/debug/vkplay.exe --validate --screenshot C:/path/shot.png   # then Read the PNG
build/debug/vkplay.exe --selftest # visible window: resize, minimise, restore, close
build/debug/vkplay.exe            # interactive window, Esc closes
```

From Git Bash: `powershell -NoProfile -ExecutionPolicy Bypass -File scripts/build.ps1 -Test`.

- `--screenshot` uses a hidden window, renders `--frames` frames (default 3)
  at `--size` (default 1280x720) with a fixed 1/60 s time step, and exits.
- Exit codes: `0` ok, `1` runtime failure, `2` bad command line,
  `3` validation errors were reported. Treat `3` as a failed run.
- Each run writes `vkplay.log` into the working directory. Validation
  messages are prefixed `vulkan:`.
- Set `DISABLE_VULKAN_OBS_CAPTURE=1` to silence the OBS layer's loader
  warnings (the tests do this).
- A fresh machine: `scripts/setup-toolchain.ps1` (needs UAC, Visual Studio closed).

## Rules

- Vulkan 1.4 is the floor: dynamic rendering and synchronization2 only. No
  render passes, framebuffers or fallbacks for older drivers.
- Plain Vulkan C API through `volk`. No vk-bootstrap, no vulkan.hpp, no
  engine frameworks. Our own helpers stay small and readable.
- C++20, MSVC, CMake + Ninja. Third-party code via `FetchContent` at pinned
  versions (see `CMakeLists.txt`). `volk`'s tag follows the installed SDK.
- Shaders are Slang (`shaders/*.slang`), compiled by `slangc` at build time
  to `<exe dir>/shaders/<name>.spv`; entry points keep their names.
  Add new files to `vkplay_compile_shaders(...)` in `CMakeLists.txt`.
- Test first: add the failing test (CTest entry, unit test or image check),
  watch it fail, then implement.
- Nothing may wait for keyboard input; every run Claude starts must end by
  itself.
- Commit locally as each step works. There is no remote.

## Layout

| Path | What |
|------|------|
| `src/main.cpp` | Parse options, call `app_run` |
| `src/options.*` | Command line → `Options` (pure, unit-tested) |
| `src/log.*` | `log_info` / `log_warn` / `log_error` to console and `vkplay.log` |
| `src/gpu.*` | Instance, validation messenger, GPU selection, device, queue, VMA allocator, `gpu_run_commands` |
| `src/renderer.*` | Display image (`R8G8B8A8_SRGB`), pipeline, `renderer_draw`, pixel read-back |
| `src/swapchain.*` | Create / recreate / destroy the swapchain |
| `src/app.*` | Window, frame loop (acquire → draw → blit → present), screenshot mode, self-test |
| `src/image_io.*`, `src/platform.*` | PNG writing; executable directory |
| `shaders/` | Slang shaders |
| `tests/` | `test_options.cpp`, `check_image.cpp` (PNG assertions), `run_expect.cmake` (exit code + output check) |
| `docs/superpowers/specs`, `plans` | Design and plan per roadmap step |

The scene is always drawn into the renderer's offscreen display image and
then blitted to the swapchain; screenshots read the display image. A path
tracer's accumulation and tone-mapping will feed that same image.

`tests/check_image.cpp` asserts the step-0 triangle. When the scene
changes, change that check (or add a new one) in the same commit.

## Machine

Windows 11, NVIDIA RTX 2000 Ada Laptop GPU (8 GB, hardware ray tracing),
Intel Arc integrated GPU as second device. The discrete GPU is picked by
default; `--gpu <index|name>` overrides, `--list-gpus` shows both.
RenderDoc is installed for frame inspection.

## Roadmap

| Step | What | Status |
|------|------|--------|
| 0 | Toolchain, self-checking loop, triangle | done (tag `step-0-foundation`) |
| 1 | Meshes, depth, fly camera, textures, Dear ImGui | next |
| 2 | glTF scenes with physically based materials, rasterized | |
| 3 | Ray tracing bring-up: acceleration structures, primary rays, hard shadows | |
| 4 | Path tracer: PBR materials, HDR environment light, importance sampling, accumulation, tone mapping | |
| 5 | Real-time: denoising, reprojection, smarter light sampling | |
| 6 | Larger scenes, many lights, volumes, upscaling | |

Each step gets its own short design in `docs/superpowers/specs` before it
is built.
