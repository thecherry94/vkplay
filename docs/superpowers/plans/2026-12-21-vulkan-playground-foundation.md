# Vulkan Playground Foundation Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A plain-Vulkan program `vkplay` that draws a coloured triangle, plus the toolchain and the build–run–look loop Claude needs to keep developing it unaided.

**Architecture:** One executable. The scene is drawn into an offscreen "display image" (`R8G8B8A8_SRGB`), which is blitted to the swapchain; screenshots read the display image. Small free-function modules (`gpu`, `swapchain`, `renderer`, `app`) hold the Vulkan calls directly, with no wrapper library.

**Tech Stack:** C++20, MSVC (VS 2026), CMake + Ninja, Vulkan 1.4 C API via volk, GLFW, GLM, VMA, stb_image / stb_image_write, Slang shaders compiled by `slangc`, CTest.

**Spec:** `docs/superpowers/specs/2026-12-21-vulkan-playground-foundation-design.md`

## Global Constraints

- Vulkan 1.4 is the floor. Dynamic rendering and synchronization2 only; no render passes, framebuffers or fallbacks.
- Plain Vulkan C API loaded through `volk`. No vk-bootstrap, no vulkan.hpp, no engine frameworks.
- C++20, MSVC, Windows only. Third-party code comes from CMake `FetchContent` at pinned tags or commits.
- Everything must run from a plain PowerShell started *before* the toolchain was installed: scripts reload `PATH` and `VULKAN_SDK` from the registry and load the MSVC environment themselves.
- Nothing may wait for keyboard input; every run Claude starts ends by itself.
- Validation errors make the process exit non-zero; warnings and performance warnings are only logged.
- Exit codes: `0` ok, `1` runtime failure, `2` bad command line, `3` validation errors were reported.
- Defaults: window and image size `1280x720`, `--frames 3`.
- Each source file stays small enough to read in one sitting.
- Commits are local only. Every commit message ends with:
  ```
  Co-Authored-By: Claude Fable 5.2 <noreply@anthropic.com>
  Claude-Session: https://claude.ai/code/session_01MyADyvfuQpqECWPvCPgYdb
  ```

## Review Focus

Conditions the spec implies but does not spell out, most likely first. Each has a test in the task named.

1. Window minimised (framebuffer `0x0`): no swapchain creation at zero size, no busy loop, rendering resumes on restore. → Task 5, `selftest`.
2. Screenshot size different from, or larger than, the display: the PNG is exactly the requested size. → Task 4, `screenshot_4k`.
3. Program started from a directory other than the executable's: shaders are still found. → Task 4, `screenshot` runs with a different working directory.
4. Screenshot path that cannot be written (missing directory): exit `1` with a message naming the path, no crash. → Task 4, `screenshot_bad_path`.
5. `--gpu` selector that matches nothing, and malformed option values (`--size 0x0`, `--frames 0`, missing value, unknown flag): exit `1` listing the available GPUs, respectively exit `2` with usage. → Task 3, `gpu_not_found`; Task 2, `options` and `bad_usage`.

## File Structure

| File | Responsibility |
|------|----------------|
| `scripts/setup-toolchain.ps1` | Idempotent record of the system installs (winget packages, VS C++ workload) |
| `scripts/build.ps1` | Reload env, enter MSVC environment, configure, build, optionally test |
| `CMakeLists.txt`, `CMakePresets.json` | Targets, dependencies, presets `debug` and `release` (`build/<preset>`) |
| `cmake/Shaders.cmake` | `vkplay_compile_shaders(target ...)`: `.slang` → `<exe dir>/shaders/<name>.spv` |
| `src/main.cpp` | Parse options, call `app_run`, return its exit code |
| `src/options.{h,cpp}` | Command line → `Options` (pure, unit-tested) |
| `src/log.{h,cpp}` | Log to console and `vkplay.log` (working directory, truncated at start) |
| `src/gpu.{h,cpp}` | Instance, debug messenger, device selection, device, queue, VMA allocator |
| `src/renderer.{h,cpp}` | Display image, triangle pipeline, draw recording, pixel read-back |
| `src/image_io.{h,cpp}` | `write_png` |
| `src/swapchain.{h,cpp}` | Create, recreate, destroy the swapchain |
| `src/app.{h,cpp}` | Window, frame loop, screenshot mode, self-test script |
| `shaders/triangle.slang` | Entry points `vs_main`, `fs_main` |
| `tests/test_options.cpp` | Unit tests for `parse_options` |
| `tests/check_image.cpp` | Test tool: asserts a PNG's size and that it shows the triangle |
| `tests/run_expect.cmake` | Test helper: run a command, assert exit code and output regex |
| `CLAUDE.md`, `.gitignore` | How to build, run, screenshot; layout |

