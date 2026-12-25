# Motion and history

## Why

One ray through the middle of each pixel decides its colour. Thin things
break into dots, edges become stairs, and as soon as the camera moves both
crawl. In our small test world one sample per pixel is on average 12.4 of
255 steps away from a picture with 169 samples per pixel.

Ten samples per pixel would cure it and cost ten times as much. But the
last ten frames have already been paid for, and most of what they show is
still in view. The same trick answers a second question: if old frames can
supply missing samples, each new one may be drawn *smaller* than the screen.
At half the width and height, a quarter of the pixels are shaded. Real-time
path tracing depends on that.

## The idea

Three parts:

1. **Jitter**: every frame looks through a slightly different place in each
   pixel.
2. **Motion vectors**: for every pixel, the renderer notes how far the point
   seen there has moved on the screen since the last frame.
3. **History**: a picture of the output size collects the samples. Each
   frame it is shifted along the motion vectors and the new samples are
   added.

The hard part is knowing when the history is wrong: when something has
moved out of the way, the old picture shows the thing, not what is behind.

The method is called **temporal anti-aliasing**, TAA for short. A filter that also
makes a small picture large is an **upscaler**. NVIDIA's DLSS is one, with a neural
network in place of our rules, and it wants the same inputs. A later network of the same family,
[Ray Reconstruction](07-ray-reconstruction.md), also removes the noise of path-traced light, and it is what our
pictures are made with today. Our own upscaler runs on every GPU and is what remains when those are missing.

## The details

**Where to look.** Shifts drawn at random clump. The Halton sequence mirrors
the digits of the frame number at the decimal point, in base 2 for x and
base 3 for y, which spreads any number of points evenly. We use 8 per
*output* pixel before starting again: 8 at full size, 18 at two thirds, 32
at half. The shift is added to the projection matrix. Everything that turns
a pixel back into a point in the world must use the same shifted matrix,
or shadow rays start up to half a pixel beside their surface.

**Sign and unit.** Motion is the previous position minus the current one, in
pixels of the rendered picture, y down, *without* the jitter. A camera that
stands still gives zero, although the picture trembles.

**Far from the origin.** The usual way multiplies the world position with
this frame's matrix and with the last one's. A 32-bit float holds about
seven digits; a kilometre from the origin, sixteenths of a millimetre are
the finest it can tell apart, and the matrices' own large entries cancel
badly. Working with positions relative to the camera avoids it: the world
position minus the camera, and for the previous frame that plus the
camera's step. At 1920x1080, against double precision:

| From the origin | World coordinates, worst | Relative to the camera, worst |
|---|---|---|
| 0 m | 0.0006 pixels | 0.0003 pixels |
| 1 km | 0.31 pixels | 0.0002 pixels |
| 10 km | 2.6 pixels | 0.0002 pixels |

**The sky** is infinitely far away: it moves when the camera turns and not
when it walks. A triangle at depth 0 fills in its motion where nothing was
drawn.

**Placing the samples.** With the picture shifted by the jitter, render
pixel *i* holds what belongs at *i* + 0.5 - jitter. An output pixel looks at
the nine render pixels around it and weights each by its distance, measured
in *output* pixels, with a Gauss curve. At half size most output pixels have
no sample close by in a given frame. The sum of the weights says so: it is
stored with the history, and the new colour is the mean of all samples so
far, each with its weight. A limit on the stored weight (48 standing still,
12 in motion; a frame brings about 1.4 at full size and a quarter of that at
half) makes old samples fade.

**Reading the history.** The place it is read from is rarely the centre of a
pixel. Interpolating in a straight line blurs a little, every frame, on top
of the last blur. A Catmull-Rom curve through four pixels each way keeps
edges. The sixteen reads become nine by letting the GPU interpolate the
middle pair.

**Whose motion?** The smooth edge of a post contains some of the background.
It must move with the post, so the motion is taken from whichever of the nine
pixels is nearest to the camera.

**What was hidden.** From the depth of a pixel and the camera's step follows
the depth it must have had before. If all four pixels at the old place were
at least 2 % nearer, something stood in front, and the history is dropped.

**What changed in other ways.** Moving shadows and highlights have no motion
vector. The nine current colours give a mean and a standard deviation; a
history colour further away than 1.25 deviations is pulled back to that
distance (variance clipping). Standing still we allow 3. None of nine
numbers can be more than 2.83 deviations from their mean, so nothing that is
still visible in the neighbourhood is cut off, and the picture can converge.
(On a grainy floor the nine differ so much that an old shadow passes for one of them.
[The past of moving things](../06-moving-worlds/02-the-past-of-moving-things.md) adds a second
question for that. Its answer is called `known` in the listing below.)
The comparison is made in brightness and two colour differences (YCoCg),
because neighbouring colours mostly differ in brightness.

