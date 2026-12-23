# Rain

## Why

In heavy rain some 15 000 drops fall between the camera and what stands 12 metres away.
Each is thinner than a pixel and somewhere else in the next frame. Sent through the renderer as
things of the scene, they would be the worst that can happen to it: a
[denoiser](04-denoising.md) lives from what it has seen before, and here nothing stays.
The walls behind the rain would start to [swim](04-denoising.md#checking-it).

{{figure: figures/05-rain.png}}

    vkplay --model assets/models/night_alley/night_alley.gltf --camera 0.1,1.15,4.9,0,-4
        --environment assets/models/night_alley/night_sky.hdr --set renderer=2
        --set sun_strength=0 --set exposure=1.5 --set bloom=0.05
        --set rain=1 --set time=3

## The idea

Rain is three questions that need to know little of each other.

*Where does it rain?* A map from above answers that. It is made once, when the scene is
loaded, and does not know the camera.

*Which drops does a pixel see?* The rain is drawn over the finished picture, after the
denoiser and the upscaler, so neither of them ever sees a drop. And it needs no list of
drops. The ground is divided into squares, with one row of drops falling on each, one behind
the other. Where in the square, and when, follows from the number of the square and the clock.
So the same moment always has the same rain, and nothing can flicker that does not fall.

*What does a drop do to a puddle?* It makes a ring: the water tilts a little, and what it
mirrors bends. That is part of the surface, so all renderers ask the same function.

{{diagram: diagrams/rain-walk.svg}}

## The details

**The map** holds the height of the highest surface over each square of 5 cm. A drop
is there if it is above that. The night lane has 573 × 685 squares, 1.5 MB, made in 34 ms;
32 % of its ground lies open. Roofs, awnings and the passage are dry without a
word about them in the scene. Leaves with holes are left out, and so is everything that
bends, such as people. What moves in one piece counts where it stood at the start.

**The walk.** From above, a line of sight is a line over tiles. It enters the next tile
through the wall it reaches first: two distances, compared and moved on. In
12 metres that is up to 60 squares. Their rows are nearly all missed: a row counts only if it
passes within one or two centimetres.

And all pixels above each other cross the same squares, since from above they look
the same way. So the walk is done once for each of 4096 directions of the compass, and the rows
that come close are written down. A pixel in a picture of 1080 rows then
asks 5 rows on average, not 60 squares.

Rain leans in the wind. Instead of leaning rows the shader leans the world the other
way: then the rows are upright again, and all of this stays true.

**Thinner than a pixel.** A drop is 3 mm wide. At 60 degrees and 1080 rows that is
less than a pixel from 2.8 metres on. Such a drop hides as much of the pixel as it is wide: a
tenth of the width, a tenth of the strength. Drawn as wide as a pixel and with full strength
(mistake 202), distant rain would be a white curtain. A film
of rain also shows **motion blur**: while a picture is taken, a drop falls on. At 8 metres
per second our streaks of 22 cm are what a camera sees in 1/36 s.

**Light.** Drops near a sign must light up. As with [steam](12-steam.md), the light is
kept in the world, in at most 16 384 cells, and 2048 of them get new rays per frame. But steam
turns light mostly forward, so its cells depend on where the camera is. Rain scatters evenly
here, to all sides alike, so its cells have nothing to forget while the camera moves.

**More than is true.** A real drop is clear and hides almost nothing. It is a small lens
that shows the world behind it upside down, and what one sees are the lamps in it. Ours
hide up to 80 %, and shine three times as bright as an even scatterer would. Film makers help their
rain as well: they light it from behind.

**Rings.** Three drops per second fall into each square of 42 cm, each time
somewhere else. A ring grows for 0.8 s by 22 cm per second, about as fast as the slowest waves
on water, 23 cm per second. Its waves are 3.4 cm long and lose height as it grows. Only level and
smooth surfaces have rings. A ring reaches no further than the next square, so a
point asks four squares, 12 drops in all.

**Rings finer than a pixel** have to fade, as a texture does in its
[mip levels](../01-interactive-core/06-textures-and-mipmaps.md). A point that is hit at random may see
the full wave, because the mean of many such points is right. A pixel of the G-buffer asks
once and would pick any one slope. So the shader compares the wave with how much
ground the pixel covers. Distant puddles are smooth.

**What it leaves out.** Nothing gets wet or dries. Drops do not splash, and do not run down
walls and glass. Mirrors show no falling rain, and neither does the reference path tracer, which has only
the rings.

## In our code

{{code: src/base/rain_map.cpp#rain-map}}

{{code: src/base/shaders/rain.slang#rain-rows}}

{{code: src/base/shaders/rain.slang#streak}}

{{code: src/base/shaders/rain.slang#rain-mix}}

{{code: src/base/shaders/rain.slang#rain-light}}

{{code: src/base/shaders/rain_rings.slang#rings}}

{{code: src/base/shaders/realtime_compose.slang#ring-mirror}}

`--set rain=1` is heavy rain, less is less; there is a slider in the panel. `streaks=0` leaves
out what falls. `rings=1` adds the rings, which are off for now, for the reason below. `time=3`
holds the clock.

## Checking it

`rain_on_cpu` has the rain written down a second time, in double precision and without
squares per direction: every drop within reach against every pixel.

| What | Result |
|------|--------|
| every drop at its place, as bright as it should be | 0.0008 off on average, 0.014 at most, where white is 1 |
| how much of the picture heavy rain hides, and light rain (0.3) | 1.23 %, 0.32 % |
| looking under a roof, and the same without the roof | 0.17 %, 1.17 % |
| white rain in white light | 0.016 off |
| lit by two lamps | 9.8 % darker than the exact light: that is how coarse the cells are |
| no rain | the same picture, bit for bit |

`rain_rings_on_cpu` compares the slope of the water with its own calculation: 0.0001 off
at most, also across the borders of the squares. In heavy rain 21 % of the water moves.

**On the GPU**, RTX 2000 Ada, 1920×1080 from 1280×720 with fog, steam, somebody who walks, and Ray
Reconstruction, in ms:

| | "rain" | "rain light" | whole frame |
|---|---|---|---|
| no rain | | | 15.48, 15.56 |
| every pixel walks | 0.875 | 0.067 | |
| one walk per direction | 0.235, 0.236 | 0.067 | 15.64, 15.68 |

Rings cost 0.09 ms in the pass that puts the picture together with our own denoiser (0.44 instead of
0.355); switched off, the question whether there are any costs 0.005 ms.

**Do the rings stay calm?** With [Ray Reconstruction](05-ray-reconstruction.md), swim in two pairs
of films at 1280×720, in steps of 255:

| | without rings | with rings |
|---|---|---|
| puddle | 0.11 | 0.68 |
| dry ground | 0.03 | 0.03 |
| walls | 0.05, 0.06 | 0.05, 0.06 |

Walls and ground do not notice. The puddle moves, as it should, and nothing boils. But the rings
are late: after a quarter of a second 47 % of the old picture is still there, and the fine waves smear
into soft ripples. With our own denoiser it is the other way round. Its rings are
sharp, but coarse. The last picture of a film against the truth of the same moment:

| Error | without rings | first version | now |
|---|---|---|---|
| a pond in a test scene | 1.7 | 3.9 | 2.2 |
| puddle that mirrors lamps, magnified | 18.8 | 32.2 | 25.5 |
| puddle that mirrors a neon sign, magnified | 16.8 | 28.9 | 25.5 |

{{figure: figures/05-rings.png}}

    realtime_on_cpu assets/models/night_alley/night_alley.gltf 0.1,1.15,4.9,0,-22 --fov 20 --size 640x360
        --frames 24 --truth 128 --environment assets/models/night_alley/night_sky.hdr
        --set sun_strength=0 --set exposure=1.5 --set light_regions=1 --set rt_light_candidates=4
        --set rain=1 --set rings=1 --set streaks=0

Close by the rings are right. Further away, where their waves are hardly wider than a pixel, ours break up
and vanish. In the reference path tracer they are right everywhere. In real time they are not good enough
yet, so they are off unless asked for.

**Mistakes made on purpose**, each caught:

| `break=` | Mistake | How it shows |
|---|---|---|
| 200 | it rains through roofs | 0.018 instead of 0.0008 off |
| 201 | the rain stands still | 0.018 |
| 202 | a streak is as bright however thin it is | 0.36 |
| 203 | rain is seen through walls | 0.017 |
| 204 | rings do not spread | the slope is 0.029 instead of 0.0001 off |
| 205 | rings under a roof | 0.016 |
| 206 | rings are softened by neighbours who look elsewhere | error 3.9 instead of 2.2 |

## What went wrong

**Rain that nobody saw.** The first drops were as thin, as clear and as few as real ones. Every
test passed, and in the picture of the lane there was no rain. A camera at night does not see it
either. Now there are more drops, they are thicker, and they shine. The nearest ones
then were thick white bars, so drops closer than 1.5 metres fade, as if out of focus.

**One ring in a lake.** The first rings covered 5 % of the water. Looking at one place, one
waited for them. Now it is three drops per square, and 21 %.

**Sixty questions for one drop.** In the first version every pixel walked over the
squares itself, and drew random numbers in each, to find out that the drop was elsewhere. That took
0.875 ms, twice what we wanted to spend. Faster random numbers or larger squares would have
saved a part. But pixels above each other asked the same sixty questions, and that was the
real waste. Now it is 0.235 ms, and the same rain: 0.07 steps of 255 apart.

**Rings of dots.** With our denoiser rings fell apart into specks, and we suspected its memory.
It was the step after that. Water is not a perfect [mirror](08-mirrors.md), so each pixel asks 16
neighbours what they see. That is right if they look the same way, which on level
water they do. In a ring every neighbour looks somewhere else. There a pixel now shows only what
it sees itself. The first attempt told rings by the tilt of the normal, and lost
the softness of all other water: puddles have small ripples in their normal map, too. The second
asks the rain.

**Noise that hid.** To [measure noise](04-denoising.md#checking-it) we calculate a film twice with
different random numbers. We did so for the rings, and found puddles calm. But
that same step with the 16 neighbours took its random numbers from the frame alone. They were the same in
both films, so its noise cancelled out. Counted properly, swim in the puddle with the lamps is
3.2, not 1.5. Our denoiser's water is less calm than we had believed, with or without rings; walls
are as calm as we thought.
Two films show only the noise that is allowed to differ.

**A shaft in the yard.** The light in the air is kept up to eight metres above the lowest ground. A
reviewer dug a shaft of one square metre and 20 metres deep beside a yard: now all the light
was kept below the street, and the rain in the lamplight was dark, up to 31 % darker than what stood behind it.
A fiftieth of the ground may lie deeper now and is left out. The same review found rain that
glowed for eight seconds where a lamp had been (now two, if things move), and a file of a few
kilobytes, one floor placed a thousand times, that took 24 seconds to load. Our own scenes had none of
this. That is what a review by somebody who does not love the scene is for. Not solved: on a slope
of more than eight metres, rain high above the lowest ground gets the light of the highest layer.

## Further reading

- John Amanatides and Andrew Woo, *A Fast Voxel Traversal Algorithm for Ray Tracing*,
  Eurographics 1987: the walk from square to square
- Kshitiz Garg and Shree Nayar, *Vision and Rain*, International Journal of Computer Vision, 2007:
  what a drop shows, and when a camera sees rain at all
- Sébastien Lagarde, *Water drop*, a series of articles from 2012 and 2013: rain in a
  game, with everything that is left out here
