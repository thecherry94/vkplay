# Faster rays for the path tracer

State: 2026-12-22, branch `fast-rays`. Everything below compiles, passes
`spirv-val` and is checked on the CPU. **None of it has run on a GPU yet, so
there is no measured gain in this file.** Gains marked "expected" are
estimates or other people's numbers. What does not pay when measured goes
out again: no gain, no code.

## Where the time goes

Baseline (measured earlier): Sponza, one sample, up to 8 bounces, 24 ms at
1920x1080 on the RTX 2000 Ada, 2.6 ms at 640x360.

Counted with the path tracer's shader on the CPU, start pose of Sponza:

| per path | start pose | at the plants |
|---|---|---|
| camera rays | 1.0 | 1.0 |
| bounce rays | 2.23 | 2.23 |
| shadow rays | 2.98 | 3.03 |
| alpha tests per camera / bounce / shadow ray | 0.09 / 0.10 / 0.02 | 0.35 / 0.19 / 0.02 |

(The alpha tests leave out what the exact camera ray adds, see below.) From
this follows:

- 6.2 rays per path make 12.9 million rays in 24 ms, about 0.54 billion a
  second. That is little for ray tracing hardware, so the rays themselves
  are probably not the main cost. Shading in disorder, memory reads, and
  waiting are the suspects.
- 97 % of the shadow rays are blocked (92 to 99.8 % from other places). The
  reference looks up the sky for each of them first: four reads of an 8 MB
  table in random places, for nothing.
- Few alpha tests: 13 % of Sponza's triangles are masked. Opacity micromaps
  can only gain a few per cent *here*; they are for foliage.
- Each hit follows a chain: object, three indices, three 48-byte vertices,
  material, textures. Each link waits for the one before.
- The camera ray calls every triangle a candidate, also solid ones, and so
  returns to the shader for each. That is the price for showing exactly what
  the rasterizer shows.
- 1080p is traced in 20 dispatches with a full barrier after each. The GPU
  runs empty 20 times per sample, waiting for the longest path each time.

## The variants

`--set rays=N`, N being the sum of these. 0 is the reference, untouched.

| N | What | Same picture? | Expected | Risk |
|---|---|---|---|---|
| 1 | bands of one sample side by side, no barrier between them | same random numbers, same sum | 5-15 % (own estimate) | none for memory: other rows |
| 2 | camera ray: hardware picks the nearest triangle; the exact search only if that is the back of a one-sided part | yes | up to 10 %, more in simple scenes (own estimate) | low |
| 4 | each triangle in one 96-byte piece, in world space | up to rounding: directions in 32 bits, off by at most 0.0001 | 5-20 % (own estimate) | 25 MB for Sponza; wrong addresses (tested on the CPU) |
| 8 | material first, then the shadow rays, sky lookup only if visible | yes | 5-20 % (own estimate) | low |
| 16 | ray cones: coarser mip levels after a bounce | **slightly biased**, see below | 5-15 % (own estimate) | bias |
| 32 | one shadow ray, sun or sky by chance | same mean, more noise | up to 45 % of all rays go; time x noise decides | noise |
| 64 | Russian roulette from the 2nd surface, not the 4th | same mean, more noise | fewer bounces; time x noise decides | noise |
| 128 | ray tracing pipeline instead of ray queries | yes | alone: 0, perhaps slower | shader binding table |
| 256 | invocations sorted after each hit (needs 128) | yes | 11-24 % of the path pass [1], up to 50 % claimed [2] | driver |
| 512 | opacity micromaps | yes | Sponza a few %; foliage up to 55 % [3] | micromap build |
| 1024 | neighbouring objects in one structure | yes | nothing in Sponza (it is one mesh); scenes of many overlapping objects | memory |
| 2048 | every part a structure of its own | yes | slower; to know by how much | - |

512 and up are read when the scene is loaded, the others work at any time.
Combinations are completed by themselves (16 needs 4, 32 needs 8, 256 needs
128), and what the GPU lacks is left out; the log says so. On Intel, 128,
256 and 512 are not available.

Sources: [1] and the comparison 4.07 to 3.08 ms on an RTX 5080:
<https://developer.nvidia.com/blog/path-tracing-optimization-in-indiana-jones-shader-execution-reordering-and-live-state-reductions/>.
[2] <https://developer.nvidia.com/blog/improve-shader-performance-and-in-game-frame-rates-with-shader-execution-reordering>.
[3] 7.90 to 3.58 ms in a jungle:
<https://developer.nvidia.com/blog/path-tracing-optimizations-in-indiana-jones-opacity-micromaps-and-compaction-of-dynamic-blass>.
Alan Wake 2 reports a third less with sorting and micromaps together:
<https://devblogs.microsoft.com/directx/shader-execution-reordering/>.

