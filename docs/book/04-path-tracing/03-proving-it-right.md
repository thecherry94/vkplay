# Proving it right

## Why

A path tracer is to be the truth everything else is measured against. But a
wrong one also makes beautiful pictures. Light added twice looks like a
brighter lamp. A forgotten bounce looks like a darker wall. Nobody can see
that a room is 1 % too dark, and a reference that is 1 % off makes the
real-time renderer 1 % wrong with full confidence.

The pictures are also noisy. Two correct ones never agree in a single pixel,
so "compare the files" does not work, and "allow 2 % of difference" allows
every mistake smaller than that.

## The idea

Three steps, each resting on the one before.

1. **Answers known without tracing.** For a few scenes the light can be
   calculated: with a formula, or by adding up over a fine regular grid.
2. **A second path tracer.** Written separately, on the CPU, in double
   precision, as simple as possible. It must hit the known answers. Then it
   may answer for scenes nobody can calculate.
3. **The renderer against the second one**, on small scenes with everything
   in them, by statistics: is the difference larger than the noise explains?

And as with the shadows, the judge is tested first. We break the CPU tracer
on purpose, in a dozen ways, and the comparison must notice each.

## The details

**A white furnace.** Put an object that absorbs nothing into light that is
equally strong from everywhere. Whatever direction light leaves it in, just
as much arrived from there. It becomes invisible. Every loss or gain of
energy shows as a grey or a glowing shape, whatever its cause.

**A flat floor.** Nothing is in the way, so there is one integral over the
sky, plus the sun as a single product. A grid of 600 heights and 900 compass
directions gives it. Twelve tiles with twelve materials lie in one
plane, where they cannot light each other. One leans its normal by a
normal map, one takes everything from textures.

**A closed glowing sphere.** Inside, light bounces for ever. If the wall
glows with E and returns the share ρ, then E(1 + ρ + ρ² + …) = E / (1 − ρ).
That needs a wall that reflects the same in all directions. Ours does not:
more is mirrored at flat angles. But a straight line through a sphere meets
the wall under the same angle at both ends. So the light depends on that one
angle only, and 64 unknown numbers with 64 equations settle it.

