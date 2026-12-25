# Plants under rays: leaves, grass, wind, and light through both
Date: 2026-12-24. Status: research, and measurements of our own on the RTX 3080 (marked **[M]**).

Marks: **[O]** seen in our own code, **[C]** calculated here, **[I]** my conclusion, **[2nd]** second-hand. Everything else was read in the source given.

## What follows for us
1. **Leaves and blades are real triangles without holes.** Holes cost a stop of the ray at each, and on the RTX 3080 no hardware helps with that.
2. **One tree is one structure, and two metres of meadow are one.** What overlaps belongs into the same tree of boxes.
3. **What stands by the hundred leans by its matrix; the few meshes that all of them share are bent as well.** (First I wrote that nothing should be bent. With shared meshes it is affordable: 1.3 ms for everything, book "Wind over land".)
4. **Far away the same plants with fewer, larger leaves**, not pictures of plants.
5. **Light goes through leaves as a second scattered part** on the other side, thin, as glTF has it. The visible leaf needs it for the sun first of all.
6. **The land is not committed** but made by a program where it is wanted. (The plan of a small file with lists of shoots and tufts was dropped.)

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

**[M]** 25 lime trees of the same shape, 11 m apart, 91,000 leaves each. RTX 3080, 1920×1080 by Ray Reconstruction from 640×360 (`quality=3`), one path per pixel, medians of 240 frames, two
rounds that agree to 0.02 ms. First from outside, then from under a crown, looking up:

| Form | triangles per tree | paths, ms | whole frame, ms | structures + table, MiB |
|---|---|---|---|---|
| real leaves, six triangles each, a tree in one piece | 660,000 | 1.19 / 1.51 | 4.35 / 4.69 | 21 + 60 |
| real leaves, two triangles each | 294,000 | 1.05 / 1.29 | 4.15 / 4.44 | 10 + 27 |
| a quarter of the leaves, four times as large | 112,000 | 0.87 / 1.02 | 3.90 / 4.13 | 3 + 10 |
| **a picture with holes per shoot**, 9 to 11 leaves on two triangles | 83,000 | **1.60 / 2.11** | 4.91 / 5.48 | 3 + 8 |
| the same with micromaps | | 1.57 / 2.07 | 4.80 / 5.37 | 4 + 8 |
| six triangles, each of 400 boughs an object of its own | 658,000 | 1.46 / 1.96 | 4.68 / 5.28 | 21 + 60 |

Holes cost 35 to 40 % more than eight times as many triangles without holes, and they look worse. Micromaps give 2 %. The triangles cost memory: 130 bytes each here, and 40 more for their corners. (The pictures were measured with a tree of 88,000 leaves, 4 % fewer.)

