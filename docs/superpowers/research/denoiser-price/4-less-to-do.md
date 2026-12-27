# Giving the denoiser less to do
Date: 2026-12-26. Part 4 of the research on Ray Reconstruction (RR). Nothing was built or run for this; the numbers of our own come from benchmark files that were already there.

Marks: **[M]** measured by us, **[P]** measured and published by others, **[S]** said by others without a measurement one can check, **[C]** calculated here, **[I]** my conclusion. Card and size stand beside each time.

## The find that orders everything else
**On our RTX 3080 the price of RR follows the pixels that go IN. The pixels that come out cost next to nothing.** `out/sizes/*.json` (the lane, this evening, one run each) [M]:

| in | out | RR | whole frame |
|---|---|--:|--:|
| 960x540 | 1920x1080 | 2.71 ms | 5.84 |
| 1280x720 | 1920x1080 | 4.44 | 9.55 |
| 1280x720 | 2560x1440 | 4.79 | 10.24 |
| 1707x960 | 2560x1440 | 7.94 | 16.95 |

78 % more output for the same input: +0.35 ms. A line through all four [C]: **RR = 4.37 ms per million pixels in + 0.22 ms per million out**, no fixed part, each point within 0.05 ms. Below 960x540 the line is too kind: 640x360 took 1.62 to 1.66 ms
(`out/quality`, `out/after_paths`) [M], not 1.43. What is in the picture does not matter: 2.58 to 2.79 ms in the current scenes (`out/shows`) [M].