### Details worth knowing

- **Sorting.** After each bounce hit the invocations are sorted by what they
  hit, plus 5 bits of the part's number. Shadow rays are not sorted: they
  shade nothing. What a shader holds across the sort is saved and restored,
  so little should be alive there; `f` is an address and not a copy of 256
  bytes for this reason.
- **The shader binding table** has three rows and every row number is 0.
  `ray_table_problem` checks addresses, alignments and overlaps before the
  pipeline is ever used, and refuses otherwise.
- **Micromaps** call a small triangle solid or empty only if all texels that
  filtering can reach agree, with a margin of one step of 8 bits. Sponza:
  34 940 masked triangles, 3 775 different maps, 0.6 MB; 28.5 % of the points
  still need the shader. Of 70 million points tried none was decided wrongly.
- **Cones.** A bounce with density p stands for a solid angle of 1/p. The
  cone takes 5 % of its diameter. Not less than 16 texels a side are kept,
  and alpha tests always read the finest level. The bias: averaged normals
  and roughness are not the average of the light they reflect. The camera's
  own hit is never touched.
- **Half precision** was left out. Narrow highlights need the digits
  (`1 - cos^2` near 1), and a wrong one is hard to see. Only stored
  directions are packed.
- **No ray without a purpose** is part of 8: a shadow ray whose light would
  be 0 after material and weights is not sent.

## Noise

A noisier sample is worth less: twice the variance needs twice the samples.
So compare **time x variance**, not time. Measured on the CPU (`path_on_cpu`
prints it; Sponza, 160x90, 64 samples; relative variance of one sample, the
brightest hundredth of the pixels left out):

| rays | start pose | at the plants | against 15 | worth it if the time falls by more than |
|---|---|---|---|---|
| 0 | 6.02 | 5.33 | 1.00 | |
| 15 | 6.02 | 5.34 | 1 | 0 |
| 31 (cones) | 5.94 | 5.26 | 0.99 | 0 |
| 47 (one shadow ray) | 6.48 | 5.71 | 1.07 to 1.08 | 7 % |
| 79 (early roulette) | 8.05 | 7.08 | 1.33 to 1.34 | 25 % |
| 127 (all three) | 8.81 | 7.66 | 1.44 to 1.47 | 32 % |

So one shadow ray costs little noise, probably because few pixels see both
lights at once; early roulette has to earn its place. The mean light agrees
for 0 and 15 in all digits printed; with cones it is 0.2 to 0.3 % higher at
the start pose, which is the
bias as far as it is not chance: a changed roughness sends later rays elsewhere.

The CPU version samples the sky evenly instead of by brightness, so on the
GPU the noise of the sky, and with it these ratios, will differ somewhat.

## Trying it on a GPU

From harmless to risky; look at the Windows log after each step. `-j1`
always. The CPU tests must pass first: `ctest -R "^fast_rays$|^accel_plan$|^path_cpu_"`.

1. `ctest -j1 -L fast_1_compute`: the same kind of work as the reference.
   Then once `--validate --set renderer=1 --set rays=1 --size 1920x1080` as
   a screenshot, the only case with several bands: synchronisation
   validation may object to the missing barrier although the rows differ.
2. `ctest -j1 -L fast_2_structures`: new builds, micromaps among them.
3. `ctest -j1 -L fast_3_pipeline`: pipelines and sorting.
4. Compare `rays=0` with the same program from before this branch: enabling
   the extensions alone must not make the reference slower.
5. Release build, then `cmake -P scripts/measure-rays.cmake`, and with
   `-DPIPELINES=ON` once step 3 has passed.

How to see that a variant is really on: the log. `ray tracing extras:` says
what the GPU has, `path tracer: rays=.. runs as rays=..` what was left out,
`opacity micromaps: ...` that they were built, `.. triangles in one piece`
that those are there.

The script lets the variants take turns from frame to frame in one program
(`--set sweep=1`, 2 with pipelines), so all meet the same clock rates, and
prints one table for both poses and three kinds of structures.

## When it is measured

Keep what gains, remove the rest, make the winner the default for real-time
work, and turn this into a chapter with the numbers.
