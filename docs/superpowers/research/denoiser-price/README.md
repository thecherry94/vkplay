# What the denoiser costs, and what we do about it

2026-12-26. Philipp: "Can you launch an agent swarm [...] on how we can possibly improve the denoising performance?" Five researchers read, one agent measures (branch `denoiser-cost`). This page is the conclusion; the reports beside it hold the sources.

**What is known now.** Ray Reconstruction takes 2.7 ms of a frame of 6 to 7 at 1920x1080 and 4.7 of 10 to 11 at 2560x1440, whatever the picture shows (RTX 3080, `quality=3`, measured). Its time follows the pixels that go in: about 4 ms for each million; a million more that come out cost 0.2 to 0.3. We lose
nothing by the way we call it: NVIDIA's own table, scaled to our card, says the same. All its presets cost the same on this card. It pays about double on Ampere, for a number format (FP8) that only newer cards calculate directly.

**In this order:**

| | gain at 2560x1440 | sure of the time | sure of the picture | |
|---|---|---|---|---|
| 1. 2560x1440 from 960x540 instead of 1280x720 | about 3 to 4 ms, paths included | yes | open: faces, twigs, writing | under way |
| 2. a window without the sky | 1 to 1.7 ms, open land only | fairly | border, memory when it moves | under way, one trial |
| 3. the network in every second frame, between them a cheap real frame of ours | about a third of the frame | calculated | flicker, puddles; only above 90 frames a second | a film first, after 1 |
| 4. a small network of our own that only sets the numbers of a filter written by hand | about 2 ms | one trial of two hours tells | one in three that Philipp sees no difference | after a solid base, as he said of all such experiments |

**Not:** another maker's denoiser (none looks as good on this card, AMD's does not run on it), a smaller picture enlarged afterwards (saves 0.13 ms), light taken out or a cache of light (the price does not depend on what is in the picture), a resolution that follows the frame time (NVIDIA's guide excludes it), invented
frames (smoother, but 7 to 8 ms later at 2560x1440 and fewer real ones; perhaps a switch some day), changed NVIDIA files (its licence forbids them).

1. [NVIDIA's own facts](1-nvidia.md) · 2. [other denoisers](2-others.md) · 3. [less often than once a frame](3-less-often.md) · 4. [less to do](4-less-to-do.md) · 5. [a network of our own](5-our-own.md)
