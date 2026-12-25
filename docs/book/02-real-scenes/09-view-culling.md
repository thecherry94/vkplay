# Drawing only what is in view

## Why

A scene surrounds the camera; the image shows a part of it. Triangles
outside the image are discarded by the GPU, but only after it has fetched
and transformed every one of their vertices. Skipping whole objects
before they are drawn saves that work.

## The idea

What a camera sees is a pyramid with its tip in the lens, cut off where the
near plane is. This shape is called a **frustum**. Each object gets a box around it when
it is loaded. If the box lies entirely on the outer side of any one of
the pyramid's faces, the object cannot be visible and is not drawn.

## The details

**The planes come out of the matrix.** A point is in the image when its
[clip-space](../01-interactive-core/02-projection-reversed-z.md) x lies
between −w and w, and likewise y. Since x and w are rows of the matrix times
the point, "x ≥ −w" is itself a plane equation: row 4 plus row 1. No
trigonometry, and it stays right whatever the projection.

**Five planes, not six.** With [reversed infinite
depth](../01-interactive-core/02-projection-reversed-z.md) there is no far
plane. Four sides and the near plane remain.

**One corner is enough.** For each plane only the box corner furthest in
its direction matters. If that one is outside, so are the other seven.

**It errs on one side only.** A box near an edge of the pyramid can be
outside without lying fully behind any single plane. It is then drawn
for nothing. The opposite, dropping something visible, must never happen.

**Its limit.** Objects hidden behind a wall are in view by this test and
are drawn. Finding those is occlusion culling. We went another way when it began to
matter, see [A town out of one street](../07-large-worlds/01-a-town-out-of-one-street.md).

## In our code

{{code: src/base/frustum.cpp#planes}}

The use, one line in the draw loop:

{{code: src/scenes/model/model_scene.cpp#draw-loop}}

## Checking it

`view_culling` tests known boxes and then 20 000 random ones from random
poses: 2132 contained a visible point, and none of those may be dropped.
17 560 others were dropped. `model_culling_same_picture` renders one view
with and without culling and requires identical files.

What it saves depends on the view. [Sponza](10-a-real-scene.md) at 1920×1080
on the RTX 2000 Ada, geometry pass as it was in step 2, lighting included:

| View | without | with |
|------|---------|------|
| along the hall, most of it visible | 0.88 ms | 0.86 to 0.88 ms |
| facing a wall | 0.17 ms | 0.12 ms |

## What went wrong

Nothing. The first number is worth keeping in mind though: in the view
that costs most, culling gains nothing.

## Try it yourself

**1. Two views.** The lane has 934 objects. From its end one looks along it, from the second place at a wall close by. How many objects will be drawn in each view, and what will culling save?
Run both views, then both again with `culling=0`, and compare `gbuffer`. The log says how many are drawn.

    vkplay --model assets/models/night_alley/night_alley.gltf \
        --camera 0.1,1.15,4.9,0,-4 --size 1920x1080 --frames 200 --set culling=1 --benchmark x.json
    vkplay --model assets/models/night_alley/night_alley.gltf \
        --camera 0.1,1.6,2,-90,0 --size 1920x1080 --frames 200 --set culling=1 --benchmark x.json

### Answers

**1.** 815 along the lane, and there it saves nothing: 0.296 ms on an RTX 3080 both ways. Before the wall it is 32, and 0.166 ms instead of 0.237. Where a frame is slow because much is in view, culling cannot help; it
helps where the frame was quick already.

## Further reading

- Gribb and Hartmann, "Fast Extraction of Viewing Frustum Planes from
  the World-View-Projection Matrix", 2001
