# Glass

## Why

A street has windows. Until now ours were black plates: a file could say that something was made
of glass, and we drew it as if it were painted. But a shop window is two pictures at once. One sees the
room behind it and, more weakly, the street one is standing in. By day the street wins, at night the room.

{{figure: figures/05-glass.png}}

    path_on_cpu assets/models/reference/glass.gltf 0.3,1.25,2.7,6,-14 left.png --size 320x240
        --set samples=512 --set bounces=8
    realtime_on_cpu assets/models/reference/glass.gltf 0.3,1.25,2.7,6,-14 --size 320x240
        --frames 24 --set rt_bounces=8 --out right.png

## The idea

Window glass is so thin that light comes out where it went in, in the same direction. So nothing has to be
bent. All a pane does is to divide the light into two shares: one is thrown back, the rest goes on.

How large they are, [Fresnel](../02-real-scenes/02-physically-based-materials.md) worked out for one face, F. A
pane has two. Of the light that gets in, some is thrown back by the second face, some of that by the first
again, and so on. Added up, a pane throws back 2 F / (1 + F).

{{diagram: diagrams/pane.svg}}

Straight on that is 7.7 %, seen at 75 degrees 38.2 %. That is why one can look into the shop one stands before, and
not into the next but one.

## The details

**Two halves of the light.** Light swings, and F differs for light that swings along the glass and for the rest.
The sum above holds for each half by itself. To put the mean of both into it is common, and makes a pane
mirror up to 8.4 % too much. Doing it rightly costs one division more. Schlick's fit, which the other
materials use, is up to 23.2 % too low for one face, just at the angles at which one sees the windows along a street.

**In the reference, chance decides.** Where a path meets a pane, it is thrown back as often as the pane mirrors, and
else goes on. Since the chance *is* the share, nothing has to be weighted. When it is thrown back, the
pane counts as white, smooth metal, so sun, sky and lamps are found in it as in any other mirror. When it goes on,
that is no bounce: the ray is still the one that left the last wall. This matters where
[lamps are weighed](06-choosing-lamps.md) against chance, because their weight depends on the distance from
where the ray began.

**Shadow rays go on.** A ray towards a lamp loses at each pane what that mirrors, and the tint. After eight panes the next
one counts as a wall, so that no mistake can keep the GPU busy.

**Rays that need not know.** Objects in the [acceleration structure](../03-first-rays/01-acceleration-structures.md)
have a mask, and a ray says which bits it looks for. Panes have a bit of their own. The other rays do not
even stop at them. For this a pane must be an object by itself, so the loader takes meshes apart that have both,
a wooden frame and its glass.

**Two pictures in one pixel.** In real time each pixel stands for one surface, that of the
[G-buffer](../03-first-rays/02-g-buffer.md). That is the one behind the glass. The pane in front of it takes over the role
of the [mirror](08-mirrors.md): one ray finds what is seen in it, and the filter follows that picture by its
distance, not by that of the glass. What the surface behind sends out goes into the other image, all of it. At
the end the glass is laid over: what passes times what is behind it, plus what is mirrored.

**Finding the panes.** A ray from the eye that sees nothing but panes, and ends at the surface of the G-buffer, meets
all of them. One search gives the nearest and the product of all tints, in whatever order they
come. It is only asked inside the rectangles that the panes' boxes cover on the screen.

**Boxes before rays.** After the first surface, a ray first looks for solid things. Only then is it known how long
its way is, and which panes lie on it. That takes a second search, and nearly always in vain: most rays in a street never come near
a window. So the processor puts at most eight boxes around all panes, and the shader first asks whether the way crosses one. That takes a few
multiplications per box and no ray. The distances at which a line enters and leaves the three pairs of sides tell: if it is inside all three at the same
time, it is in the box. If not, there is no pane, and the ray costs what it did without glass.

