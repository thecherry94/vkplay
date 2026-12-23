# Faster paths

## Why

The path tracer of [part 4](../04-path-tracing/02-following-light.md) is
built to be right. One sample per pixel in Sponza takes 24 ms at 1920x1080,
and a frame at 60 frames per second has 16.7 ms for everything. Before we
get clever about *which* paths to follow, the same paths can be followed
faster.

We tried thirteen ways. Six stayed. On the laptop this renderer was first
written on, an NVIDIA RTX 2000 Ada, four of them together take 5.7 ms instead
of 9.0 in Sponza at 1280x720. On a desktop card one generation older, an RTX 3080, it
is another four, 3.1 ms instead of 4.9. Which ones pay depends on the card, and
the program chooses by itself. One is faster still everywhere, but pays for it with
noise. Seven gained nothing and are gone from the code, but not from this chapter.

## The idea

Count first. A path in Sponza sends 6.2 rays on average: one from the
camera, 2.2 after bounces and 3.0 towards the sun and the sky. At 24 ms
that makes about half a billion rays a second, which is little for hardware
that does nothing else. So the rays themselves were probably not the main
cost. That leaves what surrounds them: fetching data, waiting, and paths
that no longer matter.

What we kept:

1. **Bands side by side.** A picture is traced in horizontal bands, and no
   band waits for the one before.
2. **Triangles in one piece.** Everything a hit needs about its triangle
   lies in one place in memory, not in seven.
3. **Ray cones.** A path stands for its neighbours too, so after a bounce
   it may read coarser textures.
4. **Early roulette.** Chance may end a path from its second surface on,
   not only from the fourth.
5. **Opacity micromaps.** Which parts of a leaf are holes is worked out
   beforehand, so that a ray need not stop and ask.
6. **Small groups.** The shader works on 32 pixels at a time instead of 64,
   which leaves each of them more room to remember things.

Triangles and micromaps change nothing but rounding, bands and groups not even that.
Cones change the picture, by an amount that depends on its textures and is measured below.
Early roulette adds noise, so much that `fast` leaves it
out; it has a switch of its own. The slow version
stays, as the reference that the fast one is held against.

## The details

**Bands side by side.** The work of a frame is cut into bands so that no
single piece keeps the GPU busy for too long: 20 bands for a sample at
1920x1080. A barrier after each makes the GPU run empty 20 times, waiting
for the slowest path every time. But two bands of one sample write
different pixels. Only the next *sample* needs the sum of this one, so only
there a barrier is left. The bands stay separate dispatches, between which
the GPU can still be interrupted.

**Triangles in one piece.** The usual way from a hit to its surface is a
chain: the object, three indices, three vertices, the material, its
textures. Each link waits for the one before. We store each triangle once
more, in world space, as 96 bytes with its corners, normals, tangents,
texture coordinates and the number of its material. Sponza needs 25 MB for
that. Directions are packed into 32 bits and are off by at most 0.0001. The
price is that an object that moves would need its triangles written again.

**Ray cones.** A direction that a bounce chose with density p stands for a
solid angle of 1/p. We let a cone open by 5 % of the diameter of that, let
it grow along the path, and compare its width at the hit with the size of a
texel. The 5 % is a cautious guess. At least 16 texels a side always
remain, holes always read the finest level, and what the camera itself sees
is never touched. This is a bias, because averaged normals and roughness do
not give the average of the reflected light.

**Early roulette.** Ending a path with probability 1 - s and multiplying
the survivors by 1/s keeps the mean. It adds noise, and noise costs
samples: twice the variance needs twice the samples. So the number to
compare is

    cost = time × variance

An option that saves a quarter of the time and adds a third to the variance
has gained nothing.

**Opacity micromaps.** Each triangle with holes is divided into small ones,
and two bits for each say solid, empty or *ask the shader*. We call a piece
solid or empty only if every texel that filtering could reach agrees. In
Sponza 13 % of the triangles have holes. For 34 940 of them 3 775 different
maps are enough, 0.6 MB, and 28.5 % of the points still have to ask.

