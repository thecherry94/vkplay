# Normal maps and occlusion

## Why

A brick wall has joints a centimetre deep, a leather chair has pores, a
helmet has scratches. Building them out of triangles would take millions
where a flat square has two. And the three numbers of the [previous
chapter](02-physically-based-materials.md), base colour, roughness and
metalness, are rarely the same all over an object: the scratch is
shinier than the paint around it.

## The idea

Both can come from pictures. A material's **textures** are laid over the
surface like the checker image over the floor in [step
1](../01-interactive-core/06-textures-and-mipmaps.md), but only one of them
holds colours in the usual sense:

- *Base colour*, as before.
- *Roughness and metalness*, two numbers in two channels of one image.
- A **normal map** holds directions: at each spot, which way the surface
  would face if the detail were really there. Lighting asks a surface
  nothing but its colour, its roughness and its normal. Bend the normal,
  and a flat square is shaded as if it had joints and pores.
- An **occlusion map** says how much of its surroundings each spot can
  see. The bottom of a joint sees only a strip of sky and is therefore
  darker.

The trick has limits. A normal map changes the shading, never the shape:
the outline stays straight, and the bumps cast no shadows on each other.

## The details

**Directions relative to the surface.** The same brick picture must work on
a wall facing north and on one facing east. So the map does not store
directions in the world but relative to the surface, in what is called
**tangent space**. Its three axes are the *tangent*, which points along the
image's u; the *bitangent*, against its v (v runs down the image, so this
axis points up in it); and the normal n, straight out.

{{diagram: diagrams/tangent-space.svg}}

**Numbers as colours.** A component of a direction lies between −1 and 1, a
channel of the image between 0 and 255. Hence, with the channel c scaled
to 0..1:

$$
t = 2c - 1
$$

$$
n' = t_x \, \text{tangent} + t_y \, \text{bitangent} + t_z \, n
$$

and the result is brought to length one. Red 204 becomes 0.6, green 128
becomes 0.004 (zero falls between two steps of an 8-bit number), blue 230
becomes 0.8. This direction leans along the tangent, by 37°. A spot that
is flat is stored as (128, 128, 255), which is why normal maps look light
blue.

**Not colours, though.** These images hold plain numbers. Read as sRGB
colours, like the base colour, they would be bent by a curve that has no
business there: 128 would become 0.22 instead of 0.5, and every flat spot
would lean. The same goes for roughness, metalness and occlusion.

**Strength.** A material may scale $t_x$ and $t_y$ before the sum. At 0
the map does nothing.

**Where the tangent comes from.** Each vertex carries one, from the file or
[computed by the loader](05-loading-gltf.md#the-details). The bitangent
follows from tangent, normal and a sign that says whether the texture is
mirrored at that place.

**Occlusion** is a number r from 0, sees nothing of its surroundings, to 1,
sees all of them. With a strength s it becomes

$$
\text{occlusion} = 1 + s \, (r - 1)
$$

and multiplies only the light that comes from everywhere: the sky. It must not
darken the sun, which comes from one direction and is either blocked or not.
That question gets a real answer in [Shadows by
ray](../03-first-rays/03-shadows-by-ray.md). Occlusion itself is an answer
prepared in advance, by the program that made the model. It knows the object
alone and nothing about what stands next to it.

**Which side is real.** From here on a point has two normals, the bent one
for shading and the one its triangle really has. Mixing them up is a
mistake with visible consequences, and [The
G-buffer](../03-first-rays/02-g-buffer.md#the-details) stores both.

## In our code

What the fragment shader makes of the material's textures. (How it gets at
them is the subject of [One table for all
textures](06-one-table-for-all-textures.md), where the lighting that uses
the occlusion is listed too.)

{{code: src/scenes/model/model.slang#surface}}

## Checking it

{{figure: figures/02-test-scene.png}}

    build/debug/vkplay.exe --scene model --camera 0,1.5,7,0,0 --screenshot docs/book/figures/02-test-scene.png

The two grey panels to the left and right of the sheet with holes are flat
squares with the same normal map. Its quarters lean by 0.6 to the right, left,
up and down; the colour of the first quarter is the (204, 128, 230) from
above. The sun stands to the upper right, so of two opposite quarters the one
leaning towards it must be brighter. The test `model_lit_content` asserts
that, and the colours of two of the others: (132, 136, 142) for the one
leaning left, which the sun misses and the bluish sky lights, and (96, 94, 91)
for the one leaning down, which sees mostly brownish ground, to within 6 of
255. The right panel is a mirrored copy and must be lit like an unmirrored
one.

In the top row, the panel on the far left is occluded in its left half. The
test asks that this half is darker, and above all in blue, the colour of the
sky. Next to the middle are the normal map with strength 0, which must look
flat, and one whose tangent carries the opposite sign: there up and down
change places.

## What went wrong

**Nobody would have noticed.** When a reviewer broke the renderer on
purpose, the first tests did not see most of the breakages, among others
because the test scene had nothing that was occluded. The panels of the
top row were added for that; the whole story is told in [One table for all
textures](06-one-table-for-all-textures.md#what-went-wrong).

**A gap that is still open.** The tests check occlusion on a rough surface.
When the renderer was broken once more in step 3, one breakage passed them
all: leaving occlusion out of the *mirrored* surroundings (see [The
G-buffer](../03-first-rays/02-g-buffer.md#what-went-wrong)).

## Further reading

- James Blinn, "Simulation of Wrinkled Surfaces", SIGGRAPH 1978, the
  origin of bending normals
- Zhukov, Iones and Kronin, "An Ambient Light Illumination Model", 1998,
  an origin of occlusion
- glTF 2.0 specification, "Materials", for what each channel holds