---

### Task 1: Toolchain and build skeleton

**Files:**
- Create: `scripts/setup-toolchain.ps1`, `scripts/build.ps1`, `CMakeLists.txt`, `CMakePresets.json`, `.gitignore`, `src/main.cpp`

**Interfaces:**
- Produces: `scripts/build.ps1 [-Preset debug|release] [-Test] [-Clean]`, exit code = first failing step's code. Executable at `build/<preset>/vkplay.exe`. CMake targets `vkplay` (exe) and `vkplay_core` (static library holding everything except `main.cpp`, so tests can link it).

- [ ] **Step 1: Wait for the installers and verify each one.** In a fresh process with `PATH` reloaded from the registry: `cmake --version`, `ninja --version`, `slangc -v`, `$env:VULKAN_SDK` set, `vswhere -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64` returns the VS 2026 path, `qrenderdoc.exe` exists. If one is missing, re-run that install; if a UAC prompt was declined, stop and report.
- [ ] **Step 2: Write `scripts/setup-toolchain.ps1`** with the exact commands that were run (winget ids `Ninja-build.Ninja`, `Kitware.CMake`, `KhronosGroup.VulkanSDK`, `BaldurKarlsson.RenderDoc`; VS installer `modify --add Microsoft.VisualStudio.Workload.NativeDesktop --includeRecommended --passive --norestart`), skipping anything already present.
- [ ] **Step 3: Write `scripts/build.ps1`.** Reload `PATH` and `VULKAN_SDK` from Machine + User registry environment, locate VS with `vswhere`, enter the x64 MSVC environment, then `cmake --preset`, `cmake --build --preset`, and with `-Test` `ctest --preset --output-on-failure`.
- [ ] **Step 4: Write `CMakeLists.txt` and `CMakePresets.json`.** `find_package(Vulkan)` for headers only; `FetchContent` for volk (tag matching the installed SDK version), GLFW, GLM, VMA, stb. Warnings `/W4`. `enable_testing()`.
- [ ] **Step 5: Write `src/main.cpp`** that initialises volk and prints the loader's instance version.
- [ ] **Step 6: Verify.** Run: `scripts/build.ps1 -Preset debug` then `build/debug/vkplay.exe`. Expected: build exit 0; output contains `Vulkan 1.4`.
- [ ] **Step 7: Commit** (`chore: toolchain scripts and build skeleton`).

### Task 2: Options and logging

**Files:**
- Create: `src/options.h`, `src/options.cpp`, `src/log.h`, `src/log.cpp`, `tests/test_options.cpp`, `tests/run_expect.cmake`
- Modify: `CMakeLists.txt`, `src/main.cpp`

**Interfaces:**
- Produces:
  ```cpp
  struct Options {
      uint32_t width = 1280, height = 720;
      uint32_t frames = 3;
      std::string screenshot_path;   // empty = not screenshot mode
      std::string gpu;               // empty = auto; all digits = index; else case-insensitive substring
      bool validate = false, selftest = false, list_gpus = false, help = false;
  };
  struct ParseResult { Options options; std::string error; };   // error empty = ok
  ParseResult parse_options(std::span<const char* const> args); // args without argv[0]
  const char* usage_text();

  enum class LogLevel { Info, Warn, Error };
  void log_open(const std::filesystem::path& file);
  void log(LogLevel level, std::string_view message);
  ```
