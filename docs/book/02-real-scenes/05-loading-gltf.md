# Loading a real scene

## Why

Cubes and spheres made by code only go so far. Real scenes come from
modelling programs, as files with thousands of objects, dozens of
materials and images. The renderer needs one format it understands well.

## The idea

**glTF** is the exchange format made for this: nearly every tool writes
it, and it stores data the way a GPU wants it. A `.gltf` file is a JSON
description with separate files for numbers and images; a `.glb` packs
the same into one file.

It describes *meshes* (triangles, each part with a material),
*materials* (the numbers and textures of the previous chapters), and a
tree of *nodes* that says where each mesh stands. A chair modelled once
can appear forty times.

Our loader turns this into plain arrays, with no GPU involved: vertices,
indices, materials, pictures, and a list of "this part, placed here".

## The details

**The node tree is flattened.** A node's place is relative to its
parent. The final position is the product of all matrices up to the
root. We compute it once. (Things that move, and for which it is computed again
in every frame, are the subject of [part 6](../06-moving-worlds/01-things-that-move.md).)

**Two kinds of picture.** Colours are stored sRGB-encoded. Normals,
roughness and metalness are plain numbers that happen to be stored as an
image; decoding them as colours would falsify them. A picture used both
ways becomes two textures.

**Channels.** glTF keeps roughness in green and metalness in blue of one
image, and occlusion often in red of the same one.

**Finished on the CPU.** The mip levels of a model's textures are calculated by what their
numbers stand for, light, holes or directions, and then compressed. Vertices are packed to half
their size. How, and what it brings, is told in [Lean scene data](11-lean-scene-data.md).

**Tangents.** A normal map gives directions relative to the surface:
along the texture's u, against its v (v runs down the image, the normal
map's green points up), and straight out. Each vertex therefore
needs to know which way u runs. Some files say so; otherwise it is
computed from how position and texture coordinates change across each
triangle. The fourth number, +1 or −1, records whether the texture is
mirrored there.

A normal map is *baked*: a tool computes it from a finer model, using
certain tangents, and only the same tangents give the finer model's
surface back. By common agreement, and by the glTF specification, these
are the ones of **MikkTSpace**, a small library by Morten Mikkelsen. We
use the original code. It weighs each triangle by its angle at the vertex
and averages only over triangles that are connected and whose texture
is the same way round. Where a texture is mirrored along an edge, the two
sides need different tangents, so the vertices there are split in two. It
runs only where a material has a normal map: elsewhere nobody would see
it, and an average is quicker.

**Moving a texture.** The extension `KHR_texture_transform` scales, turns
and shifts a texture, and a mesh can carry several sets of texture
coordinates for a texture to choose from. Our vertices have room for one
pair of coordinates. If all textures of a material agree, the result is
computed once, while loading, and the renderer never knows. If they do
not, the first texture decides (base colour, then roughness, normal,
emissive, occlusion) and those that disagree are left out: a texture in
the wrong place looks worse than none.

**Colours at the vertices** can multiply the material's. When all
vertices of a part agree we put that colour into a copy of the material.
Colours that vary are ignored with a warning.

**Surfaces we cannot draw.** glTF has extensions for clear coats, glass,
velvet and more. Glass came later, [thin](../05b-air-fire-water-glass/08-glass.md) and
[solid](../05b-air-fire-water-glass/11-glass-that-bends.md). For the others our material
model has nothing. The loader looks whether an extension is actually used (a clear coat of strength 0
is not) and names what is missing. *Unlit* materials, always in their own
colour, become black surfaces that glow in it, which is close: exposure
still changes them, and once light bounces they light their
surroundings.

**What a file may leave out.** Normals (then every triangle is flat and
needs its own vertices), tangents, texture coordinates, materials. Each
has a defined fallback.

**What a file may get wrong.** A file from the internet is untrusted
input. An index pointing past the last vertex would make the GPU read
foreign memory. Every range is checked before anything is read, and an
extension the file declares as *required* but we lack is an error, not a
guess. The same holds for one we have, used in a way we cannot show.

**Saying it once.** A model with ten thousand glass parts must not write
ten thousand lines. Warnings are collected by kind and logged at the end:
the kind, the count, the first three names.

**Speed.** Unpacking PNG and JPEG takes most of the loading time: for
Sponza about 1.5 of 1.8 seconds of processor time, against 0.05 for the
geometry. The pictures are independent, so up to sixteen threads share
them, and the geometry is read meanwhile. That took Sponza from about
0.25 to 0.17 seconds. It cannot get much faster this way: the slowest
single picture sets the limit. A picture used both as a colour and as
data is unpacked once and copied. Since the finished textures are kept on disk, the order has turned around, and nearly all of the time goes
into tangents. How they came to share the cores, too, is told in [Opening quickly](../07-large-worlds/02-opening-quickly.md).

## In our code

What a loaded scene consists of:

{{file: src/base/model_data.h}}

Tangents, exact and averaged:

