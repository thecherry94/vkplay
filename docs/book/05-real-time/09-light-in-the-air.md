# Light in the air

## Why

Between the camera and the things in a picture there is air, and so far ours
is perfectly clear. The sun falls through the lattice above the dyer's yard
and draws a pattern on the floor, but of the light on its way down there is
nothing to be seen. In a dusty or misty yard one sees it as beams. Fog also
tells how far away things are, and it takes the hard edge off a night.

## The idea

Fog does two things to the light that comes from a wall to the camera. It
takes some of it away, more over a longer way. And it adds light of its own:
tiny drops all along the way are lit by the sun and by the sky, and send a
little of that towards us. Where the way crosses a sunbeam, the drops shine;
where it crosses shade, they do not. That is all a beam is.

The first part can be calculated exactly. The second would need a ray to the
sun from every point of the way. We take a single point per frame, chosen at
random, and let neighbours and earlier frames do the rest.

{{diagram: diagrams/fog-ray.svg}}

## The details

**How much is hidden.** Fog of a given **density** takes the same share of the
light on every metre. After a way through fog of density σ the light is dimmed
to exp(−σ · length). Our fog gets thinner with height, as mist over the ground
does: at the height y the density is σ · exp(−y / H). The sum of the density
along a straight line, the **optical depth**, still has a formula, so there is
no need to walk along the line in steps, as many programs do.

**Which point.** Light from a drop far back in the fog has to pass the drops
in front of it. So the near ones matter more. We choose the point with exactly
the probability with which its light gets through: draw a random share of what
the fog hides in total, and ask at what distance that share is reached. This
formula, too, can be turned round. Every point then counts the same, and the
mean over points is the light, without any weights.

**Which way the light goes on.** Drops send most light on almost in the
direction it had, and little back. The curve that says how much goes where is
the **phase function**; the usual one has a single number, from −0.9 (back) to
0.9 (ahead). At 0.6, our default, fog in front of the sun is 64 times as bright
as fog behind us. That is why beams show against the light.

**The light of the surroundings** comes from everywhere. One more ray goes in a
direction chosen by the phase function, or, for a quarter of the points, by
the brightness of the sky. Both chances together go into the division, as in
[Following light](../04-path-tracing/02-following-light.md), so a
photograph with a sun in it leaves no bright dots.

**White fog in white light must be invisible.** This decides a question that
sounds harmless: is the light on its way from the sun to the drop dimmed by the
fog, too? In reality yes, but what is taken away there is not lost. It is
scattered on and arrives from other sides. We scatter light only once, so
dimming it on the way in would simply lose it, and fog in even light would be
grey. We let it arrive undimmed: `sun_strength` is what reaches the scene,
fog or no fog. In light that is the same from all sides the result is then
exactly right, however thick the fog is.

**A quarter of the pixels.** Two rays for each pixel would be affordable but
not needed: light in fog changes slowly across the picture. What changes fast
is how much fog there is, at the edge of a pillar for example. So the two are
kept apart. For one pixel in four we store the light as if one saw nothing
but fog. How much of it is seen each pixel then calculates for itself, with
the exact formula. The edge of the pillar stays sharp although the light behind
it is coarse.

**Memory.** Light in fog belongs to no surface that could be followed from
frame to frame. We take the point in the middle of the light, with as much of
it coming from before as from behind, and look where it was in the previous
picture. From there the mean of up to 16 frames is taken over.

**Who may help whom?** The usual question is whether two pixels are equally far
away. Here it is better to ask whether they look through equally much fog. Two
walls at 200 and 300 metres in thick fog are both invisible, and their pixels
can share everything. A pillar at 3 metres and the wall behind it cannot. From
a third less fog on, nothing is shared. This rule serves the memory, the blur
and the way back to full size.

**Spread, not random.** The point on the line is not chosen by an ordinary
random number. A pattern makes neighbouring pixels choose places far apart, and
from frame to frame each moves on by the golden ratio. A few pixels and frames
together then cover the whole way evenly.

**The price.** Half a ray per pixel of the render size, and 12 bytes of memory.
GAP: the time on the GPU.

**What it leaves out.** Surfaces are lit as if the air were clear. Mirrors show
no fog, and lamps and neon signs do not light it. The reference path tracer
does not know it, so there is no exact picture of a whole scene to compare
with, only the exact answers below.

## In our code

