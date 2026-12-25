# Light from everywhere

## Why

This part builds a **path tracer**, a renderer that follows light from surface
to surface. How it does so is the subject of the [next
chapter](02-following-light.md). This one prepares an answer it needs all the time.

Outdoors, light does not come from the sun alone. The whole sky shines, and
in a photograph of a real place every wall and cloud does too. At every point it
reaches, the path tracer has to ask: how much light arrives here from all those
directions?

It can only try some; one direction that is tried is called a **sample**. Trying them
blindly works for an even sky and fails
for a sky with a sun in it. In our test photograph the 100 strongest texels
of 524 288 hold 56.9 % of all light. A floor under it lit by 300 000
directions chosen evenly came out at 2.63; the right value is 5.46. The sun
had hardly been hit.

## The idea

Store the light from all directions as one picture, wrapped around the world
like a map around a globe. Then choose directions from the picture so that
bright places come up often and dark ones rarely.

Choosing unevenly would make bright places count too much, so each sample is
divided by its chance of being chosen. A place ten times as likely counts a
tenth each time. The average comes out right for any way of choosing, as
long as everything that shines has some chance. Choosing well only makes the
result settle sooner. What has not settled yet is seen as *noise*: neighbouring
pixels have tried different directions and come out differently bright.

{{diagram: diagrams/chosen-directions.svg}}

An invented sky, seen from the side, with a sun that is about thirty times as
bright as the rest. The bars show how bright the sky is where. On the left,
twelve directions chosen evenly. Half of all such dozens miss the sun, as this one does,
and find on average 37 % of the light. If one of the twelve hits it, they find
132 %. No dozen is right, only the mean of very many. On the right the same twelve random
numbers choose by brightness. Six of them go to the sun, on average it is almost eight. Each of these counts for
less, and any dozen comes close. The last line is the typical error of a single sample, as a multiple of
the right answer.

## The details

**Which way is where.** The picture is twice as wide as high. The top edge
is straight up (+Y), the bottom edge straight down. The centre is −Z, where
a camera with yaw 0 looks; three quarters of the way to the right is +X, on
that camera's right hand, so writing in a photograph is not mirrored. The
left and right edges meet at +Z.

**A pixel is not a pixel.** Rows near the top cover much less of the sphere
than rows at the horizon. In a picture of 512 rows, a texel of the first row
covers 326 times less than one at the horizon. How much of the sphere around a
point something covers is called its **solid angle**. A texel's chance must follow
the light that comes through it: brightness times solid angle.

**Between the texels.** Light is interpolated between texel centres;
otherwise the photograph behind the scene would show squares of 0.35
degrees. But then a bright texel also shines into the cells around it. If the
chance came from the texel alone, a black cell beside the sun would have
light and no chance, and that light would be lost. So a cell's weight is the
*interpolated* light integrated over the cell, which can be done exactly:
the average along a row is 1/8 of the left neighbour, 3/4 of the texel and
1/8 of the right one, and across rows a small formula takes the changing
solid angle into account. The chance is above zero wherever there is light.
Inside a cell all directions are equally likely while the light varies a
little; that is the noise that remains.

**The poles.** The usual way chooses a point of the flat picture and
converts its chance by dividing by the sine of the angle from the pole,
which goes to zero there. We avoid the division. Within a row, the height y
is chosen evenly, and equal steps of height are equal areas on a sphere
(Archimedes). Every direction in a cell then has the same chance per solid
angle, one number, stored beside the colour.

One trap is left. Near the pole y is almost 1, and the distance from the
axis computed as √(1 − y²) has lost most of its digits. The table therefore
stores sin² and cos² of half the angle for every row edge. Both are chosen
between linearly, y is their difference, and the distance is 2√(sin² · cos²),
exact at both ends.

**Choosing in one step.** An alias table has as many slots as items, all
equally likely. A slot belongs to one item up to a threshold and to one other
item above it. The large items fill what the small ones leave over. One
random number picks the slot, and its remaining digits decide between the
two. There is no search and no loop, however large the picture. One table
chooses the row, one per row the column. What is left of each random number
then picks the place inside the cell.

A random number between 0 and 1 in 32-bit floating point has 24 binary digits. A picture of 1024 columns uses
10, which leaves 14 for the threshold and the place. This is why the width
is limited to 8192.

