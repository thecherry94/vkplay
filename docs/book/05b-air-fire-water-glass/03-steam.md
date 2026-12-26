# Steam

## Why

Over a pot, over a manhole cover, steam rises, tears into billows and
dissolves. It is thick fog in a small place, and it moves. Both take away
what the [fog](02-light-in-the-air.md) was built on. There is no formula any
more for how much a line of sight hides, and the memory is in trouble as well:
what was here a frame ago is somewhere else now.

{{figure: figures/05-steam.png}}

    vkplay --model assets/models/night_alley/night_alley.gltf --camera 0.45,1.5,-0.2,24,-12
        --environment assets/models/night_alley/night_sky.hdr --set renderer=2 --set upscaler=3 --set quality=1
        --set sun_strength=0 --set exposure=1.5 --set bloom=0.05
        --set fog=0.04 --set steam=1 --set time=5 --frames 90

## The idea

Keep two questions apart.

*How dense is it here?* changes all the time and has fine detail, but needs no
rays. Every pixel of the picture walks through the plume itself, in 16 steps
that depend on nothing random. The same moment gives the same picture, so
nothing can flicker.

*How bright is it here?* needs rays, but hardly changes, because the lamps and
the walls stay where they are. Only the drops move. So the light is not kept in
the picture, as for the fog, but in the world: around each plume lie 256 cells,
and each holds the mean light of 48 frames. When the camera turns, nothing has
to be found again. Plumes that are not in the picture get new light only now and
then ([The rest of the frame](13-the-rest-of-the-frame.md)).

{{diagram: diagrams/steam-cells.svg}}

## The details

**The column** is a cone with its tip cut off, three times as wide at the top as
below. The wind leans it over, and it sways a little. With `wind=1` a
[gust](07-fire-and-sparks.md) leans it further, by 30 cm at the top for
each metre of height and each metre per second; but only if there is open sky above it, for
nothing blows over the stove in the bar. Where a line of sight
enters and leaves such a cone is a quadratic equation, so all 16 steps fall
where there can be steam.

**The billows** are **value noise**: random numbers on the corners of a grid with
a smooth passage between them, once coarse and once three times as fine. The grid rises with the clock. Where the noise is
low there is a hole, and the higher in the column and the closer to its side, the more of the noise counts as low. So the column tears into single wisps above, and
its outline is torn as well: nowhere does one see the cone it is made of. The random
numbers come from whole numbers only, which no GPU rounds, and they repeat after
128 cells, so that after days the position in the grid is still exact.

**Thinner close by.** Steam within 4 metres of the camera counts for less, down to nothing right before it. That is not nature but film. Whoever stands in real steam turns the head, blinks, and has two eyes. A picture has nothing but one flat colour from edge to edge.

**How long light is remembered.** The light in a cell is what the drops there turn
*towards the camera*. So it holds as long as one sees the plume from about the
same side, within 7 degrees. When the camera walks past, the memory gets shorter.

**Steam that sleeps.** A pot on a stove is of no interest to somebody on a hill a kilometre away. The plume is one or two pixels wide there, but it got new light in every frame like one next door, since it lay in the picture. So a plume fades out while it shrinks from 3 pixels to 2.5, and beyond that it sleeps: no light is looked for and nothing is drawn. It wakes 40 metres
before anything of it can be seen again, and then it forgets what it knew, because who knows how long ago that was.

One that is close but behind somebody's back is another matter. It cannot sleep, or whoever turns round would see it flash. It only waits for its turn, as before, and the pass that draws is left out as long as no plume is in the picture.

**Into the picture.** The plumes are mixed into the finished picture, the nearest
first, until nothing behind can be seen any more. T is the share of light that a
plume lets through. What lies behind it, fog included, is dimmed by T. Fog in
front of it stays, and dims what the plume adds:

    picture = T · picture + (1 − T) · (fog in front + clear air in front · light in the steam)

In front of a white wall in white light all of this must vanish, as with the fog.

**What it leaves out.** Steam throws no shadow, not even on itself. Mirrors do not
show it, and neither does the reference path tracer.

## In our code

How dense it is at a place, the cheap questions first and the noise last:

{{code: src/base/shaders/steam_column.slang#steam-density}}

Where a line of sight enters and leaves the cone:

{{code: src/base/shaders/steam_column.slang#steam-crossing}}

The light in the cells, first a few rays for each, then the mean with earlier frames:

{{code: src/base/shaders/steam.slang#steam-light}}

For how long that mean holds, if the camera walks past:

{{code: src/base/steam.cpp#steam-memory}}

How far away it falls asleep:

{{code: src/base/steam.h#steam-far}}

And both together, mixed into the picture:

{{code: src/base/shaders/steam.slang#steam-mix}}

A model brings its plumes along in a file `steam.txt` in its folder, one line for
each: place, radius, height, density, speed, and if wanted how far the wind carries
it. At most eight. `--set steam=1` switches them on; other numbers make them
thinner or denser. `--set time=5` holds them still.

## Checking it

`steam_on_cpu` has the density written down a second time, in double precision, and
takes 3000 steps:

| What | Result |
|------|--------|
| a calm column through its middle, for which there is a formula | 0.5391 gets through, 0.5395 is right |
| billows from five sides, from above and from inside, at three moments, one after eleven days | at most 0.003 off on average; 0.07 in single pixels that look down the whole column |
| white steam in white light | invisible within 0.0002 |
| the same in white fog | within 0.0034 |
| half in the shade of a box | 0.0012 off |
| thick fog in the shade in front of steam in the sun | 0.0012 off |
| two lamps | all pixels together within 1 % |
| walking past two lamps' light at 1.4 m/s, 1.5 m away | 12 % off, 6 % when standing |
| the lane, clock held, change per frame in blocks of 8×8 pixels | 0.22 of 255 over the cart, 0.08 over the manhole cover |

**On the GPU.** All tests `steam_gpu_*` pass on the RTX 2000 Ada. Times in ms in the moving lane, 1920×1080 from
1280×720 with fog, bloom and Ray Reconstruction:

| View | "steam light" | "steam" | whole frame |
|---|---|---|---|
| down the lane | 0.12 | 0.12 | 14.78 |
| before the food cart | 0.11 | 0.13 | 13.96 |
| the camera inside the steam of the manhole | 0.11 | 1.15 | 15.72 |

In the first version, inside a plume took 1.96 ms, and the light 0.34: the same rays, but for a quarter
of the threads. It is still a pass with far too few of them, and now runs [beside others](13-the-rest-of-the-frame.md).

**Mistakes made on purpose**, each caught:

| `break=` | Mistake | How it shows |
|---|---|---|
| 151 | steam is seen through walls | up to 0.21 off |
| 152 | the fog in front of steam is forgotten | 0.0045 instead of 0.0012 off |
| 153 | billows do not rise with the clock | 0.054 instead of 0.003 off |
| 154 | light is remembered however the camera moves | 43 % instead of 12 % off when walking past |
| 684 | steam right before the camera is as dense as anywhere | 0.012 instead of 0.003 off |
| 171 | light that has changed is remembered, as in the [fog](02-light-in-the-air.md) | 95 % of the old light in the first frame, instead of none |
| 566 | nobody looks after plumes that are not in the picture | 37 % instead of 5 % off when one has walked and turns round |
| 850 | a plume that wakes believes its old light | it remembers 48 frames instead of 1 |

## What went wrong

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

**A veil with an edge.** From across the street our steam was fine. A stranger stood 2.8 metres before the plume in the long street: it "covers a quarter of the picture in even pink and ends in a visible line". Both came from the same two lines of the shader. Where a billow filled the lower part of that column, less than 1 % of the light behind it got through. So all of it was one colour, that of the neon sign beside it.
And at its side the column got thinner by a smooth factor, the same all around, with the holes of the noise laid over it. That is a cone with an edge. Now the side does not get thinner; there are more holes in it. The noise is finer, and its densest billows are a third thinner than they were.

{{figure: figures/05-steam-veil.png}}

    scripts/dev.sh show town --flight out/veil.txt --set time=100 --set time=-1@1 --frames 90 --screenshot out/veil.png
    (its lower right corner; out/veil.txt has two lines, `0 37.1 1.62 -49.6 -6 1` and the same at 100)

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

**Black steam on the other GPU.** On Intel's GPU the steam was black in the very first picture, and a frame
late in all others. Two steps work on its light: many rays are written down, then their mean is taken. The
second did not see what the first had just written, only what was there from the frame before. Between them was a
barrier, and by the specification it named the right things: writes to storage, then reads from it. The
validation had no objection. With "any memory access" instead, at the same place, the first picture is as bright
as NVIDIA's (143.8 and 143.9 of 255 in the plume, 106.7 before). It looks like a gap in the driver for shaders that
trace rays. All our compute passes share one function for this, so the wider barrier is there now. On NVIDIA it costs
nothing that we could measure (13.9 to 14.2 ms per frame, before and after). The test that found it asks for
the same picture bit for bit after a cut as after a start.

## Try it yourself

**1. Three times as thick.** Through the middle of a calm column 54 % of the light gets through. How much will it be with twice as much steam in it, and with three times as much? Then look at the plume over the manhole cover with `steam=3`, and with 1. Does it simply get whiter?

    vkplay --model assets/models/night_alley/night_alley.gltf \
        --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0 \
        --camera 0.45,1.5,-0.2,24,-12 --size 640x360 --frames 60 --set exposure=1.5 \
        --set renderer=2 --set upscaler=3 --set quality=1 --set time=5 --set steam=3 --screenshot x.png

### Answers

**1.** 0.54² = 29 % and 0.54³ = 16 %. So it hides 46, 71 and 84 %: what the first part has hidden the second cannot hide again. The plume does not get whiter. Where nothing gets through one sees the light in the steam and nothing else, and more steam does not add to that. It gets *larger* and more solid, since now one also sees the thin wisps at its edge.

## Further reading

- Ken Perlin, *An Image Synthesizer*, SIGGRAPH 1985: where noise as a building
  material for textures comes from
