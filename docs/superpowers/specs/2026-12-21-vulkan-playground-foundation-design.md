# Vulkan playground — foundation design

Date: 2026-12-21
Status: awaiting approval

## Intent

Philipp wants to see how far we can get, starting from the very basics (a
triangle) and climbing to photo-realistic scenes, using plain Vulkan and
building mostly by "vibe coding" with Claude. He asked Claude to set up
everything Claude needs to do that.

"Efficiently" is read as both: little wasted effort on the way up, and
real-time rendering on this laptop's GPU. (Claude's reading; not yet
confirmed by Philipp.)

This document covers the **foundation** only: toolchain, project skeleton,
the loop that lets Claude build, run and look at the result unaided, and
the first triangle. The later steps are listed as a roadmap; each gets its
own short design when we reach it.

## The machine (checked 2026-12-21)

- Windows 11 Pro, PowerShell as primary shell, Git installed, winget available.
- NVIDIA RTX 2000 Ada Laptop GPU, 8 GB VRAM, driver 597.01, Vulkan 1.4.
- Intel Arc Pro integrated GPU, Vulkan 1.4.
- Both GPUs expose `VK_KHR_ray_tracing_pipeline`, `VK_KHR_acceleration_structure`,
  `VK_KHR_ray_query`, `VK_EXT_mesh_shader`.
- Vulkan runtime (loader, `vulkaninfo`) present. An OBS capture layer is
  registered and prints a harmless loader warning.
- Visual Studio Community 2026 (18.13) at
  `C:\Program Files\Microsoft Visual Studio\18\Community`, **without** the C++
  workload: no MSVC toolset, no Windows SDK.
- Not installed: CMake, Ninja, Vulkan SDK, RenderDoc.
- `C:\misc\vulkan-test` is empty and not a git repository.

## Goals

1. One command, run from a plain PowerShell (not a VS developer prompt),
   configures and builds the project.
2. The program opens a window showing a coloured triangle rendered on the
   NVIDIA GPU, survives resize and minimise, and exits cleanly.
3. Claude can check its own work without Philipp: a command-line mode renders
   a fixed number of frames, writes a PNG, and exits; validation-layer
   messages are captured and turn into a failing exit code.
4. A fresh Claude session can pick the project up from `CLAUDE.md` alone
   (how to build, run, take a screenshot, where things live).
5. The skeleton is shaped for where we are going (path tracing), so the
   later steps add to it rather than rewrite it.

## Non-goals

- No engine: no scene graph, entity system, editor or asset pipeline.
- Windows only for now. Nothing should deliberately block other platforms,
  but none are tested.
- No legacy Vulkan paths (render passes, framebuffers, old-style
  synchronisation). Vulkan 1.4 is the floor.
- No multi-GPU rendering.
- Nothing beyond the triangle in this step: no meshes, textures, camera or UI.

## Anti-goals

