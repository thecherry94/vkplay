# Shadows by ray

## Why

Until now [sunlight passed through
walls](../02-real-scenes/10-a-real-scene.md#checking-it). A shadow is what
tells the eye where an object stands and how far it is from the ground.

A rasterizer cannot answer the question behind it. It draws what the
camera sees, and what stands between a point on the ground and the sun is
often not in the picture at all. Rays can start anywhere.

## The idea

From every visible point, look towards the sun. If something is in
between, the point is in shadow. That is one ray per pixel, and the only
question asked is "anything there?", not "what, and how far?".

Whether the answer is right is a question of its own. It gets the [next
chapter](04-proving-a-picture-right.md).

## The details

**Where the rays fit in.** They are sent in the lighting pass, which finds
the points already waiting in the G-buffer. These are the passes of a
frame:

{{diagram: diagrams/frame-passes.svg}}

**Turned away.** A surface facing away from the sun is dark without any
ray. This goes by the triangle's own plane. The [bent
normal](../02-real-scenes/03-normal-maps-and-occlusion.md#the-details) used
for shading can face the sun while the triangle does not.

**Leaving the surface.** The start point comes from a 32-bit depth and is
rounded, so it lies a little above or below the surface. From below, the
ray can hit the surface it started on, which leaves dark speckles on lit
surfaces. The start is therefore moved off along the plane's normal. Too
little leaves speckles; too much moves the shadow. At 2 mm the ray misses
the lowest 2 mm of the world, and 546 pixels are wrong in a close-up.

{{diagram: diagrams/ray-offset.svg}}

We use 0.1 mm, plus a hundred-thousandth of the distance from the camera,
because points further away are known less exactly, plus half a millionth
of the largest coordinate, because the numbers themselves get coarser away
from the origin: 0.11 mm at 1 m, 10 mm at 1 km. The last part was missing
at first. A review calculated that beyond about 4 km from the origin rays
would start inside their own surface. No picture test looks at such a
place; the tilted plane is 164 m out.

**Not a minimum distance instead.** Ignoring hits in the first centimetres of
the ray also hides the speckles. But in our [test
scene](04-proving-a-picture-right.md#the-details) there is a shelf that hangs
20 mm above the ground, which is 34 mm along a ray to our sun. With a minimum
of 5 cm its shadow is gone. With 1 cm, light leaks into a closed room along
the foot of its 2 mm walls.

**Both sides block.** The usual rule for one-sided surfaces, "invisible
from behind", is about the camera. A sheet blocks light whichever side the
ray meets.

**Holes.** Where a texture cuts holes, the ray must look the texture up at
the hit ([Acceleration
structures](01-acceleration-structures.md#the-details)) and may have to go on.

**Any hit will do.** The ray carries a flag that ends the search at the
first hit that counts, not the nearest. Solid parts are settled by the
hardware; only parts with holes come back to the shader. Surfaces turned
away from the sun send no ray at all.

**A sun with a size.** The real sun is 0.53 degrees across. Behind an edge
there is a strip from which a part of the disc is visible. For an edge 1 m
above the ground and our sun 36.4 degrees high it is 16 mm wide across the
rays, 26 mm on the ground. When a straight edge covers the disc up to u radii
from its centre, the visible share is 1/2 + (asin u + u √(1 − u²)) / π: one
half exactly at the edge of the hard shadow.

{{figure: figures/03-soft.png}}

The box of the shadow scene under a sun of 4 degrees, with 64 rays per
pixel:

    build/release/vkplay.exe --model assets/models/shadow_scene.gltf --size 960x540 --camera 0.6,1.4,-1.2,-150,-35 --set sun_size=4 --set shadow_rays=64 --screenshot docs/book/figures/03-soft.png

To draw this, each ray goes to another point of the disc, and the pixel
gets the share of rays that arrive. The points must cover the disc evenly:
for a random number v from 0 to 1 the distance from the centre is √v times
the radius, because the outer rings are larger. The numbers come from a
sequence that fills the square evenly (Roberts' R2), shifted differently for
each pixel. By default our sun has no size and one ray is enough; up to 64
can be set. (Where a [time of day](../08-sky/01-the-colour-of-the-hour.md) is
given, the sun has at least its real size.)

**Not too much at once.** Windows resets the graphics driver when the GPU
cannot be interrupted for about two seconds. The image is therefore lit in
bands of rows, each at most about 4 million rays, so that there are places
to interrupt. With one ray per pixel, 1920 × 1080 is a single band.

## In our code

The way to the sun, and how much of it a point sees. The numbered mistakes
are there for [the tests](04-proving-a-picture-right.md#checking-it):

{{code: src/base/shaders/sun_ray.slang#towards-sun}}

{{code: src/base/shaders/sun_ray.slang#leaving-a-surface}}

{{code: src/scenes/model/lighting.slang#sun-visibility}}

The ray itself is `ray_blocked`, shown in [Acceleration
structures](01-acceleration-structures.md#in-our-code). Lighting in bands:

{{code: src/scenes/model/model_scene.cpp#bands}}

## Checking it

{{figure: figures/03-shadows.png}}

{{figure: figures/03-visibility.png}}

    build/release/vkplay.exe --model assets/models/shadow_scene.gltf --size 960x540 --camera -5,4,-6,-139.4,-20.8 --screenshot docs/book/figures/03-shadows.png
    (the same with --set view=7 --set tonemapper=2, as 03-visibility.png)

The second picture, view 7, shows the visible share of the sun without any
lighting. It is the one that is compared with arithmetic, pixel by pixel,
from eleven places: [Proving a picture right](04-proving-a-picture-right.md)
tells how. The result was 0 wrong pixels.

**From visibility to picture.** A proven view 7 is worth nothing if the
picture does not use it. `shade_uses_the_shadows` compares three pictures:
wherever view 7 is black, the lit picture must equal the one without a
sun, and wherever it is white, be brighter.

**What it costs.** [Sponza](../02-real-scenes/10-a-real-scene.md) at 1920 ×
1080, release build, median GPU times:

| GPU | G-buffer | lighting, one shadow ray per pixel | frame |
|-----|----------|------------------------------------|-------|
| RTX 2000 Ada | 0.93 to 0.94 ms | 0.42 to 0.51 ms | 1.45 to 1.49 ms |
| Intel Arc Pro | 2.65 ms | 0.97 ms | 3.84 ms |

Before this part a frame took 0.92 to 0.94 ms on the NVIDIA GPU. The lighting
pass without rays took 0.17 ms there and 0.74 ms on the Intel GPU ([previous
chapter](02-g-buffer.md#checking-it)), so the shadow costs roughly 0.3 and 0.2
ms.

The search structures for Sponza's 262 267 triangles:

| GPU | Built | Compacted | Time |
|-----|-------|-----------|------|
| RTX 2000 Ada | 17.53 MiB | 7.83 MiB | 17 to 20 ms |
| Intel Arc Pro | 35.22 MiB | 10.63 MiB | 40.2 s the first time, 2.3 s the second |

Why the first time takes so long on the Intel GPU is discussed in [Acceleration
structures](01-acceleration-structures.md#what-went-wrong).

## What went wrong

The renderer's shadows were right on the first run, all eleven views. The
trouble lay before that: a graphics timeout, told in
[Acceleration structures](01-acceleration-structures.md#what-went-wrong).
The other mistakes were made in planning and writing the tests, and the
[next chapter](04-proving-a-picture-right.md#what-went-wrong) has them.
Two faults were in the renderer after all, and no test found either:

- The offset forgot that numbers get coarser away from the origin, as
  told above. It was found by calculating.
- A review by reading found what no test had: a number typed into the
  "shadow rays" slider arrived unchecked. −1 would have meant four billion
  rays per pixel, and another graphics timeout.

## Try it yourself

**1. What is missing?** View 7 shows where the sun arrives. The camera is close to the ground. Make this picture, and a right one without `break`. Which shadow is gone? The mistake is one that many programs make on purpose: hits in the
first 5 cm of a ray are ignored. How high above the ground may a thing hang and still lose its shadow, with a sun 36.4 degrees high?

    vkplay --model assets/models/shadow_scene.gltf --camera -1.95,0.16,-1.25,-135,-22 --size 640x360 \
        --set view=7 --set tonemapper=2 --set break=5 --screenshot x.png

**2. Four, sixteen, sixty-four.** A sun with a size needs several rays for each pixel. Measure `lighting` with 1 ray and with 4, and predict the times for 16 and 64.

    vkplay --model assets/models/shadow_scene.gltf --camera 0.6,1.4,-1.2,-150,-35 --size 1920x1080 \
        --frames 100 --set sun_size=4 --set shadow_rays=1 --benchmark x.json

### Answers

**1.** That of the shelf in front, of which only a thin line is left: the shelf itself, seen from its edge. A ray that climbs at 36.4 degrees is 5 cm · sin 36.4° = 3 cm above the ground after 5 cm. The shelf hangs at 2.

**2.** On an RTX 3080 0.21, 0.71, 2.49 and 9.97 ms: 0.155 ms for each ray and 0.055 for everything else. No picture in real time can pay for 64. Part 5 makes do with one, and lets a filter do the rest.

## Further reading

- Wächter and Binder, "A Fast and Robust Method for Avoiding
  Self-Intersection", Ray Tracing Gems, chapter 6, 2019
- Martin Roberts, "The Unreasonable Effectiveness of Quasirandom
  Sequences", 2018, the R2 sequence
- Microsoft, "Timeout detection and recovery (TDR)":
  <https://learn.microsoft.com/en-us/windows-hardware/drivers/display/timeout-detection-and-recovery>
- Vulkan specification, chapter "Ray Traversal", and the extension
  `VK_KHR_ray_query`
- Haines and Akenine-Möller (editors), Ray Tracing Gems, 2019, free online
