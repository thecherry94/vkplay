# Light in the air

## Why

Between the camera and the things in a picture there is air, and so far ours
is perfectly clear. The sun falls through the lattice above the dyer's yard
and draws a pattern on the floor, but of the light on its way down there is
nothing to be seen. In a dusty or misty yard one sees it as beams. Fog also
tells how far away things are, and it takes the hard edge off a night.

## The idea

Fog does two things to the light that comes from a wall to the camera. It
takes some of it away, more over a longer way. And it adds light of its own:
tiny drops all along the way are lit by the sun and by the sky, and send a
little of that towards us. Where the way crosses a sunbeam, the drops shine;
where it crosses shade, they do not. That is all a beam is.

The first part can be calculated exactly. The second would need a ray to the
sun from every point of the way. We take a single point per frame, chosen at
random, and let neighbours and earlier frames do the rest.

{{diagram: diagrams/fog-ray.svg}}

## The details

**How much is hidden.** Fog of a given **density** takes the same share of the
light on every metre. After a way through fog of density σ the light is dimmed
to exp(−σ · length). Our fog gets thinner with height, as mist over the ground
does: at the height y the density is σ · exp(−y / H). The sum of the density
along a straight line, the **optical depth**, still has a formula, so there is
no need to walk along the line in steps, as many programs do.

**Which point.** Light from a drop far back in the fog has to pass the drops
in front of it. So the near ones matter more. We choose the point with exactly
the probability with which its light gets through: draw a random share of what
the fog hides in total, and ask at what distance that share is reached. This
formula, too, can be turned round. Every point then counts the same, and the
mean over points is the light, without any weights.

**Which way the light goes on.** Drops send most light on almost in the
direction it had, and little back. The curve that says how much goes where is
the **phase function**; the usual one has a single number, from −0.9 (back) to
0.9 (ahead). At 0.6, our default, fog in front of the sun is 64 times as bright
as fog behind us. That is why beams show against the light.

**The light of the surroundings** comes from everywhere. One more ray goes in a
direction chosen by the phase function, or, for a quarter of the points, by
the brightness of the sky. Both chances together go into the division, as in
[Following light](../04-path-tracing/02-following-light.md), so a
photograph with a sun in it leaves no bright dots.

**White fog in white light must be invisible.** This decides a question that
sounds harmless: is the light on its way from the sun to the drop dimmed by the
fog, too? In reality yes, but what is taken away there is not lost. It is
scattered on and arrives from other sides. We scatter light only once, so
dimming it on the way in would simply lose it, and fog in even light would be
grey. We let it arrive undimmed: `sun_strength` is what reaches the scene,
fog or no fog. In light that is the same from all sides the result is then
exactly right, however thick the fog is.

**Lamps.** By night the light in the fog comes from lamps: signs, lanterns, lit
paper shades. Each lights mostly the fog close to it, and the point chosen for
the sun is seldom close to one. So the fog looks at a second point, and here
the lamp comes first and the place afterwards. From the lamp the line of sight
is seen under a certain angle. Near the lamp the light is strong, but a metre
of the line there covers a large part of that angle; far away the light is
weak, and a metre covers little of it. The two cancel out: every degree brings
about the same amount of light. So a random degree is chosen, not a random metre.
This is **equiangular sampling**.

{{diagram: diagrams/fog-lamp.svg}}

The lane has 8992 glowing triangles. As in [Choosing lamps](06-choosing-lamps.md)
the fog looks at several points on lamps, here each with its own place on the
line, keeps one by the light it would bring, and sends one ray to it. That
chapter weighs the chosen lamp against a path that finds the same lamp by
chance. Here there is nothing to weigh: the ray to the surroundings brings
only what it finds in the sky, never a lamp. And a lamp that shines straight
into the camera is drawn as a surface; the fog in front of it hides a part,
and adds only light that was turned on the way.

The candidates do not choose independently. One looks in the first eighth of
the list of lamps, the next in the second, and so on, and their places on the
line move on by the golden ratio. This costs nothing. With two lamps it is
worth 70 % more candidates, in the lane 20 %.

**A quarter of the pixels.** Two rays for each pixel would be affordable but
not needed: light in fog changes slowly across the picture. What changes fast
is how much fog there is, at the edge of a pillar for example. So the two are
kept apart. For one pixel in four we store the light as if one saw nothing
but fog. How much of it is seen each pixel then calculates for itself, with
the exact formula. The edge of the pillar stays sharp although the light behind
it is coarse.

