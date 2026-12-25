# Pipelines

## Why

The [triangle's](../00-foundation/03-first-triangle.md) pipeline took ninety
lines, of which perhaps five said anything about the triangle. A second scene
would copy the other eighty-five, and the third would copy them with one
accidental difference. Before the second scene exists is the cheap moment to
decide what is the same for every pipeline and write that once.

There is a second reason to understand pipelines early: in a large
renderer, how many exist and when they are created is a performance
topic of its own (the stutter when a game compiles one mid-frame).

## The idea

A graphics pipeline is the full recipe for turning triangles into
pixels. Vulkan wants the entire recipe before the first draw, so the
driver can compile and check it once and do no thinking while drawing.

The recipe has fixed parts and a few parts that may be left open
(*dynamic state*) and supplied while drawing. We leave open only what
changes with the window: viewport and scissor.

Our helper takes a short description — which shader, how a vertex is
laid out, which image formats are drawn into, whether there is a depth
buffer, which faces to cull — and fills in everything else the same way
every time.

## The details

What is fixed for every pipeline in this renderer, and why:

| State | Value | Reason |
|-------|-------|--------|
| Topology | triangle list | the only primitive we draw |
| Front face | counter-clockwise | our [meshes'](03-meshes.md#the-details) convention (below) |
| Depth compare | greater or equal, with write | [reversed depth](04-depth-buffer.md) |
| Blending | off | opaque surfaces only, so far |
| Samples | 1 | edges are smoothed [over several frames](../05-real-time/01-motion-and-history.md), not by several samples per pixel |
| Dynamic | viewport, scissor | a resize must not need a new pipeline |

Two rows have got exceptions since then, which a scene has to ask for. Flames
[add their light](../05b-air-fire-water-glass/06-fire-and-sparks.md) to the picture instead of replacing
it (`adds`), and for loaded models culling and front face are [set while
drawing](../02-real-scenes/06-one-table-for-all-textures.md#the-details) as well.

**Winding, and why the Y flip does not disturb it.** A triangle's front is the
side from which its corners appear in counter-clockwise order (see
[Meshes](03-meshes.md#the-details)). Our meshes are counter-clockwise seen
from outside. The projection flips Y, which mirrors the picture and would turn
the order around; but Vulkan judges the order in its framebuffer coordinates,
where Y points down, which mirrors it once more. Two mirrorings cancel: the
pipeline says counter-clockwise, matching the meshes. (Renderers that flip Y
with a negative viewport height instead reach the same result by a different
route.)

**Formats, not images.** With dynamic rendering the pipeline records
only the formats of the colour and depth images it will be used with. A
pipeline built for one depth format cannot be used with another, and one
built without depth cannot be used while a depth image is bound.

**The shader module is temporary.** It is needed only while the pipeline
is created and is destroyed right after.

**The pipeline layout stays with the caller.** It describes which data the
shaders expect, and in which form ([Getting data to
shaders](07-binding-data.md) explains the forms). It is passed in rather
than created by the helper because it is also needed while drawing, to
bind that data.

**Making one takes time.** Here it is some milliseconds. For large shaders it is seconds, the first time, since the
driver translates them for its card. When there were sixty of them, we let [several threads](../07-large-worlds/02-opening-quickly.md) make them.

## In our code

The description a scene fills in:

{{file: src/base/pipeline.h}}

Everything it expands to:

{{code: src/base/pipeline.cpp#pipeline-state}}

The triangle scene, which shrank from about ninety lines of pipeline
setup to this:

{{code: src/scenes/triangle/triangle_scene.cpp#pipeline}}

## Checking it

Moving the triangle onto the helper was a refactoring under existing
tests: the four triangle image tests (two sizes, each rendered and then
inspected) passed unchanged afterwards. Depth and culling are first
exercised by the `shapes` scene, whose image tests fail if a face is
culled from the wrong side or the depth test runs the wrong way.

## What went wrong

Nothing in this step. The risk in a helper like this is a default that
is right for the first user and silently wrong for the second; the
table above is there so each default is a stated decision.

## Further reading

- Vulkan specification, chapter "Pipelines"; "Rasterization" for the
  definition of front-facing
- Vulkan Guide, "Pipeline Cache" and "Dynamic State"
