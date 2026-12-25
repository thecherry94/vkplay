# Step 6: a world that moves, built so that step 7 fits
Date: 2026-12-22. Status: research. Nothing here was built or run.

Marks: **[R]** read in the source given, **[O]** seen in our own code or files, **[C]** calculated here, **[I]** inferred, not proven. Numbers in
brackets point to the list of sources at the end.

## Recommendation
1. **Skin and morph once per frame in a compute shader, into the tail of the vertex buffer we have.** Every shader finds a vertex through
   `GpuInstance::first_vertex` and `first_attribute` [O]. If these numbers point into the tail, raster, shadow rays and path tracer work unchanged
   [I].
2. **Keep the previous frame's positions and matrices.** Two copies of the deformed positions, used in turn, and one table of previous transforms.
   Motion then comes from one function everywhere.
3. **Rebuild the TLAS every frame; refit deforming BLASes and rebuild a few per frame within a budget.** NVIDIA advises exactly this for the TLAS [R1,
   R2]; moving rigid objects then cost no BLAS work.
4. **Let the CPU decide and the GPU read tables.** Draws, instances and TLAS records become arrays. In step 6 the CPU fills them, so it can check
   every address. In step 7 compute shaders fill the same ones.
5. **Do lights before glass, glass before particles.** Lights matter for ReSTIR (step 5) as well.
6. **Do not build on cluster structures yet.** Vulkan has them from NVIDIA only. Keep them possible by hiding "how an object got its BLAS" and "which
   triangle was hit" behind one function each.
7. **First GPU-driven step: `vkCmdDrawIndexedIndirectCount` with two-pass Hi-Z.** It works everywhere. Mesh shaders come with clusters, once triangles
   are the measured problem. Today they are not: a leaner depth pass gained nothing in Sponza (the book, "Lean scene data") [O].

One correction to the task: we build one BLAS per **mesh**, with its primitives as geometries, not one per primitive (`accel_plan.cpp`) [O]. That is
what AMD recommends [R3]. Keep it.

## What exists today
| | Vulkan status in 1.4.372 (`vk.xml`) [R4] | Our NVIDIA GPU |
|---|---|---|
| `VK_KHR_acceleration_structure`, ray query | ratified, all vendors | in use |
| `VK_EXT_mesh_shader`, `VK_EXT_device_generated_commands` | multi-vendor | named in the installed driver [O] |
| `VK_EXT_opacity_micromap` | now promoted to `VK_KHR_opacity_micromap` | EXT in use; this driver does not name the KHR one [O] |
| `VK_NV_cluster_acceleration_structure` (CLAS) | NVIDIA only, not ratified | since driver 572.16 [R5], from Turing on [R6]; named in our driver, 597.01 [O] |
| `VK_NV_partitioned_acceleration_structure` (PTLAS) | NVIDIA only | named in our driver [O] |
| `VK_AMDX_multi_level_acceleration_structure` | provisional, AMD only | no |

- **"Named in the driver" is not "offered by the device".** I searched the driver file and ran nothing. List the device's extensions once, when the
  GPU is free.
- **No KHR or EXT version of clusters or PTLAS is in the registry** [R4]. DirectX has a cross-vendor preview (28 October 2026): all RTX GPUs, Radeon
  RX 9000, Intel Arc B and some Core Ultra, no new hardware needed [R7]. A Vulkan equivalent is plausible, but I found none announced [I]. The DirectX
  design is close to NVIDIA's.

## Data layout
**Vertex buffer.** Static part as today, then one region per deforming object:

```
[static positions][static attributes] | obj 0: positions A | positions B | attributes | obj 1: ...
```

- Positions A and B alternate **per frame, not per frame slot**, like all our history. `first_vertex` counts positions of 12 bytes, so each region
  starts at a multiple of 3 words.
- Attributes (normal, tangent, packed uv) need one copy: nothing asks for last frame's normals.
- Deforming objects share the static indices. The buffer gains no new usage: it already has storage, address and build input [O]. `position_bytes` no
  longer covers everything a build reads; give builds a third range, next to `vertices` and `baked`.
