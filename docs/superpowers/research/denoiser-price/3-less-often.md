# Paying for the denoiser less often than once per shown frame

26 December 2026. Marks: **[M]** measured by whoever is linked, **[C]** claimed by the maker, **[I]** calculated or concluded by me,
**[E]** read only in a search excerpt because the page refuses robots. "RR" is NVIDIA's Ray Reconstruction.

## In short

1. **Best way: RR in every second frame, and in between a real, cheap frame of our own.** New camera, new G-buffer, new positions; only the light is
   taken from the last RR picture, moved along the motion vectors. RTX 3080, calculated: 2560x1440 from 11.0 to 7.4 ms (91 to about 135 a second),
   1920x1080 from 6.5 to 4.4 ms. Input latency does not rise. This is honest performance, with light that is refreshed at half the rate.
2. **Second: late warping of the finished picture to the newest camera** ("frame warp"). About 0.3 to 0.5 ms, takes roughly one frame's
   rendering time (6 to 11 ms) off turning the camera [I]. It makes nothing cheaper, but it is what a player feels.
3. **Interpolation (FSR, XeSS, DLSS frame generation) only makes the picture smoother.** It doubles the counter, costs 0.7 to 2 ms of real frame
   time and adds 4 to 8 ms of latency. Fine as a switch for later, wrong as the answer to "100 FPS".

## What one has to beat

