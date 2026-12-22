# Shadows, and how to prove them right

## Why

Until now sunlight passed through walls. A shadow is what tells the eye
where an object stands and how far it is from the ground.

A wrong shadow is also easy to miss. It is dark where darkness is
plausible. A sheet with holes that casts a solid shadow changes 0.14 % of
the wide test picture (1269 of 921 600 pixels), and a sun 0.3 degrees off
changes none that can be told from an edge. Looking at the picture is not
enough, and neither is a test that allows "one percent of difference".

## The idea

From every visible point, look towards the sun. If something is in
between, the point is in shadow. That is one ray per pixel, and the only
question asked is "anything there?", not "what, and how far?".

To prove the result, compute the answer a second time in another way. For
a scene of boxes and sheets, whether a line meets a shape is school
geometry. A small program knows the shapes, works out every pixel in
double precision and compares. Away from edges both must agree exactly.

The program is then tested itself: it draws pictures with typical mistakes
in them, and each mistake must be noticed.

## The details

**Turned away.** A surface facing away from the sun is dark without any
ray. This goes by the triangle's own plane. The smoothed normal used for
shading can face the sun while the triangle does not.

**Leaving the surface.** The start point comes from a 32-bit depth and is
rounded, so it lies a little above or below the surface. From below, the
ray can hit the surface it started on, which leaves dark speckles on lit
surfaces. The start is therefore moved off along the plane's normal. Too
little leaves speckles; too much moves the shadow. At 2 mm the ray misses
the lowest 2 mm of the world, and 546 pixels are wrong in a close-up.

We use 0.1 mm, plus a hundred-thousandth of the distance from the camera,
because points further away are known less exactly, plus half a millionth
of the largest coordinate, because the numbers themselves get coarser away
from the origin: 0.11 mm at 1 m, 10 mm at 1 km. The last part was missing
at first. A review calculated that beyond about 4 km from the origin rays
would start inside their own surface. No picture test looks at such a
place; the tilted plane is 164 m out.

**Not a minimum distance instead.** Ignoring hits in the first centimetres
of the ray also hides the speckles. But the test shelf hangs 20 mm above
the ground, which is 34 mm along a ray to our sun. With a minimum of 5 cm
its shadow is gone. With 1 cm, light leaks into a closed room along the
foot of its 2 mm walls.

**Both sides block.** The usual rule for one-sided surfaces, "invisible
from behind", is about the camera. A sheet blocks light whichever side the
ray meets.

**Holes.** Where a texture cuts holes, the ray must look the texture up at
the hit and may have to go on.

**Any hit will do.** The ray carries a flag that ends the search at the
first hit that counts, not the nearest. Solid parts are settled by the
hardware; only parts with holes come back to the shader. Surfaces turned
away from the sun send no ray at all.

**A sun with a size.** The real sun is 0.53 degrees across. Behind an edge
there is a strip from which a part of the disc is visible. For an edge
1 m above the ground and our sun 36.4 degrees high it is 16 mm wide across
the rays, 26 mm on the ground. When a straight edge covers the disc up to
u radii from its centre, the visible share is
1/2 + (asin u + u √(1 − u²)) / π: one half exactly at the edge of the hard
shadow.

