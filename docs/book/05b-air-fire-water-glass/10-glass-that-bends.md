# Glass that bends

## Why

[Window panes](07-glass.md) are so thin that light goes straight through. A bottle is not. It turns the bars behind it, gathers them at its
edges, and is darkest where one looks along its wall. Until now our bottles were painted plastic.

{{figure: figures/05-bottles.png}}

    vkplay --model assets/models/showcase/showcase.gltf --camera 4.05,1.58,1.36,-90,-14 --size 960x540
        --set sun_azimuth=62 --set sun_elevation=60 --set sun_size=0.53 --set exposure=1.5 --set bloom=0.05
        --set renderer=2 --set upscaler=3 --set quality=1 --frames 60

## The idea

A *clear body* is a closed shape filled with something that light goes through: glass, or [the water of the pool](09-water-one-looks-into.md).
At each face it meets, light is divided. One share is thrown back, the rest goes on in another direction. A bottle has four such faces on the way
through, two for each wall.

The reference lets chance decide at every face. In real time we follow one way only, that of the light that goes through, and it needs no
chance: at each face the direction is known. At the end stands the thing behind the bottle, and from there on it is
treated like something seen in a [mirror](../05-real-time/11-mirrors.md).

## The details

**Snell's law** needs no angle. Take the part of the direction that runs along the face, and multiply it by the ratio of the two [indices of
refraction](09-water-one-looks-into.md#the-idea): it shrinks on the way into the glass and grows on the way out. What is missing to a length of 1
goes through the face. If the part along the face has grown longer than 1, there is no way out: all light is thrown
back. That is why the wall of a bottle shines at its edges.

{{code: src/base/shaders/clear.slang#snell}}

**The tint** follows from the way inside, by the law of Beer and Lambert. A glTF file says after which distance which colour is left
(`KHR_materials_volume`). We keep what *one centimetre* leaves and raise it to the power of the centimetres.

{{code: src/base/gltf_materials.cpp#load-clear}}

**Light gets denser.** When light enters glass, what came from the whole sky is squeezed into a cone. So along each direction there is more of it, by
the square of the index, 2.3 times in glass. On the way out it gets as thin again. For a bottle both cancel out, and one could forget it. For
something that glows *in* the water one cannot.

{{code: src/base/shaders/pathtrace.slang#cross-face}}

**What is thrown back inside.** The way through leaves out what each inner face throws back. If that were simply missing, bottles would be too dark, as
[panes](07-glass.md) once were. So it is taken to be as bright as what the face keeps out. Only where all light is thrown back, the ray goes that way.

**Eight faces at most.** After that the ray looks for solid things only. That is a bottle behind a glass.

**Behind a window.** There a pixel has three pictures: the pane's, the bottle's, and what is behind that. The images for mirrors belong to the pane then, and all
light of the bottle goes into one.

**What other rays see: nothing.** Shadows and later bounces pass clear bodies as if they were not there. A real bottle throws a coloured shadow with a bright
line in the middle. We compared: the reference can draw the tinted shadow, and on our sill it is a faint green patch that one finds
only if told where it is. So it is not in the real-time picture. A bottle on a white table in the sun would be another matter.

Also missing: glass that is rough, a liquid *in* a bottle as a body of its own, and a bottle seen in a mirror.

## In our code

The way through a body to what is behind it, and the shorter one for the pool:

{{code: src/base/shaders/clear_paths.slang#look-into}}

{{code: src/base/shaders/clear_paths.slang#pool-alone}}

What a face does to a shadow ray in the reference, and the same shares written a second way for the tracer that judges:

{{code: src/base/shaders/raytrace.slang#clear-face-at}}

{{code: src/base/reference/material.cpp#face}}

## Checking it

**On paper**, with formulas written a second way:

{{code: src/base/reference/exact.cpp#clear-probes}}

- A wall of two colours behind a slab 30 cm thick. Each ray would meet the other colour if it went straight on. Found to 0.2 %.
- A ball and a block of clear glass in light that is the same from everywhere: they must be *invisible*. They are, to the sixth digit.
- Something that glows under water: weaker by the square of the index.

**The two path tracers** agree on `bottles.gltf`, a ball, a tumbler, a green block and a tank with water, by day and by lamplight.

**Real time** cannot: it gathers no light behind the ball. By lamplight it is 9.9 steps of 255 off, and `clear_cpu_mean_*` holds it there.

| N | Mistake | Noticed by |
|---|---|---|
| 500 | light goes straight on | `path_cpu_reference_break_500`, `clear_cpu_mean_500`, `water_on_cpu_500` |
| 501 | no tint | `path_cpu_reference_break_501`, `clear_cpu_mean_501` |
| 502 | light that should be thrown back inside gets out | `path_cpu_reference_break_502`, `water_on_cpu_502` |
| 503 | light is as dense inside as outside | `path_cpu_reference_break_503` |
| 509 | what the face mirrors is added, and nothing taken away | `clear_cpu_mean_509`, `pool_cpu_low_509` |

**What it costs**, RTX 3080, quality 3, 1920x1080: 0.26 to 0.30 ms before the sill with the bottles of the figure above, and 0.50 ms at quality 1. Scenes without glass keep their shaders, and their pictures are the same as before, bit for bit.

**What it is worth.** The [lane](01-a-street-at-night.md) has a bar with forty bottles. They became glass as well, and we filmed them, before and after, two metres away. One could
hardly tell the films apart: small dark things before a dim wall. It cost 0.14 ms before the bar, 0.16 ms looking down the lane, where they are tiny, and 0.12 ms in the town. That is the
price of the pass as such: its last few paths take a tenth of a millisecond, and the card waits for them. So the lane's bottles are painted again. Glass
wants light behind it and somebody close by.

## What went wrong

**Seen from one side only.** The first slab was 98 % too dark. The camera does not see the backs of things that have one side, and the way *out* of
a slab begins at a back. After the first face a ray is no camera ray any more.

**An answer that was wrong itself.** Then the slab was up to 2 % off, on one side too bright and on the other too dark. The tracer was right. Light that goes back and forth
inside comes out further on, and we had written that it ends on the same colour. It ends on the other one.

**A ball that keeps light.** Three paths in a thousand never left the ball. It is made of 1280 triangles whose normals pretend to be round, and near the rim a ray
can run around for ever. After 32 faces a path is given up. A real ball lets out whatever it lets in.

**Black from the second picture on.** All films showed the court, which has a pool, and all was well. In a room with bottles and no pool the first picture was right
and every later one had black glass. The program looks up its shaders in a table, and asking such a table for what is not in it *puts* an empty entry there. In
the second frame the entry was there, so a pool seemed to be there, without a shader, and the renderer fell back to one that knows no glass. A test that compares
twelve frames of the card with twelve of the processor found it.

**A dull wedge in the base.** In a film the thick base of the tumbler lacked a piece. It had straight edges, and one saw the stone in it. The way through the glass was
right: the stone *was* in the glass. The kerb is uneven by some millimetres, and the smooth outline of the base swings 5 mm below its corners. Where stone reaches into glass there is no
air between them, and nothing is thrown back. All seven glasses stood in the stone, by 0.5 to 5.5 mm. With things that are not clear nobody would ever have seen it. Now each stands where the stone
is most level, on its highest place, and `check_showcase` looks below every glass (`showcase_check_catches_sunk`).

**One field in the middle.** The plan of the acceleration structures got a new field, "this part is clear", in the middle of a struct that was filled by position. So all values behind it moved up by one: "clear" got
whether a thing has two sides, "two sides" got whether the part's number is not 0, and the number was 0 for all. The compiler said nothing, because each of these can be turned into the next. No picture
showed it, in the court or in the lane, not in a single bit: the rays that light things ask the material for its sides, and those of the eye look a second time when they meet a back. Two small tests that
only read the plan found it (`accel_plan`, `fast_rays`). Now the fields are filled by name.

**Two suns.** The reference pictures had the sun's shadow with a hard edge, the renderer's a soft one. One path tracer had learned that the sun has a
size when it is met by chance, and still aimed at its middle. Both are the same sun now.

## Try it yourself

**1. Without bending.** With `break=500` light goes straight on through glass. Four bottles and a tumbler stand on this sill, green, colourless, brown and blue. Which of the five will still look nearly right, and which will hardly be there at all?

    vkplay --model assets/models/showcase/showcase.gltf --camera 4.05,1.58,1.36,-90,-14 --size 640x360 \
        --set sun_azimuth=62 --set sun_elevation=60 --set sun_size=0.53 --set exposure=1.5 \
        --set renderer=2 --set upscaler=3 --set quality=1 --frames 60 --set break=500 --screenshot x.png

**2. A mistake that nobody sees.** Mistake 503 forgets that light is denser inside the glass, by the square of 1.5. That is 2.3 times too much or too little. How much brighter or darker will the bottles be? Run the same command with 503.

### Answers

**1.** The dark ones look right at first sight, like cut out of coloured paper. The colourless bottle and the tumbler are nearly gone: all that one sees of clear glass is how it bends what is behind it, and a faint reflection.

**2.** Neither: the picture is the same but for some noise. Light that goes in is made denser, and on the way out thinner by the same factor. Where the mistake would show is something that glows inside the glass. That is why the test for it looks at such a scene, and not at bottles.

## Further reading

- Khronos Group, `KHR_materials_volume` and `KHR_materials_ior`: what a glTF file says about solid glass
- Matt Pharr, Wenzel Jakob and Greg Humphreys, *Physically Based Rendering*, 4th edition 2023, sections 9.3 and 9.5: refraction, and why light gets denser
- Charles Schmidt and Brian Budge, "Simple Nested Dielectrics in Ray Traced Images", 2002: a liquid in a bottle, the next step
- NVIDIA's path tracing sample, RTXPT, follows glass through several layers in a pass before the paths: https://github.com/NVIDIA-RTX/RTXPT
