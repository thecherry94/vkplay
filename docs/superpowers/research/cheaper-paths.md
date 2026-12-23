# Cheaper or cleaner paths: what is left to try

Date: 2026-12-22. Web research; nothing here was built or run on our GPU.

Marks: **[R]** read in a source, **[M]** measured earlier in this project, **[C]** calculated here, **[I]** inferred
or estimated, not proven. "Read in our code" means I looked at the shader, not that I timed it.

**The yardstick** is time x variance, as in the book. `fast` now takes 5.7 to 5.9 ms in Sponza and 7.2 ms in the court
(1280x720, 8 bounces) [M]. A path in Sponza sends 6.2 rays: 1 camera, 2.2 bounces, 3.0 towards sun and sky [M].

## Ranked list
Gains are shares of the path pass. No source measured our GPU; every number in "we expect" is my estimate [I].

| # | Idea | Published | We expect | Effort | Risk |
|---|---|---|---|---|---|
| 1 | End paths in a radiance cache from the second surface on | RTXPT: "small performance improvement", much more indirect light [R] | -30 to -50 % time, and less noise | high | bias, leaks, lag |
| 2 | Start at the G-buffer, no camera ray | none found | -10 to -20 % before the raster cost | low (planned anyway) | no jitter inside the pixel |
| 3 | Cheaper leaf test: compact triangles, 2-state micromaps for bounces | micromaps in all: 7.90 to 3.58 ms, RTX 5080, jungle; the flag alone was not measured [R] | court -3 to -8 %, Sponza less | low | 2-state changes leaf edges slightly |
| 4 | Fewer sky rays after the first surface | none in ms; idea from Veach 1997 [R] | -5 to -15 % time, noise unknown | low | more noise with a photographed sky |
| 5 | Keep threads busy: several paths per thread, or repack once | 14 % faster (RTX 3060 Ti: 15.47 to 13.58 ms; the paper writes 16) [R]; 1.2 to 2.2x (GTX 285, 2010) [R] | -5 to -20 % | medium | more state in registers |
| 6 | Roulette that knows what a path is worth | 1.7 to 6.9x at equal time, offline on a CPU [R] | cost x 0.8 to 0.95 | low, then medium | noise |
| 7 | Order and size of thread groups | 47 % on a *denoiser* pass, RTX 2080 [R] | 0 to 8 % | very low | none |
| 8 | Smaller sky tables | none found | 0 to 5 % | very low | small blur of the sky |
| 9 | Trace 3 of 4 pixels, or half | RTXPT traces 3/4 by default; part of about 20 % [R] | -20 % (3/4), more for 1/2 | medium | noise, denoiser input |
| 10 | Low-discrepancy numbers for the first bounce | better only where the image stands still [R] | no time; less noise after TAA | low | hurts Ray Reconstruction if correlated |
| 11 | Path guiding in screen space | 1.35 to 1.5 ms at 1080p, RTX 2070; FLIP 0.71 to 0.47 in Sponza [R] | good indoors, poor in foliage | high | slow learning after cuts |

**Recommended order.** First the ceilings below, which need almost no code. Then 3, 4, 7 and 8 in one round of
`sweep`, because each is a few lines. Then 2 and 1 as part of the real-time renderer. 5 only if paths are still long
then: a cache makes them short and takes most of its gain away.

## Measure the ceilings first (one minute each)
How much could an idea bring at most? 2 and 3 are one more entry each in `kSweep`; 1 and 4 are separate runs.
1. **Short paths:** `--set bounces=1`, `2`, `3` against `8`, with `fast=1`. A cache read at the second surface costs
   between `bounces=1` and `bounces=2`, plus the lookup and the update. If `bounces=2` saves less than a quarter, drop
   idea 1 as a way to save *time*.
2. **Camera ray:** a variant that stops after the first surface. Its time is the most that idea 2 can save.
3. **Leaf test:** `RAY_FLAG_FORCE_OPAQUE` on bounce and shadow rays. The picture is wrong (leaves become cards) and
   paths differ a little, but the time roughly bounds idea 3.
