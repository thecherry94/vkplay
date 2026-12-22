# Step 2 — real scenes, real materials, measured

Date: 2026-12-22
Status: approved 2026-12-22
Builds on: step 1 (tag `step-1-interactive-core`)

## Intent

The goal is a fast game renderer in the class of Cyberpunk 2077. Step 1
draws three generated objects with a placeholder light model. Step 2 loads
real models, shades them with the material model the whole industry uses,
and starts measuring speed. Ray tracing (step 3) and the path tracer
(step 4) reuse the scene data, texture table, materials and HDR output.

## Goals

1. `--scene model --model <file.gltf|.glb>` shows a static glTF scene:
   node hierarchy, many meshes and materials, textures.
2. Physically based materials: base colour, metalness, roughness, normal
   map, occlusion, emission; alpha-masked cutouts (Sponza's plants).
3. All textures in one table, materials and object data in GPU buffers.
   Nothing is bound per object any more.
4. Shading in a floating-point HDR image, then exposure and tone mapping
   into the display image. Exposure is adjustable in the panel.
5. GPU time per pass in the panel, and `--benchmark`: fixed scene, size
   and camera, no window, no vsync, results as text and JSON.
6. Screenshots without a window, as the benchmark needs that path anyway.
   (It also removes one obstacle for the later Linux port.)
7. Book chapters for each technique.

## Non-goals

- Shadow maps, screen-space reflections, screen-space occlusion: step 3's
  ray-traced shadows and step 5's lighting replace them.
- Environment maps: step 4. Until then a simple computed sky lights
  surfaces from around, so metals are not black.
- Animation, skinning, blended transparency (step 6), texture
  compression and streaming (step 7).
- A material editor or our own scene file format.

## Changed against the roadmap

- **G-buffer moves to step 3, motion vectors to step 5**, where something
  first uses them. Built now they would be untested guesses.

## Anti-goals

- Pictures that look plausible but are physically wrong. The material
  code is the reference for everything later, so it is tested by numbers.
- A committed file whose licence does not allow it: the repository is
  public.

## Approaches

1. **Table-based ("bindless") forward renderer (chosen).** One texture
   table, material and object buffers, one shader. Ray tracing needs
   exactly these tables, because a ray can hit any object.
2. **Keep binding textures per object.** Quicker today; thrown away at
   step 3 and slow with many objects.
3. **Deferred renderer now.** Pays off with many lights, which we do not
   have; the G-buffer comes in step 3 with its first user.

## Decisions (all Claude's calls)

**Loading.** `cgltf` v1.15: one portable C header, pinned. Result is a
plain CPU structure (meshes, materials, textures, instances) uploaded in
one go. Missing tangents are computed. Unsupported required extensions
are an error naming the extension.

**GPU data.** Vertices, indices, materials and instances in large shared
buffers. Shaders read vertices through buffer addresses, as ray tracing
will. Colour textures sRGB, all others linear; samplers follow the file.

**Materials.** glTF's metallic-roughness model: GGX distribution, Smith
height-correlated visibility, Schlick Fresnel, Lambert diffuse. Kept in a
Slang module of its own that the ray-tracing shaders will import. The
shader build therefore starts tracking imported files (a known gap).

**HDR.** `R16G16B16A16_SFLOAT`; exposure in stops; the Khronos PBR Neutral
tone mapper as default because it preserves base colours, ACES-style as an
option. The tone-map pass belongs to `src/base`.

**Performance.** GPU timestamps per named pass. Drawing skips objects
outside the view. The benchmark reports median and 95th percentile.

**Test models.** A script downloads pinned revisions of Damaged Helmet,
Metal-Rough Spheres and Sponza from Khronos' sample repository, with
checksums, into a git-ignored folder. Their licences differ (Sponza:
Cryengine agreement; Damaged Helmet: partly non-commercial), so none is
committed, and book figures made from them carry credits. Tests that must
always run use a small glTF file we generate ourselves and commit.

**`shapes` and `triangle`** stay as they are: chapters refer to them.

## Tests (each seen failing first)

- Unit: loader on our small file (hierarchy, transforms, materials,
  both `.gltf` and `.glb`), malformed and missing files.
- Materials by numbers: a white surface in uniform light returns no more
  light than it receives, at every roughness; reciprocity holds; the
  shader agrees with a CPU reference.
- Image checks on our small file: metal against non-metal, roughness,
  normal-map direction, cutouts, tone-mapped values at known exposure.
- Downloaded models: rendered under validation and looked at by Claude
  from several sides; skipped, visibly, when not downloaded.
- Benchmark: exits by itself, valid JSON, plausible non-zero times. The
  regression check compares with a stored baseline for this GPU and is
  run on request, not in the normal suite, because timings vary with
  laptop power state.

## Done when

- Damaged Helmet, Metal-Rough Spheres and Sponza render correctly, with
  no validation errors, in debug and release.
- Sponza at 1920x1080 is measured on the NVIDIA GPU and stays under
  16.6 ms of GPU time (60 frames per second).
- Screenshots and benchmark run without creating a window.
- Chapters written, `CLAUDE.md` updated, independent review done, tagged
  `step-2-real-scenes`.

## Left to the builder

Module names and signatures, buffer layouts, table size, the sky formula,
contents of the generated test file, tolerances, download script details.
