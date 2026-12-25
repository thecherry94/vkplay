# From noise to a picture

## Why

One path per pixel gives a picture of dots. Averaging N independent paths
divides the noise by the square root of N, so for a tenth of the noise a
pixel needs a hundred paths. We have one. The other ninety-nine must come
from somewhere else.

And the picture must not only look right, it must also be calm. Noise that a filter spreads out
does not vanish, it becomes a faint patch several pixels wide. In the next frame the patch is
elsewhere, and the wall seems to crawl. That is what we call **swim**. No single picture shows it.

{{figure: figures/05-paths-filtered.png}}

    realtime_on_cpu assets/models/path_scene.gltf 0,1.4,1.5,0,-6 --size 640x360
        --set sun_size=0.53 --frames 32 --out 05-paths-filtered.png

## The idea

There are two places to borrow from.

**Earlier frames** showed the same surfaces. Each pixel keeps the mean of
what it has seen and follows its surface through the picture with the motion
vectors of [Motion and history](01-motion-and-history.md). This costs almost
nothing and does not blur, but it can be wrong: the surface may have been
hidden, or the light may have changed.

**Neighbouring pixels** receive nearly the same light if they lie on the same
surface. This always works, and it always blurs. So it is used only as far
as the noise demands, which means that the noise must be measured. The
filter keeps the **variance** of each pixel: how far single frames scatter
around their mean.

A filter of this kind is called a *denoiser*. Ours follows the plan of SVGF
(2017) and takes ideas from NVIDIA's ReBLUR (2021). On NVIDIA's cards the picture is made by
[a network](07-ray-reconstruction.md) today, which does the same work and does it better. Ours serves all others, and
it shows what such a filter has to know.

## The details

