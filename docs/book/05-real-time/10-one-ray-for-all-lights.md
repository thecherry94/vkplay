# One ray for all lights

## Why

Choosing lamps on purpose made the picture much calmer
([Choosing lamps](08-choosing-lamps.md)), and it cost us our frame rate. In the
covered passage of the dyer's court the paths of one frame took 6.2 ms without it and 11.1 ms with it.
A frame at 60 per second has 16.7 ms for
everything, and [Ray Reconstruction](07-ray-reconstruction.md) alone needs 6.2 of them.

Most of that time goes into rays. So the first question is not how to make a ray
faster, but which rays we can do without. The second came later: what does a ray cost that is left,
and why?

## The idea

Four savings, the first of which gave this chapter its name.

**Share a ray.** At every surface a path touches, we asked each kind of light on its own: a ray
to the sun, one to a lamp, and from the surface in the pixel one to the sky as well. Most of these
answers hardly matter. By night the sky is nearly black, and still every pixel sent a ray
to it.

Before any ray is sent we already know what each light *would* bring if
nothing were in the way. So let them compete for one ray. The sun promises 8,
the lamp promises 2: in eight of ten cases the ray goes to the sun, in two to the
lamp. Whoever gets it speaks for both, and its light is multiplied by 10/8 or
10/2. On average that is exactly the same light, for one ray instead of two.

{{diagram: diagrams/shared-ray.svg}}

**Look at the right lamps.** Of eight lamps looked at, most are far away. If the close ones are
offered first, fewer looks are enough.

**End what is not worth following.** A path that has touched dark surfaces carries little
light, and chance may end it before it costs more rays.

