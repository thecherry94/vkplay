# Step 1 — Interactive Core Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Textured, depth-tested, lit meshes under a fly camera with a Dear ImGui panel, built as reusable `src/base` modules, plus the book format and the chapters for steps 0 and 1.

**Architecture:** Pure maths and data (camera, mesh generators, option parsing) are separate from Vulkan code and unit-tested. GPU helpers (buffer, image/texture, pipeline, mesh upload, UI) are small free-function modules in `src/base`. The `Scene` interface grows by a few virtuals with defaults; the base owns the camera and the UI; the new scene `shapes` in `src/scenes/shapes` uses all of it. Chapters in `docs/book` refer to named regions of the real code, and a test keeps the references valid.

**Tech Stack:** C++20, MSVC, CMake + Ninja, Vulkan 1.4 via volk, GLFW 3.4, GLM 1.0.3, VMA 3.5.0, stb (image, image_write), Dear ImGui v1.93.1, Slang.

**Spec:** `docs/superpowers/specs/2026-12-21-step-1-meshes-camera-ui-design.md`

## Global Constraints

- Vulkan 1.4 floor: dynamic rendering and synchronization2 only; no render passes, framebuffers or fallbacks.
- Plain Vulkan C API through `volk`; no vk-bootstrap, vulkan.hpp or engine frameworks.
- Third-party code via `FetchContent` at pinned versions; Dear ImGui at tag `v1.93.1`.
- Includes are written from `src/`: `"base/camera.h"`.
- Shaders are Slang, next to their scene, compiled at build time; `.spv` names unique across scenes.
- Test first: add the failing test, watch it fail, then implement.
- Nothing may wait for keyboard input; every run must end by itself.
- Commit locally as each task works; no remote. Commit messages end with the two trailer lines given by the session.
- Build and test command: `powershell -NoProfile -ExecutionPolicy Bypass -File scripts/build.ps1 -Test` (add `-Preset release` for release).
- Conventions: right-handed, +Y up, metres; yaw 0 looks along −Z; positive yaw turns left, positive pitch looks up; degrees; reversed depth (near = 1, far = 0), infinite far plane, near 0.1 m, `VK_FORMAT_D32_SFLOAT`, compare `GREATER_OR_EQUAL`, clear 0; Y flip in the projection matrix, positive viewport height; meshes counter-clockwise from outside, back faces culled; colour textures `R8G8B8A8_SRGB` with full mip chain, trilinear, 16× anisotropy.
- GLM matrices are copied to shaders unchanged: `slangc` gets `-matrix-layout-column-major`, shaders write `mul(M, v)`.
- Book: chapters never paste code; they use `{{code: <path>#<region>}}`, `{{file: <path>}}`, `{{figure: <path under docs/book>}}`. Regions are marked `// book-begin: <name>` / `// book-end: <name>` (`#` instead of `//` in CMake). A mistake that teaches something goes into the chapter's *What went wrong* in the same commit as its fix.
- Dear ImGui's Vulkan backend API changes between releases: read `backends/imgui_impl_vulkan.h` of the fetched tag before writing against it.

## Review Focus

1. Resize and minimise while a depth buffer and the UI exist: no validation errors, no stale image use. Pinned by `selftest` running `shapes` with the UI on (Tasks 5 and 6).
2. Malformed `--camera` (too few or too many numbers, text, pitch outside ±90): exit code 2 with a message. Pinned by unit tests in Task 2.
3. Image shapes other than 16:9 (`--size 400x900`, `--size 64x64`): correct aspect, nothing stretched. Pinned by `shapes_tall` in Task 5 (world points still land on the right pixels).
4. Texture file missing while the assets folder exists: exit code 1 naming the file, no crash. Pinned by `shapes_missing_texture` in Task 5.
5. A long pause between frames: the fly camera must not jump. Pinned by `clamp_time_step` unit test in Task 2 and its use in Task 3.

---

### Task 1: Book format, reference check, step-0 chapters

