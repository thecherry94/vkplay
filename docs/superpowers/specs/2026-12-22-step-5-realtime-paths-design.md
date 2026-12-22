# Step 5, part: path-traced light in real time

Date: 2026-12-22
Status: built on branch `realtime-paths`; the design is Claude's call and
open to change

## Intent

The light of the reference path tracer at the speed of a game: one path per
pixel at render size, a filter that makes a calm picture of it, then the
upscaler. Budget: 8 ms for paths and filter at 960x540 on the RTX 2000 Ada.

## The frame (`--set renderer=2`)

    G-buffer -> paths -> history -> repair -> filter x4 -> compose -> upscaler -> tone map

1. **Paths** (`realtime_paths.*`). No camera rays: the G-buffer has the
   first surface. From there a ray to the sun, one to a bright part of the
   sky, and one path of at most 3 surfaces. Output: `diffuse_light` and
   `specular_light` without the material, each with the distance of the first
   hit, and `sun_visibility`. NVIDIA's Ray Reconstruction reads the same
   images; the header says what is in them.
2. **Denoiser** (`denoiser.*`), a plan after SVGF with ideas of ReBLUR: a
   mean over up to 32 frames along the motion vectors; mirrored things are
   followed by their distance and the curvature of the mirror; a second, faster mean notices light that has
   changed; neighbours on the same surface fill what is missing.
3. **Compose**: light times material, the sun, the sky, what glows.

## Decisions (Claude's calls)

- The visible surface's sunlight is not sampled but calculated, only its
  shadow is a ray. Without a sun of a size there is no noise in it.
- One path serves both the diffuse and the specular part, because its
  probability covers both.
- Images stay in the layout GENERAL, one memory barrier between two passes.
- No reservoirs (ReSTIR) yet: first the simple thing and its numbers.
- **GPU safety**: surfaces per path at most 16, rays per frame and per
  dispatch limited as for the reference; no mistake changes an address.

## Tests

- `realtime_on_cpu` runs the same shaders without a GPU. The plain mean of
  many frames must be the committed references in all scenes.
- `denoiser_on_cpu`: a calculated world with known light: error before and
  after, no light made or lost, places without a past, cuts, changed light,
  NaN and extremes.
- On the GPU: `rt_sum=1` against `renderer=1`, still and moving views
  against many samples.
- Deliberate mistakes 60 to 69, each caught.

## Non-goals

Reservoirs, moving objects, lamps as lights to aim at (glowing surfaces are
found by chance), transparency.
