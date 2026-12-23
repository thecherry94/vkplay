# Which light reuse to build first, and how
Date: 2026-12-22. Research only: nothing here was built or run on our GPU.

Marks: **[V]** verified: read in the source named by its number (list at the end). **[M]** measured earlier in this project. **[C]** calculated here.
**[E]** estimate for our GPU. **[I]** my inference or advice. Values from NVIDIA SDK code are facts about it; we copy no code and write from the papers.

## 0. Not now (2026-12-22, evening)
Stage A1 and A2 are built (book: 05-real-time/06-choosing-lamps.md). Stage B is **not**, on purpose: before starting we measured what perfect light would
bring, with the renderer on the CPU, our denoiser and a moving camera. 8 lamp samples per pixel instead of 1 change nothing (swim 2.56 to 2.54 in the
passage, 2.74 to 2.73 in the night lane). 8 bounce paths take off 15 and 2 %, 32 of everything 24 % in the passage. Reservoirs cannot be better than
that, and cost about 1 ms.

**Corrected on 2026-12-23** (book, 05-real-time/06): that was judged by swim against a truth, which mostly counts what sticks to the wall. As noise alone, seen by an eye that
follows the wall, 8 lamps still bring nothing, but 8 bounce paths take off 20 % in the passage, and 43 % once the sun's soft edge is calm too. So bounced light would be worth
it for our own filter; with Ray Reconstruction a viewer sees no crawling any more.

Look at this plan again when one of these is true:
- lamps move, switch or are thousands of small bright ones, so that eight candidates from the table no longer find the right one;
- paths get more bounces, or a scene is lit mostly by bounced light;
- Ray Reconstruction gains more from calmer light than our filter. **Not measured**; it needs the GPU;
- the filter's own faults (contours, thin things, curved metal) are repaired, and noise is what is left.
How to measure: `realtime_on_cpu ... --paths N`, first the ceiling, then the plan.

## 1. Recommendation
1. **First, better single paths, no reuse between pixels.** Choose emissive triangles on purpose (today a path hits them only by chance), and end paths
   early in a world-space radiance cache. Every ReSTIR needs the first; the second should pay for itself.
2. **Then one reservoir per pixel for direct and indirect light together,** with ReSTIR PT's weights but only its simplest shift: reconnect to the second
   surface. That is ReSTIR GI, with lights in the same reservoir. Reuse from the last frame and from **one** neighbour. The sun stays outside, with its own
   ray.
3. **A gate decides whether it stays on with Ray Reconstruction (RR).** Judge the pictures *after* RR, at equal time.

Why this order [I], from this evidence:
- NVIDIA's path tracing sample, aimed at "low-power laptop GPUs up to high-end", uses guided light sampling and the SHaRC cache. It keeps ReSTIR DI and GI
  only as a fallback for when RR is *not* available, and switches them off with RR [V 1].
- Against that: Capcom ships ReSTIR GI *with* RR, because very noisy input made RR ghost. They left out ReSTIR DI because of its cost [V 2]. RTXDI 3.2 also
  supports RR, with extra steps against correlation [V 3]. So the experts disagree, and only our own gate can answer it.
- ReSTIR PT's authors: quality "is bounded by the effectiveness of initial sampling" [V 4].
- Merging direct and indirect light into one reservoir cut their direct-light pass from 5.24 to 1.00 ms and *improved* the picture [V 4]. So no separate
  ReSTIR DI.
- Full ReSTIR PT is too dear: about 33 ms on our GPU at 1280x720 [E], see section 4. Section 7 lists what else we leave out, and why.

## 2. Stage A: better paths
### A1. A light list
One entry per emissive triangle: three corners, emission (average of its texture), area, instance, flags. Light number = position in the list. Keep a table
triangle -> light, and between frames old number -> new number.
- Alias table over `power = area * luminance(emission)`. Chance of light *l*: `P(l) = power(l) / sum`.
- Uniform point on the triangle. Density in solid angle: `p_light = P(l) / area * distance^2 / cos_light`.
- **MIS with the bounce ray is required.** Today a bounce that hits a light counts fully (read in our shader). Once lights are also chosen on purpose, both
  ways need weights, or light counts twice: `m_light = p_light / (p_light + p_bounce)`, `m_bounce = p_bounce / (p_light + p_bounce)`. The bounce needs the
  light's number to compute `p_light`; hence the table triangle -> light.
