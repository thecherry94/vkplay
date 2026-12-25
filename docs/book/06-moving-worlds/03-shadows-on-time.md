# Shadows on time

## Why

Somebody walks past the bar in the [night lane](../05b-air-fire-water-glass/01-a-street-at-night.md), and their shadow glides
over its front. Or rather, it should. In our picture it follows them like a dog on a long lead: a quarter of a second after
the shadow has left a place, most of the light that belongs there is still missing.
(How somebody learned to walk comes [two chapters later](05-somebody-walks.md). Here only the shadow counts.)

{{figure: figures/05-late-shadow.png}}

    vkplay --model assets/models/night_alley/night_alley_walker.gltf --environment assets/models/night_alley/night_sky.hdr
        --camera 0.75,1.45,0.2,48,-14 --size 1280x720 --frames 46 --set sun_strength=0 --set exposure=1.3
        --set renderer=2 --set upscaler=3 --set quality=1
    left:        --set moving_shadows=0 --set time=7 --set time=-1@1
    right:       --set moving_shadows=1 --set time=7 --set time=-1@1
    held still:  the same with --set time=7.75 instead

The paths are not to blame. Without a filter the light is right in every frame, and nothing but noise.
The delay comes from what removes the noise: the [denoiser](../05-real-time/05-denoising.md) and the [upscaler](../05-real-time/01-motion-and-history.md)
both show a mean over many frames, and in a mean of the past there is no shadow yet.

[The past of moving things](../06-moving-worlds/02-the-past-of-moving-things.md) gives every thing its own past. But the ground
under a shadow has not moved. It is the same ground as before, only its light is another.