- NVIDIA's own table cannot show this, since it always enlarges by two: RTX 3080 Ti 2.34 / 3.97 / 8.75 ms for 1080p / 1440p / 4K output ([RR guide, table 3](https://github.com/NVIDIA/DLSS/blob/main/doc/DLSS-RR%20Integration%20Guide.pdf)) [P]. Ours is 1.16 to 1.21 times that.
- It fits what the [Super Resolution guide, 3.2.2.1](https://github.com/NVIDIA/DLSS/blob/main/doc/DLSS_Programming_Guide_Release.pdf) says of its newest networks (L, M): they cost what the largest *input* they were set up for costs [S]. RR's F is probably of that family [I].

So two questions decide about every idea: does it take away input pixels, and does the picture survive that?

## 1. Which size
**Denoise to a smaller picture, enlarge the rest cheaply: no.** From 960x540, straight to 2560x1440 is 3.04 ms [C]. To 1920x1080 and then FSR 1 is 2.71 + at most 0.20 ms ([AMD, RTX 3080 class, 1440p](https://gpuopen.com/fidelityfx-superresolution/)) [P]:
0.13 ms saved, and a filter that knows one frame does the last step instead of a network that knows many. Super Resolution behind RR costs more than it saves (preset K to 1440p: 1.02 ms, RTX 3080 Ti, SR guide) [P]. I found nobody who ships RR followed by a second enlarger; that is no proof.

**The other way round: enlarge MORE in the one step. Yes, this is the big one.** 960x540 straight to 2560x1440, a factor of 2.67 per side, between NVIDIA's "performance" (2) and "ultra performance" (3):

| RTX 3080, lane | RR | frame |
|---|--:|--:|
| 1440p today, from 1280x720 | 4.79 [M] | 10.24 [M] |
| **1440p from 960x540** | **3.04 [C]** | **about 6.5 [C]** |
| 1440p from 853x480 (`quality=4`) | 2.6 to 2.8 [C] | about 5.6 [C] |
| 1080p from 800x450 | 2.0 to 2.2 [C] | about 4.6 [C] |

The 6.5 is summed pass by pass: those at render size as measured at 1080p, those at output size as measured at 1440p.
- *What one sees.* 960x540 is what was accepted in the blind test for 1080p. The same samples on 1440p should not look worse than that picture blown up to the same screen [I], but softer than today's 1440p, first in faces, twigs, writing. At 1080p there is less room: 640x360 was picked out on a face.
- *Who does it.* 007 First Light: 4K from 960 lines, a factor of 2.25, with RR ([talk, p 10](https://static.graphicsprogrammingconference.com/public/2026/talks/licence-to-sample-nee-at-path-tracing-in-007-first-light/petrov-strugar-licence-to-sample-nee-at-path-tracing-in-007-first-light.pdf)) [P].
  Sony: games use 2.5 more often than expected, and 3 is a normal case ([PSSR talk](https://advances.realtimerendering.com/s2026/content/siggraph2026_advances_dcraig_v1_0_publish.pdf)) [S].
- *Black box.* NVIDIA lists five factors for RR and nothing in between (guide, 3.2). The call takes free sizes, and a tool that changes the factors is said to work with RR ([DLSSTweaks, 0.200.8.2](https://github.com/emoose/DLSSTweaks/releases)) [S]; that note is older than today's network. **Must be tried.** `quality=4` at 1440p is the official way out.
- *Work:* small. A free render size for `upscaler=3`; jitter count and `mip_bias` follow from the factor.

**Resolution that follows the frame time: not with RR.** The guide excludes it (3.3). It would hardly help either: the newest SR networks cost what their largest size costs (above). One could keep two or three RR features ready (160 MB each at 1080p) and change between them, but each change
forgets the past. So only at cuts. Finished games use such scaling as a last resort: Indiana Jones goes down to 44 % of the pixels and wants that to be the exception ([REAC 2025](https://enginearchitecture.org/downloads/REAC_2025_Indy.pdf)) [S].

**What path-traced games ask of RTX 30: hardly anybody serves it.** Alan Wake 2 names an RTX 3070 for *low* ray tracing at 1080p and 30 a second, path tracing begins at an RTX 4070 ([press on the official table](https://www.windowscentral.com/gaming/pc-gaming/alan-wake-2-specs-recommended-minimum-and-ray-tracing-system-requirements)). DOOM wants 12 GB, so our card is out
([talk, p 50 and 51](https://static.graphicsprogrammingconference.com/public/2025/talks/a-beautiful-hell-path-tracing-in-doom-the-dark-ages/Khan-Stack-a-beautiful-hell-path-tracing-in-doom-the-dark-ages.pdf)). 007: an RTX 5070 for 1080p at 60 ([report](https://www.tweaktown.com/news/113557/007-first-lights-new-path-tracing-update-tanks-performance-on-an-rtx-5080-turning-on-path-tracing-drops-frame-rates-by-62/index.html)).
Resident Evil Requiem, RTX 3060, 1080p "performance": 24.2 ms a frame, 1440p 38.4 ([Capcom, p 217](https://www.docswell.com/s/CAPCOM_RandD/5VJ3LQ-RE2026-WEST-6)) [P]. So 1080p from 960x540 is the usual size there. I found no published RR time on an RTX 3080 itself.

## 2. Only a part of the picture
**A window without the sky: works in principle, and somebody does it.** RR can be set up for a smaller rectangle and told where that lies in our images (`InEnableOutputSubrects`, the `...SubrectBase` fields; SR guide 3.17, and the same fields are in RR's header).
- *Gain* [C]: with 36 % of the rows left out, 1080p 2.71 -> 1.72 ms, 1440p from 1280x720 4.79 -> 3.07, 1440p from 960x540 3.04 -> 1.94.
- *When the rectangle moves:* add the shift to the motion vectors, and the network finds its past. That is not theory: a free Skyrim mod does it for NVIDIA's DLSS 5 and keeps the past when the crop only moves, but forgets it when the crop changes its *size*
  ([`ApplyCropMotion`](https://github.com/alandtse/open-shaders/blob/HEAD/src/Features/Upscaling/NeuralRendering.cpp), [`ActorRegion.h`](https://github.com/alandtse/open-shaders/blob/HEAD/src/Features/Upscaling/NeuralRendering/ActorRegion.h); GPL, idea only). Its VR part runs Super Resolution on a crop and fades the border over some 64 pixels. **For RR nobody has shown it.**
- *At the border:* sky lies on both sides, so a soft fade over 32 pixels should hide it [I]. What newly enters the window has no past; there it is sky, which has no noise.
- *Where it helps, honestly:* on three pictures of the open land 38 to 43 % of the rows are nothing but sky (by eye). One tree nearby reaches the top, and the gain is gone. In lane, court and town by day: nothing. So it lowers the average, **not the worst frame**, and the worst frame decides about 100 a second.
- *From window to full picture* needs a second feature (about 100 MB more) and either a visible restart or some 10 to 20 frames [I] with both running (+1.7 ms at 1080p [C]).
- *Work:* medium.

**Skipping tiles of sky** is standard in filters written by hand (NRD marks 16x16 tiles, [`REBLUR_ClassifyTiles`](https://github.com/NVIDIA-RTX/NRD/blob/master/Shaders/REBLUR_ClassifyTiles.cs.hlsl)), and impossible inside a closed network.
**Sharp in the middle, coarse at the edge:** for VR lenses and very wide screens. The mod above does without it on a flat screen, since no lens hides the coarse edge there. No.
**Fewer rays, all pixels to RR:** the wrong way round here, RR would cost 9.5 ms at full 1080p input [C]. The [paper that finds it better](https://arxiv.org/abs/2602.08642) uses a network of its own, not yet in real time.

## 3. Taking signals out
**With RR it saves nothing by itself:** one combined picture goes in, and its price does not depend on what is in it. Exact sun, lamps, sky laid over afterwards would only pay if the rest could then come from fewer pixels.

| Who | How the light is split | Denoiser |
|---|---|---|
| Cyberpunk 2077, Alan Wake 2 (with RR) | nothing: one noisy picture | no ms published; Alan Wake 2 is *faster* with RR than with NRD, 76 against 69 a second, [RTX 4080, 1440p](https://www.nvidia.com/en-us/on-demand/session/gdc24-gdc1003/) [P] |
| F1 25 | nothing with RR; two targets with NRD | RR [about 4 ms](https://gdcvault.com/play/1035693/EA-Sports-F1-25-Path) [P]; card probably an RTX 5090 [I], size not in the text |
| 007 First Light | one RR at the end; a box "NRD" stands before it, after the reflections on water and glass | no times |
| [CONTROL Resonant](https://static.graphicsprogrammingconference.com/public/2026/talks/ray-traced-direct-lighting-in-control-resonant/aho-ray-traced-direct-lighting-in-control-resonant.pptx) | lamps apart | 2 to 3 ms, PS5 Pro [P] |
| [Unreal, MegaLights](https://advances.realtimerendering.com/s2025/content/MegaLights_Stochastic_Direct_Lighting_2025.pdf) | all lamps in one picture, diffuse and mirrored apart; where one lamp gives 80 % of the light, hardly filtered | 0.96 of 5.5 ms, PS5, 1080p [P] |
| [idTech 8](https://advances.realtimerendering.com/s2025/content/SOUSA_SIGGRAPH_2025_Final.pdf) (without path tracing) | bounced light only, gathered coarsely | 0.52 + 0.45 ms, PC, 4K; 1.7 in all [P] |
| [Assassin's Creed Shadows](https://advances.realtimerendering.com/s2025/content/Advances%202025%20-%20Raytracing%20the%20world%20of%20Assassin's%20Creed%20Shadows.pdf) | bounced light at a quarter, mirrored at half of the pixels | 0.86 and 1.6 ms, RTX 4070, rendered at 1440p [P] |
| [NVIDIA's path tracer for small cards](https://static.graphicsprogrammingconference.com/public/2026/talks/beyond-the-high-end-an-architecture-for-scalable-path-tracing/fernandez-aguera-beyond-the-high-end-an-architecture-for-scalable-path-tracing.pptx), slide 61 | direct and bounced apart | **RTX 3060, 1440p: 12.4 ms full; 3.1 + 0.5 at a quarter of the pixels** [P] |

What they share is not the splitting, it is **coarse light under full-size surfaces**. For us that would be: RR gets light *without* surface colours from 640x360 (1.65 ms), and the colours are drawn at full size and multiplied in afterwards.
The paper above supports it: with full-size surfaces its coarse light gains (24.16 -> 24.40 dB). Gain in the lane about 1 ms net [C]: RR -1.0, paths and the rest -1.1, against +0.7 for the full-size G-buffer and +0.4 for smoothing its edges and joining. In the open land the G-buffer is traced and eats all of it.
Mirrors, fog and wet ground do not divide like that, and edges may get halos. *Work:* large. *Picture:* unsure.

**Our own filter + Super Resolution** (preset K) would be about 1.5 ms instead of 2.7 [C], but lost the blind test. It rests.
**Unreal 5.8** calls MegaLights ready for production and has a "Lumen Lite" at twice the speed, [release notes](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-5-8-release-notes) [S; read only as an excerpt]. I found no neural denoiser of Epic's with times.

## 4. Light stored in the world
**It saves paths, never RR.**
- SHaRC in 007: 24.2 ms with 8 bounces become 8.3; but one bounce alone is 7.3. Filling it costs 1 to 1.5 ms, on an *RTX 5080* (p 10 to 20) [P]. NVIDIA's own sample has it on at about the same cost as without: more light, not more speed ([RTXPT](https://github.com/NVIDIA-RTX/RTXPT)) [S]. In DOOM it takes 160 MB [P].
- Ours was measured on the processor: with three surfaces a path it saves 14 % of the rays in Sponza, 20 in the court, 4 in the lane [M]. Nothing to fetch.
- [Unity's store of light](https://static.graphicsprogrammingconference.com/public/2026/talks/scaling-realtime-global-illumination-across-every-device/nielsen-scaling-realtime-global-illumination-across-every-device.pdf): 1.03 ms, RTX 3080 Ti, 1440p, dull surfaces only, with its own filter [P]. It replaces a path tracer; behind RR it would be a second bill.
- Neural store, [on an RTX 3080](https://arxiv.org/html/2412.04634v1), 1080p: 25 to 38 ms a frame and about 880 MB of buffers [P]. Not on this card.
- Would calmer input allow fewer pixels? Nobody has published that for RR. It is cheap to ask: 640x360 with 8 paths per pixel beside 960x540 with one.

## In order

| | Idea | RTX 3080 | Picture | RR as it is | Work |
|---|---|---|---|---|---|
| **1** | 2560x1440 from 960x540 | RR -1.75, **frame -3.7 ms** | softer than today's 1440p; expected fine | free factor: try | small |
| 1b | 1080p from 800x450 | RR -0.5 to -0.7, frame -1.1 to -1.4 | close to the limit already found | as above | small |
| **2** | a window without the sky | -1.0 (1080p), -1.1 to -1.7 (1440p), open land only | the same if the border holds | documented for SR; for RR try | medium |
| **3** | coarse light, full-size colours | -1.0 in streets, nothing in the land | risky | yes | large |
| - | RR smaller, then FSR 1 | -0.13 | worse | yes | - |
| - | stored light, signals apart | 0 in RR | - | yes | - |

## One hour each
1. **Free size.** Let `upscaler=3` take any render size. 1440p from 1280x720, 960x540 and 853x480 with `passes.py` in lane, court, land. *Stop* if RR refuses the size or takes more than 3.4 ms from 960x540. Then the blind films: a face at 1.5 m, twigs against the sky, writing on signs, the wet street.
2. **Window.** First without the card's network: count in the depth image, over the whole walk through the land, how many rows are pure sky. *Stop* if fewer than 30 % are in half of the frames. Then `track`, RR set up for the lower 64 %: is it below 1.9 ms? Move the window by 8 output pixels every ten frames, with the shift in the motion vectors, and compare
   with the full picture: no jump may show.
3. **Best case first.** Take the light without colours from 640x360 through RR, multiply it in Python by *perfect* colours (many frames averaged), and film that beside 960x540. If even that is noticed, never build it.

## Unsure
- The four sizes were one run each, in one scene. The line should be checked at 960x540 -> 1440p before anybody plans with it.
- Whether RR's picture suffers when the sky is missing from its view: nobody knows, it is closed.
- [PC Games Hardware](https://www.pcgameshardware.de/Nvidia-Geforce-Grafikkarte-255598/Specials/DLSS-45-Ray-Reconstruction-Release-Test-Benchmarks-1552042/3/) measured the new RR on an RTX 3090 Ti; its numbers are in charts I could not read.
- Read from our library, not anew: the talks. Refused by the site: TechSpot's test of the new RR.
