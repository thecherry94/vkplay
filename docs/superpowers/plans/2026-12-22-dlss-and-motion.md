# Motion vectors, jitter and DLSS — plan

Philipp wants DLSS as soon as it makes sense, and at least 60 fps on the NVIDIA GPU. Two agents, own worktrees, no GPU runs by agents; the main session integrates and runs.

## Shared interface (fixed)
```cpp
// base/upscaler.h
enum class UpscalerKind : uint32_t { None, Taa, Dlss };          // None: render size = output size
struct UpscalerInputs {                                           // all at render size, layouts SHADER_READ_ONLY / GENERAL as documented
    VkCommandBuffer cmd; GpuImage *color, *depth, *motion;        // HDR colour; our reversed infinite depth; R16G16_SFLOAT motion
    GpuImage* output;                                             // HDR, output size, GENERAL
    glm::vec2 jitter;                                             // pixels, -0.5..0.5, as applied to the projection
    float exposure; bool reset; float dt; };
struct Upscaler;                                                  // create/destroy/evaluate, optimal render size per quality mode
```
Motion = previous position minus current position in render pixels, without jitter, y down.
```slang
// gbuffer.slang gains SV_Target5: float2 motion; model_frame.slang gains prev_view_proj, jitter
```
## Tasks
- [ ] **M (motion and TAA):** motion vectors for camera movement (static scenes) incl. sky; Halton jitter; frame history in the frame loop; own temporal anti-aliasing with upscaling as the open fallback; CPU tests, GPU tests written.
- [ ] **D (DLSS):** NVIDIA NGX SDK `v310.9.16` fetched by CMake, optional; device/instance extensions; Super Resolution and DLAA, preparation for Ray Reconstruction; graceful absence.
- [ ] **Main:** merge after the path tracer, run, compare against 64-sample supersampled pictures, measure.
