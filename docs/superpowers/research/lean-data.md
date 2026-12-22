# Lean scene data (chapter draft)

Draft for the book, in the book's sections. It becomes a chapter once the
main session has measured the GPU side; every number below that says
*expected* is not measured yet. Everything else was measured on the laptop
with `data_stats` (release build, CPU only).

## Why

A shader spends much of its time waiting for memory. A GPU answers most
reads from caches of a few hundred kilobytes to a few megabytes; what does
not fit there comes from graphics memory, over a bus that all cores share.
Data half the size means twice as much of it in the cache, and rays, which
jump around in a scene, profit most.

Sponza before: 363 MiB of textures, 8.8 MiB of vertices, and one blocking
round trip to the GPU for each of 69 textures.

## The idea

- Textures stay compressed in memory. The GPU unpacks each block of 4x4
  texels as it reads it.
- Vertices are stored in as many bits as their numbers deserve. Positions
  stand apart, because the depth pass, the shadow rays' structures and their
  builds want nothing else.
- Triangles are ordered so that neighbours follow each other, and a vertex
  that was just computed is used again.
- Copies to the GPU go through one piece of memory that is used in turns.

## The details

### Which format for which texture

| What it holds | Format | Bytes per texel | Why |
|---|---|---|---|
| Colour, with or without holes | BC7 (sRGB) | 1 | the best for three or four channels |
| Roughness, metalness, with occlusion | BC7 | 1 | the channels change independently |
| Normals | BC5 | 1 | two channels, each with 8 levels of its own per block |
| Occlusion alone | BC4 | 0.5 | one channel |
| Up to 64x64 texels | RGBA8 | 4 | nothing to gain, and flaws would be large on screen |

A normal map stores only x and y. The third number follows, because the
vector is 1 long and points out of the surface:
`src/base/shaders/scene_data.slang#normal-from-map`.

### Small levels must mean the right thing

"Average four texels" is right only for quantities that add up:

- **Colour**: light adds up, its sRGB code does not. Black and white in
  equal parts give 188, not 128.
- **Holes**: a hole has a colour in the file, often black or pink. It is
  weighted by alpha, so that it does not bleed into the leaf.
- **Coverage**: averages of leaf and hole all come close to one half. With a
  cutoff of 0.75, none would be left. Alpha is scaled until the same share of
  texels is solid as in the original (`texture_bake.cpp#coverage`).
- **Normals**: their average is shorter than 1 the more they differ. It is
  made 1 long again, but
- **roughness** takes in what was lost: from the length follows how far the
  normals spread, and that variance is added to alpha squared, which is
  roughness to the fourth power (`texture_bake.cpp#lost-normals`). Without
  it, distant bumpy metal glitters.

The levels used to be made on the GPU, by halving the picture with a blit,
which does the first of these and none of the others.

### Vertices: 48 bytes become 24

(To be drawn: the vertex buffer as a strip, positions first, then each part.)

| | before | now | largest error |
|---|---|---|---|
| position | 12 | 12, apart | none |
| normal | 12 | 4, octahedral 16+16 | 0.0025 degrees |
| tangent, side | 16 | 4, octahedral 16+15+1 | 0.0043 degrees |
| texture coordinate | 8 | 4 (8 where that is not enough) | 1/16 texel |

The G-buffer stores normals in the same 16+16 bits and rounds them less
carefully, so it cannot show the difference.

A texture coordinate gets 16 bits between the smallest and the largest of
its part of the mesh. Whether that is enough depends on how often the
texture repeats and how large it is, so each part decides for itself; in
Sponza 4785 of 192,496 vertices keep floats. The step is always a power of
two. That costs up to one bit, and buys that 0, 1/2, 1 and every other tile
border come out exactly: two parts that met still meet.

Positions stay floats. 16 bits would save 6 more bytes per vertex, but parts
of a wall that share an edge would be rounded on different grids, and light
would leak through the crack.

### Two passes, one depth