## Overlap
- NVIDIA (same page): merge structures whose boxes overlap much. Epic: overlap "can cause extremely slow ray traversal", and grass is the worst case
  ([guide](https://dev.epicgames.com/documentation/en-us/unreal-engine/ray-tracing-performance-guide-in-unreal-engine)). Nobody gives a size for a patch of grass; one open project uses 3 m
  ([SmartImposter](https://github.com/SamG-Coder/SmartImposter), MIT).

**[M]** 60 × 60 m of tall grass, 41 to 45 million triangles placed (*8 m*: 37). First the view of somebody who stands, then from a height of 0.7 m:

| Squares of | kinds | triangles stored | objects | paths, ms | whole frame, ms |
|---|---|---|---|---|---|
| **1 m** | 11 | 0.14 million | 3600 | **1.51 / 1.45** | **4.88 / 4.92** |
| 2 m | 11 | 0.51 | 900 | 1.78 / 1.64 | 5.20 / 5.06 |
| 4 m | 5 | 0.95 | 225 | 1.98 / 1.65 | 5.47 / 5.04 |
| 8 m | 5 | 3.80 | 49 | 2.12 / 1.62 | 5.60 / 4.99 |
| 2 m, blades of two pieces instead of four | 11 | 0.35 | 900 | 1.95 / 1.79 | 5.48 / 5.34 |
| 2 m, a third of the blades, wider | 11 | 0.17 | 900 | 0.97 / 0.89 | 4.16 / 4.15 |

I had expected the opposite: large squares overlap less. What wins is **how little is stored**: all rays read the same few megabytes again and again [I]. And fewer, longer triangles make a blade *slower*, since its boxes
get emptier; NVIDIA's advice against long thin triangles is worth 10 % here.

## Wind
| Way | Who | What it costs | For us |
|---|---|---|---|
| Rigid pieces, moved by their matrices | NVIDIA's forest ([notes](https://github.com/nvpro-samples/vk_forest_ray_tracing/blob/main/IMPLEMENTATION_NOTES.md), Apache 2.0); van Antwerpen and others 2026 | the top level each frame; **boxes of boughs overlap** (below) | trees beside the track |
| Pieces merged with distance, until a tree stands still | van Antwerpen 2026: the error of the movement decides; beyond it nothing moves; "LODs don't need to match specific poses" but their spread | less with distance | yes |
| Bent vertex by vertex, then refitted | *Alan Wake 2* (all plants are skinned), *Indiana Jones* | a structure per plant that is seen in another pose; ours 0.10 ms per figure [O] | only for a few that many share |
| Cages of tetrahedra, each an object with a matrix that shears | AMD 2026 ([paper](https://gpuopen.com/download/TetrahedralMeshes_AuthorsVersion.pdf)): a patch of 120,000 triangles in 660 cages, up to 9 times faster than refits, 9.66 ms of 12.43 for the update | too many objects | the idea: **a shear bends** |
| Shear of a whole patch | the case of one cage [I] | one matrix per patch | meadow |

**[M]** What movement costs (same setting; card, and processor for one frame):

| | moving things | card, ms | processor, ms |
|---|---|---|---|
| 900 squares of 2 m, a matrix each | 900 | 0.06 | 0.15 |
| 3600 squares of 1 m | 3600 | 0.18 | 0.57 |
| 25 trees in 400 boughs each | 9850 | 0.87, and paths 25 to 30 % slower through overlap | 2.1 |
| **one tree of 660,000 triangles bent and refitted** | 225 joints | **0.10 + 0.42**, paths 0.06 slower, 0.30 where one stands under it | 0.05 |

So a tree is bent, not taken apart; and as all trees of a kind may share the bent one, a wood costs what one tree costs. The processor's times are those of glTF animations, three numbers per key; a formula for all needs less [I].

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

  **[M]** Trial in the real-time paths (each bounce on a leaf goes on in front or behind, by chance; the sun counts on both sides): **0.12 ms** for the trees from outside, 0.16 under a crown and in the meadow.

  So about **half** of what is not swallowed goes through, and it is yellower. Real leaves are far darker than one paints them.

## Far away
- Keep a share λ of the leaves and enlarge each by 1/√λ (Cook and others 2007, [paper](https://graphics.pixar.com/library/StochasticSimplification/paper.pdf)). Area and mean colour stay. Unreal's "Preserve Area" is the same thought.
- NVIDIA's far plants are three crossed pictures with micromaps, merged per cell; voxels were "too slow for ray tracing"
  ([article](https://github.com/NVIDIA-RTX/Whitepapers/blob/main/blogs_demos/forest_blog/README.md)). On Ampere pictures with holes lose [M], so not for us.
- Shape of the land: water makes it. Uplift, and rivers that cut by the stream power law, as in Cordonnier 2018 (chapter 3) and Galin 2019 (4.2.1).

## Ray Reconstruction
- [Guide of June 2026](https://github.com/NVIDIA/DLSS/blob/main/doc/DLSS-RR%20Integration%20Guide.pdf): it says nothing about plants. "Noise in the guide buffers confuses RR and results in grainy or ghosting output", and
  leaves of a few pixels are noise in normals and depth. The newest preset, F, which is the one we get (`dlss-notes.md`), has a mask for how quickly the past is forgotten: a second trial.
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

## At one's feet
2026-12-25, for the track, the floor of the meadow and the fields. Marks: **[X]** seen only in a search result, not on the page itself; **[G]** my own estimate, no source found; without a mark: read. Pages on tracks, fields and bark
mostly refused or had no numbers, so much of this is [G] and was judged by the picture.

- **Track.** Ruts 1.5 m apart (cars) to 1.8 or 2 (tractors), 35 to 60 cm wide, 3 to 10 cm deep, flat below; between them a ridge 5 to 15 cm higher [G]. Wheels crush what lies in the rut and sweep coarse stones to its sides
  ([X, USFS](https://research.fs.usda.gov/treesearch/56150)). Stones in the rut are pressed in, flat side up, half to four fifths buried; grit lies along the rut's edges [G].
- **What stands wheels and boots**: greater plantain, knotgrass, annual meadow grass, rye grass, dandelion, white clover [X]; 2 to 8 cm high beside the ruts, 10 to 25 on the ridge [G].
- **Mud that bursts.** The thicker the layer that dries, the wider its cracks stand apart ([X, arXiv 1807.06126](https://arxiv.org/pdf/1807.06126)); cracks begin as stars of three ([X, arXiv 1412.2842](https://arxiv.org/pdf/1412.2842)). A skin of 3 to 10 mm gives plates of 3 to 10 cm whose rims curl [G].
- **Floor of a meadow.** Litter on plots that nobody mows covers 80 to 90 % in June where it is grassy, up to 70 % where it is rich in herbs ([Tuexenia 1982](https://www.tuexenia.de/publications/tuexenia/Tuexenia_1982_NS_002_0209-0218.pdf)); where hay is made 5 to 20 % [G], moss 5 to 30 % [G].
- **Colours**, linear RGB [G, from Munsell soil colours]: dry loam .38 .29 .17, damp .18 .11 .05, humus .09 .06 .04, dead grass .40 .32 .18, grey with age .22 .18 .12, moss .06 .09 .02, limestone .48 .44 .36. In the picture dry loam at these values was a cream
  that nobody would believe; ours has two thirds of it.
- **Fields in the middle of June.** Wheat in flower, 53 cm to its collar on 6 June and 69 on 11 June, 460 ears a square metre, leaf area index 6.3 ([AHDB](https://ahdb.org.uk/knowledge-library/ear-formation-grain-development-and-crop-ripening-in-wheat)). Barley in rows of 12.5 cm, turning yellow [X, G].
  Maize in rows of 75 cm, 6 to 12 plants a square metre [X], knee-high, soil between [G]. Hay in swaths of 1 to 1.5 m, 6 to 9 m apart [G].
- **Lime.** Leaves in two rows on a slightly zigzag twig, spread like a fan ([LWF](https://www.lwf.bayern.de/mam/cms04/waldbau-bergwald/dateien/w78_winterlinde_verwandtschaft_morphologie_oekologie.pdf)), 3.5 to 7 cm ([Trees and Shrubs Online](https://www.treesandshrubsonline.org/articles/tilia/tilia-cordata/)),
  on stalks of 2 to 5 cm [X]. Old bark: long flat ridges and furrows, or narrow ridges that join to a net ([Göttingen](https://www.uni-goettingen.de/de/morphologie+der+rinde+und+des+holzes/41755.html)); how deep nobody says.
- **Leaves and boughs in the wind.** Poplar leaves flutter at 3 to 5 Hz ([X](https://link.springer.com/doi/10.1007/BF00317672)), cherry leaves twist at 6 ± 1 ([X](https://pmc.ncbi.nlm.nih.gov/articles/PMC6000177)). A sycamore, simulated: 0.26 Hz; damping of trees in leaf 8.6 ± 2.2 %, bare 3.9 ± 1.3
  ([Jackson and others](https://discovery.ucl.ac.uk/id/eprint/10078184/)). How long after a gust a crown sways is not in what I found; from the numbers above half a swing, 1 to 2.5 s [C].
- **Talks of 2025 and 2026**: none that I found is about ground close up or about how plants meet it. The programme of [SIGGRAPH Advances 2026](https://advances.realtimerendering.com/s2026/index.html) has nothing on plants.
  NVIDIA's forest moves each leaf rigidly; leaves that turn by themselves near the camera are named there as work to come ([report](https://www.jonpeddie.com/news/amd-nvidia-rework-foliage-rendering/)).

## Not found
- Any time for plants on an RTX 3080 or RTX 2000 Ada; how grass in patches compares with grass in tufts; how *Cyberpunk 2077*, *Avatar* or *Outlaws* treat plants under rays.
- Measured roughness of leaves (Bousquet 2005; the server does not answer): a candidate for `wanted.md`. The talk on *Alan Wake 2*'s plants (Kandar, GDC 2024) as well.