{{code: src/base/shaders/fog_medium.slang#optical-depth}}

{{code: src/base/shaders/fog_medium.slang#phase}}

One point per pixel and frame, and the pattern that spreads the points:

{{code: src/base/shaders/fog.slang#scatter}}

{{code: src/base/shaders/fog.slang#steps}}

Then the memory and the way into the picture:

{{code: src/base/shaders/fog.slang#remember}}

{{code: src/base/shaders/fog.slang#apply}}

It is added before the upscaler, which then smooths it like everything else:

{{code: src/scenes/model/model_scene.cpp#fog}}

## Checking it

    vkplay --model assets/models/showcase/showcase.gltf --camera -4.3,1.6,-3.7,-125,-4
        --set renderer=2 --set sun_azimuth=62 --set sun_elevation=40 --set sun_size=0.53
        --set exposure=1.5 --set fog=0.06 --set fog_height=10

{{figure: figures/05-fog.png}}

`fog` is the density at height 0 as a share per metre, `fog_height` the height
over which it falls to 37 %, `fog_forward` the number of the phase function.
Without `fog` nothing is calculated.

**Against small steps.** `fog_on_cpu` runs the shaders on the CPU, in a world
that consists of one box, and calculates the same light in another way: with
1000 small steps along each line, in double precision.

| What | Result |
|------|--------|
| what is hidden: thin and thick fog, up, down and level, from 0.3 to 40 m | at most 0.001 off |
| white fog in white light, before white things | invisible within 0.0005 |
| the computed sky, open and below a roof | within 0.5 % and 1 % |
| beams beside the edge of a roof, mean of 256 frames | all pixels together within 0.0002 |
| the same, one frame, unfiltered | 0.063 off on average |
| the same with memory and blur, one ray to the sun per frame | 0.015 off |
| walking at 3 m/s and turning by 60° per second | 0.022 off |
| a still picture | changes by 0.2 % of its light per frame |
| a mean of 64 frames | keeps 100.00 % of the light |

The beams in this test have a brightness of up to 0.62. Its picture has only
64×36 pixels, so the blur is 15 to 30 times as wide there as in a real one;
most of the 0.015 is beams that are blurred, not noise.

The tests `fog_gpu_*` ask whether the GPU draws the same picture as the CPU,
whether fog that is switched off leaves a trace, and whether a cut is noticed.
GAP: they have not been run yet.

**Mistakes made on purpose**, each caught:

| `break=` | Mistake | How it shows |
|---|---|---|
| 130 | as dense at every height | up to 1.0 off |
| 131 | light turned back instead of ahead | bright in the wrong half of the sky |
| 132 | the memory stays at the same pixel | 0.057 instead of 0.022 off while walking |
| 133 | neighbours with other fog taken for equal | the pillar's edges are off by 0.11 instead of 0.008 |
| 134 | nothing throws a shadow | no beams |
| 135 | a cut is not noticed | the old place shines through |

## What went wrong

**A picture too small for its test.** Without any shadows the sun in fog has an
exact answer in every pixel, and the test found errors of 0.2 beside the sun.
The shader was right. A picture 64 pixels wide that shows 90 degrees has pixels
as wide as three full moons, and the blur mixed directions ten degrees apart,
over which the glow around the sun changes a lot. Seen through a window of 11
degrees, the error is 0.02.

**A mistake that left no trace.** The test for cuts turned the camera by 120
degrees and compared with a fresh start. With mistake 135, which ignores the
cut, the pictures were identical all the same: nothing of the old picture was
in view any more, so the memory rejected all of it by itself. A turn by 15
degrees shows the mistake. Every deliberate mistake has to be seen failing
once, or the test proves nothing.

**Light lost in storage.** The first version kept its mean in 16-bit numbers
without rounding. NVIDIA's GPUs cut off the digits that do not fit, a little
each time, and a mean is stored again in every frame. The first tests did not
see it, because their pictures rounded. With pictures that cut off as the GPU
does, a mean of 64 frames kept 99.47 % of the light. Rounded before it is
stored, it keeps all of it. The denoiser had the same mistake
([Denoising](05-denoising.md)).

**Three minutes for nothing.** The test took almost three minutes, and nearly
all of that went into starting threads: eight for every pass over a picture of
a few hundred pixels, tens of thousands of times. Without threads for small
pictures it takes nine seconds.

## Further reading

- Louis Henyey and Jesse Greenstein, *Diffuse radiation in the Galaxy*, 1941:
  the phase function, first made for dust between the stars
- Jan Novák and others, *Monte Carlo Methods for Volumetric Light Transport
  Simulation*, 2018: choosing points by the light that gets through, and
  everything we leave out
- Bartlomiej Wronski, *Volumetric Fog*, SIGGRAPH 2014: the other usual way,
  a coarse grid of cells in front of the camera
- Jorge Jimenez, *Next Generation Post Processing in Call of Duty: Advanced
  Warfare*, SIGGRAPH 2014: the pattern that spreads the points
