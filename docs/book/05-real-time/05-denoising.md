# From noise to a picture

## Why

One path per pixel gives a picture of dots. Averaging N independent paths
divides the noise by the square root of N, so for a tenth of the noise a
pixel needs a hundred paths. We have one. The other ninety-nine must come
from somewhere else.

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
(2017) and takes ideas from NVIDIA's ReBLUR (2021).

## The details

**The running mean.** Frame n counts 1/n, so the first frames give an exact
mean instead of a slow start. From 32 frames on, old ones fade. A longer memory brings
nothing: with all 60 frames of a film in the mean, the patches on the walls of the
passage swim by 2.93 steps of 255 instead of 2.90, and the error is the same.

**Reading between pixels.** A moving camera makes the place in the previous
picture fall between pixels. The mean of the four around it is a small blur,
and a mean that is read again in every frame is blurred again in every frame.
A curve through four by four pixels (Catmull-Rom) keeps edges.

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
more than three standard errors, the slow one is brought to the level of the
fast one. (Light that glides, from a lamp in the wind, never changes that quickly:
[the past of moving things](../06-moving-worlds/02-the-past-of-moving-things.md).)

**The à-trous filter.** Nine pixels are averaged, then nine with twice the
distance, and so on. Four passes reach 15 pixels in every direction with 36
reads; a square of that size would have 961. A neighbour counts less if it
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

{{code: src/base/shaders/denoise.slang#same-surface}}

{{code: src/base/shaders/denoise.slang#running-mean}}

{{code: src/base/shaders/denoise.slang#mirror-motion}}

{{code: src/base/shaders/denoise.slang#curvature}}

{{code: src/base/shaders/denoise.slang#anti-lag}}

{{code: src/base/shaders/denoise.slang#edges}}

{{code: src/base/shaders/denoise.slang#a-trous}}

{{code: src/base/shaders/denoise.slang#half-shadow}}

Every step can be switched off with `denoise_steps`:

{{file: src/base/denoiser.h}}

## Checking it

The test `denoiser_on_cpu` runs the shaders on a small calculated world whose
light is known exactly, with noise of known size added. It checks the error,
the mean, places without a past, a cut, light that changes, and input that
is infinite, negative or no number at all. Six deliberate mistakes (64 to
69) must show. The errors, in units of light:

| | without | with |
|---|---|---|
| diffuse light, camera still, after 32 frames | 2.27 | 0.10 |
| the same in the first frame | 2.27 | 0.32 |
| camera moving | 2.27 | 0.19 |
| stripes in a moving mirror, without and with following them | 0.43 | 0.28 |
| 8 frames after the light fell to a quarter, without and with looking for it | 2.98 | 1.71 |
| input without noise | 0 | 0.0003 |

`realtime_cpu_first`, `_still`, `_moving` and `_jittered` do the same in the
dyer's court against many paths of the same view. There, what does each step
bring? Mean error over eleven cases (one first frame, five views after 32
frames, five with a moving camera), in steps of 255; the truth itself still has a little noise:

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
shadows.

**Beside NVIDIA's network.** From 960x540 to 1920x1080, the whole frame takes
6.0 ms with our denoiser and our upscaler, and 9.2 ms with [Ray
Reconstruction](03-ray-reconstruction.md). The network's picture is better:
with ours, dark floors lose the joints between their bricks, and light that
comes from small lamps stays blotchy.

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

**Two kinds of light in one picture.** Wet ground beside puddles was too dark, up to 29 %
where it was nearly smooth, and only with [mirrors that are looked
through](07-mirrors.md). The paths were right, the filter over neighbours too: it
never mixes a mirror with its surroundings. The fault was in the history. The image "specular light" means something else on a mirror: the
light that falls on what is *seen in it*, without that thing's own glow. Of a
bright window there is hardly any. A moving camera reads between four old pixels, and
at the edge of a puddle some of them had been water. So darkness crept into the
ground, a little in every frame. Now only pixels of the same kind count, also
among the eight further out that the curve reads. In a ground full of small puddles
2.7 % of all light had been missing, now 0.1 % is too much (`realtime_cpu_puddles_0`;
71 mixes them again).

{{code: src/base/shaders/denoise.slang#own-kind}}

**Tuning on the wrong picture.** The first settings were chosen on pictures
of 160x90 pixels. That is so coarse that neighbouring pixels of a wall show
unrelated bumps, and every filter looked useless. Now the test looks through
a long lens (`--fov 11`): few pixels, but as fine as in the real picture.

**The wrong culprit.** A person flying through the court said it looked
"like when you are mildly hallucinating". We had only looked at single
pictures, where all was well. We found the water full of crawling specks,
repaired it (*Looking through mirrors*) and thought that was it. It was not:
the walls of the covered passage swam as well, and more visibly. Films
compared with the reference put a number on it: 4.52 before the repair of the
water, 4.66 after it. The filter was not at fault there. The light itself was
found by chance, and aiming at lamps brought the number to 2.90 (*Choosing
lamps*). So: ask where exactly somebody saw it, and film that place before
and after.

## Further reading

- C. Schied and others, *Spatiotemporal Variance-Guided Filtering: Real-Time
  Reconstruction for Path-Traced Global Illumination*, HPG 2017
- H. Dammertz and others, *Edge-Avoiding À-Trous Wavelet Transform for fast
  Global Illumination Filtering*, HPG 2010
- D. Zhdan, *ReBLUR: A Hierarchical Recurrent Denoiser*, Ray Tracing Gems II,
  2021
