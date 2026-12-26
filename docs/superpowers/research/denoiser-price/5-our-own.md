# A small network of our own instead of Ray Reconstruction?

2026-12-26. Marks: **[M]** measured (by whom, on what), **[C]** claimed by the maker, **[K]** calculated here from published layer lists, **[I]** inferred. "RR" is NVIDIA's Ray Reconstruction.
Nothing was drawn or timed on our card for this; it was only asked what it supports.

## The answer

**Possible in time, open in quality.** About **1.1 to 1.5 ms** instead of 2.7 at 1920x1080, and 1.9 to 2.6 instead of about 4.6 at 2560x1440 [I]. But only for a network at least ten times smaller than Intel's
newest and two to four times smaller than any published one for this job. It must not paint; it may only set the numbers of a filter that we write by hand (section 4). A network that does the whole job, as RR does, will not be clearly faster on this card.

| from a quarter of the pixels, RTX 3080 | multiply-adds per shown pixel | 1920x1080 | 2560x1440 |
|---|--:|--:|--:|
| RR, today | not published | 2.7 ms [M, ours] | 4.6 [I] |
| Intel's OIDN 3 temporal, open, runs in Vulkan | 119,000 [K] | 6 to 8 [I] | 10 to 15 [I] |
| Intel's paper of 2022 (joint, INT8) | 23,000 [K] | about 2.1 [I] | about 3.7 [I] |
| **ours, sketch**: network sets the numbers, filter by hand | **5,000 to 12,000** | **1.1 to 1.5** [I] | **1.9 to 2.6** [I] |

## 1. How a network runs inside Vulkan on our card

Asked of the driver today (620.70.06, RTX 3080) [M]:
- `VK_KHR_cooperative_matrix`: compute shaders only. **FP16** blocks of 16x16x16, **INT8** of 16x16x32 (also 8 wide), and BF16. 48 KB of shared memory per group.
- `VK_NV_cooperative_matrix2` (blocks per workgroup), `VK_NV_cooperative_vector` and `VK_NV_cuda_kernel_launch` are there, too.
- **Not there:** FP8 matrices (`VK_EXT_shader_float8`), and all tensor or graph extensions. Those are Arm's ([VK_ARM_tensors](https://docs.vulkan.org/refpages/latest/refpages/source/VK_ARM_tensors.html), `VK_ARM_data_graph`); I found no version of Khronos' own.