The depth pass now uses another entry point, which reads positions alone.
The second pass keeps only pixels at exactly the depth the first one left,
so both must compute the position to the last bit. A compiler is free to
merge a multiplication and an addition in one shader and not in the other.
`precise` forbids that. slangc accepts `precise` on `mul(M, v)` and then
ignores it (no `NoContraction` in the SPIR-V), so the sums are written out:
`scene_data.slang#position`.

### The order of triangles, and the numbers of triangles

A ray reports "triangle 17 of object 3", and the shader looks up indices
51 to 53. Reordering is harmless because it happens in `ModelData::indices`
right after loading: the index buffer and the acceleration structures are
both made from that one array afterwards. `accel_plan` now also checks that
an object's number leads to the very index range its structure was built
from.

### Materials and objects

A material takes 36 bytes instead of 80: sixteen numbers of 16 bits, and
the sizes of its textures for rays that choose a mip level. An
object takes 80 instead of 144: the matrix without its constant last row,
and no matrix for normals, which three cross products give
(`scene_data.slang#normal-matrix`). There are only a hundred of each; the
gain is not the memory but that a hit has 116 bytes to read here instead of 224.

### The encoder and the file format

`bc7enc_rdo` (MIT or public domain, pinned): plain C++ without Intel's ISPC
compiler, so it builds with what we have on Windows and Linux; it covers all
three formats and brings a decoder, which `data_stats` uses to measure the
loss. ISPCTextureCompressor and bc7e are faster but need ISPC;
DirectXTex is made for Windows.

Compressing takes seconds, so results are kept in `build/texture-cache`. The
file's name is a hash of the picture file and of all settings; a hit skips
even unpacking the JPEG. The format is KTX2 rather than DDS: it names
formats by Vulkan's own numbers, has a place for notes (we keep a checksum
there) and is what glTF uses for compressed textures.

A cache file is not to be trusted: `texture_cache.cpp#read` accepts six
formats, computes from width and height what everything else has to be, and
compares.

### Uploads

`upload.cpp#copies`. Three segments of 32 MiB; a texture may be split
between them by rows of blocks. The plan is made and checked before anything
is recorded (`upload_plan.cpp`).

## In our code

`base/texture_bake`, `texture_cache`, `texture_image`, `upload`,
`upload_plan`, `vertex_pack`, `mesh_order`; reading side:
`shaders/scene_data.slang`. Switches, all for judging: `--set
compress_textures=0`, `mesh_order=0`, `lean_depth=0`.

## Checking it

- `vertex_pack`: errors; the shader's own reading code, run on the CPU
  against the original data; 18 kinds of damaged data.
- `texture_bake`: levels, compression, cut, damaged and random files, 3000
  random upload plans and 14 damaged ones.
- `accel_plan`: attributes offered as positions, wrong format, a wrong
  object's number.
- `gpu_upload`: every byte read back (needs the GPU).
- `scripts/measure-lean-data.ps1 -Old <older vkplay.exe>`: about a minute.

### Results

Sponza, release build. The machine was busy with other work, so times are
rough; the same runs were repeated three times.

| | before | after |
|---|---|---|
| textures | 362.7 MiB | 90.7 MiB |
| vertices | 8.81 MiB | 4.42 MiB, 2.20 of it positions |
| indices | 3.00 MiB | 3.00 MiB |
| materials (26) | 2080 bytes | 936 bytes |
| objects (103) | 14,832 bytes | 8240 bytes |
| loading, CPU | about 190 ms | about 115 ms (88 loading, 14 ordering, 13 packing) |
| first start with a model | the same | 8 to 11 s (Damaged Helmet 1.6 to 1.9 s) |

What compression costs, largest level, against the file:

| | textures | PSNR | worst texture |
|---|---|---|---|
| Sponza, colour | 21 | 41.1 dB | 34.9 dB |
| Sponza, colour with holes | 3 | 44.2 dB | 42.9 dB |
| Sponza, normals | 24 | 43.1 dB, 0.77 degrees on average | 34.9 dB |
| Sponza, roughness and metalness | 20 | 44.2 dB | 34.4 dB |
| Damaged Helmet, colour | 2 | 50.4 dB | 48.0 dB |
| Damaged Helmet, normals | 1 | 54.4 dB, 0.11 degrees | |
| Damaged Helmet, occlusion | 1 | 50.0 dB | |
| Damaged Helmet, roughness and metalness | 1 | 42.1 dB | |

### Expected on the GPU

- Textures: less waiting in `gbuffer` and `paths`. The size falls to a
  quarter; the gain in time depends on how often the cache misses today.
- Depth pass: 12 bytes per vertex instead of 48. Vertex work is a small
  part of the G-buffer pass in Sponza, so expect a small gain.
- Order of triangles: next to nothing in Sponza, whose file is already in
  good order (0.815 vertices computed per triangle before, 0.811 after);
  more in models straight out of a modelling program (MetalRoughSpheres
  0.846 to 0.688).

If a switch shows no gain in the script, the rule "no gain, no code"
applies to that part.

## What went wrong

- Two of Sponza's normal maps have texels that point *into* the surface
  (0, 255, 1 in the file, up to 40 % of the picture). With z rebuilt they
  point outwards. A check of 16 points in every triangle showed that the
  filler between the pieces is never looked at.
- Opacity micromaps, written at the same time on another branch, read alpha
  from the plain pixels, which a baked texture no longer has. They now unpack
  the compressed texture, so they judge the very texels the shader reads.
- `f16tof32` unpacks the materials' numbers. slangc turns it into types of
  16 bits, which are a feature the device has to be asked for, and we do not
  ask. Neither the compiler nor `spirv-val` minds. `unpackHalf2x16ToFloat`
  does the same without them, and the test `shader_capabilities` now compares
  every compiled shader with what `gpu.cpp` switches on.
- The first version ordered and packed the parts one after the other. That
  took 100 ms for Sponza, about what the texture cache had just saved. The
  parts are independent, so now all cores share them: 27 ms.
- The first version of the coverage rule gave up when many texels had the
  same alpha, which is the rule and not the exception in masks drawn in
  black and white: 1.6 % of the texels were left of 25.8 %.

## Not done

- Indices with 16 bits (all parts of Sponza have fewer than 65,536
  vertices): about 1.5 MiB more, but two index types in every shader.
- The cache never throws anything away.
- The KTX2 files have not been checked with Khronos' validator.
- The reference path tracer reads the compressed textures too. For a
  reference that is to match the files, give it `compress_textures=0`.

## Further reading

- Castano 2010, *Computing Alpha Mipmaps*
- Toksvig 2005, *Mipmapping Normal Maps*
- Cigolle et al. 2014, *A Survey of Efficient Representations for
  Independent Unit Vectors*
- Khronos, *KTX File Format Specification 2.0*

## Lines for CLAUDE.md, once this is merged

- `src/base/vertex_pack.*`: vertices as the GPU gets them, positions first;
  `mesh_order.*`: order of triangles (only before upload and structures).
- `src/base/texture_bake.*`, `texture_cache.*`, `texture_image.*`: mip
  levels by meaning, BC4/5/7, KTX2 files in `build/texture-cache` (may be
  deleted at any time). Raise `kBakeVersion` in `model_data.cpp` whenever the
  same picture leads to other bytes.
- `src/base/upload.*`, `upload_plan.*`: the staging ring and its checks.
- `src/base/share_work.h`: independent pieces of work on all cores.
- `tools/data_stats`: bytes, errors, PSNR and load time of glTF files.
- `--set` is applied before `create()`. `compress_textures`, `mesh_order`,
  `lean_depth` (1/0) decide how the model scene is made.
- Shaders read vertices, objects and materials only through the functions of
  `scene_data.slang`; normal maps through `normal_from_map` (z is not stored).
- Colour textures are no longer always `R8G8B8A8_SRGB`.
