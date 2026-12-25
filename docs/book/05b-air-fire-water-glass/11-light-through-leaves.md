# Light through leaves

## Why

Stand under a tree and look up, against the sun. The leaves are not dark. They glow, greener and yellower than from above, and where two lie over each other the shadow of the one is on the other. Take that away and the same tree is a
cut-out of dark paper. So is a meadow in the evening sun.

Up to here every surface of ours sent back light on the side it came from. A leaf also sends it out on the other.

{{figure: figures/05-crown.png}}

    vkplay --model assets/made/land/land.gltf --camera 17.5,-1.78,-27,128,46 --size 960x540
        --set time_of_day=15.5 --set day_of_year=170 --set day_speed=0 --set clouds=0.3 --set exposure=1 --set auto_exposure=1
        --set renderer=2 --set upscaler=3 --set quality=1 --frames 60

(This is a view into the [open land](../07-large-worlds/04-open-land.md) of a later part, for which the leaves were made. How to get the file is told there.)

## The idea

**A leaf is two surfaces in one.** It has a skin that mirrors a little. Light that gets through the skin runs into cells, is thrown about, and comes out again: some of it where it came from, some on the far side. In a real leaf it is about half and half. What comes out on the far
side has gone a longer way through the green and is yellower.

**Follow one of the two, by chance.** A path that has reached a leaf tosses a coin. Heads: it goes on from this side, with the part of the light that this side sends back. Tails: it goes on from the far side, with the other part. Either way it counts twice, since
only every second path came here. And then comes what makes this cheap to build: for tails *the leaf is turned over, and the eye with it*. What is left is a surface like all others, seen from its front. Nothing that comes after, no lamp, no sun, no
choice of the next direction, has to know that there are leaves.

