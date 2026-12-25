# Proving a picture right

## Why

A wrong [shadow](03-shadows-by-ray.md) is easy to miss. It is dark where darkness is
plausible. A sheet with holes that casts a solid shadow changes 0.14 % of
the wide test picture (1269 of 921 600 pixels), and a sun 0.3 degrees off
changes none that can be told from an edge. Looking at the picture is not
enough, and neither is a test that allows "one percent of difference".

## The idea

Compute the answer a second time in another way. For a scene of boxes and
sheets, whether a line meets a shape is school geometry. A small program knows
the shapes, works out every pixel in double precision and compares. Away from
edges both must agree exactly.

The program is then tested itself: it draws pictures with typical mistakes
in them, and each mistake must be noticed.

## The details

**Three things to prove**, each resting on the one before:

1. The *checker* notices mistakes. It is given pictures with known ones.
2. The checker and the renderer mean the same *scene*, down to a
   millimetre.
3. The *renderer* agrees with the checker, and stops agreeing as soon as it
   is broken on purpose.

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

Comparing rays with the rasterizer:

{{code: src/scenes/model/lighting.slang#rays-against-raster}}

## Checking it

**The checker** is tested first, on pictures it draws itself. Which
mistake must be noticed from which pose:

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

**The scene.** The checker has the scene written down a second time, so the
two could drift apart. `shadow_checker_knows_the_scene` loads the model file
as the renderer does and compares 39 600 aimed rays and 39 600 pixels with a
loop over all its triangles. A shelf moved by 1 mm in the file gives 1705
differences. The same test compares the checker's camera with ours.

What this cannot prove: these pictures use the checker's own geometry, so
they show that it notices mistakes, not that its idea of right is right.
And they are guesses at how a GPU goes wrong. For that there is the
renderer.

To look at one: `check_shadows --simulate 2 --out holes.png <pose>`, then
`check_shadows holes.png <pose>`, which writes `holes_diff.png`.

**The renderer.** View 7 shows the [visible share of the
sun](03-shadows-by-ray.md#checking-it) without any lighting. From all eleven
poses the checker found 0 wrong pixels. In the eleventh the sun is 4 degrees
across, and brightness is compared along the edge of the box's shadow: from 10
to 90 % it takes 1.376 radii of the sun, where arithmetic says 1.378.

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

Most of these counts agree with the checker's own drawings to a few pixels. Two do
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

## What went wrong

The renderer's shadows were right on the first run. The mistakes were in
planning and writing the tests:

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

## Try it yourself

**1. A wrong sun that passes.** The checker can draw pictures itself, with a mistake in them. In number 4 the sun is 0.3 degrees off. Let it judge that picture. How many of the 921 600 pixels will it find wrong?

    check_shadows --simulate 4 --out x.png -5,4,-6,-139.4,-20.8
    check_shadows x.png -5,4,-6,-139.4,-20.8

Then do the same from `1.3,0.45,-0.35,-150,-35`, close to the foot of the box.

### Answers

**1.** None from the first place, and 1994 from the second. From afar such a small turn moves every edge of a shadow by less than a pixel, and pixels at edges are not judged. "No pixel is wrong" always means: none that could have been
seen from here. That is why there are eleven poses.

## Further reading

- DeMillo, Lipton and Sayward, "Hints on Test Data Selection: Help for the
  Practicing Programmer", 1978: breaking a program on purpose to judge its
  tests, today called *mutation testing*
- Matt Pharr, Wenzel Jakob and Greg Humphreys, *Physically Based
  Rendering*, free at <https://pbr-book.org>, for the double-precision
  geometry of rays and simple shapes
