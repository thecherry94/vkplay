# A memory for light

## Why

A frame at 60 frames per second has room for one path per pixel, and even
that is dear. With the [faster paths](02-faster-paths.md), at 1280x720 on the
RTX 2000 Ada, in milliseconds (measured on 2026-12-22):

| Bounces | 1 | 2 | 3 | 8 |
|---------|--:|--:|--:|--:|
| Sponza | 1.61 | 3.28 | 4.62 | 5.74 |
| The dyer's court | 2.27 | 3.99 | 5.37 | 7.37 |

The first bounce brings most of what makes a picture look real. The others
together cost two to three times as much, and they are worked out from
nothing for every pixel in every frame, although the light on a wall is
today what it was a sixtieth of a second ago, and nearly the same a hand's
breadth further on.

## The idea

Write it down. A **radiance cache** is a table in which small pieces of the
world's surfaces keep the light they send back. A few paths per frame fill
it. All others look at the surface their first bounce finds: if the table
knows it, the path takes the light from there and ends.

There are three things to win:

- **Time**, because most paths end at their second surface.
- **Calm**, because a value in the table is a mean over many paths and
  frames, where a single path is a throw of dice.
- **Light of many bounces**, because the paths that fill the table end in it
  too. Each frame adds a bounce to what is stored.

And a price: the picture is no longer right on average. Light is smeared over
a piece of surface and is a few frames old. Such a constant error is called
**bias**, and no number of samples removes it. The reference path tracer
therefore never reads the table, and this chapter is mostly about how large
the error is.

## The details

**Cells.** The world is cut into cubes. Near the camera they are small,
further away larger, in steps of two, so that a cell always covers about the
same part of the picture: between 1.5 and 3 cm for each metre of distance, and
never less than 2 cm. A cube alone would hold both sides of a sheet of paper. So the name of a cell
has a fourth part: which of the six directions along the axes the surface
faces.

**A hash table.** Only few of all possible cells contain a surface, so there
is no room set aside for each. The name is mixed into 128 bits. Some of them
choose a *bucket* of eight places, 32 others are the *key* written into the
place. Reading means comparing eight neighbouring numbers and never more. If
all eight are taken by others, the sample is dropped and counted. With a
quarter of the places in use nothing is dropped, with half of them 0.7 %.

**Many threads, one table.** Thousands of threads add to the same cells, so
adding must be *atomic*: nobody may read a sum between another's reading and
writing. We use whole numbers of 32 bits. Every Vulkan device can add those
atomically, and compare and exchange them, without any optional feature;
64 bits are optional. The price is a shorter key and the danger of
overflow, and both can be calculated. The key: a cell is confused with
another only if bucket and key agree, a chance of about 8 in 4 billion for
each look at a full bucket. The sums: light is counted in steps of 1/4096, a
sample is cut off at 256, and at most 4000 samples count per frame. That
makes 4000 · 256 · 4096 = 4 194 304 000, just below 2³² = 4 294 967 296.

Adding has a second merit: nobody wins. In some caches the first thread that
reaches a cell decides where its light is gathered. A graphics card works
through the picture in an order of its own, often from the top, so the winners
all sit on the same side of the cell, and the larger it is on the screen, the
more wrong it gets (Nielsen shows this, and cures it by shuffling the pixels).
In our table the first thread only picks the place for a cell. The light of all
is added, and a sum does not depend on the order. The one exception would
be a cell with more than 4000 samples in a frame, since only the first
4000 count. In our scenes the fullest got 41, with as many paths as
1280x720 has.

**What is stored** is the light as it leaves the surface, a mean over all
directions from which paths have come and over whatever pattern the cell
covers. So two bricks and the mortar between them, if they share a cell, give
the same light. That sounds worse than it is. A path may end in a cell only if
it stands for a wider area than the cell, so the pattern was lost to it
anyway, and what the camera sees directly is never read from the table. We
first kept the light divided by what the surface reflects, to have patterns
sharp. *What went wrong* says what came of it.

