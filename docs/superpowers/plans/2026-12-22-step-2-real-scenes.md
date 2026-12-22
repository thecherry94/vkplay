# Step 2 — Real Scenes Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Load glTF scenes, shade them with tested physically based materials in HDR, and measure GPU time, all without needing a window.

**Architecture:** Screenshots and benchmarks run a windowless frame loop; the windowed loop stays for interactive use and `--selftest`. A loader turns glTF into a plain CPU `ModelData`; `Model` uploads it into shared buffers plus one texture table. The material maths is a Slang module tested on the GPU against a CPU reference. Scenes render into a float image that a tone-map pass in `src/base` writes to the display image.

**Tech Stack:** as step 1, plus cgltf v1.15.

**Spec:** `docs/superpowers/specs/2026-12-22-step-2-real-scenes-design.md`

## Global Constraints

- Everything in `CLAUDE.md` (Conventions, Rules, The book, portability rules under "Later: the Linux port") applies.
- `cgltf` via FetchContent at `v1.15`. Sample models from KhronosGroup/glTF-Sample-Assets at commit `6927e3f720516e33929f0361d564a2c075f4b3d2`, with SHA-256 checksums, into git-ignored `assets/downloaded/`. Never commit them.
- HDR format `R16G16B16A16_SFLOAT`. Default tone mapper: Khronos PBR Neutral. Exposure in stops, 0 = unchanged.
- Colour textures sRGB; normal, metallic-roughness and occlusion textures linear.
- Commit messages end with the session's two trailer lines. No pushing.
- Chapters go to `docs/book/02-real-scenes/`, written in the task that builds the technique.

## Review Focus

1. A malformed or truncated `.gltf`/`.glb`, or an index beyond the vertex count: exit 1 with a message, never a crash. Pinned in Task 5.
2. Meshes without normals, tangents, texture coordinates or a material: still render sensibly. Pinned in Task 5 and 6.
3. Mirrored instances (negative scale, used in real scenes): not culled inside-out, normal maps not inverted. Pinned in Task 6.
4. Resizing with the HDR image present: no stale descriptor. Pinned by `selftest` on the `model` scene in Task 6.
5. Benchmark of a scene with fewer frames than the timer latency: valid result or a clear error, no garbage times. Pinned in Task 2.

---

### Task 1: Screenshots without a window

**Files:** Create `src/base/headless.{h,cpp}`, `docs/book/02-real-scenes/01-without-a-window.md`. Modify `src/base/gpu.{h,cpp}`, `app.cpp`, `CMakeLists.txt`.

**Interfaces — Produces:**
- `GpuDesc::present` (bool, default true). False: no GLFW, no surface or swapchain extensions, any graphics queue.
- `bool headless_run(Gpu&, uint32_t frames, const std::function<void(VkCommandBuffer, uint32_t slot, uint64_t index)>& record)`: `kFramesInFlight` slots with fences, waits for the GPU at the end.
- One shared function in `app.cpp` that records a frame, used by both loops.

- [ ] Tests: `screenshot_needs_no_window` (REGEX "without a window"); `screenshot_is_not_vsynced` (triangle, 640x360, `--frames 1200`, must finish within 10 s; at 60 Hz it would take 20 s). Run; both FAIL.
- [ ] Implement. `--screenshot` and `--list-gpus` never call GLFW.
- [ ] All tests pass. Chapter, commit.

### Task 2: GPU timers and `--benchmark`

**Files:** Create `src/base/gpu_timers.{h,cpp}`, `src/base/benchmark.{h,cpp}`, `src/base/tests/test_benchmark.cpp`, `tests/benchmark_check.cmake`, chapter `02-measuring.md`. Modify options, app, scene.h, ui.

**Interfaces — Produces:**
```cpp
struct GpuTimers;   // one timestamp query pool per frame slot, at most 16 passes
void gpu_timers_begin_frame(GpuTimers&, VkCommandBuffer, uint32_t slot);   // also collects the slot's previous results
void gpu_timer_begin(GpuTimers&, VkCommandBuffer, const char* name);
void gpu_timer_end(GpuTimers&, VkCommandBuffer);
std::span<const PassTime> gpu_timers_results(const GpuTimers&);   // { std::string name; double ms; }, newest finished frame
struct Summary { double median, p95, min, max; size_t count; };
Summary summarize(std::vector<double> samples);
```
- `SceneFrame::timers` (may be null). `--benchmark <file.json>`: 30 warm-up frames, then `--frames` measured ones (default 300 in this mode); JSON has gpu, scene, camera, size, frames and per pass median/p95/min/max.

