# Following light

## Why

The renderer so far knows two kinds of light: the sun, which shadows block,
and the sky, which nothing blocks. A closed room glows blue. Light also
never travels from one surface to the next, so a red wall leaves no trace on
the white floor beside it.

Getting this right quickly is hard, and the shortcuts used for it are easy
to get wrong. So first comes a renderer that takes no shortcuts. It is far
too slow for a game. Its pictures are what the fast ones are compared with.

## The idea

What the eye sees at a point is what the point sends out: its own glow,
plus the light that arrives there and is reflected towards the eye. The
light that arrives was sent out by some other point, for which the same
holds. This is the **rendering equation** (Kajiya, 1986):

    light out(point, v) = glow + sum over all directions l of
                          light in(point, l) · brdf(v, l) · cosine(l)

with v the direction to the eye, the [BRDF](../02-real-scenes/02-physically-based-materials.md) of
the material, and the cosine of the angle at which the light arrives. The sum has infinitely many terms, and each contains another such sum.

**Monte Carlo** makes it computable. To find the mean of something, look at
a few random cases. Follow one random path from the camera: at every surface
choose one direction by chance and go on. One path says little, but the mean
of many comes ever closer to the true sum. What is left of the error is
noise, and it falls with the square root of the number of paths: four times
the work for half the noise.

{{figure: figures/04-noise.png}}

From one strip to the next the work is four times as much. The sun on the white
ball is calm early, because it is found on purpose. The back wall takes longest:
only light from other walls gets there.

    build/release/vkplay.exe --model assets/models/path_scene.gltf --camera 0,1.5,3.5,0,0 --size 960x540 --set renderer=1 --set bounces=16 --set exposure=-1 --set samples=16 --screenshot shot.png

**Importance sampling** chooses cases that matter more often, and counts
each for less in return: value / probability. The mean stays the same, the
noise shrinks. If the probability were exactly proportional to the value,
there would be no noise at all.

