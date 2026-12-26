# Everything else that could remove the noise

2026-12-26. Marks: **[M]** measured (by whom, on what), **[C]** claimed by the maker, **[I]** inferred here, **[O]** our own notes and films.
Nothing was run for this report. Every number for an RTX 3080 that is marked [I] is a calculation, explained at the end.

## The answer

**Nothing found gives the picture of Ray Reconstruction (RR) on an RTX 3080 for less time.** Three ways would be cheaper. For none of them is the same picture shown anywhere, and I expect more noise or less detail from each.
The networks that come close to RR are slower on this card or do not run on it.

| from a quarter of the pixels | 1920x1080 | 2560x1440 | What one would see |
|---|--:|--:|---|
| **Ray Reconstruction, today** | 2.7-2.8 [O] | 4.0-4.7 [I] | the standard |
| **A. DLSS Super Resolution, preset M, on the noisy light**, no filter or a very light one before it | 1.2-1.4 [I] | 2.0-2.4 [I] | unknown for one path per pixel; probably restless, and softer posters and joints, since it gets no guides |
| **B. NVIDIA NRD** (REBLUR in SH mode, SIGMA for the sun), then Super Resolution preset K | 1.5-1.8 [I] | 2.6-3.0 [I] | late light, smeared mirrors, some blinking: the same family as our own filter |
| **C. A small network of our own**, at render size, then preset K | 1.2-1.5 [I], a goal | 1.9-2.6 [I], a goal | open; weeks to months |

The bar is known [O]: an eye sees **28.6** with our filter from a quarter of the pixels and **11.5** with RR (from 44 %). Philipp accepted 11.5 and called 15.8 blinking. So a cheap way has to
remove more than half of the visible noise of ours. For 1.0 to 1.5 ms, that is worth one evening of trials, not a rebuild.

## 1. NRD and an upscaler

