# One ray for all lights

## Why

Choosing lamps on purpose made the picture much calmer
([Choosing lamps](06-choosing-lamps.md)), and it cost us our frame rate. In the
dyer's court the paths of one frame took 6.2 ms without it and 11.1 ms with it. A frame at 60 per second has 16.7 ms for
everything, and Ray Reconstruction alone needs 6.2 of them.

Most of that time goes into rays. So the question is not how to make a ray
faster, but which rays we can do without.

## The idea

At every surface a path touches, we asked each kind of light on its own: a ray
to the sun, one to the sky, one to a lamp. Most of these answers hardly
matter. By night the sky is nearly black, and still every surface sent a ray
to it.

Before any ray is sent we already know what each light *would* bring if
nothing were in the way. So let them compete for one ray. The sun promises 8,
the lamp promises 2: in eight of ten cases the ray goes to the sun, in two to the
lamp. Whoever gets it speaks for both, and its light is multiplied by 10/8 or
10/2. On average that is exactly the same light, for one ray instead of two.

## The details

**Why the mean is right.** Light i is kept with the chance wᵢ / W, where W is the
sum of all promises, and then multiplied by W / wᵢ. The two cancel, whatever the
promises are worth. This is **resampling** again, as with several candidates for
a lamp, only that here the candidates are the kinds of light. A bad promise makes
noise, never a wrong picture. The one condition: nothing that can bring light may
promise zero.

**What noise it costs.** A promise does not know what is in the way. Deep in
the passage the sun promises much and is always hidden, and the lamp waits for its
turn. Two surfaces side by side then get very different answers.

**The sun at the visible surface keeps its ray.** Its shadow has a picture of its
own, which the filter treats apart ([From noise to a picture](05-denoising.md)).
The same holds for what a mirror shows.

**The weights stay.** A lamp can be found in two ways, by the ray to it and by the
path that goes on, and each way has a weight. Those weights belong to the choice of the
*point* on the lamp. Sharing the ray comes afterwards and touches neither.

| Surface | Rays before | Rays now |
|---|---|---|
| in the pixel | sun, sky, lamp, onward | sun, one for sky or lamp, onward |
| after the first bounce | sun, lamp, onward | one for sun or lamp, onward |
| after the second | sun, lamp, onward | one for sun or lamp, onward |
| at most | 10 | 7 |

**Close lamps first.** Looking at candidates costs time too, about 0.2 ms for each
one a pixel looks at. Eight were needed because the list knows nothing of where one
stands: in our night lane it offers the lamps at the far end as readily as the one
overhead. So the scene is divided into boxes, up to 4096 of them, and each **region** has a
table of its own.

A table of all lamps for each region would be 300 MB. So the regions choose among at most 128
**groups**, and the group then chooses its lamp by power, as the whole list did. A group is a
piece of the list, cut where the two parts lie closest together: the triangles of one
sign follow each other anyway. Its weight in a region is its power divided by d² + r², where d
is the distance between their boxes and r the size of both: beside a lamp, light grows no
further once one is closer than the lamp is large. A fifth of the choice stays as it is everywhere,
because nobody knows here what is in the way, and the closest lamp may be behind a wall.

The weights between lamp and bounce need the chance of a lamp *as the surface saw it
that chose*. It is the old chance per square metre times one factor, stored in the region's
table for each group. Whoever weighs a lamp that a bounce has hit asks the region where the
bounce *began*.

## In our code