- Wrapper libraries that hide Vulkan (vk-bootstrap, engine frameworks,
  vulkan.hpp's RAII layer). Philipp asked for pure Vulkan; the calls should
  be visible in our own code.
- A loop where Claude has to ask "does it look right?". If Claude cannot see
  the output itself, the setup has failed.
- Boilerplate that grows faster than understanding. Our own helpers are
  fine, but small and readable; each file should fit in one sitting.

## Constraints

- Installing the C++ workload, CMake and the Vulkan SDK needs administrator
  rights. Philipp's account is an administrator running with a filtered
  token (checked), so each install raises a UAC consent prompt that he has
  to click; no password, but he must be at the keyboard.
- Claude starts the installers and verifies each one afterwards (tool on
  PATH, version reported). Installs run first and together, so Philipp's
  attention is needed once, at the start. If a prompt is declined or times
  out, Claude stops and says so rather than working around it.
- **Approving this document approves these system-wide installs**: the VS
  C++ workload (several GB), CMake, Ninja, the Vulkan SDK and RenderDoc.
- 8 GB VRAM bounds later scene sizes (relevant to the roadmap, not to this step).
- Claude runs commands non-interactively: nothing may wait for keyboard
  input, and a windowed run started by Claude must end by itself.

## Approaches

How to climb from triangle to photo-real:

1. **Classic rasterizer ladder.** Meshes, PBR, shadow maps, image-based
   lighting, screen-space reflections and ambient occlusion. Every step is a
   separate approximation of light transport: the most code for the least
   realism, and much of it is thrown away once ray tracing arrives.
2. **Ray tracing as the destination (chosen).** A short rasterizer stretch
   for the basics, then hardware ray tracing with a progressive path tracer.
   One algorithm gives shadows, reflections and bounce light, so it is the
   shortest route to photo-real images. Cost: noise while the camera moves;
   making it real-time (denoising, better sampling) is the later work.
3. **Hybrid from the start.** Rasterize, and ray trace only shadows,
   reflections and bounce light. Fastest at runtime, but two renderers
   tangled together and no reference image to judge correctness against.

Philipp handed the how to Claude; Claude picked 2. Hybrid techniques can
return later as optimisations measured against the path tracer.

## Decisions (all Claude's calls)

**Toolchain**
- Compiler: MSVC, by adding "Desktop development with C++"
  (`Microsoft.VisualStudio.Workload.NativeDesktop`, with recommended
  components) to the existing VS 2026 install. Reuses what is there instead
  of adding a second compiler.
- Build: CMake + Ninja, installed standalone via winget
  (`Kitware.CMake`, `Ninja-build.Ninja`) so they are on PATH. CMake presets
  for Debug and Release. A wrapper script loads the MSVC environment so the
  build works from a plain shell.
- Vulkan SDK via winget (`KhronosGroup.VulkanSDK`, currently 1.4.370):
  validation layers, `slangc`, headers.
- RenderDoc via winget (`BaldurKarlsson.RenderDoc`) for frame inspection.
  Mostly for Philipp; cheap to add now.

**Language and libraries**
- C++20. Plain Vulkan C API (designated initialisers keep it readable),
  loaded through `volk`.
- GLFW (window, input), GLM (maths), VMA (GPU memory), stb_image_write (PNG).
- Third-party code is fetched by CMake `FetchContent` at pinned versions.
  No package manager to install or maintain.
- Shaders in **Slang**, compiled to SPIR-V at build time by the SDK's
  `slangc`. Slang's modules will matter once material and sampling code is
  shared between shaders; GLSL would mean a rewrite at that point.

**Vulkan baseline**
- Vulkan 1.4, dynamic rendering, synchronization2. No fallbacks.
- Pick the discrete GPU by default; `--gpu <index|name>` overrides.
- Validation layers on in Debug builds and whenever `--validate` is given.

**Shape of the renderer**
- The scene is drawn into an offscreen colour image, which is then copied
  to the swapchain. Screenshots read the offscreen image. This is the shape
  a path tracer needs anyway (its accumulation image takes that place).
- One program that grows step by step, with a git tag per roadmap step,
  rather than a folder of separate sample programs.

**Claude's feedback loop**
- `--screenshot <file.png>` with `--frames <n>` and `--size <w>x<h>`:
  hidden window, fixed time step, render n frames, write the PNG, exit.
- `--selftest`: a visible window that resizes, minimises, restores and
  closes itself on a script, then exits. This is how the swapchain
  recreation path gets checked without Philipp. It is the one addition
  beyond "just a triangle", and it is small.
- Every validation message goes to the log. Validation **errors** make the
  process exit non-zero; warnings and performance warnings are logged only.
- Two smoke tests (CTest). The first runs the screenshot mode and checks:
  exit code 0, no validation errors, and the image actually contains the
  triangle (not a single flat colour). The second runs `--selftest` and
  checks exit code 0 and no validation errors.

**Housekeeping**
- `git init`, `.gitignore`, and commits as each working step lands.
  Approving this document is taken as approval for Claude to commit locally
  in this repo (no pushing; there is no remote).
- `CLAUDE.md` with the build, run and screenshot commands and the layout.

## Done when

- Clean checkout → one command → build succeeds.
- Running the program shows a coloured triangle on the NVIDIA GPU.
- `--selftest` resizes, minimises, restores and closes with no validation
  errors and exit code 0.
- The screenshot mode produces a PNG that Claude has opened and looked at.
- Both smoke tests pass.
- `CLAUDE.md` describes the loop.

## Left to the builder

- File and module layout under `src/`, names, the project/executable name.
- Exact pinned versions of the fetched libraries.
- How the wrapper script finds and loads the MSVC environment.
- Swapchain format and present mode, frames-in-flight count, log format.
- How the smoke test inspects the PNG.

## Roadmap (context, not part of this step)

| Step | What | Result |
|------|------|--------|
| 0 | Foundation (this document) | Triangle, self-checking loop |
| 1 | Meshes, depth, fly camera, textures, Dear ImGui | A textured model you can fly around |
| 2 | glTF scenes with physically based materials, rasterized | Sponza / Damaged Helmet as a preview view |
| 3 | Ray tracing bring-up: acceleration structures, primary rays, hard shadows | First ray-traced frame |
| 4 | Path tracer: PBR materials, HDR environment light, importance sampling, accumulation, tone mapping | First photo-real stills |
| 5 | Real-time: denoising, reprojection, smarter light sampling | Photo-real while moving |
| 6 | Beyond: larger scenes, many lights, volumes, upscaling | As far as 8 GB takes us |
