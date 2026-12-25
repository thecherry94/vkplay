# The G-buffer

## Why

Until now one shader did everything: it found out what a pixel shows and
lit it at once. A [shadow ray](03-shadows-by-ray.md) would fit into that shader. What comes later
would not. Removing noise from ray-traced light needs to know, for a
pixel *and its neighbours*, how far away the surface is and which way it
faces. A shader that is busy with one triangle cannot look at the
neighbours; they may not have been drawn yet.

## The idea

Split the work. First the rasterizer writes down, for each pixel, what
is visible there: position, normal, colour, roughness. These images
together are the **G-buffer** (G for geometry). Then a [compute shader](01-acceleration-structures.md#the-details) goes
over the finished images and lights each pixel once.

Light is then computed only for what is visible in the end, never for a
surface that something nearer covers later. The price is memory and the
time to write and read it.

## The details

**What is stored**, 22 bytes per pixel, 46 MB at 1920×1080, not counting
the HDR image that was there before:

| Data | Format | Bytes |
|------|--------|-------|
| Depth | 32-bit float | 4 |
| Base colour, metalness | 8 bits each, colour sRGB-encoded | 4 |
| Shading normal | 2 × 16 bits | 4 |
| Geometric normal | 2 × 16 bits | 4 |
| Roughness, occlusion | 2 × 8 bits | 2 |
| Motion since the last frame ([part 5](../05-real-time/01-motion-and-history.md)) | 2 × 16-bit float | 4 |

In an sRGB format only the three colours are encoded; the fourth channel,
here metalness, stays linear. (Scenes in which [something
moves](../06-moving-worlds/02-the-past-of-moving-things.md) get one more image
of 8 bytes, which says how far each point has come.)

**Emission is not stored.** Light a surface emits itself is added to the
picture in any case, so the rasterizer writes it straight into the HDR
image and the lighting pass adds the rest.

**The position is not stored either.** Our [depth](../01-interactive-core/02-projection-reversed-z.md) is near ÷ distance, so
the distance is near ÷ depth, and the point is

    camera + ray · (near / depth)

where the ray through the pixel advances by exactly 1 along the viewing
direction. The common alternative multiplies by the inverse of the
view-projection matrix. That matrix mixes the camera's position with
everything else, and far from the origin large numbers cancel. We
simulated both in 32-bit arithmetic, 3000 random pixels each:

| Camera from origin | Surface from camera | Ray, typical error | Inverse matrix |
|---|---|---|---|
| 0 m | 1 m | 0.05 µm | 0.06 µm |
| 1000 m | 1 m | 23 µm | 62 µm |
| 1000 m | 30 m | 23 µm | 81 µm |
| 1000 m | 1000 m | 105 µm | 115 µm |

About three times better where the surface is near and the origin far,
and little difference elsewhere.

**A direction in two numbers.** A unit vector has three components but
only two degrees of freedom. *Octahedral mapping* presses the sphere onto
an octahedron and folds the lower half out around the upper one, which
gives a square. With 16 bits for each side, the worst error over
262 144 directions is 0.0037°.

**Two normals.** The *shading normal* comes from interpolation and [normal
maps](../02-real-scenes/03-normal-maps-and-occlusion.md) and decides how light is reflected. The *geometric normal* is that of
the flat triangle. A ray leaving a surface must start on the correct side
of the real triangle, and only this one knows which side that is.

It is computed while drawing. GPUs shade pixels in blocks of 2×2, and a
shader may ask how a value changes across its block. The change of the
position, sideways and downwards, gives two directions within the triangle,
and their cross product is perpendicular to both. Which of the two
perpendicular directions it is depends on winding, mirroring and the Y
flip of the projection. Instead of keeping track of those, the shader
picks the one that points to the viewer: what is visible faces the viewer.

The positions compared are relative to the camera, subtracted for each
corner. A kilometre from the origin, 32-bit floats advance in steps of
0.06 mm, which is not small next to the size of a pixel on a near
surface.

**Reading through one function.** Later passes call `load_surface` and
never touch the images. If the storage changes, one file changes.

**Nothing drawn** means depth 0, infinitely far. The other images are not
even cleared; `load_surface` does not read them there. The lighting pass
fills those pixels with sky.

**Waiting.** The compute shader reads what the rasterizer has just
written, so each image needs a [barrier](../00-foundation/05-synchronisation.md#the-details) in between. The HDR
image goes through three layouts: drawn into, read and written by
compute (`GENERAL`), read by the tone mapping.

**Depth first.** Objects are drawn in the order of the file. A wall
drawn before the curtain in front of it has read all its textures for
nothing. So the solid objects are drawn twice: first their depth alone,
without any material, then everything. The second time only the nearest
surface passes the depth test. Drawing every triangle twice costs less
than it saves: in Sponza at 1920 × 1080 the pass went from 0.94 to
0.69 ms on the RTX 2000 Ada and from about 3.1 to 2.2 ms on the Intel
GPU. The picture is the same to the last bit, and a test holds it to
that. Parts with holes are left out of the first round, because only
their texture says where they are.

**Another way to fill it.** Every triangle in view is still drawn, seen or not.
In a town that becomes too much. There a ray per pixel looks for the visible
surface and writes the same images, see [A town out of one
street](../07-large-worlds/01-a-town-out-of-one-street.md). The passes behind
them notice no difference.

## In our code

The images:

{{code: src/base/gbuffer.h#formats}}

Directions, and the triangle's normal:

{{code: src/base/shaders/octahedral.slang#octahedral}}

{{code: src/base/shaders/gbuffer.slang#triangle-normal}}

Reading a pixel, and the rays it needs:

{{code: src/base/shaders/gbuffer.slang#load-surface}}

{{code: src/base/gbuffer.cpp#view-rays}}

Before and after drawing:

{{code: src/base/gbuffer.cpp#begin}}

{{code: src/base/gbuffer.cpp#end}}

The lighting pass, and the frame as a whole:

{{code: src/scenes/model/lighting.slang#pass}}

{{code: src/scenes/model/model_scene.cpp#passes}}

## Checking it

{{figure: figures/03-geometric-normals.png}}

    build/debug/vkplay.exe --scene model --camera 0,1.5,7,0,0 --set view=6 --set tonemapper=2 --screenshot docs/book/figures/03-geometric-normals.png

Every flat panel has the same colour, whatever its normal map says, and
so do the mirrored and the flattened one. The spheres show their facets.

`gpu_gbuffer` writes known values and known triangles and reads them back
through `load_surface`. The expected results are computed separately in
double precision. The triangles stand 1 m, 30 m and 1 km from the camera,
tilted by 35° and 80°, in both windings, with the camera 3 m and 1 km
from the origin. Largest errors, RTX 2000 Ada, 257×193 pixels:

| Distance | Position, origin near | Position, origin 1 km away |
|----------|------|------|
| 1 m | 0.011 mm | 0.21 mm |
| 30 m | 0.33 mm | 0.30 mm |
| 1 km | 11 mm | 11 mm |

The triangle's normal is never off by more than 0.0055°.

`model_geometric` and `model_geometric_back` check the normals in the
picture, `model_edges` that the 8×8 groups of the compute shader reach
the edge of an image whose size is not a multiple of 8.

**The same picture as before.** Moving light into its own pass must not
change what is seen. Eight views of the test scene, Sponza and Damaged
Helmet were compared before and after, on two GPUs: the mean difference
is at most 0.28 of 255 (Sponza), the largest single one 7. That fits
rounding, base colour and roughness being 8-bit numbers now. No edge
moved.

**What it costs.** Sponza at 1920×1080, release build, lowest median of
several runs, measured before the lighting pass traced any rays.
Provisional: other programs were using the GPU. The numbers with shadows
are in the [next chapter](03-shadows-by-ray.md#checking-it).

| GPU | one pass | G-buffer | lighting | frame before | frame now |
|-----|----------|----------|----------|--------------|-----------|
| RTX 2000 Ada | 0.86 ms | 0.97 ms | 0.17 ms | 0.92 ms | 1.18 ms |
| Intel Arc Pro | 1.97 ms | 2.62 ms | 0.74 ms | 2.17 ms | 3.56 ms |

By itself it is a loss: this light is cheap, so there is little to save. The G-buffer is there for the passes to come.

## What went wrong

**Rounding left to the GPU.** The first version handed the two
octahedral numbers to the 16-bit image as they were. On the Intel GPU the
worst error was 0.00364°, on the NVIDIA GPU 0.00403°, just over the limit
of 0.004° we had set. The conversion built into a GPU need not pick the
nearest step. The shader now rounds to the steps itself, and both GPUs
give 0.00366°.

**Wrong barriers that nothing noticed.** We broke the finished code on
purpose in 23 ways. Eighteen were caught. Of the five that were not, one
was an old gap in the test scene (occlusion of mirrored surroundings) and
one changed no picture on this GPU (telling it that depth need not be
kept). The other three were barriers: one waiting for the wrong stage, one
without the write it should make visible, one not waiting for the
previous frame. The tests passed and synchronisation validation was
silent. A silent validation layer is therefore no proof that the barriers
around a compute pass are right. Two days later we learned that it can be asked to
look at shaders too, see [Validation as a
test](../00-foundation/06-validation-as-a-test.md#the-details).

## Try it yourself

**1. Which is which?** `view=1` to `view=6` show six of the numbers that a pixel keeps, without any light. Make all six pictures, and name them before you read on: base colour, shading normal, geometric normal,
roughness, metalness, occlusion.

    vkplay --scene model --camera 0,1.5,7,0,0 --size 960x540 --set view=1 --set tonemapper=2 --screenshot x.png

**2. Two that look alike.** Two of the six are nearly the same. Where do they differ, and which of the two does a ray need that leaves the surface?

### Answers

**1.** 1 base colour, 2 shading normal, 3 roughness, 4 metalness, 5 occlusion, 6 geometric normal. The sky is seen in all of them, because there is no surface.

**2.** Views 2 and 6 differ on the panels with a normal map: coloured quarters in the first, one even colour in the second. A ray has to start on the right side of the real triangle, and only the geometric normal knows that side.

## Further reading

- Cigolle et al., "A Survey of Efficient Representations for Independent
  Unit Vectors", Journal of Computer Graphics Techniques, 2014:
  <https://jcgt.org/published/0003/02/01/>
- Saito and Takahashi, "Comprehensible Rendering of 3-D Shapes",
  SIGGRAPH 1990, where the name G-buffer comes from
- Vulkan specification, "Synchronization and Cache Control"