4. **Sky:** build the computed sky at 128x64 instead of 1024x512 (two constants in `environment_build_sky`). This is
   idea 8 itself: today's 12 MiB of light and tables are read at random places. Photographs keep their full size.

**Ceiling 1, measured** 2026-12-22 (RTX 2000 Ada, 1280x720, `fast=1`, one sample): with `bounces` 1 / 2 / 3 / 4 / 8,
Sponza takes 1.61 / 3.28 / 4.62 / 5.46 / 5.74 ms, the dyer's court 2.27 / 3.99 / 5.37 / 7.33 / 7.37 ms. Two bounces
save 43 and 46 %, far more than the quarter asked for: idea 1 is being built.

## Details
### 1. End paths in a radiance cache
A table in world space, addressed by a hash of position and normal, stores the light that leaves each small cell. A
few paths per frame fill it. All others stop at their second surface and read it.
- SHaRC, NVIDIA's version: update with one random pixel per 5x5 block, about 4 % of the paths; 2^22 cells of 40 bytes,
  160 MiB [R]. A million cells would be 40 MiB [C]. Do not read the cache if the ray was shorter than a cell; for
  glossy bounces only if the cone is wider than a cell [R]. We already carry a cone.
- RTXPT 1.9 (NVIDIA's sample, tuned for Ada and Blackwell "from low-power laptop GPUs up") switches it on by default.
  One path per 4x4 block updates it; the earlier end of the other paths pays for that in full [R].
- Indiana Jones pays 0.89 ms for the update and 3.58 ms for the paths on an RTX 5080 at 1080p [R]. id Software's 2025
  talk describes a cache of its own: about 20 000 cells updated per frame, reused for several frames [R].
- Early roulette shows that our time follows path length: x 0.57 in Sponza, x 0.71 in the court [M]. A cache shortens
  paths too, but should *lower* the noise, because a cell averages many paths [I]. That is why it is first.
- Rays per pixel in Sponza would fall from 6.2 to about 4, or 3 without the camera ray, plus the update [C].
- **Confirm:** ceiling 1, then a prototype with a still camera. Compare the mean with the reference per 32x32 tile, and
  time x variance with `fast`.

### 2. Start at the G-buffer
Our camera ray is probably the dearest we have [I]: `trace_drawn` declares everything non-opaque, so every triangle it
meets stops for the shader (read in our code). The earlier attempt to repair this failed; the book's guess is that its
second search was to blame [M]. A rasterized first hit needs no search at all. The G-buffer pass takes 0.69 ms at
1080p [M] and the real-time renderer needs it for DLSS anyway.
**Confirm:** ceiling 2. Keep it if that time is more than the G-buffer pass.

### 3. Cheaper leaf test
- **Use the compact triangle.** `solid_at` still walks the long chain: object, three indices, three texture
  coordinates, material, texture (read in our code). Dropping this chain at the hit saved 30 %, cones included [M].
  The compact triangle holds the same coordinates in its first 32 bytes. NVIDIA's guide also advises against
  indirections in inline ray tracing [R].
- **Two-state micromaps.** 28.5 % of the masked area in Sponza still asks the shader [M]. Indiana Jones forces
  "unknown" to solid or hole for indirect rays, and keeps the exact four states for shadow rays [R].
- **How to switch it on:** SDK 1.4.370's `slangc` accepts `RAY_FLAG_FORCE_OMM_2_STATE`, but does not declare the
  SPIR-V capability for it; I compiled a small shader to check. Expect a validation message [I]. For the trial use the
  instance flag `VK_GEOMETRY_INSTANCE_FORCE_OPACITY_MICROMAP_2_STATE_EXT` in `accel_plan.cpp`. It belongs to the
  object, so it affects shadow rays too.
- **Confirm:** `sweep` with and without the compact leaf test; one more run with the instance flag. Micromaps as a whole
  save 7 to 11 % [M], so do not expect more than that from the rest.

### 4. Fewer sky rays
Nearly all shadow rays in Sponza (97 %) are blocked [M]. Each sky ray also pays for choosing a direction: about 9
reads from 12 MiB of tables (read in our code, [C]). The computed sky holds no sun, so it is smooth, and a bounce ray
should find it almost as well [I]. Two unbiased versions:
- **a) None after the first surface.** The bounce ray alone finds the sky and its MIS weight becomes 1.
- **b) By chance.** Work out what the ray could bring if nothing were in the way. If that is little, trace it only
  sometimes and divide by the chance. This is Veach's "efficiency-optimized" roulette for shadow rays [R, as described
  in the EARS paper]. The same works for the sun ray.
