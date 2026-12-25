# Large worlds, dense geometry and characters: which parts to take
Date: 2026-12-23. Status: research. Nothing here was built or run; the code was read.

Facts carry their link. **[O]** seen in our own code or notes, **[C]** calculated here, **[I]** my conclusion, **[2nd]** second-hand: a search
result or a page that reports what somebody else measured. Copies of the projects lie in the git-ignored `build/research/worlds/`.

This goes on from `dynamic-worlds.md` (steps 7.1 to 7.4 there) and changes the order it proposes; the reason is the frame itself. The G-buffer
takes 0.55 of 14.7 ms on the RTX 2000 Ada and 0.23 of 10.1 ms on the RTX 3080 [O], so everything that only makes the raster half cheaper can win at
most 4 % or 2 % [C]. Memory, and what rays see, come first.

| Part | Where from | What it brings | Cost, card, source | Effort | How sure |
|---|---|---|---|---|---|
| 1. Our triangle table per mesh, not per object | our own `compact_triangles.*` | large scenes at all: today every copy of a tree costs 96 bytes per triangle, and above 8.4 million the table is left out | the table is worth 30 % of the path time [O] | medium | high |
| 2. One level of detail per object, the same for raster and rays | [Timberdoodle](https://github.com/Sunset-Flock/Timberdoodle), `src/scene/mesh_lod.hpp`, `scene.cpp` (Apache 2.0); levels by [meshoptimizer](https://github.com/zeux/meshoptimizer) (MIT) | cost follows pixels; every card; no self-shadowing by mismatch | about twice the memory of structures and indices [C]; no times published | medium | high |
| 3. Texture levels on demand | [Wicked Engine](https://github.com/turanszkij/WickedEngine), `wiResourceManager.cpp`, `globals.hlsli` (MIT) | scenes with more textures than memory | one bit-or per hit; no times published | medium | high |
| 4. Dense scenes with clear licences | threedscans, Bistro, Junkworld: table below | something to measure 1 to 3 with | 116 MB to 6 GB | small | high |
| 5. Two-pass culling with last frame's depth | [niagara](https://github.com/zeux/niagara), `drawcull.comp.glsl`, `depthreduce.comp.glsl` (MIT) | less raster work with very many objects | at most our 0.55 ms [C] | medium | works: high; pays here: low |
| 6. Skin: one ray under the surface, for one path per pixel | [ReSTIR-SSS](https://github.com/MircoWerner/ReSTIR-SSS) (MIT); idea also in [RTXCR](https://github.com/NVIDIA-RTX/RTXCR) (NVIDIA's terms) | faces that do not look like plaster | 0.43 ms for 1 sample, **RTX 3070** ([paper](https://cg.ivd.kit.edu/publications/2024/restir-sss/restir-sss.pdf)) | medium | medium |
| 7. A real head and body | [ICT-FaceKit](https://github.com/ICT-VGL/ICT-FaceKit), [Rocketbox](https://github.com/microsoft/Microsoft-Rocketbox) (both MIT) | repairs the walker's crude face | 26,719 vertices for a head | medium | high for the licence |
| 8. Hair as cards with holes | our `opacity.*`; no foreign code | hair on 8 to 10 GB cards that know no strands | like foliage: micromaps [O] | medium | medium |

## The questions, answered shortly
- **Clusters, levels per object, or meshlets?** Levels per object [I]. Clusters (CLAS) run on every RTX card, but for geometry that stands still
  their authors advise ordinary structures
  ([vk_animated_clusters](https://github.com/nvpro-samples/vk_animated_clusters): "FAST_TRACE triangle BLAS are still the best option"); Remedy does
  the same in *Alan Wake 2*, since rays were about 0.5 ms slower through clusters
  ([blog citing their GDC talk](https://mavenkim2.github.io/2025/11/09/interactive-moana-part2.html) [2nd]). Meshlets for the raster half only
  would give two geometries that disagree.
- **What do rays see when the levels differ?** Dark blotches: surfaces shadow themselves. NVIDIA's renderer of exactly our kind (raster first, paths
  after) found them at **one** level of difference, and a 64 times longer minimum distance did not cure it
  ([raster_hybrid.md](https://github.com/nvpro-samples/vk_lod_clusters/blob/main/docs/raster_hybrid.md)). Others hide it: niagara traces one fixed
  level (error 3 mm) and starts its shadow rays 1 cm away; Unreal offers a normal bias and says that artefacts stay as long as the two geometries
  differ ([forum](https://forums.unrealengine.com/t/raytracing-create-nanite-artefacts/2704982) [2nd]). Only equal levels cure it. What the camera
  does not see may be coarser.
- **What runs on the RTX 3080, what pays only on newer cards?** Levels run everywhere, clusters from Turing on; micromaps
  work on Ampere but are not accelerated there [O]; PTLAS I did not check per card. Hair spheres (LSS) are in
  hardware on RTX 50 only. *Alan Wake 2* gained about 10 % on an RTX 3080 from clusters
  ([report](https://tech4gamers.com/alan-wake-2-rtx-mega-geometry-performance-boost) [2nd]), against its own many animated structures.
- **Primary rays instead of a raster?** They have caught up where triangles are small. Same renderer, RTX PRO 5000 Blackwell, 2560x1440, paths with
  primary rays against raster plus paths: coarse Caldera 13.49 : 12.29 ms, Junkworld 11.47 : 11.56, very dense Zorah 16.15 : 17.23 (same document).
  [RTXPT](https://github.com/NVIDIA-RTX/RTXPT) traces its first surface too (`Docs/Design.md`). For us, with 0.23 to 0.55 ms of raster and coarse
  scenes, the raster stays [I]. Primary rays would make depth of field, level changes and hair cards simpler, so the choice should be measured
  again with the first dense scene (step 7.1 below).

## The best parts

### 1. The triangle table per mesh
`compact_triangles.h` keeps every triangle of every **object** in world space: 96 bytes each, at most 2^23 (768 MiB); above that it logs a warning
and the slower way is taken [O]. That removes the use of instances: 1000 copies of a tree with 20,000 triangles need 1.9 GB [C]. It is
the first thing that breaks in a large scene, and it is worth 30 % of the path time (book, "Faster paths") [O].
- **How:** one entry per triangle of a *mesh*, in the mesh's own space; the shader multiplies by the object's matrix. The path for moving objects does
  that already (`tangents.w`), so the change makes the special case the normal one [O]. `first` then holds one number per primitive and level.
- **Files:** `compact_triangles.*`, `shaders/compact.slang`, `fast_paths.*`, `tests/test_fast_rays.cpp`. `light_list.*` stays in world space, but
  it also grows with every copy of a lamp.
- **Measure first:** Sponza and the court with every object sent the way of the moving ones, as a trial. **Drop** the single form if it
  loses more than 5 % of the path time: then keep world space for meshes used once and object space for all others.
- `dynamic-worlds.md` still says the table is wrong for moving things; that has been repaired since [O].

### 2. One level of detail per object
Timberdoodle is a small project with the design that fits us best. At loading, each mesh gets up to 16 levels, each with half the triangles
of the one before (`meshopt_simplifyWithAttributes`, normals and texture coordinates weighed, the errors added up), until the error grows too large;
usually 8 to 12. **Each level gets an ordinary BLAS.** Per frame the CPU projects the object's box on a plane that faces the *object*, not the view,
and takes the coarsest level whose error stays under a pixel. So turning the head changes nothing, and things behind the camera, seen in mirrors
and shadows, get a sensible level too. Draw list and TLAS read the same number: mismatch cannot happen.
NVIDIA arrived at the same for its distant objects: whole levels that match a cached BLAS
([raster_discrete_lod.md](https://github.com/nvpro-samples/vk_lod_clusters/blob/main/docs/raster_discrete_lod.md)).
- **How it fits:** simplified indices point into the same vertices. A level is therefore only another `first_index` and count in `GpuInstance`, and
  another address in the TLAS list [I]. Levels are made at load time beside `model_data.*` and kept on disk like textures (`texture_cache.*`);
  structures in `accel_plan.*` / `accel.*`; the choice is a pure function next to `frustum.*` with its own unit test. A scene that stands still
  has one fixed TLAS today and would need the per-slot ones (`AccelTurn`). Glowing meshes and bent ones keep level 0, because `light_list.*`
  and `skin.*` count their triangles. The reference always takes level 0.
- **Memory:** compacted structures take 21 to 27 bytes per triangle (table in the
  [Moana blog](https://mavenkim2.github.io/2025/11/09/interactive-moana-part2.html)). The animals of threedscans, 7.9 million triangles, would need
  about 340 to 420 MB with all levels, plus 190 MB of indices [C].
- **Changing levels:** a jump under one pixel of error should pass; if not, two levels at once with complementary ray masks and a random mask per ray
  ([Lloyd and others](https://developer.nvidia.com/blog/implementing-stochastic-lod-with-microsoft-dxr)). It doubles the objects and uses up the
  masks, so only if a film shows pops.
- **Measure first:** view 8 (rays against raster) at every level; `films.py` for a slow flight past the statues, `swim` with and without levels;
  path time with level 0 everywhere against chosen levels. **Drop it** if rays gain under 5 %: they pay for depth of the tree, not for the number of
  triangles, so the gain may be memory alone. Then it can wait for step 7.6.
- **Known weakness:** foliage. Simplification eats loose leaves; the author of the Moana renderer gave up on levels partly for that reason
  ([part 3](https://mavenkim2.github.io/2025/11/19/interactive-moana-part3.html)). `clusterlod.h` of meshoptimizer has a repair that
  widens the remaining leaves. Plants first keep level 0 and their micromaps.

### 3. Texture levels on demand
Wicked Engine needs about 250 lines and no special hardware, and it is the smallest design I found that works. Only the small end of each texture (up to 64 KB) is
loaded at first. Shaders write the wanted size as one bit into a word per material (`write_mipmap_feedback`: or over the wave, then one atomic
or). The CPU reads the words back; one thread of low priority adds one finer level per round, or drops those nobody wants: it makes a **new image**, copies the levels
it has on the GPU and reads only the new one from the file. The main thread swaps the image and lets the finer level fade in by the lowest allowed
level of the view. Levels go after 255 rounds without a request, after 4 when more than 80 % of the memory budget is used.
Godot does the same by replacing the texture at another level (`scene/resources/streamed_texture.cpp`, MIT).
- **How it fits:** `texture_cache.*` already writes KTX2, where each level has its own place in the file; `texture_table.*` needs "replace number N
  after `kFramesInFlight` frames"; `upload.*` carries the bytes. The request comes from the G-buffer pass and from the hits of the paths, which know
  the level from their cones (`fast_cones`) [I]. The Moana renderer records only first hits, with a cheap `WaveMatch` to drop doubles; that is
  enough to begin with, since later hits use coarse levels.
- **Rule for safety:** the shader never sees a number whose image is not complete, and the CPU checks it (`scene_data_problem`) [I].
- **Measure first:** how much of the textures of Bistro is wanted in one place at 1080p: a readback of the words alone answers it. **Drop it**, or put it off, if
  that is more than half: then better formats bring more.

### 4. Two passes with last frame's depth
niagara: draw what was visible in the last frame, reduce the depth to a pyramid (with reversed depth: the minimum), test all other boxes against
it, draw what appears, remember it. NVIDIA describes why one pass is not enough: holes for a frame
([raster_twopass_culling.md](https://github.com/nvpro-samples/vk_lod_clusters/blob/main/docs/raster_twopass_culling.md)).
Rays do not profit: what is hidden from the camera must stay in the TLAS. **Measure first:** the time of the G-buffer in Bistro and Junkworld. **Drop it** while that
is under 1 ms. The same pyramid says which objects are hidden, and those may get a coarser level for rays; this may be worth more than the raster [I].

### 5. Skin with one path per pixel
At the first hit on skin, with the probability of the diffuse part: draw a distance and a colour channel from Burley's profile, step aside in the
tangent plane, send one short ray down to find the surface there, light *that* point as usual, weigh by the profile. The paper behind ReSTIR-SSS
measured this plain form at 0.43 ms (1 sample) and 2.27 ms (6) on an RTX 3070, without the G-buffer and at a picture
size I did not find; its reservoirs cost 2.7 to 5.9 ms and are not for us.
NVIDIA's newest talk uses 4 rays per pixel, needs one sample, and lets Ray Reconstruction clean it: 2.38 ms for the whole kernel at 1080p on an RTX 5090
([SIGGRAPH 2025](https://www.advances.realtimerendering.com/s2025/content/sss-siggraph-2025-advances-published.pdf)). Thin parts such as ears
need one more ray through them (RTXCR guide). Capcom's blur in screen space left ghosts in hair with Ray Reconstruction
([report](https://wccftech.com/re-engine-path-tracing-ser-restir-gi-dlss-rr/) [2nd]): a reason to do it with rays.
- **How it fits:** a material flag and radius in the glTF `extras`, as `porosity` today; the step in `realtime_paths.*` and `pathtrace.slang`, so
  that the reference has it too, with the full profile. For our own denoiser the light must be divided by the skin's colour as before.
- Ray Reconstruction has inputs for screen-space skin and for depth of field (`ColorBefore/AfterDepthOfField` in
  `nvsdk_ngx_defs_dlssd.h`) that `dlss-notes.md` does not mention [O].
- **Measure first:** a head under one lamp against the reference; noise and `swim`. **Drop it** if it costs over 1 ms on the RTX 2000 Ada
  with a face filling a third of the picture.

### 6. A head, a body, hair
- **Head:** ICT-FaceKit is made from light-stage scans: eyeballs, teeth, wet rim of the lids, lashes, expressions as morph targets. We have no
  morph targets, so choose one face and expression offline, reduce it, and write it by a tool as our other models.
- **Body:** Rocketbox has 115 people with skeletons, four sizes each, and 417 recorded motions, as FBX: convert once with Blender, commit glTF. Its
  recorded walk could replace our calculated one. [Anny](https://github.com/naver/anny) (Apache 2.0) makes bodies of any age, but its
  installer may fetch parts for non-commercial use: check each file. MakeHuman's own shapes are
  [CC0](https://static.makehumancommunity.org/about/license.html).
- **Eyes:** separate meshes for eyeball and cornea; the cornea needs `transmission` and `ior` (step 6.6 in `dynamic-worlds.md`). Until then an
  opaque eye with a sharp highlight. **Cloth:** the missing part is sheen, which we name but do not draw; I looked no further into it.
- **Hair:** strands cost too much on our cards: 13.7 million segments take 2.4 GB as LSS and 3.4 to 4.0 GB as triangles, on an RTX 5090
  (`docs/RtxcrLssPerf.md` in RTXCR). Cards with alpha run through our micromaps today. The hair *material* (one lobe along the strand, "far field") can come
  with cards; code only from papers, since RTXCR is under NVIDIA's terms.

## Scenes and models
| Scene | Size | Licence | Use |
|---|---|---|---|
| [threedscans animals, statues](https://github.com/nvpro-samples/vk_lod_clusters/blob/main/docs/scenes.md) | 128 and 116 MB; 7.9 and 6.9 M triangles | no terms on today's site: fetch, never commit | **first**: dense, small, no textures |
| Bistro ([glTF for niagara](https://github.com/zeux/niagara_bistro)) | not checked | CC BY 4.0 ([list](https://lf-aswf.atlassian.net/wiki/spaces/DPEL/pages/11436337/Links+to+Open+Assets)) | **second**: textures, many objects; pictures may be shown |
| [Junkworld](https://github.com/nvpro-samples/vk_lod_clusters/blob/main/docs/scenes.md) | 5.95 GB; 681 M triangles, 2.0 M instances, 3x3 km, camera paths | **CC0** | the large world, later; parts of it now |
| Zorah, geometry only (same page) | 7.2 GB; 1.6 G triangles | MIT | only with clusters |
| [Intel's Sponza and Jungle Ruins](https://www.intel.com/content/www/us/en/developer/topic-technology/graphics-research/samples.html) | 3.71 GB and 4.0 GB | "Creative Commons Attribution"; a copy on Sketchfab says non-commercial | high-resolution textures; dense plants |
| Zero Day (same list as Bistro) | not checked | CC BY 4.0 | thousands of lamps |
| Emerald Square, Sun Temple (same list) | not checked | CC BY-NC-SA | tests only |
| [Caldera](https://github.com/activision/caldera) | 17.5 M primitives, USD, no materials | Activision's, non-commercial | no: shape only |
| Moana island | 6 GB and more | Disney's: research and software development | no: Ptex, over 30 M instances |
| [Poly Haven](https://polyhaven.com/license) | single things | CC0 | filling our own scenes |

## Looked good, not for us now
- **Clusters with continuous levels** (vk_lod_clusters, Apache 2.0): the best there is for hundreds of millions of triangles, but its streaming,
  its allocator and its two rasterizers are larger than our renderer, the GPU writes the addresses that builds follow (our rule: checked on the
  CPU), and a hang in it was repaired only in November 2026 (its CHANGELOG). Again when one *single* mesh is too large for one level.
- **Clusters for characters:** 8.4 million moving triangles in 0.8 ms instead of 2.8 to 5.2 (RTX 6000 Ada). We bend one figure for 0.1 ms.
- **Clusters to save memory:** they halve it (Moana blog; 8 GB laptop RTX 4070). Worth remembering when memory is what stops us.
- **PTLAS:** TLAS 1.93 to 0.42 ms with 3 million instances, rays slower by 0.18 ms (`partitions_and_ptlas.md`). Not below some 100,000 objects.
- **Structures per cluster group without NVIDIA's extension** ([Carrot](https://jglrxavpok.github.io/2024/08/21/recreating-nanite-raytracing.html),
  MIT): one BLAS per cluster took over 4 GB in Bistro and crashed; per group it works, with a readback and many overlapping boxes. No times given.
- **Streaming by what rays hit** (`hitbased_streaming.md`): 14 to 44 % less memory, 0.10 to 0.68 ms slower, and never comes to rest under paths.
- **Bevy** (MIT/Apache): meshlets for the raster, plain meshes for rays: two geometries, the very mismatch.
- **RTXTS** (sampler feedback): says itself that it does not support Vulkan. **Neural textures** (RTXNTC): decoding while sampling only advised from
  Ada on, one unfiltered texel per look, so more noise; compressing needs CUDA; NVIDIA's terms.
- **TressFX** (MIT): strands for a raster; rays need a stand-in. The same holds for
  [TU Wien 2026](https://www.cg.tuwien.ac.at/research/publications/2026/LIPP-2026-HAIR/LIPP-2026-HAIR-paper.pdf), 1.9 to 3.4 ms on an RTX 5080.
- **IDKEngine**: no licence found, so nothing to take.

**For `wanted.md`:** *Scale Up Ray Tracing in Games with RTX Mega Geometry* (GDC 2025, [Remedy and NVIDIA](https://www.nvidia.com/en-us/on-demand/session/gdc25-gdc1006/)): only
seen as cited by others, would settle clusters against BLAS with numbers. The Vulkanised 2026 talk on hair in Vulkan (Jiho Choi, NVIDIA): behind a
check for robots. **Not looked into:** motion blur, HDR output, and the engine beyond (gameplay, physics, audio, editor), which needs its own search.

## Proposal: step 7 in chapters
Each step is measured on both cards before and after; a step whose gate fails is left out and the chapter says why.

| Step | One sees | Test, and the mistake it must catch | Gate |
|---|---|---|---|
| 7.1 Millions of triangles | the statues, slowly; a table of where time and memory go, and primary rays against the raster | view 8 clean; counts and bytes as calculated | none: it decides the rest |
| 7.2 One table per mesh | the same picture, far less memory with copies | `fast_rays` against the usual way; wrong matrix for a copy | at most 5 % slower paths |
| 7.3 Levels of detail | coloured levels; cost follows pixels | view 8 clean at every level; rays one level coarser than the raster | paths 5 % faster, or memory needed |
| 7.4 Textures on demand | Bistro within a set budget, levels coloured | after 60 frames the same picture as with everything loaded; a request that is lost | under half of the bytes wanted |
| 7.5 Many objects | a wood of copies; the CPU fills arrays, then a compute pass does | identical to the bit, same number of draws; one count too small | CPU time of recording over 1 ms |
| 7.6 Geometry on demand | a flight over a world that does not fit | coarsest level always there; a budget is kept; structures freed one frame too early (found on the CPU) | a scene that needs it |
| 7.7 Two passes with old depth | objects drawn, behind a wall and not | the same picture while turning; no second pass | G-buffer over 1 ms |
| 7.8 Clusters, PTLAS: yes or no | the numbers | as `dynamic-worlds.md` 7.3 and 7.4 | one mesh too large for one level, or 100,000 objects |

7.6 takes its loop from [streaming.md](https://github.com/nvpro-samples/vk_lod_clusters/blob/main/docs/streaming.md): requests, a budget per frame, a patch in the next frame,
removal after an age. Its unit would be a whole level of a mesh, chosen by the CPU, which knows from 7.3 what it wants; so no readback is needed [I].
Beside the steps, at any time: the head and body (part 6), then skin (part 5).
