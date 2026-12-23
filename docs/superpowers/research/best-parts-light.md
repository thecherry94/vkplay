# Calm, sharp and timely light: which parts of other path tracers to take
Date: 2026-12-23. Status: research. Nothing here was built or run; the code was read.

Facts carry their link. **[O]** seen in our own code or notes, **[C]** calculated here, **[I]** my conclusion, **[2nd]** read through a summary of
the page, not in the original. Copies of the projects lie in the git-ignored `build/research/light/`. RR is NVIDIA's Ray Reconstruction.

| Part | Where from | What it repairs or brings | Cost, card, source | Effort | How sure |
|---|---|---|---|---|---|
| 1. RR gets the guides of what the mirror shows, mixed with the puddle's | idea: [RTXPT](https://github.com/NVIDIA-RTX/RTXPT), `DenoisingGuidesBaker.hlsl` (NVIDIA's terms); code for pure mirrors: [Bevy Solari](https://github.com/bevyengine/bevy), `resolve_dlss_rr_textures.wesl` (MIT/Apache) | mirror images of moving things trail (35 %) | the mirror ray is traced already; reading its surface is new, not published | small to medium | metal: high; puddles: medium |
| 2. The *other* mask of RR: forget here | [RTX Remix](https://github.com/NVIDIAGameWorks/dxvk-remix), `geometry_resolver.slangh`, `rtx_ray_reconstruction.cpp` (MIT) | the same; also places just uncovered | none published; one image more | very small | that it is read: high; picture: medium |
| 3. Cached light divided by a number that does not depend on the view | RTXPT, `PathTracerSHaRC.hlsli` (NVIDIA's terms: idea only) | our cache is 1 % too bright in Sponza, 14 % in the worst tile | none | very small | high |
| 4. The denoiser carries the light's direction, and the full normal is applied afterwards | idea: [NRD](https://github.com/NVIDIA-RTX/NRD) (NVIDIA's terms), [Q2RTX](https://github.com/NVIDIA/Q2RTX) (GPL); maths: [BakingLab](https://github.com/TheRealMJP/BakingLab), `SG.hlsl` (MIT) | dark joints between bricks, with our denoiser | NRD: 2.55 -> 3.40 ms, **RTX 4080**, 2560x1440 ([README](https://github.com/NVIDIA-RTX/NRD/blob/master/README.md)) | medium | medium to high |
| 5. ORCA: few long paths, all others look up their light at the first hit | [talk by EA SEED, 2026](https://advances.realtimerendering.com/s2026/content/ORCA%20Siggraph%20r3.4_%20Advances.pptx); no code | up to half of the path time; long paths give back the lost 2 to 4 %; no memory, so nothing lags | F1, **PS5 Pro**, 1080p: 38.4 -> 7.4 ms; **Xbox Series X**, 1536x864: 14.2 -> 5.0 ms | large | time: medium; calm: open |
| 6. More paths where there is no past | [Call of Duty talk, 2026](https://advances.realtimerendering.com/s2026/index.html); code: Remix, `pass/sparse_rendering/` (MIT) | noise where something was uncovered or the light has changed | no times published | medium | medium |
| 7. Short memory where one lamp gives nearly all light | [MegaLights talk, 2025](https://www.advances.realtimerendering.com/s2025/content/MegaLights_Stochastic_Direct_Lighting_2025.pdf); no code | light of moving lamps lags | whole denoiser 0.96 ms, **PS5**, 1080p | small | medium |
| 8. Glints counted instead of drawn | [Deliot and Belcour 2023](https://arxiv.org/abs/2306.05051) (paper) | wet ground that sparkles | full screen 0.49 -> 0.8 to 1.6 ms, **RTX 2080**, 1080p | medium | low |

**Order [I]:** 2 (a trial of an hour, the image exists on a branch), 3 (one function, on the CPU), then 1, 4 and 7. 5 only after a trial on the CPU.

## The best parts

### 1. Ray Reconstruction is told what the mirror shows
Today RR gets albedo, normal, roughness and depth of the *puddle*, plus the distance of the mirrored thing [O]. So it cannot know that the picture in
the puddle has an edge, or that it has moved. We gave it motion vectors of the mirrored things, and only 35 -> 31 % was won [O].
The author of Solari reports the same: no visible gain from specular motion vectors alone, large gains from replacing the guides, among them
less ghosting when mirrored things moved ([blog](https://jms55.github.io/posts/2026-04-12-solari-bevy-0-19) [2nd]).
- **How, pure mirrors (Solari's code):** follow the mirrors to the first surface that is none. Write its albedo times the mirror's Fresnel share, its
  roughness, its normal mirrored back, depth `near / whole way`, and the motion of the virtual point for *both* kinds of motion vectors.
  Only for metal with at least 90 % mirrored light, and not where the mirror is so curved that the image jumps between neighbours.
- **How, puddles:** Solari's author found full replacement bad on smooth non-metals. RTXPT mixes instead: albedos, normal and roughness of
  all layers, each weighted by 0.2 x its share of the light + 0.01, the leading layer by 0.05 more, then divided by the sum. Depth and motion are never
  mixed; they come from the leading layer. Its `Docs/Design.md` says that mixed guides beat those of a single layer.
  NVIDIA's guide (3.4.1, 3.4.3) recommends the same for water and windows, and allows mixed normals only together with specular motion vectors.
- **In our code:** `cs_reflection_distance` in `shaders/guides.slang` traces the mirror ray already and throws away all but the distance. It can read
  the surface there (`surface_at`) and mix in `guides_core.slang`. `dlss_rr.*` already takes `specular_motion`; its calculation is on the branch
  `moving-mirrors-rr`. The ray must not follow single drops, or the guides are noisy: use the normal of the still water.
- **A second fault it may touch [I]:** RTXPT mixes what glows into the diffuse albedo *also when it is seen in a mirror*. We do it only for lamps seen directly.
  A lamp in a puddle therefore has the albedo of dark asphalt, and its image is a fifth too dark.
- **Measure first:** `check_trails`, 640x360, with the mask of what moves in mirrors: 35.2 % today. Then swim in the puddle at rest and walking.
  **Drop** it if more than 20 % are left, or if swim in the puddle grows by more than 5 %.

### 2. The other mask
RR has two masks. We tried `pInResponsivityMask`: a hint, 31 % left [O]. Remix uses `pInDisocclusionMask`, which our header has too
(`nvsdk_ngx_helpers_dlssd_vk.h`, line 125) and the integration guide does not mention. According to its comments 10000 makes RR throw away
its past in that pixel, and 0 does nothing; the network takes the logarithm. Remix sets it where a material has changed, where a picture within the picture
has no valid motion, and, if wished, on all moving water. For water it is off: things in and near it may shimmer.
- **In our code:** the branch `moving-mirrors-rr` already fills an image that is 1 where a mirror shows something new (`responsive` in `guides.*`). Give the
  same image, times 10000, to the other input. That is the whole trial.
- If the border of the mask flickers: Remix can blur it, 32 pixels wide, in the logarithm (`prepare_ray_reconstruction.comp.slang`; off by default).
- **Measure first:** 10000 *everywhere*, to see that it arrives: the picture must become as noisy as after a cut. Then `check_trails`.
  **Drop** it if the first test changes nothing, or if the uncovered place is noisier than the trail was wrong (error against the reference).
- **Beyond mirrors [I]:** the same mask could tell RR where a shadow has just gone. Whoever repairs the late shadows should know of it.

### 3. Why our cache is too bright
`cache_reflectance` (branch `radiance-cache`) divides by the reflectance towards the viewer who stored the light, and multiplies by that towards the one who
reads it. For a dull surface the light itself hardly depends on the view, so the result is too bright by
`mean(1/r) * mean(r)`, which is never below 1. With our formula and views spread by the cosine [C]:

| base colour | 0.02 | 0.05 | 0.1 | 0.2 | 0.5 | 0.8 |
|---|--:|--:|--:|--:|--:|--:|
| too bright by | 41 % | 25 % | 14 % | 6 % | 0.7 % | 0.1 % |

That fits: dark cloth is wrong and light walls are not. The remedy noted in the branch (Karis' fit instead of a mirror's reflectance) makes
the error smaller, but that fit depends on the view as well.
- **How:** divide by something the view does not enter: base colour x (1 - metallic) plus the mean of the mirrored part over all directions. RTXPT does this
  with f0 + (1 - f0)/21 as the mean, and never less than 0.05 for the diffuse part. Write it anew; it is one line.
- What is left is light that truly depends on the view. SHaRC added an optional direction per cell for it in version 1.8
  ([changelog](https://github.com/NVIDIA-RTX/SHARC/blob/main/CHANGELOG.md)). We already leave smooth surfaces out; that should do [I].
- **Two more for the cache.** *Lag:* Solari keeps the mean *signed* change per cell; while light keeps changing in one direction, the memory gets
  shorter (`world_cache_update.wesl`, MIT/Apache, idea by G. Boissé). *Patches that crawl:* Remix averages a cell with up to six
  neighbours whose normals agree, and looks up at a point shifted at random within the plane (`sharc_cell_filter*`, `sharc_query_jitter.slangh`, MIT).
- **Measure first:** the `cache_on_cpu` command in the branch's last commit; +1.43 % before. **Drop** the explanation if more than 0.5 % is left.

### 4. The light's direction goes through the denoiser
On a floor of bricks the joints are seen by their normals and their roughness [I]. Our denoiser averages finished light over pixels and frames. With
jitter a pixel sees brick in one frame and joint in the next, and the past accepts normals up to 45 degrees apart (`past_weights`, 0.7) [O].
Epic names this as an unsolved trouble of every denoiser that runs before an upscaler (MegaLights talk, denoising section).
- **How:** beside each light (diffuse, specular) store its brightness times its direction, and filter both with the same weights. At the end the length
  of that vector says how gathered the light is, and its direction where most comes from. Take that as one soft lobe. Shade it with the
  pixel's own normal and roughness of *this* frame, and again with the mean normal of the four neighbours. The ratio of the two, limited to a small
  range, multiplies the filtered light. Where neighbours lie at another depth the ratio is 1. That is NRD's re-jitter; it does not need NRD.
- **In our code:** `realtime_paths.slang` knows the direction of everything it adds (`promise`, the bounce). `denoise.slang` gets two images more in all passes;
  the ratio belongs into `realtime_compose.slang`, before the upscaler. Mirrors that are looked through stay as they are.
- **Cost [C]:** NRD's 0.85 ms at 1440p on an RTX 4080 is 0.2 ms for our 1280x720, on that card. The laptop will need several times that.
- **Weak points:** NRD's own comment says that the ratio does not keep the furnace test. Two lamps from opposite sides give a direction from
  which no light comes.
- **Measure first, without any filter image:** on the CPU, with the *exact* mean direction from many paths, so that only the last step is judged.
  Contrast of the joints against the reference, `--fov 11`. **Drop** it if less than half of the lost contrast returns, or swim grows by more than 5 %.
- Cheaper first try: only the ratio, with the direction of the chosen lamp, averaged over time.

### 5. ORCA: a cache that is new in every frame
One pixel in 16 traces full paths. Each stores its light at its first hit, in cells of about six sizes (the smallest like a pixel, each next
8 times larger), together with the direction it came from, in 4 + 4 bits. All other pixels trace one ray and read the smallest
cell that has something. 1 to 2 % find nothing and stay black for the denoiser. Nothing is kept from frame to frame.
- **What it could save here [C]:** path times on the RTX 2000 Ada at 1280x720 [O], one bounce for all plus 1/16 of paths with eight bounces:
  court 2.27 + 0.46 instead of 5.37 ms, Sponza 1.61 + 0.36 instead of 4.62 ms. Storing and looking up come on top. So half at best.
- **Against it [I]:** neighbours read the same cell, so they are wrong together, in patches that are new in every frame: what we call swim. RR wants noise
  that is independent from pixel to pixel (guide, 3.5). The talk shows it with temporal anti-aliasing only, and names no shipped game.
- **Beside part 3:** our cache reaches nearly the same number of rays, but lags and needs a table for the whole scene. ORCA is timely but patchy. The talk itself uses
  both, with a lasting cache for the ends of the long paths.
- **Measure first:** on the CPU, from the hits of `realtime_on_cpu`: replace the light at the first hit by the mean over cells, 1/16 of the pixels as
  source; then `--noise`. **Drop** it if swim behind our denoiser grows by more than 10 % in the court *or* the lane.

### 6. More paths where there is no past
Activision fixes the number of rays per frame and spreads them: several where the past was lost, a fraction where it is long and calm. The size of
the change comes from a small pass before (one pixel in 64, same random numbers as in the last frame, blurred), and it also decides where rays go.
Remix does the same for RR and has written down which terms matter (`documentation/SparseRenderingImportance.md`): noise left after RR, places just
uncovered and the frames after, edges of shadows, geometry as thin as a pixel. Its most useful warning: RR flickers where the density of
samples jumps, so the density has to be blurred, and one must not mistake RR's reaction for noise.
- **For us:** our trials with changed light only *shortened* the memory, and paid with noise (19 to 27 % missing, swim 1.45 instead of 0.44 [O]). Extra paths in just
  those pixels are what was missing in that comparison [I].
- **In our code:** a count of 1 to 4 per pixel in `realtime_paths.slang`, from the denoiser's number of frames, reprojected; the sum stays bounded by a budget in
  `realtime_paths.cpp`. **Measure first:** error in the first 8 frames behind the walker, at equal time. **Drop** it below 25 % gain.

### 7. Lamps that move
MegaLights knows how much of a pixel's possible light the lamp chosen in this frame stands for. From about 80 % on there is little noise to average, so
history and filter are cut short; they name trailing highlights as what this repairs. A second rule: the further the past lies outside the range
of the 5x5 pixels around it, the fewer frames it counts for, but never none.
- **In our code:** `light_list.h` knows the weights of the candidates; chosen / sum is that share. Smooth it over time, since the choice jumps. `cs_repair` in `denoise.slang`
  limits the number of frames with it. It works for the few places near one lamp, which is where a moving lamp is noticed.
- **Measure first:** the moving-lamp test: 16 frames behind today, 6.2 with RR [O]. **Drop** it if it stays above 8, or if swim in the lane grows by 10 %.

### 8. Sparkling wet ground
Our drops fade into the roughness when they are finer than a pixel [O]. That is the right mean, and no sparkle. The glint papers draw, per pixel and lamp, the *number* of
facets that happen to mirror the lamp, from a random number fixed to the surface, so it stays in place when the camera moves.
A [later paper](https://arxiv.org/abs/2507.02674) repairs bright errors at low density. [Kemppinen et al. 2025](https://research.adobe.com/publication/glinty/)
can also *choose* directions by it, which a path tracer needs, and promises a shader; I found neither its licence nor its times.
- Only for sun and lamps at the visible surface, in `wet.slang`. It adds brightness that jumps, on the ground that already swims 5 to 13 % more. What RR makes of
  single bright pixels nobody writes. **Drop** it if swim grows by 5 %. Last in the list for that reason.
- I found nothing that promises less swim on bumpy wet ground. Parts 1 and 4 are the likeliest to help [I].

## Small trials with Ray Reconstruction (one line each)
For lamps that are a fifth too dark at small sizes I found no report by anybody else. What others do differently:
- Remix sets a diffuse albedo below 0.5/255 to exactly 0, since RR takes nearly black for brightly lit. We do the opposite: at least 1e-4 (`guides_core.slang`).
- RTXPT writes the *square root* of the tone-mapped glow into the albedo, mixed with 20 % grey; we write the glow itself, without the root.
- Remix and RTXPT hand over `InPreExposure`; ours stays 0, which NVIDIA's helper turns into 1. The guide tells RR users to ignore exposure.
- Remix multiplies the specular albedo by `0.15 * (roughness + 0.1)^-1.5`, to bring out detail in the roughness: 1.7 at 0.1, 0.42 at 0.4 [C]. Worth a look on wet ground.
- `pInColorBeforeTransparency` (presets E and F) against trails of particles. Fog and steam go before RR already, and it is not told (`best-parts-air-and-water.md`, part 2).

## Looked good, not for us
- **Tracing fewer pixels and letting RR fill the gaps** (Remix, "sparse rendering"). With its default numbers the share traced is 36 % at 2227x1238, 76 % at
  our 1280x720 [C], and above 75 % Remix switches it off as not worth it. A [paper of 2026](https://arxiv.org/abs/2602.08642) finds a quarter of the samples at full size
  better than RR's upscaling at equal samples (24.6 against 22.9 dB), but with a network of its own that is not real-time. RR on full-size input would cost us about
  9 ms on the laptop [C, a line through 4.16 and 5.48 ms]. To be asked again for 4K output.
- **Reservoirs.** No reason found that our measurement did not cover. The newest version
  ([ReSTIR PT Enhanced, 2026](https://research.nvidia.com/labs/rtr/publication/lin2026restirptenhanced/)) takes 12.6 ms at 1080p on an RTX 5880 Ada, more than our
  whole path pass, and its authors write that shared samples make denoising harder. NVIDIA's guide does recommend reservoirs before RR; whether RR gains more
  from calmer input than our denoiser is still not measured (8 lamp samples per pixel into RR would tell).
- **A list of visible lamps per 8x8 pixels** (MegaLights, 0.05 ms to build): the cheapest cure for hidden lamps. Our ceiling, 8 lamp samples, says choice is not our trouble.
  For scenes with hundreds of lamps.
- **NRD as a whole:** 2.55 to 3.25 ms on an RTX 4080 at 1440p, licence not for this repository, and our denoiser does most of what it does.
- **AMD's Ray Regeneration 1.2.1 and Radiance Caching:** Ray Regeneration needs a Radeon RX 9000, both need DirectX 12 (FidelityFX SDK, `docs/samples`); binaries only.
- **SHaRC's code** (NVIDIA RTX SDKs licence). Remix's own parts around it are MIT, the library is not.
- **kajiya** (MIT/Apache, archived in 2026 [2nd]): 8.4 ms at 1080p on an RX 6800 XT, but it is built on reservoirs and blurs indirect shadows, as its own overview shows.
- **Capsaicin / GI-1** (MIT): its cache of small tiles with coarser levels inside is a clean alternative to ours; no gain over part 3.
- **Sony's PSSR talk of 2026:** formulas where a formula exists, the network only for the rest. A good principle, nothing to take.

## Not read, and for `wanted.md`
- **ORCA can leave the list.** A plain download worked: `build/research/light/papers/orca/orca.pptx` (447 MB; copy it to `docs-private/` before `build/` is cleaned).
- New: the shader and licence of *Evaluating and Sampling Glinty NDFs in Constant Time* (Kemppinen et al., ACM TOG 44-6, 2025, doi 10.1145/3763282). Priority low.
- Not read: Lumen's and id Software's talks, RTXDI's own code, RayTracedGL1, ZetaRay. NRD, kajiya, Q2RTX and Capsaicin only in the parts named here. No
  path tracer named "Lumina" turned up in one search; [Lumen by yuphin](https://github.com/yuphin/Lumen) may be meant.