**Memory.** Light in fog belongs to no surface that could be followed from
frame to frame. We take the point in the middle of the light, with as much of
it coming from before as from behind, and look where it was in the previous
picture. From there the mean of up to 32 frames is taken over.

**Who may help whom?** The usual question is whether two pixels are equally far
away. Here it is better to ask whether they look through equally much fog. Two
walls at 200 and 300 metres in thick fog are both invisible, and their pixels
can share everything. A pillar at 3 metres and the wall behind it cannot. From
a third less fog on, nothing is shared. This rule serves the memory, the blur
and the way back to full size.

**Spread, not random.** The point on the line is not chosen by an ordinary
random number. A pattern makes neighbouring pixels choose places far apart, and
from frame to frame each moves on by the golden ratio. A few pixels and frames
together then cover the whole way evenly.

**The price.** Half a ray per pixel of the render size, three quarters with
lamps, and 12 bytes of memory. On the RTX 2000 Ada, in the lane:

| Render size | rays, no lamps | rays, 8 candidates | rays, 32 candidates | filter | into the picture |
|---|---|---|---|---|---|
| 1920×1080 | 0.29 ms | 1.41 ms | 3.06 ms | 0.21 ms | 0.13 ms |
| 960×540 | 0.09 ms | 0.37 ms | 0.78 ms | 0.06 ms | 0.03 ms |

The filter was measured with two steps of the blur; now it takes three.

**Steam** is thick fog in a small place, and it moves. Over a pot, over a
manhole cover it rises, tears into billows and dissolves. With that the formula
for what is hidden is gone, and the memory seems to be in trouble as well: what
was here a frame ago is somewhere else now.

Both become simple once two questions are kept apart. *How dense is it here?*
changes all the time and has fine detail, but needs no rays. Every pixel of the
picture walks through the plume itself, in 16 steps that depend on nothing
random. The same moment gives the same picture, so nothing can flicker. *How
bright is it here?* needs rays, but hardly changes, because the lamps and the
walls stay where they are. Only the drops move. So the light is not kept in the
picture, as for the fog, but in the world: around each plume lie 256 cells, and
each holds the mean light of 48 frames. When the camera turns, nothing
has to be found again. Only when it walks past, the memory gets shorter: the light in a
cell is what the drops there turn *towards the camera*, so it holds as long as
one sees the plume from about the same side, within 7 degrees.

{{diagram: diagrams/steam-cells.svg}}

The column is a cone with its tip cut off, three times as wide at the top as below. The wind
leans it over, and it sways a little. Where a line of sight enters and leaves such a cone is a
quadratic equation, so all 16 steps fall where there can be steam. The billows are **value
noise**: random numbers on the corners of a grid with a smooth passage between
them. The grid rises with the clock, and the higher, the more of the noise counts as a hole:
the column tears into single wisps. The random numbers come from whole numbers
only, which no GPU rounds, and they repeat after 128 cells, so that after days the
position in the grid is still exact.

The plumes are mixed into the finished picture, the nearest first, until nothing behind
can be seen any more. What lies behind a plume, fog included, is dimmed. Fog in front of it stays, and dims what the plume adds:

    picture = T · picture + (1 − T) · (fog in front + clear air in front · light in the steam)

In front of a white wall in white light all of this must vanish, as with the fog.

**What it leaves out.** Surfaces are lit as if the air were clear, and mirrors
show no fog. Light from lamps, like that of the sun, arrives in the fog
undimmed. The reference path tracer
does not know it, so there is no exact picture of a whole scene to compare
with, only the exact answers below.

## In our code