{{code: src/base/tangents.cpp#mikktspace}}

{{code: src/base/tangents.cpp#average}}

Where a texture is moved to:

{{code: src/base/gltf_materials.cpp#uv-mapping}}

Checking ranges with numbers one cannot trust:

{{code: src/base/gltf_guards.cpp#ranges}}

The parsing of the file format itself is done by `cgltf`. All else is ours, one file for each subject:

{{code: src/base/gltf_loader.h#loader-files}}

And the order in which they get their turn:

{{code: src/base/model_data.cpp#loader-order}}

## Checking it

`model_loader` reads a scene we generate ourselves
(`tools/make_test_model`), in which every object is there to be tested:
a node inside a turned parent, a mirrored one, one without a material,
one without normals. The `.gltf` and `.glb` versions must give identical
vertices. Broken files must be refused with a reason: missing, empty,
cut in half, an index out of range, an unknown extension, sizes and
counts chosen to overflow. Unusual but valid ones must load: sparse data,
and an image named 日本.png written in three different ways.

`model_features` covers what the loader computes: tangents against values
worked out by hand (two triangles of 90° and 45°, a mirrored pair of
squares that must grow from 6 to 8 vertices), moved textures, vertex
colours, every extension both in use and present without effect, and
files made to be slow.

**Changing the loader without changing what it does.** It had grown to one file of 1800 lines, and was cut into one for each subject.
Tests are not enough for such work: they look at what somebody has thought of. `tools/measure/same_models.py` loads every glTF file it
finds with the program before and after the change. It compares a checksum for each part of a model, and every warning and refusal word
for word. And it damages our small scenes by chance, a number here, a name there, a list that is gone, in 3000 ways that are the same
every time. Of 3429 files none was different. With three mistakes made on purpose, a tint cut off, one word of a warning and an
umbrella that does not travel, it found all three.

The best check of the tangents came for free. Sponza brings its own, and
`tools/model_stats` computes them again:

| Sponza's own tangents against | mean | more than 1° off | mirrored wrongly |
|---|---|---|---|
| MikkTSpace | 0.007° | 0.00 % | 0 of 786 747 corners |
| our former average | 2.9° | 24 % | 18 562 |

Damaged Helmet has a normal map and no tangents. The average differed
from MikkTSpace by 1.0° in the mean and by more than 10° at 0.8 % of the
corners. Splitting adds no vertices to it: 14 556 before and after.

## What went wrong

**A file could crash the program.** The first version relied on the
parser library's own validation, which computes offset + stride ×
(count − 1) + size. A reviewer wrote a file with a stride of 2⁶²; the
sum overflowed, came out small, the check passed, and the program read
memory that was not its own. A count of 10¹⁸ asked for more memory than
exists and ended the program without a message. The check above never
adds or multiplies a number from the file before knowing it is small.

**A valid file could too.** A texture called 日本.png crashed the loader
on Windows. Converting a path to the system's old 8-bit text throws an
exception when a character does not fit, and an exception leaving a
worker thread ends the program. File names are now UTF-8 throughout, and
the threads catch what goes wrong inside them.

**Data that was silently nothing.** glTF can store an attribute as "all
zero except these few" (*sparse*). The function used to read single
values returns failure for that, the failure was ignored, and the object
vanished without a word.

**The repair needed repairing.** After these fixes about 2700 more
damaged files were thrown at the loader. One still crashed it: the
library steps through sparse replacements with the wrong stride, past
the end of the data. Others did not crash but were as useless: 857 bytes
that asked for gigabytes of zeros, brackets nested a hundred thousand
deep that kept the parser busy for minutes, one infinite coordinate that
blanked the whole picture, and a texture name that would have made us
contact another computer. The lesson is to ask of every number in a file
not only "is it inside the data?" but also "how much work or memory does
it cause?".

**The specification contradicts itself.** The description of
`KHR_texture_transform` gives a formula and an example, "the lower left
quarter of the image". The formula turns the other way than the example.
Two well-known viewers, Khronos' own among them, turn like the example,
and so do we; the example is now a test.

**A good library that trusts its input.** MikkTSpace is made for honest
models. Its time grows with the square of the number of triangles that
meet in one place, and its recursion gets as deep as there are triangles
around a vertex. Reading its code before using it suggested three files
that would hang or crash it: one triangle repeated 300 000 times, a fan of
100 000 triangles, and 200 000 points closer together than a float can
halve. (With our limit removed, the test with these three had not finished
after 40 seconds; with it, all tests together take three.) So we count corners per place first and fall back to the
average, with a warning, when there are too many. Triangles with two
corners in one place are kept from it altogether: it searches the whole
mesh for each.

**A guard who reads differently.** The brackets were counted by code that
took every quote for the beginning of a string. The parser does not: to
it `1"` is a word, and what follows is no string. So 160 000 brackets
behind such a word went unseen, and the parser was busy for a minute. Who
checks a text for somebody else has to read it exactly as they do.

**Small files, large pictures.** A PNG of 65 KB can unpack to gigabytes,
and we asked how large a picture is after unpacking it. Its first bytes
say it, so now they are asked first.

## Try it yourself

**1. Half a file.** A model often comes as two files, a text and a block of numbers. Cut off the second one after 20 000 of its 54 652 bytes. What should a good loader do: draw what is there, stop with a
message, or crash? What does ours do?

    mkdir half
    cp assets/models/test_scene.gltf half/
    head -c 20000 assets/models/test_scene.bin > half/test_scene.bin
    vkplay --model half/test_scene.gltf --screenshot x.png

### Answers

**1.** "the file is shorter than it says", and exit code 1. The text promises more bytes than there are, and nothing is read before that has been compared. Whoever draws what is there would hand the GPU
numbers of vertices that do not exist.

## Further reading

- glTF 2.0 specification: <https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html>
- Eric Lengyel, "Computing Tangent Space Basis Vectors for an Arbitrary Mesh":
  <https://terathon.com/blog/tangent-space.html>
- MikkTSpace: <http://www.mikktspace.com>
