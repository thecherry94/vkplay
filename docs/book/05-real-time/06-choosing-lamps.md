# Choosing lamps

## Why

A path goes where the surface sends it. If there is a lamp at the end, the
path brings light, otherwise it brings nothing. For a window that works. For
a neon tube two and a half centimetres thick on the far side of a courtyard it
does not: nearly all paths miss it, and the few that hit bring so much that
the picture sparkles.

The sun and the sky are chosen on purpose already, with a ray of their own
([Light from everywhere](../04-path-tracing/01-light-from-everywhere.md)).
This chapter does the same for everything else that glows.

## The idea

Make a list of all triangles that glow. At each surface pick a point on one
of them and send a ray there. If nothing is in the way, its light counts,
divided by the chance with which this point was picked.

Three questions follow.

**Which lamp?** A strong one more often than a weak one, a large one more
often than a small one. So the chance is in proportion to **power**: area
times brightness.

**What if a bounce hits the lamp as well?** Then the same light is found in
two ways and would count twice. As with the sky, each way gets a weight, and the two
add up to 1: [multiple importance
sampling](../04-path-tracing/02-following-light.md#the-details).

**What if the lamp we picked is useless here,** far away or behind our back?
Look at several points before spending a ray on one. Looking costs a little
arithmetic, a ray costs a search through the scene. This is **resampled
importance sampling**, RIS for short.

## The details

**A table that chooses.** The dyer's court has 12 260 glowing triangles.
Choosing one in proportion to its power must not mean walking through a
list. An [alias table](../04-path-tracing/01-light-from-everywhere.md#the-details), as for the
bright parts of the sky, does it in one step, however long the list is.

**The area cancels.** A lamp is picked with chance `area × brightness / sum`,
and then a point on it with density `1 / area`. The product is
`brightness / sum`: the chance per square metre does not depend on how the
lamp is cut into triangles. It is the one number we store with each
triangle.

**From square metres to directions.** A bounce chooses *directions*, the
list chooses *points*. To weigh one against the other, both must be counted
in the same unit, chance per solid angle:

    p_direction = p_point · distance² / cos θ

where θ is the angle between the ray and the lamp's normal.

{{diagram: diagrams/lamp-angles.svg}}

**The weights.** With p for the list and q for the bounce, the power
heuristic gives the light found by the list p² / (p² + q²), and the light
found by a bounce q² / (p² + q²). For the second a ray that hits a triangle
must know that triangle's place in the list. A table with one number per
object is enough, because an object's triangles follow each other.

A smooth metal has a large q in the direction of the reflection, so there
the bounce counts. A rough wall has a small q everywhere, so there the list
counts. Nobody has to decide which kind of surface it is.

**Several candidates.** For each of N points x from the table, estimate what
it would bring if nothing were in the way:

    target(x) = brightness of (BRDF · cos · light)
    w(x) = target(x) / p(x)

Keep one of them, each in proportion to its w. What it brings is then
weighted by

    W = (sum of all w) / (N · target(kept))

and one ray finds out whether it is visible. The mean is right for any
target that is above zero wherever light can come from. So the target may be
sloppy, and ours is in two places: it uses a lamp's average colour instead of
reading its texture, and it takes the backs of closed lamps for a twentieth of
their light, because they are nearly always hidden.

N candidates act somewhat like N tries, so in the weights p counts N times.
That too is allowed: any weights will do as long as the two add up to 1. It
took 6 % off the variance beside the neon sign and 2 % beside the vat (128
samples with each).

**Lamps with a picture.** The embers under the vat are one texture, bright
in some places and black in most. For the *choice* each triangle counts with
the average of the part of the texture it shows. For the *light* the texture
is read at the point. If the average misses a bright spot, that triangle is
never chosen, its weight for bounces becomes 1, and a bounce finds it as
before. More noise, the same mean.

**Awkward lamps.** The list is made from corners in world space, so stretched
and mirrored objects have their real area. Holes are asked for at the chosen
point. Every lamp shines from both sides, because that is how a bounce sees
it. Triangles without area stay in the list, so that places can be counted
off, with a chance of zero. Lamps on things that move stand at the end of the list, and their corners
[follow them](../06-moving-worlds/02-the-past-of-moving-things.md).

**The last surface** chooses a lamp like all others. The weights assume that
the bounce is followed too, so the ray that leaves the last surface must still
count the lamp it hits, although nothing is reflected there any more.

**With one path per pixel** the same list serves the real-time paths
([One path per pixel](03-real-time-paths.md)). The surface in the pixel looked
at eight candidates when the numbers below were measured (four are enough today, the [next
chapter](07-one-ray-for-all-lights.md) says why), each later surface at one, and each sends one
ray. Two things are new. The lamp's light must be split into the diffuse and the
specular picture, each with its own part of the material formula, because the
filter treats them apart. And a path must know how many candidates the
surface it *left* has looked at. That number is part of the weight of a lamp
it finds, and it differs between the first surface and the others.

This is where the list matters most. A filter can calm noise, but not light
that one pixel in many meets by chance. That is what
[swims](04-denoising.md#checking-it).

## In our code

What the GPU gets, 64 bytes for a triangle and 8 for a slot of the table:

{{code: src/base/light_list.h#entry}}

It is made when the model is loaded. If nothing glows, or more than a million
triangles do, there is no list and everything is as before:

{{code: src/base/light_list.cpp#build}}

Changing the unit, and choosing:

{{code: src/base/shaders/lights.slang#solid-angle}}

{{code: src/base/shaders/lights.slang#choose}}

The two halves that must fit together, the ray to the lamp and the weight of
a lamp that a bounce found. Both path tracers use them:

{{code: src/base/shaders/pathtrace.slang#lamps}}

The same for the real-time paths, where the surface in the pixel wants its
two kinds of light apart:

{{code: src/base/shaders/realtime_paths.slang#lamps}}

`--set lights=0` goes back to finding lamps by chance, bit for bit the picture
of before. `--set light_candidates=8` is N. In real time the two numbers are
`rt_light_candidates` (4) and `rt_later_candidates` (1).

## Checking it

**The list.** The GPU follows its numbers without asking, so they are checked
before it gets them: every number in its range, none of them infinite, and
the chance that the table *really* gives each lamp against the chance the
lamp *claims*. A wrong claim makes a wrong picture that looks right. The test
`light_list` also damages a list in 13 ways, and each must be noticed.

{{code: src/base/light_list.cpp#problem}}

**The mean.** The reference tracer on the CPU knows nothing of this list. A
new scene, `lamps`, has one lamp of each awkward kind: strong, stretched,
mirrored, with a picture, with holes, and a large dim one. Our shader, run on
the CPU, must agree with it, with the panel in a closed room, and with the
glowing squares and the sphere, whose light is known exactly.

{{code: src/scenes/model/light_tests.cmake#lamp-tests}}

That two pictures agree means little if they are noisy. So each comparison
must also be sharp enough to find 1 % too much or too little light in the
whole picture nine times in ten, or the test fails. With 1024 samples the
worst of them finds 0.59 %.

The same with light that is scattered only once or twice, where the last
surface matters most.

Four mistakes made on purpose must be caught, in both path tracers: lamps
counted fully in both ways, the cosine at the lamp forgotten, all lamps taken
for equally likely, and the division by N left out.

**The gain.** More rays for less noise is a gain only if the noise falls
faster than the rays grow. So what counts is variance times cost, as for the
[faster paths](02-faster-paths.md). Relative variance of one sample and rays per path,
in the dyer's court at 96x54, 8 bounces, 1024 samples, on the CPU, with the
brightest hundredth of the errors left out:

| Place | Lamps | Variance | Rays | Variance × rays |
|-------|-------|----------|------|-----------------|
| the vat over the fire | by chance | 58.8 | 8.0 | 1 |
| | 1 candidate | 7.1 | 11.1 | 1/6.0 |
| | 8 candidates | 5.3 | 11.5 | 1/7.6 |
| | 32 candidates | 5.1 | 11.6 | 1/8.1 |
| the neon sign | by chance | 57.4 | 8.0 | 1 |
| | 1 candidate | 6.2 | 11.4 | 1/6.6 |
| | 8 candidates | 4.1 | 11.7 | 1/9.7 |
| | 32 candidates | 3.7 | 11.7 | 1/10.7 |
| the court as a whole | by chance | 14.7 | 7.2 | 1 |
| | 1 candidate | 4.8 | 9.6 | 1/2.3 |
| | 8 candidates | 4.4 | 9.9 | 1/2.4 |

Rays are not all of the cost: looking at candidates takes time too. Processor
time per path against lamps found by chance, the shortest of five runs, and
what is left of the gain:

| Place | 1 candidate | 8 candidates | 32 candidates |
|-------|-------------|--------------|---------------|
| the vat | 1.5 times, 1/5.4 | 1.8 times, 1/6.3 | 1.6 times, 1/7.3 |
| the neon sign | 1.7 times, 1/5.6 | 1.9 times, 1/7.2 | 2.3 times, 1/6.9 |
| the court as a whole | 1.3 times, 1/2.4 | 1.5 times, 1/2.2 | |
| Sponza | | 1.01 times | |

The computer was busy with other work, so these times are rough: 32 candidates
cannot really be faster than 8, as they seem to be at the vat. We took 8.

Sponza has no lamps, so there is no list. The slow shader asks twice per
surface whether there is one, the fast one is compiled without the question.
The picture is the same bit for bit, with the same 6.23 rays.

These are numbers from the CPU. On the GPU a look at a lamp is dearer than we thought: in real
time each candidate costs about 0.2 ms, and the whole pass "paths" went from 6.2 to 11.1 ms in
the passage. What to do about that fills the [next chapter](07-one-ray-for-all-lights.md).

GAP: the same for the reference path tracer: the time of its pass with `lights=0` and with 1, 8 and
32 candidates, in the dyer's court and in Sponza.

On the RTX 2000 Ada the tests with the labels `lamps_1_reference` and
`lamps_2_fast` pass.

**In real time.** The mean of 512 frames of single paths, unfiltered, is again
compared with the reference: 0.02 % off in `lamps`, 0.07 % with the panel, 0.02 %
with the squares. In `lamps` the noise of that mean falls from 0.149 to 0.063 %.
The four mistakes are 28 to 166 % off.

{{figure: figures/05-lamps.png}}

What a person sees is the picture after the filter, and in motion. Swim on four flights through the
court (`tools/films/films.py`, on the RTX 2000 Ada; the figure shows a frame of the first with our
filter):

| flight | our filter, by chance | chosen | Ray Reconstruction, by chance | chosen |
|---|---|---|---|---|
| the covered passage | 4.66 | 2.90 | 3.07 | 1.74 |
| past the vat | 1.80 | 1.23 | 1.21 | 0.83 |
| past the pool and the ewer | 3.75 | 3.58 | 2.56 | 2.34 |
| through the court | 2.06 | 1.96 | 1.50 | 1.43 |

The error of single pixels falls from 9.94 to 8.85 on average, and with Ray
Reconstruction from 7.92 to 6.66. The passage gains most: its only lights are a
neon sign, lanterns and coals.

**What would perfect light bring?** After this, the next step seemed clear:
**reservoirs** (the method is called ReSTIR, and RIS is its first building block), which pass good
samples on from frame to frame and from pixel to pixel. They are a lot of work and would cost about a millisecond. Before
building something that makes light calmer, one can find out what calmer light is
worth: take it from a computer that has time. The CPU version of the renderer
follows as many paths per pixel as we like, and hands their mean to the same
filter:

    realtime_on_cpu showcase.gltf <pose> --fov 11 --frames 24 --path move:0.02,0,0
        --paths 32 --truth 512

Error and swim over blocks of 8x8 pixels, with a moving camera, in a
part of the picture of 160x90 pixels. The lane is our second scene, a [street at
night](10-a-street-at-night.md) with wet ground and 87 lamps. "8 lamps" means that the surface in
the pixel chooses 8 times instead of once, "8 bounces" that it sends 8 paths:

| | passage: error | swim | rays | night lane: error | swim | rays |
|---|---|---|---|---|---|---|
| lamps by chance | 5.82 | 4.27 | 4.2 | 6.48 | 3.10 | 3.6 |
| 1 candidate | 3.53 | 2.68 | 6.3 | 5.05 | 2.88 | 5.8 |
| **8 candidates, as it was then** | 3.42 | 2.56 | 6.4 | 4.89 | 2.74 | 6.0 |
| 32 candidates | 3.40 | 2.54 | 6.4 | 4.91 | 2.73 | 6.0 |
| 8 lamps | 3.40 | 2.54 | 13 | 5.34 | 2.73 | 13 |
| 8 bounces | 2.34 | 2.18 | 41 | 4.67 | 2.69 | 32 |
| 8 lamps and 8 bounces | 2.36 | 2.14 | 47 | 5.02 | 2.67 | 39 |
| everything 32 times | 2.03 | 1.95 | 205 | | | |

The light of lamps is good enough, even in the lane with its 9000 glowing triangles.
Better bounces would help the passage a little and the lane hardly at all. And even 32
times the work leaves three quarters of the swimming. So we did not build
reservoirs. The rest is made elsewhere: in the passage and the lane, a tenth of the
blocks holds more than half of the squared swim. In the lane, two faults were found
there at once, both [at puddles](08-mirrors.md#what-went-wrong). They had nothing to do with
noise.

What the table does not say: these are two small parts of two views, with our own
filter and before any upscaler. Ray Reconstruction may make more of calmer light. And
many small, strong lamps that move are a different case.

## What went wrong

**The wrong culprit.** Somebody saw the [court swim](04-denoising.md#checking-it), and we did
not ask where. We found the water of the pool full of crawling specks,
[repaired it](08-mirrors.md) and thought that was it. It was not:
the walls of the covered passage swam as well, and more visibly. Films
compared with the reference put a number on it: 4.52 before the repair of the
water, 4.66 after it. The filter was not at fault there either. The light itself was
found by chance. So: ask where exactly somebody saw it, and film that place before
and after.

**A lamp larger than the universe.** The chance per square metre is a 32-bit
number, and the first version refused lists in which it was not finite. The
test then offered a lamp 10³⁰ metres wide. Its chance per square metre rounds
to zero, which is finite: the table chose the lamp, and the lamp claimed that
this never happens. The check of the table noticed it, not the check of the
numbers, each of which was fine by itself. Now such a list is left out, with a
warning.

**A slot for a lamp without power.** In an alias table, rounding can leave a
few slots over at the end, and the usual advice is to let them choose
themselves. That is right for lamps with about one slot's worth of power. A
triangle without area must not get it: it would be chosen, and has no
normal. Such slots name the strongest lamp instead.

**Two wrongs that agreed.** The path tracer had a mistake from before: the ray
that left the last surface asked only for the sky, and a lamp it hit was
lost. While building the list we read that code, took it for a rule instead of
a mistake, and fitted our half to it: the last surface chose no lamp. Our test
compared the picture with the list to the one without, for 1, 2 and 3 bounces.
It passed, because both were too dark by the same amount. Against the reference, which shares no code with either, the
picture with one bounce fails at once, with a [z](../04-path-tracing/03-proving-it-right.md#the-details) of 66
where 4.35 is the limit.
After the repair z is 2.15 without the list and 2.76 with it. Now these tests
compare with the reference and no longer with each other.

**Looking at the back of the sign.** The neon tubes are closed, and about half
of their triangles face away from any point that looks at them. A bounce would
count such a back, so the first version offered it like a front: a candidate
that brings as much light as any other, and is always hidden. Leaving backs out
would be wrong for a lamp that is open at the back. Taking them for a twentieth
of their light is right for both, and took 11 % off the variance beside the
sign and 7 % beside the vat (128 samples with each).

**A test that met a lamp.** Five tests compare the path tracer with the
rasterizer, for direct sunlight only. When lamps were chosen on purpose, the one
in the room with a glowing square failed: 14 % of its pixels were a little too
bright. Nothing was wrong with the light. With one sample per pixel the square
had been met so rarely that nobody had noticed that it did not belong in this
comparison. The test now switches lamps off.

**A gain that grew with the samples.** The first table compared 1024 samples
without the list to 128 with it, because the noisier one seemed to need more.
It said that the noise beside the sign falls to 1/21. But the variance itself
depends on the number of samples: in a short run most pixels never see a lamp,
and what never happened does not count as noise. Beside the vat, lamps found by
chance measure 15.3 with 48 samples and 58.8 with 1024; with 8 candidates it is
2.7 and 5.3. With 1024 on both sides the noise beside the sign falls to 1/14. Even
that may be too little rather than too much, for the same reason.

## Further reading

- J. Talbot, D. Cline, P. Egbert, *Importance Resampling for Global
  Illumination*, Eurographics Symposium on Rendering, 2005
- E. Veach, *Robust Monte Carlo Methods for Light Transport Simulation*,
  1997, chapter 9: the weights
- M. Pharr, W. Jakob, G. Humphreys, *Physically Based Rendering*, 4th
  edition: [light sampling](https://pbr-book.org/4ed/Light_Sources/Light_Sampling)
  and the [alias method](https://pbr-book.org/4ed/Sampling_Algorithms/The_Alias_Method)
- C. Wyman and others, [A Gentle Introduction to ReSTIR](https://intro-to-restir.cwyman.org/),
  2023: where RIS leads