The surface's own glow is left out. Whoever hits a lamp adds its glow from the
hit itself, and it must count once: not twice, not never.

**Forgetting.** At the end of the frame every cell mixes what is new into
what it has. Older samples count for a little less each time:

    kept = 1 - 1 / 16
    samples = samples · kept + fresh

One number then decides everything. A cell that rests on 4 samples or more
may be read, one with less than a tenth is given back. When the light changes,
the CPU knows it before anybody else, and `kept` falls: a mean may lag behind
by one degree of the sun's way or a twentieth of its strength, not more. After
a jump it is 0, and the table starts again.

**Filling.** One path for every 5x5 pixels, chosen anew in each frame. It
goes from the camera to a first surface, over three more, and ends in the
table itself. If the table knows nothing there, it goes on, up to seven. Then
it walks back and stores at each of them what that surface sent back. The first
surface is not stored; *What went wrong* says why.

**When a path may end.** Not at any cell it finds:

- not after a way shorter than the cell, because in a corner the cell may
  reach to where the path came from;
- not if the bounce was sure of its direction, as from polished metal. A
  direction chosen with probability density $p$ stands for a solid angle of
  $1 / p$, and that cone must have grown wider than the cell, or its edges show
  in the reflection;
- not on a smooth surface (roughness below 0.4), which sends something else
  in each direction;
- not from fewer than 4 samples.

Otherwise the path simply goes on. So a rule that is too strict costs time,
never light, and an empty or overfull table still gives a picture.

**Bounces.** The setting `bounces` limits only the paths that go on. What the
table holds is light of many bounces, whatever the setting says. With
`bounces=2` the picture is therefore *brighter* than two bounces without the
table, and closer to the truth. Compare with a reference of many bounces.

## In our code

The name of a cell and the search:

{{code: src/base/shaders/radiance_cache.slang#cell}}

{{code: src/base/shaders/radiance_cache.slang#search}}

Light goes in as whole numbers, and once per frame is worked into the mean:

{{code: src/base/shaders/radiance_cache.slang#add}}

{{code: src/base/shaders/radiance_cache.slang#resolve}}

The paths that fill it:

{{code: src/base/shaders/cachefill.slang#fill}}

The rules for ending a path, and the few lines in the path tracer that ask:

{{code: src/base/shaders/radiance_cache.slang#ends-path}}

{{code: src/base/shaders/pathfast.slang#read-cache}}

How fast to forget is decided on the CPU, and one call per frame runs it all:

{{code: src/base/radiance_cache.cpp#kept}}

{{code: src/base/radiance_cache.cpp#update}}

The settings, all reachable with `--set cache_...`:

{{code: src/base/radiance_cache.h#settings}}

## Checking it

A table that many threads write to is a poor thing to try out first on a
graphics card that resets when it reads a wrong address. So `slangc`
translates the same shaders to C++. Eight threads fill a table, and the sums
have to be exact. A second tool traces whole pictures through the table and
compares them with paths that go to their end:

    build/debug/cache_on_cpu.exe assets/models/path_scene.gltf 0,1.5,3.5,0,0 --set bounces=16 --set cache_every=1 --out room

**How wrong.** Both pictures are compared as a whole and in tiles of 32x32
pixels, because errors of opposite sign cancel in the whole. In brackets the
standard error, how far the number may be off by chance:

| Scene | Whole picture | Worst tile |
|-------|--------------:|-----------:|
| Test room | -0.08 % (0.03) | -0.7 % (0.2) |
| The same, table with 1024 places | -0.05 % (0.03) | -0.4 % (0.2) |
| The same, sun moving by 1° per frame | -0.03 % (0.06) | -0.9 % (0.3) |
| The same, four frames after a jump of 60° | -0.50 % (0.03) | -2.1 % (0.4) |
| The same, dark, only its ceiling | +0.24 % (0.07) | +0.5 % (0.2) |
| Two rooms with a thin wall | +0.02 % (0.37) | +6.8 % (3.1) |
| The dyer's court | -0.16 % (0.11) | -2.2 % (1.4) |
| Its other side | -0.08 % (0.10) | +2.5 % (1.3) |
| The lane at night | +0.12 % (0.35) | +12 % (4) |
| Its other side | -0.38 % (0.40) | -3.6 % (3.1) |
| Sponza | -0.02 % (0.12) | -12 % (1.7) |
| Its dark aisle | -0.08 % (0.36) | -10.5 % (1.4) |

A single tile says little where so few samples reach it. The big scenes were
therefore also judged by blocks of 4x4 pixels, and in a way that leaves chance
out: two pictures with the table and two without give two differences for
each block, and their product is on average the square of what they have in
common. What stays wrong in a block however long one waits is 2.3 % of its
light in the lane and 3.2 % in Sponza (the square root of the mean square;
chance allows anything from 0 to 3.9 and 4.7 %). For the court we took four
times as many samples: 1.7 % (1.3 to 2.1) in the frames 24 to 88, and at most
1.1 % in the frames 200 to 264.

**What the table cannot know.** Looking into Sponza's dark aisle the picture as
a whole is right, but the underside of an arch is 10 % too dark (1.4), and
neither smaller cells nor more samples per cell change that. We explain it like
this: a sunlit floor, even a fairly rough one, throws more light forward, away
from the sun, than to other sides, and the arch stands where that light goes. A
cell has one number for all directions, so the arch gets the mean, and others
get a little too much. A test agrees with it. If only surfaces with a roughness
of 0.7 or more may be read, instead of 0.4, the arch is off by 6 %, and all
tiles by 2.6 instead of 6.5 % (root mean square). A path then sends 3.3 instead
of 2.7 rays. A limit of 0.85 costs 4.1 rays and gains nothing more. We left it
at 0.4: `cache_roughness` is the setting to turn if one ever sees the
difference.

**Does it get worse with time?** The table reads itself: the paths that fill it
end in it. Whatever error passed from cell to cell that way would add up. It
does not. In the test room 0.07 % (0.02) are missing after 25 frames, when light
of many bounces is still arriving, and nothing (+0.01 %, 0.02) after 100. In the
court it is 0.24 % (0.07) in the frames 24 to 88 and 0.25 % (0.06) in the frames
200 to 264. One reason is that no cell ever takes light from its neighbours. Whoever
wants to calm the table by averaging neighbours should do so when reading: done
when writing, each frame spreads the error of the one before a little further.

GAP: these 0.25 % are four times what chance allows, so they are real, and we do
not know where they come from.

**A furnace.** If every surface reflects all light and the sky is equally
bright everywhere, nothing can be seen: all is as bright as the sky. The right
answer is known without any reference. Among the test objects under the open
sky the picture with the table is 0.63 % (0.02) too dark. Paths to their end
miss 0.69 % (0.03) as well: that is what the formula of the material loses on rough
surfaces, a little at each. In a room open to one side only, light
goes from wall to wall for very long. Paths that end after 16 surfaces miss
4.6 % (0.1) there. With the table 5.9 % are missing after 24 frames, 2.8 %
after 96 and 1.3 % after 300: less than without it, because the table has no
last surface. Real walls swallow a tenth of the light or more at each bounce,
and what comes late is next to nothing.

**Leaks.** The scene for this has two rooms with a wall of 10 cm between them,
a glowing panel in one and nothing in the other
(`assets/models/wall_scene.gltf`). The dark one should be black. Its
brightest tile gets 0.40 % of the picture's mean light; the test allows 0.5 %.
With both sides of the wall in one cell it is 36 %. Cells twice as large leak
2.2 %, four times as large 5.9 %.

**What it saves.** Rays per path at 1280x720 with a table that is 16 frames old,
taken apart by the surface they start from. The first is what the camera sees
and includes the camera's own ray. "To the end" and "with the table", up to 8
bounces:

| Rays from | Sponza | The dyer's court | The lane at night |
|---|--:|--:|--:|
| the first surface | 2.68, 2.68 | 4.04, 4.04 | 2.87, 2.87 |
| the second | 1.67, 0.34 | 2.40, 0.59 | 1.71, 0.96 |
| the third | 1.43, 0.12 | 2.21, 0.23 | 1.55, 0.49 |
| all later ones | 0.68, 0.03 | 1.41, 0.08 | 0.69, 0.13 |
| filling the table | 0, 0.26 | 0, 0.37 | 0, 0.30 |
| **together** | **6.46, 3.44** | **10.06, 5.30** | **6.82, 4.75** |

The first surface costs what it did. At the second, 80 % of the rays are saved
in Sponza, 75 % in the court and 44 % in the lane, where many surfaces are too
smooth to be read (without the limit for roughness it would be 73 %). Whatever
saves rays at the same place leaves less for the table. Real-time paths see three surfaces and no more, and
roulette ends many of them after the second:

| Rays per path, filling included | Sponza | The dyer's court | The lane at night |
|---|--:|--:|--:|
| Three surfaces, to the end | 5.78 | 8.65 | 6.13 |
| with the table | 3.40 | 5.23 | 4.62 |
| with `fast_roulette` | 3.65 | 6.11 | 3.83 |
| with both | 3.13 | 4.86 | 3.68 |

So the table is worth most *instead of* roulette, which pays for its speed with
noise. On top of it, the table saves 14 and 20 % of the rays in Sponza and the
court, and 4 % in the lane. The real-time shader also lets sun and lamp share a
ray after a bounce. GAP: what that leaves for the table has not been measured, and
rays are not milliseconds.

The noise of a single pixel falls as well. The variance of one sample, relative
to the brightness:

| | To the end | With the table |
|---|--:|--:|
| Sponza | 7.1 | 4.1 |
| The dyer's court | 4.0 | 2.4 |
| The lane at night | 8.0 | 4.9 |

That proves less than it seems to. All pixels that end in the same cell share
its error, and share it for many frames. Such an error is a patch and not
grain, a filter does not remove it, and the variance of a pixel hardly shows it
(Bitterli's thesis describes this for samples that are shared). So we count the
table as a way to save time, and not as a cure for light that crawls. GAP: how the
picture looks behind a filter has not been measured, since nothing on the
processor reads the table and filters.

After 40 frames 17 % of the million cells are in use in Sponza, 10 % in the
court and 7 % in the lane.

The tests state how wrong the cache may be, and mistakes made on purpose
prove that they would notice:

{{code: src/scenes/model/cache_tests.cmake#cache-tests}}

In the program, `--set cache=1` switches it on together with
`--set renderer=1` and `--set fast=1`, and `--set cache_view=1` shows the
cells, `2` the light in them. At the end the log says how full the table was
and how many samples found no place. The times of `cache fill`,
`cache resolve` and `paths` are in the panel and in `--benchmark`.

GAP: the table has not run on a graphics card so far. Its pipelines, barriers
and times are untried, and a picture of the cells is missing here. The real-time
paths (`renderer=2`) do not read it yet.

**The first run on a card** goes in the order of what can break. After each
step the kernel's log is read (`dev.sh` does it by itself); at the first fault stop.

1. `scripts/dev.sh gpu ctest --test-dir build/linux-release -j1 -L cache_1_table`: the table
   alone, no rays. It writes to addresses that the shader calculates, so it
   comes first. All sums must be exact.
2. The same with `-L cache_2_pictures`: small pictures, a tiny table, both
   views of the cells. Look at the views. Cells should be squares about as
   large everywhere in the picture, in steps of two, without speckles on flat
   walls, and the light in them should show no lamp glowing.
3. The same with `-L cache_3_denoised`: with Ray Reconstruction and a camera
   that moves. Look for patches that stand still while the picture moves.
4. Times, with a release build, one run after the other:
   `scripts/dev.sh run --model <file> --camera <pose> --size 1280x720 --frames 330 --set renderer=1
   --set fast=1 --set cache=1 --benchmark out/cache.json`, and the same with `cache=0`.
   Compare `paths` + `cache fill` + `cache resolve` with `paths`. The gate is
   1 ms saved, in Sponza as well as in the court. `cache resolve` visits every
   place in every frame; if it is dear, try `cache_cells=524288`.
5. Only then the real-time paths (`renderer=2`), behind Ray Reconstruction. Their
   paths are shorter, so there is less to save (see *What it saves*). Measure it
   with `fast_roulette` on and off.

## What went wrong

**The picture was too dark, by half a per cent.** In the test room it was
0.71 % after 24 frames and 0.46 % after 100. The paths that fill the table
stopped at their last surface if its cell had too few samples to be read,
and the light of all later bounces was lost. Now they read any cell that has
something in it, because many such ends average out, and take the direct light
if there is none. That left 0.44 %.

**The rest came from the camera.** With the sun alone the room was 1.46 % too
dark, one tile 6.8 %. The first surface of each path was stored as well: it
had been paid for, after all. But the camera sees it from one side, often at
a different angle than the bounces that later read the cell, and even rough
surfaces send more light in some directions than in others. Without the
camera's surfaces the room was right to less than 0.1 %. The filling paths are
as long as before and store one surface less.

**Divided by one view, multiplied by another.** Sponza was too bright: by 1.4 %
in one measurement (0.26), 0.85 % in a longer one (0.12), 1.8 % (0.36) looking
into its dark aisle. The table then kept light divided by what the surface
reflects towards the path that brought it, and whoever read it multiplied by
what the surface reflects towards *him*. That looks as if it cancelled, and for
one pair of paths from the same side it does. But rough surfaces, too, mirror
more light the flatter one looks at them. A black one returns 4 % seen from
the front and nearly everything seen from the side. If $r$ is what it reflects,
the mean of $1/r$ over all directions times the mean of $r$ is not 1 but more,
always:

| Colour of the surface | 0.02 | 0.05 | 0.1 | 0.2 | 0.5 | 0.8 |
|---|--:|--:|--:|--:|--:|--:|
| Too bright by | 41 % | 25 % | 14 % | 6 % | 0.8 % | 0.1 % |

White test rooms never showed it. Sponza's dark cloth did. We measured
four ways out with the same random numbers, so that the differences between
the rows are far more certain than the numbers themselves. (The filling paths still
had the fault told next, so all rows are a little darker than today.) Whole picture, and
in brackets what stays wrong in blocks of 4x4 pixels:

| | Sponza | The aisle | The court | Its other side | The lane |
|---|--:|--:|--:|--:|--:|
| Divided by the view's share, as it was | +0.85 % (8.3) | +1.79 % (11.4) | +0.17 % (3.5) | +0.14 % (4.2) | +0.24 % (3.4) |
| Divided by the mean over all views | -0.03 % (3.2) | | -0.32 % (0.8) | -0.30 % (2.2) | +0.09 % (2.3) |
| Divided by a better fit for rough surfaces | +0.02 % (2.4) | | -0.12 % (0.6) | | |
| **Not divided** | -0.03 % (3.2) | -0.09 % (5.7) | -0.29 % (0.8) | -0.29 % (2.2) | +0.08 % (2.3) |

The second way is right for the reason above: a number without a view cancels
exactly. The third still depends on the view, only less, so it brings a little
too much light, which happens to hide a little that is missing. The last is
right for the same reason as the second, and it needs neither the colour of the
surface nor a direction when a cell is read, and no rule against dividing by
nearly nothing. The patterns that the division was meant to keep sharp are no worse without
it: the court is full of tiles and bricks, and block by block the two agree. Cyberpunk 2077
keeps its light in the same way. So the division is gone.

We also tried not to read a cell that holds the start of the ray as well,
on top of the rule about short ways and instead of it. Neither changed a
digit that matters (Sponza -0.03 and -0.02 %, the court -0.29 and -0.28 %):
who comes further than the side of a cell has nearly always left it.

**Tests that had gone blind.** While the table lay on the shelf, the path
tracer had learned to aim at lamps on purpose. Light found by a bounce then
counts for very little, and so did our two mistakes with the glow: left out
altogether, it changed the picture by 0.6 %, and the test that should have
caught it passed the broken program. Both now look at lamps found by chance,
where the mistake cannot hide. Another test proves that adding without atomics
loses samples. On a busy computer its eight threads ran one after the other,
nothing was lost, and it failed; it now repeats until something is.

**A number for two things.** The switch that tells the shader to read the table
was bit 32, and the deliberate mistakes had the numbers 80 to 85. Both had
been given away on the main branch in the meantime, in other files, where
merging sees no conflict. Whoever brings back old work has to search for every
number in it.

**Paths that ended where nothing was known.** "A small table costs time, not
light" said the comment above the test with 1024 places for a room that needs
5700. The test failed: 0.66 % too dark. A sample that finds no place is no
loss, but a filling path that finds no cell at its end is, because it took the
direct light and dropped all that would have followed. We knew the reason,
called the table far too small anyway, and gave the test a wider limit. That was wrong.
The same happens at every smooth surface, since those have no cells at all, and
in every frame after the light has jumped. It showed only when the division was
gone, whose surplus had covered it: two views of the court came out 0.29 % too
dark, both with the same sign (0.11 and 0.10). Now such a path goes on until it meets
a cell that knows something, or has passed seven surfaces. That costs 2 to 3 %
more rays in filling, 7 % in the lane, and brought

| | It ended there | It goes on |
|---|--:|--:|
| The court | -0.29 % (0.11) | -0.16 % (0.11) |
| Its other side | -0.29 % (0.10) | -0.08 % (0.10) |
| Test room | -0.19 % (0.03) | -0.08 % (0.03) |
| Test room, 1024 places | -0.69 % (0.03) | -0.05 % (0.03) |
| Test room, after a jump of the sun | -1.05 % (0.03) | -0.50 % (0.03) |

A limit that is widened until the test passes hides exactly what the test was
for.

**Exactly once.** While this was built, a mistake turned up in the path tracer
below it: the last ray of a path only asked for the sky, and light from a lamp
it hit was dropped. The table has the same trap at the place where a path
ends in it. So there is a test for each side. In a room lit by nothing but a
glowing panel, counting the glow in the cell as well makes the picture 68 % too
bright, and leaving it out 27 % too dark.

**A mistake that no picture showed.** Switching off the rules for ending a
path changed the room by nothing that could be measured, and the thin wall
neither: diffuse surfaces forgive a lot. The rules are tested where they can
be seen, on single surfaces in the test of the table.

## Further reading

- B. Bitterli, *Correlations and Reuse for Fast and Accurate Physically Based
  Light Transport*, PhD thesis, Dartmouth College, 2022: why the noise of one
  pixel says nothing about patches, and why neighbouring cells may be averaged when
  they are read, but not when they are written
- R. R. Nielsen (Unity), *Scaling Realtime Global Illumination Across Every Device*,
  Graphics Programming Conference, 2026: a cache without a hash table, and what
  comes of letting pixels race
- P. Gautron, *Real-Time Ray-Traced Ambient Occlusion of Complex Scenes using
  Spatial Hashing*, SIGGRAPH Talks, 2020: cells whose size follows the distance
- N. Binder and others, *Massively Parallel Path Space Filtering*, 2019:
  averaging the light of paths in a hash table
- NVIDIA, [Spatially Hashed Radiance Cache](https://github.com/NVIDIA-RTX/SHARC):
  the same idea as a library, with an integration guide
- M. Jarzynski and M. Olano, *Hash Functions for GPU Rendering*, Journal of
  Computer Graphics Techniques, 2020