- RR's price follows the output size. NVIDIA's own table, RTX 3080 Ti: 2.34 ms at 1920x1080, 3.97 at 2560x1440, 8.75 at 3840x2160
  ([guide of August 2026](https://raw.githubusercontent.com/NVIDIA/DLSS/main/doc/DLSS-RR%20Integration%20Guide.pdf), table 3) [C]. That is a straight
  line: 0.2 ms, and 1.03 ms per million pixels [I].
- Our 2.75 ms therefore become **4.7 ms at 2560x1440**. With 1.7 ms of paths and 2.05 ms for the rest at 1920x1080 (assumed split of a 6.5 ms frame),
  2560x1440 comes to **about 11 ms, 91 a second** [I]. So 100 is one millisecond away, and RR is 43 % of the frame. Replace this by the real measurement.

## 1. Frame generation on an RTX 3080

All of these are interpolation: the newest real picture is held back until the invented one has been shown.

| | On the RTX 3080 | Vulkan, Linux | Cost | Licence |
|---|---|---|---|---|
| **FSR 3.1**, calculated, no network | yes | [Vulkan and DX12](https://gpuopen.com/fidelityfx-superresolution-3/); the Vulkan swapchain code [includes Windows.h](https://github.com/ValveSoftware/gamescope/issues/1213), so we would present ourselves | RX 6800 XT: 0.7 to 1.0 ms at 1080p, 1.0 to 1.6 at 1440p, without async ([AMD](https://gpuopen.com/fidelityfx-superresolution-3/)) [C]; RTX 3080 similar, up to twice that [I] | [MIT, SDK 1.1.4](https://raw.githubusercontent.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/v1.1.4/LICENSE.txt) |
| FSR 4 ("Redstone"), network | no, [RX 9000 only](https://gpuopen.com/learn/amd-fsr-sdk-2-3-blog/) | that release names DX12 and Unreal only | | |
| XeSS frame generation | yes, [RTX 30 and newer recommended](https://www.intel.com/content/www/us/en/developer/topic-technology/gamedev/xess.html); several frames only on Intel | **DX12 only** | not published | Intel's SDK |
| **DLSS frame generation** | **no, still RTX 40 and newer** ([overview](https://www.corsair.com/ww/cf/explorer/gamer/gaming-pcs/dlss-45-whats-new/) [E]). Mods claim otherwise; changed NVIDIA files are not for us | Vulkan yes, [Windows only, Reflex required](https://raw.githubusercontent.com/NVIDIA-RTX/Streamline/main/docs/ProgrammingGuideDLSS_G.md) | RTX 4090: 1.35 ms at 1080p, 1.78 at 1440p (same guide) [C] | NVIDIA's |
| NVIDIA Smooth Motion (in the driver) | no, [RTX 40 and newer](https://download.nvidia.com/XFree86/Linux-x86_64/595.84/README/nvpresent.html) | Vulkan, Linux, one environment variable | not published | driver |
| Lossless Scaling with `lsfg-vk` | yes | [Vulkan layer, Linux](https://gamingonlinux.com/2026/12/lossless-scaling-frame-generation-4-0-arrives-on-linux-with-a-big-upgrade-to-lsfg-vk) | [1.19 ms per pass at 1440p](https://www.pcguide.com/news/lossless-scaling-frame-generation-4-0-comes-to-linux-with-improved-image-quality-and-hdr-support), card not named [C] | bought program |
| Apex Neural Rendering (beta, November 2026) | yes [C] | [DX12, through OptiScaler](https://xenospectrum.com/en/apex-neural-rendering-frame-generation/) | 1.01 ms at 4K on an RTX 5090 [C] | source only promised |

**On the laptop** (Ada, Windows) NVIDIA's would run. From the ratio of the RR times I expect 4 to 7 ms there [I]: hardly worth it.

**Latency.**
- Calculated for us with FSR: +4 to +5 ms at 1920x1080 (about 130 rendered, 260 shown), **+7 to +8.5 ms at 2560x1440** (about 80 rendered, 160 shown) [I].
  Note that fewer frames are *rendered* than without it.
- Measured elsewhere: DLSS frame generation on an RTX 4080 +3 to +5 ms, FSR on an RX 9070 XT +5 to +17 (one game suspect), XeSS on an Arc B580 +6 to +11
  ([iXBT, April 2026](https://www.ixbt.com/3dv/nvidia-dlss-vs-amd-fsr-vs-intel-xess-test2.html)) [M]. AMD itself: +3 to +7 ms at 83 to 113 rendered frames
  ([GPUOpen](https://gpuopen.com/fsr3-in-games-technical-details/)) [M, by the maker].
- On an RTX 3080, 70 frames made into 140 [felt like about 80](https://techpowerup.com/review/forspoken-fsr-3) [E].

**What it needs:** [at least 60 rendered frames](https://gpuopen.com/fidelityfx-superresolution-3/); we have them. **What one sees:** halos and doubled edges round fast hands and vehicles, with all three
makers; FSR once doubled the whole picture and once filled in only its middle (iXBT) [M]. Our rain, sparks and drops come after the upscaler and would need separate treatment [I].

## 2. Warping and extrapolation

**Frame warp.** NVIDIA's Reflex 2 came out on 9 December 2026, in one game, [for all RTX cards](https://www.nvidia.com/en-au/geforce/news/reflex-2-frame-warp-available-now-in-the-finals/).
It moves the finished picture to the newest camera just before it is shown and fills holes from earlier colour and depth.
- RTX 5070 at 4K: 26 to 13 ms (same page) [C]. RTX 4060: [7.6 ms less than the best older setting](https://www.digit.in/features/gaming/nvidia-reflex-2-tested-in-the-finals-frame-warp-cut-pc-latency-by-31-5-74-per-cent.html/amp/) [M].
- Turning only; clicks are not faster. Above 70 frames a second. Not together with DLSS frame generation. The SDK comes "soon", and nobody mentions Vulkan.
- What one sees: [smeared edges in fast turns](https://www.club386.com/nvidia-reflex-2-frame-gen-cyberpunk-2077-mod/), [trembling hands and weapons](https://github.com/chasmlol/reflex2-framewarp-reshade) [M].
- We do not need NVIDIA for it: we have depth and motion, and our own TAA, a similar amount of reading and writing, takes 0.26 ms at 1920x1080. A border of 2 to 3 % rendered beyond the picture hides the edges [I].

**Extrapolation by a network** adds no latency, but costs more than the RR it would save:

| | ms at 1920x1080 | Card |
|---|---|---|
| [Low-latency space-time supersampling](https://arxiv.org/html/2312.10890v1), needs a G-buffer | 4.4 for the network | RTX 3090, so Ampere [M] |
| [ExtraSS as rebuilt by others](https://arxiv.org/html/2406.18551v1), needs a G-buffer | 4.2 | RTX 4070 Ti Super [M] |
| [GFFE](https://arxiv.org/html/2406.18551v1), without a G-buffer | 6.6 | the same [M]; [code not available](https://arxiv.org/html/2608.10423) |
| MoFlow (2025) | [about 17, and 9 GB](https://arxiv.org/html/2608.10423) [E] | RTX 5090 |
| [Amulet](https://arxiv.org/html/2608.10423) (August 2026), no network, Vulkan: layers of tiles, shaded anew only when they change | whole frame 5 instead of 13 to 15 | RTX 5090 [M]; 85 to 700 MB; characters fall back to full shading |

Intel [announced extrapolation](https://gizmodo.com/intels-fake-frames-will-predict-your-in-game-moves-before-you-make-them-2000767874) in June 2026, with nothing shown and no date. The papers agree on what goes wrong: holes behind moving things,
and shadows and reflections that stick to the surface, because motion vectors know only geometry.

**Our own version, without a network [I].** What makes extrapolation hard, guessing where things are, falls away: our G-buffer costs 0.2 ms in the lane.
- *Even frame*: as today. *Odd frame*: G-buffer, last RR picture fetched along the motion vectors, fog, rain, tone mapping. No paths, no guides, no RR.
- **Time** (milliseconds, calculated; warp 0.3 at 1080p and 0.5 at 1440p, after our TAA's 0.26):

| | full frame | odd frame | mean | shown a second | RR runs a second |
|---|---|---|---|---|---|
| 1920x1080 | 6.5 | 2.4 | **4.4** | 226 | 113 |
| 2560x1440 | 11.0 | 3.8 | **7.4** | 135 | 68 (today 91) |

- **Latency**: full and cheap frames must be shown at even distances. If the cheap one waits half the difference, a full frame is as old as today (11.0 ms) and a cheap one 7.4 ms. Better than today, not worse.
- **Mirrors and puddles**: use the motion of the mirrored image that we already give RR; else reflections tremble at half the rate.
- **Shadows and lamps** are one frame late, 7 ms. **Holes** and the strip at the edge while turning (about 1.5 % of the width at 200 degrees a second): paths only there, a small blur, and RR has them in the next frame.
- **Sharp and slightly soft pictures take turns.** Cambridge tested exactly that, every second frame at reduced resolution: [indistinguishable, but only from 90 frames a second on](https://www.cl.cam.ac.uk/~rkm38/pdfs/denes2019trm.pdf); below that it flickers [M].
  Their method also corrects the sharp frame and is patented; we would only fetch with a sharp filter. So: **only above 90 shown frames.**
- **Less gain in open land**, where the first surface and the wind (1.8 ms) stay in every frame.
- Work: medium. The hard parts are motion over *two* frames for RR (skins, wind, mirrors, water) and even pacing.

## 3. Finer than whole frames

- **Checkerboard: no.** NVIDIA's RR guide lists it among the practices to avoid (3.5) [C]. The network takes each pixel's noise to be independent and keeps its own memory; gaps in a fixed pattern look to it like detail.
- **Tiles by how much they changed: not with RR.** Its memory belongs to the whole picture and cannot be updated in places [I]. It would need a network of our own.
- **Two halves of the picture, each with its own RR, taking turns: possible, untested [I].** Each keeps an unbroken memory at half the rate, and all frames cost the same, so no pacing trouble. About 8.2 ms at 2560x1440 (121 a second), 5.0 at 1920x1080,
  with a 12 % overlap. Risk: a visible seam. This is plan B if pacing fails.
- **Reusing the inner layers of a network**: [ReFrame](https://arxiv.org/html/2506.13814) gets 4.6 down to 2.7 ms on an RTX 2080 Ti [M], but not for transformers, not for closed ones like RR, and the slowest frames stay as slow. Remember it for a denoiser of our own.

## 4. Games with path tracing today

| Game | What was seen |
|---|---|
| Resident Evil Requiem (2026) | RR always on; the RTX 3080 is the smallest card with results, since 10 GB are needed ([PCGH](https://www.pcgameshardware.de/Resident-Evil-Requiem-Spiel-75240/Tests/Release-Review-Benchmarks-Raytracing-vs-Pathtracing-1514961/3/)) [M]. Refuses frame generation with paths on an RTX 3060 Ti ([PC Gamer](https://www.pcgamer.com/hardware/graphics-cards/resident-evil-requiems-path-tracing-is-tough-on-gpus-but-it-probably-wont-take-as-long-as-ray-tracing-did-to-become-a-mainstream-option-in-games) [E]) |
| Pragmata (2026) | very calm reflections, no artefacts; 27 to 30 a second at 4K on RTX 4080 Super and 5070 Ti; switches frame generation on by itself ([ComputerBase](https://www.computerbase.de/artikel/gaming/pragmata-benchmark-test.96838/seite-3)) [M] |
| 007 First Light (September 2026) | high picture quality; no frame generation on RTX 30 and 20 ([PCGH](https://www.pcgameshardware.de/007-First-Light-Spiel-75274/Specials/Path-Tracing-Update-Release-Test-Benchmarks-1553896/2/)) [M] |
| Control Resonant (2026) | up to 215 a second on an RTX 5060 Ti at 1080p, with five of six frames invented ([NVIDIA](https://www.nvidia.com/en-au/geforce/news/control-resonant-path-tracing-dlss-4-5-ray-reconstruction/)) [C]: about 36 rendered [I] |
| Doom: The Dark Ages (Vulkan) | cleaner reflections, light in corners, a subtle gain over its ray tracing; offers frame generation by DLSS and FSR, FSR's picture is not recommended ([PCGH](https://www.pcgameshardware.de/Doom-The-Dark-Ages-Spiel-74718/Specials/Grafik-Update-Benchmarks-GPU-Performance-1475593/2/)) [M] |
| Also with paths, not looked into: Cyberpunk 2077, Alan Wake 2, Indiana Jones, Black Myth: Wukong, Half-Life 2 RTX | |

Two lessons [I]. Shipped games run RR some 30 to 80 times a second, so 68 is ordinary for it; our own films, at a fixed 60 steps a second, already show it at that rate. And their high numbers are mostly invented frames; ours would not be.

## Honest or only smoother

| | more real frames | latency | |
|---|---|---|---|
| RR every second frame, own G-buffer | yes; light at half rate | same or lower | **honest** |
| two halves in turn | yes; light at half rate | lower | honest |
| frame warp | no | turning much lower, clicks the same | honest about feel, not about speed |
| interpolation, any maker | no, 8 to 17 % fewer | higher | **smoother only** |

## What I would do

1. **Ask cheaply first.** Film a walk and a fast turn with RR called every second frame and a plain warp in between, played at 120 a second beside today's. If the owner sees flicker or trembling puddles, stop.
2. If not, build it as a switch, on only above 90 shown frames, with even pacing. The gain matters at 2560x1440; at 1920x1080 we are already past 100.
3. **Low latency mode** (`VK_NV_low_latency2`): works in native Linux programs ([NVIDIA](https://docs.nvidia.com/datacenter/tesla/driver-installation-guide/620/gaming.html)); [driver 615 repaired it on Wayland](https://www.khronos.org/news/permalink/nvidia-615.71.09-linux-driver-features-vulkan-improvements) [E]. Then our own frame warp.
4. FSR 3.1 interpolation only when somebody asks for a "smoother" switch.

## First try, 2026-12-27: a driver fault, no film yet

The probe (branch `second-frame-probe`, local) left out everything after the G-buffer in every second frame. Its first run ended with Xid 13, an MMU fault in a shader of the graphics pipeline. **Cause: the sparks.** `particles_trace` writes the frame's data, the address of the sparks among them; `particles_draw` reads them later in the same frame. Frame 1
was the first without the first step and the first to use the second frame slot, so its buffer had never been written. The number of sparks was still that of frame 0, and so they were drawn, from an address of 0.

Shown on the processor (lavapipe, the lane at 160x90, 14 frames, `--validate --validate-shaders`): all passes, clean; passes left out and `particles=1`, segmentation fault, with rain and without; passes left out, `particles=0 rain=1`, clean. **Validation said nothing in any of them:** it does not look behind addresses. That the fault on the card was the same one
is concluded from this, not measured there.

**Who writes what for whom.** Any later try needs this list. "Guard": the second step does nothing if the first has not run in this frame (test `skipped_passes`).

| Left out | What it writes | Who reads that | If it is missing |
|---|---|---|---|
| `particles_trace` | data of the slot, places of the sparks | `particles_draw`, the same frame | **was the fault**; guard since then |
| `rain_trace` | data of the slot, drips, light in the cells, rows of drops | `rain_draw` | guard: no streaks, splashes or drips in that frame, so rain flickers. It has to run in every frame |
| `fog_trace` | data, rays | `fog_draw`; its mean, the next `fog_trace` | guard; but the fetched picture brings its fog along, and the mean gets every second frame |
| `steam_trace` | data, light in the cells | `steam_draw`, the next `steam_trace` | guard; the same |
| `realtime_paths_draw` | data, noisy light, mirrors of this and the past frame, counters | `realtime_compose`, `denoise`, `guides_clear`, `guides_panes`, `moving_shadows_find` | guard in `realtime_compose` only; the others must be left out with it. Its past is two frames old |
| `realtime_compose` | the picture before the network | the network | leave both out together |
| `guides_clear` | depth and motion for water and solid glass, over those of `guides_draw` | fetching the last picture | no fault, but wrong motion there: it reads the paths' signals and needs another way |
| `guides_panes` | colours of thin glass for the network | the network | nothing, leave it out as well |
| `moving_shadows_find` | data, how much light is left | `moving_shadows_lay` | guard since then: no shadow of moving things in that frame, so it flickers |
| `find_rise_draw` | marks in the HDR image | the paths | nothing, if they are left out too |
| `clouds_draw` | a strip of the map of the sky | paths, sky, light | the next frame overwrites the noted `work`, strips are missing; `day_sky_clouds` logs an error. Paint in every frame |
| the network | its own memory, `picture` | itself; everything drawn over it | it needs the motion of *two* frames (`cs_two_steps` in the probe) and twice the time step |

Not left out, they write their own data before they read them: `rings_draw`, `pane_drops_draw`, exposure, bloom, tone by area, water, world rays, everything that moves.

**So for the next try:** in the frames between, still run clouds, rain and sparks. First on the processor: the probe takes `RR_SKIP=1` with `upscaler=0` for that. NVIDIA's network does not run there, so fetching and the motion of two steps are untested, and only the card will show whether they work.

**Not found out:** no reviewer who looked at interpolation in path-traced scenes in particular; no measured frame generation time on an RTX 3080 anywhere; no independent picture tests of Reflex 2 yet; whether two RR instances of half size leave a seam; the refresh rate of the owner's monitor, which decides what more than 100 is worth.