- `tests/run_expect.cmake`, invoked as `cmake -DCMD="a;b;c" -DEXPECT_CODE=<n> [-DEXPECT_REGEX=<re>] [-DWORKDIR=<dir>] -P run_expect.cmake`: fails unless the exit code equals `EXPECT_CODE` and combined output matches `EXPECT_REGEX`.

- [ ] **Step 1: Write the failing tests** in `tests/test_options.cpp` (own `CHECK` macro that works in Release; `main` returns the failure count):
  - no arguments → defaults above, `error` empty
  - `--size 800x600` → `800`, `600`; `--size 3840x2160` accepted
  - `--frames 10` → `10`
  - `--screenshot out.png`, `--gpu nvidia`, `--gpu 1`, `--validate`, `--selftest`, `--list-gpus`, `--help` set their fields
  - each of these yields a non-empty `error`: `--size 0x0`, `--size 12`, `--size axb`, `--frames 0`, `--frames -1`, `--frames`, `--screenshot`, `--bogus`, `--screenshot a.png --selftest`
- [ ] **Step 2: Run** `scripts/build.ps1 -Test`. Expected: build fails, `parse_options` undefined.
- [ ] **Step 3: Implement** `parse_options`, `usage_text`, `log_open`, `log`. `main` prints usage and returns `0` for `--help`; prints the error plus usage to stderr and returns `2` on a parse error.
- [ ] **Step 4: Add CTest entries** `options` (the unit test) and `bad_usage` (`vkplay --bogus`, `EXPECT_CODE=2`, `EXPECT_REGEX=Usage`).
- [ ] **Step 5: Run** `scripts/build.ps1 -Test`. Expected: `options` and `bad_usage` pass.
- [ ] **Step 6: Commit** (`feat: command-line options and logging`).

### Task 3: GPU context

**Files:**
- Create: `src/gpu.h`, `src/gpu.cpp`
- Modify: `CMakeLists.txt`, `src/main.cpp`

**Interfaces:**
- Consumes: `Options`, `log`.
- Produces:
  ```cpp
  struct Gpu {
      VkInstance instance; VkDebugUtilsMessengerEXT messenger;
      VkPhysicalDevice physical; VkDevice device;
      uint32_t queue_family; VkQueue queue;      // one queue: graphics + present
      VmaAllocator allocator; std::string name;
  };
  struct GpuDesc { bool validate; std::string selector; };
  bool gpu_create(const GpuDesc& desc, Gpu& out);   // logs the reason on failure
  void gpu_destroy(Gpu& gpu);
  uint32_t validation_error_count();
  ```
- Behaviour pinned:
  - `gpu_create` logs one line per physical device and then `selected: <name>`.
  - A device qualifies if it reports API ≥ 1.4, has `VK_KHR_swapchain`, and has a queue family with graphics and presentation support (`glfwGetPhysicalDevicePresentationSupport`). Auto-selection prefers discrete, then integrated.
  - A selector that matches no qualifying device fails and logs the list of devices.
  - Validation is on when `desc.validate` is true; `main` sets it in Debug builds or with `--validate`. If `--validate` was given explicitly and the layer is missing, fail; in a Debug build without the flag, warn and continue.
  - The messenger logs every message; only `ERROR` severity increments `validation_error_count()`.