**The sun in a photograph** is kept as it is. In our clear sky the brightest
texel is 71 923, the average 0.87. Many renderers cut such values off to
avoid white specks; that darkens every picture lit by the file, and a
reference may not do it. Only values above a billion are refused, as damage.
The scene's own sun has to be switched off with such a photograph (`--set
sun_strength=0`), or there are two.

**A night that is calculated.** With `--set night=1` the picture is not a
photograph and not the formula of the day, but a night over a city: deep blue
above, a warm glow of street lamps along the horizon, brightest where the
centre lies, and on request clouds and stars. Real nights are about a million
times darker than days. Ours is only a hundred times darker, so that it goes
together with signs and lamps whose light is about 1.

Clouds are smooth noise laid on a flat layer above us, finer and weaker noise
on top of it, and the city lights them from below. So a cloudy sky over a city
is brighter than a clear one: ours by a factor of 4.5, more than 45 degrees up. Towards the
horizon the noise becomes finer than a texel. There it is replaced by its
mean, or it would glitter.

Stars are points, and a point does not fit into a table of texels. Each is
drawn as a soft spot two texels wide, measured in angles, so that it is round
straight above as well, where texels are narrow slivers. With stars the picture
has 2048 texels in a row instead of 1024.

It all goes through the same tables as a photograph. The path tracer does not
know that it is night, and nothing about choosing directions had to be proven
again. The same is true of the sky for every hour of the day, which came later, in
[part 8](../08-sky/01-the-colour-of-the-hour.md).

{{figure: figures/04-night-sky.png}}

The figure needs no renderer: `test_night_sky <folder>` calculates it.

**The moon is the sun.** The scene has one strong light far away, with a
direction, a size and a colour. By night the moon takes its place: cooler and
some fifty times weaker.

**Files are not trusted.** `stb_image` reads the file, but carries on with
zeros when it ends early: a file cut in half would load with a black lower
half. We hand it the bytes through a function that notices when more is
asked for than exists. The size is checked before memory is allocated.

**No way out of the table.** On a GPU a wrong index can reset the driver.
Every index is limited as a whole number just before use, because "not a
number" passes through ordinary comparisons in unexpected ways. The lookup
decides on the bits of the number instead.

**Two layouts for one struct.** A shader is told about the tables by one struct:
three addresses and the sizes. It takes 64
bytes in push constants and uniform buffers. Read through an address, the
same struct has 56, because the shader compiler packs it more tightly there.
Our C++ version is the 64-byte one.

## In our code

The weights and the alias tables:

{{code: src/base/environment.cpp#weights}}

{{code: src/base/environment.cpp#alias}}

The lookup and the choice of a direction, in the shader:

{{code: src/base/shaders/environment.slang#light}}

{{code: src/base/shaders/environment.slang#sample}}

The computed sky, so that both renderers show the same one:

{{code: src/base/environment.cpp#sky}}

The night: the clear sky, and the clouds before it.

{{code: src/base/night_sky.cpp#night}}

{{code: src/base/night_sky.cpp#stars}}

The renderer of part 3 does not follow paths and cannot sum up a picture for
every pixel. Mirrors read the picture; for the wide view of a matt surface
three colours stand in, chosen so that a floor, a ceiling and a wall get
exactly the light the picture gives them:

{{code: src/base/night_sky.cpp#colours}}

## Checking it

A copy of the shader's lookups in C++ is tested on the CPU
(`environment`), and the GPU test (`gpu_environment`) compares the shader
with the copy. To look at it, let one of the photographs light a room
(`scripts/fetch-models.cmake` downloads them):

    build/release/vkplay.exe --model assets/models/path_scene.gltf --environment assets/downloaded/environments/kloofendal_43d_clear_puresky_1k.hdr --set sun_strength=0 --set renderer=1 --screenshot shot.png

**The tables.** For each picture the chances sum to 1 within 4 · 10⁻⁸, and
what the alias tables really do differs from the stored chance by at most
1.6 · 10⁻⁸.

**All light.** 300 000 samples each, against the exact sum. Behind ± stands the
*standard error*, how far such an estimate typically is from the truth ([Proving it
right](03-proving-it-right.md#the-details) says where it comes from):

| Picture | Exact | Estimate |
|---------|-------|----------|
| computed sky | 4.80725 | 4.80731 ± 0.00009 |
| the same light everywhere | 6.97622 | 6.97622 |
| noise over five orders of magnitude | 368.19 | 368.32 ± 0.46 |
| one bright texel | 530.1 | 529.5 ± 1.0 |
| one bright texel at the top pole | 29.93 | 29.97 ± 0.07 |
| clear sky with sun, photograph | 10.882 | 10.870 ± 0.010 |
| living room, photograph | 9.1002 | 9.1007 ± 0.0008 |

A black picture has no brightness to follow. All directions are then
equally likely, and the light is 0.

**The distribution.** A million samples are counted per cell and compared
with the light in each cell, added up separately. The chi-square test takes all
differences together and says how far they are from chance: 1.0 standard deviations for the noise
picture, 0.1 for the pole. Up to 4 are allowed.

**What it brings.** Noise of a single sample, as a multiple of the value, for
a white floor facing up:

| Light | directions chosen evenly | by brightness |
|-------|--------------------------|---------------|
| computed sky | 1.2 | 0.96 |
| living room | 1.7 | 1.35 |
| clear sky with sun | about 250 | 0.90 |

Halving noise takes four times the samples. For the sunny sky, choosing by
brightness saves a factor of (250 / 0.9)², about 77 000. The 250 is itself
a rough number, since it depends on how often the sun happened to be hit.

**The sky.** The picture of 1024 × 512 texels is at most 0.012 off the
formula, at the lower edge of the soft horizon, and holds the same light to
about 1 part in 100 000. The formula exists in the shader and in C++; the test
compares the two texts character by character.

**The night.** `night_sky` checks what makes it one: at most 3 % of the day's
light above, blue above, warm and at least three times as bright at the
horizon, brightest where the city is, brighter with every cloud, no stars
through closed clouds or below the horizon, no seam behind us. The starry sky
and the cloudy one also go through all tests of the tables: 0.106639 ± 0.000007
estimated for 0.106639. The three colours are within 0.1 % of a sum over
320 000 directions.

**Files.** Two small files, cut off at every possible length: all refused. Of
3000 damaged ones, 1650 could still be read, and lookups in them stayed
inside the tables.

**Mistakes made on purpose.** Seventeen on the CPU, one at a time; sixteen were caught. Some of them:

| Mistake | How it showed |
|---------|---------------|
| rows weighted without their solid angle | chances sum to 0.68 for the sky |
| a cell's weight ignores its neighbours | light of the single texel is lost |
| above and below swapped in the row formula | only pictures with strong contrast notice |
| picture mirrored, lookup and choice alike | only the test of the directions notices |
| height within a row chosen evenly by angle | single texel at the pole, evenness within cells |
| random number not rescaled after the slot is chosen | evenness within cells |
| no wrap at the left edge | noise and the texels in the corners |
| files cut off are accepted | 2336 of the shortened files load |

The one that passed was a missing index limit in `environment_pdf`. The
step before it already keeps the position below 1, so the limit is a second
lock on the same door. With both removed the test fails.

**On the GPU.** `gpu_environment` asks both of our GPUs the same 262 144
questions and compares with the copy in C++. Both choose the same texel
every time. Directions differ by at most 4.2 · 10⁻⁷ on the NVIDIA GPU and
3.4 · 10⁻⁵ on the Intel one, whose sine and arctangent are coarser; that is
less than a hundredth of a texel. 2744 further questions with infinite and undefined
input all get finite answers. Before the first run the shader was
translated to C++ by the shader compiler and run on the CPU through the same
comparison: directions agree to 1.2 · 10⁻⁷ in 262 144 queries. That proves
the text of the shader, not the driver's sine and arctangent.

## What went wrong

**Noise that hides itself.** Both ways of choosing must give the same light
on the floor, within four standard errors. For the sunny photograph the
evenly chosen directions gave 2.63 and the others 5.46, less than half, and
the test passed. That is correct: with 300 000 samples the error of the even
way is about 2.5. But it means this comparison proves nothing for that
picture. The proof there is the sum over all texels, 10.882 against 10.870.
More generally, an estimate that has missed the sun does not know it, and
its own error estimate is too small as well.

**A layout that depends on the reader.** Before writing the C++ struct we
compiled a small shader to look at the offsets. The same struct had `size` at
byte 32 in push constants and at byte 24 behind an address. With one C++ struct for
both, one of them would have read a wrong size, and with it addressed
memory outside the tables.

**A lock on a wall.** The alias table had a special case for items of weight
zero left over by rounding. Removing it broke no test, so we wrote one with
5000 pictures made for the case, and it still broke nothing. The case cannot happen: while
an item of weight zero waits, the large items together have a whole slot to
give, and rounding errors are a million times smaller than that. The special
case is gone, the test stayed. It fails when the table is built wrongly.

**Noise blamed on the stars.** A test compared two calculations of metal balls
under the night sky, with different random numbers, and they disagreed by five
times what was expected. The stars were the first suspect: small, bright, and
new. Measured one by one, clouds gave an error of 1.2, stars 1.0, the moon 8.8.
Moonlight thrown onto the floor by rough metal is found by chance only, and
sunlight would be just the same. The metal is now tested without a moon, and
the moon in a scene without metal.

## Try it yourself

**1. By chance.** The sun is 0.53 degrees across. A ray leaves the ground in a direction chosen evenly from the half of the sky above it. How many such rays does it take, on average, to hit the sun once?
(A cap of the radius a covers 1 − cos a of a half sphere.)

**2. A night with clouds.** With `night=1` a city lies around the scene. Will the room get darker if clouds cover the sky, or brighter? Look at the floor in front, first like this and then with `clouds=1`:

    vkplay --model assets/models/path_scene.gltf --camera 0,1.5,3.5,0,0 --size 480x270 --set renderer=1 \
        --set samples=512 --set exposure=4 --set night=1 --set clouds=0 --screenshot x.png

### Answers

**1.** 1 − cos 0.265° = 0.0000107, once in 93 500 rays. And that one ray has to bring the light for all the others. This is the noise of 250 times the value that the table shows, and the reason why bright directions are chosen on purpose.

**2.** Brighter, and warmer. The city shines on the clouds from below, and they send its light back: 4.5 times as much from overhead. By day clouds take light away; by night over a town they bring it.

## Further reading

- *Physically Based Rendering*, 4th edition, sections 12.5 ([infinite area
  lights](https://pbr-book.org/4ed/Light_Sources/Infinite_Area_Lights)) and A.1 (the alias method)
- Michael Vose, *A Linear Algorithm for Generating Random Numbers with a
  Given Distribution*, 1991
- Greg Ward, *Real Pixels*, in Graphics Gems II, 1991: the .hdr format
- [Poly Haven](https://polyhaven.com): the photographs, free for any
  use (CC0)