- The sky joins as one more light: choose it with a fixed chance (say 1/4), then use our existing alias table.
### A2. Several candidates, one shadow ray (RIS)
For candidates `i = 1..N`: `w_i = (1/N) * p_hat(x_i) / p_light(x_i)`, with `p_hat = luminance(brdf * cos * emission)` without visibility. Keep one, chosen
in proportion to `w_i`; then `W = sum(w_i) / p_hat(chosen)`. Trace one shadow ray for it. The MIS weight above may still use the plain `p_light`: the
weights of both ways sum to one at every point, and that is all it takes [I].
- Published counts: 32 candidates at the first surface, then `32/k^2`, at least 1, at surface *k* [V 4]. RTXDI defaults to 8 [V 3]. Capcom: 32, with 2-3
  shadow rays at the first bounce and 1 later [V 2]. **Start with 8, then 1.**
- Random reads all over a large light list are slow. **Presample** each frame: 128 tiles of 1024 lights; each 8x8 pixel block picks one tile at random
  [V 4]. At 32 bytes a sample that is 4 MiB [C]. Capcom uses one set of 4096 points [V 2]. Building tiles took under 0.1 ms in the course's example [V 5].
  Below about 1000 lights, skip it [I].
- Tiles make neighbours share lights, a pattern RR may take for signal. Choose tiles anew per frame and block [I].

Later, with many lights: feed back which light was useful. RTXPT keeps a small list per 8x8 pixel tile, mixed with a global list weighted by last frame's
use [V 1]. This finds *near* lights, which power alone does not.
### A3. A radiance cache in world space
Our own, in the manner of SHaRC [V 6]:
- **Key:** cell position, cell size level (from the distance to the camera, in powers of two), rough normal direction. Hash it to a slot; search at most 8
  slots, a fixed bound.
- **Per cell:** key 8 bytes, this frame's sum 16, result 16 = 40 bytes. SHaRC's 2^22 cells take 160 MiB; 2^20 take 40 MiB [C]: start there and log how full
  it gets.
- **Update:** one path per 5x5 block (4 %) in SHaRC, per 4x4 (6 %) in RTXPT. At every surface of the path add the outgoing light to its cell, as integers
  with atomic adds.
- **Resolve:** mix with the older result, limit the number of frames, drop cells not touched for a while. RTXPT: 10 frames of history, dropped after 64
  [V 1].
- **Read:** normal paths stop at their second surface and read the cell. Not if the ray was shorter than a cell (leaks), nor after a smooth bounce whose
  cone is narrower than a cell.
- **Do not store emission in it.** The surface's own emission is counted by MIS above, never by the cache.
- SHaRC wants 64-bit atomics or a lock buffer [V 6]. Check that both GPUs offer them, or claim a slot with a 32-bit fingerprint [I]. The cache is
  **biased** (cell size, lag). It must be switchable.

## 3. Stage B: the reservoir
### B1. What a sample is
Pixel *q* sees surface `x1` (from the G-buffer). A sample is what `x1` receives from one second point `x2`:
- **ends there:** `x2` is a point on a light, or a direction to the sky; `L` = its emission;
- **goes on:** `x2` is a surface; `L` = light it *reflects* towards `x1`: its sun ray, light sample, cache or rest of the path. Its own emission is **not**
  included.

These are different samples even at the same `x2`. One flag tells them apart. Mixing them up counts lamps twice [I]. Contribution in solid angle at `x1`:
`F_q(x) = brdf(x1) * cos(x1) * L * V(x1, x2)`. Target: `p_hat = luminance(F)`.
### B2. Reservoir, 48 bytes (proposal [I])
| Bytes | Field |
|---|---|
| 12 | position of `x2`, or direction for the sky |
| 4 + 4 + 4 | geometric normal at `x2`, octahedral 2x16 bits; `W`, float; `L`, shared-exponent RGB |
| 4 | `M` 8 bits, age 8, flags 8 (valid, sky, ends there), spare 8 |
| 4 + 4 + 4 | instance, triangle, barycentrics 2x16: to rebuild `x2` when objects move |
| 4 + 4 | light number; random seed of the path: for retracing and for finding duplicates |