**Two glowing squares facing each other.** The unknowns are the light from
every grid point of one to every grid point of the other. With 10 × 10
well-chosen points (Gauss and Legendre's) the result has settled to seven
digits. The share of light that goes from one square to the other is in
every handbook of heat transfer: 0.1998. The grid must find it too.

**A mirror.** A smooth metal lies in front of a board of four colours. Where
each must appear is geometry. It catches reflections that are bent, turned
round or too blurred.

**The second tracer avoids what the first one needs.** The GPU chooses
directions towards bright parts of the sky and combines two ways of choosing
with weights. The CPU does not. It follows the material and lets the path
run into light. That is noisier and cannot count anything twice.
What light does is not shared, not even the material formula. That formula
exists here in two more spellings: with vectors in the tracer, by angles in
the exact answers. What *is* shared is how a scene gets into memory: both
programs read the file, its pictures and its missing tangents with the same
loader (`model_load`), and the camera's pose with the same function. A
mistake in there is in both pictures and cannot be seen here. Those parts have
tests of their own.

**A mean and its error.** How much the samples of a pixel jump about is measured
by their *variance*, the mean squared distance from their average.
The mean of n samples has only an n-th of it. The square root of that is
the *standard error*, the typical distance between our mean and the truth.
Four times the samples halve it.

**Regions, not pixels.** The picture is cut into 8 × 8 regions. Within
each we take the difference of both pictures pixel by pixel. If both are
right, these differences are pure noise, and how much they scatter tells how
well their mean is known. The noise of both pictures is in it, and the
renderer need not report its own. No region is believed to be cleaner than
the reference, which has seen far more samples, says it can be. The difference of the means, in standard
errors, is called z.

**How much z is too much?** One value beyond 3 happens by chance once in
370 times. But we ask 198 questions: 64 regions, the whole picture and, in a
moment, all regions together, three colours each. Beyond 3 among so many is ordinary. The limit is raised until
the *largest* of 198 exceeds it once in 370 pictures: 4.35.

**The whole picture is one of the questions**, and the sharpest for errors that
have the same sign everywhere: averaged over all pixels, the noise is smallest. The
regions find errors that are strong but local.

**All regions together.** Between those two an error can hide. Let every region be wrong by one or two
standard errors, some too bright and others too dark. No region stands out, and in the
whole picture the errors cancel. Light that lands in the wrong place looks like that. But if only noise is
left, we know more than how large the largest z may be: we know how all of them are *spread*.
Their squares have a mean of 1. An error of d standard errors in every region makes that 1 + d².

{{diagram: diagrams/region-spread.svg}}

The square root of that mean is the *spread*, 1 for noise. How much more is too much? The cube root of a sum of
64 such squares is almost a normal value (Wilson and Hilferty found that in 1931). So it has a z of its own,
and the limit is the same 4.35, reached at a spread of 1.40. The idea is from Alisa Jung and
others, who look at how the chances of all regions are distributed. For small errors in every region the sum
of the squares sees more than the usual test of a distribution (Kolmogorov and Smirnov's): with 64 regions
that are each off by one standard error, it speaks up in 93 % of all pictures, the other in 69 %.

Each colour is asked on its own. A region that is too bright by chance is too bright in red, green and blue, so 192
values are not 192 answers. Counted as such, chance would look like a pattern.

**What a passed test means.** "No difference found" is worth as much as the
smallest difference that would have been found. The comparison prints it:
the bias of the whole picture it would notice nine times in ten, in the
noisiest of the three colours. If that is more than 0.5 %, the verdict is
neither right nor wrong but "too noisy to judge", and the test fails. A
test with few samples may ask for less, but has to say so. And a deliberate
mistake counts as caught only by a difference, never by noise.

The comparison also prints how large an error of every region, up here and down there, would have to be. That is
for information only: a region has a 64th of the pixels, so it is eight times as noisy as the whole.

**What is not held against the renderer.** A relative difference of
0.01 %, for 32-bit arithmetic. Two scenes are allowed more, `floor` and
`sheet`, because the GPU's texture units turn the stored sRGB numbers into
light with few bits: 188 becomes 0.5039 instead of 0.5029, 0.2 % too much.
That concerns whatever wears this texture, so a region of these scenes may be
0.25 % off. The picture as a whole may not: 0.01 % for `floor`, 0.05 %
for `sheet`. And the average must be taken in light, so
the picture is saved before tone mapping, as floating-point numbers. In an
8-bit PNG a step is up to several percent of a dark value.

**Agreements.** Some things are choices, not truths, and both tracers must
make the same ones. A test scene must avoid what is not agreed.

- The triangle's own plane decides what is above a surface; light from below
  it counts as nothing, even if the shading normal faces it.
- The back of a sheet with two sides is shaded with the normal turned round.
- The axes of a normal map are built [in the
  world](../02-real-scenes/03-normal-maps-and-occlusion.md#the-details), which
  makes a difference on objects stretched unevenly. The scene `relief` has some.
- A normal that would mirror into the ground is [turned
  up](../02-real-scenes/03-normal-maps-and-occlusion.md#the-details), by the same
  rule in both. The scene `bumps` asks for it.
- Textures are read at their finest level.
- "At most N bounces" means light scattered up to N times between its source
  and the eye. Light found after the last scattering still counts.
- Light that bounces between microfacets is returned by Kulla and Conty's
  formula, on every surface, with the fitted polynomial of `pbr.slang`. So
  the reference has the same 25 numbers in it, and if they were wrong, both
  pictures would be wrong alike. That needs a judge who does not use them: see
  the white furnaces below.
- Light is scattered at most 16 times.

The last one matters more than expected. We had planned to leave it out of
the comparison for metals of roughness 0.3 and below. But a white metal of
roughness 0.3 loses 0.9 % of the light seen straight on, 1.5 % at 45 degrees
and 5.4 % at a flat 73 degrees. In the scene `metals`, whose roughest metal
is 0.3, one region differs by 4 % with and without the term.

## In our code

One path:

{{code: src/base/reference/tracer.cpp#path}}

Choosing directions, and how likely each was:

{{code: src/base/reference/material.cpp#sampling}}

The exact answers for the squares and the sphere:

{{code: src/base/reference/exact.cpp#squares}}

{{code: src/base/reference/exact.cpp#sphere}}

The comparison:

{{code: src/base/reference/compare.cpp#compare}}

{{code: src/base/reference/compare.cpp#spread}}

Getting light out of the GPU:

{{code: src/base/hdr_readback.cpp#read-back}}

The scenes are written by `tools/make_reference_scenes`. Which are compared,
from where and in which light:

{{file: src/base/reference/scenes.cmake}}

The references are committed under `tests/references`, 96 × 96 pixels with
32 768 samples each, as mean and variance. They were made with

    cmake -P scripts/make-references.cmake

{{figure: figures/04-reference-scenes.png}}

The four mixtures `corner`, `sheet`, `metals` and `panel`, made with

    build/release/reference png docs/book/figures/04-reference-scenes.png tests/references/corner.pfm tests/references/sheet.pfm tests/references/metals.pfm tests/references/panel.pfm

## Checking it

**The CPU tracer against exact answers.** 20 million samples along each of
the chosen lines of sight. The largest difference is over all lines and
colours of a scene; the standard error says how much of it is noise.

| Scene | Largest difference | Largest standard error |
|-------|--------------------|------------------------|
| floor, sun and sky | 0.021 % | 0.020 % |
| floor, sun and uniform light | 0.020 % | 0.020 % |
| floor, metals corrected | 0.021 % | 0.020 % |
| furnace | 0.029 % | 0.027 % |
| sphere, reflecting evenly | 0.005 % | 0.015 % |
| sphere, our material | 0.22 % (its facets, see below) | 0.019 % |
| squares, reflecting evenly | 0.020 % | 0.029 % |
| squares, our material | 0.062 % | 0.037 % |
| mirror | 0.002 % | 0.004 % |

Apart from the sphere, whose answer is for a round one, no difference is
beyond chance.

To repeat it, shorter: `reference exact all assets/models/reference --samples 1000000`.

**The judge against broken pictures.** The CPU tracer with a mistake, at 128
samples per pixel, against the committed references. The numbers are the
largest z; anything above 4.35 is refused.

| Mistake | Scene used by the test | z there | Scenes of 10 that notice |
|---------|------------------------|---------|--------------------------|
| cosine missing | sphere | 396 | 10 |
| wrong density (masking left out) | corner | 101 | 9 |
| roulette without compensation | sphere | 174 | 6 |
| sun counted twice | floor | 288 | 4 |
| base colour squared | corner | 547 | 10 |
| one bounce too few, of two | corner2 | 276 | 1 |
| sky from below | sheet | 2826 | 6 |
| back's normal not turned round | sheet | 199 | 1 |
| sun not blocked | sheet | 34 | 3 |
| normal map ignored | sheet | 52 | 2 |
| holes filled | sheet | 23 | 1 |
| roughness not squared | floor | 131 | 8 |

The weakest are the filled holes (23) and the unblocked sun (34). They change a
small part of one picture. A scene without the feature notices nothing: that is
why `sheet` exists.

**Small and everywhere.** The mistakes have numbers (`reference mistakes` lists them). Number 270 is made in the finished picture: every second region is 0.5 % too bright,
the others are 0.5 % too dark. In the corner with 64 samples and ten different seeds, no region stood out: the
largest z was between 3.50 and 4.22, and all ten pictures would have passed. The z of the spread was between 4.57
and 7.83, and all ten are refused.

**False alarms.** A picture without a mistake was accepted in all 440 trials, 20 for each of 22 tests. The
largest z was 3.85, that of the spread 2.43. That is few for something that may happen once in
370 pictures, so we made up 60 000 pictures out of random numbers. 28 were refused, all of them by a single region and
none by the spread. Once in 370 would be 162. It is less because the three colours of a region are noisy together, here
as in real pictures, so that we ask fewer questions than we count, and because the allowances below make every z a
little smaller. The formula expects the spread alone to refuse one in 52 000. With lopsided noise, where few pixels are
very bright, it was 7 of 60 000, and again none by the spread.

**What stays unnoticed.** A limit of 16 bounces instead of none passes in
every scene without a limit of its own. One bounce too few is found with a limit of
4 or 8 in the closed room (at 8 it is 1.4 % too dark), but not with 16.
By the same rate the light lost there beyond 16 bounces is about 0.03 %
(estimated). So whether 16 is counted exactly right must be judged with a
small limit, which is what `corner2` is for, and `sphere1` and `squares2` where
the light comes from things that glow.

{{code: src/base/reference/CMakeLists.txt#reference-tests}}

**How small a bias is found?** Tried out: 40 pictures of a scene, each
made a little brighter, and counted how often that was noticed. Then the same with
every region wrong, up here and down there.

| Scene | Samples | Kind of error | Predicted | Noticed there | At half of it | There, by the worst region alone |
|-------|---------|---------------|-----------|---------------|---------------|-------------------------------|
| corner | 512 | everywhere the same | 0.161 % | 40 of 40 | 13 of 40 | |
| | | up and down | 0.219 % | 40 of 40 | 0 of 40 | 14 of 40 |
| panel | 128 | everywhere the same | 2.12 % | 39 of 40 | 4 of 40 | |
| | | up and down | 3.10 % | 36 of 40 | 0 of 40 | 15 of 40 |

Pictures without a bias were never refused. So the prediction can be
trusted. (It is made for the noisiest colour alone. In `corner` the others are
cleaner and find more.) The last column is what was found before we looked at the spread.

**The renderer**, on the RTX 2000 Ada, 4096 samples per pixel. The difference
is that of the whole picture, in the colour where it is largest.

| Scene | Largest z, of 4.35 | Difference | Bias that would be found |
|-------|--------------------|------------|--------------------------|
| floor | 0.4 | -0.013 % | 0.056 % |
| sphere | 2.6 | -0.032 % | 0.068 % |
| squares | 2.4 | +0.033 % | 0.30 % |
| mirror | 1.9 | -0.007 % | 0.078 % |
| corner | 2.5 | +0.011 % | 0.053 % |
| corner, 2 bounces | 2.6 | +0.013 % | 0.053 % |
| sheet | 0.7 | +0.041 % | 0.079 % |
| metals | 2.3 | -0.005 % | 0.052 % |
| rough | 2.3 | +0.012 % | 0.056 % |
| panel | 2.6 | +0.155 % | 0.33 % |
| furnace | 2.1 | -0.006 % | 0.038 % |

`panel` and `squares` are the weak ones. Their paths found the light only by
chance: the table is from before [lamps were chosen on
purpose](../05-real-time/08-choosing-lamps.md). It is also from before the last bounce was mended,
as told in the [previous chapter](02-following-light.md#what-went-wrong); with 16 bounces that
changes less than can be found. In `floor` and `sheet` z is small because the regions are allowed
0.25 %. `sphere1`, `squares2`,
`relief` and `furnace_rough` came later, and so did scenes with lamps, bumps, panes, bottles and
water. They are in the list above and are judged in the same way, but their numbers are not in this table.

**The furnaces against white.** What vanishes in white light needs no second
path tracer. `furnace` is smooth, `furnace_rough` is made of white metals of
roughness 0.4 to 1. With the exact form of Kulla and Conty's correction the
latter returns all the light: measured 0.004 % more, with a standard error of 0.007 %.
With the polynomials it returns 0.26 % too little over the whole
picture and up to 1.7 % too little in one region, the inside of a box, where light
meets them several times. That is the price of the fit, and the tests allow just that:
0.3 % and 2 %. One of the 25 numbers changed from -0.26 to -0.28 loses 0.57 %
and 4 %, and is refused with a z of 29.

**The renderer with mistakes**, made with `--set break=N`. On the left on the GPU, on the right the same
shader translated to C++ and run on the CPU with 256 samples
(`path_cpu_reference_break_*`), which needs no GPU at all.

| Mistake | Scene | z, GPU | z, CPU |
|---------|-------|--------|--------|
| 20 cosine missing | floor | 285 | 247 |
| 21 wrong density | sphere | 838 | 368 |
| 22 two ways to find light, no weights | metals | 124 | 163 |
| 23 roulette without compensation | sheet | 14 | 8.5 |
| 24 sun counted twice | floor | 375 | 378 |
| 25 bounces without colour | corner | 537 | 394 |
| 26 rays start on the surface | corner | 297 | 71 |

The Intel GPU finds the same mistakes, with z of 284, 838, 124, 32, 372, 537 and 224, and draws `floor`,
`sphere`, `sphere1`, `corner`, `corner2` and `metals` right. `sheet` was refused, and rightly so: see *What went
wrong*.

## What went wrong

- On the first comparison 9 of 10 scenes and the furnace were refused, and
  the renderer was right in all of them. The two tracers had not agreed on
  three things. The tests let the renderer stop at its default of 8 bounces,
  the reference never stopped: the inside of the sphere was 3.5 % too dark.
  The reference returned the light between microfacets on metals only, the
  renderer on everything: 0.3 % on ordinary surfaces, 2 % on the dark
  channels of coloured walls, 5 % on a sphere that is half metal. And
  stb_image adds half a step to every number in an .hdr file, so that the
  white surroundings were 1 + 1/256. A difference that follows a pattern is
  a clue; loosening the limits would have hidden all three.
- The same run "agreed" with mistake 21, a wrong density. Its values were
  so wild (a standard error of 10^11 times the picture) that no difference
  was significant. A picture in which not even a bias of 5 % would show
  then counted as wrong.
- That rule was too weak in two ways. It asked the *least* noisy colour, and
  5 % is a lot. A picture 1 % too bright, with every pixel half or one and a
  half times as bright by the toss of a coin, passed. Now the noisiest colour
  counts and the limit is 0.5 %, which every picture in the table above
  keeps. The rule had also hidden that mistake 21 was never really
  *found*: in `metals` the largest z was 2.2. Smooth metals make it explode;
  among rough surfaces it is an honest error of up to 9 %, z 368, and the
  test now looks there.
- For a day the comparison judged the whole picture and the worst region, and nothing between. Its own promise,
  "0.5 % is found", was true for an error of one sign only. With half of the regions too bright and half too
  dark by that much, made-up pictures passed in 914 of 1000 cases. With the look at the spread 7 of 1000 pass.
  Nothing had slipped through: judged again, the 146 pictures our tests had left behind kept their
  verdicts, and in the right ones the z of the spread was 0.2 at most.
- The allowance for the texture units was given to the whole picture too. So
  `floor` and `sheet`, both darkened by 0.23 %, passed with a z of 2.4 and
  3.4, while this chapter promised to find 0.05 % and 0.04 %. Now they are
  refused with 42 and 37.
- The first exact answer for the mirror was wrong, not the tracer. In
  one colour the two differed by 0.09 % with a standard error of 0.004 %, a z
  of 22. The answer was added up over microfacets in equal steps of
  probability. The few that lean far, which bring in light from the
  neighbouring colour, all fell into the last steps. Steps that get finer
  towards them brought the difference below 0.01 %.
- The same mistake sat in the table for the light a rough surface loses, up
  to 0.15 % of the light at roughness 0.3. A unit test that compares the
  table with a plain sum over directions found it.
- A test of the mirror with 200 000 samples failed with a z of 13 although
  nothing was wrong. About one path in 50 000 strays into the neighbouring
  colour, which has 30 times as much blue. This time none had, so the
  samples looked almost equal and the standard error came out far too small.
  An error estimated from samples does not know what the samples have not
  seen. The test now takes 4 million. Rare bright paths have the same effect
  in pictures, which is why the scenes avoid very smooth metals in sunlight.
- The comparison had the same fault, and refused a right picture of the
  mirror with a z of 11. It now takes the noise of a region from the
  reference when the picture looks cleaner than that. The z became 1.8.
- The glowing sphere was 0.22 % off at one spot, a z of 6.4 beyond an
  allowance of 0.1 %. It is made of 1280 flat facets, and the answer is for
  a round one. With 5120 facets the same spot was 0.02 % off, with 20 480
  it was within the noise. The committed scene keeps its 1280 and the test
  allows 0.3 %. With a material that reflects evenly the shape does not
  matter, and there the tracer is within 0.005 %.
- The first pose for the box in the corner hid its shadow behind the box.
  The mistake "sun not blocked" would have had little to show.
- The renderer's sum of samples was divided by one number for the whole
  picture. But the limit on the work per frame can end the last frame in the
  middle of a sample, and then the rows at the top have had one more. With 4
  samples per frame at 1920x1080 a surface of brightness 1 read 1.0089 on
  average, 1.5 % too much in the upper rows. The tests had asked for a fixed
  number of samples, with which it cannot happen. Now each pixel is divided by
  the number of samples it has had.
- A repair in one place made a test in another blind. "Back's normal not turned
  round" was caught with a z of 38, until normals that point into their triangle were
  folded out of it. After that the mistake passed: on a flat back, folding and turning
  give the same normal. They differ where a normal leans. Turning reverses the way it
  leans, folding keeps it. So `sheet` got a second sheet, whose normals lean
  upwards and whose back is seen: z 199. The flip was also taken out of the shaders
  once, and the three tests that render `sheet` on the CPU refused the picture. A test that has caught its
  mistake once must go on doing so, which is why all mistakes are run every time.
- On the Intel GPU the floor of `sheet` was a blur of yellow and blue instead of
  a chequered one, 30 % off, z 32. Our first thought was "other rounding in its
  texture units", and it was nearly printed here. Then we looked at the picture.
  The texture asks for hard edges (nearest neighbour), but our sampler always
  had anisotropic filtering switched on, and with it Vulkan lets the GPU filter
  as it likes: NVIDIA kept the edges, Intel blended them. An explanation that fits
  a number is not yet the cause.
- The first repair switched that filter off for textures with hard edges, on every
  GPU. Then nine tests that had been green failed on NVIDIA. Their pictures were
  right on average, but too noisy to judge: in `sheet` the smallest error the test
  could have found rose from 0.5 to 1.7 %. NVIDIA's filter keeps such edges hard and
  still looks at several places in a pixel, or so the numbers suggest. Now
  only Intel's GPU does without. A repair for one GPU has to be tested on
  the others, too.

## Try it yourself

**1. Four surfaces instead of sixteen.** This draws the scene `corner`, but lets light touch at most 4 surfaces. Would you see the difference? Will the judge?

    path_on_cpu assets/models/reference/corner.gltf 3.3,2,0.4,74,-22 x.pfm --size 96x96 \
        --set samples=256 --set lights=0 --set bounces=4
    reference compare x.pfm tests/references/corner

**2. Four samples instead of 256.** Now take a right picture, with `bounces=16`, but only `samples=4`. What will the judge say? With 256 samples it would find a bias of 0.16 % in the whole picture.
Which one can it find with four?

### Answers

**1.** The judge refuses it: red is 0.6 % too dark in all, up to 2.9 % in one region, and z is 29 where 4.35 is allowed. Red most of all, because the walls send back more red than green and blue, so red light goes round for longest. Nobody would see that in the picture.

**2.** "TOO NOISY to judge", although nothing is wrong. A 64th of the samples makes the noise about 8 times as large, so that only a bias of more than 1.2 % would be found. A judge that says "right" to such a picture says it to wrong ones as well.

## Further reading

- Eric Veach, *Robust Monte Carlo Methods for Light Transport Simulation*,
  1997: the mathematics of what is computed here.
  <https://graphics.stanford.edu/papers/veach_thesis/>
- Matt Pharr, Wenzel Jakob, Greg Humphreys, *Physically Based Rendering*:
  the white furnace and Russian roulette.
- Alisa Jung, Johannes Hanika, Carsten Dachsbacher, "Detecting Bias in Monte Carlo Renderers using Welch's
  t-test", Journal of Computer Graphics Techniques 9(2), 2020: regions, and how their answers are spread.
  <https://jcgt.org/published/0009/02/01/>
- Edwin Wilson and Margaret Hilferty, "The Distribution of Chi-Square", 1931: the cube root.
- Kartic Subr and James Arvo, "Statistical Hypothesis Testing for Assessing
  Monte Carlo Estimators", 2007: comparing renderers by tests like this.
- Christopher Kulla and Alejandro Conty, "Revisiting Physically Based Shading
  at Imageworks", 2017: the light between microfacets.
- Jonathan Dupuy and Anis Benyoub, "Sampling Visible GGX Normals with
  Spherical Caps", 2023: <https://arxiv.org/abs/2306.05044>
