# One table for all textures

## Why

In [step 1](../01-interactive-core/07-binding-data.md) every object was drawn
after binding its own texture. With three objects that is nothing. A real
scene has hundreds of materials with up to five textures each, and every
change of binding costs time. Worse, ray tracing cannot work that way at all:
a ray may hit any object, and the shader must reach that object's textures
without anyone having bound them.

## The idea

Put every texture into one big table, bind the table once, and let
materials refer to textures by **number**. Materials, object positions
and vertices likewise go into a few large buffers that shaders read
directly. What remains per object is a handful of addresses.

This is usually called *bindless* rendering. "Bind once" is nearer the
truth.

## The details

**The table** is a descriptor array of 4096 entries. Two relaxations make it
practical: entries may be empty as long as no shader reads them, and entries
may be added while the GPU is using the table. Entry 0 is a white pixel, so a
material without a texture multiplies by 1 and the shader needs no special
case. (For [normal maps](03-normal-maps-and-occlusion.md) there is one: 0
means "none".)

**Buffer addresses.** A buffer can be asked for its address, and a
shader can use that address like a pointer. Each draw gets four of them:
the frame's data, its vertices, its instance, its material. That is 32
bytes of push constants. (Today there is a fifth, for [things that
move](../06-moving-worlds/02-the-past-of-moving-things.md).)

**Vertices are fetched by the shader.** No vertex buffer is bound; the
vertex shader reads vertex number *id* from its address. Ray tracing
will read the same data the same way when it needs the normal at a hit. It also
means that a vertex may be packed as we like. `load_vertex` unpacks position,
normal, tangent and texture coordinate from 24 bytes instead of 48.

**State that varies per object** is set while drawing instead of
baked into more pipelines: whether back faces are skipped (sheets such as
leaves have two sides) and which winding is the front.

**Mirrored objects.** Scenes save work by placing a mirrored copy: a
scale of −1. That turns every triangle's winding around, so the front
face setting is switched for them. It must also mirror the normal map's
directions. The [bitangent](03-normal-maps-and-occlusion.md#the-details) is a
cross product of two directions that are already in the world, and a cross
product does not mirror by itself. So its sign changes for such objects.

**Holes.** Leaves and fences are flat sheets with a mask. The shader
throws away masked pixels. A shader that may do so keeps the GPU from
writing depth before the shader has run, which weakens the skipping of
hidden pixels, so it is a separate pipeline and its
objects are drawn after the solid ones.

**The surroundings.** A small formula stands in for the sky. A smooth surface
mirrors it sharply, a rough one blurred. How much of it comes back depends on the
roughness, the viewing angle and F₀. Strictly that is a sum over all directions;
a formula fitted to that sum by Brian Karis replaces it (`environment_fit` in the
listing). In step 4 [photographs of real
surroundings](../04-path-tracing/01-light-from-everywhere.md) can take the sky's
place. The formula is what you see when nothing else is asked for.

## In our code

The table:

{{code: src/base/texture_table.cpp#table}}

Fetching vertices:

{{code: src/scenes/model/model.slang#vertex-pulling}}

The fragment shader reads the material's textures by their numbers. What it makes
of them is listed in [Normal maps and
occlusion](03-normal-maps-and-occlusion.md#in-our-code).

{{code: src/scenes/model/model.slang#drawn-surface}}

Light at a point (in step 2 this was part of the same shader; since step
3 a pass of its own, see [The G-buffer](../03-first-rays/02-g-buffer.md)):

{{code: src/scenes/model/lighting.slang#lighting}}

The draw loop, and the passes of a frame. The loop leaves out [what is not in
view](09-view-culling.md) and draws [depth
first](../03-first-rays/02-g-buffer.md#the-details). Of the passes only drawing
and tone mapping are from this step; part 3 has a [plan of the
frame](../03-first-rays/03-shadows-by-ray.md#the-details):

{{code: src/scenes/model/model_scene.cpp#draw-loop}}

{{code: src/scenes/model/model_scene.cpp#passes}}

## Checking it

{{figure: figures/02-test-scene.png}}

    build/debug/vkplay.exe --scene model --camera 0,1.5,7,0,0 --screenshot docs/book/figures/02-test-scene.png

The picture is that of step 2, still without shadows. Everything in this scene is there to be tested. Spheres: smooth gold,
rough gold, smooth red, rough red, no material. Above them a normal map
whose quarters lean right, left, up and down, and the same panel
mirrored. The upper-left quarter is bright in both panels, because the
one that leaned left now leans right. Between them a sheet with holes in
front of a glowing square, and at the right a square flattened to
nothing along its normal. The top row: half in the sky's shadow
(occlusion), a glowing strip, a normal map of strength zero, one on a
mirrored tangent, a squashed sphere, and a texture repeated twice.

`model_lit_content` asserts all of this by colour. `model_roughness` (`--set
view=3`) and `model_metallic` (`view=4`) render the material values themselves
and check them to within 3 of 255: roughness 0.15 and, from a texture, 0.8;
metalness 1, 1 and 0. Swapped channels would show. `model_selftest` resizes
and minimises the window under validation.

## What went wrong

**The same trap as the first triangle.** The first run failed validation:
`SPIR-V Capability DemoteToHelperInvocation was declared`, but the feature was
not enabled. Slang compiles `discard` to the newer "demote" instruction, which
keeps the discarded pixel running as a helper, so that its neighbours can
still work out how coarse a texture to read. As with the [vertex index in step
0](../00-foundation/02-instance-and-device.md#what-went-wrong), the shader
compiler decides which device features are needed, and only validation says
so.

**Tests that saw almost nothing.** A reviewer broke the renderer on
purpose in 21 ways, one at a time: the light from the sky removed or
doubled, occlusion and emission ignored, back faces lit from the wrong
side, exposure without effect. The first set of tests noticed 3. Some
assertions were too loose ("brighter than"), but more often the scene
simply contained nothing that would show the fault. The top row, the
view from behind and the exposure comparison were added for that.

**A flattened object was black.** Exported scenes contain planes scaled
to zero along their normal. The usual matrix for transforming normals is
the inverse transpose, and such an object has no inverse. The *cofactor
matrix* always exists and is the inverse transpose times the determinant.
Lengths do not matter, but the sign does: for a mirrored object the
determinant is negative and the result must be turned around.

## Further reading

- Vulkan Guide, "Descriptor Indexing" and "Buffer Device Address"
- Brian Karis, "Physically Based Shading on Mobile", 2014 (the
  environment fit)
