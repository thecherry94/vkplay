# Step 4 — Path Tracer Implementation Plan

> Tasks A, B and C run in parallel, one agent each, own worktree. **Agents never run anything on the GPU**: they write, compile, validate with spirv-val and run CPU tests. The main session runs GPU tests, one at a time.

**Spec:** `docs/superpowers/specs/2026-12-22-step-4-path-tracer-design.md`

## Shared interfaces (fixed)

```slang
// shaders/environment.slang (Task A): light from infinitely far away, without the sun
public struct EnvironmentRef { public float4* texels; public float2* rows; public float2* columns; public uint4 size; public float4 params; };
public float3 environment_light(EnvironmentRef e, float3 direction);
public struct EnvironmentSample { public float3 direction; public float3 light; public float pdf; };   // pdf per solid angle
public EnvironmentSample environment_sample(EnvironmentRef e, float2 u);
public float environment_pdf(EnvironmentRef e, float3 direction);

// shaders/pbr_sample.slang (Task B)
public struct BrdfSample { public float3 direction; public float3 weight; public float pdf; };   // weight = brdf * cosine / pdf
public BrdfSample brdf_sample(Surface s, float3 v, float3 u);
public float brdf_pdf(Surface s, float3 v, float3 l);

// shaders/random.slang (Task B)
public struct Random { public uint state; };
public Random random_start(uint2 pixel, uint sample);   public float random_next(inout Random r);   // [0, 1)
```
```cpp
// environment.h (Task A)
struct Environment { GpuBuffer buffer; /* ... */ glm::uvec4 size; };
bool environment_from_file(Gpu&, const std::filesystem::path& hdr, Environment& out);
bool environment_from_sky(Gpu&, Environment& out);        // sky.slang's formula, evaluated on the CPU
EnvironmentRef environment_ref(Gpu&, const Environment&); // same layout as the shader's
// reference tracer (Task C): src/base/reference/, CPU only, double precision, shares no code with the shaders
```

## Tasks
- [ ] **A Environment:** files above, HDR loading with limits on untrusted input, sampling tables, CPU tests (tables integrate to 1, sampling follows brightness, single bright pixel, black image), GPU test written but not run, fetch script entry for two CC0 environments, chapter.
- [ ] **B Path tracer:** `pbr_sample.slang`, `random.slang`, `pathtrace.slang`, `src/base/pathtracer.{h,cpp}`, integration into the model scene (`renderer`, `samples`, `bounces`), multiple scattering in `pbr.slang`, GPU tests written but not run, chapter.
- [ ] **C Reference:** CPU path tracer, exact scenes, small generated test scenes, comparison tool with standard errors, self-tests by deliberate mistakes, chapter on proving a path tracer right.
- [ ] **D Main session:** merge, run on both GPUs step by step, fix, compare, pictures, performance, parallel reviews, tag.