- [ ] **Step 1: Add the failing CTest entries:** `list_gpus` (`vkplay --list-gpus`, `EXPECT_CODE=0`, `EXPECT_REGEX=selected: `) and `gpu_not_found` (`vkplay --gpu no-such-gpu --list-gpus`, `EXPECT_CODE=1`, `EXPECT_REGEX=no-such-gpu`).
- [ ] **Step 2: Run** `scripts/build.ps1 -Test`. Expected: both fail.
- [ ] **Step 3: Implement** `gpu_create` / `gpu_destroy`. Enable Vulkan 1.3 features `dynamicRendering` and `synchronization2`. `main`: `glfwInit`, `gpu_create`, return `1` on failure; with `--list-gpus` destroy and return `0`. At exit, return `3` if `validation_error_count() > 0`.
- [ ] **Step 4: Run** `scripts/build.ps1 -Test`. Expected: all tests pass; `list_gpus` output shows the NVIDIA device selected.
- [ ] **Step 5: Commit** (`feat: Vulkan instance, device selection and validation`).

### Task 4: Triangle to an image, screenshot mode

**Files:**
- Create: `cmake/Shaders.cmake`, `shaders/triangle.slang`, `src/renderer.h`, `src/renderer.cpp`, `src/image_io.h`, `src/image_io.cpp`, `src/app.h`, `src/app.cpp`, `tests/check_image.cpp`
- Modify: `CMakeLists.txt`, `src/main.cpp`

**Interfaces:**
- Consumes: `Gpu`, `Options`, `log`, `validation_error_count`.
- Produces:
  ```cpp
  struct Renderer;   // display image (R8G8B8A8_SRGB) + view, pipeline, layout, extent
  bool renderer_create(Gpu& gpu, VkExtent2D extent, Renderer& out);
  bool renderer_resize(Gpu& gpu, Renderer& r, VkExtent2D extent);
  void renderer_draw(Renderer& r, VkCommandBuffer cmd);   // leaves the display image in TRANSFER_SRC_OPTIMAL
  bool renderer_read_pixels(Gpu& gpu, Renderer& r, std::vector<uint8_t>& rgba);   // width*height*4, tightly packed
  void renderer_destroy(Gpu& gpu, Renderer& r);

  bool write_png(const std::filesystem::path& file, uint32_t width, uint32_t height, const uint8_t* rgba);
  int  app_run(const Options& options);   // process exit code
  ```
- Values pinned:
  - Shader: no vertex buffer; positions from the vertex index: `(0, -0.5)`, `(0.5, 0.5)`, `(-0.5, 0.5)` in clip space, colours red, green, blue (linear).
  - Clear colour linear `(0.02, 0.02, 0.03, 1)`, which reads back as about `(39, 39, 48)`.
  - `slangc` flags: `-target spirv -profile spirv_1_6 -fvk-use-entrypoint-name`; one `.spv` per `.slang`, written to `<exe dir>/shaders/`. Shaders are located relative to the executable, not the working directory.
  - `check_image <file> <width> <height>` exits `0` only if: the size matches; the four corner pixels are within ±3 of `(39, 39, 48)`; the pixel at `(0.5w, 0.5h)` differs from the background by more than 30 in some channel; the pixel at `(0.5w, 0.3h)` is red-dominant, at `(0.7w, 0.725h)` green-dominant, at `(0.3w, 0.725h)` blue-dominant.