For comparison: RTXDI's GI reservoir has 32 bytes, its PT reservoir 64 [V 3]; the GI paper's 48 [V 7]. Without moving objects the first 28 bytes plus the
seed do: **start with 32**. At 1280x720, 48 bytes are 42 MiB per buffer; we need two for history and one for the frame, 127 MiB [C]. History alternates per
frame, not per frame slot. Store in 16x16 blocks so that neighbours are close in memory (RTXDI does so [V 3]).
### B3. Moving a sample to another pixel
Reconnect: keep `x2`, replace `x1`. From source *a* to destination *b*, with `cos2` the angle at `x2`:

    J(a->b) = (cos2_b / cos2_a) * (distance_a^2 / distance_b^2)          for the sky: J = 1

For a point on a light the same formula holds, because we measure in solid angle at `x1`. The shift **fails** (weight 0) if a surface faces away, or if
either pixel is too smooth or too near to `x2`. The test must give the same answer in both directions, or the result is biased. Values: roughness at least
0.2 [V 4, 8]; distance at least 0.1 in the original [V 8], in scene units, so not to be copied. The newer rule compares the sample's footprint with the
pixel's [V 4]; add it later. Pixels with `x1` smoother than 0.2 use their fresh sample.
### B4. The steps of a frame
1. **Fresh sample.** Three candidates: (a) the light chosen by A2, with its shadow ray; (b) the bounce ray hit a light or the sky; (c) the bounce ray hit a
   surface and the path goes on. Weight `w = m * p_hat * W`, with `W = 1/pdf` for the bounce, and `m` from A1 for (a) and (b), 1 for (c). Keep one. `M =
   1`.
2. **Last frame.** Follow the motion vector and look there and at a few pixels around for a surface that fits (normal dot at least 0.6, relative depth
   within 0.1). RTXDI's PT tries 9 places, its GI 5 [V 3]. Randomise the place by a pixel or so: Capcom reads slightly offset to break correlation [V 2].
   Combine as below. `M_prev = min(cap, M_prev)`.
3. **One neighbour.** Pixels form pairs: if *q* chose *r*, then *r* chose *q*. The two shifts are computed once and serve both. This cut spatial reuse from
   6.99 to 4.11 ms [V 4]. The paper stores offsets in textures of 254, 230 and 210 pixels, moved and mirrored at random each frame, with a Gaussian spread
   of 16 pixels.
4. **Shade** with colours, not only the chosen sample: `colour = sum_i m_i * F_q(T(x_i)) * W_i * J_i`. This removes colour noise at no cost [V 4]. Add sun
   and own emission.

**Combining two reservoirs,** own *q* and other *r* (last frame or neighbour), with `T` the shift towards *q*:

    at any sample y seen from q:   pq = p_hat_q(y)     pr = p_hat_r(shift y to r) * J(q->r)
    m_q(y) = M_q * pq / (M_q * pq + M_r * pr)          m_r(y) = 1 - m_q(y)
    w_q = m_q(x_q)    * p_hat_q(x_q)    * W_q
    w_r = m_r(T(x_r)) * p_hat_q(T(x_r)) * W_r * J(r->q)
    choose y in proportion to w_q, w_r;   W = (w_q + w_r) / p_hat_q(y);   M = M_q + M_r

This is the balance heuristic with confidence. It is unbiased if each `p_hat` includes visibility. That costs two shadow rays per combination; a pair of
neighbours shares its two, so one per pixel. Together: **three short rays per pixel**. With more than one neighbour, use the course's pairwise weights
instead [V 5].

