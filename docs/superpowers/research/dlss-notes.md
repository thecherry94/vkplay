# DLSS — notes from the integration

Date: 2026-12-22. SDK 310.9.16. Super Resolution has run on a GPU (numbers at
the end), Ray Reconstruction has not. The CPU parts are tested
(`upscaler_conventions`, `guides_on_cpu`).

Marks: **[G]** DLSS Programming Guide 310.9.16 (section), **[RR]** Ray
Reconstruction Integration Guide at the same tag, **[H]** SDK headers,
**[D]** NVIDIA's Donut renderer, **[M]** measured here on the CPU,
**[I]** inferred, not proven.

## How it works, as far as published

Each frame samples the scene at one point per render pixel, a different
point every frame (jitter). DLSS carries its previous output to the current
frame along the motion vectors and merges the new samples into it. With four
or more frames and no motion the result should equal 4x supersampling; "not
always achievable in practice" [G 3.7]. A neural network decides how much of
the old picture to trust. What is inside is not published; the guide names
presets: K (transformer, default for DLAA, quality, balanced), M
(performance), L (ultra performance) [G 3.12].

It replaces anti-aliasing and enlarging at once and belongs before tone
mapping, before bloom, depth of field and the like [G 3.1].

## Inputs

| Input | Meaning | Ours |
|---|---|---|
| color | HDR, linear, jittered [G 3.1.2] | `kHdrFormat`, flag IsHDR |
| depth | any one-channel format; 0 near and 1 far unless flagged [G 3.8] | D32, flag DepthInverted. The guide says nothing about infinite far planes [I: harmless] |
| motion | previous minus current position, render pixels, y down, 16- or 32-bit float [G 3.6] | the same, scale (1, 1), no MVJittered; not dilated, DLSS does that itself |
| jitter | how far the picture is moved, render pixels, -0.5..0.5 [G 3.7.3, D] | the same |
| exposure | factor that brings middle grey to its place, as a 1x1 image; or auto [G 3.9, 3.10] | auto |
| reset | forget the past: cuts, teleports, new level [G 3.13] | `UpscalerInputs::reset`; set by itself after `resize` |
| output | storage image, layout GENERAL [G 3.4] | the same |

Derivation of the signs: comment `signs` in `src/base/dlss.cpp`.

## Decisions

- **NGX directly, not Streamline.** Streamline is a layer over the same
  `nvngx_dlss.dll` [G 3.21] that adds a plug-in system for several vendors'
  features. We need five headers, one static library and one DLL, and the
  same calls exist on Linux.
- **Release library, not the development one.** `dev/` writes notices on the
  picture. It also has the debug overlay (Ctrl+Alt+F12), which is the fastest
  way to look at motion and jitter as DLSS sees them: put
  `lib/Windows_x86_64/dev/nvngx_dlss.dll` of the same tag next to the program
  by hand for that; the next configure puts the release one back.
- **Automatic exposure.** The guide prefers a real value, but only presets J
  and K read it [G 3.9], and the two fastest modes default to M and L. If
  brightness pumps or trails show up in quality mode: pass `2^stops` as a 1x1
  R16F image and drop the flag.