To draw this, each ray goes to another point of the disc, and the pixel
gets the share of rays that arrive. The points must cover the disc evenly:
for a random number v from 0 to 1 the distance from the centre is √v times
the radius, because the outer rings are larger. The numbers come from a
sequence that fills the square evenly (Roberts' R2), shifted differently for
each pixel. By default our sun has no size and one ray is enough; up to 64
can be set.

**Not too much at once.** Windows resets the graphics driver when the GPU
cannot be interrupted for about two seconds. The image is therefore lit in
bands of rows, each at most about 4 million rays, so that there are places
to interrupt. With one ray per pixel, 1920 × 1080 is a single band.

**What the checker leaves out.** At an edge, rounding decides on which
side a pixel falls. A pixel with an edge among its eight neighbours is not
judged. The share is 0 to 1.9 % in the test poses and limited to 2.5 %, so
a pose cannot become a test of nothing unnoticed. In the closed room
nothing is left out: every pixel must be dark.

**What each object is for.** The scene has no decoration:

| Object | Catches |
|--------|---------|
| sheet with holes, no symmetry | holes ignored or turned round |
| L mirrored by a scale of −1 | mirroring lost |
| post, 20 mm; shelf, 4 mm thick and 20 mm up | offsets and minimum distances too large |
| sheet facing the sun, sheet facing away | surfaces that block from one side only |
| closed room, 2 mm walls | light leaks |
| tilted plane far from the origin | speckles, which a ground at exactly y = 0 can hide |

## In our code

The way to the sun, and how much of it a point sees. The numbered mistakes
are there for the tests:

{{code: src/scenes/model/lighting.slang#sun-direction}}

{{code: src/base/shaders/sun_ray.slang#towards-sun}}

{{code: src/base/shaders/sun_ray.slang#leaving-a-surface}}

{{code: src/scenes/model/lighting.slang#sun-visibility}}

The ray itself is `ray_blocked`, shown in the chapter on acceleration
structures. Lighting in bands:

{{code: src/scenes/model/model_scene.cpp#bands}}

Comparing rays with the rasterizer:

{{code: src/scenes/model/lighting.slang#rays-against-raster}}

What one pixel must show, by arithmetic:

{{code: src/scenes/model/check_shadows.cpp#expected}}

Comparing it with the picture:

{{code: src/scenes/model/check_shadows.cpp#judge}}

Finding ground points where a single edge cuts the sun:

{{code: src/scenes/model/check_shadows.cpp#penumbra}}

The scene is written by `tools/make_shadow_scene`, the poses are in
{{file: src/scenes/model/shadow_poses.cmake}}

The tests of the renderer, right and broken:

{{file: src/scenes/model/shadow_tests.cmake}}

## Checking it

**The checker** is tested first, on pictures it draws itself. Which mistake must be noticed from which pose:

{{code: src/scenes/model/CMakeLists.txt#shadow-breakages}}

The weakest catches, in wrong pixels of 921 600, are the reason for the
close-ups:

| Mistake | From the wide pose | From its own pose |
|---------|--------------------|-------------------|
| sun 0.3° off (azimuth) | 0 | 1994, foot of the box |
| offset 2 mm | 0 | 551, shelf |
| minimum distance 1 cm | 0 | 559, inside the room |
| shelf missing | 3 | 32 405, shelf |
| no offset | 46 354 | 1561, tilted plane from 1 km |

The checker has the scene written down a second time, so the two could
drift apart. `shadow_checker_knows_the_scene` loads the model file as the
renderer does and compares 39 600 aimed rays and 39 600 pixels with a loop
over all its triangles. A shelf moved by 1 mm in the file gives 1705
differences. The same test compares the checker's camera with ours.

What this cannot prove: these pictures use the checker's own geometry, so
they show that it notices mistakes, not that its idea of right is right.
And they are guesses at how a GPU goes wrong. For that there is the
renderer.

To look at one: `check_shadows --simulate 2 --out holes.png <pose>`, then
`check_shadows holes.png <pose>`, which writes `holes_diff.png`.

**The renderer.** View 7 shows the visible share of the sun without any
lighting. From all eleven poses the checker found 0 wrong pixels. In the
eleventh the sun is 4 degrees across, and brightness is compared along the
edge of the box's shadow: from 10 to 90 % it takes 1.376 radii of the sun,
where arithmetic says 1.378.

    build/debug/vkplay.exe --model assets/models/shadow_scene.gltf --camera -5,4,-6,-139.4,-20.8 --set view=7 --set tonemapper=2 --screenshot C:/path/wide.png
    build/debug/check_shadows.exe C:/path/wide.png -5,4,-6,-139.4,-20.8

Then the renderer was broken on purpose, with `--set break=N`. Every
picture was refused:

| N | Mistake | Pose | Wrong pixels |
|---|---------|------|--------------|
| 1 | no rays | wide | 22 037 |
| 2 | sun 0.3° off | box | 2893 |
| 3 | offset 1 cm | shelf | 6753 |
| 4 | offset 2 mm | shelf | 546 |
| 5 | ray starts 5 cm away | shelf | 32 405 |
| 6 | ray starts 1 cm away | room | 559 |
| 7 | surfaces turned away are lit | room | 435 276 |
| 8 | no offset | near | 2554 |
| 9 | sun of double size | soft | brightness 0.060 where 0 is expected |

A tenth mistake, using the shading normal instead of the triangle's, is
caught in the wide view, but by only 15 pixels on the sphere.

**From visibility to picture.** A proven view 7 is worth nothing if the
picture does not use it. `shade_uses_the_shadows` compares three pictures:
wherever view 7 is black, the lit picture must equal the one without a
sun, and wherever it is white, be brighter.

Most counts agree with the checker's own drawings to a few pixels. Two do
not. The sun is off by 0.3 degrees here, but only turned by 0.3 degrees
about the vertical there, which moves it by 0.24. And without an offset the
checker's drawing has 527 706 wrong pixels, the NVIDIA GPU 2554. The
drawing is far too pessimistic about that mistake; we have not looked into
why.

**Rays against rasterizer.** View 8 sends a ray from the camera through
every pixel and asks whether it finds what the rasterizer drew: the same
distance and the same triangle plane. White is yes, black no, grey sky in
both. The test allows black pixels at outlines but no black block of 3 × 3.
There is none in the test scene or in three views of the shadow scene. In
Sponza at 960 × 540, 3413 of 518 400 pixels (0.7 %) disagree, almost all at
outlines and at the edges of leaves, where the ray reads the finest texture
level and the rasterizer a filtered one.

**What it costs.** Sponza at 1920 × 1080, release build, median GPU times:

| GPU | G-buffer | lighting, one shadow ray per pixel | frame |
|-----|----------|------------------------------------|-------|
| RTX 2000 Ada | 0.93 to 0.94 ms | 0.42 to 0.51 ms | 1.45 to 1.49 ms |
| Intel Arc Pro | 2.65 ms | 0.97 ms | 3.84 ms |

Before this part a frame took 0.92 to 0.94 ms on the NVIDIA GPU. The
lighting pass without rays took 0.17 ms there and 0.74 ms on the Intel GPU
(previous chapter), so the shadow costs roughly 0.3 and 0.2 ms.

The search structures for Sponza's 262 267 triangles:

| GPU | Built | Compacted | Time |
|-----|-------|-----------|------|
| RTX 2000 Ada | 17.53 MiB | 7.83 MiB | 17 to 20 ms |
| Intel Arc Pro | 35.22 MiB | 10.63 MiB | 40.2 s the first time, 2.3 s the second |

The Intel driver probably compiles its own building programs at first use.
That is a guess.

## What went wrong

The renderer's shadows were right on the first run, all eleven views. The
trouble lay before that: a graphics timeout, told in the chapter on
acceleration structures. The other mistakes were in planning and writing
the tests:

- The plan had one one-sided sheet, facing away from the sun, to catch
  "back faces do not block". It cannot. The ray runs from the ground to
  the sun and meets that sheet from the front. A second sheet facing the
  sun catches it; the first catches the opposite mistake.
- The view of the tilted plane from 30 m first showed nothing but the
  plane, so the right answer was a white picture. The renderer passed the
  test before it had any shadows, because the view it showed instead was
  white as well. The pose now has sky in it.
- The first comparison of scene and file threw a regular grid of rays at
  each object. The 20 mm post was met by fewer than 30 of 4800 rays, which
  the test reported because it counts them. Rays are now aimed at the
  objects' surfaces.

- The view that compares rays with the rasterizer showed one small black
  spot in Sponza. The renderer was right and the view wrong. The model
  contains some triangles twice, front to back in the same place; after
  meeting the back one, the search went on behind it and missed the front
  one.
- A review by reading found what no test had: a number typed into the
  "shadow rays" slider arrived unchecked. −1 would have meant four billion
  rays per pixel, and another graphics timeout.

{{figure: figures/03-shadows.png}}

{{figure: figures/03-visibility.png}}

{{figure: figures/03-soft.png}}

The shadow scene lit, its view 7, and the box under a sun of 4 degrees
with 64 rays per pixel:

    build/release/vkplay.exe --model assets/models/shadow_scene.gltf --size 960x540 --camera -5,4,-6,-139.4,-20.8 --screenshot docs/book/figures/03-shadows.png
    (the same with --set view=7 --set tonemapper=2, as 03-visibility.png)
    build/release/vkplay.exe --model assets/models/shadow_scene.gltf --size 960x540 --camera 0.6,1.4,-1.2,-150,-35 --set sun_size=4 --set shadow_rays=64 --screenshot docs/book/figures/03-soft.png

## Further reading

- Wächter and Binder, "A Fast and Robust Method for Avoiding
  Self-Intersection", Ray Tracing Gems, chapter 6, 2019
- Martin Roberts, "The Unreasonable Effectiveness of Quasirandom
  Sequences", 2018, the R2 sequence
- Microsoft, "Timeout detection and recovery (TDR)", Windows driver
  documentation
- Vulkan specification, chapter "Ray Traversal", and the extension
  `VK_KHR_ray_query`
- Haines and Akenine-Möller (editors), Ray Tracing Gems, 2019, free online