- Joints and weights (8 x 8 or 16 bits) and morph deltas are separate buffers that only the skinning shader reads.

**Tables**

| Table | Holds | Written by |
|---|---|---|
| `GpuInstance` (80 bytes, exists) | current matrix, where the vertices are | CPU, one copy per slot; step 7: GPU |
| `GpuInstanceBefore` (new, 64 bytes) | previous matrix (48), previous `first_vertex`, flags | the same |
| joint matrices | 48 bytes each | CPU, one copy per slot |
| TLAS records | 64 bytes each, Vulkan's layout | CPU per slot; step 7: GPU |
| draws | `VkDrawIndexedIndirectCommand`; `firstInstance` = instance number | CPU; step 7: GPU |
| lights | see step 6.5 | CPU for lamps, GPU for glowing triangles |

A separate table for "before" keeps the 80 bytes small that every ray reads. **Rules:**

- **One pose per object and frame.** Skinning, raster and BLAS use the same positions. Whoever skips the refit also skips the skinning; otherwise the
  surface shadows itself.
- **An object that did not move says so:** previous = current. After skipping a frame, after a jump of the animation and for new objects, copy; do not
  leave the old number standing.
- **Stable numbers.** An instance or light keeps its number for life. Reservoirs and PTLAS both need that.
- (Repaired since: things that move keep their triangles in their own space, see `compact_triangles.h`. For the order of step 7 see the newer
  `best-parts-worlds-and-characters.md`.) **`compact_triangles` holds world-space triangles** [O], so it is wrong for anything that moves. Mark moving instances and send their hits through
  `load_corner`. Static ones keep the fast way.
- **Flattened objects** (`needs_baking`) have world-space vertices too: treat a moving one as deforming.
- **A skinned mesh ignores its node's transform** [R8]: its instance matrix is the identity (or the character's root, taken out of the joints, which
  keeps numbers small far from the origin [I]).

## Order of a frame
```
CPU   sample animations -> joints, instances -> update plan (who is skinned, refit, rebuilt) -> check -> write slot
GPU   1 skin and morph (compute, all objects, no barriers between)
      2 barrier: compute write -> build read, vertex and compute read
      3 BLAS refits and rebuilds in one call, each with its own scratch
      4 one barrier: build write -> build read
      5 TLAS build
      6 barrier: build write -> ray query read
      7 G-buffer (step 7: cull, draw, Hi-Z, cull again, draw again)
      8 lights: list of glowing triangles, choice table
      9 lighting or paths; glass; particles; upscaler; tone mapping
```

- We have one queue. Frames run on it in order, so one TLAS and one of each BLAS are enough, **if** the first barrier of a frame also waits for the
  previous frame's reads of what is overwritten (build and ray query reads -> build write; vertex and compute reads -> compute write) [I].
- Async compute can hide build time [R1], but would need second copies of the structures. Measure first.
- The reference path tracer adds up many frames. It needs a **frozen time** (`--set time=`), otherwise it collects motion blur. A change of time must
  restart its sum.

## Refit or rebuild
What Vulkan demands of an update [R9]: built with `ALLOW_UPDATE`; same flags, geometry count, formats, triangle counts, index values **and the same
`maxVertex`**; no triangle may turn active or inactive (NaN). Our `accel_describe` puts the offset into `firstVertex` and `maxVertex`. With copies A
and B in turn, `maxVertex` would change every frame. So for deforming parts: address = start of the copy, `firstVertex` = 0, `maxVertex` = count - 1.

| Kind | Flags | Policy |
|---|---|---|
| static | FAST_TRACE, compacted | as today |
| rigid, moving | the same | only the TLAS changes |
| skinned, near | FAST_TRACE + UPDATE | refit each frame; rebuild in turns |
| foliage | FAST_BUILD + UPDATE, compacted | refit only, never rebuild: *Indiana Jones* does this; 1027 -> 606 MB [R10] |
| particles, tearing things | FAST_BUILD | rebuild each frame |