There are infinitely many directions, so a single one has no probability of its
own. What is meant is always the probability per [solid
angle](01-light-from-everywhere.md#the-details), its **density**, which the
listings call `pdf`.

## The details

**Choosing a bounce.** The material decides. With a certain probability the
path follows the mirrored part of the BRDF, otherwise the scattered part, in
the proportion in which each is expected to send light to the viewer.

- *Mirrored:* pick a microfacet and reflect off it. Not any facet, but one
  the viewer can see, each as likely as its visible area (Heitz, 2018). The
  probability of the direction is then G₁ D / (4 n·v), with D from
  [Physically based materials](../02-real-scenes/02-physically-based-materials.md#the-details) and G₁ the share of
  facets that v can see, and the weight of the
  path is simply how much of the reflected light gets out. Picking by D
  alone gives weights without limit at grazing angles.
- *Scattered:* directions spread by the cosine: a point chosen evenly on a
  disc, lifted onto the hemisphere.

The probability of a direction is that of *both* ways of finding it
together, whichever was used. The weight, brdf · cosine / probability, then
stays small. Over 77 760 deliberately nasty inputs (viewers level with the
surface, roughness 0, random numbers of exactly 0 and just below 1) the
largest was 3.0.

**Looking for light.** A path that only wanders finds the sky by accident
and a sun of one single direction never. So from every surface two more
rays go out:

- one to the sun. No bounce ever meets it, so this ray brings all its light;
- one to a point of the surroundings, [bright points more
  often](01-light-from-everywhere.md).

Lamps and other things that glow are left to chance here. [Choosing
lamps](../05-real-time/08-choosing-lamps.md) changes that later, and the listings
below show the code of today, with lamps.

**Two ways to find the same light.** The sky is now found by aiming at it
and by bouncing into it. Counting both would double it. Which one is better
depends: aiming fails for a mirror, which cares about one direction only;
bouncing fails for a matt wall under a small bright window. **Multiple
importance sampling** (Veach, 1997) uses both and gives each find a weight,

    w = p² / (p² + q²)

with p the probability of the way that found the direction and q that of the
other way. The two weights add up to 1, so nothing is counted twice, and
each way is trusted where it is good:

{{diagram: diagrams/two-ways.svg}}

Two surfaces under the same sky, looked at from 45° on the left. The sky is evenly bright but for
a small window at 10°, which is a hundred times as bright. Above is how likely each way finds
a direction; from one line to the next it is ten times as much. On the matt wall the window is
left to aiming, and most of the rest to bouncing. The metal
mirrors to 45°. There bouncing counts for everything, and everywhere else, the window
included, aiming does.

The last surface needs care. The sky it
aims at counts only with its weight, so the other way, bouncing into the sky,
has to be tried there as well. One more ray is therefore sent beyond the
last surface. Whatever it finds scatters no more light, but sends its own if
it is the sky or something that glows.

**Ending a path.** At most 16 surfaces, and 8 unless `--set bounces=N` says otherwise. From the fourth on, **Russian
roulette**: a path that still carries a share s of the light goes on with
probability s and is multiplied by 1/s if it does. Weak paths mostly stop,
and the mean does not change.

**What a bounce sees.** The camera looks through the backs of one-sided
surfaces, as the rasterizer does. Light does not: a sheet blocks it from
both sides, as for shadows, and scatters it on the side it comes from.
Textures are read at full resolution. The rasterizer averages a texture over
a pixel and then lights it; here each of the many paths through a pixel lights
its own point, and the light is averaged, which is the right order.

**A shading normal is a lie.** A normal map tilts the normal, not the
surface. Some directions above the tilted normal lead into the triangle.
Such paths end. Normals tilted by 37 degrees therefore return up to about
10 % too little light. (One that would send even the exact mirror direction there is [turned
up](../02-real-scenes/03-normal-maps-and-occlusion.md#the-details) first.)

**Rounding.** The sum is kept in 32-bit floats with the number of samples
beside it. A single NaN would stay in it for ever, so each sample is
checked by its bits, left out if broken, and counted. A limit on the light
of one path would remove bright dots; it exists and is off, because
it darkens the picture and a reference must not lie.

**Not too much at once.** Windows resets the graphics driver when the GPU is
busy for about two seconds without a pause. One place in the code limits the work whatever the
settings say: at most 1 million path segments per dispatch and 100 million
rays per frame. At 1920 × 1080 with 8 bounces a frame takes one sample per
pixel, at most 52 million rays in 20 bands. (That is without lamps, which need
rays of their own.) At 3840 × 2160 a sample is
spread over more than two frames. (Where every frame has to be a picture of its own, as for [Ray
Reconstruction](../05-real-time/07-ray-reconstruction.md), it cannot be spread, and the limit is 240 million.)

## In our code

How much is traced at a time:

{{code: src/base/pathtracer.h#plan}}

{{code: src/base/pathtracer.cpp#bands}}

Random numbers, repeatable for each pixel and sample:

{{code: src/base/shaders/random.slang#random}}

Choosing a direction by the material:

{{code: src/base/shaders/pbr_sample.slang#visible-normals}}

{{code: src/base/shaders/pbr_sample.slang#choose-lobe}}

{{code: src/base/shaders/pbr_sample.slang#brdf-sample}}

The path, with the light collected on the way:

{{code: src/base/shaders/pathtrace.slang#path}}

{{code: src/base/shaders/pathtrace.slang#sun}}

{{code: src/base/shaders/pathtrace.slang#surroundings}}

{{code: src/base/shaders/pathtrace.slang#power-heuristic}}

Adding up, and showing the mean:

{{code: src/base/shaders/pathtrace.slang#accumulate}}

{{code: src/base/pathtracer.cpp#draw}}

To look at it:

    build/release/vkplay.exe --model assets/models/path_scene.gltf --camera 0,1.5,3.5,0,0 --set renderer=1 --set samples=256 --set exposure=-1 --screenshot C:/path/room.png

## Checking it

**The shader runs on the CPU too.** The compiler that makes GPU code from
our shaders can also write C++. `path_on_cpu` is the path tracer's own
shader compiled that way; only following a ray, reading a texture and
looking up the surroundings are replaced by plain code. Mistakes in the maths show without a GPU,
and later a difference between the two pictures points at the hardware side.

**Choosing directions** (`pbr_sample_on_cpu`, `gpu_pbr_sample`). For 27
surfaces 16 384 directions each are sorted into 128 cells of the hemisphere
and compared with the probability added up over each cell. On the CPU:

| What | Result |
|------|--------|
| counts against probability (chi squared) | at most 2.3 standard deviations off |
| probability added up | at most 0.9988 |
| mean weight against the integral of brdf · cosine | at most 1.4 standard errors off |
| furnace by sampling against furnace by integration | at most 1.8 standard errors off |
| random numbers, single and in pairs | at most 1.6 standard deviations from even |

The test was tested with five broken versions of the sampling code: probability 10 % too low,
uneven disc, forgotten π, forgotten cosine, unstretched normals. All five
were refused.

**The furnace.** `--set furnace=1` turns every surface into white metal and
the surroundings into even light. Everything must vanish. In blocks of 16 × 16
pixels 0.948 to 1.002 of the light comes back; below 0.97 are 4 blocks of 60, where
normal maps are and where spheres stand on the ground. This one picture
checks the weights of all bounces and lights at once.

**Mistakes made on purpose** (`--set break=N`), at 160 × 96 pixels and 64
samples on the CPU:

| N | Mistake | Test | Seen as |
|---|---------|------|---------|
| 20 | cosine missing | furnace | blocks up to 1.99 |
| 21 | wrong probability | furnace | blocks up to 1.85 |
| 22 | both ways to the sky counted fully | furnace | blocks up to 1.93 |
| 23 | roulette without 1/s | room | 19 of 180 blocks off |
| 25 | bounces lose their colour | room | 108 of 180 blocks off |
| 24 | sun counted twice | against the rasterizer | 10 % of the pixels |
| 26 | no offset from the surface | against the rasterizer | 15 % of the pixels |

The last two rows were tried on the CPU against the unbroken path tracer in
the rasterizer's place. The room is `path_scene`: bright walls, open at one side, because
the roulette starts late and only a room keeps light long enough.
Two right pictures of it with different random numbers have 0 blocks off.

**Noise.** Four times the samples reduced it by a factor of 1.89; 2 is
expected.

**Against the rasterizer.** With one bounce and no sky the path tracer must
show what the G-buffer renderer shows with its shadows.

{{figure: figures/04-room-on-cpu.png}}

The room with 256 samples, by the CPU (31 s in a release build). The red and
green on the white walls beside the coloured ones is light that has bounced:

    build/release/path_on_cpu.exe assets/models/path_scene.gltf 0,1.5,3.5,0,0 docs/book/figures/04-room-on-cpu.png --size 480x270 --set samples=256 --set bounces=16 --set exposure=-1

**On the GPU.** The same room with 2048 samples:

{{figure: figures/04-room.png}}

    build/release/vkplay.exe --model assets/models/path_scene.gltf --camera 0,1.5,3.5,0,0 --size 960x540 --set renderer=1 --set samples=2048 --set bounces=16 --set exposure=-1 --screenshot docs/book/figures/04-room.png

| Check | Result on the RTX 2000 Ada |
|-------|----------------------------|
| Furnace: blocks return | 0.946 to 1.005 of the light |
| Noise with 4 times the samples | 1.87 times smaller, expected 2 |
| Against the CPU, room and objects | no block of 180 off by more than 1.4 standard errors |
| One bounce, no sky, against the rasterizer | 10, 6, 0 and 0 pixels of 57 600 differ, at outlines |
| The seven deliberate mistakes | all caught |
| Sponza, 64 samples, the Intel GPU against this one | means of 8 × 8 pixels at most 1 step of 255 apart |

**What it costs.** One sample per pixel in Sponza, up to 8 bounces:

| GPU | 640 × 360 | 1920 × 1080 |
|-----|-----------|-------------|
| RTX 2000 Ada | 2.6 ms | 24 ms |
| Intel Arc Pro | 54 ms | not measured |

A still of Sponza at 960 × 540 with 1024 samples takes 8 seconds. This is where
[Faster paths](../05-real-time/03-faster-paths.md) begins.

## What went wrong

**A struct the GPU may not read.** The surroundings are described by three
addresses and two vectors of four numbers. Behind an address the shader
compiler packs members without gaps, so the first vector starts 24 bytes
in, and within the frame's data it came to lie at byte 200. Vulkan wants
such a vector not to cross a multiple of 16. The shader compiled without a
word; `spirv-val` refused it. One more address in front moves everything
into place.

**A ridge that no polynomial followed.** The first polynomial for the light
lost between facets was off by 0.11, no matter how many terms it had. The
lost share has a sharp ridge where the viewing angle is about as small as the
surface is smooth, and it moves with the roughness. Fitted in the variable
cosine / (cosine + roughness²), in which the ridge stands still, the same
number of terms is right to 0.011.

**A furnace brighter than its light.** The first furnace picture returned
1.006 everywhere, even from the empty sky. The light was 0.5, which an
8-bit picture stores as 188 and which reads back as 0.503. The test now uses
the value that belongs to 188.

**Lamps that lit nothing.** For a while the ray beyond the last surface asked
only whether the sky was there. Lamps were found by bouncing alone, so each one
lost the light of the last bounce. Inside a glowing sphere, with one bounce,
33 % of the red, 23 % of the green and 41 % of the blue were missing. With the
usual 8 bounces it was 1.36 % of the blue, and with the 16 that the tests took
0.05 %, too little to be refused. The independent tracer had it right. But the
one scene made for counting bounces, `corner2`, has no lamp in it. Now
`sphere1` and `squares2` do.

**Rays that gave up in silence.** A ray stops asking after 4096 holes, and
such rays are counted, because "0 rays cut off" is what allows the
tests to trust a picture. But the ray from the camera uses a search of its
own, and that one gave up without a word. Its pixel showed the sky. Behind 5000 sheets of
nothing but hole all 256 pixels of a test picture did, and the count
said 0. Now it says 256, and the pixels are black.

## Try it yourself

**1. White that glows.** With `furnace=1` everything is white metal in even light, and has to vanish. Look at it once without `break`. Then run this, one of the mistakes of the table: things are twice as bright as the light they stand in.
Everything the path does is right. What has it forgotten?

    vkplay --scene model --camera 0,1.5,7,0,0 --size 480x270 --set renderer=1 --set furnace=1 --set samples=64 \
        --set exposure=-1 --set tonemapper=2 --set break=22 --screenshot x.png

**2. Without looking where it goes.** The second path tracer can choose its directions evenly instead of by the material. It compares twelve floor tiles with an exact answer and prints the standard error of each. Tile 0 is matt and grey,
tile 5 is gold with a roughness of 0.2. How much noisier will each of them get? Run it as it is, then with `--uniform` at the end, and look at `tile 0 view 0` and `tile 5 view 0`.

    reference exact floor assets/models/reference --samples 200000 --precision 1

### Answers

**1.** That there are two ways to the same light. The sky was found by aiming at it and once more by bouncing into it, and both counted in full. With the weights of multiple importance sampling the two together count once.

**2.** The matt tile does not care: 0.066 and 0.058 % (green), since light goes from it nearly evenly anyway. For the gold it is 0.013 and 2.28 %, 180 times as much. That would take 180² = 33 000 times as many paths to make good.

## Further reading

- Kajiya, "The Rendering Equation", 1986
- Veach, "Robust Monte Carlo Methods for Light Transport Simulation", 1997:
  <https://graphics.stanford.edu/papers/veach_thesis/>
- Pharr, Jakob and Humphreys, "Physically Based Rendering", 4th edition,
  2023, free at <https://pbr-book.org/4ed/contents>
- Heitz, "Sampling the GGX Distribution of Visible Normals", 2018:
  <https://jcgt.org/published/0007/04/01/>
- Dupuy and Benyoub, "Sampling Visible GGX Normals with Spherical Caps", 2023:
  <https://arxiv.org/abs/2306.05044>
- Kulla and Conty, "Revisiting Physically Based Shading at Imageworks", 2017
- Jarzynski and Olano, "Hash Functions for GPU Rendering", 2020:
  <https://jcgt.org/published/0009/03/02/>
