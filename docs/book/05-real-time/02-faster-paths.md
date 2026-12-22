# Faster paths

## Why

The path tracer of [part 4](../04-path-tracing/02-following-light.md) is
built to be right. One sample per pixel in Sponza takes 24 ms at 1920x1080,
and a frame at 60 frames per second has 16.7 ms for everything. Before we
get clever about *which* paths to follow, the same paths can be followed
faster.

We tried twelve ways. Five stayed: together they take 3.4 ms instead of
10.1 to 11.3 in Sponza at 1280x720. Seven gained nothing and are gone from
the code, but not from this chapter.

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
picture slightly. Early roulette changes the noise. So the slow version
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

One table names the switches. `--set fast=1` turns all of them on, and
`fast_bands`, `fast_triangles`, `fast_cones`, `fast_roulette` and
`fast_micromaps` one at a time:

{{code: src/base/fast_paths.h#features}}

In a window the fast version is the default. A screenshot, a benchmark or a
test shows the reference unless it asks. The panel says which one it is:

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

What the GPU follows blindly is checked before it gets there (test
`fast_rays`): triangles against the usual way to a surface, and micromaps
against 70 million points, none of which was decided wrongly.

**The time.** Median of the pass "paths" on the RTX 2000 Ada, one sample per
pixel, 1280x720, up to 8 bounces. The ranges come from separate runs:

{{diagram: diagrams/path-times.svg}}

| On | Sponza, ms | The dyer's court, ms |
|----|-----------|----------------------|
| nothing, the reference | 10.1 to 11.3 | 13.3 to 14.4 |
| bands, triangles, micromaps | 7.1 | 8.6 to 9.3 |
| all but roulette | 6.3 | 7.7 |
| all but cones | 3.8 | 5.6 |
| all five | 3.4 | 5.2 to 5.5 |

Two parts were too small for this table and were measured in turns, frame by
frame in one program. The bands alone brought Sponza down to 93 % and 90 %
of the reference from two places. Micromaps saved another 3 to 7 per cent of
the reference's time.

These numbers are from before textures were compressed and vertices packed.
Our guess is that this helps the reference more than the fast version, which
reads less.

**The noise.** Relative variance of one sample, counted on the CPU at
160x90 with 64 samples, without the brightest hundredth of the pixels:

| On | Sponza, nave | Sponza, plants | The dyer's court |
|----|------|------|------|
| nothing, the reference | 6.04 | 5.32 | 6.68 |
| triangles and cones | 5.94 | 5.26 | 6.59 |
| roulette | 8.22 | 7.06 | 10.19 |
| all five | 8.22 | 7.13 | 10.24 |

The CPU version looks for the sky evenly and not where it is bright, so the
ratios on the GPU will differ somewhat.

Early roulette then pays like this, measured on top of the other four:

| | Time | Variance | Cost |
|--|------|----------|------|
| Sponza, plants | 6.3 → 3.4 ms, × 0.54 | × 1.36 | × 0.73 |
| The dyer's court | 7.7 → 5.2 to 5.5 ms, × 0.68 to 0.71 | × 1.55 | × 1.05 to 1.11 |

So it pays in Sponza, where the walls are dark, and slightly *loses* in the
brighter court, as far as noise counted on the CPU can tell. We kept it
because a frame has to be ready in time first, and it is the largest saving
of time. For a still picture of a bright scene, `fast_roulette=0` is the
better choice.

**To measure it again**, in about a minute on a release build:

    cmake -P scripts/measure-rays.cmake

It lets the versions take turns from frame to frame, so that all meet the
same clock rate and temperature:

{{code: src/scenes/model/model_scene.cpp#sweep}}

## What went wrong

**Seven ideas that lost.** All of them passed their tests and gave the right
light. They were not faster. The explanations are guesses; no profiler has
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
of time, and in the court not worth its noise. We knew that only after
counting the noise there too: the first count had looked at Sponza alone.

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