**What the card can do.** Without tricks 119 TFLOPS in FP16 and 238 TOPS in INT8; the 238 and 476 one often reads assume that half of all weights are zero ([whitepaper](https://images.nvidia.com/aem-dam/en-zz/Solutions/geforce/ampere/pdf/NVIDIA-ampere-GA102-GPU-Architecture-Whitepaper-V1.pdf), RTX 3080 table) [C].

**What one gets.** Three sources that do not know each other lead to the same figure for us, **30 thousand million multiply-adds per millisecond**:
- *denox* (Karlsruhe, July 2026), a compiler from trained network to Vulkan shaders: Intel's older network at 1920x1080 in **7.01 ms on an RTX 3080 Ti**; TensorRT needs 11.29, ONNX Runtime 26.04 ([paper](https://publikationen.bibliothek.kit.edu/1000195383/185641879), table 2) [M]. That is 35.6 [K], for our card 31 [I]. **The small version of it reaches only 26**, for us 23: narrow layers wait for memory.
- *vk_oidn* (NVIDIA, 25 December 2026), cooperative matrices **in Slang**: 56 % of the measured FP16 peak of an RTX PRO 4500 ([its notes](https://github.com/nvpro-samples/vk_oidn/blob/main/docs/validation_and_performance.md)) [M]; by peak, 33 for us [I].
- *Intel 2022*, INT8 by TensorRT on an RTX 3070 ([paper](https://diglib.eg.org/handle/10.1145/3543870)) [M]; scaled, 31 [I].

INT8 doubles the peak but not the speed, because data movement is the limit; it halves the memory traffic. 40 may be reachable with vk_oidn's best kernel.

**Ampere's hidden advantage.** RR takes 1.76 times as long on a 3080 Ti as on a 4070 (NVIDIA's guide, table 3) [C]; denox's network is *faster* on the 3080 Ti (7.01 against 7.84) [M]. So RR pays about double on our card, for FP8, which it lacks. A network made for Ampere does not.

**What does not fit.**
- *Cooperative vectors*: for small networks per pixel, not for pictures. The same convolution took about 20 times as long as with matrices [M, vk_oidn]. Per pixel they work on Ampere ([RTX 3080 laptop](https://interplayoflight.wordpress.com/2026/02/21/adventures-in-neural-rendering-part-2-cooperative-vectors/): three layers of 64 in 1.39 ms) [M].
- *Cooperative matrix 2*: 25 to 30 % slower than the tuned plain kind [M, vk_oidn].
- *TensorRT, ONNX*: slower (above), a large dependency, and a second world to synchronise with.
- *Slang's own `neural` module*: small networks per pixel; a fast path for Vulkan is [a proposal](https://github.com/shader-slang/slang/pull/14879). No convolutions that I found.

## 2. Arithmetic

What fits, if the *whole* time goes to the network, at 30 (at 40):

| | 1920x1080 | 2560x1440 |
|---|--:|--:|
| 1.0 ms | 14,500 (19,000) per shown pixel | 8,100 (10,900) |
| 1.5 ms | 21,700 (29,000) | 12,200 (16,300) |

Moving the past, filtering and enlarging need another 0.45 to 0.65 ms at 1920x1080 [I]; our present filter and TAA took 1.5 together. What others use, per shown pixel:

| | multiply-adds | time |
|---|--:|---|
| OIDN 2, balanced / fast | 125,000 / 62,000 [K] | 7.0 / 4.7 ms, 3080 Ti, 1920x1080 [M] |
| **OIDN 3 temporal** (24 December 2026), denoises and enlarges, 1.8 million weights | 119,000 [K] | 4.81 ms, RTX PRO 4500, 960x540 to 1920x1080 [M] ([notes](https://github.com/nvpro-samples/vk_oidn/blob/main/docs/viewport_filter.md)) |
| Intel 2022, 2.7 million; [AMD 2025](https://gpuopen.com/download/I3D25_Joint_Denoising_Upscaling_Multi-branch_Multi-scale_Feature%20Network.pdf), 0.64 million | 23,000; 24,000 [K] | Intel: 5.19 ms, RTX 3070, 1280x720 to 2560x1440 [M] |
| FSR 4, upscaler only, [about 100,000 weights](https://woti.substack.com/p/understanding-fsr-4) | about 4,000 [I] | [0.35 ms](https://gpuopen.com/amd-fsr-upscaling/), RX 9070 XT, 1920x1080 [C] |
| Arm NSS, upscaler only | [10 thousand million operations](https://developer.arm.com/community/arm-community-blogs/b/mobile-graphics-and-gaming-blog/posts/how-arm-neural-super-sampling-works) a picture, so 2,400 to 4,800 [K] | goal 4 ms on a phone [C] |
| AMD Ray Regeneration, denoiser only | not published | [0.99 ms](https://gpuopen.com/amd-fsr-rayregeneration/), RX 9070 XT, 960x540, four signals [C] |

Working on tiles only where it is needed: I found nobody who publishes gains for it, and a worst frame would cost the full price. Not a base for a plan.

## 3. Training

- **Amount.** AMD 2025: 9,700 frames from five scenes, three of them in two variants, truth with 8192 samples, runs of 30 frames. Saarland and Intel 2026: 65,000 frames, truth with 256 samples, five days on an H100 for a large network ([paper](https://arxiv.org/abs/2602.08642)). Sony: from four card-months to **under one card-week** with the network that no longer paints, mostly because less had to be learnt in 8 bits ([talk](https://advances.realtimerendering.com/s2026/content/siggraph2026_advances_dcraig_v1_0_publish.pdf)).
- **For us** [K]: 10,000 frames at 1920x1080 with 256 samples take 5 to 12 hours of our RTX 3080 (7 to 17 ms a sample), about 250 GB. One training run of the small network about 14 hours there [I]. Rented, an RTX 4090 at [0.34 to 0.89 dollars an hour](https://www.runpod.io/pricing) does it in about 6 hours, so 2 to 6 dollars a run, 60 to 180 for thirty.
  Training needs neither ray tracing nor Vulkan, so every rented card will do. Renting is Philipp's decision.
- **Calm is taught** by running 8 to 30 frames in a row and punishing *changes* that the truth does not have. OIDN 3's open [training code](https://github.com/RenderKit/oidn/tree/oidn3/training) has just what we need: a second term for slow, wide patches (our "swim"), weighted 16 times as much as the first; more weight where something has just come into view; the past never counted longer than the training clips; INT8 from the start.
- **What goes wrong.** *Flicker*, if trained on single pictures. *Trails*, if clips are too short or things lack motion vectors; Arm therefore throws in particles without them. *Wrong colours*, if the network paints in 8 bits: Sony's first version had fringes, the one that only sets weights has none.
  *Things never seen*: we have half a dozen places, so exposure, lamps and materials must be varied at random. A network that only sets weights cannot invent anything: at worst it is blurred, noisy or late.
- **The truth has no fog**, so fog, steam and rain must come after the network.

## 4. The cheaper kind: a hand-written filter, a network at the controls

This is where the field went in 2026. Sony replaced a painting network by one that gives blend weights: calmer, sharper, *less* time. Arm does the same for denoising ([talk](https://community.arm.com/cfs-file/__key/communityserver-blogs-components-weblogfiles/00-00-00-20-66/2026_2D00_mmg_2D00_liam_2D00_nssd.pdf), pages 18 to 43; no time published). For us:

1. **In:** noisy light, guides, the past moved along, a mark where something has just come into view, four numbers the network leaves for itself. All at 960x540, taken in 2x2 blocks, so that the network works at 480x270 and below.
2. **Network:** three sizes, 32 to 64 channels, INT8. 10 to 25 thousand million multiply-adds a frame: **0.35 to 0.85 ms** at 1920x1080, 0.6 to 1.5 at 2560x1440 [K, at 30; a third more if narrow layers wait for memory as in denox].
3. **Out, about 12 to 16 numbers per rendered pixel:** how far to trust the past; an elliptical blur in three numbers (Sony) instead of nine weights; which size of a blurred picture pyramid to read, and where (Arm: one texture read per pixel).
4. **Order:** first gather at *output* size, then filter. Ours does it the other way round and averages the jitter away.

**Quality.** Unknown, and the main risk. A warning: Intel's 2022 network, trained anew, scored clearly below RR (21.9 against 22.9 dB; 28.9 against 45.0 in a measure for films; Saarland, table 1) [M]. And ours is smaller.
A hope from the same paper: the same network with the same number of rays, but input at *full* size, scored **above** RR (24.2 dB, 49.5; table 7) [M], though on the kind of scenes it was trained with. That network is too slow for us at full size, but full-size guides alone brought about half of it for a larger one (table 5), and our G-buffer costs 0.2 ms.
We would also train on our own scenes, which RR never saw. My guess: one in three that Philipp cannot tell it from RR.

## 5. Licences (read, not checked by a lawyer; patents not searched)

- **Build on:** [OIDN 3](https://github.com/RenderKit/oidn/tree/oidn3) (code, training, weights) and [vk_oidn](https://github.com/nvpro-samples/vk_oidn), all Apache 2.0. Arm's [NSS](https://huggingface.co/Arm/neural-super-sampling): code Apache 2.0, weights under Arm's own terms.
- **Use as a tool only:** [denox](https://github.com/kistenklaus/denox) is GPLv3 and cannot do this kind of network yet.
- **Leave alone:** the FSR 4 source that slipped out in 2025; OpenRR, which runs NVIDIA's weights. The [DLSS licence](https://github.com/NVIDIA/DLSS/blob/main/LICENSE.txt) forbids reverse engineering and derived works. I found no word in it on training with RR's pictures; we need not ask, we have the truth.

## 6. Work, and the smallest experiment

**Work, if it goes on:** kernels from vk_oidn's, the filter, and an export of noisy frames, guides and truth: a few days with tests and film judging. Then ten to thirty training runs, which set the calendar: **two to four weeks of our card at night**, or under a week on rented ones. RR stays the standard until a blind test says otherwise.

**One day, three gates, cheapest first:**
1. **Price (about two hours, mostly building and runs).** Build vk_oidn beside the project; run its peak test (without the FP8 part) and its film test at 960x540 to 1920x1080. Then give it a *smaller* network filled with random numbers: time does not depend on the values, and its loader takes 32, 64, 96 or 128 channels (only the first layer is fixed).
   **Go on if the sketch of section 4 takes at most 0.7 ms at 1920x1080. Stop above 1.0.**
2. **Picture (the rest of the day).** One clip of the court with noisy light and guides written out (motion needs a third number, the change of depth), through OIDN 3 in vk_oidn, beside RR and the truth, judged with `films.py`. Shows what the best open network does with our noise, whatever it costs.
3. **Best case (the night after).** Train the small network with OIDN 3's code on *this one clip* and show it the same clip. It can hardly do better on anything else. **If `seen` stays above 15 there, the idea is dead** (Philipp accepted 11.5 and saw 15.8 blink; measure RR on the same clip and size). At 12 or below, go on.

**Safety:** vk_oidn's makers lost the device with one shader variant (groups of 384, no longer used) and saw a stall of up to 2 s some seconds after the start, both on driver 621.14. So only through `card.py`, one short run at a time, the driver's log read afterwards.

## What I am unsure of

- All times for our card are scaled from others. Two ways of scaling OIDN 3 differ: 6 ms (from what the older network took on both cards) and 8 (from the peaks). Gate 1 settles it.
- The multiply-adds are counted from layer lists. Check: my count for OIDN 2 gives 520 GFLOP, AMD's paper says 524. FSR 4's is a rough guess, since its blocks are only named.
- `seen` 11.5 was measured with RR at 44 % of the pixels, not at today's quarter.
