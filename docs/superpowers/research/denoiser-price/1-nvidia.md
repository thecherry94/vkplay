# Ray Reconstruction (RR): what NVIDIA says it costs, and what is known about lowering that

2026-12-26. Public pages, and the guides in NVIDIA's repository. **[N]** NVIDIA states it, **[M]** measured by others, **[O]** measured by us earlier, **[I]** my inference. Nothing was run on the card for this.

## 1. The price in NVIDIA's own table

[RR Integration Guide](https://github.com/NVIDIA/DLSS/blob/main/doc/DLSS-RR%20Integration%20Guide.pdf) (August 2026, section 2.2, tables 1 to 4), performance mode, measured by NVIDIA without a renderer [N]:

| Output | 3080 Ti, F | 3080 Ti, D and E | 3070, F | 4070, F | Memory on RTX 30: F / D, E |
|---|---|---|---|---|---|
| 1920x1080 | 2.34 ms | 2.33 | 3.52 | 1.33 | 160 / 163 MB |
| 2560x1440 | 3.97 | 3.97 | 6.21 | 2.28 | 274 / 285 |
| 3840x2160 | 8.75 | 8.83 | 13.63 | 4.96 | 584 / 624 |

- **The RTX 3080 is not listed.** By [cores and clock](https://www.nvidia.com/en-us/geforce/graphics-cards/30-series/rtx-3080-3080ti/) it is 1.15 times slower than the 3080 Ti: **2.7 ms at 1080p, 4.6 at 1440p** [I]. We measure 2.6 to 2.8 [O]. So our integration loses nothing; there is no hidden mistake to repair.
- **No cheaper preset in today's SDK.** On RTX 30, D, E and F cost the same. On RTX 40, D and E are about 10 % cheaper, but leave twice as much of the old mirror image (our notes).
- **The time follows the pixels that go in.** Our four measurements (book, "A straight line") [O] fit 0.8 ms + 3.6 ms per million *rendered* pixels at 1080p output. With NVIDIA's three output sizes this becomes, for the RTX 3080 [I]:
  **ms = 0.23 + 0.28 x million output pixels + 3.6 x million rendered pixels.** A larger output is cheap, a larger input is not.

## 2. The models

| | Released | Cost on RTX 30 |
|---|---|---|
| CNN (presets A to C) | 2023; last in SDK 310.3.0, June 2025 | not in the guides I could read; about a third of today's [I], see 4b |
| Transformer 1 (D, E) | January and April 2025 | table above |
| Transformer 2 (F, "RR2") | [SDK 310.9.1](https://github.com/NVIDIA/DLSS/releases), September 2026 | the same |

- **FP8 is the reason, for all transformers.** NVIDIA: the RR transformer has four times the computations of the CNN, runs in FP8, and was built for the tensor cores of RTX 40 and 50 ([DLSS 4 research page](https://research.nvidia.com/labs/adlr/DLSS4)) [N]. PC Games Hardware says the same of F: [no gain from FP8 before RTX 40](https://www.pcgameshardware.de/Nvidia-Geforce-Grafikkarte-255598/News/DLSS-Ray-Reconstruction-auf-RTX-2000-und-RTX-3000-1552109/). Older cards run it in FP16.
- **But F is not worse than D there**, unlike the newer Super Resolution models. NVIDIA claims [35 % more compute, 20 % more parameters, similar speed](https://kitguru.net/components/graphic-cards/dominic-moass/nvidia-dlss-4-5-ray-reconstruction-analysis-a-welcome-iq-boost/) [N]; KitGuru (3090, 2080 Ti) and PC Games Hardware (3090 Ti, 2080 Ti) found F slightly *faster* than its predecessor [M].
- **Ampere has something unused.** Its tensor cores do INT8 twice as fast as FP16 (238 against 119 on the RTX 3080), and twice that again with half the weights zero ([GA102 whitepaper](https://images.nvidia.com/aem-dam/en-zz/Solutions/geforce/ampere/pdf/NVIDIA-ampere-GA102-GPU-Architecture-Whitepaper-V1.pdf), p 14, 25) [N].

## 3. INT8 on RTX 30: done by a hobbyist, not by NVIDIA

[dlssg_for_sm86](https://github.com/sdli1995/dlssg_for_sm86) 0.4.3 (3 December 2026) replaces RR's kernels with INT8 ones. RTX 3080 Ti, 4K, preset F: **16.6 ms to 12.3** ("Mixed", near the original by its account) **or 11.7** (smaller network) [M, by its author only; one user reports [flicker and green artefacts](https://wccftech.com/nvidia-geforce-rtx-20-30-gpus-get-a-new-lease-on-life-with-int8-dlss-mod-delivering-up-to-15-more-fps-smoother-ray-tracing/)]. The same factor would give us 1.9 to 2.0 instead of 2.7 ms [I].

**Not for us:** Windows and Direct3D 12 only, no Vulkan; unknown binaries, made from NVIDIA's kernels; the [SDK licence](https://github.com/NVIDIA/DLSS/blob/main/LICENSE.txt) forbids reverse engineering and derived works. Its worth is the proof: a network of *our own* for Ampere should be INT8, perhaps sparse.

## 4. What could lower the cost

**a) Fewer pixels in, same output.** From the formula, RTX 3080 (rows marked O are measured):

| Output | Rendered | RR | Saved |
|---|---|---|---|
| 1080p | 960x540 (today) | 2.7 ms O | |
| 1080p | 806x454 (0.42) | 2.1 | **0.55** |
| 1080p | 640x360 (ultra performance) | 1.65 O | 1.0 |
| 1440p | 1280x720 (performance) | 4.6 | |
| 1440p | 960x540 (0.375) | 3.1 | **1.45** |
| 1440p | 853x480 (ultra performance) | 2.7 | 1.8 |

Paths, guides and fog become cheaper as well. So 1440p from *the same 960x540 as today* costs about 0.45 ms more than 1080p does. Open: are sizes between the named modes allowed? The guide lists five fixed modes and says RR has no dynamic resolution (3.2, 3.3); Streamline says a change of size [starts the denoiser anew](https://github.com/NVIDIAGameWorks/Streamline/blob/main/docs/ProgrammingGuideDLSS_RR.md). But NVIDIA's own [Vulkan sample](https://github.com/nvpro-samples/vk_denoise_dlssrr) has sliders for the input size "in the range the chosen quality setting allows". Print the smallest and largest size that `NGX_DLSSD_GET_OPTIMAL_SETTINGS` returns; if they are equal, try to create the feature with the odd size all the same. A fixed odd size is enough for us.

**b) The old CNN model.** The SDK tags [310.1.0 to 310.3.0](https://github.com/NVIDIA/DLSS/tree/v310.3.0) still name presets A to C in the header and have a Linux library. KitGuru, Cyberpunk, 4K performance, RTX 3090: [35 frames a second with the CNN, 29 with the transformer](https://www.kitguru.net/components/graphic-cards/dominic-moass/nvidia-rtx-5090-review/27/) [M]. That is 5.9 ms more (4.9 to 6.9 with rounding), of about 8.5 for the transformer. Scaled to us: **about 0.8 ms (0.5 to 1.1) instead of 2.7 at 1080p, 1.4 instead of 4.6 at 1440p** [I, from one pair of rounded numbers]. The price is the picture: [boiling surfaces, ghosting, muddy textures](https://www.noobfeed.com/hardware/dlss4-ray-reconstruction-ray-traced-visuals-ai) [M], much like what the owner rejected in our own filter. NVIDIA has removed it since. Not verified: that A to C in those files still run the CNN, and with today's driver.

**c) What does not help**

- *RR to a small picture, then Super Resolution.* RR at 960x540 without enlarging: 2.2 ms [I]; Super Resolution K adds 0.65 on a 3080 Ti, about 0.75 on ours ([DLSS guide](https://github.com/NVIDIA/DLSS/blob/main/doc/DLSS_Programming_Guide_Release.pdf), 2.4) [N]. Together no less than 2.7, and the jitter is used up.
- *RR to 1080p, then a plain enlargement (NIS) to 1440p:* about 2.8 ms [I], only 0.3 less than RR from 540p straight to 1440p, which should be sharper.
- *Output subrects:* they say where the result goes in a larger image. The size stays fixed at creation, and memory may grow (DLSS guide 2.4, 3.17) [N]. Part of the picture would need a smaller instance with its own past, and seams.
- *A second queue:* NVIDIA says Ampere can run rays and compute side by side (whitepaper p 18) [N]. We measured 7 to 8 % of the frame at best [O]; already decided.
- *Optional inputs:* no published cost for guides. Alpha upscaling costs 15 to 25 % (DLSS guide 3.16, for Super Resolution) [N]; we do not use it.
- *Barriers, memory layout:* the guides name only extra copies and the engine's memory manager. I found no report of a mistake that doubles RR's time, and our number equals NVIDIA's.

## 5. What is announced

- **DLSS 5** (3D-guided neural rendering, September 2026): [RTX 50 only](https://nvidia.com/en-us/geforce/news/dlss-5-3d-guided-neural-rendering/), and an extra stage, not a cheaper denoiser [N].
- **RTX Kit 2026.3**: RTX Dynamic Illumination 3.1 [works with RR](https://developer.nvidia.com/blog/whats-new-for-game-developers-dlss-5-with-3d-guided-neural-rendering-nvidia-ace-updates-and-new-rtx-kit-capabilities); nothing about cost or older cards [N].
- I found no announcement of a lighter RR, or of an INT8 one, for RTX 20 or 30. Do not wait for it.

## 6. What to do, in this order

1. Ask NGX for the allowed sizes; measure 0.42 at 1080p and 0.375 at 1440p; then a blind test close up on a face, where 0.333 failed.
2. Half a day, throwaway: SDK 310.3.0 with presets A, B, C. Measure `upscale`, film the passage of the court. If it boils, close the matter.
3. If the network is still too dear: our own, INT8, for Ampere. Section 3 shows that the card has the room.

Not reached: TechPowerUp (its DLSS 4 review tested an RTX 3080), TechSpot and VideoCardz refuse automatic readers.
