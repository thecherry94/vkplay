# The past of moving things

## Why

One path per pixel is mostly noise. The picture is calm only because each
pixel remembers its last frames: our
[upscaler](../05-real-time/01-motion-and-history.md), our
[denoiser](../05-real-time/05-denoising.md) and NVIDIA's networks all live on
that. To remember, a pixel has to find its own past, and until now that
question had a simple answer: only the camera moves.

If a thing moves and nobody says so, one of two things happens. Either its
past is looked for in the wrong place, and it leaves a trail. Or the past is
found, taken for something else, and thrown away, and the thing is noisy for as
long as it moves.

## The idea

One more thing to know per pixel: **how far the point seen there has come by itself
since the last frame**, in metres, in the world. Everything else follows. The
place a point had before is its place now, plus the camera's step, less the
way the point has come.

It answers both questions that history asks. *Where on the screen was this?*
Project the old place. *Is what I find there the same thing?* Compare with
the depth the old place had.

{{diagram: diagrams/moved-depth.svg}}

The second is easily forgotten, because the first alone looks right for
anything that moves across the picture. It fails for what comes nearer or
goes away: the drawing's post is found at the right place, but at a depth
that, as far as the renderer knows, belongs to something else.

## The details

**The difference, not the old place.** The usual way hands every object its
previous matrix, and the shader transforms each corner twice. Ten kilometres
from the origin a 32-bit float is accurate to a millimetre, and the
two transforms round separately for every corner. We subtract the matrices
instead, once, on the CPU. A corner times that small matrix is the way it
has come: all corners agree about it, and for what stands still it is exactly
0.

**One more image.** Beside the six colour images the rasterizer writes there
is a seventh, `moved`, with four 16-bit floats per pixel. It is cleared to zero, and only
things that can move write it, after everything that stands still has been drawn. A scene in which nothing can move does not
have the image, and its shaders do not ask.

**Tolerance hides mistakes.** The denoiser forgives a deviation of 1 % of
the distance, because depth is never exact. A box that moves at one metre per
second comes 17 mm per frame; seen from three metres, 30 mm are forgiven. So a denoiser that knows nothing of movement looks fine until
something is fast.

