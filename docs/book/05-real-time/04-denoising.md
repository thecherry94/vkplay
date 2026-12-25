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
[a network](05-ray-reconstruction.md) today, which does the same work and does it better. Ours serves all others, and
it shows what such a filter has to know.

## The details

**The running mean.** Frame n counts 1/n, so the first frames give an exact
mean instead of a slow start. From 32 frames on, old ones fade. A longer memory brings
nothing, as the films [below](#checking-it) show.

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
the [night lane](10-a-street-at-night.md).

**Is it calm?** A person who flew through the court said it looked "like when you are
mildly hallucinating". We had judged single pictures, and there all was well. That is how we
learned about swim.

{{figure: figures/05-swim.png}}

So from here on films are judged. What is right can be known in two ways:

- `tools/films/films.py` films a flight and calculates the correct picture of the same 60
  frames, one second, with 1000 paths per pixel. That needs the GPU, and shows faults of every kind.
- `realtime_on_cpu --noise` calculates the same film twice, with different random numbers.
  What differs is noise. That needs no truth and no GPU, but a fault that both films share
  stays unseen. So does the noise of fog, steam and the light on raindrops, whose random numbers
  depend on the frame alone.
  With `--film` it keeps both films, and `tools/films/noise.py` tells how much of the noise an eye sees.

**Swim** is the older and simpler number. The picture is averaged over blocks of 8×8 pixels, which
removes fine grain and keeps patches. Swim is how much a block changes from one
frame to the next beyond what is right, in steps of 255. The two ways
give different numbers and are not to be compared with each other. In the film from which the figure above comes,
swim is 4.66; with [lamps chosen on purpose](06-choosing-lamps.md) it is 2.90.

It has two faults. It looks at neighbouring frames only, but a patch that takes half a second to come
and go hardly changes from one frame to the next, and those are the ones we complained about. And it
looks at a place on the *screen*. When the camera turns, the wall glides past that place, and a
joint between two bricks that is a little too bright changes the number in every frame, though it
sticks to the wall and nobody would say that it crawls.

**Seen** is the number we trust more. It asks three questions about every wrong change.

*Where is the eye?* It follows what it looks at. So every frame is first shifted to where things
stand in the frame in the middle, for which one picture of distances is enough. What is wrong and
sticks to a wall then stands still.

{{code: tools/films/follow.py#follow}}

*How large and how fast is it?* The difference between film and truth is taken apart into
waves, over the picture and over the second. The eye is not equally good at all of them. This has been
measured with patterns that people just about saw, and castleCSF puts eighteen such studies into one
formula. The slow channel of the eye sees what rests, the fast one what flickers.

{{diagram: diagrams/eye-speeds.svg}}

{{code: tools/films/eye.py#sensitivity}}

*How bright is it there?* The eye sees shares of the light, not steps of 255. The same three steps are twice as visible on
a dark wall as on a bright one. But in the dark the eye is worse altogether.

All of it depends on how large a pixel is for the eye. We assume 24 inches at arm's length:

{{code: tools/films/eye.py#viewer}}

Each wave is then multiplied by the eye's sensitivity for its size, speed and light, the squares of all are added up, and the root is
taken. The result is in units of what can just be seen: a flickering pattern that a person finds in half of all
trials reads 1.

{{code: tools/films/eye.py#wrong-changes}}

{{figure: figures/05-seen.png}}

    films.py film chance --clip gallery -- renderer=2 upscaler=2 quality=1 lights=0
    films.py film now --clip gallery -- renderer=2 upscaler=2 quality=1
    films.py map chance now --clip gallery

*Is it the better number?* On calculated films the answers are known, and
{{file: tools/films/test_eye.py}} asks for them. Patches that
creep over a wall are 5.8 times as visible as the same ones flickering 30 times a second; swim finds them almost 50 times
as calm. A wrong shadow that sticks to a wall while the camera walks past reads 0.4, one that creeps over it 24.

On real films we know some orders beforehand. A picture upscaled from more pixels has had more paths. A mean of 8
frames is noisier than one of 32. Lamps found by chance are noisier than lamps chosen on purpose. Here are both numbers for the
passage and for the shop in the night lane, on an RTX 3080. All rows but the last are our denoiser with DLSS behind it. They are means of two films
with different random numbers, except for the lane's first and last two rows:

| | passage: swim | seen | lane: swim | seen |
|---|---|---|---|---|
| all pixels drawn, 1280×720 | 2.45 | 12.7 | 2.82 | 15.9 |
| 44 % of them, two thirds each way: *the usual* | 2.96 | 15.8 | 3.26 | 18.8 |
| 25 % of them | 3.31 | 28.6 | **3.11** | 29.7 |
| the usual, but a memory of 8 frames, not 32 | **2.87** | 18.2 | **3.17** | 20.8 |
| the usual, but lamps by chance | 4.64 | 35.7 | 4.11 | 33.9 |
| Ray Reconstruction | 1.82 | 11.5 | 1.97 | 15.0 |

Three times swim calls calmer what must be noisier (bold). Seen has all of them in the right order.

That the difference is noise can be shown without a truth, too. Two films of the passage with different random numbers differ by 1.48 in swim
with the long memory and by 1.57 with the short one, almost the same. An eye sees 11.2 and 15.0. More than
nine tenths of that (of the squares) is slower than 3 times per second: patches that come and go, as we were told. A longer memory
does not help further: with 60 frames an eye sees 15.9 in the passage.

The truth of this table had only 200 paths per pixel. Its own noise reads 8.0 in the passage and 10.9 in the lane, and
is in every row, as the root of the sum of squares. With 1000, the usual number, it would be 3.6 in the passage.

How much of `seen` is noise can be told without a truth as well. From K films with different random numbers one gets K − 1 independent
numbers, and so their spread:

{{code: tools/films/noise.py#apart}}

[Choosing lamps](06-choosing-lamps.md#checking-it) uses that to ask what calmer light would bring.

What the number does not know: noise in the hue alone, noise that hides in a pattern, and where people look. Things
that move by themselves are not followed, nor is what glides past in a mirror. And it is the root of a mean of squares, so the worst places decide: one
hundredth of the pixels holds 44 % of it. A few percent between two settings need several films with other random
numbers: lamps by chance read 37.6 and 33.8.

To look at it: views 12 to 14 (filtered light), 15 (frames in the mean), 16
(remaining noise), 17 (distance to what is mirrored).

## What went wrong

**A yardstick for the screen, not for the wall.** We blamed swim for looking at neighbouring frames only, and
built a number with all speeds in it. In the passage it read 35.6, and it still found a memory of 8 frames calmer than one of 32
(34.8). The mistake was another one. The camera turns by 24 degrees in that second, so all that is wrong and sticks to
a wall passes by, and that was most of the number, of the old one as well: following the wall leaves 0.98 of a swim of 2.95,
and 15.8 of 35.6. Only then did the order come out right. Until then our films had measured first how wrong a wall was, and only then how much
it crawled.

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

## Further reading

- C. Schied and others, *Spatiotemporal Variance-Guided Filtering: Real-Time
  Reconstruction for Path-Traced Global Illumination*, HPG 2017
- H. Dammertz and others, *Edge-Avoiding À-Trous Wavelet Transform for fast
  Global Illumination Filtering*, HPG 2010
- D. Zhdan, *ReBLUR: A Hierarchical Recurrent Denoiser*, Ray Tracing Gems II,
  2021
- M. Ashraf, R. Mantiuk, A. Chapiro, S. Wuerger, *castleCSF: A contrast sensitivity function of color, area,
  spatiotemporal frequency, luminance and eccentricity*, Journal of Vision, 2024: how well the eye sees what
- R. Mantiuk and others, *ColorVideoVDP: A visual difference predictor for image, video and display distortions*,
  SIGGRAPH 2024: the same formula in a complete model of the eye, with colour and with patterns that hide noise