{{code: src/base/shaders/fog_medium.slang#optical-depth}}

{{code: src/base/shaders/fog_medium.slang#phase}}

One point per pixel and frame, and the pattern that spreads the points:

{{code: src/base/shaders/fog.slang#scatter}}

{{code: src/base/shaders/fog.slang#steps}}

A lamp and a place for it:

{{code: src/base/shaders/fog_lamps.slang#lamp-place}}

{{code: src/base/shaders/fog_lamps.slang#lamp-in-fog}}

Then the memory, how long it may be, and the way into the picture:

{{code: src/base/shaders/fog.slang#remember}}

{{code: src/base/fog.cpp#air-memory}}

{{code: src/base/shaders/fog.slang#apply}}

It is added before the upscaler, which then smooths it like everything else:

{{code: src/scenes/model/model_scene.cpp#fog}}

The steam: what each pixel does, and the light in the cells.

{{code: src/base/shaders/steam_column.slang#steam-density}}

{{code: src/base/shaders/steam_column.slang#steam-crossing}}

{{code: src/base/shaders/steam.slang#steam-light}}

{{code: src/base/steam.cpp#steam-memory}}

{{code: src/base/shaders/steam.slang#steam-mix}}

A model brings its plumes along in a file `steam.txt` in its folder, one line for
each: place, radius, height, density, speed, and if wanted how far the wind carries
it. At most eight.

## Checking it

    vkplay --model assets/models/showcase/showcase.gltf --camera -4.3,1.6,-3.7,-125,-4
        --set renderer=2 --set sun_azimuth=62 --set sun_elevation=40 --set sun_size=0.53
        --set exposure=1.5 --set fog=0.06 --set fog_height=10

{{figure: figures/05-fog.png}}

`fog` is the density at height 0 as a share per metre, `fog_height` the height
over which it falls to 37 %, `fog_forward` the number of the phase function.
Without `fog` nothing is calculated. `fog_lamps` is the number of candidates,
0 to 32; with 0, or with `lights=0`, lamps do not light the fog.

By night, in the umbrella mender's lane:

    vkplay --model assets/models/night_alley/night_alley.gltf --camera 0.1,1.15,4.9,0,-4
        --environment assets/models/night_alley/night_sky.hdr --set renderer=2
        --set sun_strength=0 --set exposure=1.6 --set bloom=0.05
        --set fog=0.05 --set fog_height=6

{{figure: figures/05-fog-lamps.png}}

**Against small steps.** `fog_on_cpu` runs the shaders on the CPU, in a world
that consists of one box, and calculates the same light in another way: with
1000 small steps along each line, in double precision.

| What | Result |
|------|--------|
| what is hidden: thin and thick fog, up, down and level, from 0.3 to 40 m | at most 0.001 off |
| white fog in white light, before white things | invisible within 0.0005 |
| the computed sky, open and below a roof | within 0.5 % and 1 % |
| beams beside the edge of a roof, mean of 256 frames | all pixels together within 0.0002 |
| the same, one frame, unfiltered | 0.063 off on average |
| the same with memory and blur, one ray to the sun per frame | 0.015 off |
| walking at 3 m/s and turning by 60° per second | 0.022 off |
| a still picture | changes by 0.2 % of its light per frame |
| a mean of 64 frames | keeps 100.00 % of the light |
| two lamps and a board that throws a shadow, mean of 20 000 frames | within 0.2 % |

The beams in this test have a brightness of up to 0.62. Its picture has only
64×36 pixels, so the blur is 15 to 30 times as wide there as in a real one;
most of the 0.015 is beams that are blurred, not noise.

**Is it calm?** Noise that a blur spreads out becomes large, faint clouds, and
when the camera moves they crawl. One picture hardly shows it, a film does. In
the lane, five frames of a slow walk towards the bar and four of a turn below
the umbrellas were compared with the mean of 100 frames of a camera at rest at
the same place. The numbers are changes from frame to frame that should not be
there, in steps of 255, over blocks of 8×8 pixels (*swim*), and how far blocks
of 32×32 have drifted in the whole film:

| Memory, steps of the blur, candidates | walk: swim, drift | turn: swim, drift |
|---|---|---|
| 16 frames, 2 steps, 8 | 1.33, 1.05 | 1.39, 0.84 |
| 16, 3, 8 | 1.16, 0.88 | 1.23, 0.69 |
| 16, 4, 8 | 1.14, 0.80 | 1.21, 0.65 |
| **32, 3, 8** | 1.14, 0.86 | 1.21, 0.66 |
| 32, 4, 8 | 1.14, 0.83 | 1.21, 0.64 |
| 64, 4, 8 | 1.14, 0.88 | 1.21, 0.64 |
| 32, 3, 32 | 1.14, 0.85 | 1.23, 0.61 |

Below 1.14 and 1.21 it does not go: that is what the edges of things
contribute. We took the settings in bold. A fourth step of the blur gains
almost nothing more and widens the soft edges of beams, and four times the candidates cost
twice the time.

**What candidates and places are worth.** The noise of a single frame, as the
error of a pixel (rms) in shares of the mean light that lamps bring to the fog.
One ray goes to a lamp in every case, only the number of candidates differs:

| Candidates | 1 | 2 | 4 | 8 | 16 | 32 |
|---|---|---|---|---|---|---|
| two lamps (`test_fog --lamps 20000`) | 4.4 | 2.9 | 1.8 | 1.25 | 0.9 | 0.7 |

Three ways to choose the place, with eight independent candidates:

| Place chosen | two lamps | lane, thin fog (0.05) | lane, thick fog (0.3) |
|---|---|---|---|
| by opacity | 3.1 | 6.7 | 7.0 |
| by angle | 1.6 | 3.8 | 3.0 |
| by either, with equal chance | 1.7 | 5.8 | 2.7 |
| by angle, candidates spread evenly | 1.25 | 3.0 | 3.4 |

The numbers from the lane come from one frame each, and a few bright dots
decide them: without the worst 0.1 % of the pixels all four lie between 1.9 and
2.4. Most of that is the question whether a lamp is hidden, which no choice of
the place can answer. We kept the angle, the simplest of those that make no
such dots, and removed the others. In the lane lamps bring 16 % of all light in
the picture through thin fog, and 64 % through thick fog.

The tests `fog_gpu_*` ask whether the GPU draws the same picture as the CPU,
whether fog that is switched off leaves a trace, and whether a cut is noticed.
All 24 tests of the fog pass on the RTX 2000 Ada.

**Steam.** `--set steam=1` switches on what `steam.txt` describes; other numbers make
it thinner or denser. `--set time=5` holds it still.

    vkplay --model assets/models/night_alley/night_alley.gltf --camera 0.45,1.5,-0.2,24,-12
        --environment assets/models/night_alley/night_sky.hdr --set renderer=2
        --set sun_strength=0 --set exposure=1.5 --set bloom=0.05
        --set fog=0.04 --set steam=1 --set time=5

{{figure: figures/05-steam.png}}

`steam_on_cpu` has the density written down a second time, in double precision, and
takes 3000 steps:

| What | Result |
|------|--------|
| a calm column through its middle, for which there is a formula | 0.5391 gets through, 0.5395 is right |
| billows from five sides, from above and from inside, at three moments, one after eleven days | at most 0.004 off on average; 0.16 in single pixels that look down the whole column |
| white steam in white light | invisible within 0.0003 |
| the same in white fog | within 0.0034 |
| half in the shade of a box | 0.0012 off |
| thick fog in the shade in front of steam in the sun | 0.0023 off |
| two lamps | all pixels together within 1 % |
| walking past two lamps' light at 1.4 m/s, 1.5 m away | 12 % off, 4 % when standing |
| the lane, clock held, change per frame in blocks of 8×8 pixels | 0.22 of 255 over the cart, 0.08 over the manhole cover |

GAP: the tests `steam_gpu_*`, the time of the passes "steam light" and "steam", and films.

**Mistakes made on purpose**, each caught:

| `break=` | Mistake | How it shows |
|---|---|---|
| 130 | as dense at every height | up to 1.0 off |
| 131 | light turned back instead of ahead | bright in the wrong half of the sky |
| 132 | the memory stays at the same pixel | 0.057 instead of 0.022 off while walking |
| 133 | neighbours with other fog taken for equal | the pillar's edges are off by 0.11 instead of 0.008 |
| 134 | nothing throws a shadow | no beams |
| 135 | a cut is not noticed | the old place shines through |
| 136 | places chosen by angle are weighted as if chosen by opacity | 2.4 times the light of the lamps |
| 151 | steam is seen through walls | up to 0.17 off |
| 152 | the fog in front of steam is forgotten | 0.0093 instead of 0.0023 off |
| 153 | billows do not rise with the clock | 0.081 instead of 0.004 off |
| 154 | light is remembered however the camera moves | 47 % instead of 12 % off when walking past |
| 171 | light that has changed is remembered | 94 % of the old light in the first frame, instead of none |

## What went wrong

**A picture too small for its test.** Without any shadows the sun in fog has an
exact answer in every pixel, and the test found errors of 0.2 beside the sun.
The shader was right. A picture 64 pixels wide that shows 90 degrees has pixels
as wide as three full moons, and the blur mixed directions ten degrees apart,
over which the glow around the sun changes a lot. Seen through a window of 11
degrees, the error is 0.02.

**A mistake that left no trace.** The test for cuts turned the camera by 120
degrees and compared with a fresh start. With mistake 135, which ignores the
cut, the pictures were identical all the same: nothing of the old picture was
in view any more, so the memory rejected all of it by itself. A turn by 15
degrees shows the mistake. Every deliberate mistake has to be seen failing
once, or the test proves nothing.

**Light lost in storage.** The first version kept its mean in 16-bit numbers
without rounding. NVIDIA's GPUs cut off the digits that do not fit, a little
each time, and a mean is stored again in every frame. The first tests did not
see it, because their pictures rounded. With pictures that cut off as the GPU
does, a mean of 64 frames kept 99.47 % of the light. Rounded before it is
stored, it keeps all of it. The denoiser had the same mistake
([Denoising](05-denoising.md)).

**Clouds nobody ordered.** The first pictures from the GPU looked like a foggy
lane, with a little smoke below the lamps. There is no smoke in this scene.
It was noise: too few samples, which the blur had turned into soft patches,
and they would have crawled as soon as somebody moved. All tests had passed,
since the light was right on average. A longer memory and a third step of the
blur removed them; the table above is what we measured then.

**A lamp nobody would have missed.** The test that compares GPU and CPU shows a
room in the sun, with a glowing panel on the wall, so it seemed to cover lamps
in fog as well. Then a second picture was added that must differ from it, one
without lamps in the fog, and it did not: the panel brings 0.4 % of the light
in that room. Now there is a second pair of pictures with the panel alone. There
its light in the fog is 28 % of all light.

**Three minutes for nothing.** The test took almost three minutes, and nearly
all of that went into starting threads: eight for every pass over a picture of
a few hundred pixels, tens of thousands of times. Without threads for small
pictures it takes nine seconds.

**Steam that stood still.** On the GPU two pictures differed from the CPU's by up to 53 steps of
255, all of it inside the steam. Noise, rounding, the filter on the ground were all suspected.
Compared with other moments the GPU's picture fitted perfectly, to the moment 0: the renderer let its clock run only if
something in the scene could move, and in the test's room nothing can. In the lane without wind the
steam would have stood like cotton wool. All tests on the CPU had passed, since there the clock is
another one. The comparison of the two is what found it.

**Two milliseconds for a step into the steam.** Seen from the cart the density cost
0.16 ms. With the camera inside a plume, where every pixel takes all its steps, it was
1.96 ms. Each step looked up four noises, two of them only for the slow swaying of the
column, and every noise stirred its eight corners one by one. Now sines sway the column, and
the corners share what they have in common: about a fifth of the work.

**A lamp inside the steam.** The tube below the canopy of the food cart hangs in the top of
the plume. Light grows with one over the square of the distance, and in a cell with a lamp in
it the mean of that has no end: now and then a place almost touched the lamp, and the cell
shone for 48 frames. The steam changed by 8.5 steps of 255 per frame, in whole
blocks of pixels. No lamp counts as closer than half a cell now, which brought it to 1.0,
and 16 places per cell and frame instead of 4 to 0.24.

**Light for somebody who has left.** Every test was made standing. The one for walking came
last, more for completeness, and the steam was 45 % too dark. Steam in front of a lamp shines
far more than steam beside it, and the cells still had the light for the place where the camera
had been most of a second ago. On stopping, the steam would have lit up slowly. The
memory now depends on how fast the direction changes. That costs calm just where nobody
looks for it, while walking.

**Boxes that were too wide.** The first cells filled a box as wide as the plume at its top. Near
the pot, where steam is densest, one cell was wider than the whole column. Light between two
lamps sags like a rope, and a straight line between two distant points runs above it: lamps
were 12 % too bright. Now the cells fill the cone, and it is less than 1 %.

**The order that did not matter.** Forgetting the fog in front of the steam (152) changed
nothing at first. In evenly lit air fog and steam are equally bright, and then it makes no
difference which is in front. The test now has fog in the shade before steam in the sun.

**Night fell, and the fog stayed bright.** Fog and steam compared places, never light. A mean of 32
or 48 frames forgets slowly: half a second after the sun had been switched off, more than a third
of its light still hung in the air. All tests had light that stays. A review asked what happens when somebody uses the panel. Now both compare what lights
the air with the frame before. After a switch they start again. A sun that travels must not
restart them in every frame, or the air would never be calm. So the memory gets shorter just as far as the light changes: a mean of n
frames is about n − 1 frames old, and in that time the light may change by 5 %. A sun that takes a
day around the sky, sixty times faster than ours, leaves all of the memory. One that is dragged
about in the panel leaves none.

## Further reading

- Louis Henyey and Jesse Greenstein, *Diffuse radiation in the Galaxy*, 1941:
  the phase function, first made for dust between the stars
- Christopher Kulla and Marcos Fajardo, *Importance Sampling Techniques for
  Path Tracing in Participating Media*, 2012: choosing by the angle
- Jan Novák and others, *Monte Carlo Methods for Volumetric Light Transport
  Simulation*, 2018: choosing points by the light that gets through, and
  everything we leave out
- Bartlomiej Wronski, *Volumetric Fog*, SIGGRAPH 2014: the other usual way,
  a coarse grid of cells in front of the camera
- Jorge Jimenez, *Next Generation Post Processing in Call of Duty: Advanced
  Warfare*, SIGGRAPH 2014: the pattern that spreads the points