**Glints.** One sample of 1000 among samples of 0.2 dominates any average.
Averaging c / (1 + brightness) instead, and undoing it afterwards, lets it
count as one bright sample. In the test, the brightest pixel after such a
glint is 0.25; averaging plain light gives 40.

**Cuts.** After a jump nothing old is valid. The frame loop says so, the
history is ignored, and the jitter starts from the beginning, so the picture
is the same, bit for bit, as if the program had just started there.

**Two of everything.** While one history image is read, the next is written.
They alternate from frame to frame. That is not the same as the frame slot:
slots exist because the CPU must not overwrite what the GPU still reads,
whereas here each frame needs precisely what the one before it wrote. A
barrier makes it wait for that.

**Textures.** The GPU chooses a texture's level of detail by how far apart
neighbouring pixels lie on it. In a half-size picture they are twice as far apart, and the
texture would be read one level too coarse for the final picture. So
log2(render width / output width) is added: -1 at half size.

**What 16 bits cost.** History is stored as 16-bit floats, with steps of up
to 0.1 % of a value. Standing still, a new frame has a share of 3 % in the mean.
If it differs from the mean by less than about 1.7 %, the mean should move by less than half a
step, is rounded back to where it was, and the difference never closes. On screen that is at
most about 2 of 255 steps.

## In our code

Where each frame looks inside its pixels:

