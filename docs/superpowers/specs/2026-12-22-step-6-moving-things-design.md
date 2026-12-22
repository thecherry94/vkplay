# Step 6, part 1: rigid things that move

Date: 2026-12-22
Status: built on branch `moving-things`, tested on the CPU and on the RTX 2000
Ada (90 of the first 92 tests passed, the other two since their repair). The
design is Claude's call and open to change

## Intent

The node animations of a glTF file (translation, rotation, scale; step,
linear, cubic spline) play in every renderer: G-buffer, ray-traced shadows,
reference, real-time paths with denoiser, TAA, DLSS, Ray Reconstruction. No
skins, no morph targets. Budget: 0.3 ms per frame for a few hundred moving
objects. A scene without animation keeps its code path, its shaders and its
picture to the bit.

## The frame

    CPU  time -> poses -> world matrices of what moves -> check -> write the slot's buffer
    GPU  copy moving instances -> build TLAS -> barrier -> G-buffer -> light -> ...

1. **Loading** (`animation.*`). Keys as plain numbers, checked like the rest
   of the file: ranges, NaN, order of times, a limit for all keys together.
   The hierarchy is kept only for nodes that move: animated ones and what
   hangs below them, parents first. The loader numbers moving instances
   last, so "does it move" is one comparison, `instance >= first_moving`,
   and every table of moving things is one contiguous piece.
2. **World matrices** (`moving.*`). Pure functions from a time to matrices.
   One table of instances on the GPU, in fast memory; its last part, the
   moving ones, is overwritten by a copy in the frame's command buffer from
   a small buffer that exists once per frame slot. Behind it lies one more
   matrix per moving instance: **the new place minus the old one**. A point's
   movement is that matrix times the point; exact far from the origin,
   and exactly zero for what stands still.
3. **Rays.** One top-level structure per frame slot, rebuilt (not
   refitted: a build of a few hundred boxes is cheap and never gets worse)
   from a list whose moving part alone changes. Bottom levels stay. An
   object without a usable inverse (scaled to nothing) is left out for that
   frame, in the picture and for rays alike. Triangles in one piece
   (`compact_triangles`) are kept in the world for still objects, in the
   object's own space for moving ones; the shader turns those with the
   instance's matrix. A feature bit removes that code from still scenes.
4. **History.** The G-buffer gets one more image, `moved`: how far the
   surface has come since the last frame, in metres. It is a seventh colour
   image of the same pass, cleared to 0; pipelines of still objects leave it
   alone (device feature `independentBlend`). Motion vector, the
   expected old depth in TAA, and the old place in the denoiser follow from
   it. Without animation it does not exist and nobody asks.
5. **Time.** `animate` (speed; 0 stops it, 1 is as in the file) and `time`
   (holds the clock; negative: let it run). The reference starts its sum again only when a matrix changed.

## Decisions (Claude's calls)

- **GPU safety.** What a frame may change in the checked plan is the
  transform of the moving entries and their being left out. A check on the
  CPU compares everything else with the plan that was checked at loading,
  every frame, before the list is written; if it fails, the frame is not
  drawn: it stays black and the run ends with exit code 1. (First plan: keep
  using the last good structure. But then rays and rasterizer would disagree
  in silence.)
- Several clips in a file play together, each repeating after its own
  length, unless a clip moves a node that an earlier one moves already.
- Pictures use the fixed time step, so frame n is always the same.

## Tests

- CPU: keys with known answers; damaged files; matrices of a nested
  hierarchy; the plan and its checks, each broken on purpose; the real
  shaders in `realtime_on_cpu`, `denoiser_on_cpu`, `taa_on_cpu`; compact
  hits against the slow way on moving objects.
- GPU, from harmless to risky: listed at the top of
  `src/scenes/model/moving_tests.cmake`; first of all `gpu_accel_moving`,
  rays alone against a search on the CPU.
- Cost: `scripts/measure-moving.cmake` (GPU: 0.10 ms per frame for 400 objects,
  nothing measurable where nothing moves), `model_stats` (CPU: 0.11 ms per frame
  for 400 objects).
- Deliberate mistakes 100 to 109, all of which only make the picture wrong.

## Non-goals

Skins, morph targets, choosing or blending clips, animated cameras, motion of
what is seen in a mirror.

## Lamps that move (added later the same day)

The end of the list of lamps is written anew each frame, as the end of the
table of instances is: corners where they are now, and the chance per square
metre from the table's chance and today's area. The tables stay. One more copy
between the same two barriers, no change to a shader, nothing at all where
nothing that glows moves. A step costs the CPU about 27 ns per triangle
(measured while other programs kept it busy).
Mistake 109 leaves the lamps where the file has them.
