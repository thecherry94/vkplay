# First light

## Why

Without lighting, a red sphere is a red disc: every pixel the same
colour, no shape. Shading by the angle between surface and light is the
least that makes geometry readable, and it is the first appearance of
the question the whole rest of this book is about: how much light
arrives at a point, and how much of it leaves towards the eye.

This chapter's answer is deliberately crude. Step 2 replaces it with
[physically based
materials](../02-real-scenes/02-physically-based-materials.md), steps 4 and 5
with real light transport.

## The idea

**Lambert's cosine law.** A surface facing the light receives the most;
tilted away it receives less, in proportion to the cosine of the angle
between its normal and the direction to the light; facing away, none. A
matte surface scatters what it receives equally in all directions, so
this is also how bright it looks from anywhere.

**A sun** is so far away that its direction is the same everywhere in
the scene: one vector.

**Ambient.** Surfaces turned away from the sun are not black in reality,
because light arrives from the sky and bounces off everything else. We
have none of that yet, so a constant stands in for it. Replacing this
constant by the real thing is, in a sense, the entire road to
photorealism.

## The details

    colour = surface colour × (ambient + sun × max(n · l, 0))

with n the unit normal, l the unit vector towards the sun, ambient 0.2
and sun 0.8, so a surface facing the sun shows exactly its texture
colour.

**Normals must be renormalised per pixel.** The normal is given per
vertex and interpolated across the triangle. Interpolating between two
unit vectors gives a shorter vector, and a shorter normal means a darker
pixel: visible as dull bands in the middle of each triangle.

**Normals are transformed with the object.** Here by the upper 3×3 of
the object's matrix, which is correct as long as objects are only moved,
rotated and scaled evenly. Uneven scaling needs another matrix, the inverse
transpose, or its [more robust
relative](../02-real-scenes/06-one-table-for-all-textures.md#what-went-wrong).

**All of it in linear light.** The texture is decoded on read, the
target encodes on write; the multiplication in between is on real
intensities. Lighting computed on encoded values is too dark in the
mid-tones and shifts colours.

## In our code

{{file: src/scenes/shapes/shapes.slang}}

## Checking it

Two points on the sphere, both visible from the start pose: one facing
the sun, one turned mostly away. The test `shapes_start` requires the
first to be clearly brighter. Measured: (215, 59, 39) against
(153, 39, 25).

The numbers can be checked by hand. The sphere's colour is
(220, 60, 40) as stored, red 0.716 as light. The sunward point has
n · l = 0.94, so it is lit at 0.2 + 0.8 × 0.94 = 0.95: red 0.68, which
encodes to 215. The other point has n · l = 0.31: lit at 0.45, red
0.32, which encodes to 153.

In the picture from behind (in [The depth
buffer](04-depth-buffer.md#checking-it)) the sphere's near side
faces away from the sun and shows the ambient term alone.

## What went wrong

Nothing in the shader. The sun's direction and the two test points were
chosen on paper before the first render, including a check that the cube
does not hide them, and the measured colours matched the predicted ones
to the unit.

## Try it yourself

**1. The dark side in numbers.** The camera behind the scene sees the side of the sphere that no sun reaches. Its colour is stored as (220, 60, 40). Which three numbers will the picture hold there?
Work them out as above, then look (`python3 -c "from PIL import Image; print(Image.open('x.png').getpixel((380, 300)))"`):

    vkplay --scene shapes --size 960x540 --camera 0,1.5,-5,180,-12 --screenshot x.png

### Answers

**1.** (106, 24, 14). A fifth of the light is left: 0.716 · 0.2 = 0.143 of red, which is stored as 106, nearly half of 220. A fifth of the light does not look like a fifth, neither to the
sRGB code nor to an eye.

## Further reading

- Johann Heinrich Lambert, *Photometria*, 1760
- *Physically Based Rendering* (Pharr, Jakob, Humphreys), chapter on
  reflection models, free at <https://pbr-book.org>