- [ ] **Step 1: Write `tests/check_image.cpp`** (stb_image) and add the failing CTest entries, all with `--validate`:
  - `screenshot`: `vkplay --validate --screenshot <test-out>/shot.png`, working directory `<build>/test-out` (not the exe's directory), `EXPECT_CODE=0`
  - `screenshot_content`: `check_image <test-out>/shot.png 1280 720`, depends on `screenshot` (CTest fixture)
  - `screenshot_4k`: same pair with `--size 3840x2160` and `check_image ... 3840 2160`
  - `screenshot_bad_path`: `--screenshot <test-out>/no-such-dir/x.png`, `EXPECT_CODE=1`, `EXPECT_REGEX=no-such-dir`
- [ ] **Step 2: Run** `scripts/build.ps1 -Test`. Expected: the new tests fail.
- [ ] **Step 3: Write `cmake/Shaders.cmake` and `shaders/triangle.slang`.** Confirm the flags against `slangc -h` from the installed SDK.
- [ ] **Step 4: Implement `renderer.*` and `image_io.*`.** One graphics pipeline using dynamic rendering, dynamic viewport and scissor.
- [ ] **Step 5: Implement `app_run` for screenshot mode:** create `Gpu` and `Renderer` at the requested size, render `options.frames` frames with one-shot command buffers, read back, `write_png`, return `1` if writing fails, `3` if validation errors were counted, else `0`. `main` delegates everything after option parsing to `app_run`; without `--screenshot` it logs "windowed mode not implemented yet" and returns `1` until Task 5.
- [ ] **Step 6: Run** `scripts/build.ps1 -Test`. Expected: all tests pass.
- [ ] **Step 7: Look at the result.** Open `build/debug/test-out/shot.png` with the Read tool and confirm a red/green/blue triangle on a dark background.
- [ ] **Step 8: Commit** (`feat: triangle rendered offscreen with screenshot mode`).

### Task 5: Window, swapchain, self-test, docs

**Files:**
- Create: `src/swapchain.h`, `src/swapchain.cpp`, `CLAUDE.md`
- Modify: `src/app.cpp`, `CMakeLists.txt`

**Interfaces:**
- Consumes: everything above.
- Produces:
  ```cpp
  struct Swapchain {
      VkSwapchainKHR handle = VK_NULL_HANDLE; VkFormat format; VkExtent2D extent;
      std::vector<VkImage> images; std::vector<VkImageView> views;
  };
  bool swapchain_create(Gpu& gpu, VkSurfaceKHR surface, VkExtent2D desired, Swapchain& sc);   // reuses and then destroys sc.handle as oldSwapchain
  void swapchain_destroy(Gpu& gpu, Swapchain& sc);
  ```
- Behaviour pinned:
  - Frame: acquire → `renderer_draw` → blit display image to the swapchain image (linear filter) → present. Out-of-date or suboptimal results, and framebuffer-size changes, recreate the swapchain and call `renderer_resize`.
  - Windowed mode: the display image follows the framebuffer size. Screenshot mode: hidden window, display image stays at `--size` whatever the swapchain extent, same frame path including present.
  - While the framebuffer is `0x0`, the loop waits for events and renders nothing.
  - `app` keeps a scene time. In screenshot and self-test modes it advances by exactly 1/60 s per frame, otherwise by the measured frame time. Nothing uses it yet; it exists so later animated scenes stay reproducible in screenshots.
  - `--selftest`: visible window, in this order: 30 frames at `1280x720`, resize to `800x600`, 30 frames, resize to `1600x900`, 30 frames, minimise, wait about half a second, restore, 30 frames, close. Returns `1` if fewer than 120 frames were presented in total, `3` on validation errors, else `0`.
  - Closing the window returns `0`.

- [ ] **Step 1: Add the failing CTest entry** `selftest`: `vkplay --validate --selftest`, `EXPECT_CODE=0`, timeout 60 s.
- [ ] **Step 2: Run** `scripts/build.ps1 -Test`. Expected: `selftest` fails ("windowed mode not implemented yet").
- [ ] **Step 3: Implement `swapchain.*`** and the windowed frame loop, per-frame sync and the self-test script in `app.cpp`.
- [ ] **Step 4: Run** `scripts/build.ps1 -Test`, then `scripts/build.ps1 -Preset release -Test`. Expected: every test passes in both presets; `vkplay.log` contains no validation errors.
- [ ] **Step 5: Write `CLAUDE.md`:** the build, test, run and screenshot commands; the "render, then Read the PNG" loop; exit codes; file layout; the roadmap table from the spec with step 0 marked done.
- [ ] **Step 6: Final check against the spec's "Done when" list,** including opening a fresh screenshot.
- [ ] **Step 7: Commit** (`feat: window, swapchain and self-test`) and tag `step-0-foundation`.