This is work for the hardware that follows the rays. Among NVIDIA's cards those since the
RTX 40 series (Ada) can do it. Older ones offer the same extension, but there the
driver looks the two bits up with a piece of shader of its own. That is no faster
than asking ours.

**Small groups.** A compute shader runs in groups, and ours were 8x8 pixels. An
NVIDIA GPU runs 32 threads in step, a *bundle* (NVIDIA says warp), so a group of 64
is two bundles. They are allowed to wait for each other and to share memory, and so both
have to be on the same core at the same time. That seems to be why the driver is
careful with registers there: our path shader gets 96 per thread in a group of 64,
and 125 in a group of 32.

A path has much to remember while a ray is on its way: where it is, what it has
gathered, how wide its cone is, its random numbers, the lamp it has just chosen. What
has no register is put aside in memory before the ray and fetched afterwards. The driver tells how
much memory that takes: 6912 bytes for each group of 64 in the dyer's
court, 5376 in Sponza, which has no lamps, and none at all for a group of 32. The
picture is the same bit for bit, because no thread here ever asks its neighbour.

**Which of them a card gets.** What is worth it is a property of the card, so
`fast` stands for something else on each. The honest way would be to
measure at every start, but a wrong choice costs a few per cent, and a
measurement costs seconds and can be wrong too. A list of card names would be out of
date with the next card. Vulkan does not say whether the hardware reads micromaps
by itself. It does say something that tells the same cards apart: whether threads are really
sorted when a shader asks for that (`VK_NV_ray_tracing_invocation_reorder`). The
RTX 3080's driver offers the extension and adds that nothing will happen. Both came with Ada, so
the answer to one question answers the other. It is a sign and not a proof, and the
log says what was left out and why.

## In our code

One table names the switches, for `--set fast_bands=1` and so on. For the path tracer of this
chapter `--set fast=1` turns on all but early roulette and what is not worth it on this card.
The last two in the
table belong to real time and to [One ray for all lights](07-one-ray-for-all-lights.md):

