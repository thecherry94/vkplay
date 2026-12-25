# Rain

## Why

In heavy rain some 15 000 drops fall between the camera and what stands 12 metres away.
Each is thinner than a pixel and somewhere else in the next frame. Sent through the renderer as
things of the scene, they would be the worst that can happen to it: a
[denoiser](../05-real-time/05-denoising.md) lives from what it has seen before, and here nothing stays.
The walls behind the rain would start to [swim](../05-real-time/06-judging-moving-pictures.md#the-details).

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
mirrors bends. In the reference path tracer that is part of the surface. In real time the
puddle is rendered level, as if it did not rain, and the rings are drawn over the finished picture
like the drops. They need no rays for that: what a tilted piece of water mirrors is nearly always
in the picture already, a little further on in the same puddle.

{{diagram: diagrams/rain-walk.svg}}

## The details

**The map** holds the height of the highest surface over each square of 5 cm. A drop
is there if it is above that. The night lane has 573 × 685 squares, 1.5 MB, made in 34 ms
(3 MB and 0.1 to 0.2 s since it also serves [wet things](05-wet.md), and knows walls and rooms for them);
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
way: then the rows are upright again, and all of this stays true. (How a [gust](06-fire-and-sparks.md#the-details) comes
and goes, for rain, steam and sparks alike, is told later.)

**Thinner than a pixel.** A drop is 3 mm wide. At 60 degrees and 1080 rows that is
less than a pixel from 2.8 metres on. Such a drop hides as much of the pixel as it is wide: a
tenth of the width, a tenth of the strength. Drawn as wide as a pixel and with full strength
(mistake 202), distant rain would be a white curtain. A film
of rain also shows **motion blur**: while a picture is taken, a drop falls on. At 8 metres
per second our streaks of 22 cm are what a camera sees in 1/36 s.

**Light.** Drops near a sign must light up. As with [steam](03-steam.md), the light is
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

**Rings over a finished puddle.** A mirror image has a place of its own: as deep below the water as
the thing stands above it, whoever looks. Water that is tilted sees another thing than its
level neighbours. But the line from the camera to the image of that thing goes through the water, too, at
another place, and there the level picture shows it. So a pixel in a ring works out what it sees,
and fetches the light from that place.

{{diagram: diagrams/ring-shift.svg}}

For that it must know how far away the thing is. Our paths through [mirrors](../05-real-time/11-mirrors.md) know that for each
pixel, and so does the guide for [Ray Reconstruction](../05-real-time/07-ray-reconstruction.md). A pixel takes its own
distance as a first guess, goes to the place that follows from it, and takes the distance found there for
the second. More guesses gained next to nothing. As nobody smooths this picture any more, each pixel looks from four
points and takes the mean.

What is not in the level picture cannot be fetched: things above the edge of the picture, or behind
somebody who stands in front of the puddle. There the pixel goes half the way, and if that
does not end on the same water either, it stays level. In the lane's
puddle 6 % of the looks into rings find nothing. The denoiser's grain in the puddle is fetched along with the
light. And where nobody knows the distance, without mirrors or with the rasterizer, rings
are a matter of the surface as in the reference.

**Only where a ring is.** Most of a picture is dry, and most water is level at any moment. So a first small
pass looks at tiles of 8×8 pixels: is there water, and which drops around have a ring that touches it? It writes
the answer down, one bit for each drop. The two passes that do the work are dispatched
**indirectly**: the GPU itself has counted how many tiles there are to do, and reads the number from a buffer. At 1920×1080 a ring touches
12 % of the tiles down the lane, and 26 % in the puddle close by. There a pixel asks only the drops of its tile.

**Splashes.** The drop that makes a ring also breaks into seven droplets, on water as on stone, crates and umbrellas: on
whatever the map says is highest there. They fly up to 8 cm high and fall back within a quarter of a second, each on a parabola
of its own. They are found like the streaks. For each direction of the compass the small pass also notes which drops
have just landed close to it, at most ten, and a pixel looks only at those. Before a splash is noted, the depth of the picture is
asked whether there is still something: the map was made when the scene was loaded, and what has moved away
since catches no drops.

**What it leaves out.** What rain reaches is [wet](05-wet.md), but nothing gets wetter or dries. Water runs down
[glass](08-water-that-runs.md) and drips from edges, but does not run down walls, and drops make no splashes on what moves. Mirrors show no falling rain, and neither does the reference path tracer, which has only
the rings.

## In our code

The map from above:

{{code: src/base/rain_map.cpp#rain-map}}

The rows of drops that lie in one direction of the compass, and what a pixel sees of a drop:

{{code: src/base/shaders/rain.slang#rain-rows}}

{{code: src/base/shaders/rain.slang#streak}}

Splashes, found along the same directions:

{{code: src/base/shaders/rain.slang#splashes}}

Laying all of it over the picture, and the light that the drops get:

{{code: src/base/shaders/rain.slang#rain-mix}}

{{code: src/base/shaders/rain.slang#rain-light}}

Rings: the slope of the water at a point.

{{code: src/base/shaders/rain_rings.slang#rings}}

Over the finished picture: which tiles have a ring, where a tilted piece of water finds its light, and the four looks of a pixel:

{{code: src/base/shaders/rings_after.slang#rings-tiles}}

{{code: src/base/shaders/rings_after.slang#rings-shift}}

{{code: src/base/shaders/rings_after.slang#rings-look}}

The passes for that, the last two dispatched by the GPU itself:

{{code: src/base/rain.cpp#draw-rings}}

`--set rain=1` is heavy rain, less is less; there is a slider in the panel. `streaks=0` leaves
out what falls, `splashes=0` the splashes, `rings=0` the rings. `rings=2` makes them a matter of the surfaces in real time as well, as they
were at first. `time=3` holds the clock. The reference path tracer needs that to add up its picture: while
rings spread, it starts again in every frame, and says so in the log.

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
| every droplet of a splash, close to the ground | 0.0002 off on average, 0.003 at most |
| splashes on a stage that has been moved away since | none |

`rain_rings_on_cpu` compares the slope of the water with its own calculation: 0.0001 off
at most, also across the borders of the squares. In heavy rain 21 % of the water moves.

**On the GPU**, RTX 2000 Ada, 1920×1080 from 1280×720 with fog, steam, somebody who walks, and Ray
Reconstruction, in ms:

| | "rain" | "rain light" | whole frame |
|---|---|---|---|
| no rain | | | 15.48, 15.56 |
| every pixel walks | 0.875 | 0.067 | |
| one walk per direction | 0.235, 0.236 | 0.067 | 15.64, 15.68 |

The pass "rings", with Ray Reconstruction, two runs each:

| ms | down the lane | puddle close by, nearly all water |
|---|---|---|
| everything asked for every pixel | 0.40, 0.43 | |
| dry pixels leave, each drop asked once | 0.32, 0.33 | 0.65, 0.66 |
| only tiles that a ring touches | 0.17, 0.17 | 0.32, 0.32 |

(Today "rain light" also counts the walk for each direction. Neither waits for the other any more,
nor for the [paths](12-the-rest-of-the-frame.md).)

With all of this the whole frame took between 14.2 and 16.1 ms in the lane, depending on what else
the computer was doing at the time. Compare only what was measured in turns.

Splashes are part of the pass "rain". They add 0.12 ms down the lane (0.25 to 0.37) and 0.14 ms low over the large
puddle (0.21 to 0.35), a little more than the tenth of a millisecond we had set aside (`python tools/measure/wet.py splash_time`).

**Are the rings right?** The last picture of a film in which they spread, against the truth of the same
moment. The truth is the mean of 128 frames, each shifted by a part of a pixel, so that its edges are
smooth. Error in steps of 255:

| | no rings | part of the surface, our denoiser | over the finished picture |
|---|---|---|---|
| a pond in a test scene, whole picture | 8.8 | 4.8 | 3.4 |
| the lane's puddle, only pixels in rings | 35.8 | 29.3 | 21.2 |

A truth with one point per pixel is 20.1 off in the lane, so little is left to gain.

{{figure: figures/05-rings.png}}

    realtime_on_cpu assets/models/night_alley/night_alley.gltf 0.1,1.15,4.9,0,-22 --fov 20 --size 640x360
        --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0 --set exposure=1.5
        --set light_regions=1 --set rt_light_candidates=4 --set rain=1 --set streaks=0
    above:   --frames 24 --set rings=2
    middle:  --frames 128 --set rings=2 --set rt_sum=1 --set time=0.3833333
    below:   --frames 24 --set rings=1

`rain_rings_on_cpu` has a pond before an endless wall whose colours are a formula, so that it is known
exactly what each ring must show: 0.007 off where rings change the light by 0.178. An island
in that pond stays as it is, and no ring shows it. The same holds if the G-buffer is smaller than the picture, as
it is with an upscaler.

**Do they trail, are they calm?** Nothing in this pass remembers anything. A film with spreading rings ends
with the same picture as one with the clock held at its last moment (`rings_cpu_leave_no_trail`). On
the GPU, with [Ray Reconstruction](../05-real-time/07-ray-reconstruction.md), a quarter of a second after the rings have moved on,
in the puddle close by:

| | part of the surface | over the finished picture |
|---|---|---|
| old picture left | 47 % | 0.1 % |
| light comes late by, in frames | 6.6 | 0.1 |
| off by, in steps of 255 | 2.13 | 0.00 |

And swim, from two pairs of films in the lane at 1280×720:

| | no rings | part of the surface | over the finished picture |
|---|---|---|---|
| puddle | 0.11 | 0.68 | 0.37 |
| dry ground | 0.04 | 0.04 | 0.04 |
| walls | 0.05, 0.06 | 0.05, 0.06 | 0.05, 0.06 |

Only pixels of water differ with and without rings. In the puddle a ring fetches light from a place whose noise is
another one, so some unrest comes with it.

**Mistakes made on purpose**, each caught:

| `break=` | Mistake | How it shows |
|---|---|---|
| 200 | it rains through roofs | 0.018 instead of 0.0008 off |
| 201 | the rain stands still | 0.018 |
| 202 | a streak is as bright however thin it is | 0.36 |
| 203 | rain is seen through walls | 0.017 |
| 204 | rings do not spread | the slope is 0.029 instead of 0.0001 off |
| 205 | rings under a roof | 0.016 |
| 206 | rings in the surface are softened by neighbours who look elsewhere | error 3.9 instead of 2.2 |
| 207 | rings shift the picture the wrong way | 0.27 instead of 0.007 off |
| 208 | rings show what stands beside the puddle | the island is seen in them |
| 209 | a tile asks only the square it lies in, not how far rings reach | 10 747 pixels stay level where a ring should be |
| 217 | the droplets of a splash do not fall back | 0.047 instead of 0.0002 off |
| 218 | splashes on what is not there any more | 111 pixels where none should be |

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

**Rings in the wrong place.** At first rings were part of the surface everywhere, since there they are
simply right. But in real time a surface is what the denoiser recognises its past by, and a ring
has no past: it is somewhere else in every frame, so either its old picture trails behind or its
new one has nothing to be cleaned with. With Ray Reconstruction half of the old
picture was left after a quarter of a second, with our own denoiser distant rings vanished.

**Rings of dots.** With our denoiser those first rings fell apart into specks, and we suspected its memory.
It was the step after that. Water is not a perfect [mirror](../05-real-time/11-mirrors.md), so each pixel asks 16
neighbours what they see. That is right if they look the same way, which on level
water they do. In a ring every neighbour looks somewhere else. There a pixel now shows only what
it sees itself, if rings are part of the surface: in a magnified puddle 25.5 off instead of 32.2, where level water
had 18.8. The first attempt told rings by the tilt of the normal, and lost
the softness of all other water: puddles have small ripples in their normal map, too. The second
asks the rain.

**Forty-eight questions for one pixel.** The first version of the rings over the picture read everything there
is to know about the surface of every pixel, twice, though most of a picture is dry. And for each of the four looks in
a pixel of water it asked the twelve drops around anew. Now one image says at once that a pixel is not smooth, and the
twelve drops are asked once, for four looks side by side.

**Two grids.** With an upscaler the picture has more pixels than the G-buffer. A ring asked the G-buffer whether
there is water at the place it had found, and then fetched the light from the nearest pixel of the picture. At
1280×720 to 1920×1080 the middle of that pixel can lie on dry ground already. In the test's pond 70 pixels
of rings showed the bright island. The test on the CPU had not seen it, because there both grids were the same.
Now the question is asked at the middle of the pixel from which the light comes.

**Noise that hid.** To [measure noise](../05-real-time/06-judging-moving-pictures.md#the-details) we calculate a film twice with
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

**The yardstick moved.** With the rings switched on, four tests failed that have nothing to do with
rain, all of them views of still water. The puddles were drawn as before. But the CPU tool
now drew the scene again for its "truth", because the rings are missing in the first drawing, and it did so with
the settings of a sum over many frames, which look at another point of every pixel each time. So the truth lay
up to half a pixel beside the picture: an error of 13 instead of under 10 at the rim of a pool, and nothing
wrong with the pool. If many tests fail at once and all of them share a yardstick, look
at the yardstick first.

**It never rained on the other GPU.** All 1451 tests were green, and on the laptop's second GPU, Intel's, the
program crashed at every start, rain or no rain. All pipelines are made at the start, and Intel's
compiler could not digest one of them: a shader that kept a pointer to the first row of its
direction and counted on from there. Asking for `rows[first + i]` instead is the same arithmetic, and runs. We
do not know the exact rule, since other shaders count with pointers and are fine. So the guard is
not a rule but a try: `gpu_every` starts every GPU of the machine and lets it rain. Green tests say
something about the machine that they ran on, and about no other.

## Try it yourself

**1. What is wrong with this rain?** Make this picture, and a right one without `break`. Compare the rain close by with that at the end of the lane.

    vkplay --model assets/models/night_alley/night_alley.gltf \
        --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0 \
        --camera 0.1,1.15,4.9,0,-4 --size 640x360 --frames 30 --set exposure=1.5 \
        --set renderer=2 --set upscaler=3 --set quality=1 --set rain=1 --set time=3 \
        --set break=202 --screenshot x.png

**2. A tenth of the drops.** Three passes have to do with rain: `rain light`, `rain` and `rings`. Which of them get faster if it rains only a little, and will it be ten times? Measure heavy rain, and then with `rain=0.1`:

    vkplay --model assets/models/night_alley/night_alley.gltf \
        --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0 \
        --camera 0.1,1.15,4.9,0,-4 --size 1920x1080 --frames 200 \
        --set renderer=2 --set upscaler=3 --set quality=1 --set rain=1 --benchmark x.json

**3. How much of a puddle moves?** Three drops per second fall into each square of 42 cm. A ring lives for 0.8 s, grows by 22 cm per second, and is a band 6.4 cm wide.
Work out how much of the water lies inside a ring at any moment. The test `rain_rings_on_cpu` counts it (`ctest -V` shows what a test prints). Do you agree with it?

### Answers

**1.** Far drops are as strong as near ones. Each is drawn at least as wide as a pixel, and with this mistake it does not get fainter for that. At 360 rows a drop of 3 mm is thinner
than a pixel from less than a metre on, so nearly all of them are drawn too strong, and a white curtain hangs before the end of the lane.

**2.** On an RTX 3080 `rain` goes from 0.15 ms to 0.06 and `rings` from 0.11 to 0.06: whoever has no drop still has to ask. `rain light` stays where it was, between 0.13 and 0.17, for it
lights cells of air and not drops.

**3.** 3 / 0.42² = 17 drops fall on a square metre each second, and each covers 2π · 0.22 · 0.8² / 2 · 0.064 = 0.028 m² · s. That makes 0.48 rings over every point, and with chance,
$1 - e^{-0.48}$ = 38 % of the water in at least one. The test says 21 %. It only counts water that is tilted by more than 1 in 100, and a wave is level at its crests, and weak when it is old.

## Further reading

- John Amanatides and Andrew Woo, *A Fast Voxel Traversal Algorithm for Ray Tracing*,
  Eurographics 1987: the walk from square to square
- Kshitiz Garg and Shree Nayar, *Vision and Rain*, International Journal of Computer Vision, 2007:
  what a drop shows, and when a camera sees rain at all
- Sébastien Lagarde, *Water drop*, a series of articles from 2012 and 2013: rain in a
  game, with everything that is left out here