{{code: src/base/shaders/pbr.slang#leaf-side}}

**What has no skin.** That land needed a second thing, which sounds unrelated. A meadow two kilometres away is drawn as a flat sheet with a picture on it. A flat sheet seen at a flat angle mirrors the horizon: every surface does, that is
[Fresnel's law](../02-real-scenes/02-physically-based-materials.md). But a real meadow at a flat angle is a million blades that stand upright, and it stays green. Drawn as a sheet it turned grey, the more the further away. So a material may say that it is *bare*: no skin, nothing mirrored, all light
scattered.

## The details

**Both are standard.** glTF has words for them, `KHR_materials_diffuse_transmission` with a share and a colour, and `KHR_materials_specular` with a factor of 0. So our files need nothing of our own, and other programs show the same leaves. We ask for one thing more: that light which goes
through has the picture of the base colour, times a tint. A leaf needs no second picture, and one less is read.

**The skin counts on the way out, too.** For light that goes through we take the same formula as for light that comes back: a part is lost at the skin on the way in and one on the way out, and both grow at flat angles. Without that a white leaf in white light would send out more than it gets.

**The visible leaf and the sun.** For the sun no coin is tossed. A leaf has the sun on one side or on the other, and one ray says whether it gets there. That ray starts on the side of the sun. If the eye is on that side too, the leaf is lit as usual; else it glows.

**Where a pixel keeps it.** The [G-buffer](../03-first-rays/02-g-buffer.md) had no room for a share and a tint. It did not need any: they belong to the material, and all pixels of a leaf have the same one. So only the number of the material is kept. The HDR image has four numbers for each pixel, three for the light and one that is 1 on all solid things. Clear glass writes
its material there as a number above one. A leaf writes its own below zero. Then whoever lights the pixel looks it up. {{code: src/base/shaders/leaves.slang#leaf-mark}}

**Umbrellas are leaves.** So are awnings, washing on a line, the cloths in a doorway. A dyed cloth is a thin layer of threads that throw light about, and some of it comes out on the far side in the colour of the dye. Nothing new had to be built for that. The programs that
write our scenes give their cloth a share, from 0.35 for an umbrella down to 0.25 for an awning, and its own colour as the tint. For whoever looks at it from the side of the light it should stay as it was, so its colour is raised by what gets away. {{code: tools/model_file.cpp#thin-cloth}}

{{figure: figures/05-umbrellas.png}}

    vkplay --model assets/models/night_alley/night_alley_walker.gltf --camera 0.3,1.5,-3.6,8,24 --size 1920x1080
        --set time_of_day=17.5 --set day_speed=0 --set north=100 --set clouds=0.35 --set exposure=0.8 --set auto_exposure=1 --set exposure_strength=0.5
        --set renderer=2 --set upscaler=3 --set quality=3 --set bloom=0.05 --frames 90
    (below; and above it with the file as it was before; both cut out)

What must not do it is anything with something behind it that swallows the light: a raincoat with somebody in it, trousers, wool on a hook, a tarpaulin over a crate. The checks of all three scenes ask for both.

**Who does not have leaves does not pay.** The path shader is made twice, with leaves and without. In a scene without them the pictures are the same bit for bit.

## In our code

| What | Where |
|---|---|
| Turning the leaf over | {{code: src/base/shaders/pbr.slang#leaf-side}} |
| What a file says | {{code: src/base/gltf_materials.cpp#load-leaf}} |
| The visible leaf, by its number | {{code: src/base/shaders/leaves.slang#leaf-mark}} |

The [reference on the processor](../04-path-tracing/03-proving-it-right.md) does it in another way on purpose. It never turns anything over; it has a formula for light from both sides and chooses a direction above or below. If two so different ways agree, neither has forgotten the 2.

## Checking it

**On paper.** `leaves.gltf` has a leaf that lies in the sun, seen from above and from below, and soil without a skin seen from 1 metre and from 2 centimetres. How bright they are is one line of arithmetic each (`reference_exact_leaves_sun`). A white leaf in white light must vanish: what does not come back goes through
(`reference_exact_leaves_white`).

{{code: src/base/reference/exact.cpp#leaf-probes}}

**All renderers against the reference**, for three leaves in front of a wall, by day, by a lamp that stands behind the last one, and by day from behind, against the light: `pathtrace_leaves*`, `path_cpu_reference_leaves*`, `realtime_*_leaves*`.

| N | Mistake | Noticed by |
|---|---|---|
| 536 | no light goes through | `path_cpu_reference_break_536`, `realtime_*_break_536` |
| 537 | what does is as green as what comes back | `..._537` |
| 538 | what is bare has a skin after all | `..._538` |
| 539 | the sun behind a leaf does not count | `realtime_*_break_539`, only from behind |

**The scenes.** `night_alley_scene`, `town_scene` and `showcase_scene` go through the names of all materials: thin cloth has a share between 0.2 and 0.4 and can be seen from behind, clothes and canvas have none. Damaged on purpose, both are noticed: umbrellas that are lids again (`--catch lids`), and a raincoat that one sees the lamps through (`--catch ghost`).

**What it costs.** At most 0.16 ms on the RTX 3080, under a crown, from 640×360 to 1920×1080. And 8 more bytes that a thread has to [remember across a ray](../05-real-time/02-how-a-gpu-runs-a-shader.md#remembering), 508 instead of 500.

## What went wrong

**A number that was not there.** Where nothing is drawn, the HDR image holds whatever was in memory. A mark read there would have been the number of a material that does not exist, and an address somewhere. It was seen while writing, not by a test. Now the mark is only asked for where there is a surface.

**A mistake that nobody noticed.** For the last of the four mistakes the test failed: with it the picture was as right as without. The camera stood on the side of the sun, and from there no leaf is lit from behind. So nothing guarded the very thing this chapter is about, and what the meadow looks like against the sun was only known to look good. From the other side, 0.55 metres above the
floor, the renderer is 0.02 % off the reference, and with the mistake up to 37 % of the light is missing in a part of the picture. The failure had been in the list of the first complete run already. The little program that searched that list for failures did not know all the ways in which a test can say no.

**A test that was too exact.** Soil without a skin is equally bright from everywhere, so nothing in that answer is left to chance. The test asks how many standard errors the result is off. The standard error was nearly 0, the seventh digit of the result was rounded, and the answer was 5754 standard errors. Now such a question also says how exact an answer can be at best, and less than that is no error.

**Right on paper, and not on the card.** The [faster path tracer](../05-real-time/03-faster-paths.md) is told what there is in a scene by one bit for each kind of thing, when its pipeline is made. The bit for leaves was new, and it was set. But one line took all bits away that this shader does not ask for, and nobody had told that line. So on
the graphics card no light went through any leaf there. `leaves.gltf` came out up to 39 % too bright in a part of the picture. On the processor everything was right: there the same shader asks for its bits while it runs, and never passes that line. All tests of that shader with leaves ran on the processor. Now
`pathtrace_fast_leaves` runs on the card, and all bits stand in one list, the line's among them.

**One more way to a large number.** A pixel carries the number of a leaf's material in half a float, which has no 2049, so only the first 2000 materials of a file may be leaves. But a mesh may give its vertices a colour. It then gets a copy of the material with that colour in it, and the copy stands behind all others. Nobody had asked how large its number is:
a leaf with number 2048 would have been drawn as material 2047. No picture showed it, for none of our scenes has so many materials. It was found by reading, when the loader was cut into parts. Now such a mesh keeps the material without the colour, and a warning says so.

**Black lids.** The lane has 17 umbrellas over it. It was built in the days when no surface of ours let light through, and in the pictures at dusk they hung before a bright sky like the lids of pots. Two days later there were leaves. Nobody thought of the umbrellas: the leaves were made for a meadow, by somebody
who was at work on a meadow. It took a stranger, who asked why an umbrella is black, and then a number in a file. When a renderer learns something, it is worth walking through all old scenes with that one question.

## Try it yourself

**1. Against the light.** We stand below a lime tree and look up, and the sun is behind it. The picture is made without light that goes through leaves. What colour will the crown have, and will it be darker or brighter than it should be? The [open land](../07-large-worlds/04-open-land.md) has to be made first, which takes half a minute:

    make_land fresh assets/made/land
    vkplay --model assets/made/land/land.gltf --camera 17.5,-1.78,-27,128,46 --size 640x360 \
        --set time_of_day=15.5 --set day_of_year=170 --set day_speed=0 --set clouds=0.3 --set exposure=1 \
        --set auto_exposure=1 --set renderer=2 --set upscaler=3 --set quality=1 --frames 60 \
        --set break=536 --screenshot x.png

Then without `break`, and then with 537, in which the light that comes through has the colour of that which comes back.

### Answers

**1.** Darker, and a dull bluish green: what is left is only what the undersides of the leaves send back, and they are lit by the sky and the grass. In the right picture the whole crown glows yellow-green. With 537 it is as bright, but the green is cold. The yellow comes from the longer way through the leaf.

## Further reading

- Khronos, [KHR_materials_diffuse_transmission](https://github.com/KhronosGroup/glTF/blob/main/extensions/2.0/Khronos/KHR_materials_diffuse_transmission/README.md): the extension, with its formula
- Hagemeier and Leuschner, [Leaf Optical Properties of Different Tree Species](https://www.mdpi.com/1999-4907/10/10/925), 2019: how much light real leaves throw back and let through
- Matt Pharr, Wenzel Jakob and Greg Humphreys, *Physically Based Rendering*, 4th edition 2023, chapter 9: surfaces that scatter to both sides
