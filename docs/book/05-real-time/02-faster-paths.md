# Faster paths

## Why

The path tracer of [part 4](../04-path-tracing/02-following-light.md) is
built to be right. One sample per pixel in Sponza takes 24 ms at 1920x1080,
and a frame at 60 frames per second has 16.7 ms for everything. Before we
get clever about *which* paths to follow, the same paths can be followed
faster.

We tried twelve ways. Five stayed, and four of them are switched on: together
they take 5.7 ms instead of 9.0 in Sponza at 1280x720, and 7.2 instead of 11.8
in the dyer's court. The fifth is faster still, but pays for it with noise.
Seven gained nothing and are gone from the code, but not from this chapter.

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

The first two and the last change nothing but rounding. Cones change the
picture, by an amount that depends on its textures and is measured below. Early roulette adds noise, so much that `fast` leaves it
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

## In our code

One table names the switches. `--set fast=1` turns on all but early roulette, and
`fast_bands`, `fast_triangles`, `fast_cones`, `fast_roulette` and
`fast_micromaps` one at a time:

{{code: src/base/fast_paths.h#features}}

In a window the fast version is the default. A screenshot, a benchmark or a
test shows the reference unless it asks. For [real-time paths](04-real-time-paths.md) `fast` stands for more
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

Whether a piece of a triangle is solid, empty or undecided:

{{code: src/base/opacity.cpp#classify}}

{{code: src/base/accel.cpp#micromap}}

## Checking it

**The same light.** Each switch and all together render a room, a group of
objects and the white furnace. The results must agree with the reference
within the noise, and the deliberate mistakes 20 to 25 must still be caught
with everything on. All but the bands and micromaps are also checked on the
CPU. The bands must give the same picture as the reference bit for bit.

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
the dyer's court (`poses.txt`; on the CPU, 160x96 pixels, 128 samples, the mean of two
seeds) the light of the whole changes by -0.02 to +0.38 %, and that of the worst of
16 regions by 1.5 to 3.0 %. The two seeds differ by up to 0.4 % and
by nearly 6 % there, so the numbers for the regions are mostly noise.

What the GPU follows blindly is checked before it gets there (test
`fast_rays`): triangles against the usual way to a surface, and micromaps
against 70 million points, none of which was decided wrongly.

**The time.** Median of the pass "paths" on the RTX 2000 Ada, one sample per
pixel, 1280x720, up to 8 bounces, textures compressed:

{{diagram: diagrams/path-times.svg}}

| On | Sponza, nave | Sponza, plants | The dyer's court |
|----|------|------|------|
| nothing, the reference | 9.0 ms | 9.1 ms | 11.8 ms |
| bands, triangles, cones, micromaps: `fast` | 5.7 ms | 5.9 ms | 7.2 ms |
| the same and early roulette | 3.3 ms | 3.4 ms | 5.2 ms |

What each part is worth, as the time of `fast` against `fast` without it:

| Part | Sponza, nave | Sponza, plants | The dyer's court |
|------|------|------|------|
| bands | 93 % | 92 % | 93 % |
| triangles, and the cones that need them | 70 % | 71 % | 70 % |
| cones | 97 % | 98 % | 98 % |
| micromaps | 93 % | 92 % | 89 % |

Before the textures were compressed everything was slower, the reference
most of all (10.1 to 11.3 ms in Sponza), and cones saved more: the court at
1920x1080 still takes 16.9 ms with them and 18.8 without.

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
is off. It stays as a switch, because a denoiser may judge noise differently
from a variance; if that turns out wrong, it goes.

**To measure it again**, in about a minute on a release build:

    cmake -P scripts/measure-rays.cmake

It lets the versions take turns from frame to frame, so that all meet the
same clock rate and temperature:

{{code: src/scenes/model/model_scene.cpp#sweep}}

## What went wrong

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
always brought the late sky lookup along. Their rows above are measured
with it. The late lookup itself was never measured on top of the five we
kept, and one structure for neighbouring objects never in the dyer's court,
which has many. If somebody wants to try again, the code of all seven is in
the history, last in commit 3f48609.

**Expectations.** Before measuring we wrote down what we expected. For
micromaps in Sponza a few per cent: right. For triangles in one piece 5 to
20 %: too low, it was about a quarter, although part of that may belong to the
second shader. For the camera ray up to 10 % gain: wrong sign. For early
roulette only that it would add noise; it turned out to be the largest saving
of time and not worth its noise.

**Noise measured in the wrong place.** That verdict took three attempts. The
first count of the noise looked at Sponza alone, on the CPU, and found 1.36
times the variance: worth it. The second added the court, with 1.55: a loss
there. Both used the CPU version, which looks for the sky evenly. The GPU
looks for it where it is bright, so its reference has less noise to begin
with, and the noise that roulette adds weighs more: 2.1 times in Sponza. We
had written "the ratios on the GPU will differ somewhat" beside the table and
nearly kept the switch on because of it.

## Further reading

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