**The running mean.** Frame n counts 1/n, so the first frames give an exact
mean instead of a slow start. From 32 frames on, old ones fade. A longer memory brings
nothing, as [films](#checking-it) show.

**Reading between pixels.** A moving camera makes the place in the previous
picture fall between pixels, and what is read there in every frame is blurred a
little in every frame. The [same curve](01-motion-and-history.md#the-details) as in the
upscaler, through four by four pixels, keeps edges.

**Is it the same surface?** The place in the previous picture lies between
four pixels. Each is asked: were you in the same plane, to within 1 % of the
distance, and did you face the same way? Those that fail count nothing. If
all fail, the history starts again.

**Mirrored things** do not move with the mirror. In a flat one they lie as
far behind it as the thing is in front, and that point is followed. A ball
shows them small and close behind its surface. With the distance d to the
thing and the radius R:

    1/image = 1/d + 2/R

The rougher the surface, the more the mirrored picture sticks to it, so
roughness decides between the two places.

**Old light.** After a lamp goes out, a mean over 32 frames still shows it. A
second mean over six frames knows better but is noisy. No single pixel can
tell a change from chance, but 25 together can. Where the two means differ by
more than three [standard errors](../04-path-tracing/03-proving-it-right.md#the-details), the
slow one is brought to the level of the
fast one. (Light that glides, from a lamp in the wind, never changes that quickly.
That case is left to [the past of moving things](../06-moving-worlds/02-the-past-of-moving-things.md).)

**The à-trous filter** ("with holes"). Nine pixels are averaged, then nine with twice the
distance, and so on. Four passes reach 15 pixels in every direction with 36
reads; a square of that size would have 961.

{{diagram: diagrams/a-trous.svg}}

That is one direction, on an even wall. A neighbour counts less if it
lies in another plane, faces another way, has another roughness, or differs
in brightness by more than the noise explains. Where there is no noise,
nothing is blurred.

**Places without a past** have one frame. For their first three frames a
coarse grid of neighbours stands in.

**The sun's shadow** has a filter of its own, much smaller, because a point
in full light or full shade has no noise at all. How wide the edge between
them is can be calculated. The sun is a disc, so past the edge of a thing at
the distance d it disappears bit by bit over 2 * d * tan(0.265 degrees): a
leaf 3 metres away has an edge of 3 centimetres, a twig close to the wall has
none. The ray to the sun reports d. A wide edge gets 24 frames and all its
neighbours, a sharp one gets a single frame and none.

## In our code

Is it the same surface? And one more frame for the mean:

{{code: src/base/shaders/denoise.slang#same-surface}}

{{code: src/base/shaders/denoise.slang#running-mean}}

Following what a smooth surface mirrors, and how round that surface is:

{{code: src/base/shaders/denoise.slang#mirror-motion}}

{{code: src/base/shaders/mirror_image.slang#curvature}}

Old light that has to go:

{{code: src/base/shaders/denoise.slang#anti-lag}}

Which neighbours count, and the filter that runs over them four times:

{{code: src/base/shaders/denoise.slang#edges}}

{{code: src/base/shaders/denoise.slang#a-trous}}

How wide the edge of a shadow is:

{{code: src/base/shaders/denoise.slang#half-shadow}}

Every step can be switched off with `denoise_steps`:

{{file: src/base/denoiser.h}}

## Checking it

The test `denoiser_on_cpu` runs the shaders on a small calculated world whose
light is known exactly, with noise of known size added. It checks the error,
the mean, places without a past, a cut, light that changes, and input that
is infinite, negative or no number at all. Seven deliberate mistakes (64 to
70) must show; later chapters add more. The errors, in units of light:

| | without | with |
|---|---|---|
| diffuse light, camera still, after 32 frames | 2.27 | 0.10 |
| the same in the first frame | 2.27 | 0.32 |
| camera moving | 2.27 | 0.19 |
| stripes in a moving mirror, without and with following them | 0.43 | 0.28 |
| 8 frames after the light fell to a quarter, without and with looking for it | 2.98 | 1.71 |
| input without noise | 0 | 0.0005 |

`realtime_cpu_first`, `_still`, `_moving` and `_jittered` do the same in the
dyer's court against many paths of the same view. There, what does each step
bring? Mean error over eleven cases (one first frame, five views after 32
frames, five with a moving camera), in steps of 255; the truth itself still has a little noise.
(Lamps were still found by chance when this table was made.)

| | error |
|---|---|
| no denoiser | 66.3 |
| everything | 14.6 |
| without the filter over neighbours | 24.3 |
| three passes instead of four | 14.9 |
| without borrowing for short histories | 15.1 |
| without looking for changed light | 14.6 |
| without following mirrored things | 14.5 |

Borrowing matters where nothing else is there: in a first frame it is 24.5
instead of 29.7. The last two steps gain nothing here, because in these views
the light does not change and there is no large flat mirror. The small world
above shows what they are for.

On the RTX 2000 Ada at 960x540: 1.67 ms in all, of it 0.40 for the history, 0.43
for the repair, 0.57 for the four passes of the filter and 0.23 for the sun's
shadows. Later chapters have added to it: at 1280x720 it now takes 4.53 ms in the passage and 3.41 in
the [night lane](../05b-air-fire-water-glass/01-a-street-at-night.md).

**Is it calm?** A person who flew through the court said it looked "like when you are
mildly hallucinating". We had judged single pictures, and there all was well. Since then films are judged, and how that is done
has [a chapter of its own](06-judging-moving-pictures.md). It has two numbers. Swim is how much blocks of 8×8 pixels change from
frame to frame beyond what is right, in steps of 255. Seen is how much of all wrong changes an eye notices, and 1 is just visible.

A longer memory calms the picture up to 32 frames, and no further. In the covered passage, with DLSS behind our filter, an eye sees 18.2 with a memory of
8 frames, 15.8 with 32 and 15.9 with 60.

To look at it: views 12 to 14 (filtered light), 15 (frames in the mean), 16
(remaining noise), 17 (distance to what is mirrored).

## What went wrong

**A past that was not the last frame.** Motion vectors say where a point was *one* frame ago. Who
switched the denoiser off in the panel, walked on and switched it on again gave it a past from
seconds ago, and it was read at places that belong to the frame before. Much of it is refused as
unlike, but not what is alike by accident. Looking through mirrors, switched on or off, had the same
effect: suddenly the light in the images meant something else. No film had shown it, because none uses the
panel; a review found it. Every image of the past needs an answer to two questions: which frame is it from, and what was it a picture of? The denoiser now
counts frames and remembers how the light was split, and begins again if one of the two does not
fit.

**One noisy pixel, drawn out to a stripe.** Behind the edge of a pillar, where a moving camera uncovers more wall in every frame, the wall
is full of horizontal stripes. (Not repaired: since the network became the standard, work on this filter rests.) The camera moves by less than a pixel per frame, so a pixel that is new still
overlaps a little with one that was there before. A twentieth is enough: the pixel takes over that neighbour's light and also its
full number of frames. It hands both on to the next one, and so on. The noise of neighbours in a row is alike there (0.85, where 1 is the same), in a column much less (0.39). As a trial
the number of frames was multiplied by the share that overlaps: 0.67 and 0.62, and an eye sees 7.6 instead of 14.1
of the noise at that place. In the whole picture it is too little to measure: 15.1 instead of 15.3.

**Shadows of leaves, washed out.** The mean of the sun's visibility ran over 24
frames everywhere. With a moving camera that smeared what was sharp: the
pattern of leaves on the court's wall became a grey cloud. With the width of the
edge known, the error of that view (4x4 pixels averaged, camera moving) fell
from 8.30 to 6.94, and with the curves for reading between pixels to 6.43. In
the small world of the test, bars close to a wall are now off by 0.07 instead
of 0.48.

**Blur that never left.** Places without a past borrow from their
neighbours. The borrowed light first went into the history, where it stayed
for 32 frames. With input free of any noise, the picture was wrong by
0.133. Now only the picture borrows, the history does not: 0.0002.

**The bright lost to the dark.** The filter was 1.1 % too dark. Bright pixels
are noisier, so they accepted dark neighbours, but those did not accept them
in return. The tolerance now comes from the noise of both, and the two agree
about each other: 0.1 %.

**A change nobody noticed.** Our first test for old light compared single
pixels and never fired: 8 frames after the light had fallen to a quarter, the
error was 2.44 with it and 2.44 without. The noise of a single pixel hides
everything. Asking 25 pixels together helps: 1.71 instead of 2.98 in the
same test today.

**White dots.** A path that finds a small bright thing by chance makes one
pixel very bright. Its variance was averaged with that of its neighbours,
which was sensible, but then the pixel no longer knew how unusual it was,
refused to be averaged, and stayed a white dot. It now takes the larger of
its own variance and the neighbourhood's. The mean error in five views fell
from 18.6 to 17.7. Dimming such pixels instead, the usual cure, lost up to
7 % of the light, and in one view the error tripled.

**The melting jug.** For a while everything mirrored was followed as if every
mirror were flat. Walking past a brass jug smeared its reflections: error
23.4, against 15.6 with that step switched off. The mirror equation brought
it to 16.1. In the court the step gains nothing in total. We keep it for
flat mirrors, where the small world shows the gain: 0.28 instead of 0.43 for
stripes seen in a moving mirror.

**Light lost in the last digit.** The filtered court was about 4 % darker than
the reference. A 16-bit float keeps ten binary digits behind the point, and
NVIDIA's GPUs cut the others off when they store one. A single time that costs
0.03 %. But a running mean is read, changed by a thirty-second part and stored
again in every frame, and it loses that much each time, until it is so far below
the truth that the new light makes up for it. Our test on the CPU did not see it,
because it rounded. When it cut off as well, 0.8 % of the diffuse and 1.4 % of the
specular light were missing. The same happened once more in our upscaler, which
remembers 48 frames: 1.2 %. The cure is to round before storing, one line. Now it
is 0.15, 0.7 and 0.04 %.

{{code: src/base/shaders/half_float.slang#round-to-half}}

**Tuning on the wrong picture.** The first settings were chosen on pictures
of 160x90 pixels. That is so coarse that neighbouring pixels of a wall show
unrelated bumps, and every filter looked useless. Now the test looks through
a long lens (`--fov 11`): few pixels, but as fine as in the real picture.

## Try it yourself

**1. Memory or neighbours?** A denoiser takes the mean over frames and over neighbours. Make this picture without a memory, and a second one without neighbours: `denoise_passes=0` in place of `denoise_frames=1`. Before that, say where in each of them noise will be left: on the plain wall, at edges, or on the copper vat? The camera turns by 0.4 degrees in each frame.

    vkplay --model assets/models/showcase/showcase.gltf --camera -4.3,1.6,-3.7,-125,-4 --size 640x360 \
        --set sun_azimuth=62 --set sun_elevation=60 --set sun_size=0.53 --set exposure=1.5 \
        --path turn:0.4 --frames 40 --set renderer=2 --set denoise_frames=1 --screenshot x.png

**2. How long is a running mean?** Each frame counts for a share a of the mean, and all before it keep 1 − a. In the long run the variance is a / (2 − a) of that of a single frame. How many frames of a plain mean are as calm as a running mean with a = 1/32? And how many frames after a lamp has gone out
are nine tenths of its light gone? Work out the same for a = 1/6, the second, faster mean.

### Answers

**1.** Without a memory the wall is smooth, for it has neighbours enough. But at edges, on the stick and on the vat few neighbours are alike, and single dots stay as bright as they came. Here and there they stand in a regular grid: the filter has holes, and puts a bright pixel down again at even distances. Without neighbours it is the other way round.
The vat is fairly calm and the plain wall is full of fine grain, drawn out along the way the camera turns. Each of the two helps where the other fails.

**2.** As calm as 63 frames, since (2 − a) / a = 63. But nine tenths of the old light are gone only after 73 frames, more than a second. With 1/6 it is 11 frames of calm and 13 of waiting. No single share is both calm and quick, so the denoiser keeps two means and compares them.

## Further reading

- C. Schied and others, *Spatiotemporal Variance-Guided Filtering: Real-Time
  Reconstruction for Path-Traced Global Illumination*, HPG 2017
- H. Dammertz and others, *Edge-Avoiding À-Trous Wavelet Transform for fast
  Global Illumination Filtering*, HPG 2010
- D. Zhdan, *ReBLUR: A Hierarchical Recurrent Denoiser*, Ray Tracing Gems II,
  2021
