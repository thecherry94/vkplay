# One path per pixel

## Why

The reference path tracer needs hundreds of paths per pixel for a calm
picture. A frame at 60 frames per second has time for about one. So the
question changes. It is no longer "how do we get the right light?" but "what
is the most useful thing one path can find out, and in which form do we hand
it on?" The answer has to please a filter, which will make the picture out
of it ([next chapter](05-denoising.md)).

{{figure: figures/05-paths-raw.png}}

    realtime_on_cpu assets/models/path_scene.gltf 0,1.4,1.5,0,-6 --size 640x360
        --set sun_size=0.53 --set denoise=0 --out 05-paths-raw.png

## The idea

Do not spend rays on what is known already, and keep apart what can be told
apart.

- The camera ray is free: the G-buffer has the first surface.
- The sun's light on that surface can be calculated. Only whether something
  is in the way needs a ray.
- Lamps can be aimed at, with a ray of their own. How to pick one has a chapter
  to itself: [Choosing lamps](06-choosing-lamps.md).
- Everything else (the sky, light from other surfaces) is what the one path is
  for.

The result is not a colour. It is three pictures: diffuse light, specular
light and the visibility of the sun, the first two without the colour of the
material. A brick wall under even light then is an even grey, and a filter
may blur it without touching a single brick. This separation of light and
material is called **demodulation**.

## The details

**What is divided out.** The diffuse light is divided by the share of
uniform light that the surface scatters back, the specular light by the share
it mirrors, for which the usual fit by Karis serves. How good the fit is does
not matter for the mean: the same number is multiplied in again afterwards.
It must only never be 0.

**One path for two pictures.** The path leaves in a direction chosen for the
whole material, sometimes for its mirroring part, sometimes for the diffuse
one. Its probability covers both, so its light counts for both pictures, each
with its own part of the material formula. Two paths would be cleaner and
cost twice as much.

**The distance.** With the light goes the distance to the first thing the
path met. A filter needs it for mirrored things, which move differently
from the mirror. It is only given where the path went the mirrored way.

**Rays per pixel.** With at most three surfaces per path: one ray each to the
sun, to a bright part of the sky and to a lamp from the visible surface; then up
to three pieces of path, and from each of the two surfaces it finds a ray to the
sun and one to a lamp. That is at most ten. The third piece only asks whether it
sees the sky, or something that glows.

**Where to stop.** Each further surface adds less. Mean light in the dyer's
court, against paths of up to twelve surfaces:

| surfaces | from the court | in the gallery |
|---|---|---|
| 2 | -8.3 % | -5.6 % |
| 3 | -2.8 % | -1.8 % |
| 4 | -1.0 % | -0.7 % |
| 6 | -0.1 % | -0.1 % |

We take three. The missing light is a real error, not noise, and the
reference shows it only if it is told to stop there as well.

**Ending early, but not too early.** Chance ends weak paths here from the second surface
on, as in [Faster paths](02-faster-paths.md). The usual rule lets a path live on with a chance
equal to its share of the light, so a path that carries a fifth survives in one of five
cases and is then worth five times as much. For a sum of thousands of samples that is a good trade.
Here one sample per pixel goes into a filter, and what is rare and strong becomes a patch
that swims. So a path lives on with *twice* its share, at most with certainty. What
that brings, with one ray for all lights and close lamps first ([One ray for all
lights](11-one-ray-for-all-lights.md)):

| lives on with | passage: rays | swim | night lane: rays | swim | copper jug: rays | swim |
|---|---|---|---|---|---|---|
| certainty | 5.19 | 2.23 | 5.46 | 1.03 | 6.09 | 1.30 |
| its share | 3.69 | 2.51 | 3.61 | 1.10 | 4.58 | 1.52 |
| 1.5 times | 4.11 | 2.37 | 3.84 | 1.06 | 4.99 | 1.40 |
| **twice** | 4.39 | 2.30 | 4.04 | 1.05 | 5.24 | 1.35 |
| 3 times | 4.70 | 2.28 | 4.36 | 1.04 | 5.53 | 1.31 |

Rays per pixel, and swim over blocks of 8×8 pixels in steps of 255: the noise alone, from
two films with different random numbers (`realtime_on_cpu --noise 24`, 40 frames of 160x90
pixels at 11 degrees, two pairs of films each, which differ by 0.1 in the passage and by 0.02
elsewhere). Twice the share takes back three quarters of what
early ending costs, and keeps between half and three quarters of the rays it saves.