**In a mirror** the image of a thing moves in its own way. If the mirror
itself moves, only the part of its movement along its normal counts: a mirror
that slides within its own plane shows the same picture, one that comes
nearer by 1 cm brings the image nearer by 2. Things *seen* in a mirror move as
well, and their image with them, mirrored. For water and other smooth surfaces the ray that finds them tells how far
they have come ([Looking through mirrors](../05-real-time/11-mirrors.md#the-details)). In rougher ones, brushed metal or a
wet road, no single ray says what is seen, so there their past is still looked for where a still thing's would be, and refused
if it does not fit.

**The reference starts again.** Its sum is only right if every sample shows
the same scene. As soon as one matrix has changed, the sum is thrown away.
That is why a finished picture of a moving scene needs the clock held:
`--set time=1.3`.

**Shadows have no motion vector.** The shadow of a moving thing glides over a
floor that stands still. The floor's own past is found, and it says "lit". Our
upscaler refuses an old colour that is unlike the nine new ones around it. On a
plain floor that is enough. On a grainy one no single colour is unlike the
others, and the shadow fades in over dozens of frames. But grain cancels out in a mean, and
a shadow does not. So the mean of 16 pixels is compared with the mean of
the same place in the old picture. If the two differ by more than the grain and a
little flicker explain, the past counts for less, down to nothing. The same
helps where a moving thing has just uncovered something, and with the light of
a moving lamp. Our denoiser does not need this for the sun, whose shadows it filters apart: in the
same shadow its light is within 7 % of the truth. The soft shadows of lamps it brings late, and so do all others.
[Shadows on time](03-shadows-on-time.md) is about those, and gives them a motion vector after all.

**A shadow or only noise?** What counts as "a little"? Light from few paths wavers even
after filtering, and the past is there to calm it. In a puddle that mirrors lamps the noise is
many times the fixed limit. Whoever takes that for changed light forgets the past in every
frame, and then nothing calms it any more. No single number is right for the puddle and for the
plain wall beside it. But the two differ in how they change. Noise swings around the past, up
in one frame and down in the next. A shadow goes one way, and when the past has been given up
for it, all is quiet again. So each pixel remembers two numbers, how far the light has lately been above the past, and
how far below, each as a mean of about eight frames. The *smaller* of the two is what is usual
here: large in noise, nearly nothing after a shadow, however dark it was. The past is
given up only for a change eight times as large, or beyond the fixed limit, whichever is more.

Two details make it reliable. A mean of eight frames is itself uncertain, so four neighbours are
asked, two pixels away. And the smaller number is taken
in each of them *before* they are averaged: at the edge of a shadow one neighbour has gone up and
another one down, which would look like noise.

All of this is about areas and not about pixels. So it is a small pass of its own, at half the size of the
rendered picture, whose result the upscaler reads interpolated. Each of its pixels looks at 4 x 4 of the rendered ones.
Four reads of the old picture, each in the corner between four pixels, are the mean of the same 16. The pass keeps
four bytes per pixel, and it only runs in scenes where something can move.

**Fog.** Its memory of up to 32 frames asks whether there was as much
fog and whether sun, sky and lamps are still the same, but not what stands in their way. Where a moving thing cuts a beam of light, the dark part of the beam follows
late.

**Light that glides.** When a lantern sways, the light on the wall changes by very little
from frame to frame. Our denoiser compares a slow mean of 32 frames with a fast one of six to [find
old light](../05-real-time/05-denoising.md#the-details),
but it waits until a change is certain, and so small a one is not. The slow mean
goes on, and the light is a third of a second late: shadows trail behind their
lantern. So where things move, the slow mean is also pulled towards the fast one before
anything is certain, by a fifth of the way per frame at most. What pulls is the
mean of 25 pixels, and only their common level is changed. Chance pulls to and fro and cancels
out over the frames. A real change always pulls the same way.

**Lamps that move.** Paths choose lamps from a [list](../05-real-time/08-choosing-lamps.md)
that holds their corners as places in the world. For a lamp that has moved on, rays would
still be sent to where it was. So the corners must follow. Moving instances are the last ones
of the scene, and the list is in the order of the instances: what moves is the end of the
list, in one piece. It is worked out anew in every frame and travels to the GPU with the
places of the things.

How often a lamp is chosen is in a table, and the table stays. But every weight asks for
the chance *per square metre*. A lamp that grows to twice its area is chosen as often as before,
so each square metre of it half as often. That number is worked out anew as well. A lamp that has
shrunk to nothing gets 0, and nobody takes it.

What the table knows about *near* lamps gets older: each [region of the
scene](../05-real-time/10-one-ray-for-all-lights.md#the-details) prefers
the lamps that were close to it when the scene was loaded. For a lantern in the wind that stays
true. Where a lamp has travelled across the room, the choice only fits less well. The light
is right all the same, because whoever weighs asks the same table as whoever chooses.

## In our code

The rasterizer finds the way of each corner, blends it across the triangle
and writes it down:

{{code: src/scenes/model/model.slang#moving}}

The motion vector:

{{code: src/base/shaders/motion.slang#motion-vector}}

The upscaler asks whether something stood in front:

{{code: src/base/shaders/taa_core.slang#disocclusion}}

And whether the light has changed on something that stood still:

{{code: src/base/shaders/taa_core.slang#light-changed}}

The denoiser does the same with planes, and follows mirror images:

{{code: src/base/shaders/denoise.slang#same-surface}}

{{code: src/base/shaders/denoise.slang#mirror-history}}

{{code: src/base/shaders/denoise.slang#mirror-motion}}

The end of the list of lamps, where it is now:

{{code: src/base/moving.cpp#moving-lamps-step}}

## Checking it

A picture of the light hardly shows whether history was used: outdoors there
is little noise. The number of frames in each pixel's mean shows nothing
else:

    vkplay --model assets/models/moving_scene.gltf --camera 0.3,1.3,0.6,0,-6 --set renderer=2 --set view=15 --set animate=4 --set fast_roulette=0 --frames 24 --screenshot x.png

{{figure: figures/06-frames-in-the-mean.png}}

Above, the right picture: the front of the sliding box and the growing cube are
as white as the wall behind them. The grey trail is the background that the
box has just uncovered, and has to be there. In the middle the denoiser is
not told of the movement (mistake 106), and surfaces that move in the
direction they face, like the box's left side, start again in every frame. Below, motion vectors point the
wrong way (108).

Between two runs with different random numbers these pictures differ by 0.6
of 255 steps, with a mistake by 5.5 (106) to 27 (108). So one limit
separates them without doubt: `moving_cpu_frames_*` on the CPU,
`moving_gpu_frames_*` in the renderer.

The filters are tested alone as well, on small worlds that are calculated
exactly, with a post and a floor that move:

| | right | mistake |
|---|---|---|
| `taa_on_cpu`: noise left inside a post that goes away | 4.8 % | 11.9 % (105) |
| `taa_on_cpu`: light where a shadow has just come | 0.9 % off | 28.8 % off (105) |
| `taa_on_cpu`: the same, rendered at half the size | 2.9 % off | 37.6 % off (105) |
| `taa_on_cpu`: a post slides past, half the size, worst place, in steps of 255 | 2.0 | 9.4 (108) |
| `taa_on_cpu`: lamps met by chance, how much blocks of 8 x 8 pixels change from frame to frame (0.17 % where nothing can move) | 0.22 % | 2.70 % (176) |
| `taa_on_cpu`: the same, rendered at half the size (0.27 %) | 0.52 % | 5.96 % (176) |
| `denoiser_on_cpu`: noise left on a post that goes away, in units of light | 0.12 | 1.73 (106) |
| `denoiser_on_cpu`: stripes seen in a floor that sinks | 0.27 | 0.42 (106) |
| `denoiser_on_cpu`: the same in water, without noise and filter | 0.18 | 0.46 (106) |

**Noise taken for changed light.** What the memory of the usual swings brings shows in the puddles of the [night
lane](../05b-air-fire-water-glass/01-a-street-at-night.md). Lamps are met there by chance, and averaging frames should calm them, as it
does in the court: there *swim*, the [noise that crawls](../05-real-time/05-denoising.md#why), falls behind our upscaler from 0.27 to 0.05
steps of 255. In the lane it did nothing, even while everything was held still. A lamp that is met in this frame and missed in the next is far
beyond the fixed limit, so the past was forgotten every time:

| swim, camera at rest | no upscaler | ours | ours, without this question (105) | DLSS |
|---|---|---|---|---|
| puddle under the lamps | 1.01 | 0.85 | 0.09 | 0.14 |
| puddle with the neon sign | 0.94 | 0.96 | 0.11 | 0.17 |

`test_taa` had asked for light that wavers by 4 % only. Now it also has lamps that are met by chance (176 in the table above). In the
renderer, together with [calmer mirror images](../05-real-time/11-mirrors.md#checking-it) that came at the same time:

| swim behind our upscaler | before | after |
|---|---|---|
| puddle under the lamps, camera at rest | 0.85 | 0.25 |
| puddle with the neon sign, camera at rest | 0.96 | 0.38 |
| walking past the puddle under the lamps | 1.17 | 0.86 |
| walking up the lane | 1.09 | 0.75 |
| turning towards the mender's shop | 1.08 | 0.91 |

(640x360, `renderer=2`, `time=2`, the lane with the walker, pairs of films with different seeds, 16 frames after 48.) It costs 0.16 ms where
the picture is rendered at full size (0.57 before, 0.73 after, at 1920x1080) and 0.06 ms at two thirds of it.

**Trails** are what somebody would see first: a pale copy of a thing where it was a
moment ago. To measure one, we film a moving scene and then hold the same moment still for
as long, with the same renderer. Whatever a filter does to a scene at rest is in both
pictures. What is left is the fault of movement. A third picture holds the moment 15
frames earlier, and the question becomes a simple one: if the film were a mixture of
"now" and "then", how much "then" would be in it?

{{code: src/scenes/model/check_trails.cpp#trail-share}}

Everything moves four times as fast as usual. In the moving scene our denoiser leaves
0.2 % of the past, and at the worst place, the edge of a sun shadow, 8 %, which are 3 of
255 steps (`trails_cpu_room`).

**How late is the light?** Gliding light changes no pixel by much, so it is judged in blocks of
8×8 pixels, where noise hardly counts. If a sixth of the light of 15 frames ago is still in the film,
the light is two and a half frames late.

{{code: src/scenes/model/check_trails.cpp#late}}

In the dark room with two lamps, one gliding along, everything at its own speed (`trails_cpu_lamps`):

| | frames late | light off by | swim |
|---|---|---|---|
| waiting until it is certain (106) | 19.0 | 3.8 steps | 0.13 |
| the same, but satisfied with half the certainty | 12.6 | 2.6 | 0.19 |
| pulled gently | 10.9 | 2.2 | 0.17 |

In the [night lane](../05b-air-fire-water-glass/01-a-street-at-night.md),
where there is far more noise, the pull raises [swim](../05-real-time/06-judging-moving-pictures.md#the-details)
from 1.14 to 1.18, half the certainty to 1.22. For a lamp
four times as fast, the pull is no help: 6.4 frames instead of 5.8, because a change that
is met half way is recognised later as certain.

The lanterns of the night lane sway so gently that nobody would have seen the difference: about half a
step of 255 in a quarter of a second, no more than the noise. The pull is for scenes in which light
really travels.

The umbrellas of the night lane show both. Around them, where the sky has just come into
view, nothing is left of them. But the lamps shine on cloth that swings. That light is remembered where
it was *on the umbrella*, while in truth it
glides over it: 10.5 % of the past was left on the CPU before the gentle pull existed, about 5 steps
of 255.

Behind the upscalers, on the RTX 2000 Ada (`trails_gpu_*`, 640×360, four times as fast):

| Of the past is left | moving scene | with a mistake | below the umbrellas |
|---|---|---|---|
| our upscaler | 1.2 % | 4.1 % (105) | 1.5 % |
| DLSS | 3.0 % | 3.9 % (101) | 1.7 % |
| Ray Reconstruction | 1.7 % | 2.8 % (101) | 4.5 % |

No thing leaves an outline behind. What is left, up to 47 % within one tile, are the front edges
of sun shadows on the ground. They have no motion vector and are about two frames late.

Two lamps in the dark, one of which glides past the other: in the renderer its light on the
walls is 16.0 frames late with our denoiser and our upscaler, 22.1 without the pull (106), and 6.2 with Ray
Reconstruction. Worst is a metal ball in this scene. Its roughness is 0.3, so it is not looked
through, and nobody knows how the things seen in it move. The lamp's mirror image follows late: a quarter of a second later, up to
80 % of the old one are still there. (With Ray Reconstruction that has changed: it is now told how mirrored things move, in
rough surfaces too, see [Looking through mirrors](../05-real-time/11-mirrors.md#checking-it).)

`motion_on_cpu` compares motion vectors with double precision, half of the
points with a movement of their own of up to a tenth of their distance: the
worst is off by 0.0003 pixels, 10 km from the origin as well as at it.

| N | Mistake | Noticed by |
|---|---|---|
| 101 | nothing has ever moved | `moving_things`, `moving_cpu_frames_101` |
| 102 | the way of two frames instead of one | `moving_things`, `moving_cpu_frames_102` |
| 105 | the upscaler ignores it | `taa_on_cpu`, `taa_break_105_things` |
| 106 | the denoiser ignores it | `denoiser_on_cpu`, `moving_cpu_frames_106` |
| 107 | the reference goes on adding up | `moving_gpu_sum_107` |
| 108 | motion vectors with the wrong sign | `taa_on_cpu`, `moving_cpu_frames_108` |
| 109 | lamps that move are in the list, at their first place | `path_cpu_moving_lamps_*`, `moving_cpu_lamps_109` |
| 176 | the upscaler takes noise for changed light | `taa_on_cpu` |
| 170 | still parts with holes are drawn after what moves | `moving_cpu_slat_170`, `moving_gpu_slat_170`; the order itself: `moving_things` |

On the RTX 2000 Ada, 90 of the 92 tests of the first run passed. The two others
are the first two stories below, and pass since their repair. With DLSS the same
shadow keeps up as well as the test asks (`moving_gpu_dlss_things`).

**What it costs.** `cmake -P scripts/measure-moving.cmake` lets a crowd of things turn,
and beside it shows the same things standing still. RTX 2000 Ada, real-time paths at
960×540, shown at 1920×1080, medians in milliseconds
(two numbers: two runs):

| Things | copy and build | whole frame, moving | standing still |
|---|---|---|---|
| 20 | 0.058, 0.060 | 3.00, 3.09 | 2.75, 2.99 |
| 20, with Ray Reconstruction | 0.065 | 5.56 | 5.41 |
| 100 | 0.085 | | |
| 400 | 0.103 | 2.93 | 2.81 |
| 1600 | 0.163 | | |

Eighty times as many things take not quite three times as long. The frame as a
whole grows by 0.10 to 0.25 ms: beside the build there are the seventh
image, the extra reads, and rays that have to place the triangles they hit. (Two runs with the same 20
things at rest are 0.24 ms apart, so this is rough.)

Where nothing moves, nothing may cost more. The night lane, with the program from
before and with this one, in turns: 9.746 and 9.731, 9.744 and 9.771 ms. In a third round, 9.746 and
9.972, every pass was slower, also those that nobody had touched: something else was using the machine.

## What went wrong

**A leaf that ran along.** What stands still does not write `moved`: it is zero there anyway. That is only
true as long as nothing has written it before. Parts with holes were drawn last, all of them, the
still ones too. So a still leaf in front of a moving thing covered its colour and its depth, but not its
movement. A review found that by asking which pass leaves which image alone. Now everything still is
drawn before anything that moves. In `moving_scene` a slat stands still in front of things that move, and 170
brings the old order back.

**And a test that proved nothing.** The first test for it had the slider pass behind the slat, and we wrote
here that the filter then looks for the leaf's past in the wrong place. On the GPU the pictures with and without the
mistake were equal to the last bit. The *place* comes from the motion vector, which was right all
along. `moved` only says how far away the surface must have been, and that is compared across the surface, with
1 % of the distance forgiven. The slider moves along the slat, so nothing was refused. The
box behind it that grows towards the camera does it: the slat loses its past exactly where the
box is hidden behind it, 28 of 255 off instead of 0. For a leaf two metres from the camera
something behind it must come nearer by 2 cm per frame, 1.2 m/s. In our own scenes nothing with
holes stands in front of anything that moves, so nobody can have seen this mistake. A test needs the
mistake switched on once before it is believed, and an explanation too.

**A shadow that came too late.** The first run on a GPU found what this chapter had
only mentioned: in the shadow of the sliding box the picture was 21 to 30 % too
light, and just beside it right to 2 %. The test said no more than "9.34 worse
than without anti-aliasing, 8 allowed", and nobody had known what to allow. The
limit could simply have been raised. Instead the test learned to say *where*: in
the 32 x 32 pixels behind the box. A test on the CPU then showed the same,
28.8 %, and the comparison of means brought it to 2.9 %.

**Cheaper, and better for it.** The first version that told noise from shadows did so for each rendered pixel, with
the means of nine. It halved the swimming in the puddles and cost 0.27 ms at 1920x1080, since it read the
same nine pixels that the upscaler reads anyway. At half the size it has a quarter of the pixels to do. That was meant as
a saving, and one would expect to pay for it with coarser edges. But 16 pixels have a steadier mean than nine, so
the limits could be halved, and everything became better at once: a shadow that has just come is 0.9 % off instead of 2.9,
and the noise that is left is 0.22 % instead of 0.54. Work saved is not always quality lost. It
depends on how large the thing is that one is looking for.

**Textures instead of light.** Another test compared the light of the GPU with
that of the CPU. The error was 19 steps of 255, where other random numbers
make a difference of 1. Yet on the moving boxes, which are plain, it was 0.2
and 0.5. All the rest was texture: the rasterizer reads it filtered, the
stand-in on the CPU does not. For still scenes the same test uses a room
without textures, and a comment there says so. Now the light is compared before
it meets the material.

**A limit missed by a hair.** That first version passed its test on the CPU, 0.47 % with 0.54 allowed, and failed on the card, at
0.54. It was tempting to raise the limit and be done. But a filter that is a formula must give the same on both. The
difference was the image in which the two swings are kept: four bytes for three numbers, so 6 or 5 bits each, and the
card cuts off the rest. A mean that is renewed by an eighth in every frame loses a little each time, and comes out
some per cent too small. The CPU had kept them exactly. Since its test cuts off the same bits, both give the same numbers to
the last digit shown, and *then* the limit was given room.

**A mistake that made the picture better.** The first test for 105 compared
whole pictures of a post that goes away. With the mistake the error was 4.37,
without it 4.63. History thrown away means fresh samples, and at the edges
of a moving thing those are closer to the truth than old ones; the edges
decide the error of the whole picture. What is lost is the calm *inside*. The
test now looks only there, at a post with noise on it: 4.8 % against 11.9 %.

**A test that saw nothing.** The same happened with the denoiser. In the
moving scene, outdoors and with little noise, the error of the light was
between 1.6 and 1.9 steps for the right version and for three broken ones alike.
The test compares the number of frames in the mean instead, with everything
moving four times as fast.

**A trail that was none.** The first check for trails looked at one film of the
night lane and announced: 42 % of the old picture is left behind an umbrella. Enlarged,
there was nothing behind it. A filter's noise comes in patches several pixels wide, and the
121 pixels it had judged held only a handful of them, which by chance looked
more like the old picture than like the new one. Now there are at least three films with random
numbers of their own, and if their answers lie too far apart the check says "too noisy, this says
nothing". With late light it fell into the opposite trap. Where no light had changed it reported "0.0
frames late, give or take 0.1". Now it asks first whether the light has changed at all.

**Half a mirror.** The first draft moved the mirrored image with the mirror's
own movement, as if it were painted on. In the floor that sinks, that
left an error of 0.24; doubling the part along the normal gave 0.21. (With
the denoiser as it was then.)

**One image too many.** The denoiser gets its images as push descriptors, and
Vulkan promises only 32 of those. It had 26 of its own beside the 6 of the
G-buffer: exactly 32. `moved` was the thirty-third. The compiler does not count, and no
test without a GPU can notice. It was found by reading, before the first run.
Now `moved` shares its number with an image that only later passes read, and
the program counts.

**Light from an empty place.** The list of lamps and the things that move were
built at the same time, each without the other. Put together without a further
thought, they gave a picture of two lamps, one of which had slid away, with
35 % too much light. Rays were aimed at the place where that lamp had been,
found nothing in the way, and brought its light. Others met the lamp by chance
where it was now, and brought it again, a little weaker, because somebody
seemed to be aiming at it already. For a day the way out was to leave all lamps that can
move out of the list. Whoever hits a lamp that is not in it counts all of its light, so the
picture was right, and as noisy as before there was a list. With the corners brought up to
date, one path has 14 times less variance in this scene (0.52 instead of 7.4).

**The last look was needed after all.** While moving lamps were still left out of the list, the
last surface of a path learned to ask the list for a lamp instead of sending one more ray, a [saving
that is gone again](../05-real-time/10-one-ray-for-all-lights.md#what-went-wrong). That spared
the only ray that could have met a lamp that moves. With two surfaces per path, 3.9 %
of the light in the scene with two lamps were gone. Neither change was wrong
by itself, and git merged them without a word.

**Stripes in the wrong direction.** Water that sinks takes its picture along,
twice as far. The test for that said that the correction made things worse:
an error of 0.112 with it, 0.076 without. The world of that test has upright
stripes on the wall, and the picture moves up and down, along them. A wrong
place costs nothing there, and the right one lies between two pixels, where
reading blurs a little. With stripes that lie, across the movement, it is 0.18
with the correction and 0.46 without.

## Try it yourself

**1. Who has a past?** White is a pixel with a long memory, black one that has just begun. The first picture is as it should be, and a box slides over the floor in it. Which strip has to be grey? Then run it with `break=101`: nothing has ever moved, say the motion vectors. Which parts of the moving things will lose their past, and which will keep one, but a wrong one?

    vkplay --model assets/models/moving_scene.gltf --camera 0.3,1.3,0.6,0,-6 --size 640x360 --frames 24 \
        --set renderer=2 --set view=15 --set fast_roulette=0 --screenshot x.png

### Answers

**1.** The floor behind the box, which it has just uncovered. With mistake 101 the front half of the box is grey as well: where it has just arrived the past shows floor, and that is refused. The box that grows gets dark edges for the same reason. But the rear half of the sliding box stays white. There was box here a frame ago as well, only another part of it.
It is taken over without a question, and on a box with a picture on it that would be a smear.

## Further reading

- NVIDIA, *DLSS Programming Guide*: motion vectors of moving objects
- L. Yang and others, *A Survey of Temporal Antialiasing Techniques*,
  Eurographics 2020
- D. Zhdan, *ReBLUR: A Hierarchical Recurrent Denoiser*, Ray Tracing Gems II,
  2021: following what mirrors show
