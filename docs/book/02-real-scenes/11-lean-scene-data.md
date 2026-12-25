# Lean scene data

## Why

A shader spends much of its time waiting for memory. A GPU answers most
reads from [caches](../00-foundation/05-synchronisation.md#the-idea) of a few
hundred kilobytes to a few megabytes. What does not fit there comes from its
large memory, over a bus that all of its units share. Data half the size means twice as
much of it in the cache. Rays, which jump around in a scene, profit most.

[Sponza](10-a-real-scene.md) as it comes out of its file takes 363 MiB of
textures and 8.8 MiB of vertices. Its 69 textures went to the GPU one by one, and
each time the program waited until the copy was done.

## The idea

- Textures stay compressed in the GPU's memory. It unpacks a block of 4 × 4
  texels whenever it reads one.
- Vertices are stored in as many bits as their numbers deserve. Positions
  stand apart, because a depth pass and the [search structures for
  rays](../03-first-rays/01-acceleration-structures.md) want nothing else.
- Copies to the GPU go through one piece of memory that is used in turns.

## The details

### Which format for which texture

**Block compression** stores 4 × 4 texels together in a fixed number of bytes: a
few colours, and for each texel where it lies between them. Because every block has
the same size, the GPU can jump to any of them.

| What it holds | Format | Bytes per texel | Why |
|---|---|---|---|
| Colour, with or without holes | BC7 (sRGB) | 1 | the best for three or four channels |
| Roughness, metalness, with occlusion | BC7 | 1 | the channels change independently |
| Normals | BC5 | 1 | two channels, each with 8 levels of its own in every block |
| Occlusion alone | BC4 | 0.5 | one channel |
| Up to 64 × 64 texels | RGBA8 | 4 | nothing to gain, and flaws would be large on screen |

A normal map keeps only x and y. The third number
[follows](03-normal-maps-and-occlusion.md#the-details), because the direction is
1 long and points out of the surface.

### Small levels must mean the right thing

A [mip level](../01-interactive-core/06-textures-and-mipmaps.md) is the average
of the one before. "Average four texels" is right only for quantities that add up:

- **Colour.** Light adds up, its sRGB code does not. Black and white in equal
  parts give 188, not 128.
- **Holes.** A hole in a leaf has a colour in the file, often black or pink. It is
  weighted by how solid the texel is, so that it does not bleed into the leaf.
- **How many holes.** Averages of leaf and hole all come close to one half. If a texel
  counts as solid from 0.75 on, none would be left, and from afar the tree would
  be bare. The numbers are scaled until the same share of texels is solid as in the
  original.
- **Normals.** The mean of directions is shorter than 1 the more they differ. It
  is made 1 long again.
- **Roughness** takes in what was lost by that. Many small slopes, seen from afar, are what
  we call a rough surface. From the length of the mean follows how far the normals
  spread, and that is added to the roughness of the level. Without it, distant
  bumpy metal glitters.

The textures of part 1 have their levels made on the GPU, by copying each picture
into one of half the size. That does the first of these and none of the
others. So for models it is done on the CPU, once.

### Vertices: 48 bytes become 24

{{diagram: diagrams/vertex-words.svg}}

| | Before | Now | Largest error |
|---|---|---|---|
| position | 12 | 12, apart | none |
| normal | 12 | 4, as 16 + 16 bits | 0.0024° |
| tangent and side | 16 | 4, as 16 + 15 + 1 bits | 0.0043° |
| texture coordinate | 8 | 4, or 8 where that is not enough | 1/16 texel |

A direction needs only two numbers. How a sphere is unfolded into a square for
that is told in [The G-buffer](../03-first-rays/02-g-buffer.md#the-details), which
stores its normals the same way and rounds them less carefully. So it cannot
show the difference.

A texture coordinate gets 16 bits between the smallest and the largest of its
part of the mesh. Whether that is enough depends on how often the texture
repeats and how large it is, so each part decides for itself. In Sponza 4785 of
192 496 vertices keep whole floats. The step is always a power of two. That
costs up to one of the 16 bits, and buys that 0, 1/2, 1 and every other border
of a tile come out exactly: two parts that met still meet.

Positions stay floats. 16 bits would save 6 more bytes per vertex. But parts of
a wall that share an edge would be rounded on different grids, and light would
leak through the crack.

### Two passes, one depth

[Part 3](../03-first-rays/02-g-buffer.md#the-details) draws solid things twice, and
the second pass keeps only pixels at exactly the depth the first one left. Both
must therefore compute the position to the last bit. A compiler is
free to merge a multiplication and an addition in one shader and not in the
other. The word `precise` forbids that. Our shader compiler accepts `precise` on a
product of matrix and vector and then ignores it, so the sums are written out.

### Materials and objects

A material takes 60 bytes instead of 80: eleven floats, the numbers of its
textures in 16 bits each, and how large these are, for rays that choose a mip level. An
object takes 80 instead of 144: its matrix without the constant last row, and no
second matrix for normals, which three cross products give. There are only a hundred
of each in Sponza. The gain is not the memory, but that a ray's hit has 140 bytes to
read here instead of 224. ([Faster paths](../05-real-time/03-faster-paths.md)
goes further.)

### Kept on disk

Compressing takes seconds: at first 8 to 11 for Sponza on the laptop. So results are kept in
`build/texture-cache`. The name of a file is calculated from the picture's file and
from everything that decides what becomes of it, so nothing ever has to be compared or
updated, and a hit skips even unpacking the JPEG. The files are KTX2, the format of
Khronos for this purpose. How the first start came to wait less for all of it is told in
[Opening quickly](../07-large-worlds/02-opening-quickly.md).

A file on the disk is not to be trusted. `ktx2_read` accepts six formats, computes
from width and height what everything else has to be, compares, and checks a sum
over the contents.

### Uploads

The staging memory has three segments of 32 MiB. While the GPU copies out of one, the CPU
fills the next. A texture may be split between them by rows of blocks. The
plan of all copies is made and checked before anything is recorded.

## In our code

Halving a picture whose sides may be odd, keeping the leaves on the tree, and what becomes of
lost normals:

{{code: src/base/texture_bake.cpp#halve}}

{{code: src/base/texture_bake.cpp#coverage}}

{{code: src/base/texture_bake.cpp#lost-normals}}

Packing: the grid for texture coordinates, the nearest direction, and the whole:

{{code: src/base/vertex_pack.cpp#uv-range}}

{{code: src/base/vertex_pack.cpp#octahedral-nearest}}

{{code: src/base/vertex_pack.cpp#pack}}

What the shader finds, and how it unpacks it:

{{code: src/base/shaders/scene_data.slang#stored}}

{{code: src/base/shaders/scene_data.slang#attributes}}

{{code: src/base/shaders/scene_data.slang#position}}

{{code: src/base/shaders/scene_data.slang#normal-matrix}}

Looking before the GPU does:

{{code: src/base/vertex_pack.cpp#problem}}

The cache, reading with suspicion and writing so that nobody ever finds half a file:

{{code: src/base/texture_cache.cpp#read}}

{{code: src/base/texture_cache.cpp#store}}

The plan for a texture, and the copies in turns:

{{code: src/base/upload_plan.cpp#texture-plan}}

{{code: src/base/upload.cpp#copies}}

## Checking it

- `vertex_pack` measures the errors in the table, runs the shader's own reading code on the
  CPU against the original data, and damages the data in 18 ways, each of
  which must be refused.
- `texture_bake` checks the levels and the compression, reads files that are
  cut off, damaged or random, and tries 3000 random plans for uploads and 14
  damaged ones.
- `gpu_upload` reads every byte back.
- By eye: `--set compress_textures=0` leaves the textures as they are.

**What it weighs.** Sponza:

| | Before | Now |
|---|---|---|
| textures | 362.7 MiB | 90.7 MiB |
| vertices | 8.81 MiB | 4.42 MiB, 2.20 of it positions |
| indices | 3.00 MiB | 3.00 MiB |
| 26 materials | 2080 bytes | 1560 bytes |
| 103 objects | 14 832 bytes | 8240 bytes |

**What compression costs**, in the largest level against the file. PSNR is a
measure of the difference on a scale of decibels: at 40 dB a texel is typically 2.6 of 255
steps off, at 35 dB 4.5.

| | Textures | PSNR | Worst texture |
|---|---|---|---|
| Sponza, colour | 21 | 41.1 dB | 34.9 dB |
| Sponza, colour with holes | 3 | 44.2 dB | 42.9 dB |
| Sponza, normals | 24 | 43.1 dB, 0.77° on average | 34.9 dB |
| Sponza, roughness and metalness | 20 | 44.2 dB | 34.4 dB |
| Damaged Helmet, colour | 2 | 50.4 dB | 48.0 dB |

**What it brings.** Sponza from its nave on the RTX 2000 Ada, 1920 × 1080, medians in ms.
The last column is one sample per pixel of the [path
tracer](../04-path-tracing/02-following-light.md):

| | Frame | G-buffer | Lighting | Paths |
|---|---|---|---|---|
| before | 1.342 | 0.753 | 0.536 | 23.9 |
| all of this chapter | 1.160 | 0.590 | 0.519 | 20.4 |
| the same, textures not compressed | 1.319 | 0.729 | 0.537 | 23.0 |

A frame takes 14 % less time and a path 15 % less. For the frame nearly all of
it comes from the compressed textures, 0.16 of 0.18 ms. For the paths it is 2.6
of 3.5 ms, and the other 0.9 come from the rest.

`data_stats <file>` prints weights and errors for any model without a GPU;
`scripts/measure-lean-data.ps1 -Old <an older vkplay.exe>` measures the times.

**Tried and removed:**

- *A better order of triangles*, so that a vertex that was just computed is used
  again. Sponza: 1.160 ms with and without it. Its file was in good order already.
- *A depth pass that reads positions only.* 1.160 ms with it, 1.156 without.
  Vertices are not what these scenes wait for.

Both may be worth another try with millions of small triangles.

## What went wrong

**Half the bits for the materials.** At first the eleven floats had 16 bits each, and a
material took 36 bytes. The comparison with the [reference
path tracer](../04-path-tracing/03-proving-it-right.md) refused three
pictures: 0.1 had become 0.099976, and light that bounces often adds such errors
up, to 0.06 % on the glowing sphere. Nobody would see it. But a reference that is a little
wrong is none, and the 24 bytes brought nothing that could be measured.

**A feature that nobody had asked for.** The same 16-bit numbers were unpacked with a function that the
shader compiler turned into 16-bit types. These have to be switched on when the
device is created, as [other things
before](../00-foundation/02-instance-and-device.md#what-went-wrong), and we had not. Neither the compiler nor
its checker minded. The test `shader_capabilities` now compares every compiled shader
with what `gpu.cpp` switches on.

**Leaves that were lost by the cure.** The first version of the rule for holes gave up when many
texels had the same value. In masks drawn in black and white that is the rule
and not the exception: 1.6 % of the texels were left of 25.8 %.

**Saved and spent again.** The first version packed the parts of the model one after the
other. For Sponza that took 100 ms, about what the cache had just saved. The
parts are independent, so now all cores share them: 27 ms.

**Normals that point into the wall.** Two of Sponza's normal maps have texels that point
*into* the surface, up to 40 % of the picture. With the third number calculated anew they point
outwards. Is that a fault? A check of 16 points in every triangle showed that
nothing ever looks at them. They are filler between the pieces.

## Try it yourself

**1. Without compression.** What will the lane's textures take in the GPU's memory if they are left as they are? And which pass will get slower, the one that draws surfaces or the one that sends rays?
Run it as it is, then with `compress_textures=0`. The log has a line "on the card in MiB".

    vkplay --model assets/models/night_alley/night_alley.gltf \
        --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0 \
        --camera 0.1,1.15,4.9,0,-4 --size 1920x1080 --frames 200 --set renderer=2 \
        --set upscaler=3 --set quality=1 --set compress_textures=1 --benchmark x.json

### Answers

**1.** 442 MiB instead of 111, four times as much, as the table of formats says. On an RTX 3080 `gbuffer` takes 0.31 ms instead of 0.20, since every pixel reads several textures there, finely. `paths` hardly
notices, 2.23 instead of 2.21: its rays read coarse levels, and wait for other things.

## Further reading

- Ignacio Castaño, "Computing Alpha Mipmaps", 2010:
  <http://the-witness.net/news/2010/09/computing-alpha-mipmaps/>
- Michael Toksvig, "Mipmapping Normal Maps", 2005: where lost normals go
- Cigolle et al., "A Survey of Efficient Representations for Independent Unit
  Vectors", 2014: <https://jcgt.org/published/0003/02/01/>
- Khronos, "KTX File Format Specification", version 2.0:
  <https://registry.khronos.org/KTX/specs/2.0/ktxspec.v2.html>
- The encoder for BC7 that we use: <https://github.com/richgel999/bc7enc_rdo>
