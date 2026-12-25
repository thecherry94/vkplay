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

**Two halves of the light.** Light is a wave that swings across its direction, and which way it swings is called its **polarisation**. F differs for light that swings along the glass and for the rest.
The sum above holds for each half by itself. To put the mean of both into it is common, and makes a pane
mirror up to 8.4 % too much. Doing it rightly costs one division more. Schlick's fit, which the other
materials use, is up to 23.2 % too low for one face, just at the angles at which one sees the windows along a street.

**In the reference, chance decides.** Where a path meets a pane, it is thrown back as often as the pane mirrors, and
else goes on. Since the chance *is* the share, nothing has to be weighted. When it is thrown back, the
pane counts as white, smooth metal, so sun, sky and lamps are found in it as in any other mirror. When it goes on,
that is no bounce: the ray is still the one that left the last wall. This matters where
[lamps are weighed](../05-real-time/08-choosing-lamps.md) against chance, because their weight depends on the distance from
where the ray began.

**Shadow rays go on.** A ray towards a lamp loses at each pane what the pane mirrors, and what its tint swallows. After eight panes the next
one counts as a wall, so that no mistake can keep the GPU busy.

**Rays that need not know.** Objects in the [acceleration structure](../03-first-rays/01-acceleration-structures.md)
have a mask, and a ray says which bits it looks for. Panes have a bit of their own. The other rays do not
even stop at them. For this a pane must be an object by itself, so the loader takes meshes apart that have both,
a wooden frame and its glass.

**Two pictures in one pixel.** In real time each pixel stands for one surface, that of the
[G-buffer](../03-first-rays/02-g-buffer.md). That is the one behind the glass. The pane in front of it takes over the role
of the [mirror](../05-real-time/11-mirrors.md): one ray finds what is seen in it, and the filter follows that picture by its
distance, not by that of the glass. What the surface behind sends out goes into the other image, all of it. At
the end the glass is laid over: what passes times what is behind it, plus what is mirrored.

**What Ray Reconstruction is told.** It gets one picture and one set of [guides](../05-real-time/07-ray-reconstruction.md) for it: depth, movement, normal, colours. Two pictures in one
pixel cannot both be described. Ours describe the surface behind the pane, as NVIDIA's guide asks, which wants
all of them to agree. Only the two colours are blended: less light comes from behind, and what the pane mirrors counts as mirrored light. Alan Wake 2 does it
the other way round and gives the depth and the movement of the pane. That is better where a window mirrors more than it shows. Ours are lit rooms at night, seen from
the front, and there nine tenths of the light come from behind. We looked at our way beside the reference: standing and walking, with somebody
behind the pane, with somebody mirrored in it, and at a pane with nothing but the night sky behind it. We saw neither trails nor smears, and left it at that. Whoever walks by is hardly to be seen in the pane at all, as in any lit shop window at night.

