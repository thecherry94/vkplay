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
Compiled code is not shared, not even the material formula. That formula
exists here in two more spellings: with vectors in the tracer, by angles in
the exact answers.

**A mean and its error.** One sample of a pixel varies with some variance.
The mean of n samples varies with a n-th of it. The square root of that is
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
370 times. But we ask 195 questions: 64 regions and the whole picture, three
colours each. Beyond 3 among so many is ordinary. The limit is raised until
the *largest* of 195 exceeds it once in 370 pictures: 4.35.

**The whole picture is one of the questions**, and the sharpest for small
errors everywhere: averaged over all pixels, the noise is smallest. The
regions find errors that are strong but local, or that cancel.

**What a passed test means.** "No difference found" is worth as much as the
smallest difference that would have been found. The comparison prints it:
the bias of the whole picture it would notice nine times in ten.

**What is not held against the renderer.** A relative difference of
0.01 %, for 32-bit arithmetic. And the average must be taken in light, so
the picture is saved before tone mapping, as floating-point numbers. In an
8-bit PNG a step is up to several percent of a dark value.

**Agreements.** Some things are choices, not truths, and both tracers must
make the same ones. A test scene must avoid what is not agreed.

- The triangle's own plane decides what is above a surface; light from below
  it counts as nothing, even if the shading normal faces it.
- The back of a sheet with two sides is shaded with the normal turned round.
- Textures are read at their finest level.
- "At most N bounces" means light scattered up to N times between its source
  and the eye. Light found after the last scattering still counts.
- Light that bounces between microfacets is returned by Kulla and Conty's
  formula, on every surface, with the fitted polynomial of `pbr.slang`. How
  well that polynomial fits is a question for `gpu_pbr`, not for this test.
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
| wrong pdf (masking left out) | corner | 101 | 9 |
| roulette without compensation | sphere | 174 | 6 |
| sun counted twice | floor | 288 | 4 |
| base colour squared | corner | 547 | 10 |
| one bounce too few, of two | corner2 | 276 | 1 |
| sky from below | sheet | 2826 | 6 |
| back's normal not turned round | sheet | 38 | 2 |
| sun not blocked | sheet | 34 | 3 |
| normal map ignored | sheet | 52 | 2 |
| holes filled | sheet | 23 | 1 |
| roughness not squared | floor | 131 | 8 |

A picture without a mistake was accepted in all 200 trials, 20 in each of
ten scenes. Its largest z was 4.11.

The weakest are the filled holes (23), the unblocked sun (34) and the normals
of backs (38). They change a small part of one picture. A scene without the
feature notices nothing: that is why `sheet` exists.

**What stays unnoticed.** A limit of 16 bounces instead of none passes in
every scene without a limit of its own. One bounce too few is found with a limit of
4 or 8 in the closed room (at 8 it is 1.4 % too dark), but not with 16.
By the same rate the light lost there beyond 16 bounces is about 0.03 %
(estimated). So whether 16 is counted exactly right must be judged with a
small limit, which is what `corner2` is for, and `sphere1` and `squares2` where
the light comes from things that glow.

{{code: src/base/reference/CMakeLists.txt#reference-tests}}

**How small a bias is found?** Tried out: 40 pictures of a scene, each
made a little brighter, and counted how often that was noticed.

| Scene | Samples | Predicted | Noticed there | At half of it |
|-------|---------|-----------|---------------|---------------|
| corner | 512 | 0.116 % | 40 of 40 | 2 of 40 |
| panel | 128 | 2.06 % | 39 of 40 | 4 of 40 |

Pictures without a bias were never refused. So the prediction can be
trusted. For 4096 samples per pixel, as the renderer's tests take, and a
renderer as noisy as the CPU tracer:

| Scene | Bias found | | Scene | Bias found |
|-------|------------|-|-------|------------|
| sphere | 0.031 % | | floor | 0.050 % |
| mirror | 0.038 % | | rough | 0.058 % |
| sheet | 0.039 % | | metals | 0.061 % |
| corner2 | 0.043 % | | panel | 0.39 % |
| squares | 0.047 % | | corner | 0.049 % |

The panel is the weak one. Its paths find the light only by chance.

**The renderer.** Not judged yet: the tests are written
(`src/scenes/model/reference_tests.cmake`) and wait for the GPU path tracer.

| Scene | largest z | difference of the whole picture | bias that would be found |
|-------|-----------|---------------------------------|--------------------------|
| GPU RESULTS TO COME | | | |

GAP: the shader's deliberate mistakes and by how much each is caught.

GAP: the same on the Intel GPU.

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
  was significant. A picture in which not even a bias of 5 % would show now
  counts as wrong.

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

## Further reading

- Eric Veach, *Robust Monte Carlo Methods for Light Transport Simulation*,
  1997: the mathematics of what is computed here.
- Matt Pharr, Wenzel Jakob, Greg Humphreys, *Physically Based Rendering*:
  the white furnace and Russian roulette.
- Kartic Subr and James Arvo, "Statistical Hypothesis Testing for Assessing
  Monte Carlo Estimators", 2007: comparing renderers by tests like this.
- Christopher Kulla and Alejandro Conty, "Revisiting Physically Based Shading
  at Imageworks", 2017: the light between microfacets.
- Jonathan Dupuy and Anis Benyoub, "Sampling Visible GGX Normals with
  Spherical Caps", 2023.