- This is not the experiment that failed: that one chose between sun and sky but still sent a ray every time. Keep a
  switch for photographs with small bright lamps, where (a) would be very noisy.
- **Confirm:** (a) is a few lines in `direct_light` and at the miss. Time by `sweep`, variance by the book's method
  (480x270, 32 samples against 4096). Keep it if time x variance falls in both scenes.

### 5. Keep the threads busy
32 threads run together and wait for the longest path among them. If a path goes on with the same chance after every
surface, up to 8 bounces, and takes 3.2 steps on average (Sponza's number), only 36 % of the lanes work [C, a small
simulation]. NVIDIA reports 38 % for Indiana Jones without sorting [R].
If each thread traces 2, 4 or 8 pixels one after the other: 44, 54 or 63 %. Stopping after 2 steps and packing the
survivors together: 59 % [C].

Busy lanes are not time: much of our time is waiting for memory [I], and mixed depths make rays less alike. The one
direct comparison with ray queries in Vulkan found 13.58 against 15.47 ms, on one scene and an RTX 3060 Ti, and gives
no bounce count [R].

**Try first:** one thread owns a 2x2 block. When a path ends it starts the next pixel. No queues, no atomics, and a
fixed limit of 4 x (bounces + 1) steps, so the loop stays bounded. Count four paths per thread in
`kMaxPathSegmentsPerDispatch`. Full wavefront queues only if this gains 10 %.
**Confirm:** `sweep`; the picture should be equal bit for bit, as the random numbers depend only on pixel and sample.

### 6. Roulette that knows what a path is worth
Ours looks only at the share of light a path still carries. A dark wall in front of a bright court ends paths that
matter. EARS and its predecessor compare with the light expected ahead; without splitting they were 1.7 to 6.9 times
as fast as ordinary roulette in the scenes shown, at 10 minutes a picture on a CPU [R]. NRRS (2025) brings this to
GPUs, but trains for 60 s and names one sample per pixel as a limitation [R].
- **Now, without a cache:** early roulette costs x 1.02 in the court and x 1.2 in Sponza [M]. Something gentler lies
  in between: start at the third surface, or survive with the square root of today's chance [I].
- **With the cache of idea 1:** expected light = share carried x cache value, against the pixel's brightness in the
  last frame. This is the adjoint-driven form of 2016, nearly free once a cache exists [I].
- **With ReSTIR the verdict may change:** roulette cut its first stage from 12.56 to 5.21 ms (RTX 5880 Ada, 1080p),
  and reuse "largely suppresses" the added noise [R]. Measure early roulette again behind a denoiser.
- **Confirm:** two more `sweep` entries, plus their variance.

### 7. Order and size of thread groups
Groups start row by row. NVIDIA advises tiles of groups, also for ray queries in a 2D compute shader [R], and calls
16x8 a practical size for its 32-wide waves [R]. The published 47 % belongs to a denoiser that was limited by memory.
Our bounces are random after the first surface, so expect little [I].
**Confirm:** `numthreads(16,8,1)`, and group numbers rearranged in tiles 16 wide. Same picture, bit for bit.

