# What the denoiser costs, and what we do about it

2026-12-26. Philipp: "Can you launch an agent swarm [...] on how we can possibly improve the denoising performance?" Five researchers read, one agent measures (branch `denoiser-cost`). This page is the conclusion; the reports beside it hold the sources.

**What is known now.** Ray Reconstruction takes 2.7 ms of a frame of 6 to 7 at 1920x1080 and 4.7 of 10 to 11 at 2560x1440, whatever the picture shows (RTX 3080, `quality=3`, measured). Its time follows the pixels that go in: about 4 ms for each million; a million more that come out cost 0.2 to 0.3. We lose
nothing by the way we call it: NVIDIA's own table, scaled to our card, says the same. All its presets cost the same on this card. It pays about double on Ampere, for a number format (FP8) that only newer cards calculate directly.

**In this order:**

| | gain at 2560x1440 | sure of the time | sure of the picture | |
|---|---|---|---|---|
| 1. 2560x1440 from 960x540 instead of 1280x720 | 3.7 ms in the dry lane, 4.4 in the town, 3.5 in the land; paths included | measured | yes: blind test, see below | **decided**: `render_lines=540` in `show` |
| 2. a window without the sky | 1.6 ms of 4.6 for 40 % less picture, 1.05 of 3.15 once 960x540 is rendered; open land only | measured | no seam at rest | **not built**, see below |
| 3. the network in every second frame, between them a cheap real frame of ours | about a third of the frame | calculated | flicker, puddles; only above 90 frames a second | a film first, after 1 |
| 4. a small network of our own that only sets the numbers of a filter written by hand | about 2 ms | one trial of two hours tells | one in three that Philipp sees no difference | after a solid base, as he said of all such experiments |

**Not:** another maker's denoiser (none looks as good on this card, AMD's does not run on it), a smaller picture enlarged afterwards (saves 0.13 ms), light taken out or a cache of light (the price does not depend on what is in the picture), a resolution that follows the frame time (NVIDIA's guide excludes it), invented
frames (smoother, but 7 to 8 ms later at 2560x1440 and fewer real ones; perhaps a switch some day), changed NVIDIA files (its licence forbids them).

**Decided on 2026-12-27.** Philipp saw one film on his phone: a face at 1.3 m, the lane at night, the land, all at 2560x1440 and cut out pixel for pixel, rendered from 1280x720, 960x540 and 853x480. The three stood above each other in an order that changed from clip to clip, with letters instead of names. "Other than that I couldn't notice any real
difference in the rendered video." *That* was a glint in an eye, strongest at 960x540, less at 1280x720, least at 853x480: it does not follow the number of pixels, and it is a fault of its own (light that a tiny curved mirror finds by chance).

Measured for it (RTX 3080, one run each):

- **Sizes between the modes.** The library names 1280x720 to 2560x1440 for "performance" and only 853x480 for "ultra performance". It takes 960x540 all the same, without a complaint. If a later version refuses, the next larger mode takes over.
- **Whole frames at 2560x1440**, in ms, before / after: lane 10.24 / 6.4, town 11.19 / 7.2, town by day 10.25 / 6.9, land 11.29 / 7.5, world 10.04 / 7.0. That is 132 to 157 a second.
- **Time**, 17 pairs of sizes, at most 0.25 ms off: 0.22 ms + 0.26 for each million pixels shown + 3.9 for each million rendered.
- **Older networks**, 1920x1080 / 2560x1440: D 2.56 / 4.46 ms, E 2.61 / 4.55, F 2.76 / 4.90. Not taken: D leaves twice as much of an old mirror image.
- **Without the sky**: the time falls with the area. But the part must keep its size (when it changed from frame to frame, the network gave up), and only rows with nothing but sky can go: 24 % of the picture on the walk through the land (0 to 43 %), 1 % in the hamlet, 0 in the town.
- **Super Resolution on the noisy light**: 1.28 ms at 1920x1080 (preset M), 1.59 (L). Blotches on every wall. Dropped.
- **Beside the reference**, four pictures of a shop in the lane, steps of 255: 6.99 from 1280x720, 7.59 from 960x540, 7.90 from 853x480, 12.10 for Super Resolution on noisy light.

1. [NVIDIA's own facts](1-nvidia.md) · 2. [other denoisers](2-others.md) · 3. [less often than once a frame](3-less-often.md) · 4. [less to do](4-less-to-do.md) · 5. [a network of our own](5-our-own.md)
