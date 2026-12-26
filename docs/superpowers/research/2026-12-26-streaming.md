# Worlds that do not fit into memory: what others do at the end of 2026
Date: 2026-12-26. Status: research for `../specs/2026-12-26-large-worlds-design.md`. Our own measurements stand there, not here.

It goes on from `best-parts-worlds-and-characters.md`, `dynamic-worlds.md` and the notes on *The Matrix Awakens* in the private library, and does not repeat them.

Marks: **[R]** read in the source; **[T]** read through a tool that extracts a page, so check the wording before quoting; **[2nd]** somebody reports what somebody else measured;
**[S]** seen in a search result only; **[C]** calculated here; **[L]** in our private library (`library.md`).

## The answers in short

1. **Everybody with rays keeps two or three rings of coarser things, and the coarsest is always there.** Nobody streams the full detail of all that rays can meet.
2. **Fixed pools, taken at the start.** Nothing is allocated while somebody plays. What does not fit gets coarser, not slower.
3. **A budget in triangles or bytes per frame**, not in milliseconds: a limit in milliseconds that is asked between two steps is overrun by one large step.
4. **Ordinary structures per whole level are enough.** NVIDIA's own cluster renderer has come back to them for most of what stands far away.
5. **Unpack on the processor.** On the card there is only one old format in Vulkan, and it costs frames.
6. **The order of the files on the disk counts for more than their format**, at least on a hard disk.

## 1. Clusters and partitions: possible on our cards, and not needed yet

