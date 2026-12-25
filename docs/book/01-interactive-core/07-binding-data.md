# Getting data to shaders

## Why

A shader needs more than vertices: the camera's matrix, where the sun
is, which texture to read, where this particular object stands. How
that data reaches the shader is the part of Vulkan with the most
machinery, and the choice made here shapes how a renderer scales to
thousands of objects.

## The idea

Three channels, by how often the data changes:

- **Per frame** (camera, light): a small **uniform buffer**, written by
  the CPU once per frame and read by every draw call.
- **Per object** (its placement): **push constants**, a few bytes
  written directly into the command stream before each draw. The
  cheapest channel, and the smallest: 256 bytes are guaranteed from
  Vulkan 1.4 on (128 before).
- **Resources** (buffers, textures): **descriptors**, which are
  references the shader reads through.

Descriptors normally live in *descriptor sets* that are allocated from
pools, filled, kept alive and bound. For a handful of objects we skip
all of that with **push descriptors**: the references are written into
the command stream at draw time, like push constants. Part of core
Vulkan since 1.4.

## The details

**The layout is a contract.** The *descriptor set layout* and the
*pipeline layout* state what the shaders expect. Each descriptor has a
number, its *binding*. Here binding 0 is a uniform buffer and binding 1 a
texture with its sampler, and there are 64 bytes of push constants for the
vertex stage: one 4×4 matrix. The shader declares the same bindings.
The pipeline is built against the layout, and the same layout is named
again when data is pushed.

**One uniform buffer per [frame in
flight](../00-foundation/04-frames-and-swapchain.md).** While the CPU prepares frame
N+1, the GPU may still be drawing frame N. Writing frame N+1's camera
into the buffer frame N is reading from would make frame N jump. So
there are two buffers, and each frame uses the one belonging to its
frame slot.

**Matching memory layouts.** The uniform data is a C++ struct copied
byte for byte into a struct declared in the shader. They must agree on
size and alignment of every member. Shader languages align a 3-float
vector to 16 bytes; C++ does not. Our structs sidestep the question by
containing only 4-float vectors and 4×4 matrices.

**Rows or columns.** A 4×4 matrix is sixteen numbers, and there are two
orders to store them in. GLM stores column after column. Slang, coming
from the Direct3D tradition, assumes row after row by default. Copy one
into the other unconverted and every matrix arrives transposed. We
compile all shaders with `-matrix-layout-column-major`, so a GLM matrix
is copied unchanged and the shader multiplies as the maths is written:
`mul(M, v)`.

**Where this goes.** Pushing two descriptors per object is fine for
three objects and wasteful for three thousand. Step 2 replaces the
per-object texture binding with [one table of all
textures](../02-real-scenes/06-one-table-for-all-textures.md), bound once,
that shaders index by number. Ray tracing needs that form anyway: a ray
can hit any object, so every texture must be reachable at once.

## In our code

The contract:

{{code: src/scenes/shapes/shapes_scene.cpp#layout}}

The per-frame data, C++ side and its write:

{{code: src/scenes/shapes/shapes_scene.cpp#frame-data}}

{{code: src/scenes/shapes/shapes_scene.cpp#frame-data-write}}

Pushing descriptors and constants, then drawing, per object:

{{code: src/scenes/shapes/shapes_scene.cpp#draw-objects}}

The shader side:

{{file: src/scenes/shapes/shapes.slang}}

The compiler flag:

{{file: cmake/Shaders.cmake}}

## Checking it

Every image test of the `shapes` scene depends on all three channels: a
wrong camera matrix moves every asserted world point off its pixel, a
wrong object matrix moves the cube or sphere, a wrong texture binding
changes the colours asserted.

**What nothing checks: one uniform buffer per frame slot.** A reviewer
changed the scene to use the same buffer for every frame and all tests
still passed, without a validation message. The validation layers
cannot see the CPU writing through mapped memory, and in a screenshot
the camera does not move, so both frames hold the same data anyway. On
a real GPU the symptom would be an occasional one-frame camera jump
while flying. In this scene the rule is kept by reading the code, which is
the weakest kind of check. For scenes that remember earlier frames there is
a better one since then: `--late`, in
[Skins](../06-moving-worlds/04-skins.md). It does not help here, because the
last frame, the only one in the picture, has no next one to overwrite it.

## What went wrong

Nothing was observed going wrong, because the matrix layout question was
settled before the first render: the flag and the convention were
written into the plan, and the first picture was correct. This is
recorded because it is the classic first-3D-picture failure. With the
default layout the symptom would have been an empty or wildly distorted
image with no error from anywhere, since a transposed matrix is still a
valid matrix.

## Further reading

- Vulkan specification, "Resource Descriptors", with "Push Descriptor
  Updates" and "Push Constant Updates"
- Slang user's guide, "Matrix Layout":
  <https://shader-slang.org/slang/user-guide/a1-01-matrix-layout.html>
- Vulkan Guide, "Mapping Data to Shaders":
  <https://docs.vulkan.org/guide/latest/mapping_data_to_shaders.html>