**Files:**
- Create: `docs/book/README.md`, `docs/book/toc.md`, `docs/book/00-foundation/01-the-loop.md`, `02-instance-and-device.md`, `03-frames-and-swapchain.md`, `04-first-triangle.md`, `05-validation-as-a-test.md`, `docs/book/figures/00-triangle.png`
- Create: `tests/book_check.cmake`
- Modify: `CMakeLists.txt` (test `book_references`), step-0 sources under `src/base` and `src/scenes/triangle` (region markers only)

**Interfaces:**
- Produces: the reference syntax and region markers from Global Constraints; `tests/book_check.cmake`, run as `cmake -DBOOK_DIR=<repo>/docs/book -DREPO_DIR=<repo> -P tests/book_check.cmake`, failing with one line per problem.

- [ ] **Step 1: Write `tests/book_check.cmake` and register CTest `book_references`.** It fails when: a `{{code: path#name}}` names a missing file or a file without both markers for `name`; a `{{file: …}}` or `{{figure: …}}` target is missing; a chapter (`docs/book/*/*.md`) is not listed in `toc.md`; a chapter lacks one of the headings `## Why`, `## The idea`, `## The details`, `## In our code`, `## Checking it`, `## What went wrong`, `## Further reading`.
- [ ] **Step 2: Write `docs/book/README.md` (the rules above, how figures are made) and `toc.md`, and `01-the-loop.md` with at least one `{{code: scripts/build.ps1#msvc-environment}}` reference whose markers do not exist yet.**
- [ ] **Step 3: Run the tests.** Expected: `book_references` FAILS naming `msvc-environment`.
- [ ] **Step 4: Add the markers; write the other four chapters with their markers.** Content per chapter:
  - `01-the-loop`: one-command build, `--screenshot`, exit codes, why the program must be checkable without a person. *What went wrong*: PATH growing on every build.
  - `02-instance-and-device`: volk, instance, layers, choosing a GPU, device features, queue, VMA. *What went wrong*: `shaderDrawParameters` missing for Slang's vertex index.
  - `03-frames-and-swapchain`: swapchain, frames in flight, fences and semaphores, acquire → record → blit → present, resize and minimise, `--selftest`.
  - `04-first-triangle`: dynamic rendering, pipeline state, Slang entry points, the offscreen display image and sRGB encoding. Figure `00-triangle.png` made with `vkplay --scene triangle --screenshot`.
  - `05-validation-as-a-test`: debug messenger, error counting, synchronisation validation, `--inject-error`. *What went wrong*: sync validation was off; exit-3 chain untested; the `WRITE_AFTER_WRITE` text versus the VUID name.
- [ ] **Step 5: Run the tests.** Expected: all pass (15).
- [ ] **Step 6: Commit** `docs: book format, reference check, step-0 chapters`.

### Task 2: Camera maths, fly controller, new options

**Files:**
- Create: `src/base/camera.h`, `src/base/camera.cpp`, `src/base/tests/test_camera.cpp`
- Modify: `src/base/options.h`, `src/base/options.cpp`, `src/base/tests/test_options.cpp`, `src/base/CMakeLists.txt`
- Create: `docs/book/01-interactive-core/01-camera.md`, `02-projection-reversed-z.md`

**Interfaces:**
- Produces (`base/camera.h`, GLM only, no Vulkan):

```cpp
struct CameraPose {
    glm::vec3 position = {0.0f, 1.5f, 4.0f};   // metres
    float yaw = 0.0f, pitch = 0.0f;            // degrees
    float fov_y = 60.0f;                       // degrees, vertical
};
glm::vec3 camera_forward(const CameraPose& pose);
glm::mat4 camera_view(const CameraPose& pose);                                   // built from rotations; pitch ±90 is valid
glm::mat4 camera_projection(float fov_y_degrees, float aspect, float near_plane = 0.1f);
bool parse_camera_pose(std::string_view text, CameraPose& pose);                 // "x,y,z,yaw,pitch"; keeps fov_y
std::string format_camera_pose(const CameraPose& pose);                          // same form, 2 decimals
struct FlyInput {
    glm::vec3 move = {};     // x right, y up (world), z forward; each in [-1, 1]
    glm::vec2 look = {};     // degrees this frame: x turns left, y looks up
    bool fast = false;       // 4x speed
};
void fly_camera_update(CameraPose& pose, const FlyInput& input, float speed, float dt);   // pitch clamped to ±89
float clamp_time_step(double seconds);                                           // into [0, 0.1]
```

