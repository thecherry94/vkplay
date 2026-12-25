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

{{figure: figures/02-bumps.png}}

Not one triangle is different between the two. The rim shows the limit: it is as
round on the right as on the left. This is a vessel from [a scene we built
later](../05-real-time/01-motion-and-history.md), drawn with the renderer of this
part. For the left picture the scale of every normal map was set to 0 in a copy
of the file:

    build/release/vkplay.exe --model assets/models/showcase/showcase.gltf --camera 0.3,1.35,-1.4,28,-10 --set sun_azimuth=62 --set sun_elevation=40 --set sun_size=0.53 --set shadow_rays=16 --set exposure=1.4 --screenshot shot.png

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
blue. Our shaders read only red and green. The direction is one long and
points out of the surface, so the third number follows from the other two.

**Not colours, though.** These images hold plain numbers. Read as sRGB
colours, like the base colour, they would be bent by a curve that has no
business there: 128 would become 0.22 instead of 0.5, and every flat spot
would lean. The same goes for roughness, metalness and occlusion.

**Strength.** A material may scale $t_x$ and $t_y$ before the sum. At 0
the map does nothing.

**Where the tangent comes from.** Each vertex carries one, from the file or
[computed by the loader](05-loading-gltf.md#the-details). The bitangent
follows from tangent, normal and a sign that says whether the texture is
mirrored at that place:

$$
\text{bitangent} = \text{sign} \cdot (n \times \text{tangent})
$$

**In which space?** An object may be stretched more in one direction than in
another. Then it matters whether the bitangent is built first and turned
along with the object, or built from normal and tangent once these are in the
world. Say the texture lies askew on a square and the square is stretched to
twice its width: turned along, tangent and bitangent end up 127° apart, built
afterwards 90°. The second is what glTF means, and the authors of
MikkTSpace, with whose tangents most normal maps are made: what goes
from the vertices to the pixels is normal, tangent and sign, nothing else. So
normal and tangent are turned and brought to length one at each corner, and
the bitangent is built there. One thing is lost on the way. A cross product
does not mirror along with an object that is placed with a scale of −1, so
for those the sign changes.

**Bumps seen flat.** Look along a bumpy road. The far side of a real bump is
hidden behind its top. A painted one hides nothing: its far side is seen although it
faces away, and a surface that faces away reflects nothing. The pixel is black. Even
where it still faces us a little, it mirrors to a place below the road, and that light
is lost too. Seen from 4 to 15 degrees above the ground, a white, smooth metal with
bumps leaning up to 25 degrees returns 50 to 63 % of the light. It should return all of it.

So a normal is only believed as far as it makes sense: what it mirrors to must not lie below the
triangle. Exactly along it would not do. No surface is a perfect mirror, and half of
what scatters around that direction would still go into the ground. So the direction must
rise a little, and a normal that does not manage that is turned towards the triangle's own, just far
enough. How much is a little? Call the cosine between v and the triangle's normal the viewer's height h:
0 for somebody who looks along the triangle, 1 for somebody straight above. (It has nothing to do with the
half vector of the last chapter.) For a viewer who is low, a little is a quarter of h. For one who
looks straight down it is nothing: a bump that mirrors no light into the ground from there
is to stay as it was painted. One formula says both, h (1 − h) / 4.

How far to turn can be calculated. Let a be the angle between the two normals and s
the cosine between v and the direction in which the bump leans. Then the mirrored
direction has the height

$$
h \cos 2a + s \sin 2a
$$

and setting this to h (1 − h) / 4 gives 2a. A normal that points into the triangle is folded out of
it first, like a page.

Now the same road returns 92 to 98 %. The price is some relief: from 4 degrees above it,
half of its normals are turned, all those that lean away, by 18 degrees on
average. From 30 degrees above it is 38 % by 8 degrees, from 60 none. A smooth normal at
the edge of a ball built from few triangles can turn away as well, and is caught in
the same way.

One flaw stays. Matt surfaces mirror nothing, and light on them should not depend on where the
viewer stands. With turned normals it does a little, where bumps are steep and the viewer
is low. Calculated for a sun 44 degrees high and bumps that lean up to 14 degrees: walking around
them at 30 degrees or more, the light changes by 0.1 % at most, at 10 degrees by up to 5 %. With bumps up to
25 degrees it is 1.4 % from 45 degrees and up to 14 % from 10. The path tracer in Blender, Cycles, keeps two normals for this reason, the turned one for
what is mirrored and the painted one for what is scattered. We keep one.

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

The rule for bumps that turn away, for the rasterizer and every path alike:

{{code: src/base/shaders/pbr.slang#seen-normal}}

The three axes at a corner, for everybody who needs them:

{{code: src/base/shaders/scene_data.slang#tangent-frame}}

The direction in a normal map:

{{code: src/base/shaders/scene_data.slang#normal-from-map}}

What the fragment shader makes of the material's textures. The parts about water and rain
[came later](../05b-air-fire-water-glass/05-wet.md). (How it gets at
them is the subject of [One table for all
textures](06-one-table-for-all-textures.md), where the lighting that uses
the occlusion is listed too.)

{{code: src/scenes/model/visible_surface.slang#surface}}

## Checking it

{{figure: figures/02-test-scene.png}}

    build/debug/vkplay.exe --scene model --camera 0,1.5,7,0,0 --screenshot docs/book/figures/02-test-scene.png

(This is the picture of step 2. Today the same command draws shadows too, and
rough metals are [brighter](02-physically-based-materials.md#light-that-meets-several-facets).)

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

The scene `bumps` belongs to [part 4](../04-path-tracing/03-proving-it-right.md), which explains why white
things must vanish in white light. It is a floor of three white metals, seen from 18
degrees above it and less, and before it a small sheet whose normals point into it. The reference picture, from a tracer with its own version of the rule, must be
white: it loses 0.6 % as a whole and 4.3 % in the worst of 64 regions. Without the
rule it was 8.8 and 41 %.

## What went wrong

Most of these stories are from later, when there were path tracers to compare
with ([part 4](../04-path-tracing/02-following-light.md)). They stand here because normals are what they are about.

**Nobody would have noticed.** When a reviewer broke the renderer on
purpose, the first tests did not see most of the breakages, among others
because the test scene had nothing that was occluded. The panels of the
top row were added for that; the whole story is told in [One table for all
textures](06-one-table-for-all-textures.md#what-went-wrong).

**Two answers to one question.** The rasterizer and the reference path
tracer built the bitangent first and turned it along. The [faster
paths](../05-real-time/03-faster-paths.md) built it in the world. Both had
been tested against each other, on scenes in which nothing with a normal map
was stretched unevenly, and there the two are the same. A reviewer worked out
that they must differ by up to 37° otherwise. The scene `relief`, made for this, has
two stretched walls, one of them mirrored, and a squashed ball. In it the two
pictures differed by 4.1 % of the red as a whole and by 43 % in one region of 64. Now one
function answers for all shaders, the independent tracer has its own version
of the same rule, and all of them are compared in `relief`.

**Black specks that were always there.** In a map of the remaining errors of the
[denoiser](../05-real-time/05-denoising.md) some pixels stood out that were black in
the *correct* picture: 138 of 14 400 on the wet street of [the night
lane](../05b-air-fire-water-glass/01-a-street-at-night.md). We wrote out how
far each normal faces the viewer, and all 138 faced away. The rasterizer and both path
tracers had always agreed about them, the independent one included, because each had
the same gap. Agreement proves that two programs do the same, not that it is right. That
took white light, in which nothing may be dark. The repair changed two references
beside the new one: `relief` became 0.5 to 0.7 % brighter, depending on the colour, `sheet` 0.05 to
0.07 %.

**White light sees no direction.** The first version of the rule was shorter: raise the
mirrored direction r and take the normal halfway between it and the viewer, v + r. The
bumpy floor became as white as it should. Only when we calculated, for this chapter, how
far the normals are turned, the answer was 53 degrees at a flat angle, for bumps
that lean 25 at most. Seen flat, v and r point in nearly opposite directions and cancel,
and what remains is whatever r has to the side: the normal tips over sideways. In
white light, which comes from everywhere, nobody sees that. A lamp to one side would
have shown it.

**The check had the same blind spot.** With the rule in place we counted the black pixels
once more: 2 instead of 138. In these two the normal pointed almost straight away from
the viewer, and *into* its triangle. Models have such places. The rule let them pass,
because a normal and its opposite mirror to the same direction. The independent tracer
let them pass as well: it finds the same normal in another way, but the question it asks
was thought up by the same head. The sheet with the wrong normals was
added to `bumps`, lost all its light, and only then was the rule completed.

**And completed badly.** At first such a normal was turned back at once, towards the side
to which it leaned. If it points almost straight into the triangle, that side is
decided by the last digit. A test for moving objects looks up the same
hit in two ways, which agree to 0.0001, and suddenly got normals that were 0.55 apart. No picture
had shown it. Folded out first, such a normal comes out next to the triangle's own and stays
there. Now a test asks what every rule of this kind should be asked: does a small step in
the input stay a small step? A step in the normal became 18 000 steps before, and at most 5 now.

**A gap that is still open.** The tests check occlusion on a rough surface.
When the renderer was broken once more in step 3, one breakage passed them
all: leaving occlusion out of the *mirrored* surroundings (see [The
G-buffer](../03-first-rays/02-g-buffer.md#what-went-wrong)).

**A rule that did too much.** At first the mirrored direction had to rise by a quarter of
the viewer's height wherever the viewer stood. Straight above a surface that cuts every normal
off at 38 degrees, although nothing mirrors into the ground there below 45. All tests on the CPU passed:
they asked whether enough light comes back, and it did. The panels of the test scene
lean by 37 degrees. On the GPU, `model_lit_content` found that one of them and its mirrored copy,
which stands on the other side of the camera, were no longer lit alike: 140, 144, 149 and
132, 136, 143. A repair needs two questions, whether it repairs, and whether it leaves alone
what was not broken. `pbr_on_cpu` now asks the second one as well, with these very panels.

**A pool made of plates.** The ripples of the pool in [the dyer's court](../05-real-time/01-motion-and-history.md#checking-it) are
flat: they were painted to lean by less than a tenth of a degree. One step of an 8-bit channel is almost half a degree. So the whole map held four
values per channel, and most of what looked like waves was rounding, four times as steep as the waves
that were meant. The water was a mosaic of level plates about 3 cm wide, and from one to the next the mirrored ray jumped by 0.54 degrees, which is 4 cm on
a wall 4 m away. The map now stores all slopes 40 times steeper, and the material's strength of 0.015 takes that back. It holds
110 and 147 values, and the ray jumps by 0.013 degrees. We made the waves as steep as the rounding had been, so
that the pool looks as lively as before. `showcase_scene` counts the values. Was it worth it? Barely. The network that cleans the picture had
[hidden](../05-real-time/07-ray-reconstruction.md) most of the mosaic. In two films side by side one sees it only at the mirrored neon sign, whose outline
had barbs that hopped about while one walked.

**Light on bumps that nobody missed.** A painted bump may lean towards a sun that hardly touches the wall, and then it gets light
that a real one would take from its neighbour. By calculation, a wall whose bumps lean by 13 degrees gets 42 % too much from a sun 5 degrees above it. There
is a cheap remedy, a factor made of the height of the light and the lean of the bump (Estevez, Lecocq and Stein, 2019). We tried it for the sun and
all lamps, and filmed the court with the sun 3 degrees off a wall, and the lane with its lamps. The pictures
differ by 1.4 and 2.3 % on average, noise included, and side by side we could not tell them apart: light that comes in so flat is weak, and the sky and the other lamps
drown it. So it was not built. It may be needed the day a low sun is the only light.

## Try it yourself

**1. Read a texel.** A texel of a normal map has 128 in red and 64 in green. Which way does the surface lean there, and by how many degrees? And what does the file most likely have in blue?

**2. Which quarter is which?** View 2 shows the normals as colours: x as red, y as green, z as blue. Below the top row are two panels with coloured quarters. The left one has a map whose quarters lean
right, left, up and down. Which is which? And what is different about the right panel, which has the same map?

    vkplay --scene model --camera 0,1.5,7,0,0 --size 960x540 --set view=2 --set tonemapper=2 --screenshot x.png

### Answers

**1.** Green 64 is 2 · 64 / 255 − 1 = −0.498: it leans down, against the v axis, by asin 0.498 = 30°. What is left for z is $\sqrt{1 - 0.498^2}$ = 0.867, which is stored as 238.

**2.** Leaning right has more red (upper left), left less red (upper right), up more green (lower left) and down less (lower right). On the right panel only the two lower quarters have changed places.
It is a mirrored copy: left and right are exchanged for all four, but the upper two also lean the other way, and so they look as before.

## Further reading

- James Blinn, "Simulation of Wrinkled Surfaces", SIGGRAPH 1978, the
  origin of bending normals
- Zhukov, Iones and Kronin, "An Ambient Light Illumination Model", 1998,
  an origin of occlusion
- The source of Blender's path tracer Cycles, `ensure_valid_specular_reflection`: the same idea
  with another threshold
- glTF 2.0 specification, "Materials", for what each channel holds
- Alejandro Conty Estevez, Pascal Lecocq, Clifford Stein, "A Microfacet-Based Shadowing Function to Solve the Bump Terminator
  Problem", in *Ray Tracing Gems*, chapter 12, 2019: the factor for light that comes in flat