{{code: src/base/motion.cpp#jitter}}

The two cameras, now and a frame ago, without the large numbers of the world, and the motion that follows from them:

{{code: src/base/motion.cpp#motion-camera}}

{{code: src/base/shaders/motion.slang#motion-vector}}

`came` is for objects that move by themselves, the subject of [another
chapter](../06-moving-worlds/02-the-past-of-moving-things.md).

The filter itself knows nothing about images, only about "the colour at this
pixel". That is what lets a test run it without a GPU.

{{code: src/base/shaders/taa_core.slang#resolve}}

Was something in front a frame ago?

{{code: src/base/shaders/taa_core.slang#disocclusion}}

The curve that reads the history, and the space in which colours are averaged and compared:

{{code: src/base/shaders/taa_core.slang#catmull-rom}}

{{code: src/base/shaders/taa_core.slang#weighted-space}}

And the pass around it, with its two images that take turns:

{{code: src/base/taa.cpp#evaluate}}

In the model scene, everything before the upscaler sees a smaller, shifted
frame; without an upscaler it sees the frame itself, and the pictures are
the old ones.

{{code: src/scenes/model/enlarging.cpp#render-size}}

## Checking it

A still screenshot says nothing about any of this, so the camera can follow
a rule:

    vkplay --model assets/models/motion_scene.gltf --path orbit:0.3,4 --frames 40 --set upscaler=1 --set scale=0.5 --screenshot x.png

`motion_on_cpu` and `gpu_motion` compare jitter, motion and signs with
double precision; the second also draws a triangle and the sky.

`taa_on_cpu` and `gpu_taa` feed the filter from a small world calculated
exactly, and compare the result with 169 samples per pixel averaged by the
same curve. Error in steps of 255, root mean square over the picture, from
the CPU run:

| | One sample per pixel | Full size | Two thirds | Half |
|---|---|---|---|---|
| Standing still, 64 frames (half: 96) | 12.4 | 2.2 | 2.3 | 2.2 |
| Walking and turning, 40 frames | 12.4 | 5.0 | | 9.0 |
| Past a post, 24 frames | 12.4 | 4.1 | | 6.9 |

Standing still, half size ends as good as full size in this small world: it
only takes longer to get there. In motion it does not, and in the real renderer
not even at rest: there it is off by about twice as much, as the table further down
shows.

One number for the whole picture hides a trail behind the post, so the worst
tile of 16x16 pixels is compared with the picture without anti-aliasing as
well. Deliberate mistakes (`--set break=N`) prove that each test would
notice:

| N | Mistake | Noticed by |
|---|---|---|
| 40 | motion with the wrong sign | walking |
| 41 | jitter left in the motion | standing still, walking |
| 42 | history never rejected | past the post |
| 43 | history kept after a cut | cut |
| 44 | half a pixel off | standing still |
| 45 | jitter forgotten when placing samples | standing still, enlarged |
| 46 | jitter forgotten in the rays | rays against rasterizer |
| 47 | no texture bias | standing still, half size |
| 48 | plain average | glint |

The tests `taa_*` repeat most of this in the real renderer against a
picture four times as large each way.

In the real renderer, at 640x360 on the RTX 2000 Ada, against a picture with
16 times as many pixels. The error is a root mean square in steps of 255; in
brackets, as a share of the error without anti-aliasing. DLSS (only on NVIDIA GPUs) sees the same inputs:

| | None | Ours, full size | Ours, half | DLSS, full size | DLSS, half |
|---|---|---|---|---|---|
| Standing still | 7.06 | 1.49 (0.21) | 2.89 (0.41) | 4.78 (0.68) | 4.75 (0.67) |
| Walking and turning | 6.94 | 6.39 (0.92) | 11.58 (1.67) | 4.99 (0.72) | 5.56 (0.80) |
| Past a post | 7.04 | 5.08 (0.72) | | | 5.49 (0.78) |

Standing still ours is closer to the average, because it is an average; DLSS
sharpens. In motion, from a quarter of the pixels, DLSS makes half our error.

The same on an RTX 3080, a card one generation older:

| | None | Ours, full size | Ours, half | DLSS, full size | DLSS, half |
|---|---|---|---|---|---|
| Standing still | 6.29 | 1.74 (0.28) | 2.74 (0.44) | 5.02 (0.80) | 5.22 (0.83) |
| Walking and turning | 6.21 | 6.34 (1.02) | 11.42 (1.84) | 5.13 (0.83) | 5.63 (0.91) |
| Past a post | 6.29 | 5.02 (0.80) | | | 5.63 (0.90) |

In motion our errors are the same as before, and still every share is worse, because what they are divided by has
changed: without anti-aliasing the error is 6.29 instead of 7.06. The two cards filter textures differently. In the part of the still picture
shown below, 84 of 100 pixels are the same on both to the last bit, and all others lie on the borders
between the squares of a texture. Vulkan leaves it to the maker how anisotropic filtering chooses and weighs its
samples, and evidently NVIDIA does it differently from one generation to the next.

The same freedom makes the tests `taa_still_*` fail on the Intel GPU, although it draws the same picture: standing still, ours
leaves 1.65 at full size (0.24) and 2.83 at half (0.41). The yardstick of these tests is a picture four
times as large whose textures are read two mip levels coarser (`mip_bias=2`), and Intel's comes out much more
blurred. A trial on the RTX 3080 shows how much hangs on it: with a yardstick read at `mip_bias=1.5` the share of
the same picture is 0.41 instead of 0.28. The limits of the tests therefore lie above the numbers of both NVIDIA
cards; the smallest share that any of the mistakes reaches is 1.1.

{{figure: figures/05-anti-aliasing.png}}

    vkplay --model assets/models/motion_scene.gltf --camera 0,1.2,1.5,4,-8 --size 640x360
        --frames 96 --set tonemapper=2 --screenshot x.png
    (middle: the same with --set upscaler=1 --set scale=1, right: with scale=0.5)

What history does when nobody asks whether it is still right (mistake 42):

{{figure: figures/05-trail.png}}

    vkplay --model assets/models/motion_scene.gltf --camera -0.4,1.2,1.5,4,-8 --size 640x360
        --path move:0.02,0,0 --frames 24 --set tonemapper=2 --set upscaler=1 --set scale=1
        --screenshot x.png       (right: with --set break=42)

**A scene of our own.** From here on we measure in *the dyer's court* as well. It is made by
a program of ours, so that its pictures may be published: a yard with a pool, and beside
it, behind arches, a covered passage. In there a copper vat stands over glowing coals, below
lanterns and a neon sign. In the yard light is simple, in the passage it is not.

{{figure: figures/05-court.png}}

    vkplay --model assets/models/showcase/showcase.gltf --camera 4.853,1.65,2.749,63.75,-3
        --set sun_azimuth=62 --set sun_elevation=60 --set sun_size=0.53 --set exposure=1.5 --set time=1
        --set renderer=1 --set fast=1 --set bounces=3 --set samples=3000 --screenshot x.png

GPU time in milliseconds (median of 200 frames, the court at 1920x1080
with a moving camera, one shadow ray per pixel, RTX 2000 Ada):

| | G-buffer | Light | Upscaling | Frame |
|---|---|---|---|---|
| no upscaler | 0.81 | 1.27 |  | 2.17 |
| ours, full size | 0.84 | 1.39 | 0.60 | 2.94 |
| ours, half | 0.48 | 0.34 | 0.49 | 1.45 |
| DLSS, full size | 1.25 | 1.38 | 1.92 | 4.68 |
| DLSS, quality (1280x720) | 0.89 | 0.63 | 1.84 | 3.54 |
| DLSS, performance (960x540) | 0.73 | 0.40 | 2.32 | 3.52 |

Upscaling pays when the light is expensive. Here it is cheap, and DLSS costs
more than it saves; with path-traced light it is the other way round.

In noisy light our filter once did nothing at all: it took the noise for changed light and forgot the past in
every frame. [The past of moving things](../06-moving-worlds/02-the-past-of-moving-things.md#checking-it) tells how that was cured.

## What went wrong

**A mistake that hardly mattered.** Forgetting the jitter when placing the
samples (45) was expected to ruin the still picture. At full size the error
rose from 2.0 to only 2.6: averaged over all shifts, samples assigned to the
middle of their pixel give a slightly wider filter and nothing worse. When
enlarging, the error was 6.9 and 10.2 instead of 2, because there the
position decides which output pixel a sample belongs to. The test now looks
for it where it does harm.

**Half the samples hide a trail.** Never rejecting history (42) is plain to
see at full size: the worst tile is 23 steps worse than without any
anti-aliasing. At half size the ordinary error just beside the post is
already as large, and the same test could not tell the two apart. It is only
made at full size.

**Two settings that made no difference.** Trusting moving history twice as
far, or clipping it less tightly (2 deviations instead of 1.25), was
expected to trade trails for smoothness. The errors of the whole pictures
changed by at most 0.7 steps, the larger changes all for the worse. The
tight values stayed.

**Bent squares.** At half size and turning quickly, the chequered wall behind
the thin ropes came out bent. Each pixel takes its motion from the nearest
surface among its neighbours, so that edges stay whole. Next to a rope that
is the rope, which moves differently from the wall behind it, and at half
size the neighbourhood reaches twice as far into the wall. The simulated
world has no ropes and did not show it. It is not solved: the limits of the
tests `taa_moving_*` say what is, and DLSS does not have the problem.

**The wrong culprit.** Mistake 43 keeps the history after a cut, and the test
for it failed on the first real run: "no difference found". The camera also
jumped 10 cm upwards in that test, so the explanation seemed clear: every depth
differs, the depth test throws the old picture away, the mistake cannot show.
The jump was changed, the test failed again. Only then were the two pictures
of the *first* test compared: they had differed by up to 110 steps all along.
The test waited for the word "differ", and `cmake -E compare_files` prints
nothing; it only returns 1. An explanation that sounds right is still a guess
until the thing it explains has been looked at.

**A wall like linen.** The walls of the court are painted by our own program: a coat of limewash with brush marks, stains and pits. For
the marks it took noise and stretched it, ten times as long as wide. But this kind of noise is made on a grid, and is zero wherever the grid has a point. Stretched
along the edges of the picture it shows that grid: fine lines every 28 mm, across and down. From four metres the plaster looked like
woven cloth. We had looked at this wall hundreds of times, to judge light, and it took somebody who was asked "what does a
visitor notice?" to see it. The brush now moves as a brush does: spots of noise are smeared for 17 cm along a way that wanders, once
down and once across, and the upper coat covers the lower one in patches.

{{code: tools/showcase_textures.cpp#brush}}

A test should see such a thing before a visitor does. Lines at even distances are a beat, and a beat can be measured: for every row of the
picture we ask how much it differs from the rows around it, and then how much of that goes up and down in one even rhythm. In the old
picture it was 13 %, now 3.

{{code: tools/check_showcase.cpp#grid}}

## Try it yourself

**1. What has gone wrong?** The camera walks to the right here, 2 cm in each frame. Look at the ground, at the wall and at the post, and make the same picture without `break` to compare.
Which of the three parts is broken: the jitter, the motion, or the question whether the history still holds?

    vkplay --model assets/models/motion_scene.gltf --camera -0.4,1.2,1.5,4,-8 --size 640x360 \
        --path move:0.02,0,0 --frames 24 --set tonemapper=2 --set upscaler=1 --set scale=1 \
        --set break=40 --screenshot x.png

**2. A thin rope.** A white rope (1), one pixel wide and seen from the end, crosses black ground (0): of nine current colours only the middle one is white. Work out the mean and the standard deviation of the nine.
How many deviations is the rope away from the mean? And what is left of it in the history if everything beyond 1.25 deviations is pulled back?

### Answers

**1.** The motion: its sign is wrong, so each frame fetches the past from the wrong side, as far off as the thing has moved, twice. What is close moves by many pixels, and the ground at our feet is drawn out into streaks.
The wall is far away, hardly moves on the screen, and stays sharp.

**2.** The mean is 1/9 = 0.11, the deviation √8 / 9 = 0.31, and the rope is √8 = 2.83 deviations away. That is the most that nine numbers allow, and why a limit of 3 cuts nothing off at rest. With 1.25 only 0.50 is left:
in motion a thing one pixel wide loses half of its light in the history, though nothing is wrong with it.

## Further reading

- Brian Karis, "High Quality Temporal Supersampling", SIGGRAPH 2014 course
  "Advances in Real-Time Rendering in Games"
- Marco Salvi, "An Excursion in Temporal Supersampling", Game Developers
  Conference 2016
- Lei Yang, Shiqiu Liu, Marco Salvi, "A Survey of Temporal Antialiasing
  Techniques", Computer Graphics Forum 39(2), 2020
- John Halton, "Algorithm 247: Radical-inverse quasi-random point
  sequence", Communications of the ACM 7(12), 1964
