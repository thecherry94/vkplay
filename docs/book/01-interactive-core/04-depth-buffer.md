# The depth buffer

## Why

Triangles are drawn in whatever order they come. Without further
measures the one drawn last wins every pixel it covers, whether it is in
front or behind. Sorting objects back to front is slow, and impossible
when two objects cut through each other. The picture has to come out right for
any drawing order.

## The idea

Keep a second image of the same size as the picture that stores, per
pixel, how far away the surface currently shown there is. Before a new
fragment is written, its depth is compared with the stored one: if it is
nearer it replaces colour and depth, otherwise it is discarded. After
all triangles, every pixel shows the nearest surface.

## The details

**Reversed.** Following the [projection
chapter](02-projection-reversed-z.md), nearer means a *greater*
depth value. The buffer is cleared to 0 (infinitely far), and the test
passes when the new value is greater or equal.

**Format.** 32-bit float, the format reversed depth needs.

**It belongs to the scene, and to a size.** The depth buffer must match
the picture's size, so the scene recreates it whenever the foundation
reports a new size. The foundation guarantees the GPU is idle at that
moment, so the old image can be destroyed at once.

**Not every renderer needs one** ([a
ray](../03-first-rays/01-acceleration-structures.md) finds the nearest surface
by itself), which is why the scene owns it and not the foundation.

**Nothing is kept between frames.** Each frame starts from "undefined"
contents, clears, and does not store the result afterwards. Telling the
GPU that old contents are not needed and new ones need not be kept lets
it skip work. That matters most on the GPUs of phones, which draw the picture
in small tiles and would have to carry every tile's depth to memory and back.

**The pipeline must know.** Depth test, depth write and the depth format are
part of the pipeline, which the [next chapter](05-pipelines.md) takes apart. A
pipeline built without a depth format cannot be used while a depth image is
bound, and the reverse.

**Early testing.** Because our fragment shaders do not change depth, the
GPU can test before running them and skip the shading of hidden
fragments. Drawing roughly front to back therefore saves time, though it
never changes the picture.

## In our code

Creating it, at every size change:

{{code: src/scenes/shapes/shapes_scene.cpp#depth-create}}

Using it in a frame:

{{code: src/scenes/shapes/shapes_scene.cpp#depth-use}}

The pipeline side is explained in the [next chapter](05-pipelines.md)
({{code: src/base/pipeline.cpp#pipeline-state}}).

## Checking it

The scene draws ground, cube, sphere, always in that order. From the
front the cube is nearer and must hide part of the sphere although the
sphere is drawn later; from behind the sphere must hide part of the
cube. Both views are tests (`shapes_start`, `shapes_back`), each
asserting the colour at a world point that is covered in one view.

{{figure: figures/01-shapes-back.png}}

    build/debug/vkplay.exe --scene shapes --size 960x540 --camera 0,1.5,-5,180,-12 --screenshot docs/book/figures/01-shapes-back.png

Resizing is covered by `--selftest`, which now runs this scene: the
depth buffer is recreated at 800×600 and 1600×900 under validation.

## What went wrong

Nothing. The three places that must agree on "reversed" (the projection
matrix, the clear value, the comparison) were written from one stated
convention, and the first render was correct. What each mistake would
have looked like: with the buffer cleared to 1, or the comparison the
conventional way round, the picture is only sky, every fragment failing
against "nearest" or against anything nearer than infinity. With a
conventional projection matrix but our clear value and comparison, the
picture is not empty but inside out: the farthest surface wins every
pixel.

## Try it yourself

**1. Without the test.** In `src/base/pipeline.cpp` write `.depthTestEnable = VK_FALSE`. Then the last one drawn is the one that is seen. The order is ground, cube, sphere. What
will the picture look like from the front, and what from behind? Decide, build, and look:

    vkplay --scene shapes --size 640x360 --screenshot front.png
    vkplay --scene shapes --size 640x360 --camera 0,1.5,-5,180,-12 --screenshot back.png

(`git checkout src/base/pipeline.cpp` takes it back.)

### Answers

**1.** From the front the sphere stands before the cube, although it is behind it. From behind everything is right, by luck: there the order of drawing happens to be the order from far to near.
Programs without a depth buffer had to sort everything like this for each view, and two things that pass through each other cannot be sorted.

## Further reading

- Vulkan specification, "Depth Test"
- Edwin Catmull's 1974 thesis, where the z-buffer first appears