### 9. Trace fewer pixels
RTXPT traces three quarters of the pixels by default, or half or a quarter [R]. Its design document does not say how
the holes reach the denoiser. NRD supports checkerboards and calls full-resolution diffuse rays possibly
"unnecessarily expensive" [R]. The Ray Reconstruction guide says to *avoid* checkerboard rendering [R]. So: no fixed
pattern with Ray Reconstruction. A smaller DLSS input size does the same job without breaking that rule [I].
**Confirm:** time at 1280x720 against 960x540, which is 56 % of the pixels.

### 10. Better random numbers
- One sample per pixel is one random point, whatever the sequence. Within a frame only the *arrangement between
  pixels* can improve, over time only the sequence within a pixel [I].
- Blue-noise masks converge faster than white noise only for pixels that do not move, say their authors [R]. FAST
  noise is shaped for a given filter and was shown for occlusion, fog and dithering, not for paths [R].
- NRD takes white noise as its baseline, can gain from blue noise, and prefers Owen-scrambled Sobol to masks [R].

Use it only for the sun disc and the first bounce, and only with our own denoiser.
**Confirm:** still camera, average with 10 % new light per frame, error against the reference after 32 frames, white
against Sobol.

### 11. Path guiding
Each pixel learns where light came from and aims its first bounce there. The 2021 method costs 1.35 to 1.5 ms at 1080p
on an RTX 2070; its author still saw about 5 % overall gain, since rays became more alike, but no help in bushes [R].
ReSTIR PG (2025) learns from ReSTIR's chosen paths instead, on an RTX 6000 Ada, with "non-negligible overhead" [R].
Decide after ReSTIR GI, which solves much of the same problem [I].

## What a denoiser wants from one path per pixel
**DLSS Ray Reconstruction** [R, guide section 3.5 unless noted]:
- Independent samples, "white noise", little correlation. Our PCG hash fits: the guide cites the paper it comes from.
- Avoid checkerboards, dithering, and patterns shared across the screen. Blue noise with a long period "may be fine".
- Less noise in the input helps much. ReSTIR DI and GI are recommended, but shuffle the reuse so that neighbours do
  not show the same sample.
- Noise-free guides: albedo, normal, roughness from the G-buffer. At least 32 jitter positions (section 3.6).
- For mirrors, follow the reflection to the first non-mirror surface and give *its* guides (RTXPT) [R].
- Price at 1920x1080 output, performance mode: 1.33 ms on an RTX 4070, 5.83 on an RTX 3060. The guide's table is
  shifted by one row; this is my reading. For ours about 2.7 ms [C, by peak TFLOPS, from the step-5 draft].

**Our own filter or NRD** [R, NRD]: divide the surface colour out first; keep diffuse and specular apart; pass the
first bounce's hit distance, not divided by any probability; choose between the two kinds of bounce with a chance of
1/4 to 3/4; avoid raising a path's energy more than 20 to 30 times. Our `clamp` helps with the last one, but it is
biased: state its price in lost light.

**Rougher surfaces after a rough bounce** ("path regularisation") trades a small error for much less noise from hidden
mirrors [R, abstract only]. Our scenes have few mirrors; keep it in mind for wet streets.

## Not worth trying now
| Idea | Why |
|---|---|
| Smaller numbers for the path's state (half floats, packed directions) | Indiana Jones cut spilled state from 180 to 68 bytes and gained nothing without sorting: 4.08 to 4.07 ms [R] |
| Ray tracing pipeline, sorting | measured here, lost [M]; again when there are several material shaders |
| Other build flags, layout of structures | we already do what the guide says: fast trace, compaction, opaque where possible, flags fixed at compile time [R]. One merged structure and one per part both failed [M] |
| Hardware back-face culling | the guide: only where correctness needs it, it slows the search slightly [R] |
| Reading one texel at random instead of filtering | gains are shown for costly or uncompressed formats; none found for BC7 [R]. Coarser textures saved us only 2 to 3 % [M] |
| Frame data in a uniform buffer | the advice I found is from the Pascal years [R, search result only] |
| Async compute for paths alone | little to overlap with yet [I]. RTXPT overlaps tracing with the *previous* frame's Ray Reconstruction, on Direct3D 12 [R]. Look again once Ray Reconstruction runs |

