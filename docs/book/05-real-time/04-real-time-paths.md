# One path per pixel

## Why

The reference path tracer needs hundreds of paths per pixel for a calm
picture. A frame at 60 frames per second has time for about one. So the
question changes. It is no longer "how do we get the right light?" but "what
is the most useful thing one path can find out, and in which form do we hand
it on?" The answer has to please a filter, which makes the picture out
of it: [our own](05-denoising.md), or [a network of NVIDIA's](07-ray-reconstruction.md).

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
  to itself: [Choosing lamps](08-choosing-lamps.md).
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
it mirrors. For that share a short formula by Karis stands in. How good it is does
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

{{diagram: diagrams/path-rays.svg}}

These ten are the plain version. Today the lights of a surface share a ray, which
leaves seven, and paths that carry little light may end before the third surface. Both need
some way to judge a filtered picture first; [One ray for all
lights](10-one-ray-for-all-lights.md) tells how it is done.

**Where to stop.** Each further surface adds less. Mean light in the dyer's
court, against paths of up to twelve surfaces:

| surfaces | in the yard | in the covered passage |
|---|---|---|
| 2 | -8.3 % | -5.6 % |
| 3 | -2.8 % | -1.8 % |
| 4 | -1.0 % | -0.7 % |
| 6 | -0.1 % | -0.1 % |

We take three. The missing light is a real error, not noise, and the
reference shows it only if it is told to stop there as well.

**Between walls of metal three are not enough.** A mean hides where an error sits. Under a table in the court stands a copper basin, and inside
it was black. In the reference it is dark red. Most things swallow a good part of the light, so whatever comes fourth hardly counts. Copper gives back nearly all
of the red, and in a basin it goes from wall to wall. After three surfaces most of it is still on its way:

| surfaces | 3 | 6 | 8 |
|---|---|---|---|
| red light inside the basin, reference = 100 | 41 | 82 | 88 |

Six for everybody would make the paths a third slower, 1.2 ms in the court and 0.9 in the [lane](../05b-air-fire-water-glass/01-a-street-at-night.md) (RTX 3080, 1920 × 1080 from 1280 × 720), for the sake of one basin. So who gets more? Three rules were tried:

| who may touch more surfaces | red | court | lane |
|---|---|---|---|
| whoever starts from metal: 3 more | 82 | +0.07 ms | +0.07 ms |
| whoever has met nothing but metal: metal does not count | 68 | +0.03 | +0.04 |
| whoever goes **from metal to metal**: 5 more | 59 | +0.03 | 0.00 |

The first two pay in the lane for shutters and drainpipes, which see walls and look right already. The last pays only where the light is caught. It gives back the least on average, but it gives it
where it was black: on the left wall red rises from 21 % to 64, on the right one from 40 to 86. Most of what is still missing belongs to the bottom, which looks out at the sky. That was never black, and is
a little too blue.

How does a path know that it may go on? A second number, *how many more for me*, would have to be remembered during each ray, in every pixel, and [that is what costs](10-one-ray-for-all-lights.md#the-details). So there is
none. Such a path begins to count its surfaces at −4 instead of 1. At the first thing it meets, if that is no metal, it counts on from 1 like all others.

{{figure: figures/05-basin.png}}

    vkplay --model assets/models/showcase/showcase.gltf --camera 3.35,1.0,1.9,-90,-38 --size 960x540 --frames 90 --set renderer=2 --set upscaler=3 --set quality=1
        --set sun_azimuth=62 --set sun_elevation=40 --set sun_size=0.53 --set exposure=3
    left: --set rt_metal_bounces=0; middle: as it is now; right: --set renderer=1 --set bounces=16 --set samples=1024
    (cut out: 310 x 190 pixels from 325,125, twice as large)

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
light that there were then agreed within 0.06 %, and the one lit by a glowing panel within 0.1 %:

{{code: src/scenes/model/realtime_tests.cmake#converges}}

Four deliberate mistakes have to be caught there: the material's colour
forgotten (60), the same random numbers in every frame (61), sunlight counted
twice (62), light of the sky counted twice (63).

On the GPU the same tests are called `realtime_gpu_converges_*`. Cost at
960x540 on the RTX 2000 Ada: 3.3 ms, in the yard as in the passage. Two surfaces
cost 2.4 ms, six 3.9 ms. The whole frame, shown at 1920x1080, takes 6.0 ms.
(`cmake -P scripts/measure-realtime.cmake`) These times are from before [lamps
were chosen on purpose](08-choosing-lamps.md), when a path sent no rays to them; today's
are in [One ray for all lights](10-one-ray-for-all-lights.md#checking-it).


**The basin.** `realtime_cpu_basin_*` and `realtime_gpu_basin_*` look into it from above and compare the mean light with the reference: 12 % are missing, 20 without the longer paths. The
limit is 15.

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

**A loop that might not have ended.** The first version of the longer paths said: if this is the first thing met, and no metal, count from 1. And how does one know that it is the first? The distance to it is still 0. But if a
ray ever met something at a distance of exactly 0, the next one would be the first again, and count from 1, for ever. A loop that does not end takes the driver down. No test had shown it; reading did. Now
the count can only go up.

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
`rt_later_sky=1`. (One ray for *several* lights came back when lamps joined them.)

**Test limits stricter than the format.** Three scenes failed at first by
0.02 %. The light was right. The images store 11 significant bits, and a
colour of 0.1 is not among the numbers they can hold. The tests now allow
0.4 %.

## Try it yourself

**1. One surface.** With `rt_bounces=1` a path only finds out whether it sees the sky or something that glows; no other surface sends it any light. What in this picture will turn black? Think of the walls, the cloth and the copper vat, and then look:

    vkplay --model assets/models/showcase/showcase.gltf --camera -4.3,1.6,-3.7,-125,-4 --size 640x360 \
        --set sun_azimuth=62 --set sun_elevation=60 --set sun_size=0.53 --set exposure=1.5 --frames 40 \
        --set renderer=2 --set upscaler=3 --set quality=1 --set rt_bounces=1 --screenshot x.png

**2. What does a surface cost?** Measure the pass `paths` with one surface, then with `rt_bounces=3` and `rt_bounces=6`. Will three more surfaces cost as much as the two before?

    vkplay --model assets/models/showcase/showcase.gltf --camera -4.3,1.6,-3.7,-125,-4 --size 1920x1080 \
        --set sun_azimuth=62 --set sun_elevation=60 --set sun_size=0.53 --frames 120 \
        --set renderer=2 --set upscaler=3 --set quality=1 --set rt_bounces=1 --benchmark x.json

### Answers

**1.** The vat, most of all, and the brass below the lantern: metal has no light of its own, it shows other things, and those send nothing. The walls keep what the sun, the sky and the lamps give them. What is in the shade of these goes black as well, such as the upper half of the cloths. The lower half glows: there the sun shines through, and that light comes straight from it.

**2.** On an RTX 3080 1.6, 3.5 and 4.9 ms: the two after the first cost 1 ms each, the three after those less than half as much. Fewer and fewer paths get that far. Chance ends many of them, and others have flown into the sky.

## Further reading

- B. Karis, *Real Shading in Unreal Engine 4*, 2013, and *Physically Based
  Shading on Mobile*, 2014 (the fit for the specular share)
- C. Schied and others, *Spatiotemporal Variance-Guided Filtering*, 2017
  (light without material as the filter's input)
- M. Roberts, *The Unreasonable Effectiveness of Quasirandom Sequences*, 2018
- NVIDIA, *DLSS Ray Reconstruction* programming guide (what it reads)
