# Water one looks into

## Why

In the middle of the dyer's court there is a pool, and for a long time it was a black slab that mirrored. That is what a puddle
looks like at a flat angle. But whoever stands before a pool looks into it. One sees its ground, nearer than it is, green with depth, and
trembling. And when the sun shines, a net of light runs over the ground.

{{figure: figures/05-pool-sun.png}}

    vkplay --model assets/models/showcase/showcase_leaves.gltf --camera 0.95,1.40,2.75,2,-40 --size 960x540
        --set sun_azimuth=62 --set sun_elevation=60 --set sun_size=0.53 --set exposure=1.5 --set bloom=0.05
        --set renderer=2 --set upscaler=3 --set quality=1 --set time=6 --set time=-1@1 --frames 60

The first trial was made with the [reference](../04-path-tracing/02-following-light.md): a real pool dug into the model, with tiles and half a metre of
water. After one look at it beside the old slab there was nothing left to decide.

## The idea

Light goes slower in water than in air, by a factor of 1.333, the **index of refraction**. So it changes its direction where it enters: it is
**refracted**. That one fact makes everything that one recognises as water:

- What is below looks nearer than it is, and every wave shifts it a little.
- The surface mirrors what comes flat and lets through what comes steep, as [every smooth thing](08-glass.md) does.
- The water takes light away on the way, the red first. Twice the way takes the same share twice.
- Each wave is a lens for the sun. Below its back the light is gathered, below its trough it is thin. That is the net on the ground. Such a pattern
  of light, thrown by something that bends or mirrors it, is called a **caustic**.

{{diagram: diagrams/pool-light.svg}}

For a path tracer the first three are easy: at the surface chance decides whether a path is thrown back or goes on in its new direction. The
fourth is the hard one. To find the sun from the ground of a pool, a path has to leave the water in just the
direction of the sun, bent by a wave that nobody has asked. The sun is half a degree wide. One path in fifty thousand finds it.

So it is done the other way round. We follow the sun's light down through the waves, once in every frame, and
draw where it lands.

## The details

**The net of light.** Think of a fine net laid on the water. Each of its triangles gets as much light as it is large. Its corners are
sent down along the bent rays, and on the ground the triangle is larger or smaller than it was. *Its brightness is its area above
divided by its area below.* Where triangles land on each other, their light adds up. Nothing is lost that way and
nothing invented. (Evan Wallace showed this in a browser in 2011.) The net has 320 x 176 cells and is drawn into a picture of 512 x 288 texels,
4.5 mm each. The sun's own width blurs the net by 3.5 mm, so a finer picture would show nothing more.

{{figure: figures/05-pool-focus.png}}

**One picture for ground and walls.** The picture is not asked "how bright is this spot of the ground?" but "how much light has come in at this
spot of the surface?", where still water would have let it in. From any place under water one gets there by going back along the
sun's bent direction. So the walls ask the same picture. On its way down light is only half gathered half way down, and that is how it is mixed.