| Fact | Source |
|---|---|
| Clusters (`VK_NV_cluster_acceleration_structure`) and partitioned top levels (`VK_NV_partitioned_acceleration_structure`) are in NVIDIA's drivers since 2025-02-28, for all RTX cards | [T] [drivers](https://developer.nvidia.com/vulkan-driver), [R] [DirectX blog](https://devblogs.microsoft.com/directx/clas-ptlas-preview/) |
| Ray queries in a compute shader find clusters without any flag: the rule about `allowClusterAccelerationStructure` belongs to `vkCmdTraceRays*` only (VUID 10577, 10578). NVIDIA's sample does it since November 2026 and is 0.5 to 1.1 ms *faster* that way with Ray Reconstruction (card not named) | [R] [specification](https://github.com/KhronosGroup/Vulkan-Docs), [vk_lod_clusters, changelog](https://github.com/nvpro-samples/vk_lod_clusters) |
| A version for all makers: `VK_EXT_cluster_acceleration_structure` is "in progress" (slide 4). None in the registry on 2026-12-18 | [L] Kubisch 2026; [R] specification 1.4.372 |
| DirectX has both as a preview since 2026-10-28; NVIDIA all RTX, AMD RX 9000, Intel Arc B | [T] same blog |
| **A whole mesh as one ordinary structure is traced about 20 % faster than as clusters**, in the scene that is worst for clusters: "CLAS meant for dynamic LOD, tessellation, animation" (slide 15) | [L] Kubisch 2026 |
| His cluster renderer itself keeps **ready, whole levels** for most things and calls that "typically the most important" step. 2 million objects: 58,000 builds a frame became 880 (slides 27, 32 to 35) | [L] Kubisch 2026 |
| Partitions: the top level of 2 million objects 1.4 -> 0.2 ms, 350 -> 440 MiB. About 1000 objects a partition | [L] Kubisch 2026 |
| Partitions with a small update lose the device on computers with two graphics chips, so NVIDIA's forest leaves that path switched off. The owner's laptop is such a computer | [R] [vk_forest_ray_tracing](https://github.com/nvpro-samples/vk_forest_ray_tracing/blob/main/docs/REFERENCE.md) |
| *Alan Wake 2* with clusters: whole frame about 10 % faster on an RTX 3080, 60 % on an 8 GB RTX 4060 that had run out of memory, some 300 MB saved. Its structures move a lot; ours mostly rest | [2nd] [report](https://tech4gamers.com/alan-wake-2-rtx-mega-geometry-performance-boost) |
| AMD: up to three levels of objects in objects (`VK_AMDX_multi_level_acceleration_structure`, provisional), so that only the part of the world is built anew in which something has changed. 40,000 moving plants were limited by the build of the top level before | [L] Gruen, Barczak 2026 |

**For us:** the count of objects is the price that partitions pay for. So first keep that count down (section 2), and leave a door open: one function that says which structure an object has.

## 2. How the world is cut, and what rays see

| Game or engine | Cells and distances | What rays see | Memory |
|---|---|---|---|
| *Assassin's Creed Shadows*, 16 x 16 km [L] Lopez; Leblanc, Conte 2025 | cells of 32 m within 96 and 128 m, 128 m within 384, 512 m within 1024 and 4096; then impostors, then a picture of the land | the last levels of detail, no people, no small plants, no wind; culled by solid angle, all within a second | 300 MB of structures for 2000 meshes, 20 MB for 30,000 objects (Xbox Series X). **16 bytes per triangle** for shading: a normal and three pairs of 16 bits |
| *The Matrix Awakens*, 16 km² [L] Netzel, Costa 2022 | full within 150 m, melted houses within 1 km | 100,000 and 200 objects | 723 MB of structures |
| *Avatar*, Snowdrop, [R] [GDC 2024](https://media.gdcvault.com/gdc2024/Slides/GDC+slide+presentations/Simmons_Joshua_Upgrading_the_Snowdrop.pdf) | structures within 4 km; 1 km on the smallest console saves 300 MB | | 2.7 ms of processor time to keep them |
| *Cyberpunk 2077*, [T] [measured from outside](https://chipsandcheese.com/p/raytracing-on-amds-rdna-2-3-and-nvidias-turing-and-pascal) | | 8315 objects, 12 million triangles | 795 MB |
| *Indiana Jones*, Vulkan, [T] [NVIDIA](https://developer.nvidia.com/blog/path-tracing-optimizations-in-indiana-jones-opacity-micromaps-and-compaction-of-dynamic-blass/) | | 26.9 million triangles | 1027 MB, 606 after what only gets refitted was compacted too |
| Unreal 5, [T] [guide](https://dev.epicgames.com/documentation/en-us/unreal-engine/world-partition-in-unreal-engine), [rays](https://dev.epicgames.com/documentation/unreal-engine/ray-tracing-performance-guide-in-unreal-engine) | 128 m, loaded within 256; rays 300 m or 1° | two levels per mesh, the coarse one never leaves | 400 MB [S]; clusters 512 MB, coarser from 85 % full on, finer again below 70 % |
| *Horizon Zero Dawn* [L] Huntjens 2017 | 9 fine tiles, 9 middle, 9 coarse, 12 that are always there | no rays | |
| NVIDIA's forest, [R] [2026](https://github.com/NVIDIA-RTX/Whitepapers/blob/main/blogs_demos/forest_blog/README.md) | 25 km², 60 million plants | far plants are three triangles with micromaps, many in one structure | 6.0 GB, 1.01 of it the top level; does not stream |

- **A far copy inside the near one costs.** Both in one top level, told apart by a mask: near rays 1.65 -> 2.37 ms. Moved away: 1.77. ([R] [Lumen, 2022](https://advances.realtimerendering.com/s2022/SIGGRAPH2022-Advances-Lumen-Wright%20et%20al.pdf), PS5.)
  It only happens if a place exists twice. If each place is either fine or coarse, there is nothing to pay.
- **Raster and rays that show different levels** are the largest trouble of all others: 50 cm apart in *Assassin's Creed Shadows*, and no offset repaired it [L]. Cures are a short ray first that ignores backs (Epic 2022, Capcom 2026).
  **We do not have that trouble**: above a million placed triangles our first surface comes from a ray through the same structure.
- **From one level to the next:** *switch hard at an error of about one pixel, and Ray Reconstruction fades by itself*, "temporal denoising crossfades between LODs over multiple frames" ([R] forest, 2026-12-17). The older way,
  both levels at once and a random mask per ray, takes up to 10 % and all eight bits of the mask ([T] [2020](https://developer.nvidia.com/blog/implementing-stochastic-lod-with-microsoft-dxr/)).
- **Loading what rays hit** instead of what is close saves 20 to 40 % of geometry (Kubisch, slide 43), makes frames 0.10 to 0.68 ms slower and "never settles" under paths ([R] [hit-based streaming](https://github.com/nvpro-samples/vk_lod_clusters/blob/main/docs/hitbased_streaming.md)).
- **Which detail is worth its bytes?** Roblox sorts all missing levels by the visible error they remove per byte, and drops levels above the target first ([L] Makeev 2026). That is the best rule for a pool that is too small.

## 3. Structures: building, compacting, storing

- **Bytes:** compacted Bistro 25.7 a triangle on Ampere and Ada, 18.8 on Blackwell ([T] [Kapoulkine 2025](https://zeux.io/2025/03/31/measuring-acceleration-structures/)). Our scenes: 33 to 37.
- **Time:** 1.7 ms per million triangles in one large build on an RTX 4090 ([T] [forum](https://forums.developer.nvidia.com/t/bvh-updates-slow-on-rtx-4090-pro-6000-blackwell/359575) [C]); small ones cost far more each. Nothing published for Ampere: measured in the design.
- **While playing:** a budget in triangles; compact a few frames later, trace the loose one until then; on the compute queue 2 ms of work make the frame 0.3 ms longer ([L] Netzel, Costa; [T] [NVIDIA](https://developer.nvidia.com/blog/tips-acceleration-structure-compaction/)).
- **By the processor:** NVIDIA offers no host builds (our card and driver say so, too), and Khronos deprecated them on 2026-07-03 ([R] ChangeLog of 1.4.356).
- **From the disk:** only consoles. On a PC they fit one card and one driver ([R] [DirectX](https://github.com/microsoft/DirectX-Specs/blob/master/d3d/Raytracing.md)). Nobody was found who ships them.
- **Corners out of the structure** (`VK_KHR_ray_tracing_position_fetch`): NVIDIA advises it for whatever only rays look at, to save the second copy (Kubisch, slide 29).

## 4. Files: reading, unpacking, sending

| Fact | Source |
|---|---|
| `VK_EXT_memory_decompression` is ratified, but knows only GDeflate, 64 KB at a time; found in NVIDIA's drivers only. DirectStorage 1.4 has Zstd since 2026-12-01, for DirectX | [T] [Vulkan](https://docs.vulkan.org/spec/latest/chapters/memory_decompression.html), [2nd] [report](https://hwbusters.com/news/directstorage-1-4-leaves-preview-with-zstd-and-gacl-can-cut-texture-size-by-up-to-half/) |
| Unpacking on the card costs frames: *Spider-Man 2*, the slowest hundredth got 18 to 25 % *better* on an RTX 4090 when it was switched off; RTX 4060 loses as well, RTX 50 does not | [R] [Tom's Hardware, 2026](https://www.tomshardware.com/pc-components/gpus/testing-directstorage-with-gpu-decompression-do-blackwell-gpus-have-the-upper-hand) |
| *Horizon Forbidden West* on the PC unpacks everything on the processor, on purpose | [T] [interview](https://gaminglatest.com/threads/horizon-forbidden-west-pc-tech-interview-with-nixxes-and-guerrilla-games.118617) |
| Horizon: blocks of 256 KB, four large files that stay open, in the order in which they are read, 60 MB/s from a hard disk; later, whatever is wanted together lies in one group: 300 MB of memory and 50 GB of disk saved | [L] Huntjens 2017; [R] [Guerrilla 2023](https://www.guerrilla-games.com/read/space-efficient-content-packaging-for-horizon-forbidden-west) |
| NVIDIA's copy queue is meant for exactly this: data that is sent early, with few fences. Concurrent sharing costs nothing on NVIDIA | [T] [2021](https://developer.nvidia.com/blog/advanced-api-performance-async-copy), [R] [do's and don'ts](https://developer.nvidia.com/blog/vulkan-dos-donts) |
| On Linux nothing moves out by itself when the card is full; Windows may push memory out to the computer | [R] do's and don'ts |
| Handing files straight to the card (`VK_EXT_external_memory_host`): one refused import breaks every later allocation, driver 610 | [T] [forum, October 2026](https://forums.developer.nvidia.com/t/vulkan-one-refused-vk-ext-external-memory-host-import-makes-every-later-vkallocatememory-on-the-vkinstance-fail-610-57-04/385900.md) |

## 5. Textures

- **Whole levels, no sparse images.** Binding single pages is "tens or hundreds of times slower" since NVIDIA's Linux driver 555, with no cure found until December 2026 ([T] [forum](https://forums.developer.nvidia.com/t/sparse-texture-binding-is-painfully-slow/259105/31)); on Windows 0.25 ms for a single page.
- **4A Games** ([R] [REAC 2024](https://enginearchitecture.org/downloads/REAC_2024_4A.pdf)) come closest to what we need: fixed heaps by size, 1.7 GB in all [C], all textures resident up to 64 texels, slots made once, **a texture keeps its number**. The processor's guess (texel density, distance) decides
  up to 1024 texels, early but with waste; the card's count decides from 2048 on, exact but late. Requests by rays were still a plan.
- **Disney** ([R] [SIGGRAPH 2025](https://cdn.disneyanimation.com/uploads/publications/SIGGRAPH2025_A_Texture_Streaming_Pipeline.pdf)): 1.5 TB through a cache of 2 GB on the card, with 95 % of the speed; a missing piece shows one texel and is asked for.
- **Pools in games:** *DOOM: The Dark Ages* 1.5 to 4 GB, 2 to 2.5 advised for cards of 6 to 8 GB ([T] [GameStar](https://www.gamestar.de/artikel/doom-dark-ages-texture-pool,3432798.html)); Unreal 1 GB [2nd].
- **Networks instead of pictures:** NVIDIA's RTXNTC 0.10.1 is still a beta; decoding into BC7 while loading saves disk, not memory ([T] [readme](https://github.com/NVIDIA-RTX/RTXNTC)). Shipped so far: Ubisoft's own, on chosen things in *Assassin's Creed Mirage*, 30 % less memory
  ([T] [2026](https://www.ubisoft.com/en-us/studio/laforge/news/415slmB3ZGzv8d2LhO9QT/shipping-neural-texture-compression-in-assassins-creed-mirage)). An option for later; nothing in our design stands in its way.

## 6. Lamps

- **A table around the camera, made anew in every frame:** id Software, 8 nested grids of 16³ cells, 64 lamps a cell, 0.1 ms on a PC, 30 MB ([R] [SIGGRAPH 2025](https://www.advances.realtimerendering.com/s2025/content/SOUSA_SIGGRAPH_2025_Final.pdf)).
- **Far lamps as one:** NVIDIA's path tracer RTXPT 1.9 ([R] [source](https://github.com/NVIDIA-RTX/RTXPT), NVIDIA's terms, so read and not copied) joins up to 32 triangles that look small, picks one of them evenly, and draws 65 % from a table for here and 35 % from the one for everywhere. Tables from old to new
  numbers keep the past when lamps come and go.
- **Never cut lamps off at a distance:** the picture gets darker with each of them. A random radius per lamp is right on average, but shows bands ([R] [Tokuyoshi, Harada 2016](https://jcgt.org/published/0005/01/02/paper-lowres.pdf)).

Ours is already of that kind: groups, regions, and a fifth of the choice for everywhere (`light_list.*`). What is missing is that it can change while the program runs.

## 7. Deciding, and jumping

- **By place and speed, not by view.** All large worlds found load rings around the player. Unreal's advice for a jump: put a second source at the target first, jump when it is loaded [T].
- **Why Unreal's worlds stutter,** by an engineer of Epic's ([2nd] [2025](https://wccftech.com/unreal-engine-declares-great-hitch-hunt-rid-games-stutters/)): objects that are created and registered one by one, physics, shaders made late, files read while the game waits.
  Its limit of 5 ms was asked only between steps, and one step registered ten things ([T] [forum](https://forums.unrealengine.com/t/world-partition-streaming-performance/2577446)). Cure in 5.6: resting geometry is no longer made of objects.
- 4A in 2024: with rays, streaming a world is "still an open problem".

## What could not be had
Added to `wanted.md`: *Ray Tracing in Snowdrop: Scene Representation* (GDC), *Real-time Path Tracing of Massive Dynamic Foliage* (ACM), Epic's guide to Fast Geometry Streaming (empty without a browser), the talk on streaming in the *Witcher 4* demo (video only).
Searched for and not found: anything usable about streaming in *Crimson Desert*, *GTA VI*, *Battlefield 6*, *Metro Exodus Enhanced*, *Spider-Man*, *Control Resonant*, *Star Wars Outlaws*; build times on Ampere; what an upload does to a frame; a comparison of far stand-ins by memory.

Most pages of sections 1 to 6 were read by two helpers, not by the writer of this note; the talks marked [L] by the writer.