- **Rebuild in turns:** each frame, rebuild the objects with the highest (frames since rebuild x size on screen) until a budget of triangles is used
  up; start with 25,000. Rebuild at once after a change of animation.
- **Never rebuild into compacted memory**: the new structure may be larger [R10].
- **Do less far away:** small objects are skinned and refitted every 2nd or 4th frame, off screen too, because shadows and mirrors still show them.
  Choose by size, not by the camera's view alone.
- NVIDIA's advice is at most 2 ms for all builds [R1]. Our budget: **1 ms**, since we have 16.7 ms in total.

## Expected cost
Published numbers, and the same scaled to our GPU by peak TFLOPS (91 against 14.5, factor 6.3). The scaling ignores memory and power limits: read it
as "within a factor of two" [C].

| Work | Measured by others | For us, 10 characters of 20,000 triangles |
|---|---|---|
| BLAS refit | 8.43 million triangles in 2.78 ms, RTX 6000 Ada [R5] | about 0.4 ms |
| BLAS rebuild | 10 % rebuilt, rest refitted: 5.22 ms, same [R5]; so about 27 ms for all [C] | all: 4 ms; one per frame: 0.4 ms |
| cluster templates instead | 0.80 ms, same; rays 5 % slower than with refits [R5] | about 0.1 ms |
| TLAS rebuild | 3 million instances in 1.93 ms; PTLAS 0.42 ms, rays 15 % slower; GPU not named [R11] | hundreds of objects: under 0.1 ms [I] |
| many lights, all shadowing and shading | 5.5 ms, PS5, 1080p, 1 sample (MegaLights) [R12] | depends on step 5 |
| light tree | update under 1 ms, thousands of lights, RTX 2080 Ti [R13] | not first choice |
| skinning; two-pass Hi-Z | no isolated numbers found | skinning under 0.1 ms [I]; Hi-Z must earn its place |

**Memory** [C]: refittable BLASes take 67 bytes per triangle (564 MB for 8.43 million [R5]). One character (20,000 triangles, 12,000 vertices) needs
1.3 MB of BLAS and 0.4 MB of vertices; a hundred different ones 180 MB. *Assassin's Creed Shadows* keeps 2000 BLASes and 30,000 instances in 320 MB,
and leaves characters and moving plants out of its rays altogether [R14]. We need not, at our scale.

## The work in small steps
Mistakes get numbers from 60 on. All of them only make the *picture* wrong; what could make the GPU read wrong memory is tested on the CPU (see
Pitfalls). Scripted runs step time by 1/60 s, so frames repeat.