{{code: src/base/shaders/guides.slang#guides-panes}}

**Finding the panes.** A ray from the eye that sees nothing but panes, and ends at the surface of the G-buffer, meets
all of them. One search gives the nearest and the product of all tints, in whatever order they
come. It is only asked inside the rectangles that the panes' boxes cover on the screen.

A pass of its own asks this first, since the paths must know in which pixels a pane mirrors. While they wait for it the GPU has
nothing else to do. So it only looks. What the panes mirror, which takes several rays one after the other, is worked out by a third
shader, beside the paths. In the lane that saved 0.1 ms: for 1 % of the pixels the whole GPU had been waiting. Before the shop window, where 6 % of the
pixels show glass, it makes no difference that we could measure.

**Sheets, not rays.** All other light must know as well which panes it went through: every ray to a lamp, every ray that bounced. That
is several questions per pixel, and nearly always the answer is none. A ray would find out, but the code that such a search needs is
expensive even where it never runs (see *What went wrong*). And it is not needed. A street has few panes, and they are flat. So the
processor writes a short list: each pane as a **sheet**, a corner and the two edges that begin there. Three rows of numbers carry any point into the sheet's
own space, in which the sheet is a square from 0 to 1 and the third number says how far the point is off its plane.

{{diagram: diagrams/sheet.svg}}

The ray meets the plane where that third number is zero. If the first two are between 0 and 1 there, it went through the pane. If a pane is only a triangle,
across + up must stay below 1 as well. The same two numbers tell which spot of a painted pane it is, so a stained window throws its
picture on the floor.

{{code: src/base/shaders/pane_sheets.slang#panes-passed}}

The list has a limit, and the log says so when a scene meets it: it holds 16 pieces. Of more, those count that cover most of what one sees all round from where the camera
is, chosen anew in every frame ([A town out of one street](../07-large-worlds/01-a-town-out-of-one-street.md)). A pane that moves takes its sheet along, but
one that a skin bends has none. The eye still looks with a ray, so it sees all of them.

**What is not followed.** A real pane throws light back into the room, and our real-time paths do not go there. If they only ever
lost light at glass, everything behind it would be too dark. So for light that comes from everywhere, a pane takes
nothing but its tint: what it throws back is taken to be as bright as what it keeps out. The sun and lamps lose the exact
share. The same rule holds for all panes but the nearest one that the eye looks through.

**Shadows of what moves.** When [such shadows are kept apart](../06-moving-worlds/03-shadows-on-time.md), a path notes how much of a surface's light somebody takes away, and that
share is taken off the picture at the end. Panes on the way to the lamp take the same part of the light whether somebody stands in it or not, so
both sides of the share get it. And what a pane mirrors must not get darker with the ground behind it. If it is forgotten there
(mistake 226), the picture is off by three times as much.

**The order.** Glass comes after the filter and before fog and upscaling. Its edges need the upscaler, and
the fog lies in front of it. Rain is drawn last, before everything.

**What is missing.** All panes are smooth in real time. A lamp under a hood of glass is a little too dark, because what
one side of the hood mirrors does not leave by the other. The sun does not get thrown on the street by a window. The colour of sunlight
behind tinted glass gets lost where one looks at it through another pane. A pane that moves by itself drags its mirror picture. Fog and steam do not see glass. Rain on panes is
[a chapter of its own](08-water-that-runs.md). Behind a pane against the sky, nothing filters the mirrored light. Solid glass, which bends light, has [a chapter of its own](10-glass-that-bends.md), too.

## In our code

The two shares:

{{code: src/base/shaders/glass.slang#pane}}

What a file calls a pane:

{{code: src/base/gltf_materials.cpp#load-pane}}

The reference, where chance decides:

{{code: src/base/shaders/pathtrace.slang#next-thing}}

A shadow ray:

{{code: src/base/shaders/raytrace.slang#light-through}}

In real time, what the eye sees of the panes:

{{code: src/base/shaders/realtime_paths.slang#panes}}

The list for all other light, what it holds and how it is made:

{{code: src/base/panes.h#pane-sheets}}

{{code: src/base/panes.cpp#into-sheets}}

The order of the passes:

{{code: src/base/realtime_paths.cpp#draw-panes}}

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
| 198 | light finds only half of each pane | `glass_cpu_mean_198`, `panes` |
| 199 | the sheet of a moving pane stays where it was | `glass_cpu_moves_199`, `panes` |
| 226 | somebody's shadow darkens what a pane in front of it mirrors | `moving_shadows_cpu_pane_break_226_is_right` |

**Glass that moves** lets light through in another place in every frame. Two moving things of our test scene are made of glass for this, by the test itself:

{{code: src/scenes/model/glass_tests.cmake#glass-moves}}

**The same picture as with rays.** Before there were sheets, a second ray looked for the panes. With the same random numbers both ways gave the same
pictures, bit for bit: the lane, the shop window, the room by day with its painted pane and by night, and `panes.gltf`. The old way is
gone, so this was checked once and is no test.

**On the card,** an RTX 2000 Ada, all twenty validation runs of `tools/measure/glass.py` were clean at the first try, and the
pictures were right. With the sheets, an RTX 3080 did the same, and passed the tests `glass_gpu_*`, `pathtrace_panes*` and `pathtrace_glass*`. Only
`pathtrace_glass_night` refused at first: not because the picture was wrong, but because 4096 paths were too few to tell. It gets 12288 now.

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
counted that on the processor before, 2.5 rays more for each pixel, and taken it for cheap, because nearly all of them search among so few things.

So the processor drew boxes around the panes, at most eight, and a ray was sent to look for panes only if the way crossed a box. That is rare:
4.07 rays per pixel were left besides that of the eye, and without any glass it is 4.01. The pictures stayed the same bit for bit.

**Nobody asks, and it costs the same.** Yet the lane now took 7.85 ms for its paths, more than before.
The rays had never been the problem. The *code* for them was. We compiled the shader without it, place by place, and left everything else as it was.
"Paths" in ms, in the still lane with Ray Reconstruction at quality 1:

| panes are looked for with a ray | RTX 2000 Ada | RTX 3080 |
|---|---|---|
| after each hit, and by shadow rays | 6.99 | 3.71 |
| by shadow rays only | 6.29 | 3.32 |
| after each hit only | 5.87 | 3.19 |
| nowhere, only the eye sees panes | 5.69 | 2.97 |
| the same lane without glass | 5.40 | 2.96 |

In the first and in the fourth row, nearly the same rays are sent. What differs is what the shader *might* do.

Room for what a shader remembers is [handed out for the worst place in the program](../05-real-time/02-how-a-gpu-runs-a-shader.md#the-details), whether anybody ever gets there or not. A second search in the middle of a path needs a ray query of its own, three corners of
a triangle, a material, beside everything the path remembers. On the RTX 3080 each of our path shaders got 128 registers, and this is what
went to main memory:

| `cs_paths` in the lane | put aside there by each thread | size of the program |
|---|---|---|
| no search for panes | nothing | 160 kB |
| a search by rays, after hits and for shadows | 32 bytes | 232 kB |
| sheets instead | 16 bytes | 172 kB |

(Besides, each thread put 196 bytes aside in the memory that its group shares, in all three. We overlooked that here. It is
[gone now](../05-real-time/10-one-ray-for-all-lights.md#the-details).)

So the cure is not to ask less often but to ask with less. The arithmetic for a sheet needs a handful of numbers, all of them only for a moment.

**Nearly no ray passes a pane, and all of them pay.** The first version with sheets went through the list and left each sheet as early as it could: first the
plane, then the rest. It was good for the still lane and too slow with somebody walking through it, 0.37 ms for the paths. Two things were wrong with it.

A plane is not a pane. The front of the vending machine is less than a metre wide, but its plane cuts the whole lane in two, and four rays in ten
cross it. Of all rays 45 % crossed the plane of some pane, and 2 % went through one. With 45 % there is [always one among 32](../05-real-time/02-how-a-gpu-runs-a-shader.md#the-details) that has to go on, and all others wait.
So now there is no branch: all sheets are worked out to the end, and what a pane does to the
light is looked up afterwards.

And the list stood in the frame's data behind an address, as nearly everything here did. Reading it took longer than calculating with it.
Now it comes from a [uniform buffer](../05-real-time/02-how-a-gpu-runs-a-shader.md#the-details):

| paths in the lane with somebody walking, Ray Reconstruction, RTX 3080 | more than without glass |
|---|---|
| a branch per sheet, list behind an address | 0.37 ms |
| a branch per sheet, uniform buffer | 0.37 ms |
| no branch, uniform buffer | 0.20 ms |

Neither helps without the other: with the list behind an address, leaving out the branches had saved 0.02 ms.

What did not help: four sheets at once, as vectors of four, which is what one learns to do on a processor. A program compiled for exactly the number of sheets that
there are, 0.07 ms slower. Letting the ray that is sent anyway report that it met a pane, 0.2 ms slower, because it stops at every pane to tell us. And a function that
the shader calls, instead of a copy in each place: the paths took twice as long, 5.9 ms instead of 2.9, since around a call everything is put aside in memory.

What is left, in milliseconds more than the same lane without glass, paths / whole frame, on the RTX 3080. Median of four runs in turns:

| | a second ray | sheets |
|---|---|---|
| the lane, Ray Reconstruction | 1.23 / 1.19 | 0.24 / 0.23 |
| the shop window, Ray Reconstruction | 1.04 / 1.11 | 0.32 / 0.27 |
| the lane, our denoiser | 1.42 / 1.42 | 0.35 / 0.43 |
| the shop window, our denoiser | 1.11 / 1.12 | 0.36 / 0.39 |

The RTX 2000 Ada needs nearly twice as long for the same paths. It has not seen the sheets yet.

Counting rays had told us nothing about any of that. Next time we time an empty branch first.

**Noise that looked like a mistake.** At night the two path tracers differed by 0.57 %, 2.9 times the expected error. With
eight times as many paths the difference was 0.12 %: chance. The test now asks only for what its number of paths can tell.

**A mistake nobody saw.** For the same reason mistake 194 went unnoticed in the room. It matters only where chance and purpose find a lamp
about equally often. A place was added for it: rough metal close below a large lamp, with a pane between.

## Try it yourself

**1. Double glazing.** One face mirrors F = 4 % seen straight on, and a pane 2 F / (1 + F) = 7.7 %. A window against the cold has two panes, one behind the other. How much does that mirror? You need no new formula.

**2. The light of a shop.** With `break=193` rays to lamps end at a pane as if it were a wall. What will change in this street at night, and what will not? Then compare with the picture without `break`:

    vkplay --model assets/models/night_alley/night_alley.gltf \
        --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0 \
        --camera -1.0,1.5,-2.9,-42,1 --size 640x360 --frames 40 --set exposure=1.5 \
        --set renderer=2 --set upscaler=3 --set quality=1 --set break=193 --screenshot x.png

### Answers

**1.** The formula adds up what goes to and fro between two mirrors that are alike, and does not ask what they are. So put the pane in the place of the face: 2 · 0.077 / (1 + 0.077) = 14.3 %.

**2.** The shop stays as bright as before, for its lamps hang on the same side of the glass as its shelves. But the pavement before the window loses nearly a third of its light. What stays comes from the lamps in the street, and from paths that happen to bounce through the pane: only rays that are *aimed* at a lamp end there. That is why such a mistake is easily missed. Nothing goes black.

## Further reading

- Matt Pharr, Wenzel Jakob and Greg Humphreys, *Physically Based Rendering*, 4th edition 2023, section 9.5.1: thin dielectrics,
  with the sum over the bounces between the faces
- Khronos Group, `KHR_materials_transmission` and `KHR_materials_ior`: what a glTF file says about glass
- NVIDIA, *DLSS-RR Integration Guide*, sections 3.4.1 and 3.4.8: what Ray Reconstruction wants to be told about windows
- Remedy and NVIDIA, *Alan Wake 2: A Deep Dive into Path Tracing Technology*, GDC 2024: see-through things in a game, told the other way round