{{code: src/base/fast_paths.h#features}}

What a card leaves out, and how the program knows what kind of card it is:

{{code: src/base/fast_paths.h#worth-it}}

{{code: src/base/gpu.cpp#before-ada}}

In a window the fast version is the default. A screenshot, a benchmark or a
test shows the reference unless it asks. For [real-time paths](03-real-time-paths.md) `fast` stands for more
switches, and so what is on is asked anew in every frame. The panel shows the switches that do
something in the present renderer, and says which version it is:

{{code: src/scenes/model/model_scene.cpp#fast-panel}}

A hit, from a triangle in one piece, and the cone that goes along:

{{code: src/base/shaders/path_surface.slang#compact-hit}}

{{code: src/base/shaders/path_surface.slang#cones}}

The triangles are written when the model is loaded:

{{code: src/base/compact_triangles.cpp#compact}}

The roulette is one number:

{{code: src/base/shaders/pathfast.slang#early-roulette}}

The shader is compiled once for each choice of switches. A constant that is
fixed when the pipeline is made lets the compiler remove what is off:

{{code: src/base/shaders/pathfast.slang#features}}

The small groups are a second way into the same shader:

{{code: src/base/shaders/pathfast.slang#small-groups}}

Whether a piece of a triangle is solid, empty or undecided:

{{code: src/base/opacity.cpp#classify}}

{{code: src/base/accel.cpp#micromap}}

## Checking it

**The same light.** Each switch and all together render a room, a group of
objects and the white furnace. The results must agree with the reference
within the noise, and the deliberate mistakes 20 to 25 must still be caught
with everything on. All but the bands and micromaps are also checked on the
CPU. The bands must give the same picture as the reference bit for bit, and so must
small groups. Half as large, they must be twice as many: mistake 240 forgets
that, and half of each band stays empty.

{{code: src/scenes/model/path_tests.cmake#fast-tests}}

That the two ways to a surface mean the same place, the same normals and the
same axes of the normal map is a matter of the independent references too:
fourteen of their pictures are traced on the CPU both ways
(`path_cpu_reference_*_fast_0` and `_1`).

**How wrong cones are.** Noise hides a small bias. But with the same random
numbers both pictures follow the same paths and have the same noise, so what is
left between them is the bias:

{{code: src/scenes/model/check_path.cpp#bias}}

The scenes above cannot show it. Their textures have at most 64 texels a side,
and cones hardly touch those. `mosaic` is made for it: tiles of
gold leaf and blue glaze, 16 texels wide on textures of 1024, half of them metal
and none lying quite even. The average of gold and glaze is neither, so
this is about as bad as it gets. On the CPU, 160x96 pixels with 256 samples and four
seeds, cones take 2.7 to 2.9 % of the red out of the picture, and 9 to 10 % in the
worst of 16 regions. The test allows 4 and 15 %. A cone twenty times as wide,
the whole angle a direction stands for (mistake 90), takes 5.7 to 5.9 and
36 % and is refused.

In a scene that was not made for it the bias is far smaller. In the seven views of
the dyer's court (on the CPU, 160x96 pixels, 128 samples, two
seeds) the light of the whole changes by -0.02 to +0.38 %, no more than the two seeds differ.

What the GPU follows blindly is checked before it gets there (test
`fast_rays`): triangles against the usual way to a surface, and micromaps
against 70 million points, none of which was decided wrongly.

**The time, on two cards.** GPU time of the pass "paths", one sample per
pixel, 1280x720, up to 8 bounces, textures compressed.

{{diagram: diagrams/path-times.svg}}

On the RTX 2000 Ada, median frame, all in groups of 64. Its court is measured *without*
choosing [lamps](06-choosing-lamps.md): that came an hour later.

| On | Sponza, nave | Sponza, plants | The dyer's court, no lamps |
|----|------|------|------|
| nothing, the reference | 9.0 ms | 9.1 ms | 11.8 ms |
| bands, triangles, cones, micromaps: `fast` | 5.7 ms | 5.9 ms | 7.2 ms |
| the same and early roulette | 3.3 ms | 3.4 ms | 5.2 ms |

On the RTX 3080, quickest of 60 frames:

| On | Sponza, nave | The court, no lamps | The dyer's court |
|----|------|------|------|
| nothing, the reference | 4.9 ms | 6.3 ms | 11.3 ms |
| bands, triangles, cones, small groups: `fast` | 3.1 ms | 3.9 ms | 7.4 ms |
| the same and early roulette | 1.6 ms | 2.6 ms | 5.1 ms |

What each part is worth, as the time of `fast` against `fast` without it. For
micromaps on the RTX 3080 it is `fast` with them against `fast`:

| Part | Sponza: Ada | RTX 3080 | Court, no lamps: Ada | RTX 3080 | Court: RTX 3080 |
|------|------|------|------|------|------|
| bands | 93 % | 82 % | 93 % | 83 % | 78 % |
| triangles, and the cones that need them | 70 % | 78 % | 70 % | 79 % | 90 % |
| cones | 97 % | 83 % | 98 % | 86 % | 96 % |
| micromaps | 93 % | 116 % | 89 % | 98 % | 102 % |
| small groups | not measured | 92 % | not measured | 94 % | 78 % |

So a gain belongs to a card and to a scene. Micromaps pay on one card and cost on the other, in
the same Sponza. They also take time before the first frame: 3.4 seconds instead of 5 milliseconds for
building Sponza's structures, on a processor with other work to do. Small groups are worth three times as much where lamps are chosen. And bands
and cones bring far more on the RTX 3080 than on the laptop. For the bands we can guess why: a card that is nearly three times
as wide has more to lose while it waits for the last path of each. A part that is on should therefore be measured
again on every new card and after every large change of the shader, and that has to be easy.

**In real time** the shader is [another one](03-real-time-paths.md), with one path per pixel that starts at the
G-buffer, and the parts have to earn their place again. RTX 3080, 1920x1080 made by Ray Reconstruction from 1280x720,
pass "paths", median of three runs that took turns, as the time with a part against without it:

| Part | The lane at night, in rain: 2.97 ms | The dyer's court: 4.57 ms |
|------|------|------|
| early roulette | 72 % | 85 % |
| one ray to sky and lamp at the visible surface | 91 % | 96 % |
| one ray to all lights after a bounce | 99 % | 90 % |
| triangles, and the cones that need them | 97 % | 88 % |
| cones | 96 % | 97 % |
| micromaps, off here | 100 % | 96 % |
| small groups, not built | 102 % | 102 % |

Each that is on pays in one of the two places at least. Micromaps would save 0.16 ms in the court, the one place we found on this card
where they do. We leave them off all the same: they cost 11 to 16 % in Sponza, and seconds while loading. And
small groups, a fifth of the time in one shader, bring nothing in the other. The driver tells why: this shader remembers so much
that it takes 128 registers in groups of either size, and puts the same 196 bytes per thread aside in both.

**The noise.** Relative variance of one sample on the GPU, at 480x270 with
32 samples, against a picture with 4096. The brightest hundredth of the
errors is left out:

| On | Sponza, nave | The dyer's court |
|----|------|------|
| nothing, the reference | 0.339 | 2.753 |
| `fast` | 0.333 | 2.715 |
| `fast` and early roulette | 0.685 | 3.886 |

So `fast` is 1.6 times as fast at the same noise. Early roulette takes 0.57
of the time in Sponza but has 2.1 times the variance, a cost of 1.2. In the
court it is 0.71 times 1.43, which is 1.02. It loses or gains nothing, so it
is off. It stayed as a switch, because a denoiser may judge noise differently
from a variance. It does: with one path per pixel in real time, early roulette
is on, [in a gentler form](07-one-ray-for-all-lights.md#the-details).

**Why small groups are faster.** `--shader-stats` writes into the log what the
driver tells about each compute shader (`VK_KHR_pipeline_executable_properties`):

{{code: src/base/shader_stats.cpp#stats}}

That small groups are faster does not prove that the memory is the reason. So we gave
the shader a second reason to run out of memory: an array of shared memory that nobody
uses. If it gets large, the driver no longer puts anything aside, also in a group of
64. The dyer's court on the RTX 3080, `fast`, quickest of 180 frames:

| Group | Array nobody uses | Registers | Put aside | Time |
|----|----|----|----|----|
| 8x8 | none | 96 | 6912 bytes | 9.5 ms |
| 8x8 | 256 bytes to 4 KB, five sizes | 96 | 5888 to 6400 bytes | 9.3 to 9.5 ms |
| 8x8 | 8 KB | 128 | nothing | 8.0 ms |
| 8x4 | none | 125 | nothing | 7.5 ms |
| 8x4 | 256 bytes to 2 KB, four sizes | 128 | nothing | 7.6 ms |
| 8x4 | 4 KB | 128 | nothing | 8.2 ms |
| 8x4 | 8 KB | 139 | nothing | 10.2 ms |

The third row is the proof: the same groups, the same work, a larger demand on memory, and
yet it is faster by a sixth, because nothing is put aside. The last two rows show the opposite force. By
NVIDIA's [description of the chip](https://www.nvidia.com/content/PDF/nvidia-ampere-ga-102-gpu-architecture-whitepaper-v2.1.pdf)
a core has 256 KB of registers, enough for 16 bundles with 125 to 128 registers a thread, and
48 KB of shared memory beside graphics. Arrays of 4 and 8 KB leave room for 12 and 6 bundles, and with
fewer paths on their way the core waits more often. This part is a calculation that fits, not a measurement: we have not counted bundles.

Groups of another shape settle the rest. 4x8 is as fast as 8x4, 16x4 and 16x8
as slow as 8x8, and 4x4, half a bundle, is slow again, since half of every bundle has nothing to do.
And how much work lies between two rays does not matter: whether a surface looks at 1, 4, 8 or 16 points on lamps before
it chooses, small groups save 20 to 21 %. Only without lamps it is 7 %: then one ray less has to
be sent, and nothing remembered for it.

**To measure it again**, in about a minute on a release build (the first time in two or three, because the driver compiles the shaders):

    cmake -P scripts/measure-rays.cmake

It lets the versions take turns from frame to frame, so that all meet the
same clock rate and temperature, and takes the quickest frame of each. What else happens on a computer
makes frames slower, never faster. If more than half of the frames are hit, the median is wrong and the quickest
is still right:

{{code: src/scenes/model/model_scene.cpp#sweep}}

## What went wrong

**The faster card that was not faster.** On its first day the RTX 3080 took half the laptop's
time in Sponza, as a card of its size should, and as long as the laptop in the dyer's court. Triangles in
one piece and cones, which had helped everywhere, made the court 10 and 19 % slower there, and
micromaps cost it 18 %. That looked like a card that cannot cope with this scene. Taken apart, one thing at a time, little
of it was left:

- *We compared two programs.* The laptop's numbers for the court were an hour older than the
  choice of [lamps](06-choosing-lamps.md) on purpose. Since then every surface there looks at
  eight points on lamps and sends one more ray. With `--set lights=0` the RTX 3080
  takes 6.3 ms as the reference and 3.9 with `fast`, a little over half the laptop's 11.8 and 7.2, just as in Sponza, and
  triangles and cones both help. Beside a number belongs the commit it was measured at.
- *The card was busy with other things.* The desktop, a browser and a program that computes
  were using it too. In one run the median frame of the reference took 32 ms and
  the quickest 11. The 18 % that micromaps seemed to cost were such a disturbance: the quickest frames differ
  by 3 % at most, in either direction.
- *What was left was real.* With lamps, cones cost 8 to 12 % in the court. The driver's own numbers
  suggest why: a path that has also chosen a lamp and carries a cone remembers more
  than the registers of a group of 64 hold, and at every ray the rest goes to memory and back.
  In groups of 32 cones help in the court as
  they do everywhere, and the whole is a fifth faster.

**The right switches for the wrong renderer.** What `fast` stands for was looked up once, when the
program started, for the renderer it started with. A window opens with the G-buffer. Who then
chose real-time paths in the panel got them without early roulette and without shared rays: 52 % more
rays in the night lane. The panel could not tell, because it showed these switches only for the
path tracer. All our measurements had named the renderer on the command line. A review followed what the
panel does instead. Now the choice is kept, and what follows from it is worked out in every frame.

**A test that could not fail.** Cones were tested like the other switches, on
scenes without large textures. There even a cone twenty times too wide passed,
and the chapter said they change the picture "slightly", without a number.
`mosaic` came later, and the number with it.

**Seven ideas that lost.** They were measured before the textures were
compressed, on top of all five parts, early roulette included. All of them
passed their tests and gave the right light. They were not faster. The explanations are guesses; no profiler has
confirmed them.

| Idea | Measured | Our guess why |
|------|----------|---------------|
| Let the hardware pick the nearest triangle for the camera ray, and search exactly only behind one-sided parts | 7.1 → 8.8 ms in Sponza, 8.6 to 9.3 → 11.3 in the court | a second search in the shader makes it larger for all rays and helps only one in six |
| Read the material first, then send shadow rays, and look up the sky only if they arrive | 8.8 → 8.7 and 11.3 → 10.7 ms, on top of the idea above | more has to be kept while the ray is on its way, which eats what the saved reads bring |
| One shadow ray, to the sun or the sky by chance | 3.4 → 4.1 and 5.2 to 5.5 → 5.8 ms | nearly all shadow rays in Sponza (97 %) are blocked, and a blocked ray is cheap: it ends at the first thing it meets |
| A ray tracing pipeline instead of rays from a compute shader | 3.4 → 5.6 and 5.2 to 5.5 → 8.4 ms | handing over between shaders costs, and we have only one material to hand over to |
| The same, with the paths sorted after each hit | 5.5 and 7.2 ms | sorting helps the court (8.4 → 7.2) but does not earn back the pipeline |
| Neighbouring objects in one acceleration structure | no change in Sponza | Sponza is a single mesh already |
| Every part in a structure of its own | 3 to 8 per cent of the reference's time lost | more boxes that overlap |

Sorting is the one that surprised us. Others report 11 to 24 % off a pass in
a large game, and claims go up to 50 %. Those games have many different
material shaders, and rays that meet different ones side by side are what
sorting repairs. Ours has one shader for everything. With hair, water and
skin the answer may change.

The single shadow ray came back later, when lamps had become a third light that wants a
ray of its own, and then it [won](07-one-ray-for-all-lights.md).

**A gain that belonged to something else.** Two of the losers looked like
winners at first: the camera ray ran at 77 % of the reference and the late
sky lookup at 86 %, where the bands alone stood at 93 %. But switching on
anything at all also switched to a second shader, which reads the frame's
data through an address where the reference copies it. That second shader
with nothing switched on was never measured. On top of the triangles the
camera ray made things slower. So a switch has to be judged by turning it
off while everything else is on, and the script now does that for each.

**Nothing but rounding, except when stretched.** This chapter said from the
start that triangles in one piece change nothing but rounding. On objects
stretched unevenly they changed the picture by up to 43 % in one place,
because the axes of the normal map were worked out in another order. The fast way
was right and the reference wrong. The story is told where
[normal maps](../02-real-scenes/03-normal-maps-and-occlusion.md#what-went-wrong)
are.

**Combinations that were not what they were called.** Some choices needed
others and turned them on silently: the pipeline and the single shadow ray
always brought the late sky lookup along, also in the rows above. And one structure for neighbouring
objects was never measured in the dyer's court,
which has many. If somebody wants to try again, the code of all seven is in
the history, last in commit 3f48609.

**Expectations.** Before measuring we wrote down what we expected. For
micromaps in Sponza a few per cent: right. For triangles in one piece 5 to
20 %: too low, it was about a quarter. For the camera ray up to 10 % gain: wrong sign.

**Noise measured in the wrong place.** That verdict took three attempts. The
first count of the noise looked at Sponza alone, on the CPU, and found 1.36
times the variance: worth it. The second added the court, with 1.55: a loss
there. Both used the CPU version, which looks for the sky evenly. The GPU
looks for it where it is bright, so its reference has less noise to begin
with, and the noise that roulette adds weighs more: 2.1 times in Sponza. We
had written "the ratios on the GPU will differ somewhat" beside the table and
nearly kept the switch on because of it.

## Further reading

- NVIDIA, [Opacity Micro-Map SDK, integration guide](https://github.com/NVIDIA-RTX/OMM/blob/main/docs/integration_guide.md),
  on what cards before Ada do with micromaps
- Vulkan specification: `VK_NV_ray_tracing_invocation_reorder` and `VK_KHR_pipeline_executable_properties`
- T. Akenine-Möller and others, *Improved Shader and Texture Level of Detail
  Using Ray Cones*, Journal of Computer Graphics Techniques, 2021
- NVIDIA on path tracing in *Indiana Jones and the Great Circle*:
  [sorting](https://developer.nvidia.com/blog/path-tracing-optimization-in-indiana-jones-shader-execution-reordering-and-live-state-reductions/)
  (4.07 to 3.08 ms on an RTX 5080) and
  [opacity micromaps](https://developer.nvidia.com/blog/path-tracing-optimizations-in-indiana-jones-opacity-micromaps-and-compaction-of-dynamic-blass)
  (7.90 to 3.58 ms in a jungle)
- NVIDIA, [Improve Shader Performance with Shader Execution Reordering](https://developer.nvidia.com/blog/improve-shader-performance-and-in-game-frame-rates-with-shader-execution-reordering)
- Microsoft, [Shader Execution Reordering](https://devblogs.microsoft.com/directx/shader-execution-reordering/),
  with numbers from *Alan Wake 2*
- Vulkan specification: `VK_EXT_opacity_micromap`
