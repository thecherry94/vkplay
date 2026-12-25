# The first triangle

## Why

One triangle exercises the whole path from shader source to pixels on
screen: compiling a shader, describing how to rasterize, naming the image
to draw into, issuing a draw call. Everything later adds to this path;
nothing replaces it.

## The idea

The program does not draw. It writes down what is to be drawn: it
*records* commands into a **command buffer** and hands the finished list
to the queue, from which the GPU takes its work. The CPU does not wait for
the result. How the two keep out of each other's way is the subject of the
[next chapter](04-frames-and-swapchain.md); for a single picture it is
enough to wait until the GPU is done.

One of the recorded commands is the draw call, "draw three corners". From
there on the GPU works by itself:

{{diagram: diagrams/draw-call.svg}}

- A **shader** is a small program the GPU runs: the vertex shader once
  per corner to say where it lands on screen, the fragment shader once
  per covered pixel to say what colour it gets.
- A **pipeline** is the complete, pre-validated description of how to
  draw: which shaders, how triangles are assembled and filled, how the
  result is written to the target. It is built once, up front, so that
  drawing itself is cheap.
- **Dynamic rendering** names the images to draw into at the moment
  drawing begins. (Older Vulkan needed render-pass and framebuffer
  objects created in advance; we do not use them.)

The triangle needs no vertex data at all. The vertex shader gets the
index of the corner (0, 1, 2) and looks up position and colour in a table
written into the shader.

## The details

**Slang.** Shaders are written in Slang and compiled to SPIR-V, the binary
form in which every Vulkan driver takes them, when the project is built. One `.slang` file becomes one `.spv` file holding all
its entry points under their own names (`vs_main`, `fs_main`), so one
shader module serves both stages.

**Clip space.** The vertex shader outputs positions in clip space: x from
−1 (left) to 1 (right), y from −1 (**top**) to 1 (bottom), depth from 0
to 1. Y pointing down is Vulkan's convention and differs from OpenGL. (The fourth number the shader writes, 1,
is a divisor. [Projection and reversed
depth](../01-interactive-core/02-projection-reversed-z.md) explains it.)

**What stays dynamic.** The *viewport* is the part of the image onto which
clip space is stretched, the *scissor* a rectangle outside of which nothing is
written. Both are set while drawing rather than baked into the pipeline, so a window resize needs no new pipeline.

**The pipeline only needs formats.** With dynamic rendering the pipeline
is told the *format* of the image it will draw into, not the image.

**Colour.** The fragment shader outputs linear colour. The target image
has an sRGB format, so the GPU applies the sRGB curve when storing. The
dark background, linear (0.02, 0.02, 0.03), is stored as (39, 39, 48).
Writing already-encoded values into an sRGB image is a classic way to get
a washed-out picture.

**Layouts.** A **layout** is the way the GPU arranges an image's pixels in
memory. One arrangement suits drawing into the image, another suits
copying from it, and only the driver knows what they look like. Vulkan
therefore wants to be told before every new kind of use, by a barrier. (What
else that does is the subject of [Synchronisation](05-synchronisation.md).) Per frame the offscreen image goes: undefined (old contents not needed) →
colour attachment (to be drawn into) → transfer source (to be copied to the
window or read back). The foundation does these transitions around the scene's drawing,
so a scene only draws.

## In our code

The whole shader:

{{file: src/scenes/triangle/triangle.slang}}

Building the pipeline. The scene states what is particular to it; the
rest is the same for every pipeline and lives in a helper (see
[Pipelines](../01-interactive-core/05-pipelines.md)):

{{code: src/scenes/triangle/triangle_scene.cpp#pipeline}}

{{code: src/base/pipeline.cpp#pipeline-state}}

Drawing one frame:

{{code: src/scenes/triangle/triangle_scene.cpp#draw}}

Reading the picture back for a screenshot:

{{code: src/base/display_image.cpp#read-pixels}}

## Checking it

{{figure: figures/00-triangle.png}}

Made with

    build/debug/vkplay.exe --scene triangle --size 960x540 --screenshot docs/book/figures/00-triangle.png

The test `triangle_screenshot_content` loads the PNG and checks: the size
is as requested; the corners have the background colour (39, 39, 48)
within ±3; the centre is not background; a point near the top corner is
mostly red, near the bottom right mostly green, near the bottom left
mostly blue. `triangle_screenshot_4k` repeats it at 3840×2160, larger
than the display, to prove the picture does not depend on the window.

## What went wrong

The validation error about draw parameters appeared here first; it is
told in [Instance, GPU and device](02-instance-and-device.md#what-went-wrong),
where its fix lives.

Nothing else went wrong with the triangle itself. That is a property of
the order of work: [the loop](01-the-loop.md) existed before the
triangle did, so the first render was already a checked one.

## Try it yourself

**1. The middle.** The corners are pure red, green and blue. In the middle of the triangle each colour has a third left. Which three numbers does the PNG hold there?
At 960×540 the middle is the pixel (480, 315). Work it out, then look, with an image viewer that shows colours or with Python and Pillow:

    vkplay --scene triangle --size 960x540 --screenshot x.png
    python3 -c "from PIL import Image; print(Image.open('x.png').getpixel((480, 315)))"

### Answers

**1.** 156, 156, 156, give or take one. A third of the light is not a third of 255: the image is sRGB, and that code gives dark values more room. Whoever expected 85
has thought in stored numbers where the shader counts light.

## Further reading

- Vulkan specification, chapters "Pipelines" and "Render Pass" (section
  on dynamic rendering)
- Slang user's guide: <https://shader-slang.org/slang/user-guide/>
- "sRGB" in the Vulkan specification's "Formats" chapter
