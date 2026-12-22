# Step 4 — the reference path tracer

Date: 2026-12-22
Status: started on Philipp's word ("continue and progress with the next
tasks"); the design is Claude's call and open to change

## Intent

Light that bounces. Today the space under Sponza's arches glows in a flat
blue, because the sky's light is added everywhere and nothing blocks it.
The path tracer follows light the way it really travels. It is slow and
right: the picture everything real-time (step 5) is measured against.

## Goals

1. `--set renderer=1`: progressive path tracing of any loaded model. The
   picture gets cleaner the longer the camera stands still, and starts
   anew when anything changes.
2. Light from the sun, the sky or an environment photograph (HDR file),
   and glowing surfaces, over many bounces.
3. Stills: `--screenshot` with `--set samples=N`.
4. Proven right, not just pretty: agreement with an independent CPU path
   tracer and with scenes whose answer is known exactly.
5. The G-buffer renderer stays, and stays the default.

## Non-goals

Denoising and real-time use (step 5), glass and other transparency,
depth of field, volumes.

## Approaches

1. **One compute shader, ray query, a loop over bounces (chosen).** Simple,
   and one material model needs no more.
2. Ray tracing pipelines: may pay off with reordering; measured at step 5.
3. Wavefront (many small passes): fast for complex materials; complicated.

## Decisions (Claude's calls)

- At each hit: a ray to the sun, one to a point of the environment chosen
  by brightness, and a bounce chosen by the material (visible GGX normals,
  cosine for the diffuse part). Environment and bounce are combined by
  multiple importance sampling.
- Accumulation in 32-bit float. Russian roulette from the fourth bounce,
  at most 16.
- Rough metals: multiple scattering is added, judged by the furnace test
  (known gap since step 2). It goes into `pbr.slang`, for both renderers.
- Environment photographs: CC0 files, downloaded by the existing script,
  not committed. Default is the computed sky, so both renderers match.
- **GPU safety:** bounded bounces, rays per frame limited, image traced in
  bands; new shaders first run at 64x64.

## Tests

- White furnace: a white object in uniform light disappears.
- Exact answers: a diffuse floor under sun and uniform sky; the inside of a
  closed glowing sphere (known series of bounces).
- Mean picture against a CPU path tracer written independently, on small
  scenes: within three standard errors per region.
- The noise falls with the square root of the samples; no NaN; same seed,
  same picture.
- One bounce, no sky: equal to the G-buffer renderer with its shadows.
- Deliberate mistakes (`break`) for each term, all caught, none unsafe.

## Done when

Sponza, the helmet and the material chart look right from several sides,
all tests pass on both GPUs, chapters written, reviewed, tagged
`step-4-path-tracer`.
