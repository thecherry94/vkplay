# Plants under rays: leaves, grass, wind, and light through both
Date: 2026-12-24. Status: research, and measurements of our own on the RTX 3080 (marked **[M]**).

Marks: **[O]** seen in our own code, **[C]** calculated here, **[I]** my conclusion, **[2nd]** second-hand. Everything else was read in the source given.

## What follows for us
1. **Leaves and blades are real triangles without holes.** Holes cost a stop of the ray at each, and on the RTX 3080 no hardware helps with that.
2. **One tree is one structure, and two metres of meadow are one.** What overlaps belongs into the same tree of boxes.
3. **Nothing is bent vertex by vertex, except perhaps what stands beside the track.** Wind moves whole pieces by their matrices.
4. **Far away the same plants with fewer, larger leaves**, not pictures of plants.
5. **Light goes through leaves as a second scattered part** on the other side, thin, as glTF has it. The visible leaf needs it for the sun first of all.
6. **Files hold lists of shoots and tufts,** not triangles: 25 MB are not enough for the triangles of one tree and one meadow.

## Leaves: triangles or pictures with holes
- NVIDIA: mark as opaque whatever can be, make what is not opaque small even if that takes more triangles, avoid long thin triangles
  ([best practices](https://developer.nvidia.com/blog/best-practices-for-using-nvidia-rtx-ray-tracing-updated/)). AMD: skip what is not opaque by ray flags where possible
  ([RDNA guide](https://gpuopen.com/learn/rdna-performance-guide/)). I found no published comparison of the two forms under rays.
- *Assassin's Creed Shadows* (Leblanc and Conte 2025, p. 80 to 88; "an NVIDIA GPU"): looking up the holes is "most (too) expensive"; at most two looks: 85 % of the time, at most four: 90 %; **each
  triangle shrunk by its mean opacity and taken as solid: 60 %**. They ship that for diffuse light. For mirrors it was too coarse. Their grass is not in the ray structures at all (Lopez 2025).
- *Indiana Jones and the Great Circle* (de Vahl 2025): without path tracing its plants stand still for rays, know no holes, and lose triangles in proportion to their holes instead. With path tracing they have
  micromaps and are refitted, never rebuilt ([NVIDIA](https://developer.nvidia.com/blog/path-tracing-optimizations-in-indiana-jones-opacity-micromaps-and-compaction-of-dynamic-blass)); ours cost time on Ampere [O].
- Epic recommends geometry instead of cards since Nanite, for the raster half ([doc](https://dev.epicgames.com/documentation/en-us/unreal-engine/working-with-naniteenabled-content)); its new foliage does not reach the rays yet
  ([forum](https://forums.unrealengine.com/t/ue-5-8-path-tracer-does-not-evaluate-procedural-vegetation-editor-pve-skeletal-wind-animation-using-instanced-skinned-mesh-component-iskm/2745833)).

MEASURED_LEAVES

## Overlap
- NVIDIA (same page): merge structures whose boxes overlap much. Epic: overlap "can cause extremely slow ray traversal", and grass is the worst case
  ([guide](https://dev.epicgames.com/documentation/en-us/unreal-engine/ray-tracing-performance-guide-in-unreal-engine)). Nobody gives a size for a patch of grass; one open project uses 3 m
  ([SmartImposter](https://github.com/SamG-Coder/SmartImposter), MIT).

MEASURED_MEADOW

## Wind
| Way | Who | What it costs | For us |
|---|---|---|---|
| Rigid pieces, moved by their matrices | NVIDIA's forest ([notes](https://github.com/nvpro-samples/vk_forest_ray_tracing/blob/main/IMPLEMENTATION_NOTES.md), Apache 2.0); van Antwerpen and others 2026 | the top level each frame; **boxes of boughs overlap** (below) | trees beside the track |
| Pieces merged with distance, until a tree stands still | van Antwerpen 2026: the error of the movement decides; beyond it nothing moves; "LODs don't need to match specific poses" but their spread | less with distance | yes |
| Bent vertex by vertex, then refitted | *Alan Wake 2* (all plants are skinned), *Indiana Jones* | a structure per plant that is seen in another pose; ours 0.10 ms per figure [O] | only for a few that many share |
| Cages of tetrahedra, each an object with a matrix that shears | AMD 2026 ([paper](https://gpuopen.com/download/TetrahedralMeshes_AuthorsVersion.pdf)): a patch of 120,000 triangles in 660 cages, up to 9 times faster than refits, 9.66 ms of 12.43 for the update | too many objects | the idea: **a shear bends** |
| Shear of a whole patch | the case of one cage [I] | one matrix per patch | meadow |

Everybody calculates the pose from the field of the wind and the time, without a memory (all of the above), so it can be told for the frame before as well: motion vectors for nothing.
Habel (2009, chapter 4) has the shape of the movement: a branch is a beam, and turbulence is noise whose slow part is strong.

## Light through leaves
- **glTF**: [KHR_materials_diffuse_transmission](https://github.com/KhronosGroup/glTF/blob/main/extensions/2.0/Khronos/KHR_materials_diffuse_transmission/README.md), a release candidate. A share f of the light that
  enters is scattered to the other side in a colour of its own: `mix(diffuse_brdf(baseColor), diffuse_btdf(diffuseTransmissionColor), f)` below the mirroring surface. Infinitely thin.
- Path tracers do the same: a Lambert part on the other side, chosen by its share
  ([Falcor](https://github.com/NVIDIAGameWorks/Falcor/blob/master/Source/Falcor/Rendering/Materials/BSDFs/StandardBSDF.slang), BSD; RTXPT). *Shadows* turns the ray to the back with probability t / (1 + t).
- **Numbers.** Sun leaves between 350 and 720 nm reflect 5.8 to 8.8 % and let 3.4 to 7.2 % through
  ([Hagemeier and Leuschner 2019](https://www.mdpi.com/1999-4907/10/10/925): lime 5.8 / 3.4, beech 6.9 / 6.0, birch 8.8 / 6.9). As linear RGB, from the PROSPECT-D model [C]:

  | | scattered back | let through |
  |---|---|---|
  | mature leaf | .03 .09 0 | .06 .12 0 |
  | young, light leaf | .07 .13 0 | .12 .19 0 |
  | grass | .05 .11 0 | .07 .13 0 |
  | dry stalk | .32 .22 .05 | .25 .16 .03 |

  So about **half** of what is not swallowed goes through, and it is yellower. Real leaves are far darker than one paints them.

## Far away
- Keep a share λ of the leaves and enlarge each by 1/√λ (Cook and others 2007, [paper](https://graphics.pixar.com/library/StochasticSimplification/paper.pdf)). Area and mean colour stay. Unreal's "Preserve Area" is the same thought.
- NVIDIA's far plants are three crossed pictures with micromaps, merged per cell; voxels were "too slow for ray tracing"
  ([article](https://github.com/NVIDIA-RTX/Whitepapers/blob/main/blogs_demos/forest_blog/README.md)). On Ampere pictures with holes lose [M], so not for us.
- Shape of the land: water makes it. Uplift, and rivers that cut by the stream power law, as in Cordonnier 2018 (chapter 3) and Galin 2019 (4.2.1).

## Ray Reconstruction
- [Guide of June 2026](https://github.com/NVIDIA/DLSS/blob/main/doc/DLSS-RR%20Integration%20Guide.pdf): it says nothing about plants. "Noise in the guide buffers confuses RR and results in grainy or ghosting output", and
  leaves of a few pixels are noise in normals and depth. The newest preset has a mask for how quickly the past is forgotten. We should look which preset we get [I].
- NVIDIA's forest has a pass that calms the guides (depth in steps, median of normals, motion of the closest of 3×3), because needles make DLSS
  "discard temporal history and over-blur" ([shader](https://github.com/nvpro-samples/vk_forest_ray_tracing/blob/main/shaders/postprocess/dlss_guide_cleanup.comp.glsl), Apache 2.0). It is off by default there, without a number. A trial for a film, not a plan.
- Leaves that move need motion vectors: the [DLSS guide](https://github.com/NVIDIA/DLSS/blob/main/doc/DLSS_Programming_Guide_Release.pdf) names plants as the usual place where they are forgotten.

## Making plants
- Trees: space colonisation (Runions and others 2007), in stages, with leaves in clouds. Code of our own; the usual generators are GPL.
- Counts ([Forests 10, 265](https://www.mdpi.com/1999-4907/10/3/265)): 4 to 9 m² of leaves above a square metre (lime 5.9 to 8.2, birch 3.6 to 5.4). A beech of 100 years has 600,000 leaves [2nd]. Ours has 88,000 and
  about 3 m² per square metre [C]; the crown is dense enough to the eye.
- Meadow: 2000 to 6000 shoots per square metre ([Pavlů 2006](https://kbe.fp.tul.cz/images/pdfka/vedecke%20publikace/Betlem%20-%20pastevni%20experiment/Betlem_plant%20densities_Pavlu_2006.pdf)); blades 4 to 10 mm wide, stalks 0.5 to 1.8 m
  ([false oat-grass](https://static1.kew.org/data/grasses-db/www/imp00904.htm)). Flowers stand in patches: median 8 per square metre, up to 246
  ([open data](https://zenodo.org/records/5557764)). Ours: about 1000 blades, 115 stalks, up to 60 flowers.

## Not found
- Any time for plants on an RTX 3080 or RTX 2000 Ada; how grass in patches compares with grass in tufts; how *Cyberpunk 2077*, *Avatar* or *Outlaws* treat plants under rays.
- Measured roughness of leaves (Bousquet 2005; the server does not answer): a candidate for `wanted.md`. The talk on *Alan Wake 2*'s plants (Kandar, GDC 2024) as well.