What follows works, and it is switched off by default: when it was done, nobody could see the difference in a film at normal size. Read it for the method, which takes light
apart in a way that is useful elsewhere, and for the [last of its mistakes](#what-went-wrong).

## The idea

The obvious remedy is to forget faster where light changes. We tried it, and it fails for soft shadows: they
change the light by about 1 % from one frame to the next, which nobody can tell from noise. Whoever forgets fast enough
for them has four times the noise.

So turn the question around. What is it that has *not* changed? The light that would fall on the ground if nobody
walked there. The lamps burn as before, the walls are where they were. That light may be remembered for as long as one likes.
What changes is only the share of it that the walker takes away. And a path can tell the two apart: a ray to a lamp that is blocked
knows what blocks it. If that is something that can move, the light is not simply missing. It has been taken away, and
we know how much.

{{diagram: diagrams/shadow-split.svg}}

So we count twice:

    whole = arrived + taken
    share = taken / whole
    picture = finished(whole) · (1 − share)

`finished` is everything with a long memory: our denoiser, our upscaler, DLSS or Ray Reconstruction. They get a street on
which nobody casts a shadow. The share gets a memory of its own, and a short one. It is noisier for that, but it is
a share: between 0 and 1, without texture, and soft where the shadow is soft. That much can be averaged in space instead of in time.

## The details

**Taken by whom?** Only by things that leave their place; what sways in the wind is counted with the walls. They are the last instances in the
acceleration structure, so a number tells. But a ray that meets the walker
may have met a wall behind them as well. Then the walker has taken nothing. So a second ray goes the same way and sees
only what stays: each instance has a mask of eight bits, and things that travel lack one of them. It is traced
only where the first ray has met something moving, which is rare.

**Only the ray from the visible surface to its lamp.** Light also comes by way of walls: a path leaves the ground in some direction
and brings back what it finds, and the walker may stand in its way, or in front of the lamp that lights that wall. We asked
the question there as well, with a second path as if the walker were not there. It is more right, and too expensive, see the
table [below](#checking-it). That part of the shadow therefore stays in the long memory, and is late as before.

**The lamp that shades itself.** A lamp has a far side. Of the points on lamps that we [choose on purpose](../05-real-time/08-choosing-lamps.md), some
lie there, and the ray to them ends at the near side of the same lamp. That is right, they send no light to us. But if the lamp
can move, then something moving has blocked that ray, and nearly half the light in the room was entered as taken away. If the thing
in the way is the lamp itself, nothing is taken: without the lamp there would be no light either.

**Among bottles.** Tiles may only be averaged with their like: the light on the counter says nothing about the wall behind it. So
neighbours count if they lie in the same plane. But behind the bar stand bottles, stools and plants, on which no two tiles
have a plane in common, and there each was left to itself. So what is closer than about 25 cm counts a little in any case, a twentieth.
Where there are better neighbours nobody notices that, and where there are none it is all there is.

**Where was the shadow?** Eight frames are a short memory, and still too long for a shadow with a sharp edge that
crosses ten pixels in that time. But the shadow's way can be calculated. The ray knows the thing in its way, and
[how far that has come](../06-moving-worlds/02-the-past-of-moving-things.md#the-details). The line from the lamp
through the place where the thing was a frame ago meets the ground where the shadow was.

{{diagram: diagrams/shadow-way.svg}}

That is a motion vector for shadows, and the memory of the share follows it. The camera's own motion is added.

**How wide?** A single pixel knows next to nothing: its one path has met the walker or it has not. So 4 x 4 pixels
are put together, and these tiles are averaged with their neighbours, three times, each time reaching twice as far. But
where an umbrella hangs right over the ground its shadow has an edge, and a wide mean would wash it out. How soft may it be?
The farther the thing is from the ground, the softer is its shadow, and the ray knows that distance, too. A lantern
of 15 cm, five metres away, blurs an edge by 3 cm for each metre between thing and ground. That is how wide we average, and no wider.

**What is not darkened.** In a pixel there is more than light that falls on a surface: a sign that glows by itself, what a puddle
mirrors, fog in front of everything. The walker's shadow takes nothing from these. So for each pixel we ask how much of the
finished picture is light of the kind the share speaks of, and only that part gets darker. For the fog, which knows how much of
the surface it lets through, the picture's fourth channel keeps that number.

**Edges.** An upscaler makes a larger picture with smooth edges, and the share is as coarse as the picture that went
in. Laid over the result, it would draw a jagged seam around everything that stands in front of a shadow. So it is
divided: a blurred version without edges is laid over the finished picture, and what this lacks goes into the picture *before* the
upscaler. There it is an edge like any other, and is treated like one.

**What it does not know.** The [shadow of the sun](../05-real-time/05-denoising.md#the-details) has a filter of its own and stays as it was. Light that a
yellow coat throws on the wall is new light, not taken light, and is as late as before. So is the light of a lamp that itself moves, and a shadow
seen in a puddle. And surfaces of moving things are left out: their own shadow comes along with them.

## In our code

What a ray finds out, and whom it blames:

{{code: src/base/shaders/realtime_paths.slang#arrives}}

{{code: src/base/shaders/realtime_paths.slang#shadow-came}}

The share, step by step. First tiles, then neighbours, then the past:

{{code: src/base/shaders/moving_shadows.slang#tiles}}

{{code: src/base/shaders/moving_shadows.slang#widen}}

{{code: src/base/shaders/moving_shadows.slang#remember}}

And back to pixels, with the edges in the one picture and the rest in the other:

{{code: src/base/shaders/moving_shadows.slang#left}}

{{code: src/base/shaders/moving_shadows.slang#even}}

{{code: src/base/shaders/moving_shadows.slang#lay}}

{{code: src/base/moving_shadows.cpp#find}}

`--set moving_shadows=1` switches it on. A scene in which nothing leaves its place has neither the images nor the extra code in its shaders.
Who does is found out when the scene is loaded:

{{code: src/base/gltf_movement.cpp#travellers}}

## Checking it

**Is the light in time?** Somebody walks past the bar. The reference path tracer tells where their shadow was 15 frames ago and is no more, and
where it has come. There we compare a film with the same moment held still (`tools/measure/measure.py shadow`): how much of the change
is missing? An RTX 3080, 640x360, four films each:

| | shadow gone (light +17.6 %) | | shadow come (-14.8 %) | |
|---|---|---|---|---|
| | before | now | before | now |
| our denoiser and our upscaler | 66 % | 18 % | 81 % | 25 % |
| our denoiser and DLSS | 80 % | 19 % | 102 % | 27 % |
| Ray Reconstruction | 44 % | 19 % | 113 % | 31 % |

More than 100 % means that the place was even a little brighter than before the shadow came. An RTX 2000 Ada showed the same delays without the feature: 67 and 82 %, 80 and
102 %, 46 and 111 %.

In frames, looking at the front of the bar alone (`trails_gpu_shadow_*`): with our own upscaler its light was 11.3 frames late and is 2.7, with Ray
Reconstruction 9.7 and 3.7. Without a memory that follows the shadow (mistake 220) it would be 6.2 and 6.5.

**Is it calm?** `measure.py swim` films the same twice with other random numbers and asks how much the difference changes from frame to
frame. The camera stands still, as it must for this number, at the bar and at the end of the lane (`--view bar passer`). "Near": the blocks that
look different with the walker and without.

| | | all, before | now | near, before | now | elsewhere, before | now |
|---|---|---|---|---|---|---|---|
| bar | our denoiser and our upscaler | 0.349 | 0.350 | 0.425 | 0.425 | 0.250 | 0.252 |
| | our denoiser and DLSS | 0.241 | 0.264 | 0.302 | 0.334 | 0.160 | 0.172 |
| | Ray Reconstruction | 0.252 | 0.272 | 0.317 | 0.341 | 0.096 | 0.107 |
| end of the lane | our denoiser and our upscaler | 0.455 | 0.457 | 0.553 | 0.562 | 0.439 | 0.439 |
| | Ray Reconstruction | 0.140 | 0.160 | 0.234 | 0.275 | 0.117 | 0.129 |

With our own upscaler nothing is lost. The others remember for longer, are calmer for it, and the short memory of the share shows: 8 to 14 % more.
Whether anybody sees that is another question. Weighed by what an eye can tell apart, the same films differ by less than 3 %, some for the better and some for the
worse. But they last only a quarter of a second, and slow changes are not in them.

**What does it cost?** On the RTX 3080 at 1920x1080 with Ray Reconstruction (quality 1), in milliseconds per frame:

| | bar | street |
|---|---|---|
| paths, longer by | 0.09 | 0.12 |
| finding the share | 0.24 | 0.22 |
| laying it over the picture | 0.04 | 0.04 |
| together | 0.37 | 0.37 |

We had wanted 0.25 and at most 5 % more swim. And then somebody was shown both films of the bar, side by side and at half speed, and could not tell which was
which. That is why the switch is off until somebody asks for it. A scene in which nobody leaves their place costs the
same as before, and its pictures are the same to the last bit.

**What was too expensive.** The bar with Ray Reconstruction again:

| who asks "and without the walker?" | missing, gone / come | swim | time |
|---|---|---|---|
| nobody | 44 / 113 % | 0.25 | |
| the visible surface, for its lamp | 19 / 31 % | 0.27 | +0.4 ms |
| the later surfaces of the path as well | 17 / 26 % | 0.28 | +0.6 ms |
| and paths that meet the walker are followed a second time | 14 / 13 % | 0.30 | +1.3 ms |

Few pixels follow a path twice, and yet it costs most. That fits the way the card works: [32 pixels wait](../05-real-time/02-how-a-gpu-runs-a-shader.md#the-details) for the one that
is not done.

**The tests** plant five mistakes. The memory does not follow the shadow (220): 36 % of all changes are missing in a small picture on the CPU instead of 25,
and 45 without the feature. It does not know that the camera turns (221): the share is wrong by 14 steps of 255 instead of 8. A lamp shades itself (223), and
pixels without light stay as they are (224), see below. Only surfaces in one plane count, also among bottles (225): the
share is wrong by 3.3 steps instead of 2.2.
Mistake 222 leaves the edges to the finished picture. It has no test, because a jagged seam is easy to see and
hard to put into a number:

{{code: src/scenes/model/moving_shadow_tests.cmake#tests}}

## What went wrong

**Half the light in the room.** In the scene with two lamps, one of which slides, the picture became 9 % too bright as soon as
the shadows were taken apart. We had an explanation at once: rays of one place see several shadows with different ways, their mean is
nobody's way, and so the memory looks for the past in the wrong place. We built a remedy for it. It changed 8.6 % to 8.7 %. Only then did
we print the share itself, and it was 45 % on the whole right half of a room in which hardly anything casts a shadow. It was the lamp's own far
side, see above. The explanation had been plausible, and had never been checked. The remedy is gone again: in the lane
it gained nothing either.

**Nothing cannot get darker.** For each pixel we ask how much of the picture is light of the kind that the share speaks of. We
divided: this light by all light. With Ray Reconstruction, which gets the light unfiltered, most pixels have none at all in any one frame, because
their only path has found nothing. Zero by zero was taken for "none of it", and those pixels were left as bright
as the shadow should have made them dark. The shadow became grainy, and late as well: 28 and 52 % of the change
were missing at the bar. Now we ask for the *other* light, and where there is none, everything gets darker: 13 and 14 %. Before we found that, we had
suspected Ray Reconstruction. What settled it was to look at the share alone (`--set view=18`), which was in time.

**Twelve loops instead of four.** The first version was right and cost 2.7 ms per frame. The question "and without the walker?" stood behind each shadow
ray, and behind the whole path once more. In a shader [every call is a copy](../05-real-time/02-how-a-gpu-runs-a-shader.md#the-details), and so the four loops in which rays search had become twelve. A pixel that asks nothing pays
for them as well. Now the same code goes round a second time where that is
needed. The path shader, 720 KB before, had grown to 1090 and shrank to 762, and its time from 5.5 to 4.2 ms. (3.0 without the feature; what else
was too expensive says the table above.)

**The noise that was not in the shadow.** With all of the above in place the picture with Ray Reconstruction still swam half as much again as without. The
natural suspect was the short memory. Twice as long a one took away a fifteenth. So we drew a map: how much does each block of 8 x 8 pixels
swim? The shadow on the ground was dark, that is calm. What shone was the shelf with the bottles, the stools, and the leaves of the plants. An
upscaler has the camera shaken by a fraction of a pixel in every frame, and so a tile full of bottles shows another
of them each time. Its neighbours were not in its plane, its own past was not either, and so each frame began anew with sixteen paths.
With the twentieth for what is close by, the swim fell from 0.39 to 0.30; without the feature it is 0.25. Our test on
the CPU could not have found this, because no camera is shaken there.

**Everything that moves, moves a little.** Of the 928 things in the lane 123 can move. 112 of them are lanterns, signs and leaves in the wind.
Their shadows hardly change, but had got the short memory as well, and with it its noise, all over the lane and also when nobody
walked there: 8 % more swim, for nothing. Now the loader follows each thing through its animation. What gets farther than half a metre
from where it was travels, and only the shadows of travellers are kept apart.

**The fault nobody saw.** All of this began with a number: half of a shadow's change is missing after a quarter of a second. It is true, and it sounds terrible. But the shadow of
somebody at night, among a dozen lamps, darkens the ground by 15 %, with soft edges, while everybody looks at the yellow coat. Our [model of the eye](../05-real-time/06-judging-moving-pictures.md#the-details) called the difference between the
two films 6.9, where 1 is just visible. It speaks of patterns that somebody is told to look for, on an even ground, in a laboratory. A film of today's picture beside a perfect one costs
minutes. It should have come first.

## Try it yourself

**1. Look for the shadow.** Somebody walks past the bar. Make three pictures of the same moment: this one, in which shadows are late, then one with `moving_shadows=1`, and at last the truth, for which the clock is held: `--set time=7.75` in place of both `time=...`. Where is a shadow missing in the first? Look below the raised boot.

    vkplay --model assets/models/night_alley/night_alley_walker.gltf \
        --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0 \
        --camera 0.75,1.45,0.2,48,-14 --size 960x540 --frames 46 --set exposure=1.3 \
        --set renderer=2 --set upscaler=3 --set quality=1 --set moving_shadows=0 \
        --set time=7 --set time=-1@1 --screenshot x.png

### Answers

**1.** On the asphalt just right of the boot's toe. There the first picture is 20 to 40 % brighter than the truth, the second as dark as it should be. Whoever knows the place finds it, with the pictures side by side and enlarged. In a film at normal speed nobody did. It costs 0.37 ms of a frame of 7 on an RTX 3080, and so it is switched off.

## Further reading

- Zheng Zeng, Shiqiu Liu, Jinglei Yang, Lu Wang and Ling-Qi Yan: *Temporally Reliable Motion Vectors for Real-time Ray Tracing*, Eurographics 2021.
  Follows shadows by the thing that casts them, as we do, and reflections and what comes out from behind something as well.
- Christoph Schied, Christoph Peters and Carsten Dachsbacher: *Gradient Estimation for Real-Time Adaptive Temporal Filtering*, HPG 2018 (A-SVGF).
  The other way: find out where light has changed, and forget there.
- [NVIDIA Real-Time Denoisers](https://github.com/NVIDIA-RTX/NRD). SIGMA, the one for shadows alone, uses the distance to the thing that casts the shadow
  for the width of its filter, and remembers only a few frames.
- Randima Fernando: *Percentage-Closer Soft Shadows*, SIGGRAPH 2005 sketches. How soft a shadow is, from the distances of lamp, thing and ground.
