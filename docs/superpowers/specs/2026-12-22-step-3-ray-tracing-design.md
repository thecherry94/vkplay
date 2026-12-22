# Step 3 — first rays: G-buffer, acceleration structures, sun shadows

Date: 2026-12-22
Status: approved 2026-12-22
Builds on: step 2 (tag `step-2-real-scenes`)

## Intent

Today sunlight passes through Sponza's walls. This step gives the renderer
its first rays: one per pixel towards the sun. More important than the
shadows is what they stand on, because the path tracer (step 4) and the
real-time lighting (step 5) use the same acceleration structures, the same
hit data and the same G-buffer.

## Goals

1. Ray-traced sun shadows in the `model` scene, hard by default, soft with
   the sun's real size on request.
2. A G-buffer: the rasterizer writes surface data, a compute shader lights it.
3. Acceleration structures built from any loaded model, compacted.
4. From a hit, shaders reach the material, textures and interpolated
   surface of whatever was hit.
5. Proof that rays see what the rasterizer sees, before any shadow is trusted.
6. Tests that fail on broken pictures: each known way to get shadows wrong
   exists as a switch, and a test must fail when it is thrown.

## Non-goals

- Denoising, motion vectors, previous-frame data (step 5); soft shadows
  are noisy without them and that is accepted here.
- Bounce light and reflections by ray (step 4).
- Moving objects (step 6). The structure must not prevent them.
- Shadows from the sky's light.

## Approaches

1. **Ray query in a compute shader (chosen).** Rays are traced inline. No
   shader binding table, fits one material model, and the reference path
   tracer can use it too.
2. **Ray tracing pipelines.** Better when many different material shaders
   are hit in random order. We have one. To be measured again at step 5.
3. **Rays in the existing forward shader.** Least work, but step 5's
   denoising needs a G-buffer anyway.

For the first hit: rasterization stays. A visibility buffer pays off with
pixel-sized triangles (step 7). Later passes read the G-buffer through one
function, `load_surface(pixel)`, so its source can change.

## Decisions (all Claude's calls, from two research reports)

- **G-buffer, 18 bytes per pixel:** depth D32F; base colour + metalness
  RGBA8 sRGB; shading normal and geometric normal, octahedral, RG16 SNORM
  each (error below 0.004°); roughness + occlusion RG8. Emission is written
  straight into the HDR image. Position is rebuilt from depth.
- **Passes:** G-buffer → lighting and shadows (compute, into the HDR
  image) → tone mapping → UI.
- **Acceleration structures:** one bottom level per mesh with one geometry
  per part, one top level. Masked parts run the alpha test during
  traversal; all others are marked opaque.
- **Objects flattened to a plane** have no invertible transform, which the
  API requires. Their triangles are baked into world space.
- **One-sided surfaces cast shadows from both sides.**
- **Ray offset** along the geometric normal, starting at 0.1 mm + 10⁻⁵ ×
  distance; the tests decide the final value.
- **Settings:** `sun_size` (default 0; the real sun is 0.53°),
  `shadow_rays`, debug views for visibility, geometric normal and
  ray/raster mismatch.

## Tests (each seen failing first)

- **Rays against rasterizer:** primary rays hit the same part and triangle
  at the same depth. Catches wrong transforms, offsets and facing.
- **Shadows against arithmetic:** a new generated scene of simple shapes
  (box, sphere, thin post, low shelf, sheet with holes, mirrored L, tilted
  plane, closed room with thin walls). The checker intersects the shapes
  itself on the CPU and compares every pixel away from edges. **No wrong
  pixel is allowed**: in a simulation, ignoring the holes changed only 0.2 %
  of the picture, so a percentage would pass it.
- **Several views**, including close-ups: a sun 0.3° off is invisible in
  the wide view and wrong in 4606 pixels close up.
- **Light leaks:** inside the closed room every pixel is dark.
- **Speckle:** none on the lit tilted plane, near, at 30 m and at 1 km.
- **Soft shadows:** width of the half-shadow against the computed one.
- **Final picture:** shadowed ground equals the picture with the sun off.
- **Breakages on purpose:** `--set break=N` for each mistake; every one
  must be caught.
- One run with GPU-assisted validation, which checks ray query use.

## Done when

- Sponza, the helmet and the test scenes render with shadows, without
  validation messages, looked at from several sides, on both GPUs.
- Sponza at 1920x1080 on the NVIDIA GPU stays under 16.6 ms; expected 2 to
  4 ms (an estimate; no published figure for this GPU was found).
- All breakages caught; chapters written; reviewed; tagged `step-3-first-rays`.

## Left to the builder

Module names, struct layouts, build batching, the exact scene contents and
poses, tolerances at edges, mip level for alpha tests along rays.
