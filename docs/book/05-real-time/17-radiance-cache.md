# A memory for light

## Why

A frame at 60 frames per second has room for one path per pixel, and even
that is dear. With the [faster paths](02-faster-paths.md), at 1280x720 on the
RTX 2000 Ada, in milliseconds:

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

**What is stored** is light divided by the share that the surface reflects.
Two bricks and the mortar between them share a cell, but not a colour, and
the pattern stays sharp. The surface's own glow is left out. Whoever hits a
lamp adds its glow from the hit itself, and it must count once: not twice, not
never.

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
goes from the camera to a first surface, over up to three more, and ends in
the table itself. Then it walks back and stores at each of the three what
arrived there. The first surface is not stored; *What went wrong* says why.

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
| Test room | -0.08 % (0.04) | -0.91 % (0.21) |
| The same, table with 1024 places | -0.66 % (0.04) | -3.5 % (0.2) |
| The same, sun moving by 1° per frame | -0.08 % (0.06) | -0.64 % (0.56) |
| The same, four frames after a jump of 60° | -0.99 % (0.07) | -5.1 % (0.5) |
| Two rooms with a thin wall | -1.2 % (0.4) | -8 % (6) |
| The dyer's court | +0.07 % (0.13) | +6.6 % (2.3) |
| Sponza | +1.0 % (0.2) | +14 % (5) |

In Sponza the picture is 1 % too bright, and we do not know why yet. It is
not the smearing: with cells of half the size it was 1.3 instead of 1.4 % (0.2;
fewer samples than in the table above). It is not the light of more than eight
bounces: paths of 16 bring the same as paths of 8. GAP: one suspect is left to
try. `cache_reflectance` takes the reflectance of a mirror, which at grazing
angles is far more than a rough surface returns, and on dark cloth that part
weighs most. The commit that added this chapter holds the lines to try.

**Leaks.** The scene for this has two rooms with a wall of 10 cm between them,
a glowing panel in one and nothing in the other
(`assets/models/wall_scene.gltf`). The dark one should be black. Its
brightest tile gets 0.32 % of the picture's mean light; the test allows 0.5 %.
With both sides of the wall in one cell it is 34 %. Cells twice as large leak
1.9 %, four times as large 5.3 %.

**What it saves.** Rays per path at 1280x720 with a table that is 16 frames old.
Filling takes 0.25 to 0.26 more:

| | 1 bounce | 2 bounces | 8 bounces | 8 with the table |
|---|--:|--:|--:|--:|
| Sponza | 2.66 | 4.31 | 6.39 | 3.22 |
| The dyer's court | 3.32 | 4.95 | 7.26 | 3.94 |

So a path with the table lies between one and two bounces, as hoped. If the
time follows the rays, which is a guess until a GPU has said so, the times
from the beginning of this chapter become 2.4 instead of 5.7 ms in Sponza and
3.2 instead of 7.4 ms in the court. The noise falls as well: the variance of
one sample is 2.9 instead of 6.6 in Sponza and 2.5 instead of 9.7 in the
court, both at 320x180 with one filling path per pixel, which is 1.6 times as
many as a frame of 1280x720 has.

After 40 frames 15 % of the million cells are in use in Sponza and 10 % in the
court.

The tests state how wrong the cache may be, and mistakes made on purpose
prove that they would notice:

{{code: src/scenes/model/cache_tests.cmake#cache-tests}}

In the program, `--set cache=1` switches it on together with
`--set renderer=1`, and `--set cache_view=1` shows the cells, `2` the light in
them. At the end the log says how full the table was and how many samples found
no place. The times of `cache fill`, `cache resolve` and `paths` are in the
panel and in `--benchmark`. GAP: they have not been measured, the
cache has not run on a GPU at all so far. What is known are rays and noise. A
picture of the cells is missing here for the same reason.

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

**"A small table costs time, not light."** That was the comment above the
test with 1024 places for a room that needs 5700. The test failed: 0.66 % too
dark. A sample that finds no place is no loss, but a filling path that finds
no cell at its end is. With filling paths of eight surfaces instead of three
the error fell to 0.18 %, which proves the reason. For a table almost six times
too small we accept it, and the test now has a limit of its own.

**Exactly once.** While this was built, a mistake turned up in the path tracer
below it: the last ray of a path only asked for the sky, and light from a lamp
it hit was dropped. The table has the same trap at the place where a path
ends in it. So there is a test for each side. In a room lit by nothing but a
glowing panel, counting the glow in the cell as well makes the picture 95 % too
bright, and leaving it out 27 % too dark.

**A mistake that no picture showed.** Switching off the rules for ending a
path changed the room by nothing that could be measured, and the thin wall
neither: diffuse surfaces forgive a lot. The rules are tested where they can
be seen, on single surfaces in the test of the table.

## Further reading

- P. Gautron, *Real-Time Ray-Traced Ambient Occlusion of Complex Scenes using
  Spatial Hashing*, SIGGRAPH Talks, 2020: cells whose size follows the distance
- N. Binder and others, *Massively Parallel Path Space Filtering*, 2019:
  averaging the light of paths in a hash table
- NVIDIA, [Spatially Hashed Radiance Cache](https://github.com/NVIDIA-RTX/SHARC):
  the same idea as a library, with an integration guide
- M. Jarzynski and M. Olano, *Hash Functions for GPU Rendering*, Journal of
  Computer Graphics Techniques, 2020