**History passed on:** store the result of step 2, not of step 3 [I]. Neighbours then do not hand copies to each other frame after frame. Try both.
### B5. Two modes
| | `correct` | `fast` |
|---|---|---|
| visibility in weights | always, own rays | reuse the known answer; trace the chosen sample only |
| extreme `J` | kept | drop outside 1/10 to 10, clamp to 1/3 to 3 (RTXDI's sample [V 3]) |
| cache, firefly filter, step B6 | off | on |
| old samples | static scene only | retraced, see below |

**Limits to start with:** cap 8 without RR, 20 with RR and B6 (RTXDI's PT defaults [V 3]); age 30; one neighbour. **Boiling filter:** in each 16x16 block,
drop a reservoir whose weight exceeds 41 times the mean of the non-zero ones (RTXDI's default strength [V 3], [C]).

**Old samples when lights or objects move.** The GI paper retraces stored samples every 6 frames and clears the reservoir if the light changed [V 7]. That
is a stutter in cost; retrace a random sixth of the pixels each frame instead [I]. Correct weights would need last frame's lights *and* acceleration
structure, else edges darken [V 3]. `dynamic-worlds.md` keeps only the current one: accept that bias in `fast`.
### B6. For Ray Reconstruction
RR expects noise that is independent from frame to frame; reused samples are not, and RR can take them for detail [V 3]. In order of effort:
1. Low cap, randomised history position, one neighbour from a new random pairing each frame.
2. **Duplicates:** count pixels in 17x17 that hold the same seed, `d = count / 288`; lower the cap to `lerp(cap, 1, d^0.1)` [V 4]. Biased: 3.25 % mean
   error in a hard scene. With cap 20, already 3 copies give 8 [C].
3. **Swap in fresh samples:** keep the fresh reservoir. The longer a sample has been held (age/40, smoothed), the more often shade the fresh one: chance
   `min(1, 1.6 * sqrt(age/40))` in RTXDI [V 3], so 25 % at age 1 and always from age 16 [C]. The smoothing matters: raw values darken the picture [V 3].
4. **Better neighbours,** a cheap extra: score 32 candidates by normal and distance. Correlation over time fell 22-49 % for 2-5 % more time, with one
   neighbour [V 9].

## 4. Cost on our GPU
Scaling from an RTX 5880 Ada: 4.8 by peak TFLOPS, 4.6 by cores, 3.75 by bandwidth; I use 4.8. From an RTX 3090: 2.5. 1280x720 has 0.444 of the pixels of
1080p [C]. Laptop power limits can make it worse.

| Published at 1080p | There | Ours at 1280x720 [E] |
|---|---|---|
| ReSTIR PT Enhanced, everything (5880 Ada) [V 4] | 15.53 ms | 33 ms |
| its two reuse passes alone | 6.93 ms | 15 ms |
| ReSTIR GI reuse, 3 to 9 neighbours (3090) [V 7] | 4.6 ms | 5 ms |

**What we would build, at 1280x720:**

| Part | ms [E] | From |
|---|---|---|
| light tiles and candidates | 0.2-0.5 | course: tiles under 0.1 ms |
| extra shadow ray per surface for lights | 0.3-0.6 each | our 0.45 ms for one coherent sun ray at 1080p [M] |
| cache: update and resolve | 0.4-1.0 | 4-6 % of the paths, whole ones, plus a pass over all cells |
| cache: paths end early | **-1.5 to -3** | -30 to -50 % in `cheaper-paths.md`; NVIDIA saw only -14 % on an RTX 5090 [V 10] |
| reservoirs: last frame, one neighbour, shading | 2-3.5 | three short rays, about 0.2 ms per full pass over a 48-byte buffer [C] |

**Budget for 16.7 ms:** G-buffer 0.5, paths 5.6-7 [M], RR about 2.7 [E], tone mapping 0.1: 9 to 10.3 ms. About 6 ms are left for lights, reuse, moving
objects and spikes. Stage B fits only if the cache pays back what lights cost. **Stop rule [I]:** more than 3.5 ms for reuse at 1280x720 after tuning means
it stays off by default.

## 5. Testing against the reference
**Must be unbiased:** A1, A2 and all of `correct` mode in a still scene: same mean as the reference path tracer.
- Reused frames depend on each other, so averaging one long run proves nothing. Run many **independent** sequences (own seeds, say 16 frames each), take
  the last frame of each, average, and compare per 32x32 tile with a Welch t-test. `src/base/reference/compare.h` already works with standard errors.
- **`L` seen from another `x1`** is only right if `x2` reflects the same in all directions. The GI paper assumes that [V 7]. So test with a switch that
  makes every surface after the first diffuse, in the reference too: then equality must hold. Without the switch, the difference is the price of the
  assumption: measure and state it.
- Test in this order, each against the reference [V 5]: fresh sample only; plus neighbour; plus history with a still camera; plus motion. One path length
  at a time (`bounces=1`, 2, 3).
- An exact case: an emissive rectangle over a diffuse floor has a formula. Furnace: still white with reuse on.
- `M` cap 0 and no neighbour must give the fresh sample's picture, bit for bit.
- **Deliberately biased; record the difference in light and as an image:** cache, diffuse `x2`, clamped `J`, dropped fireflies, duplicate cap, swapped
  samples, skipped visibility rays, retracing only a sixth, moving scenes.
- **Mistakes the tests must catch** (free numbers, next to the others): `J` left out; `J` upside down; `M` not capped (still equal in mean, but slow to
  follow a moving light: needs its own test); MIS weight missing, so lamps count twice; neighbour's `pr` replaced by `pq`; visibility left out of the
  weights (dark or bright edges); history read by frame slot instead of frame. All of these give wrong *colours*, never wrong addresses. **Range checks**
  of instance, triangle and light numbers from history are tested on the CPU only.
- **The gate for RR:** the same camera path, equal GPU time, with and without reservoirs (the version without spends the time on a second path or more
  pixels). After RR compare: error against the reference, flicker between frames, lag behind a switched lamp, and look at the pictures. Do the same with
  our own TAA.

## 6. Order of work
| # | Step | Visible gain | Done when |
|---|---|---|---|
| 1 | Light list, alias table, one light sample, MIS | lamps light the room at once instead of sparkling | equals the reference; variance x time falls in a lamp scene |
| 2 | 8 candidates, one ray; tiles if the list is long | less noise with many lamps | same mean; gain in both scenes |
| 3 | Radiance cache | faster frames, more bounces | time falls by at least the update; bias stated |
| 4 | Paths start at the G-buffer; fresh reservoir, stored and shaded | none; base for the rest | same picture as step 3's paths |
| 5 | One paired neighbour, `correct` | up to about half the variance [I] | equals the reference |
| 6 | History, still camera, then moving | the large gain: calm indirect light | equals the reference; no ghost after a cut |
| 7 | `fast` mode | time | each shortcut measured alone |
| 8 | With RR: B6, then the gate | cleaner detail, or a clear no | decision written down |
| 9 | Moving objects and lamps: rebuild `x2`, renumber lights, retrace | light follows moving things | lag in frames, measured |
| 10 | Only if needed: feedback light choice, better neighbours, footprint rule, hybrid shift | glossy surfaces, many near lights | own measurement |

Steps 1 to 3 are useful even if the gate says no. For non-NVIDIA GPUs, where RR is missing, steps 5 to 7 are probably worth it in any case, as in RTXPT
[I]. New scene needed: a room lit only by several small lamps.

## 7. Pitfalls and rejected choices
- **Only history, no neighbour,** gives blotches that hardly change; one neighbour breaks them up. **Boiling** comes from few or noisy fresh samples:
  repair those first [V 3].
- **Fresh random numbers:** seed by pixel, frame *and* pass. A reused seed ties the choice to the sample.
- **Jitter:** with sub-pixel detail (leaves), history often finds another surface. Area ReSTIR solves this, but took 14.0 ms against 9.5 on an RTX 4090
  [V 11]. Count failed pixels first.
- **Disocclusion:** no history there, so noise. More neighbours only there (RTXDI: 2 to 8 [V 3]) is the cheap answer.
- **A bright sky indoors** wastes candidates: nearly all are blocked. Capcom leaves it out of RIS indoors [V 2]. Ours: lower its chance by feedback, never
  to zero.
- **Roulette** only in the fresh path, never when shifting; there it cut the first stage from 12.56 to 5.21 ms [V 4].
- **GPU safety:** all loops have fixed limits; numbers from history are checked before use; clear reservoirs on resize, scene change and cut; the dispatch
  limits (`path_bands`) count the extra rays too.

| Not chosen | Why |
|---|---|
| Reservoir splatting; several layers | about 19-103 ms on an RTX 4090 [V 12]; layers raise memory from 380 to 428-731 MB [V 13] |
| Conditional resampling | 74 ms with 8 prefixes; less correlation, far too dear [V 14] |
| Gradient-domain ReSTIR | about 30 ms on an RTX 5090 [V 15] |
| ReSTCV (stores mixed colour per reservoir) | overhead called negligible, less colour noise; **look again after step 8** [V 16] |
| ReGIR (light reservoirs in a world grid) | 1.5 ms on an RTX 3090 [V 17]; for later surfaces with many lights; the cache covers part of that |
| Light tree | must follow moving lights; candidates plus feedback first [I] |
| Hybrid shift with replay | dear (section 4); only if errors on glossy surfaces dominate later [I] |

**Open:** all costs on our GPU; whether RR gains from reservoirs; whether 2^20 cells suffice; 64-bit atomics on Intel.

## Sources
PDFs and code were searched and read in the parts used, not line by line. "RTX licence" = NVIDIA RTX SDKs licence: do not copy.
"Falcor" = NVIDIA's BSD-like licence of Falcor. Not reached: Greenberg (EA SEED), ORCA, a radiance cache without history, SIGGRAPH 2026.
1. [RTXPT 1.9](https://github.com/NVIDIA-RTX/RTXPT), commit 303b408: `Docs/Design.md`, settings. RTX licence
2. Capcom, [path tracing in RE ENGINE](https://docswell.com/s/CAPCOM_RandD/5DM2NL-gdc2026-implementing-real-time-path-tracing-in-re-engine), GDC 2026, slides
3. [RTXDI 3.2](https://github.com/NVIDIA-RTX/RTXDI), commit fdbd9b3, with RTXDI-Library b67f61c: `Doc/`, default settings. RTX licence
4. Lin, Kettunen, Wyman, [ReSTIR PT Enhanced](https://research.nvidia.com/labs/rtr/publication/lin2026restirptenhanced/lin2026restirptenhanced.pdf), 2026. Paper CC BY 4.0. Public code: in RTXDI
5. Wyman et al., [A Gentle Introduction to ReSTIR](https://intro-to-restir.cwyman.org/), course notes, 2023
6. [SHaRC 1.8.3](https://github.com/NVIDIA-RTX/SHARC), commit 4e21b58: guide and code. RTX licence
7. Ouyang et al., [ReSTIR GI](https://d1qx31qr3h6wln.cloudfront.net/publications/ReSTIR%20GI.pdf), 2021
8. Lin et al., Generalized Resampled Importance Sampling (the original ReSTIR PT), 2022: [code](https://github.com/DQLin/ReSTIR_PT). Falcor
9. Junkins et al., compatibility-guided neighbours, 2026, [doi](https://doi.org/10.1145/3820024). CC BY 4.0
10. NVIDIA, [path tracing performance whitepaper](https://github.com/NVIDIA-RTX/Whitepapers), June 2026: 4.30 to 3.69 ms at 1080p
11. Zhang et al., Area ReSTIR, 2024
12. Liu et al., Reservoir Splatting, 2025: [code](https://github.com/Jebbly/Reservoir-Splatting). Falcor
13. Hong et al., multi-layer reservoir splatting, 2026, [doi](https://doi.org/10.1145/3799902.3811232)
14. Kettunen et al., Conditional Resampled Importance Sampling and ReSTIR, 2023
15. Wang et al., gradient-domain ReSTIR, Eurographics 2026
16. Shi et al., [ReSTCV](https://hercier.github.io/restcv/), 2026: [code](https://github.com/Hercier/ReSTCV). Falcor
17. Boksansky et al., [ReGIR](https://cwyman.org/papers/rtg2-manyLightReGIR.pdf), Ray Tracing Gems II, 2021