- **Default presets.** Naming one is one parameter if a comparison favours it.
- **No online updates.** `NVSDK_NGX_UpdateFeature` is never called: results
  should not change under our image tests. The driver has its own override
  settings, which can still replace the model [I].
  All the same the driver starts `nvngx_update.exe` whenever anybody asks NGX
  anything, five for each feature, and no switch for that is known (others ask
  the same in NVIDIA's forum, topic 312497, without an answer). Usually they end
  at once. In the night of 2026-12-23 they hung for more than an hour each: after
  500 starts in a row, 5000 of them held 138 GB, and a shader then lost the
  device because the driver found no memory for it. So NGX is asked nothing
  unless DLSS is wanted (`ngx_device_extensions`, test `gpu_wakes_no_updater`).
- **Project ID.** Without an application number from NVIDIA one uses a GUID of
  one's own with engine type CUSTOM [G 5.2.1].
- **Files.** NGX demands a writable folder and may fail silently without
  [G 3.19]; it gets the working directory. Its own log files and console are
  switched off, its messages go to `vkplay.log` when `verbose`.

## Using it from a scene

```cpp
// app.cpp, in GpuDesc:
.dlss = true,

// create():
std::string why_not;
upscaler_ = dlss_create(gpu, why_not);               // std::unique_ptr<Upscaler>
if (!upscaler_) log_info("DLSS: {}", why_not);       // then TAA or none

// resize(gpu, extent), GPU idle:
render_ = upscaler_->render_size(extent, quality_);  // 0x0: mode not offered
// G-buffer, motion and hdr_ at render_; upscaled_ at extent: kHdrFormat, STORAGE | SAMPLED
if (!upscaler_->resize(render_, extent, quality_)) { /* fall back */ }

// draw(), after lighting:
//   hdr_:      GENERAL -> SHADER_READ_ONLY_OPTIMAL
//   motion:    SHADER_READ_ONLY_OPTIMAL (depth already is, after gbuffer_end)
//   upscaled_: UNDEFINED -> GENERAL
const bool ok = upscaler_->evaluate({.cmd = frame.cmd, .color = &hdr_, .depth = &gbuffer_.depth,
    .motion = &gbuffer_.motion, .output = &upscaled_, .jitter = jitter,
    .exposure = exposure_, .reset = cut, .dt = frame.dt});
//   upscaled_: GENERAL -> SHADER_READ_ONLY_OPTIMAL (from ALL_COMMANDS / MEMORY_WRITE)
// then tonemap_draw(..., upscaled_.view, ...) at output size, with everything bound anew.

// destroy(), first of all:
upscaler_.reset();
```

Also: jitter phases from `upscaler_jitter_phases`, texture level bias from
`upscaler_mip_bias`, and `aspect` of the projection from the output size.

## Pitfalls

- The guide's `ProjectionMatrix.M[2][0] += jitter.x` moves the picture right
  only for w = +z. With our w = -z it moves left. A wrong jitter sign is not
  dramatic: things look soft and shimmer. In our test pattern one wrong axis
  raises the error from 0.060 to about 0.105, a wrong motion axis to 0.237,
  while plain enlarging has 0.097 [M, simple accumulator, not DLSS].
- `VK_EXT_buffer_device_address`, which NGX may name, must not be enabled
  together with the Vulkan 1.2 feature. Donut filters it as well [D].
- After evaluate the command buffer's state is NGX's, not ours [G 5.4].
- A feature may be released only when no command buffer that used it is
  running [G 5.5]. Order at the end: feature, parameter lists,
  `Shutdown1(device)`, device.
- Objects without motion vectors (sky, foliage, moving things) leave trails
  [G 8.1].
- A missing SAMPLED or STORAGE usage flag gives a black picture without an
  error [G 8.1].
- The DLL is signed and the driver checks that; never patch or strip it.
- RenderDoc does not support programs using DLSS [G 8.6].
- Ray Reconstruction has more rules, below.

## Validation messages

None is known yet, and nothing is suppressed. NGX calls Vulkan on our device
and through our function pointers, so the layers see those calls. Messages
raised inside our calls into NGX read `vulkan: [ID] (during NGX evaluate)`.
Messages raised at submission or on a thread of NGX's own do not carry the
mark. If one turns out to be NGX's own doing: check that the object in it is
not one of ours, then exempt exactly this ID for exactly that kind of object
in `on_debug_message`, with a comment.

## Ray Reconstruction

Runs since 2026-12-22 (RTX 2000 Ada) and on the RTX 3080 at home. What each input really
does, measured, is under [What the inputs do](#what-the-inputs-do). Further marks: **[S]** NVIDIA's Vulkan sample `vk_denoise_dlssrr`, **[X]**
NVIDIA's path tracing SDK RTXPT.

One network for denoising and upscaling in place of Super Resolution: another
library (`nvngx_dlssd.dll`), three more headers, the feature
`RayReconstruction`. Driver 580 or newer [RR]. Same size query and motion. No
exposure, sharpening or dynamic resolution [RR 3.3, 3.7]. Belongs before tone
mapping, like DLSS.

| Input (render size) | What it wants | What we give |
|---|---|---|
| colour | noisy, HDR, linear | `hdr_`: one path per pixel, or the rasterizer's light |
| depth | hardware depth allowed (`InUseHWDepth`) | D32, flag DepthInverted |
| motion, jitter | as DLSS; at least 32 jitters [RR 3.6] | the same as for DLSS; `kRayReconstructionJitters` |
| diffuse albedo | linear, never sRGB; sky 0.5 | RGBA16F: base colour * (1 - metalness), or the tone-mapped glow if larger |
| specular albedo | linear; sky 0 | RGBA16F: the guide's formula, plus our multiple scattering |
| normals, roughness | world space, 16-bit float; roughness as painted in the fourth channel ("packed"); sky 0 | RGBA16F |
| specular hit distance | metres, with the two matrices; nothing hit 65504 [RR 3.4.9] | only with `reflections=1`. R32F: one ray in the mirror direction |
| specular motion | instead of the distance [RR 3.4.8] | RG16F: where the image of the mirrored thing was, however mirror and thing moved |
| depth and motion on smooth mirrors | of the mirror; [RR 3.4.1, 3.4.3] would also mix colours and normals | of the image of the thing (`reflections=2`, R32F and RG16F of our own); the rest stays the mirror's |

### Decisions

- **Matrices are handed over unchanged**, without jitter, except that the
  projection's y must point up (measured; [S] and the guide do not say so). "Row major, left
  multiplication" [RR 3.4.9] is, number for number, what GLM has in memory for
  column vectors. [S] does the same. `upscaler_conventions` checks it.
- **Jitter sign.** [S] moves the sampling point by j and hands over -j. We
  hand over how far the *picture* moves: the same.
- **Packed roughness is not squared.** The guide's formula squares it itself.
- **A mirror ray of our own for the distance,** not the path tracer's first
  bounce: guides must not be noisy. It costs one ray per pixel;
  `--set reflections=0` leaves it out, to measure what it brings.
- **Glow counts as diffuse albedo.** The guide does not mention glowing
  surfaces. [X] does something similar.
- **The guide's `saturate(50 * g)` is left out** of the specular formula: it
  makes a pure blue metal stop mirroring.
- **Default preset** [RR 3.13].
- **One NGX, several features.** `ngx.cpp` starts it for the first and stops
  it after the last, so Super Resolution and Ray Reconstruction can coexist.
  If only one is missing, the other still works.
- **Fallbacks.** `upscaler=3` without Ray Reconstruction: rasterized light goes
  to DLSS, then to our own; the path tracer goes back to accumulating.

### What the inputs do

Measured on the RTX 3080 with SDK 310.9.16 and the default preset (F), 2026-12-23. The view: somebody walks past a puddle in the
lane. "Left": how much of the old mirror image is there 15 frames later (`check_trails`, 640x360, three films). "Error": in the
places where it changes, steps of 255 against the reference. Swim: `tools/measure`, camera walking past two puddles, 640x360.

| Input | Left | Error | Swim | Verdict |
|---|---|---|---|---|
| `pInSpecularHitDistance` with matrices | 34.6 % | 33.0 | as it was | right only while nothing but the camera moves |
| `pInMotionVectorsReflections` in its place | 25.0 % | 25.3 | +1, +2 % | used, for all surfaces |
| `pInDepth`, `pInMotionVectors` of the image, where the surface is a mirror | 6.9 % | 15.0 | -1, +1 %; -14, -17 % at 1920x1080 | **used**: this is what counts |
| the colours, normal and roughness of the thing as well | 6.4 % | 14.4 | -13, -17 % | too sharp: at rest 10 % more error at 1920x1080 |
| these, without depth and motion | 8.7 % | 15.1 | +25, +26 % | no |
| the two colours alone, with the distance / with motion | 28.2 / 17.2 % | 29.9 / 20.5 | not measured | no |
| `pInReflectedAlbedo` (colour of the thing) with motion | 23.8 % | 24.7 | not measured | no |
| `pInResponsivityMask`, 1 where a mirror shows something new, with motion | 23.8 % | 24.8 | not measured | no |
| the same, 1 everywhere | 17.3 % | 20.8 | +12, +13 % | less past everywhere: 2 to 7 % less error, 7 to 19 % more swim |
| `pInDisocclusionMask`, 10 to 10000 where a mirror shows something new, with motion | 22 to 23 % | 23.5 to 24.1 | not measured | read, but it does not forget |

- **The disocclusion mask does not cut the past off.** With everything at rest and the history really cut one frame before the end, the
  picture is 8.1 steps away from the settled one (4 frames before: 4.1). The mask, 1 to 1e30 in the same frames, moves it by at most 0.5 (1.1).
  10000 in all frames changes the picture by 2.4, without more noise. Negative values destroy the picture. The guide does not mention this input, and a comment in the
  headers calls its forerunner deprecated in favour of the responsivity mask. Remix writes 10000 into it, Capcom a value on a logarithmic scale; what
  they see from it with their presets we do not know.
- **A run with Ray Reconstruction has at least 32 frames**, whatever `--frames` says. A "single frame" cannot be had that way.
- **Lamps are too dark, whatever the guides say.** One hundredth of the pixels, the brightest, at 640x360: 13.5 % too dark in the puddle, 17.4 % in
  the street. Tried one at a time, each within 0.5 % of that: a diffuse albedo of exactly 0 for black things (Remix); the square root of the
  tone-mapped glow, mixed with grey (RTXPT); a specular albedo scaled by roughness (Remix); `InPreExposure` (0.1 changes next to nothing, 2.5 and
  10 not one bit). Motion of the mirrored light gives 12.3 in the puddle, but 11.3 instead of 6.9 in the three pixels around the lamps; to
  write the lamp into the albedo of the puddle as well adds nothing to that. Open.
- **Presets**, on the RTX 2000 Ada and with the distance only: F, the default, leaves 35 % of the old mirror image, D 78 %, E 68 %. Only F reads the responsivity mask.

### Price, according to NVIDIA

Memory with the default preset: 154 MB for 1920x1080 output, 268 MB for
2560x1440, 579 MB for 3840x2160 (RTX 40 and 50) [RR]. Our seven guide images add
40 bytes per render pixel: 20.7 MB at 960x540.

Time for 960x540 to 1920x1080 [RR]: RTX 4070 1.33 ms, 4080 1.06, 4090 0.77.
(The labels in the text of the PDF are shifted by one line against the
numbers.) The RTX 2000 Ada is not listed. Over the ten GPUs in both guides Ray
Reconstruction takes 1.9 to 2.3 times as long as Super Resolution with preset
M. We measured 2.32 ms for the latter, so expect **4.4 to 5.3 ms [I]**.

### Open

- Which way y points in the projection it expects [I]: we pass Vulkan's, like
  [S]. `test_dlss_rr` prints the error both ways for a mirror.
- Rough surfaces: the mirror ray is right for a mirror and a guess for the rest, as a distance and as motion.
- Perfect mirrors and polished metal: none were looked at. There the colours of the thing may pay.
- The random numbers of the path tracer are independent, as [RR 3.5] asks.
  ReSTIR's will not be.

### First runs on a GPU, from harmless to risky

One at a time, looking at the Windows log after each.

1. `ctest -j1 -R "^gpu_dlss$"`: Super Resolution, which now goes through `ngx.cpp`.
2. `ctest -j1 -R "^dlss_"  -E rr`: the same in the scene.
3. `ctest -j1 -R "^gpu_dlss_rr$"`: Ray Reconstruction alone, no rays traced.
4. `ctest -j1 -R "^dlss_rr_renderer_0$"`: with the rasterizer and mirror rays.
5. `ctest -j1 -R "^dlss_rr_renderer_1$"`: with the path tracer.
6. Sponza and the showcase at 1920x1080 with `--benchmark`.

By hand: `--set renderer=1 --set upscaler=3 --set quality=3`, first
with `--set fast=0`, then with `--set fast=1` (faster paths, a little noisier).

## First runs (2026-12-22, RTX 2000 Ada, driver 597.01)

`test_dlss` passes. Error against the known pattern, 640x360 to 1280x720:
bilinear 0.0986, DLSS 0.0536; wrong signs 0.0736 (jitter y) to 0.2304.
Found while running: at full resolution (DLAA) NGX clears the output with
`vkCmdClearColorImage`, so the output image needs TRANSFER_DST usage
(`kUpscalerOutputUsage`). Offered sizes for 1280x720: quality 853x480,
balanced 742x418, performance 640x360, ultra performance 427x240.