| Step | One sees | The test that proves it | Deliberate mistake it must catch |
|---|---|---|---|
| 6.1 rigid motion | boxes move with their shadows | hand-calculated keys; box corners found by camera maths at three times; view 8 (rays against raster) finds no difference | 60: TLAS gets last frame's matrices |
| 6.2 motion of objects | a turning object stays sharp under TAA and DLSS | motion at known points against C++ maths; frame N moved by its motion equals N-1 | 61: previous = current matrix; 62: "before" chosen by frame slot |
| 6.3 skin and morph | a walking fox with a walking shadow | the shader on the CPU (slangc, as `path_on_cpu`) against plain C++; one joint equals the rigid case | 63: no inverse bind matrix; 64: normals not turned |
| 6.4 BLAS updates | view 8 stays clean while it runs; panel counts refits | CPU tests of the plan: budget kept, nobody starves; refit and rebuild give one picture; benchmark with 1, 10, 50 characters | 65: refit left out while the raster moves on (valid structure, old pose: safe) |
| 6.5 lights | a lamp carried through the dyer's court at night | exact scenes of `src/base/reference`: light sampled, and only hit by chance: equal means | 66: first frame's areas kept; 67: both ways counted fully |
| 6.6 glass | a vase with a coloured shadow | a slab has an exact answer (Fresnel, Beer's law); furnace stays 1 | 68: ratio of refraction indices upside down |
| 6.7 particles | sparks and smoke, also in a mirror | three stacked sheets against the product of their alphas; their order changes nothing for rays | 69: particles missing from the mirror ray's mask |
| 7.1 indirect drawing | the same picture | identical to the bit, same number of draws | 70: one group's count one too small |
| 7.2 two-pass Hi-Z | fewer objects drawn behind a wall | identical with and without, also while turning quickly | 71: maximum for minimum; 72: no second pass |
| 7.3 clusters, levels | coloured clusters; cost follows pixels | view 8 clean at every level; error under a pixel | 73: rays one level coarser than raster |
| 7.4 PTLAS | the same picture | identical to the plain TLAS | 74: a moved object is not written |

Notes (animation runs on the CPU: STEP, LINEAR, CUBICSPLINE, slerp; culling boxes move too; 7.4 only when TLAS builds are measured to hurt):

- **6.2** TAA rejects history by a depth formula that assumes a still world (`previous_depth_terms`) [O]: store the expected previous depth as well.
- **6.3** Morph first, then skin; normals and tangents too, including those our loader computed.
- **6.5** `KHR_lights_punctual` and glowing triangles in one list: kind, power, stable number. A triangle light names instance and triangle, so its
  place follows the moving vertices. Choose by a table of power (as our environment does), then a few candidates, one shadow ray, and weigh against
  chance hits (multiple importance sampling). Keep last frame's list and the mapping of numbers: ReSTIR needs both [R15].
- **6.6** Path tracer first: `transmission` (thin, no bending [R16]), then `ior` and `volume`. Raster: a small extra G-buffer for the nearest glass,
  one reflected and one refracted ray in compute, no sorting. Shadow rays may multiply by the colour of thin glass; for solid glass that is an
  approximation the reference must not make. Ray masks count per *instance* (solid 1, glass 2, particles 4): split a mesh that mixes them, glass parts
  side by side, so that custom index + geometry index stays the instance number.
- (6.7, newer: Remix and Quake II RTX keep particles in a **second** ray structure with a ray of its own, so that the path shader does not carry them; our glass
  taught the same. See `best-parts-air-and-water.md`, part 4. The test with three sheets stays.)
- **6.7** Raster: after lighting, before the upscaler, soft against depth. Rays: quads as **triangles**, some turned by 90 degrees [R2]; one BLAS,
  rebuilt with the true count. Accept a hit with probability alpha: right on average in any order [I]. Particles often lack motion vectors and leave
  trails: DLSS takes a mask ("bias current colour"), Ray Reconstruction a separate layer and a "colour before transparency" [R17].
- **7.1** Enable `multiDrawIndirect`, `drawIndirectFirstInstance`, `drawIndirectCount`. Addresses in the push constants become numbers; at most 8
  groups remain (masked, double-sided, mirrored).
- **7.2** Draw what was visible, build a depth pyramid, test the rest, draw what appears [R18]. Our depth is reversed, so the pyramid keeps the
  **minimum**. Test moving objects with this frame's box.
- **7.3** `clusterlod.h` (MIT) builds the levels, `VK_EXT_mesh_shader` draws them. For rays: ordinary BLASes per level (every GPU) or CLAS where
  offered. Raster and rays must show the same level, or surfaces shadow themselves; NVIDIA saw it at one level of difference [R19]. Static meshes:
  ordinary BLASes are still advised [R5].

**Forests need neither refits nor CLAS for the wind.** NVIDIA's forest moves each branch as a rigid instance, without skinning [R23]: our step 6.1, at
scale. AMD bends a coarse cage of tetrahedra and keeps the meshes inside still: 585 million triangles in 12.4 ms on an RX 9070 XT, approximate, with
standard ray tracing calls [R24].

## Motion in shadows and reflections
- **Shadows** have no motion vector of their own. A shadow crossing still ground has motion 0. History must be dropped because the *light* changed:
  neighbourhood clamping does that in TAA; a denoiser needs its own test [I].
- **Flat mirrors:** put the reflected point behind the mirror at (primary ray x whole path length), move it by the mirrored motion of the hit, project
  it with the old camera [R20]. The hit's motion comes from its barycentrics and the two position copies: the function of 6.2, called at a hit.
- **Curved or moving mirrors:** no exact simple answer. DLSS Ray Reconstruction takes specular motion vectors, including those of moving objects, or a
  hit distance with matrices [R17]. The distance cannot contain the motion of what is mirrored [I], so give it vectors as soon as things move.
- **Reservoirs across frames:** the check ray should use the *previous* world. The current one is allowed and adds bias [R15]. We take the current
  one: an old TLAS over refitted BLASes would be inconsistent.

## Pitfalls that can hang or reset the GPU
Check on the CPU, before submitting, in the style of `accel_*_problem`:

| Danger | Check on the CPU |
|---|---|
| TLAS record points to a destroyed, moved or never built BLAS | every reference is in the list of living structures; destroy only after `kFramesInFlight` frames |
| two builds share scratch, or a rebuild is given a refit's smaller scratch | `accel_scratch_problem` with the size for this frame's mode |
| update breaks a rule | keep a record of the last build (flags, counts, `maxVertex`, index range); compare all of it |
| joint number too large | at loading: every joint < joint count; weights finite; in the shader: `min()` as well |
| NaN or infinite positions | check joint matrices and weights each frame; NaN in x means "inactive", which an update must not change |
| matrix without inverse (an animation scales to 0) | `needs_baking` each frame; leave the object out: reference 0 is allowed [R9], and the TLAS is rebuilt anyway |
| deformed range outside the buffer, or A and B overlap | a check of all ranges, run whenever one is assigned |
| indirect count or draw beyond the array | `maxDrawCount`; counters clamped in the shader; unit test of the shader on the CPU |
| overfull particle or light list | fixed capacity, count clamped **before** the build reads it |
| endless loop along a ray through glass or smoke | the existing `MAX_CANDIDATES`; fewer bounces; bands as today |

- Barriers cannot be checked on the CPU, and validation may miss hazards through addresses [I]: try each new barrier in the smallest scene first.
  Robust buffer access does not cover reads through addresses either [I].
- Enable `VK_EXT_device_fault` (our driver names it) and log its report after a lost device [R21].
- CLAS and PTLAS commands read counts and addresses from GPU memory: the CPU cannot check them. In explicit mode the driver does not check sizes
  either [R5]. That is one more reason to do them last.
- Run new GPU work in this order: CPU test, one object with validation, small scene, benchmark, one program at a time.

## Test models (not downloaded)
From Khronos' glTF-Sample-Assets [R22], licences read in each model's own file. Good for tests, and pictures may be published with credit:

| Model | For | Licence |
|---|---|---|
| **Fox** | three animations; our main character | model CC0 (PixelMannen); rig and animation CC BY 4.0 (tomkranis); conversion CC BY 4.0 (`@AsoboStudio`, `@scurest`) |
| InterpolationTest; SimpleSkin; SimpleMorph, AnimatedMorphCube; TransmissionTest | kinds of keys; smallest skin; morph targets; thin glass | CC0 |
| BoxAnimated; RiggedSimple, RiggedFigure; RecursiveSkeletons | rigid motion; skins; odd but legal skins | CC BY 4.0 (Cesium) |
| MorphStressTest; GlassBrokenWindow | eight targets; glass with holes | CC BY 4.0 (Ed Mackey; Eric Chadwick) |
| LightsPunctualLamp, EmissiveStrengthTest | lights | CC BY 4.0 |

Careful: CesiumMan, CesiumMilkTruck and GlassHurricaneCandleHolder (CC BY 4.0) carry protected logos. Avoid BrainStem (Poser EULA), VirtualCity (3DRT
testing licence) and PlaysetLightTest (non-commercial).

## Not verified, or open
- Whether our device really offers the cluster and PTLAS extensions; every cost on our GPU.
- How DLSS copes with a format of four channels for motion, if the previous depth goes in there.
- No talk with BLAS budgets for characters in a shipped path-traced game was found; the policy above combines vendor advice, not a proven recipe.

## Sources
- **Vendor guides.** [1] NVIDIA, Ray Tracing Best Practices (2019): https://developer.nvidia.com/blog/rtx-best-practices/ ; [2] NVIDIA, the same, updated: https://developer.nvidia.com/blog/best-practices-for-using-nvidia-rtx-ray-tracing-updated/ ;
  [3] AMD, Improving ray tracing performance with RRA: https://gpuopen.com/learn/improving-rt-perf-with-rra/ ; [10] NVIDIA, *Indiana Jones*, micromaps and compaction: https://developer.nvidia.com/blog/path-tracing-optimizations-in-indiana-jones-opacity-micromaps-and-compaction-of-dynamic-blass ;
  [20] NVIDIA, Rendering Perfect Reflections and Refractions: https://developer.nvidia.com/blog/rendering-perfect-reflections-and-refractions-in-path-traced-games
- **Khronos.** [4] Khronos registry, `xml/vk.xml`: https://github.com/KhronosGroup/Vulkan-Docs ; [8] glTF 2.0 specification, skins and animations: https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html ;
  [9] Vulkan specification, update rules: https://docs.vulkan.org/spec/latest/chapters/accelstructures.html ; [16] `KHR_materials_transmission`: https://github.com/KhronosGroup/glTF/tree/main/extensions/2.0/Khronos/KHR_materials_transmission ;
  [21] `VK_KHR_device_fault` proposal, which describes the EXT version: https://github.com/KhronosGroup/Vulkan-Docs/tree/main/proposals ; [22] Khronos glTF-Sample-Assets, one licence per model: https://github.com/KhronosGroup/glTF-Sample-Assets
- **Microsoft.** [7] Microsoft, clusters and PTLAS preview: https://devblogs.microsoft.com/directx/clas-ptlas-preview/
- **Code.** [5] NVIDIA, vk_animated_clusters (Apache 2.0): https://github.com/nvpro-samples/vk_animated_clusters ; [6] meshoptimizer with `clusterlod.h` (MIT): https://github.com/zeux/meshoptimizer ;
  [11] NVIDIA, vk_lod_clusters (Apache 2.0), `docs/partitions_and_ptlas.md`: https://github.com/nvpro-samples/vk_lod_clusters ; [19] `docs/raster_hybrid.md` in source 11 ;
  [18] `docs/raster_twopass_culling.md` in source 11; origin: Haar and Aaltonen 2015; also Nanite, Karis 2021: https://www.advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf ; small Vulkan example, niagara (MIT): https://github.com/zeux/niagara ; [23] NVIDIA, vk_forest_ray_tracing (Apache 2.0), `IMPLEMENTATION_NOTES.md`: https://github.com/nvpro-samples/vk_forest_ray_tracing
- **NVIDIA documents under their own licence.** [15] NVIDIA RTXDI, integration and shader guides (own licence; read the documents, do not copy code): https://github.com/NVIDIA-RTX/RTXDI ; [17] NVIDIA DLSS programming guide and Ray Reconstruction guide (own licence): https://github.com/NVIDIA/DLSS/tree/main/doc
- **Talks and papers.** [12] Epic, MegaLights, SIGGRAPH 2025: https://www.advances.realtimerendering.com/s2025/content/MegaLights_Stochastic_Direct_Lighting_2025.pdf ; [13] Moreau and others, Dynamic Many-Light Sampling, 2019: https://research.nvidia.com/sites/default/files/pubs/2019-07_Dynamic-Many-Light-Sampling/MPC19.pdf ;
  [14] Ubisoft, Raytracing the world of Assassin's Creed Shadows, SIGGRAPH 2025 (memory: Xbox Series X): https://www.realtimerendering.com/advances/s2025/ ; [24] Gruen and others (AMD), Ray Tracing Massive Amounts of Animated Geometry, 2026, authors' copy: https://gpuopen.com/download/TetrahedralMeshes_AuthorsVersion.pdf
