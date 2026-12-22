# Shadows, and how to prove them right

> Draft. Lines starting with **[Integration]** wait for the renderer's own
> shadows; the rest describes what is built and tested.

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
ray hits the surface it started on: dark speckles over everything lit. The
start is therefore moved off along the plane's normal. Too little leaves
speckles; too much moves the shadow. At 2 mm the ray misses the lowest
2 mm of the world, and 551 pixels are wrong in a close-up.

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

**A sun with a size.** The real sun is 0.53 degrees across. Behind an edge
there is a strip from which a part of the disc is visible. For an edge
1 m above the ground and our sun 36.4 degrees high it is 16 mm wide across
the rays, 26 mm on the ground. When a straight edge covers the disc up to
u radii from its centre, the visible share is
1/2 + (asin u + u √(1 − u²)) / π: one half exactly at the edge of the hard
shadow.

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

**[Integration]** The offset finally used, and the largest that passes.

**[Integration]** How the renderer traces the ray: flags, alpha test, cost
per pixel.

## In our code

What one pixel must show, by arithmetic:

{{code: src/scenes/model/check_shadows.cpp#expected}}

Comparing it with the picture:

{{code: src/scenes/model/check_shadows.cpp#judge}}

Finding ground points where a single edge cuts the sun:

{{code: src/scenes/model/check_shadows.cpp#penumbra}}

The scene is written by `tools/make_shadow_scene`, the poses are in
{{file: src/scenes/model/shadow_poses.cmake}}

**[Integration]** The shader that traces the shadow ray.

## Checking it

The checker is tested first. Which mistake must be noticed from which pose:

{{code: src/scenes/model/CMakeLists.txt#shadow-breakages}}

The weakest catches, in wrong pixels of 921 600, are the reason for the
close-ups:

| Mistake | From the wide pose | From its own pose |
|---------|--------------------|-------------------|
| sun 0.3° off (azimuth) | 0 | 1994, foot of the box |
| offset 2 mm | 0 | 551, shelf |
| minimum distance 1 cm | 0 | 559, inside the room |
| shelf missing | 3 | 32 405, shelf |
| no offset, from 1 km | – | 1561 |

The checker has the scene written down a second time, so the two could
drift apart. `shadow_checker_knows_the_scene` loads the model file as the
renderer does and compares 39 600 aimed rays and 39 600 pixels with a loop
over all its triangles. A shelf moved by 1 mm in the file gives 1705
differences. The same test compares the checker's camera with ours.

What this cannot prove: the pictures broken on purpose use the checker's
own geometry, so they show that it notices mistakes, not that its idea of
right is right. And they are guesses at how a GPU goes wrong.

To look at one: `check_shadows --simulate 2 --out holes.png <pose>`, then
`check_shadows holes.png <pose>`, which writes `holes_diff.png`.

**[Integration]** Results of the renderer's own pictures; `--set break=N`;
figures of the wide pose, right and broken.

## What went wrong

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

**[Integration]** What the renderer got wrong.

## Further reading

- Wächter and Binder, "A Fast and Robust Method for Avoiding
  Self-Intersection", Ray Tracing Gems, chapter 6, 2019
- Vulkan specification, "Ray Traversal" and "Ray Query"
- Haines and Akenine-Möller (editors), Ray Tracing Gems, 2019, free online