{{code: src/base/shaders/realtime_paths.slang#near-pane}}

The boxes are a millimetre larger than the panes, which have no thickness. If there are more than eight panes, those two boxes are joined that
grow the least by it.

**What is not followed.** A real pane throws light back into the room, and our real-time paths do not go there. If they only ever
lost light at glass, everything behind it would be too dark. So for light that comes from everywhere, a pane takes
nothing but its tint: what it throws back is taken to be as bright as what it keeps out. The sun and lamps lose the exact
share. The same rule holds for all panes but the nearest one that the eye looks through.

**The order.** Glass comes after the filter and before fog and upscaling. Its edges need the upscaler, and
the fog lies in front of it. Rain is drawn last, before everything.

**What is missing.** All panes are smooth in real time. A lamp under a hood of glass is a little too dark, because what
one side of the hood mirrors does not leave by the other. The sun does not get thrown on the street by a window. The colour of sunlight
behind tinted glass gets lost where one looks at it through another pane. A pane that moves by itself drags its mirror picture. Fog and steam do not see glass, and the rain that makes [everything else wet](14-wet.md) leaves
it dry. Behind a pane against the sky, nothing filters the mirrored light. And solid glass, which bends light, is drawn as if it
were thin.

## In our code

The two shares:

{{code: src/base/shaders/glass.slang#pane}}

What a file calls a pane:

{{code: src/base/model_data.cpp#load-pane}}

The reference, where chance decides:

{{code: src/base/shaders/pathtrace.slang#next-thing}}

A shadow ray:

{{code: src/base/shaders/raytrace.slang#light-through}}

In real time, looking for panes:

{{code: src/base/shaders/realtime_paths.slang#panes}}

And laying the glass over the picture:

{{code: src/base/shaders/realtime_compose.slang#through-pane}}

## Checking it

**On paper.** `panes.gltf` has four places with an answer that needs no path: ground in the sun below a tinted pane;
one and two panes before a glowing wall; a pane alone in white light; ground below a lamp, with the lamp added up piece by
piece. The answers use a third way to write Fresnel's formula and add up the bounces between the faces one by one.
The [reference](../04-path-tracing/03-proving-it-right.md) finds all of them (`reference_exact_panes_*`), two panes for instance with
4 million paths to 0.04 %.

{{code: src/base/reference/exact.cpp#pane-probes}}

**The two path tracers** are compared in a room full of glass, by day and by night, with lamps chosen on purpose and found by chance. At
night, with 8192 paths per pixel, the pictures differ by 0.12 % ± 0.08 % and 0.10 % ± 0.10 %.

**Real time** cannot be the same. The mean of 200 unfiltered frames is 3 % darker than the reference and differs by 6.6 steps
of 255, some of it noise.

{{code: src/scenes/model/glass_tests.cmake#glass-mean}}

**Passing by.** The filter has to look for the mirrored picture as far behind the glass as the thing is in front. With mistake 196 it
looks where the pane was, and light from the floor sticks to the window:

{{figure: figures/05-glass-passing.png}}

    realtime_on_cpu assets/models/reference/glass.gltf 2.0,0.6,0.45,75,-6 --size 128x72 --fov 30
        --frames 21 --path move:0,0,-0.02 --set sun_strength=0 --set sky=0 --set exposure=3.5
        --set break=0 (right: 196) --out passing.png

| N | Mistake | Noticed by |
|---|---|---|
| 190 | only one face of the pane mirrors | `path_cpu_reference_break_190` |
| 191 | what is mirrored is not missing in what passes | `path_cpu_reference_break_191`, `glass_cpu_mean_191` |
| 192 | no tint | `path_cpu_reference_break_192`, `glass_cpu_mean_192` |
| 193 | shadow rays stop at panes | `path_cpu_reference_break_193`, `glass_cpu_mean_193` |
| 194 | a lamp is weighed as if the ray had begun at the pane | `path_cpu_reference_break_194`: 4.6 % too bright |
| 195 | the mirrored light is added, and nothing taken from behind | `glass_cpu_mean_195` |
| 196 | the mirrored picture sticks to the pane | `glass_cpu_passing_196` |
| 197 | rays after the first surface forget panes | `glass_cpu_mean_197` |
| 198 | the boxes around panes are too small | `glass_cpu_boxes_*_break_198` |

**The boxes change nothing.** With `--set pane_boxes=0` every ray looks for panes. The pictures are the same bit for bit:

{{code: src/scenes/model/glass_tests.cmake#same-with-boxes}}

**On the card,** an RTX 2000 Ada, all twenty validation runs of `tools/measure/glass.py` were clean at the first try, and the
pictures were right, before the boxes and with them. **GAP:** the tests `glass_gpu_*`, `pathtrace_panes*` and `pathtrace_glass*`, and a version that is fast enough, see below.

## What went wrong

**Coloured light arrived grey.** The first picture had tinted shadows, and they were all grey. For the sun, a pixel has one
number: how much of it arrives. The filter smooths that number, and there is no room in it for a colour. But where
no pane is in front of a surface, the image that describes panes is empty. The colour stands there now.

**Black rims around a glass box.** Seen from outside, one looks nearly along the side walls of a hood of glass. They mirror most of the light
there, so they let little through. But only the nearest pane's picture is shown, and the others left just
their darkness. Now they take only their tint. The worst region of the picture went from 51 steps to 28.

**Too dark behind every window.** The mean of many frames was 5 % darker than the reference, and up to 20 % behind two panes. Every ray that
passed a pane lost 8 %, and none ever got anything back. The rule for light from everywhere, above, brought it to 3 %.

**Every ray looked for windows.** The first time on the card was four times what we had allowed. Milliseconds at 1920x1080 in the lane, with
panes and without:

| | paths | whole frame |
|---|---|---|
| Ray Reconstruction, quality 1 | 7.50 / 5.94 | 14.18 / 12.89 |
| our denoiser | 8.16 / 6.53 | 12.63 / 11.04 |

It was not the windows in the picture. Every later ray searched twice, and every shadow ray stopped at each pane to ask what it was. We had
counted that on the processor before, 2.5 rays more for each pixel, and taken it for cheap, because nearly all of them search among so few things. With the
boxes, 4.07 rays per pixel are left besides that of the eye. Without any glass it is 4.01.

**Nobody asks, and it costs the same.** So the boxes had to bring the time back. They did not: the lane took 7.85 ms for its paths, more than before.
The rays had never been the problem. The *code* for them was. A shader gets registers for the largest thing it might ever do, for every pixel and all
of the time, and a search with a ray query, a triangle and a material in it is large. We compiled the shader without that code, place by place. In the still lane:
6.99 ms with it, 6.29 where only shadow rays may ask, 5.87 where only the others may, 5.69 where nobody may, and 5.40 in a lane without
glass. An `if` that is never true can cost more than a millisecond. Counting rays had told us nothing about that; next time we time an empty
branch first. What is to be done about it is not done yet: a few flat panes need no search at all, only some arithmetic.

**Noise that looked like a mistake.** At night the two path tracers differed by 0.57 %, 2.9 times the expected error. With
eight times as many paths the difference was 0.12 %: chance. The test now asks only for what its number of paths can tell.

**A mistake nobody saw.** For the same reason mistake 194 went unnoticed in the room. It matters only where chance and purpose find a lamp
about equally often. A place was added for it: rough metal close below a large lamp, with a pane between.

## Further reading

- Matt Pharr, Wenzel Jakob and Greg Humphreys, *Physically Based Rendering*, 4th edition 2023, section 9.5.1: thin dielectrics,
  with the sum over the bounces between the faces
- Khronos Group, `KHR_materials_transmission` and `KHR_materials_ior`: what a glTF file says about glass
- NVIDIA, *DLSS-RR Integration Guide*, sections 3.4.1 and 3.4.8: what Ray Reconstruction wants to be told about windows