- [ ] Unit tests for `summarize` (odd, even, one sample, empty) and options (`--benchmark` excludes `--screenshot` and `--selftest`); CTest `benchmark_run` and `benchmark_json_is_valid` (parsed with CMake's `string(JSON)`, frame median > 0), `benchmark_one_frame`. Run; FAIL.
- [ ] Implement; the panel lists pass times. All pass. Chapter, commit.

### Task 3: Material module, tested by numbers

**Files:** Create `src/base/shaders/pbr.slang`, `src/base/compute.{h,cpp}`, `src/base/tests/pbr_probe.slang`, `src/base/tests/test_pbr.cpp`, chapter `03-physically-based-materials.md`. Modify `cmake/Shaders.cmake` (`-I src/base/shaders`, `-depfile`).

**Interfaces — Produces:** Slang module `pbr`: `struct Surface { float3 base_color; float metallic; float roughness; float3 n; }`, `float3 brdf(Surface s, float3 v, float3 l)` without the cosine, plus `d_ggx`, `v_smith`, `f_schlick`. Perceptual roughness clamped to at least 0.045, alpha = roughness².

- [ ] GPU test against a CPU reference written from the formulas: agreement within 1e-3 relative on a grid of directions, roughnesses, metalness 0 and 1; reciprocity; the energy a white metal and a white dielectric reflect from uniform light, for roughness 0.1 to 1, is at most 1.
- [ ] RED: module missing. Then implement. Verify the depfile: touching `pbr.slang` rebuilds the probe.
- [ ] All pass. Chapter with the measured energy table, commit.

### Task 4: HDR and tone mapping

**Files:** Create `src/base/tonemap.{h,cpp}`, `src/base/shaders/tonemap.slang`, `src/base/tests/test_tonemap.cpp`, chapter `04-hdr-and-tone-mapping.md`.

**Interfaces — Produces:** `kHdrFormat`; `enum class ToneMapper { Neutral, Aces, None }`; `tonemap_create/destroy`; `tonemap_draw(Tonemap&, VkCommandBuffer, VkImageView hdr, VkImageView target, VkExtent2D, float exposure_stops, ToneMapper)`.

- [ ] GPU test: a small HDR image with known values goes through each mapper; read-back equals a CPU reference within 1/255; Neutral leaves 0.18 grey nearly unchanged; +1 stop equals doubled input; very bright and zero input stay in range, no NaN.
- [ ] RED, implement, pass. Chapter, commit.

### Task 5: glTF loader

**Files:** Create `src/base/model_data.{h,cpp}`, `src/base/tests/test_model_data.cpp`, `tools/make_test_model.cpp`, `assets/models/test_scene.gltf` + `.bin` + `.glb`, chapter `05-loading-gltf.md`.

**Interfaces — Produces:**
```cpp
struct ModelVertex { glm::vec3 position; float u; glm::vec3 normal; float v; glm::vec4 tangent; };   // 48 bytes
struct MaterialData { glm::vec4 base_color; glm::vec3 emissive; float metallic, roughness, normal_scale, occlusion_strength, alpha_cutoff; bool alpha_mask, double_sided; int tex_base_color, tex_metal_rough, tex_normal, tex_occlusion, tex_emissive; };  // -1 = none
struct TextureData { std::vector<uint8_t> rgba; uint32_t width, height; bool srgb; SamplerDesc sampler; };
struct Primitive { uint32_t first_index, index_count, first_vertex, vertex_count; int material; glm::vec3 min, max; };
struct Instance { uint32_t primitive; glm::mat4 world; };
struct ModelData { vertices, indices, primitives, materials, textures, instances; };
bool model_load(const std::filesystem::path&, ModelData& out);
```
An image used both as colour and as data becomes two textures.

- [ ] Unit tests on the generated scene: counts, a nested node's world matrix, material values, `.gltf` equals `.glb`, tangents unit length and perpendicular; missing file, truncated `.glb`, out-of-range index, unsupported required extension each return false with a named reason; a primitive without normals gets flat ones.
- [ ] RED, implement, pass. Chapter, commit.

### Task 6: Model on the GPU, texture table, `model` scene

**Files:** Create `src/base/model.{h,cpp}`, `src/base/texture_table.{h,cpp}`, `src/scenes/model/` (scene, shader, check, CMakeLists), chapter `06-one-table-for-all-textures.md`. Modify gpu.cpp (descriptor indexing, buffer device address, VMA flag), image.cpp (linear textures, sampler description), options (`--model`), presets for the start pose.

**Interfaces — Consumes** Tasks 1-5. **Produces:** `TextureTable` (update-after-bind, partially bound, 4096 entries, index 0 = 1x1 white); `Model` (vertex, index, material, instance buffers); start pose framed from the model's bounds; `--model` default is `models/test_scene.gltf`.

- [ ] Image checks on the test scene (assertions at world points, as `check_shapes`): metal vs non-metal, rough vs smooth highlight, normal-map direction lit from the correct side, cut-out shows what is behind it, mirrored instance looks like the unmirrored one, missing material is neutral grey. `selftest` also runs `model`.
- [ ] RED, implement: sun plus a computed sky (gradient by direction, blurred by roughness; split-sum fit for its specular part). All pass, no validation messages. Chapter, commit.

### Task 7: Real models, culling, measurement

**Files:** Create `scripts/fetch-models.cmake` (runs on both systems), `src/base/frustum.{h,cpp}` + test, `scripts/benchmark-compare.cmake`, `benchmarks/rtx-2000-ada.json`, chapters `07-view-culling.md`, `08-a-real-scene.md`. Modify `.gitignore`, model scene.

- [ ] Unit tests for box-against-view (inside, each side outside, straddling, behind). RED, implement, pass; an image rendered with and without culling is identical.
- [ ] Fetch models; render Damaged Helmet, Metal-Rough Spheres and Sponza from several sides under validation; look at every picture. Tests on them are reported as skipped when absent.
- [ ] Benchmark Sponza at 1920x1080 in release; target under 16.6 ms GPU time. Store the baseline; the comparison script fails above +15 %.
- [ ] Commit.

### Task 8: Wrap-up

- [ ] Release tests, one run on the Intel GPU, `CLAUDE.md`, contents page, commit; independent review; fixes; tag `step-2-real-scenes`.
