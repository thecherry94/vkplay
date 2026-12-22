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
root. We compute it once; nothing moves yet.

**Two kinds of picture.** Colours are stored sRGB-encoded. Normals,
roughness and metalness are plain numbers that happen to be stored as an
image; decoding them as colours would falsify them. A picture used both
ways is loaded twice.

**Channels.** glTF keeps roughness in green and metalness in blue of one
image, and occlusion often in red of the same one.

**Tangents.** A normal map gives directions relative to the surface:
along the texture's u, along its v, straight out. Each vertex therefore
needs to know which way u runs. Some files say so; otherwise it is
computed from how position and texture coordinates change across each
triangle. The fourth number, +1 or −1, records whether the texture is
mirrored there.

**What a file may leave out.** Normals (then every triangle is flat and
needs its own vertices), tangents, texture coordinates, materials. Each
has a defined fallback.

**What a file may get wrong.** A file from the internet is untrusted
input. An index pointing past the last vertex would make the GPU read
foreign memory. Everything is checked before use, and an extension the
file declares as *required* but we lack is an error, not a guess.

**Speed.** Unpacking PNG and JPEG takes most of the loading time. The
pictures are independent, so up to eight threads share them.

## In our code

What a loaded scene consists of:

{{file: src/base/model_data.h}}

Tangents:

{{code: src/base/model_data.cpp#tangents}}

The parsing of the file format itself is done by `cgltf`.

## Checking it

`model_loader` reads a scene we generate ourselves
(`tools/make_test_model`), in which every object is there to be tested:
a node inside a turned parent, a mirrored one, one without a material,
one without normals. The `.gltf` and `.glb` versions must give identical
vertices. Seven broken files must be refused: missing, empty, not JSON,
an index out of range, an unknown required extension, cut in half, and
nothing but a header.

## What went wrong

Nothing in the result. A limit to know: our tangents are a simple
average. Modelling tools bake normal maps against a specific algorithm
(MikkTSpace), and where a file omits its tangents, ours can differ
slightly along texture seams.

## Further reading

- glTF 2.0 specification: <https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html>
- Eric Lengyel, "Computing Tangent Space Basis Vectors for an Arbitrary Mesh"
- MikkTSpace: <http://www.mikktspace.com>
