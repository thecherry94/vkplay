# Step 3 — First Rays Implementation Plan

> **For agentic workers:** tasks A, B and C run in parallel, each by one agent in its own worktree; D to F follow in the main session. Use superpowers:test-driven-development. Steps use checkbox syntax.

**Goal:** Ray-traced sun shadows on a G-buffer renderer, with proof that rays and rasterizer agree and tests that fail on broken shadows.

**Architecture:** The rasterizer writes a G-buffer; a compute shader reads it through `load_surface`, traces shadow rays with ray query and lights into the HDR image; tone mapping and UI stay as they are. Acceleration structures are built from `ModelData` + `Model`.

**Spec:** `docs/superpowers/specs/2026-12-22-step-3-ray-tracing-design.md`

## Global Constraints

- Everything in `CLAUDE.md` applies (rules, conventions, portability, book markers).
- Extensions: `VK_KHR_acceleration_structure`, `VK_KHR_ray_query`, `VK_KHR_deferred_host_operations`, also without a window; a GPU lacking them is rejected with a reason.
- No numbers from a model file are trusted beyond what `model_load` guarantees.
- Every new test is seen failing first. No visible windows from agents: run ctest with `-E selftest`.
- Commit messages end with the session's two trailer lines. No pushing.

## Shared interfaces (fixed; ask before changing)

```cpp
// model_data.h, added to ModelData
struct MeshRange { uint32_t first_primitive, primitive_count; };
struct NodeData  { uint32_t mesh, first_instance; glm::mat4 world; };   // its instances: first_instance + 0 .. primitive_count-1
std::vector<MeshRange> meshes;  std::vector<NodeData> nodes;

// model.h, appended to GpuInstance (and Instance in scene_data.slang)
glm::uvec4 geometry;   // first index, first vertex, material, flags: 1 masked, 2 double-sided, 4 mirrored

// accel.h
struct SceneAccel { VkAccelerationStructureKHR tlas; /* ... */ };
bool accel_build(Gpu&, const ModelData&, const Model&, SceneAccel& out);   // blocks until done
void accel_destroy(Gpu&, SceneAccel&);
```
A TLAS instance's custom index is the node's `first_instance`, so custom index + geometry index is the `GpuInstance` that was hit.

```slang
// shaders/raytrace.slang. Declares the texture table itself: set 0, binding 0.
public struct SceneRef { public Vertex* vertices; public uint* indices; public Instance* instances; public Material* materials; };
public struct Hit { public bool found; public uint instance; public uint triangle; public float2 bary; public float t; public bool front; };
public bool ray_blocked(RaytracingAccelerationStructure scene, SceneRef data, float3 origin, float3 direction, float t_min, float t_max);
public Hit trace_closest(RaytracingAccelerationStructure scene, SceneRef data, float3 origin, float3 direction, float t_min, float t_max);
```
```slang
// shaders/gbuffer.slang
public struct GSurface { public Surface surface; public float3 position; public float3 geometric_normal; public float occlusion; public bool exists; };
// load_surface(pixel, ...) is the only way later passes read the G-buffer.
```

---

### Task A: Acceleration structures (agent)
**Owns:** `src/base/accel.*`, `gpu.cpp`, `model.*`, `model_data.*`, `shaders/raytrace.slang`, `shaders/scene_data.slang`, `src/base/tests/test_accel*`, chapter `03-first-rays/01-acceleration-structures.md`.
- [ ] GPU test: random and aimed rays through `test_scene.gltf`; closest hit (instance, triangle, distance, front/back) and `ray_blocked` equal a CPU brute-force loop, including holes, mirrored, squashed and flattened objects.
- [ ] One BLAS per mesh, a geometry per primitive, opaque flag unless masked, compaction, batched builds with separate scratch; flattened nodes get their own BLAS from world-space positions.

### Task B: G-buffer and compute lighting (agent)
**Owns:** `src/base/gbuffer.*`, `shaders/gbuffer.slang`, `src/scenes/model/model_scene.*`, `model.slang`, `lighting.slang`, chapter `02-g-buffer.md`.
- [ ] Same picture as before: all existing `model_*` checks pass; mean difference to the step 2 pictures of Sponza, helmet and test scene below 0.5/255.
- [ ] Unit/GPU tests: octahedral round trip below 0.004°, position from depth at 1 m, 30 m, 1 km. Debug view for the geometric normal. Passes timed separately.
- [ ] Leaves one function in `lighting.slang`, `float sun_visibility(GSurface s)`, returning 1.

### Task C: Shadow scene and independent checker (agent)
**Owns:** `tools/make_shadow_scene.cpp`, `assets/models/shadow_scene.*`, `src/scenes/model/check_shadows.cpp`, `src/scenes/model/shadow_tests.cmake` (not yet included), chapter `03-shadows-and-proof.md` (draft).
- [ ] Shapes per the spec. The checker knows them analytically, shares no geometry code with the renderer, compares per pixel away from edges, reports how many it skipped, allows no wrong pixel.
- [ ] The checker can render its own reference picture and break it on purpose (`--simulate N`), and is tested on itself: every simulated breakage is caught in at least one pose.

### Task D: Integration (main session)
- [ ] Merge A, B, C. View "ray/raster mismatch" (same instance, triangle, depth). RED: `sun_visibility` returns 1, shadow tests fail. Then rays, `sun_size`, `shadow_rays`, `--set break=N`; every breakage caught.

### Task E: Real scenes and speed
- [ ] Sponza and helmet from several sides, both GPUs, one GPU-assisted validation run, benchmark, new baseline.

### Task F: Wrap-up
- [ ] `CLAUDE.md`, contents page, parallel reviews (code, tests by mutation, book facts), fixes, tag `step-3-first-rays`.