**Price of NRD.** Version 4.18.1. On an **RTX 4080 at 2560x1440, all pixels** [C]: REBLUR 2.55 ms, 3.40 in SH mode; RELAX 3.25 and 4.80; SIGMA (sun) 0.40
([README](https://github.com/NVIDIA-RTX/NRD)). I found no time for any RTX 30 card. The author's slides of 2020 give 2.3 ms at 1920x1080 and 3.8 at 2560x1440 for all three signals on an **RTX 2080 Ti** [C]
([GTC 2020, p. 13](https://developer.download.nvidia.com/video/gputechconf/gtc/2020/presentations/s22699-fast-denoising-with-self-stabilizing-recurrent-blurs.pdf)). Both lead to about the same for us [I]:
**0.6 ms at 960x540 and 1.1 ms at 1280x720, 0.8 and 1.4 ms in SH mode**, the sun included. That is about what our own filter costs. NRD would perhaps be a better picture at the old price, not a faster one.

**Price of the upscaler.** NVIDIA's table for the **RTX 3080 Ti**, performance mode [C] ([DLSS guide, 2.4](https://github.com/NVIDIA/DLSS/tree/main/doc)); ours is up to 1.18 times slower [I]:

| ms | E, F (old, small) | K | M | L | RR, preset F |
|---|--:|--:|--:|--:|--:|
| 1920x1080 | 0.30 | 0.65 | 1.19 | 1.67 | 2.34 |
| 2560x1440 | 0.44 | 1.02 | 2.04 | 2.63 | 3.97 |

M and L were made for RTX 40 and newer; the 30 series lacks their number format (FP8) and pays for it ([NVIDIA](https://www.nvidia.com/en-us/geforce/news/dlss-4-5-dynamic-multi-frame-gen-6x-2nd-gen-transformer-super-res/)).
An independent RR time on an RTX 3080 exists: 6.1 ms from 1600x900 to 3200x1800 [M] ([Bevy Solari](https://jms55.github.io/posts/2025-12-27-solari-bevy-0-18)). It fits NVIDIA's table.

**What is lost.** NRD's own page says its time filter swallows the jitter an upscaler lives on, that SH mode is the cure, and that an engine must compute *how far to trust the past* itself (a few extra rays, under 5 % of the frame) or
light comes late. Reviewers of Cyberpunk saw the same from outside: slow settling, smeared headlights, less sharp in motion ([TechSpot 2023](https://www.techspot.com/article/2740-dlss-35-ray-reconstruction), read as an excerpt only).
I found no measured comparison of NRD and RR at one path per pixel.
**Licence**: NVIDIA RTX SDKs; may be shipped inside a program, not put under our terms; CMake would fetch it as it does DLSS. **Work**: one to two weeks, most of it for mirrors, wet ground and trust in the past.

**Other upscalers on this card.** *FSR 4.1*: AMD lists only its own cards; its version for older ones takes 3.2 ms at 3840x2160 on an RX 6900 XT ([AMD](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/blob/main/Kits/FidelityFX/docs/techniques/super-resolution-ml.md)).
*XeSS 3*: binaries under Intel's licence, Vulkan yes, but the guide names only a Windows library, and no times ([Intel](https://github.com/intel/xess)). *TSR* is part of Unreal. On an RTX 3080 DLSS preset K is the sensible one.

## 2. The surprise: Super Resolution that removes noise by itself

Digital Foundry noticed in February 2026 that presets M and L give *cleaner* reflections when a game's own denoiser is switched **off**, and noisier ones behind it
([Tech4Gamers](https://tech4gamers.com/dlss-4-5-denoiser-game-disable/), [NoobFeed](https://www.noobfeed.com/hardware/dlss-preset-l-m-ray-tracing-denoising); second hand, I have not seen the original). Two things follow for us [I]:

- **`upscaler=2 quality=3 denoise=0` is a candidate that costs nothing to try.** M is NVIDIA's default at `quality=3`, and we take the defaults. Those games had one noisy effect, not a whole picture from one path. M is told nothing of
  colours and normals, so I expect soft posters. A light mean over a few frames before it may help or hurt.
- **Our bad film may be partly M's fault.** The clip that read 28.6 was our filter followed by M, the very pair that is said not to get on; 15.8 was at `quality=1`, where K is the default. Our filter with **K** at `quality=3` was never filmed. Naming a preset is one parameter.

## 3. Other makers' networks

| | Runs on an RTX 3080? | Time | Licence |
|---|---|---|---|
| **AMD FSR Ray Regeneration 1.2.1** ([AMD](https://gpuopen.com/amd-fsr-rayregeneration/)) | **no**: RX 9000 only, DirectX 12, Windows 11 | RX 9070 XT, 960x540: 0.99 ms for four signals, plus 0.35 for FSR 4.1 to 1920x1080 [C] | binary only |
| **Intel Open Image Denoise 3.0 alpha**, 24 December ([branch](https://github.com/RenderKit/oidn/tree/oidn3)) | not yet: Intel only; others planned by end of March 2027 ([wccftech](https://wccftech.com/intel-open-image-denoise-3-0-alpha-brings-ai-powered-ray-reconstruction-with-amd-and-nvidia-gpu-support-coming-soon/)) | none published | Apache 2.0 |
| **vk_oidn 0.3.0**, 25 December: that network in **Vulkan and Slang**, by NVIDIA people ([notes](https://github.com/nvpro-samples/vk_oidn/blob/main/docs/viewport_filter.md)) | should: it needs only `VK_KHR_cooperative_matrix`; tested on newer cards | RTX PRO 4500 Blackwell, 960x540 to 1920x1080: **4.81 ms** [M, its makers]. RTX 3080: **5.6-6.8**, and 10-12 at 2560x1440 [I] | Apache 2.0 |
| **Arm NSSD** ([talk 2026](https://community.arm.com/cfs-file/__key/communityserver-blogs-components-weblogfiles/00-00-00-20-66/2026_2D00_mmg_2D00_liam_2D00_nssd.pdf)) | no weights found | "not in a position" to say | - |

**vk_oidn is the find.** It wants nearly the same guide images as RR (one more: how the depth changes), upscales up to three times, is open down to the weights, and is one day old. It is not the answer for speed: its network works at the size of the *output*, so rendering fewer pixels
does not make it cheaper, and it takes about twice as long as RR here. The makers call the models unfinished; nobody has compared it with RR. It is the best open teacher and starting point there is.

## 4. Open research with stated times

- **Intel's network of 2022** (denoises and enlarges, 2.6 million weights): 5.19 ms on an **RTX 3070** for 1280x720 to 2560x1440 [M] ([paper, 4.3](https://diglib.eg.org/handle/10.1145/3543870)); on an RTX 3080 about 3.3 to 3.9 [I], a sixth less than RR.
  A paper of 2026 measured both at equal samples: RR 22.9 dB, this one 21.9 ([Bálint and others](https://arxiv.org/abs/2602.08642), table 1). Its own method beats RR by 2.5 dB, but with a network of 15 million weights and no time given.
- **A distilled network, AAAI 2025**: 10 ms at 1920x1080 on an **RTX 4090** [M]; the paper names 3 to 5 ms for one with shared kernels and 30 for NPPD ([paper](https://saltfishmx.github.io/RAKD_website/)).
- **denox, KIT, 2026**: turns a trained network into Vulkan shaders. **RTX 3080 Ti**: Intel's older small network 1.93 ms at 1280x720, 4.71 at 1920x1080 [M] ([paper, table 2](https://publikationen.bibliothek.kit.edu/1000195383/185641879)). That one knows no past, so films would flicker. denox does not do kernel-predicting networks yet.

So no open network is both as good as RR and as fast on Ampere. What a **network of our own** would have to be [I]: vk_oidn's kind at render size is a quarter of the work, 1.4 to 1.7 ms on our card, and with K behind it 2.1 to 2.5, little gain. Half of that network again, 0.5 to 0.8 ms,
gives C in the table. Arm's way, where the network only sets the numbers we set by hand, is the right shape for so small a one. Our advantage is endless truth from our own scenes.

## 5. Calmer input, so that a cheap filter is enough?

**No, by our own numbers.** Eight paths instead of one lower the crawling of our filter from 0.79 to 0.47 [O]. If what an eye sees falls alike, 28.6 becomes about 17 [I], still above the limit, for several times the cost of the paths.
- **Reservoirs**: measured and dropped here [O]. The author of Bevy's path tracer, on an RTX 3080, reports in September 2026 that RR 4.5 often does not need them, and that their repeated samples disturb it ([post](https://jms55.github.io/posts/2026-09-18-solari-bevy-0-20)).
- **A store of light in the scene**: shortens paths; that is its worth, not the filter. One new idea: NVIDIA's NRD sample lets a bounce read *last frame's finished picture* where the point was on the screen, and asks the store only otherwise
  ([NRD-Sample](https://github.com/NVIDIA-RTX/NRD-Sample)). This saves rays and noise with any denoiser. Beware of light that feeds itself.
- **Noise shaped for the filter** ([FAST, EA 2024](https://www.ea.com/seed/news/spatio-temporal-sampling), [code](https://github.com/electronicarts/fastnoise), BSD): free at run time, helps a filter written by hand. RR and AMD's network both ask for plain white noise. Only for A or B.

## 6. Splitting the light

**It saves nothing with RR.** Its time follows the number of pixels, not what is in them: 0.8 ms + 3.6 ms per million going in [O]. Sun and sky filtered apart come on top. Splitting pays only with NRD, where the sun alone costs about 0.1 ms at 960x540 [I],
and there the whole filter is so small already that half-size diffuse light would save perhaps 0.2 ms and blur joints.

## What I would do, in this order

1. **Film three clips, an evening, almost no code**, passage and lane, `quality=3`: noisy light into M; noisy light into L; our filter into K (names a preset, a few lines). Judge with `films.py`, RR at `quality=3` beside them (its 11.5 is from more pixels). One that reads no more than RR goes into a blind test.
2. **Only if our filter with K falls below about 16**, so that a better filter could close the rest: try NRD without integrating it. If not, stop here. Their NRD sample builds on Linux, runs on Vulkan and has NRD, Super Resolution and RR in one program; for a fair comparison it says to use SH mode. Time and film all on the RTX 3080 before writing a line for NRD.
3. **Run vk_oidn's test program once** for its true time on Ampere. It tells what a network of our own may cost, and whether that road is open. (Its makers report lost devices with one shader variant they no longer use: one run at a time, read the log.)
4. Otherwise keep RR and make it cheaper through the pixels that go in, which the other reports treat.

## How the numbers for the RTX 3080 were made [I]

- **RR and DLSS**: NVIDIA's RTX 3080 Ti times 1.0 to 1.18. The upper end is our 2.75 ms against their 2.34; Bevy's measurement points to the lower end.
- **NRD**: RTX 4080 times 1.4 to 1.55, the lead of that card in games (1.40 at 2560x1440, 1.51 at 3840x2160 at [Tom's Hardware](https://www.tomshardware.com/reviews/nvidia-geforce-rtx-4080-review/4), up to 1.57 elsewhere), scaled by pixels. Small pictures fill a card badly, so expect rather more. B includes 0.1 to 0.35 ms for packing and putting the light back.
- **vk_oidn**: the same older Intel network takes 5.8 and 8.6 ms on the RTX PRO 4500 (vk_oidn's table) and 7.0 and 10.0 on an RTX 3080 Ti (denox's table), so 1.17 to 1.20, times 1.0 to 1.18 as above.

Not reached: TechPowerUp, TechSpot and Windows Report refuse automatic readers; PCGH's charts of RR on an RTX 3090 Ti are pictures. Its text says RR 4.5 is dearer on RTX 30 than on newer cards, though mostly faster than the RR before it.