## Sources
Web pages were read through a tool that extracts answers; PDFs were searched and read in the parts used. Project rule:
write from papers, not from NVIDIA SDK source. I read their documents, not their shader code.
- NVIDIA, [best practices for ray tracing](https://developer.nvidia.com/blog/best-practices-for-using-nvidia-rtx-ray-tracing-updated/)
- NVIDIA, [thread-group swizzling](https://developer.nvidia.com/blog/optimizing-compute-shaders-for-l2-locality-using-thread-group-id-swizzling) (GitHub names no licence for its code)
- Indiana Jones, [sorting and live state](https://developer.nvidia.com/blog/path-tracing-optimization-in-indiana-jones-shader-execution-reordering-and-live-state-reductions/)
- Indiana Jones, [opacity micromaps](https://developer.nvidia.com/blog/path-tracing-optimizations-in-indiana-jones-opacity-micromaps-and-compaction-of-dynamic-blass)
- [RTXPT 1.9](https://github.com/NVIDIA-RTX/RTXPT), README and [Design](https://github.com/NVIDIA-RTX/RTXPT/blob/main/Docs/Design.md) (NVIDIA RTX SDKs licence)
- [SHaRC guide](https://github.com/NVIDIA-RTX/SHARC/blob/main/docs/Integration.md), [NRD README](https://github.com/NVIDIA-RTX/NRD) (NVIDIA's own licences; see the step-5 draft)
- [DLSS-RR Integration Guide](https://github.com/NVIDIA/DLSS/blob/main/doc/DLSS-RR%20Integration%20Guide.pdf), table 3, sections 3.5 and 3.6
- Lin et al., [ReSTIR PT Enhanced](https://research.nvidia.com/labs/rtr/publication/lin2026restirptenhanced/), 2026, table 1
- [Megakernel vs Wavefront](https://arxiv.org/abs/2605.27323), 2026; Novák et al., [Path Regeneration](https://dcgi.fel.cvut.cz/~havran/ARTICLES/eg2010_pt.pdf), 2010, table 1
- Rath et al., [EARS](https://graphics.cg.uni-saarland.de/papers/rath-2022-ears.pdf), 2022, figure 7; [NRRS](https://arxiv.org/abs/2510.07868), 2025
- Wolfe et al., [Spatiotemporal Blue Noise](https://cseweb.ucsd.edu/~ravir/stbn.pdf), 2022; Donnelly et al., [FAST](https://www.ea.com/seed/news/spatio-temporal-sampling), 2024 ([code](https://github.com/electronicarts/fastnoise), BSD-3)
- Derevyannykh, [Real-Time Path-Guiding](https://arxiv.org/abs/2112.09728), 2021; Zeng et al., [ReSTIR PG](https://research.nvidia.com/labs/rtr/publication/zeng2025restirpg/zeng2025restirpg_paper.pdf), 2025
- Sousa (id Software), [talk at SIGGRAPH 2025](https://www.advances.realtimerendering.com/s2025/content/SOUSA_SIGGRAPH_2025_Final.pdf)
- Search results only: Weier et al., [Path Space Regularisation](https://diglib.eg.org/handle/10.1111/cgf14347), 2021; [Stochastic Texture Filtering](https://arxiv.org/abs/2305.05810), 2023; [NVIDIA on constant buffers](https://developer.nvidia.com/pc-gpu-performance-hot-spots)
- NVIDIA's GDC 2024 talks on [Alan Wake 2](https://www.nvidia.com/en-us/on-demand/session/gdc24-gdc1003/) and [Cyberpunk 2077](https://www.nvidia.com/en-us/on-demand/session/gdc24-gdc1002/), behind a login: read later, on 2026-12-23 (`docs-private/library/games/`). Not found: numbers for an RTX 2000 Ada; an AMD guide for ray queries in compute