{{code: src/base/shaders/realtime_paths.slang#light-rays}}

Each part has a switch, like the other [faster paths](02-faster-paths.md):
`fast_later_ray` and `fast_visible_ray`. With
both off the picture is the old one, bit for bit.

Regions and groups are made when the model is loaded:

{{code: src/base/light_list.cpp#build-regions}}

{{code: src/base/shaders/lights.slang#regions}}

The real-time paths use them unless `--set light_regions=0` says otherwise; the path tracer that adds up
samples only with `light_regions=1`, because the reference shall stay simple.

## Checking it

**The tables.** The GPU follows their numbers without asking. So the CPU checks every
one before: that each index stays inside, that the groups cover the list without gaps, and that
in every region the chance with which the table *really* chooses a group is the one its factor
*claims*. The test `light_list` damages them in 16 ways, and each is noticed.

**The same light.** The mean of 512 frames without a filter must agree with the
reference. None of our reference scenes could have noticed a mistake here,
because none had more than one kind of light to choose from. `lamps_day` has sun, sky
and lamps at once, and in `lamps_day2` the surface after the first bounce is the last.

| Scene | Every light its own ray | Fewer rays, lamps by region |
|---|---|---|
| `lamps_day` | -0.02 % | 0.01 % |
| `lamps_day2` | less than 0.01 % | -0.02 % |

A mistake made on purpose (140), in which the light that is kept speaks for itself
alone, loses 5 to 6 % there. Without the factor of the region (141) the lamps in `lamps` are
13 to 27 % too bright.

**Fewer rays, more noise.** On the CPU the noise can be measured without a
reference: the same film is calculated twice with different random numbers, and
what differs is noise (`realtime_on_cpu --noise`). Swim is what changes from frame
to frame in blocks of 8×8 pixels, after our own filter, in steps of 255. Three
views from the passage:

| | rays per pixel | swim |
|---|---|---|
| lamps by chance | 4.53 | 4.85, 3.04, 5.47 |
| every light its own ray | 6.95 | 2.29, 1.30, 1.75 |
| one ray after a bounce | 6.12 | 2.27, 1.36, 2.14 |
| one ray for sky and lamp | 6.42 | 2.38, 1.36, 1.86 |
| both | 5.60 | 2.36, 1.43, 2.23 |

**Close lamps.** The same measure for candidates from one table and from the table of the
region, in three views of the night lane and three of the passage:

| Candidates | lane, one table | lane, by region | passage, one table | passage, by region |
|---|---|---|---|---|
| 8 | 2.75, 1.05, 1.71 | 2.38, 1.15, 1.22 | 2.29, 1.30, 1.75 | 2.29, 1.21, 1.78 |
| 4 | 2.96, 1.24, 2.03 | | 2.33, 1.30, 1.77 | |
| 2 | 3.20, 1.38, 2.32 | 2.57, 1.40, 1.48 | | 2.36, 1.21, 1.79 |
| 1 | 3.43, 1.43, 2.63 | | | |

Two from the region are about as good as eight from everywhere. The same view with other random
numbers gave 1.12 instead of 1.05, so differences below a tenth say little. The tables take
19 ms and 5.8 MB for the lane with 9090 glowing triangles, 45 ms and 6.0 MB for the
court with 12 260.

**Together with early roulette**, which real time uses by default
([One path per pixel](04-real-time-paths.md)), two candidates from the region, in the passage:

| | rays per pixel | swim |
|---|---|---|
| all on | 3.97 | 2.67, 1.48, 2.46 |
| without one ray after a bounce | 4.57 | 2.85, 1.43, 2.38 |
| without one ray for sky and lamp | 4.45 | 2.71, 1.48, 2.43 |
| without roulette | 5.56 | 2.41, 1.33, 2.13 |
| all on, later surfaces look at 2 lamps | 4.00 | 2.68, 1.40, 2.45 |

Paths that end by chance make most of the noise now. Next to that, sharing a ray costs
nothing that could be measured here. (Here and in the next table a path lives on with
a chance equal to its share of light. Because of this result it is
[twice that](04-real-time-paths.md) today.)

**On the GPU.** The RTX 2000 Ada, 1920×1080 from 1280×720 with Ray Reconstruction. Times in ms are those of
the pass "paths" and of the whole frame, in the passage and in the lane. Swim is that of whole pictures
against the reference (`tools/films`), in the passage, at the puddle and before the shop:

| | passage | lane | swim |
|---|---|---|---|
| lamps by chance, no sharing | 6.15, 13.92 | 4.26, 12.01 | 3.07, not filmed |
| every light its own ray, 8 candidates | 11.10, 18.70 | 8.55, 16.17 | 1.75, 1.12, 1.92 |
| with shared rays | 9.18, 16.86 | 7.60, 15.14 | 1.89, 1.11, 1.94 |
| and early roulette | 7.94, 15.63 | 6.41, 14.02 | 1.92, 1.14, 2.00 |
| 4 candidates from one table | 6.97, 14.70 | 5.61, 13.23 | 1.97, 1.19, 2.12 |
| 1 from the region | 6.43, 14.22 | 5.01, 12.69 | 2.04, 1.15, 2.21 |
| 2 from the region | 6.74, 14.52 | 5.27, 12.88 | 1.98, 1.11, 2.09 |
| **4 from the region** | 7.35, 15.12 | 5.81, 13.51 | 1.92, 1.08, 1.98 |

We took the last line: as calm as eight from one table or calmer, and half a millisecond
faster. The line with shared rays was filmed together with the switch described first under
*What went wrong*, which saved another 0.2 to 0.4 ms.

## What went wrong

**The last look was worth its ray.** From its third surface a path is sent on once more, only to
see whether it meets the sky or something that glows. The surface could ask for both on purpose
instead, and save that ray. The mean was right, and in the passage swim rose
by a few percent only. Then we looked at the ground in the night lane: 2.27 instead of 1.12.
Without the last look a lamp is found in one way only, by choosing a point on it, and
very close to a lamp that way brings rare, extremely bright dots. The two ways with their weights
exist to prevent just this. It saved 0.4 ms of 11.1. It is gone, and so is the habit of measuring
noise in one scene.

**Lamps in reach of the cache.** Each look at a candidate waits for memory, since the lamps lie anywhere
in a list of 780 kB. So for a while the 64 pixels of a block drew from the same 128 slots of the
table, drawn anew for each frame: what one had read was there for the others. It cost no noise
and saved 0.2 ms with four candidates from one table. With two from the region it saved 0.04 in the
passage and lost 0.03 in the lane. No gain, no code.

**Three improvements that were none.** The kinds of light could take turns evenly
instead of by chance: numbers that differ among neighbours and move on from frame
to frame, as for the places in fog ([Light in the air](09-light-in-the-air.md)).
Swim was 2.61, 1.40 and 2.32 instead of 2.50, 1.45 and 2.33. And as the sun is mostly hidden
in the passage, its promise could count for less there. With a factor of 0.3 it was
2.61, 1.54 and 2.22. Both only moved the noise to another place, and both are gone. (The three views, with the last
look left out in all of them.)

The third was the most promising. If a promise does not know what is in the way, a region could
remember it: count there how often the ray to the sun, to the sky and to each group of lamps
got through, and multiply the promise by that share. With the switches that are on now, swim in the passage
fell from 2.67, 1.48 and 2.46 to 2.52, 1.47 and 2.26. In the lane it stayed at 2.74, 1.54 and 1.82, to the
last digit but one. For that every ray would have to write to a buffer that thousands of others
write to as well. It did not get that far.

**Too fond of the closest lamp.** The first weight was power divided by the square of the distance
alone, with half a region as the least distance. In the lane that worked. In `squares2`, a scene only
a metre wide, regions are 6 cm small. There the weight of the square beside the surface went
through the roof, although from the edge it hardly shines, and the noise was twice
that of one table for all. The test stopped with "too noisy to judge". With the lamp's size in the
weight the noise there is close to that of one table (a standard error of 0.033 instead of 0.029 %),
and in the lane nothing changes.

**A test that agreed with everything.** Before the new scenes existed, sharing passed
all eight comparisons with a reference. Then mistake 140 passed as well. In a scene
with a single kind of light nobody has to share, so nothing can go wrong.

## Further reading

- Justin Talbot, David Cline and Parris Egbert, *Importance Resampling for Global
  Illumination*, 2005: why any promise will do
- Chris Wyman and Alexey Panteleev, *Rearchitecting Spatiotemporal Resampling for
  Production*, 2021: lamps drawn in advance for blocks of pixels, and what
  memory has to do with it