**Remember less.** While a ray is on its way, the shader keeps everything it will need afterwards, and [that costs time](02-how-a-gpu-runs-a-shader.md#the-details).
What a path need not carry along, it does not carry.

## The details

**Why the mean is right.** Light i is kept with the chance wᵢ / W, where W is the
sum of all promises, and then multiplied by W / wᵢ. The two cancel, whatever the
promises are worth. This is **resampling** again, as with several candidates for
a lamp, only that here the candidates are the kinds of light. A bad promise makes
noise, never a wrong picture. The one condition: nothing that can bring light may
promise zero.

**What noise it costs.** As long as nothing is in the way there is none: every pixel gets 10, whoever had its ray.
But a promise does not know what is in the way. Deep in
the passage the sun promises much and is always hidden, and the lamp waits for its
turn. Two surfaces side by side then get very different answers, 0 and 10 where 2 would be right.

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
stands: in our [night lane](../05b-air-fire-water-glass/01-a-street-at-night.md) it offers the lamps at the far end as readily
as the one overhead. So the scene is divided into boxes, up to 4096 of them, and each **region** has a
table of its own.

A table of all lamps for each region would be 300 MB. So the regions choose among 128 (in [large scenes](../07-large-worlds/01-a-town-out-of-one-street.md) more)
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

**Ending early, but not too early.** Chance ends weak paths here from the second surface
on, as in [Faster paths](03-faster-paths.md). The usual rule lets a path live on with a chance
equal to its share of the light, so a path that carries a fifth survives in one of five
cases and is then worth five times as much. For a sum of thousands of samples that is a good trade.
Here one sample per pixel goes into a filter, and what is rare and strong becomes a patch
that [swims](06-judging-moving-pictures.md#the-details). So a path lives on with *twice* its share, at most with
certainty.

**Less to remember.** In the reference path tracer [small groups](03-faster-paths.md#the-details) of 32 threads were
a fifth faster, because the driver no longer had to put numbers aside at every ray. In real time they alone brought nothing. This
shader remembers more than the registers of any group hold: in groups of either size each thread got 128
registers and put 196 bytes aside. So it has to remember less. But what, and where?

What counts is the [worst place in the whole program](02-how-a-gpu-runs-a-shader.md#the-details), and `tools/measure/live.py` finds it, with the line of the source. In our shader it was not
a ray at all. It was where a later surface chooses a lamp, with 724 bytes. During the rays it was 464 at most.

Four things could go:

- *A choice of one.* Later surfaces look at one [candidate](08-choosing-lamps.md#the-details) among the lamps, and it was weighed all the same. Its
  weight is target / p, and what it brings is then divided by the target. So the target cancels, and with it the whole
  formula of the material, at the very place where most is remembered: 596 bytes instead of 724.
- *The way on, before the light.* The surface is needed to draw the direction in which the path goes on. If that is
  done before the ray to the lights is sent and not after it, the ray need not wait with a surface in its hands: 424 bytes instead of 464.
- *Reading twice.* The surface that the pixel shows is needed before the path, and after it for the lamps. It was kept all the time.
  Now it is read from the G-buffer once more, five texels. And what a [mirror](11-mirrors.md) shows is
  written to its images before the path that lights it, not after.
- *What all threads share.* Camera, sun, sky, the addresses of all tables lay behind an address, so every thread held its own copy of
  each number it had read. Now they come from a [uniform buffer](02-how-a-gpu-runs-a-shader.md#the-details).

What this brought is [below](#checking-it), and it did not come step by step.

## In our code

What each light promises, who gets the ray, and what it then speaks for:

{{code: src/base/shaders/realtime_paths.slang#light-rays}}

Each part has a switch, like the other [faster paths](03-faster-paths.md):
`fast_later_ray`, `fast_visible_ray` and `fast_roulette`. In real time all three are on. With the
first two off the picture is the old one, bit for bit.

Regions and groups are made when the model is loaded:

{{code: src/base/light_list.cpp#build-regions}}

{{code: src/base/shaders/lights.slang#regions}}

The real-time paths use them unless `--set light_regions=0` says otherwise; the path tracer that adds up
samples only with `light_regions=1`, because the reference shall stay simple.

Who lives on:

{{code: src/base/shaders/realtime_paths.slang#longer-life}}

Less to remember. A lamp without a choice (`fast_one_lamp`):

{{code: src/base/shaders/lights.slang#one-light}}

The way on before the ray, and the surface read twice:

{{code: src/base/shaders/realtime_paths.slang#way-on-first}}

{{code: src/base/shaders/realtime_paths.slang#read-again}}

What all threads share:

{{code: src/base/shaders/realtime_paths.slang#whole-frame}}

## Checking it

### The same light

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
13 to 27 % too bright. A third (142)
does not pay the paths that live on for those that ended.

### Fewer rays, more noise

The next four tables were made on the CPU (`realtime_on_cpu --noise`), so
their [swim](06-judging-moving-pictures.md#the-details) is that of noise alone, after our own filter. Three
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

*Found later:* in the second view of the lane there is a puddle, and one step of our mirrors used the
same random numbers in both films, so its noise [did not count](../05b-air-fire-water-glass/04-rain.md#what-went-wrong). With four
candidates from the region that view has 2.64, not 1.40. The other five views
stay as they were. So the second number of the lane is too low in every row, and what
the candidates change there matters less than it seems. Whether the lane's view in the table on how long
a path lives has water in it was not written down.

**Together with early roulette**, two candidates from the region, in the passage. Here a path still
lived on with a chance *equal* to its share of light:

| | rays per pixel | swim |
|---|---|---|
| all on | 3.97 | 2.67, 1.48, 2.46 |
| without one ray after a bounce | 4.57 | 2.85, 1.43, 2.38 |
| without one ray for sky and lamp | 4.45 | 2.71, 1.48, 2.43 |
| without roulette | 5.56 | 2.41, 1.33, 2.13 |
| all on, later surfaces look at 2 lamps | 4.00 | 2.68, 1.40, 2.45 |

Paths that end by chance make most of the noise now. Next to that, sharing a ray costs
nothing that could be measured here.

**How long should a path live?** So other factors were tried, with everything else on:

| lives on with | passage: rays | swim | night lane: rays | swim | copper jug: rays | swim |
|---|---|---|---|---|---|---|
| certainty | 5.19 | 2.23 | 5.46 | 1.03 | 6.09 | 1.30 |
| its share | 3.69 | 2.51 | 3.61 | 1.10 | 4.58 | 1.52 |
| 1.5 times | 4.11 | 2.37 | 3.84 | 1.06 | 4.99 | 1.40 |
| **twice** | 4.39 | 2.30 | 4.04 | 1.05 | 5.24 | 1.35 |
| 3 times | 4.70 | 2.28 | 4.36 | 1.04 | 5.53 | 1.31 |

(One view each, 40 frames of 160x90 pixels at 11 degrees, two pairs of films, which differ by 0.1 in
the passage and by 0.02 elsewhere.) Twice the share takes back three quarters of what
early ending costs, and keeps between half and three quarters of the rays it saves.

### On the GPU

The RTX 2000 Ada, 1920×1080 from 1280×720 with Ray Reconstruction. Times in ms are those of
the pass "paths" and of the whole frame, in the passage and in the lane. Swim is that of whole pictures
against the correct ones (`tools/films`), in the passage, at the puddle and before the shop. From the
fourth line on, paths live on with a chance equal to their share:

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
faster. (The line with
shared rays was filmed together with the switch described first under
*What went wrong*, which saved another 0.2 to 0.4 ms.)

Then the same films with paths that live on with twice their share. Swim is now the mean of four
flights through the court and of two through the lane; "ours" is our denoiser with DLSS behind it:

| lives on with | network: court | lane | ours: court | lane | passage: paths, frame | lane: paths, frame |
|---|---|---|---|---|---|---|
| certainty | 1.55 | 1.51 | 2.40 | 2.42 | | |
| its share | 1.63 | 1.56 | 2.47 | 2.49 | 7.35, 15.12 ms | 5.81, 13.51 ms |
| **twice** | 1.57 | 1.53 | 2.42 | 2.44 | 8.10, 15.85 ms | 6.13, 13.76 ms |

Twice the share takes back 60 to 75 % of what early ending costs in calm, for 0.3 to 0.7 ms, and the
frame still fits into the 16.7 ms of 60 per second. (The last line was judged by pictures with the final
rule for [bumps](../02-real-scenes/03-normal-maps-and-occlusion.md#the-details), the others by older
ones: a small difference, but not none.) From 960×540 the frame takes 9.56 ms in the passage, 4.59 of
them for paths, and 8.40 and 3.47 in the lane.

### What a ray costs that is left

**What each part is worth.** The [faster ways](03-faster-paths.md) of the reference path tracer have to earn their place again in
this shader, which sends one path per pixel and starts at the G-buffer. RTX 3080, 1920x1080 made by Ray Reconstruction from 1280x720 (quality 1),
pass "paths",
 median of three runs that took turns, as the time with a part against without it:

| Part | The lane at night, in rain: 2.97 ms | The dyer's court: 4.57 ms |
|------|------|------|
| early roulette | 72 % | 85 % |
| one ray to sky and lamp at the visible surface | 91 % | 96 % |
| one ray to all lights after a bounce | 99 % | 90 % |
| triangles, and the cones that need them | 97 % | 88 % |
| cones | 96 % | 97 % |
| micromaps, off here | 100 % | 96 % |
| small groups, before the shader remembered less | 102 % | 102 % |

Each part that is on pays in one of the two places at least. Micromaps would save 0.16 ms in the court, the one place we found on this card
where they do. We leave them off all the same: they cost 11 to 16 % in Sponza, and seconds while loading.

**Less to remember, step by step.** The same card, size and pass. Each per cent is the
median of three to six runs, each against the old version in the same round. "Aside" is what the driver puts into shared memory, per thread. "Bundles" is
calculated: so many [have room on a core](02-how-a-gpu-runs-a-shader.md#the-details) at once.

| Each with all before it | Lane: aside | bundles | time | Court: aside | bundles | time |
|---|---|---|---|---|---|---|
| before | 196 bytes | 6 | 3.23 ms | 196 bytes | 6 | 4.76 ms |
| a choice of one | 156 | 8 | -4 % | 124 | 12 | -15 % |
| the way on before the light | 132 | 10 | -1 % | 100 | 14 | -16 % |
| reading twice | 156, 96 registers | 8 | -3 % | 132, 96 registers | 10 | -5 % |
| the same in groups of 32 | 60 | 16 | -19 % | 20 | 16 | -23 % |

The lane tells most. Three steps gained little, and then a sixth of the time went at once. In a trial version
of the second step the driver happened to put 124 bytes aside instead of 132, and it was 18 % faster, not 1. All versions we
measured in these two places, in groups of both sizes, fit one rule: up to 11 bundles on a core little or nothing is gained, from 12 on nearly everything. We have not counted bundles, so
this is a calculation that fits and not a proof. Why there is a step and not a slope we do not know.

Then [thin glass](../05b-air-fire-water-glass/07-glass.md) came into the lane, and every ray has to ask what it passes there. The same steps once more, against that newer version:

| | Lane with glass: aside | time | Court: aside | time |
|---|---|---|---|---|
| before | 196 bytes | 3.54 ms | 196 bytes | 4.84 ms |
| all of the above | 84 | -10 % | 20 | -20 % |
| and a uniform buffer | nothing | -19 % | nothing | -24 % |

By the rule there was room for 16 bundles before the uniform buffer already. So it brings something else as well: perhaps that a number read again from there does not
wait for memory, perhaps the shader for panes, which put 148 bytes aside until then and 68 now.

In the end the paths take 2.84 instead of 3.54 ms in the lane and 3.71 instead of 4.84 in the court (seven runs of each). Rendered at 960x540 (quality 3) it is 1.56 instead of 1.89 and
1.99 instead of 2.57 ms. All of it is measured on one card. On a card of the Ada generation `fast` keeps groups of 64 until somebody
measures it there, and the driver may do there what it did here: hand out fewer registers.

**The same picture?** Three of the four change no bit: after 60 frames the finished pictures of court and lane are the same file. The
choice of one cannot be: target / target is 1 on paper, but not in the last digit of a float. Without a card, 2 of
129 600 pixels in the lane differ, by 0.12 % of their light at most, and none in the court; on the card it is about 20 of two million, by 0.25 % at most. The same rays
are sent, with the same random numbers. Ray Reconstruction, which looks at the whole picture and at the past, makes other last digits of that: after 60 frames a third
of the pixels in the court differ, nearly all by 1 in 255, three in a thousand by more. Nobody sees that, but whoever compares files should know.

{{code: src/scenes/model/realtime_tests.cmake#one-lamp}}

The same was then done for everything [around the paths](../05b-air-fire-water-glass/12-the-rest-of-the-frame.md).

**So that it stays.** No picture shows when a shader remembers too much, and the next idea will add a few numbers. So a test counts, without a graphics card, and
fails above 540 bytes for the paths (500 today) in the lane with everything on. At about 590 the driver had put so much aside that the gain was gone.
The tests are `remembered_*`. The counting itself is tested on shaders so small that one can count by hand (`live_values`, mistakes 282 to 284).

## What went wrong

**The last look was worth its ray.** From its third surface a path is sent on once more, only to
see whether it meets the sky or something that glows. The surface could ask for both on purpose
instead, and save that ray. The mean was right, and in the passage swim rose
by a few percent only. Then we looked at the ground in the night lane: 2.27 instead of 1.12.
Without the last look a lamp is found in one way only, by choosing a point on it, and
very close to a lamp that way brings rare, extremely bright dots. The two ways with their weights
exist to prevent just this. It saved 0.4 ms of 11.1. It is gone, and so is the habit of measuring
noise in one scene.

**An idea that had lost twice.** One ray for the sun and the sky was slower than two in the
reference path tracer ([Faster paths](03-faster-paths.md#what-went-wrong)), and gained nothing at the later
surfaces of [real-time paths](04-real-time-paths.md#what-went-wrong). Had we taken that for a verdict, this chapter
would not exist. Since then a third light had joined, with a ray of its own at every surface. A
measurement holds for the program it was made with.

**Lamps in reach of the cache.** Each look at a candidate waits for memory, since the lamps lie anywhere
in a list of 780 kB. So for a while the 64 pixels of a block drew from the same 128 slots of the
table: what one had read was there for the others. It cost no noise and saved 0.2 ms with four candidates from one table. With two from the region it saved 0.04 in the
passage and lost 0.03 in the lane. No gain, no code.

**Cleverer rules for ending** were no better than one factor: another factor at each surface, a
shorter life for paths that had found light already, a certain one for paths that leave a *smooth*
surface, where the filter can do little. The last took away all of the loss at the jug, but with 5.74
rays, where three times the share needs 5.53 for 1.31.

**Three improvements that were none.** The kinds of light could take turns evenly
instead of by chance: numbers that differ among neighbours and move on from frame
to frame, as later for the places in [fog](../05b-air-fire-water-glass/02-light-in-the-air.md).
Swim was 2.61, 1.40 and 2.32 instead of 2.50, 1.45 and 2.33. And as the sun is mostly hidden
in the passage, its promise could count for less there. With a factor of 0.3 it was
2.61, 1.54 and 2.22. Both only moved the noise to another place, and both are gone. (The three views, with the last
look left out in all of them.)

The third was the most promising: a region remembers how often the ray to the sun, to the sky and to
each group of lamps got through, and the promise is multiplied by that share. Against the line "all on" in the table with early roulette, swim in the
passage fell from 2.67, 1.48 and 2.46 to 2.52, 1.47 and 2.26. In the lane it stayed at 2.74, 1.54 and 1.82, to the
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

**Remember less, get less.** Reading the surface twice made the shader need fewer registers, and in groups of 64 the driver took that
as an occasion to hand out 96 instead of 128, and put 156 bytes aside after all. The lane went back to the old speed. In groups of 32 it
keeps 128, for reasons it does not tell. That is why small groups are on in real time now, and why each step has to be measured and not only counted.

**An array nobody uses, again.** What had been [the proof](02-how-a-gpu-runs-a-shader.md#checking-it) for the path tracer does nothing here. With 2 and 4 KB the driver still puts 196 bytes
aside, 0 to 4 % slower. With 8 KB it hands out 168 registers and still puts 172 aside, 7.2 % slower in the court and 11.5 % in the lane.

**Small things that brought nothing.** The compiler's `-O3` instead of its usual level: 3 % slower in the lane, 1 % in the court. Weighing the four
candidates at the visible surface by a plain white wall instead of the real material, as two games of 2026 do: 1.9 and 1.6 % faster,
between 3 % slower and 2 % faster from round to round. That is less than we ask of a change.

**A name replaced once too often.** To try the uniform buffer quickly, a script replaced every `RealtimeFrame* f` in the shader. One of them was the beginning of
`RealtimeFrame* frame`, in the data that every dispatch hands over. The compiler took the new kind of field out of the struct, all others moved up by 8 bytes, and no row was drawn at all:
0.07 ms, a wonderful time. It could as well have been wrong addresses. Since then a shader whose data are laid out anew runs on the
processor first (`VKPLAY_GPU=none`, 64x64 pixels), where the mistake showed at once and nothing can be harmed.

## Try it yourself

**1. A broken promise.** The sun promises 8 and stands behind a wall. The lamp promises 2 and keeps it. One ray goes to either, as this chapter does it. What does a pixel show on average, and how far off is it, as the root of the mean square? What would the error be if the sun promised only 0.8, because it is hidden so often?

**2. Lamps from the other end.** This is one frame as the filter gets it. The lamps are drawn from the list of the whole lane, without regions. Look at the wall at the left with the posters, and at the crates at the right. What will be better there with `light_regions=1`?

    vkplay --model assets/models/night_alley/night_alley.gltf \
        --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0 \
        --camera 0.1,1.15,4.9,0,-4 --size 640x360 --frames 1 --set exposure=1.5 \
        --set renderer=2 --set denoise=0 --set light_regions=0 --screenshot x.png

### Answers

**1.** In eight of ten cases 0, in two 2 · 10/2 = 10: right on average, 2, and off by 4. If the sun promises 0.8, the lamp gets the ray in 71 % of the cases and then shows 2.8: still 2 on average, and off by 1.3. A wrong promise costs noise, never the right mean. So one may guess, as long as one never promises nothing.

**2.** With regions one can make out the posters and the bricks under the lamp. Without them the wall has fewer lit dots, and they are brighter: 53 % of all pixels stay black instead of 44. Both pictures cost one ray to a lamp for each pixel. In the first, many of these rays go to lamps at the far end that have nothing to say here.

## Further reading

- Justin Talbot, David Cline and Parris Egbert, *Importance Resampling for Global
  Illumination*, 2005: why any promise will do
- Chris Wyman and Alexey Panteleev, *Rearchitecting Spatiotemporal Resampling for
  Production*, 2021: lamps drawn in advance for blocks of pixels, and what
  memory has to do with it