{{code: src/base/shaders/water.slang#sun-in-water}}

**Shadows bend as well.** Whether something stands in the sun is asked with a ray that begins at the surface. Which spot of the surface? Where the light has
really come in. The net knows that: beside the light it draws how far the triangle has been shifted. So
the edge of the roof's shadow trembles on the ground as the waves go over it.

**Waves.** A stream falls into the pool, and rings run away from there. A ring of a certain length has its own speed: long waves are pulled flat by
gravity, short ones by the tension of the surface, and between the two is a slowest one, 1.7 cm long, at 23 cm per second. We take twelve
lengths from 16 cm to 1.3 cm. Short ones die after a few hands' breadths.

At the wall a ring comes back. To know what it looks like then, one can pretend that behind the wall there is another pool, mirrored, with
a stream of its own. For walls at right angles that is exact, and it costs four more places from which rings come. We take 0.7 of them, since stone
swallows some.

{{code: src/base/water.cpp#wave-speed}}

{{code: src/base/shaders/water.slang#rings}}

No wave is remembered from frame to frame. Where it is follows from the clock alone, as with
[rain](04-rain.md). So a film can be stopped and repeated, and two frames in flight cannot disagree.

**What floats.** Petals and leaves lie on the surface. The program knows the same waves as the shader, asks how high the water stands below each, and
lifts and tilts it. Of waves shorter than the petal it feels little, because it lies across them.

**Foam.** The stream takes air along, and where it falls in, the bubbles come up again: a closed white patch, which drifts outwards, is torn into strands there, and vanishes. A strand
is a line on a map. Take a noise, a landscape of soft hills, and draw the line where it has its middle height. Bend the landscape with a second noise, and the line
curls. In the middle of the patch nearly all is white, further out only what is close to the line. The pattern grows from the middle. Three of them, each a third of its life behind
the other, fade in and out in turns. The same place boils: five short waves
without any order lean the surface there. The stream itself trembles, too. A bit of water keeps the dent that it got at the spout, so the
time it has been falling tells which dent it has.

**Which picture gets the path.** Two pictures meet in each pixel, the ground and what the surface mirrors, and where there is foam a third. For each the program finds the
surface, its colour, its glow and the sky without any chance. The ground and the foam always get their sun. But only one of them gets a
[path](../05-real-time/04-real-time-paths.md) for all other light, as likely as its light will count.

**What Ray Reconstruction is told.** The network must know where each thing was a frame ago. The ground of a pool does not move on the screen
as if it stood where it is, nor as if it lay on the surface. It has to be worked out: through which point of the water did one see this
tile, a step further back? That is one equation for one number,

    x / √(x² + h²) = n · (r - x) / √((r - x)² + d²)

with the height h of the eye above the water, the depth d of the tile, r, how far away it is along the water, and x, how far away the line of sight enters. Newton's method solves it in
four steps. Waves are left out: they make things tremble on the spot, and there is no movement in that to follow. Where more than half of the light is
mirrored, the pixel gets the place and the way of [the mirror image](../05-real-time/11-mirrors.md) instead.

{{code: src/base/shaders/guides_clear.slang#enters-water}}

**What is simplified.** Light from lamps and from the sky is taken to come straight down through still water, only weakened. In real time
nothing is assumed to stand in the water. The water throws no net of light *up* at the walls, though real pools do.

## In our code

A corner of the net, sent down to the ground:

{{code: src/base/shaders/water_light.slang#carried}}

What the GPU gets of the water in each frame, and how a petal lies on it:

{{code: src/base/water.cpp#water-at}}

{{code: src/base/water.cpp#afloat}}

The foam:

{{code: src/base/shaders/water.slang#foam}}

The pass for all pixels that show water or solid glass, and the light that is left to chance there:

{{code: src/base/shaders/clear_paths.slang#trace-clear}}

{{code: src/base/shaders/clear_paths.slang#rest-of-light}}

What Ray Reconstruction is told of them:

{{code: src/base/shaders/guides_clear.slang#guides-clear}}

Where the pool is and what falls into it stands in a small file beside the model:

{{file: assets/models/showcase/water.txt}}

## Checking it

**On paper.** `clear.gltf` has a pool 200 m wide and 40 cm deep in white light and in a wide sun. How bright its ground is can be written as a
sum over angles, with the light that the surface throws back from below. The
[reference](../04-path-tracing/03-proving-it-right.md) finds it to 0.2 % (`reference_exact_clear_pool_lambert`, `reference_exact_clear_sun_lambert`).

**The net against single rays.** `water_on_cpu` sends 1.5 million single rays through the waves, bent by other formulas, and counts where they land. The net
puts the light in the same places, and its mean is 1.0008.

**End to end.** `pool_gpu_pattern_*`: with `sun_by_chance=1` nobody helps, and paths find a sun four degrees wide by luck, 65536 for each pixel.
The picture with the net differs from it by 3.7 steps of 255, most of that the noise of chance, and its mean light by 0.06 %.

**Real time against the reference**, 768 paths per pixel, in the court: the pool as a whole is within 2 %, its sunny ground 3 % and the
shaded one 8 to 16 % too dark, because paths under water are shorter by one surface.

| N | Mistake | Noticed by |
|---|---|---|
| 504 | rings vanish at the walls | `water_on_cpu_504` |
| 505 | light is not gathered | `water_on_cpu_505`, `pool_gpu_pattern_505` |
| 506 | the sun is not bent on its way in | `water_on_cpu_506`, `pool_cpu_mean_506` |
| 507 | nor weakened | `water_on_cpu_507`, `pool_cpu_mean_507` |
| 508 | nothing throws a shadow into the water | `pool_cpu_mean_508` |
| 510 | the light of the chosen picture is not weighted for the other | `pool_cpu_low_510` |
| 511 | the ground moves as the surface does | `pool_gpu_walk_511` |
| 512 | or as if it were seen through air | `pool_gpu_walk_512` |
| 513 | petals are a third of a second behind the waves | `water_on_cpu_513` |
| 514 | shadows have the edges of still water | `water_on_cpu_514` |
| 515 | which program lights a pixel is asked for its place | `pool_gpu_owner_515` |
| 516 | patterns of foam come and go at once | `water_on_cpu_516` |

**What it costs**, RTX 3080, Ray Reconstruction, 1920x1080, in ms more than the same court with the black slab:

| view | quality 3 | quality 1 |
|---|---|---|
| the pool fills a third of the picture | 0.43 to 0.46 | 0.68 |
| from the kerb, with a bottle and a glass before it | 0.32 to 0.35 | 0.64 |
| the pool is out of view | 0.02 | 0.03 |

That is the court in which nothing else moves. As `show court` has it, with leaves that fall, a fire, and petals that float, the first line becomes 0.55 and 0.85.

{{figure: figures/05-pool-dusk.png}}

    vkplay --model assets/models/showcase/showcase_leaves.gltf --camera 0.7,1.65,4.0,4,-22 --size 960x540
        --set time_of_day=18.6 --set day_speed=0 --set clouds=0.35 --set exposure=0.8 --set auto_exposure=1
        --set exposure_strength=0.5 --set particles=1 --set renderer=2 --set upscaler=3 --set quality=1
        --set time=6 --set time=-1@1 --frames 60

## What went wrong

**The reference was wrong, and real time was right.** The sunny ground was 27 to 34 % brighter in real time than in the reference. One looks for such a fault in
the fast version. It was in the slow one. The ray that asks whether the sun is free began exactly at the water's surface, and that surface is itself a thing
that rays meet. Every fourth ray stopped where it had begun. Now it looks for solid things only, and begins half a centimetre
lower, because petals sink into the troughs.

**Four times too dear.** The first version cost 1.5 ms with the pool in a third of the picture. It lit both pictures in every pixel, and
the program held three copies of all the path code. What helped, in ms:

| | whole frame, more than the slab |
|---|---|
| as first written | 1.52 |
| only one picture gets sun ray and path, one copy of the code | 0.59 |
| no ray to ask whether a wall of the pool is nearer than the surface: its four walls are known | 0.56 |
| paths under water shorter by one surface | 0.51 |
| lamps first and the path last, so that nothing of the surface is remembered under way | 0.42 |
| a program for the pool alone, another for bottles (by then the scene had some) | 0.44 instead of 0.54 |

What did not: following only half of the paths where the sun shines, 0.02 ms, since 32 threads wait for the longest anyway. And sending this
pass off *before* the paths instead of after them, which made the lane 0.35 to 0.5 ms slower: the short pass held up the long one.

**Six times the same corner.** The net took 0.15 ms at first. Each of its corners belongs to six triangles, and the sum over all waves was
worked out anew for each corner of each. Now a small compute pass does it once: 0.035 ms.

**Pixels of nobody.** Those two programs each asked for a pixel's place: is it in the pool, or not? The second runs only where bottles may be. But in the joints
between the tiles the water reaches 5 mm further than the walls, and there one can see it. 39 pixels along the rim were in the water for the eye, not in the pool for the first program, and out of sight
for the second. Nobody lit them, and they showed what the memory had held before. No picture gave it away, and all tests passed. It came out when the mean light of the pool was
worked out once more for this chapter and was -37 in blue. Now the pixel is known by the number of its material. And in the mode that adds up frames for tests, the images start at
-10000, so that what nobody writes is seen at once.

**One sample instead of a thousand.** The reference adds up pictures of the same moment. Since the waves run, no two frames of the court are the same moment, and it rightly starts anew in each. So
three old tests held real time against a "reference" of a single sample, and the films' truths would have been made like that as well. For rain the program had said so all along; for water it had been forgotten. Now it says so, tests
hold the clock with `time=`, and the truth of a film's frame *i* is that of *i*/60 s. Checked: frame 40 is 5.2 steps of 255 from the truth of its own moment, and 7.0 and 7.1 from those one frame before and after.

**A race that was none.** The validation layers said that this pass reads an image that the paths had just written. They had not. The layers judge by
*file*, not by entry point, and somewhere else in the paths' file there is a line that writes to it. Telling them so took one line that never runs. On the processor it did run,
and turned all glass black. Three tests with deliberate mistakes had passed meanwhile, because a picture that is wrong anyway is wrong with a mistake, too.
Only the one without a mistake failed.

**The compiler gave up.** Slang 2026.23 ended with an internal error when the pool's data, a struct with arrays, was copied out of memory inside the
loop of a path. Handing on the address instead works, and reads less.

**Salt.** Chance decided whether a pixel shows foam or water. In the reference that is right, for it takes the mean of hundreds of tries. In real time each pixel has one, and Ray Reconstruction kept what it
got: the foam looked like scattered salt, in the third version still. Now foam is a third picture beside the ground and the mirror image. Each pixel gets as much of it as is white
there, and always with its sun. It costs nothing that could be measured. The pattern, too, was finer than a pixel. A test now walks through 150 frames: nothing may change by more than a
fifth from one to the next, nor by half within a millimetre (`water_on_cpu`).

**A shadow cut with a knife.** The new foam was half in the shade, and the edge was a straight, hard line. In the reference it was soft. Foam had been given the middle of the sun only. It gets any
point of the sun now, as all that is seen directly.

## Try it yourself

**1. Something is gone.** One thing that one recognises as water is missing here. Which? And which thing that the waves do is still there?

    vkplay --model assets/models/showcase/showcase_leaves.gltf --camera 0.95,1.40,2.75,2,-40 --size 640x360 \
        --set sun_azimuth=62 --set sun_elevation=60 --set sun_size=0.53 --set exposure=1.5 \
        --set renderer=2 --set upscaler=3 --set quality=1 --set time=6 --set time=-1@1 \
        --frames 60 --set break=505 --screenshot x.png

**2. The sun of a fish.** For a surface that is seen from straight above, or lit from there, water changes nothing but the distance. But light that comes flat over the water is bent the most: sin(outside) = 1.333 · sin(inside), both measured from the vertical. How high above the horizon does a fish see the sun when it sets?

### Answers

**1.** The net of light on the ground: mistake 505, light is not gathered. The lines between the tiles still sway, since each wave bends the *view* as well. The two are often taken for one thing. One happens on the way of the light down, the other on the way of the picture up.

**2.** sin(inside) = 1 / 1.333 gives 48.6 degrees from the vertical, so the sun stands at 41 degrees and gets no lower. For the same reason the shadows under water are always short: that of the beam over this pool falls more steeply below the surface than above it.

## Further reading

- Evan Wallace, "Rendering Realtime Caustics in WebGL", 2016: the net of light, in one page
- Adam Marrs, Peter Shirley and Ingo Wald (editors), *Ray Tracing Gems II*, 2021, chapter 30: the same with rays, for scenes where the light may land anywhere
- Matt Pharr, Wenzel Jakob and Greg Humphreys, *Physically Based Rendering*, 4th edition 2023, chapter 9: light that passes from one substance into another
- NVIDIA, *DLSS-RR Integration Guide*, sections 3.4.1 and 3.4.3: what Ray Reconstruction wants to know about water
- Horace Lamb, *Hydrodynamics*, 1932, chapter 9: why short and long waves are faster than those between
