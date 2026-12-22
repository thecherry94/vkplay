# DLSS — notes from the integration

Date: 2026-12-22. SDK 310.9.16. Nothing here has run on a GPU yet; the CPU
parts are tested (`upscaler_conventions`).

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
- Ray Reconstruction has its own rules, below.

## Validation messages

None is known yet, and nothing is suppressed. NGX calls Vulkan on our device
and through our function pointers, so the layers see those calls. Messages
raised inside our calls into NGX read `vulkan: [ID] (during NGX evaluate)`.
Messages raised at submission or on a thread of NGX's own do not carry the
mark. If one turns out to be NGX's own doing: check that the object in it is
not one of ours, then exempt exactly this ID for exactly that kind of object
in `on_debug_message`, with a comment.

## What Ray Reconstruction would need

One network for denoising and upscaling in place of Super Resolution: another
library (`nvngx_dlssd.dll`, 48 MB), three more headers, the feature
`RayReconstruction`. Same size query, jitter and motion. No exposure input and
no dynamic resolution [RR 3.3, 3.7]. All guides at render size, not noisy:

| Input | Format | Our G-buffer today |
|---|---|---|
| colour, noisy | HDR | `hdr_` |
| depth | hardware depth allowed (`InUseHWDepth`) | there |
| motion | RG16F | being built |
| diffuse albedo | not sRGB; sky 0.5 | missing: base colour * (1 - metalness), written linear |
| specular albedo | not sRGB; sky 0 | missing: `EnvBRDFApprox2` from the guide's appendix, of F0, roughness², N·V |
| normals | world space, RGB16F advised; sky 0 | octahedral RG16: needs unpacking |
| roughness | linear, may sit in the normals' alpha ("packed") | `rough_occlusion.r`: goes into that alpha |
| specular motion vectors, *or* specular hit distance | RG16F, or R16F in metres plus world-to-view and view-to-clip matrices (row major, left multiplication); sky 65504 | missing: the path tracer writes the distance of the first mirror-like hit |

So: one compute pass that writes three images (diffuse albedo, specular
albedo, normal + roughness) and one more output of the path tracer. The
sampling matters too: independent random numbers per pixel and frame, no
patterns shared across the screen, no checkerboard; ReSTIR's reuse should be
randomised [RR 3.5]. 32 jitter positions or more [RR 3.6].

Its price at 1920x1080 is higher than that of Super Resolution; the guide has
tables per GPU, but not for the RTX 2000 Ada. Measure.

## First runs (2026-12-22, RTX 2000 Ada, driver 597.01)

`test_dlss` passes. Error against the known pattern, 640x360 to 1280x720:
bilinear 0.0986, DLSS 0.0536; wrong signs 0.0736 (jitter y) to 0.2304.
Found while running: at full resolution (DLAA) NGX clears the output with
`vkCmdClearColorImage`, so the output image needs TRANSFER_DST usage
(`kUpscalerOutputUsage`). Offered sizes for 1280x720: quality 853x480,
balanced 742x418, performance 640x360, ultra performance 427x240.