- Produces (`Options`): `std::string camera;` (validated text, empty = scene's pose), `bool ui = false;`, `std::string assets;`.

- [ ] **Step 1: Write `test_camera.cpp` (same CHECK style as `test_options.cpp`) and register CTest `camera`.** Cases:
  - `forward_follows_yaw_and_pitch`: yaw 0 → (0,0,−1); yaw 90 → (−1,0,0); pitch 90 → (0,1,0).
  - `view_moves_world_opposite`: pose at (1,2,3), yaw 0: world (1,2,2) → view (0,0,−1).
  - `projection_is_reversed_and_infinite`: view-space (0,0,−0.1) → ndc z = 1; (0,0,−1e6) → ndc z in (0, 1e-6]; w = −z.
  - `projection_flips_y`: a view-space point with y > 0 has ndc y < 0.
  - `projection_respects_aspect`: at fov 90, aspect 2, view (2,1,−1) → ndc (1,−1).
  - `pose_round_trips`: `parse(format(p)) == p` for (−1.25, 0.5, 7, 135, −30).
  - `parse_rejects`: `"1,2,3,4"`, `"1,2,3,4,5,6"`, `"a,b,c,d,e"`, `"1,2,3,0,91"`, `""`, `"1,2,3,0,5 "` with trailing text.
  - `fly_moves_along_view`: yaw 90, move z = 1, speed 2, dt 0.5 → position x decreases by 1.
  - `fly_fast_is_4x`, `fly_pitch_is_clamped` (look.y = 500 → pitch 89).
  - `time_step_is_clamped`: 5.0 → 0.1; −1.0 → 0; 0.016 → 0.016.
- [ ] **Step 2: Add to `test_options.cpp`:** `camera_is_parsed` (`--camera 0,1.5,-5,180,-12` stored verbatim), `camera_malformed_is_error` (`--camera 1,2,3`), `ui_flag`, `assets_is_parsed`, `ui_with_selftest_is_allowed`.
- [ ] **Step 3: Run the tests.** Expected: build FAILS (camera.h missing).
- [ ] **Step 4: Implement `camera.cpp`.** Projection (GLM column-major, `m[col][row]`), with `f = 1 / tan(fov_y / 2)`: `m[0][0] = f / aspect; m[1][1] = -f; m[2][2] = 0; m[2][3] = -1; m[3][2] = near;` all else 0. Forward: `(-sin(yaw)·cos(pitch), sin(pitch), -cos(yaw)·cos(pitch))`.
- [ ] **Step 5: Implement the options** (usage text included; `--camera` validated with `parse_camera_pose`).
- [ ] **Step 6: Run the tests.** Expected: `camera`, `options` pass; all others still pass.
- [ ] **Step 7: Write the two chapters** (coordinate conventions and why they match glTF; yaw/pitch; the fly controller; reversed infinite depth with the precision argument and the derivation of the matrix; the Y flip). Run `book_references`. Expected: pass.
- [ ] **Step 8: Commit** `feat: camera maths, fly controller, --camera/--ui/--assets options`.

### Task 3: Scene interface, assets folder, app plumbing, pipeline helper

**Files:**
- Create: `src/base/assets.h`, `src/base/assets.cpp`, `src/base/pipeline.h`, `src/base/pipeline.cpp`
- Modify: `src/base/scene.h`, `src/base/app.cpp`, `src/base/vk_util.h/.cpp`, `src/base/CMakeLists.txt`, `src/scenes/triangle/triangle_scene.cpp`, `cmake/Shaders.cmake` (add `-matrix-layout-column-major`), `CMakeLists.txt` (test)
- Create: `docs/book/01-interactive-core/03-pipelines.md`

**Interfaces:**
- Consumes: `CameraPose`, `camera_view`, `camera_projection`, `parse_camera_pose`, `clamp_time_step`; `Options::camera`, `Options::assets`.
- Produces (`base/scene.h`):

```cpp
struct SceneInit {
    VkFormat target_format = VK_FORMAT_UNDEFINED;
    std::filesystem::path assets;      // empty if no assets folder was found
};
struct SceneFrame {
    VkCommandBuffer cmd; VkImageView target; VkExtent2D extent;   // as before
    double time; uint64_t index;                                  // as before
    float dt = 0.0f;                   // seconds since the last frame, clamped; 1/60 in scripted runs
    uint32_t slot = 0;                 // frame-in-flight index, 0 .. kFramesInFlight-1
    glm::mat4 view, proj, view_proj;
    glm::vec3 camera_position;
};
class Scene {
    virtual bool create(Gpu& gpu, const SceneInit& init) = 0;
    virtual bool resize(Gpu& gpu, VkExtent2D extent) { return true; }   // GPU idle; called after create and on every size change
    virtual void draw(const SceneFrame& frame) = 0;
    virtual void ui() {}                                                // ImGui widgets inside the base panel
    virtual CameraPose start_pose() const { return {}; }
    virtual void destroy(Gpu& gpu) = 0;
};
```

- Produces (`base/assets.h`):

```cpp
// option non-empty: must be an existing directory, else logs and returns false.
// Otherwise "<exe dir>/assets", then VKPLAY_SOURCE_ASSETS (compile definition), else out stays empty; returns true.
bool assets_resolve(const std::string& option, std::filesystem::path& out);
// Logs "<relative>" with the folder searched and returns false if the file is missing.
bool asset_path(const std::filesystem::path& assets, const char* relative, std::filesystem::path& out);
```

- Produces (`base/pipeline.h`, `base/vk_util.h`):

```cpp
struct VertexLayout {
    uint32_t stride = 0;                                              // 0 = no vertex buffer
    std::span<const VkVertexInputAttributeDescription> attributes;   // binding 0
};
struct GraphicsPipelineDesc {
    const char* shader_file = nullptr;          // as for shader_load
    const char* vertex_entry = "vs_main";
    const char* fragment_entry = "fs_main";
    VertexLayout vertex;
    VkFormat color_format = VK_FORMAT_UNDEFINED;
    VkFormat depth_format = VK_FORMAT_UNDEFINED;   // UNDEFINED = no depth test
    VkCullModeFlags cull = VK_CULL_MODE_BACK_BIT;
    VkPipelineLayout layout = VK_NULL_HANDLE;
};
bool graphics_pipeline_create(Gpu& gpu, const GraphicsPipelineDesc& desc, VkPipeline& out);
void set_viewport_scissor(VkCommandBuffer cmd, VkExtent2D extent);   // vk_util
```

  Fixed inside the helper: triangle list, fill, front face counter-clockwise, depth test and write with `GREATER_OR_EQUAL` when a depth format is given, no blending, dynamic viewport and scissor.

- [ ] **Step 1: Add CTest `assets_bad_dir`:** `--scene triangle --assets no-such-assets --screenshot <TEST_OUT>/x.png`, CODE 1, REGEX `no-such-assets`.
- [ ] **Step 2: Run the tests.** Expected: `assets_bad_dir` FAILS (exit 0).
- [ ] **Step 3: Implement `assets.*`; change `scene.h`; in `app.cpp` resolve assets before the window, build the camera pose (`--camera` over `scene.start_pose()`), call `scene.resize` after `create` and whenever the display image changed size, fill the new `SceneFrame` fields (`slot` = `presenter.frame_index` when recording; `dt` = 1/60 scripted, else `clamp_time_step`; `time` advances by `dt`).**
- [ ] **Step 4: Implement `pipeline.*` and `set_viewport_scissor`; move the triangle scene onto them (`cull = VK_CULL_MODE_NONE`).**
- [ ] **Step 5: Run the tests.** Expected: all pass, including the four triangle image tests unchanged.
- [ ] **Step 6: Write `03-pipelines.md`** (what a pipeline fixes, what stays dynamic, why one helper). Update the markers in `04-first-triangle.md` that moved. Run `book_references`. Expected: pass.
- [ ] **Step 7: Commit** `feat: scene interface for camera/resize/assets, pipeline helper`.

### Task 4: Mesh generators, image reading, the UV-grid texture

**Files:**
- Create: `src/base/mesh.h`, `src/base/mesh_data.cpp`, `src/base/tests/test_mesh.cpp`, `tools/make_uv_grid.cpp`, `tools/CMakeLists.txt`, `assets/textures/uv_grid.png`
- Modify: `src/base/image_io.h/.cpp`, `src/base/CMakeLists.txt`, `CMakeLists.txt` (`VKPLAY_SOURCE_ASSETS`, `add_subdirectory(tools)`)

**Interfaces:**
- Produces (`base/mesh.h`, data part):

```cpp
struct Vertex { glm::vec3 position; glm::vec3 normal; glm::vec2 uv; };
struct MeshData { std::vector<Vertex> vertices; std::vector<uint32_t> indices; };
MeshData mesh_cube(float size);                                        // centred; 24 vertices, 36 indices; uv 0..1 per face
MeshData mesh_sphere(float radius, uint32_t segments, uint32_t rings); // (segments+1)*(rings+1) vertices, segments*rings*6 indices
MeshData mesh_plane(float size, float uv_repeat);                      // y = 0, normal +Y; 4 vertices, 6 indices; uv 0..uv_repeat
```

- Produces (`base/image_io.h`): `bool read_image(const std::filesystem::path& file, uint32_t& width, uint32_t& height, std::vector<uint8_t>& rgba);` (PNG or JPG → RGBA8; logs and returns false on failure).
- Produces: `assets/textures/uv_grid.png`, 512×512, 8×8 cells, cell colour `(40, 80 + 20·column, 120 + 15·row)`, 4-pixel white lines between cells, so no pixel is red-dominant; written by `make_uv_grid <out.png>`.

- [ ] **Step 1: Write `test_mesh.cpp` and register CTest `mesh`.** Cases: `cube_counts`; `sphere_counts` (16, 8); `plane_counts`; `normals_are_unit` (all three); `triangles_face_outward` (for cube and sphere: every triangle with non-zero area has `dot(cross(b−a, c−a), centroid) > 0`; plane: cross points to +Y); `sphere_vertices_on_radius`; `plane_uv_repeats` (max uv == uv_repeat); `read_image_reads_uv_grid` (512×512, pixel (0,0) white, centre of cell (0,0) = (40,80,120), path from `VKPLAY_SOURCE_ASSETS`); `read_image_missing_file_fails`.
- [ ] **Step 2: Run the tests.** Expected: build FAILS (mesh.h missing).
- [ ] **Step 3: Implement the generators, `read_image` (stb_image, implementation in `image_io.cpp`), the tool; run the tool once and commit its PNG.**
- [ ] **Step 4: Run the tests.** Expected: `mesh` passes; all others pass.
- [ ] **Step 5: Commit** `feat: mesh generators, image reading, UV-grid texture`.

### Task 5: The `shapes` scene — buffers, textures, depth, shader data

**Files:**
- Create: `src/base/buffer.h/.cpp`, `src/base/image.h/.cpp`, `src/base/mesh_gpu.cpp`
- Create: `src/scenes/shapes/shapes_scene.h/.cpp`, `shapes.slang`, `check_shapes.cpp`, `CMakeLists.txt`
- Modify: `src/base/mesh.h`, `src/base/gpu.cpp` (features), `src/base/CMakeLists.txt`, `src/scenes/CMakeLists.txt`, `src/scenes/scenes.cpp` (`shapes` first), `CMakeLists.txt` (tests that named no scene keep working), `src/base/tests/test_mesh.cpp`
- Create: `docs/book/01-interactive-core/04-meshes.md`, `05-textures-and-mipmaps.md`, `06-depth-buffer.md`, `07-binding-data.md`, `08-simple-lighting.md`, figures

**Interfaces:**
- Consumes: everything from Tasks 2–4.
- Produces:

```cpp
// base/buffer.h
struct GpuBuffer { VkBuffer buffer; VmaAllocation allocation; void* mapped; VkDeviceSize size; };
bool buffer_create(Gpu& gpu, VkDeviceSize size, VkBufferUsageFlags usage, bool host_visible, GpuBuffer& out);
bool buffer_create_with_data(Gpu& gpu, VkBufferUsageFlags usage, const void* data, VkDeviceSize size, GpuBuffer& out);   // staging copy
void buffer_destroy(Gpu& gpu, GpuBuffer& buffer);

// base/image.h
struct GpuImage { VkImage image; VmaAllocation allocation; VkImageView view; VkFormat format; VkExtent2D extent; uint32_t mip_levels; };
struct ImageDesc { VkExtent2D extent; VkFormat format; VkImageUsageFlags usage;
                   VkImageAspectFlags aspect = VK_IMAGE_ASPECT_COLOR_BIT; uint32_t mip_levels = 1; };
bool image_create(Gpu& gpu, const ImageDesc& desc, GpuImage& out);
void image_destroy(Gpu& gpu, GpuImage& image);
uint32_t mip_level_count(uint32_t width, uint32_t height);
bool texture_create(Gpu& gpu, const uint8_t* rgba, uint32_t width, uint32_t height, GpuImage& out);   // sRGB, full mip chain, ends SHADER_READ_ONLY_OPTIMAL
bool texture_load(Gpu& gpu, const std::filesystem::path& file, GpuImage& out);
bool sampler_create(Gpu& gpu, VkSampler& out);   // repeat, trilinear, 16x anisotropy

// base/mesh.h (GPU part)
VertexLayout mesh_vertex_layout();
struct Mesh { GpuBuffer vertices, indices; uint32_t index_count = 0; };
bool mesh_upload(Gpu& gpu, const MeshData& data, Mesh& out);
void mesh_destroy(Gpu& gpu, Mesh& mesh);
void mesh_draw(VkCommandBuffer cmd, const Mesh& mesh);
```

- Device features added: `samplerAnisotropy`, `VkPhysicalDeviceVulkan14Features::pushDescriptor`.
- Scene content (all fixed here because the tests depend on it):
  - Start pose: position (0, 1.5, 4), yaw 0, pitch −12, fov 60. Sky clear colour linear (0.25, 0.45, 0.80).
  - Ground: `mesh_plane(20, 10)`, checker texture made in code: 128×128, 2×2 squares of sRGB (200,200,200) and (80,80,80) → 1 m squares.
  - Cube: `mesh_cube(1)` at (0, 0.5, 0), `uv_grid.png`.
  - Sphere: `mesh_sphere(0.5, 48, 24)` at (0.6, 0.5, −1.0), 1×1 texture sRGB (220, 60, 40).
  - Light: direction to the sun `normalize(0.5, 1.0, 0.8)`; colour = albedo × (0.2 + 0.8 · max(n·l, 0)).
  - Shader data: set 0 binding 0 uniform `FrameData { float4x4 view_proj; float3 sun_direction; float ambient; float sun; uint debug_view; }` (one buffer per frame slot), binding 1 combined image sampler, both pushed with `vkCmdPushDescriptorSet`; push constant `float4x4 model`.
  - Depth image owned by the scene, recreated in `resize`.
- `check_shapes <png> <width> <height> <pose "x,y,z,yaw,pitch"> <start|back|mips>` links `vkplay_base` and turns world points into pixels with `camera_view` / `camera_projection`. "Red-dominant" means `r > 1.5·g && r > 1.5·b`.

- [ ] **Step 1: Add `mip_levels` unit test to `test_mesh.cpp`:** (1,1) → 1; (128,128) → 8; (512,256) → 10; (3,5) → 3.
- [ ] **Step 2: Write `check_shapes.cpp` and the CTest entries in `src/scenes/shapes/CMakeLists.txt`** (all with `--scene shapes --validate`, content checks as fixtures like the triangle's):
  - `shapes_start` (default pose and size) + content `start`: top-centre pixel is sky (b > r); ground points (−2.5, 0, 1.5) and (−1.5, 0, 1.5) differ in luminance by more than 40; along the cube's front face from (−0.45, 0.5, 0.5) to (0.45, 0.5, 0.5) the luminance spread exceeds 60 and no pixel is red-dominant; sphere point `c + 0.5·normalize(−0.6, 0, 0.8)` (hidden behind the cube) is not red-dominant; `c + 0.5·normalize(0.7, 0.4, 0.6)` is red-dominant; luminance at `c + 0.5·normalize(0.3, 0.9, 0.3)` exceeds that at `c + 0.5·normalize(0.7, −0.4, 0.6)` by more than 25.
  - `shapes_back` `--camera 0,1.5,-5,180,-12` + content `back`: (0.6, 0.5, −1.5) is red-dominant; cube point (0.4, 0.5, −0.5), now behind the sphere, is red-dominant; cube point (−0.3, 0.5, −0.5) is not.
  - `shapes_tall` `--size 400x900` + content `start` with that size.
  - `shapes_mips` `--camera 0,200,0,0,-90 --size 64x64` + content `mips`: the central 3×3 pixels are not sky and lie within ±8 of each other in every channel.
  - `shapes_missing_texture`: `--assets <TEST_OUT>/empty_assets` (directory created by the test setup), CODE 1, REGEX `uv_grid.png`.
  - Change the top-level `selftest` to run `--scene shapes`.
- [ ] **Step 3: Run the tests.** Expected: every `shapes_*` test FAILS (unknown scene, exit 2); `mesh` fails to build (`mip_level_count`).
- [ ] **Step 4: Implement `buffer.*`, `image.*` with `texture_create` uploading level 0 only for now, `mesh_gpu.cpp`, the features, the scene and its shader; register `shapes` as the first entry.**
- [ ] **Step 5: Run the tests.** Expected: `shapes_mips_content` FAILS (neighbouring pixels differ); every other test passes. If another fails, look at the PNG in `build/debug/test-out` before changing anything.
- [ ] **Step 6: Add mip generation by blits in `texture_create`.**
- [ ] **Step 7: Run the tests.** Expected: all pass.
- [ ] **Step 8: Open the four PNGs and look at them:** cube with readable grid, sphere half hidden, checker ground, lit and shaded sides plausible, nothing mirrored or inside-out.
- [ ] **Step 9: Write the five chapters** with figures from these screenshots (`docs/book/figures/01-*.png`, command recorded). `07-binding-data` covers push constants, push descriptors, and the row/column matrix layout question with what was observed. Run `book_references`. Expected: pass.
- [ ] **Step 10: Commit** `feat: shapes scene - meshes, textures with mipmaps, depth, lighting`.

### Task 6: Dear ImGui panel and interactive camera

**Files:**
- Create: `src/base/ui.h`, `src/base/ui.cpp`, `src/scenes/shapes/check_ui.cpp`
- Modify: `CMakeLists.txt` (FetchContent `imgui` v1.93.1, static library target `imgui` built from its sources and the GLFW + Vulkan backends, without our warning flags), `src/base/display_image.h/.cpp`, `src/base/app.cpp`, `src/base/CMakeLists.txt`, `src/scenes/shapes/shapes_scene.cpp`, `src/scenes/shapes/shapes.slang`, `src/scenes/shapes/CMakeLists.txt`
- Create: `docs/book/01-interactive-core/09-debug-ui.md`, figure

**Interfaces:**
- Consumes: `Scene::ui()`, `FlyInput`, `fly_camera_update`, `format_camera_pose`, `Options::ui`.
- Produces:

```cpp
// base/display_image.h: the image becomes format-mutable (sRGB + UNORM)
struct DisplayImage { ...; VkImageView view_ui; };   // R8G8B8A8_UNORM view of the same image, for the UI pass

// base/ui.h
struct Ui { bool created = false; bool visible = true; };
bool ui_create(Gpu& gpu, GLFWwindow* window, Ui& out);   // no imgui.ini
void ui_destroy(Gpu& gpu, Ui& ui);
void ui_new_frame(Ui& ui, VkExtent2D display_extent);    // display size = the display image, not the window
void ui_render(Ui& ui, VkCommandBuffer cmd, VkImageView target_ui, VkExtent2D extent);   // own rendering pass, load op LOAD
bool ui_wants_mouse();
bool ui_wants_keyboard();
```

- Base panel: window "vkplay" fixed at (10, 10), size 360×240, not movable or resizable. Rows: GPU name; render size; frame time in ms and frames per second (averaged over 0.5 s); the pose as `--camera …` text; fly speed; then a separator and `scene.ui()`.
- `shapes` panel: sun azimuth and elevation sliders, checkbox "show normals" (`debug_view = 1` → colour = normal · 0.5 + 0.5).
- Visibility: interactive and `--selftest`: on, F1 toggles. Screenshot mode: only with `--ui`.
- Controls (interactive only, ignored while the UI wants the mouse or keyboard): right mouse button held = look (cursor disabled, 0.1° per pixel); W/S forward/back, A/D left/right, E/Q up/down, Shift = fast; wheel multiplies speed by 1.2 per notch, range 0.1–100 m/s, start 3 m/s.
- `check_ui <plain.png> <ui.png> <x> <y> <w> <h>`: both images the same size; identical outside the rectangle; at least 5 % of the pixels inside differ.

- [ ] **Step 1: Write `check_ui.cpp`; add tests `shapes_ui` (`--scene shapes --validate --ui --screenshot <TEST_OUT>/shapes_ui.png`) and `shapes_ui_content` (`check_ui shapes_start.png shapes_ui.png 10 10 360 240`, requiring both fixtures).**
- [ ] **Step 2: Run the tests.** Expected: `shapes_ui_content` FAILS (no pixel differs inside the rectangle).
- [ ] **Step 3: Add the `imgui` target; implement `ui.*`, the UNORM view, the panel, the UI pass after `scene.draw` and before `display_image_end_frame`; input handling and F1 in `app.cpp`; the `shapes` widgets and normals view.**
- [ ] **Step 4: Run the tests.** Expected: all pass, `selftest` (shapes, UI on, resizing) with no validation errors.
- [ ] **Step 5: Open `shapes_ui.png`:** panel readable, colours as in Dear ImGui's dark style, not washed out.
- [ ] **Step 6: Write `09-debug-ui.md`** (immediate-mode UI, where it sits in the frame, the sRGB/UNORM view, input sharing). Run `book_references`. Expected: pass.
- [ ] **Step 7: Commit** `feat: Dear ImGui panel, interactive fly camera`.

### Task 7: Wrap-up

**Files:**
- Modify: `CLAUDE.md`, `docs/book/toc.md`

- [ ] **Step 1: Release build and tests:** `scripts/build.ps1 -Preset release -Test`. Expected: all pass.
- [ ] **Step 2: Three more poses of `shapes` by `--camera` (from the left, from above, close to the cube) and look at each.**
- [ ] **Step 3: Intel GPU:** `vkplay --scene shapes --gpu 0 --validate --screenshot …`. Expected: exit 0 and the same picture. A failure is reported, not hidden.
- [ ] **Step 4: Update `CLAUDE.md`:** layout table, conventions, options, controls, book rules, roadmap status, known gaps closed (`scene_time` jump) and any new ones.
- [ ] **Step 5: Run all tests in debug once more. Commit** `docs: CLAUDE.md for step 1` **and tag `step-1-interactive-core`.**