{{code: src/base/shaders/realtime_paths.slang#longer-life}}

GAP: time and films on the GPU with twice the share.

Cleverer rules were no better. With twice the share at the second surface and once at the third,
or the other way round, the swim was what one factor for both reaches with as many rays, or
more. In another rule, paths that had found light already ended sooner, and those that had found
none lived longer: more swim for the same rays. And paths that leave a *smooth* surface could always
live on, because the filter can do little there. At the jug that took away all of the loss, but
with 5.74 rays, where three times the share needs 5.53 for 1.31. In the lane it cost 0.32 rays
per pixel for 1.4 % less swim.

**Limits.** One dispatch traces at most a million pieces of path, whatever the settings say; large
pictures are cut into bands. That protects the driver, which Windows resets when one
piece of work takes too long. A whole frame has a limit too, 240 million rays, against settings that
nobody wants. The usual ones need up to 26 rays per pixel, if the whole picture is a mirror, and fit in up
to 3840 × 2160. Beyond that something must give, and the order matters. First goes what only
costs calm: mirrors are filtered like other surfaces, and lamps are found by chance. Only then
paths get shorter, which loses light. Whatever is left out stands in the log and in the panel.

## In our code

The three images, and exactly what is in them. Anything that filters light
may read them, NVIDIA's Ray Reconstruction included:

{{code: src/base/realtime_paths.h#signals}}

How the light is split and put together again:

{{code: src/base/shaders/material_split.slang#split}}

The pass itself, and the path that it follows:

{{code: src/base/shaders/realtime_paths.slang#signals}}

{{code: src/base/shaders/realtime_paths.slang#arriving}}

Putting the picture together:

{{code: src/base/shaders/realtime_compose.slang#compose}}

And the frame as a whole:

{{code: src/scenes/model/model_scene.cpp#light-by-paths}}

## Checking it

A noisy picture cannot be compared with anything, but its mean can. With
`rt_sum=1` all frames are added up without a filter, and the result must be
the reference. `realtime_on_cpu` does this without a GPU: the same shaders,
translated to C++. After 512 frames sixteen of the seventeen scenes with known
light agree within 0.06 %, and the one lit by a glowing panel within 0.1 %:

{{code: src/scenes/model/realtime_tests.cmake#converges}}

Four deliberate mistakes have to be caught there: the material's colour
forgotten (60), the same random numbers in every frame (61), sunlight counted
twice (62), light of the sky counted twice (63).

On the GPU the same tests are called `realtime_gpu_converges_*`. Cost at
960x540 on the RTX 2000 Ada: 3.3 ms, in the court as in the gallery. Two surfaces
cost 2.4 ms, six 3.9 ms. The whole frame, shown at 1920x1080, takes 6.0 ms.
(`cmake -P scripts/measure-realtime.cmake`) These times are from before lamps
were chosen on purpose.

To look at it: `--set renderer=2 --set denoise=0`, and the views 9 (diffuse),
10 (specular) and 11 (sun).

## What went wrong

**Large pictures were darker, and nobody said so.** The limit for a frame was once 100 million rays, and what did
not fit was made up for by shorter paths. That was harmless with 7 rays per pixel. Choosing lamps
and looking through mirrors made them 26, and from then on a picture of 2560 × 1600 had paths of two surfaces
instead of three, one of 3840 × 2160 of a single one. The dyer's court lost 22 % of its light, the
night lane 6 %. The panel went on saying 3. The test had asked only for 1920 × 1080, and we
always looked at pictures of that size. A review by somebody who did the multiplication found it. A
safety limit that changes the picture must say that it does.

**One percent too dark, on the GPU only.** The CPU agreed with the references, the
GPU did not: five of thirteen scenes were off, one tile by 1.25 %. The CPU
version keeps a surface exactly as it is. The G-buffer keeps colours and
roughness in 8 bits, and the test's materials lie badly: a roughness of 0.5 or
0.3 falls exactly between two steps. When the CPU rounded in the same way, the
largest difference shrank from 1.28 % to 0.43 %. The rest is the hardware's own:
it reads sRGB colours back with about 8 bits of precision, and cuts off what a
16-bit float cannot hold instead of rounding it. With that imitated too, half
of all pixels were equal to the last digit. Nothing was wrong, so the test now
allows those five scenes 1.5 %.

**One row two percent too bright, on the GPU only.** In `relief`, a scene of
bumpy walls, the means agreed and one row of tiles did not. The visible surface
comes from the rasterizer, which reads textures as fine as a pixel needs. In
these small pictures a pixel covers three texels of the bumps, so it reads a
smoother mip level; the reference always reads the finest. When the CPU version
read them the same way, one tile became 1.4 % brighter there too. Both are right
about different questions, so the test allows a region of this scene 2 %.

**Better random numbers that were not better.** Numbers that are spread
evenly over neighbouring pixels and frames should help a filter, because
every neighbourhood then holds a fair selection. We built that: a Hilbert
curve through the pixels and an irrational step along it. Then we compared
filtered pictures with the truth. The error is in steps of 255:

| | even | independent |
|---|---|---|
| nine views | 16.66 | 16.36 |
| four views, other numbers | 16.26 | 15.86 |
| the same four, others again | 15.92 | 15.76 |

On average independent numbers were never worse. The even ones were built for seven
numbers per pixel, and a path uses many more after its first surface; there
they are independent anyway, and that is where most of the noise comes from.
The code is gone; it is in the history up to commit 5068193.

**A clever ray that saved nothing.** At later surfaces we first sent one ray
to the sun *or* the sky, whichever promised more. In nine views the mean
error was 16.7; with both rays 16.4; with the sun's ray alone 16.5. The
simplest won: the path finds a sky as even as ours by itself. For a
photograph with a small bright window it may not. For that there is
`rt_later_sky=1`.

**Test limits stricter than the format.** Three scenes failed at first by
0.02 %. The light was right. The images store 11 significant bits, and a
colour of 0.1 is not among the numbers they can hold. The tests now allow
0.4 %.

## Further reading

- B. Karis, *Real Shading in Unreal Engine 4*, 2013, and *Physically Based
  Shading on Mobile*, 2014 (the fit for the specular share)
- C. Schied and others, *Spatiotemporal Variance-Guided Filtering*, 2017
  (light without material as the filter's input)
- M. Roberts, *The Unreasonable Effectiveness of Quasirandom Sequences*, 2018
- NVIDIA, *DLSS Ray Reconstruction* programming guide (what it reads)
