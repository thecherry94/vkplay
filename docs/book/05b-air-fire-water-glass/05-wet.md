# Wet things

## Why

It [pours](04-rain.md) in the lane, and nothing is wet. The puddles have rings, drops fall past the
lamps, and between them lies dry asphalt, stands a dry bicycle, sits a dry cat. Nobody could say
at once what is wrong, but everybody sees that something is.

{{figure: figures/05-wet-lane.png}}

    vkplay --model assets/models/night_alley/night_alley_walker.gltf --camera 0.1,1.15,4.9,0,-4
        --environment assets/models/night_alley/night_sky.hdr --set renderer=2
        --set sun_strength=0 --set exposure=1.5 --set bloom=0.05 --set rain=1 --set time=5

## The idea

Three questions, and one place in the code for each.

*How wet is a point?* The map of the [rain](04-rain.md) says where drops arrive. What faces up
gets wet, walls only at their foot and in streaks, and under a roof it is dry, with a soft border.

*What does water do to a material?* It makes it darker, and it makes it smoother.

*What stands on it?* Drops on paint and plastic, stones that stick out of the water on asphalt.

All of it happens where a renderer reads a surface: the rasterizer, and every ray at every bounce. So
the wet street is wet in the puddle that mirrors it, too, and the reference path tracer shows the same
lane. Nothing of it changes with time, so no denoiser has to follow anything.

## The details

**Why wet things are darker.** The light that comes back out of a stone has been scattered in all directions. Below
a film of water it does not get out so easily: beyond 49 degrees the surface of the water mirrors all of it,
and of the rest a little.

{{diagram: diagrams/wet-film.svg}}

Summed over all directions, p = 0.472 of the light is sent down again. There it meets the stone a second time,
loses a part to it again, and comes back, and so on. If the stone returns a share a of the light, then after all these
turns

    wet = a · (1 − p) / (1 − p · a)

gets out. Dark asphalt with a = 0.05 keeps 54 % of its brightness, plaster with 0.5 keeps 69 %. That is also why wet
colours are richer: in brick, green and blue are the dark channels and lose more than red. No number here was
chosen. It follows from how much water bends light, 1.33. (Ångström found the effect in 1925; Lekner
and Dorf worked it out in 1988.)

**Only what is porous.** Paint, glaze and glass have such a boundary already when they are dry. Water on
top of them changes little. So a material must say how much water gets into it, its **porosity**. glTF has no word for
that. Games guess it from the roughness, and we tried: but red brick in our lane has a roughness of 0.36, enamel
0.38. So our own files say it, as `"extras": {"porosity": 0.9}`, and only for files that do not is it guessed.

**How deep under the roof?** Rain does not end at the edge of an awning like a curtain. Gusts carry it in, the
further the higher the roof is, by about 12 cm for each metre. To find out how close the edge is, one could ask the
map at dozens of places around. Instead the map knows it: each square has a second number, how far it is to the next
square where rain gets clearly lower. Four squares are read, and the border is soft. A slow noise shifts it,
so that it is not as straight as the awning.

**It does not rain into houses.** Seen from above, a house is a roof like any other, only a high one. By the rule above gusts
would carry rain a metre deep into every room, through the wall. So each square under a roof looks around once, when the
scene is loaded, to see how rain could get to it.

{{diagram: diagrams/rain-rooms.svg}}

It goes outwards in 16 directions, square by square, through what is free between floor and ceiling. A wall
ends the way. So does a pane of glass, which is a wall to the rain. If there is a way to the open air, what counts is the lowest thing that
the rain must pass below: the lintel of the door takes the place of the roof, and the rain gets 35 cm into a doorway
2.1 m high instead of a metre. If there is none, the square is indoors, and dry up to the ceiling.
If the wall ends below the roof, as in a shed, it is dry only up to the top of the wall.
And if things in the way hold back less than a fifth of the rain, they are no wall: below awnings, umbrellas and a bridge all is as before.

To know what is free, each square has 64 layers of 10 cm, one bit for each: something is in there, or not. Whole
storeys are compared with a single `&`. The bits are thrown away when the map is done. What remains is one byte in each square, the
height of the lintel or the ceiling and whether it is a room. That byte came from the distance to the kerb, for which
8 bits are plenty. So a square still has 8 bytes, and the shader reads no more than before.

**What had no skin gets one.** Dry soil and grass far away mirror nothing here, since they are too rough for any surface to be called one ([Light through leaves](12-light-through-leaves.md)). A film of water is a surface. So where rain has been, such a material mirrors like all others, and where it is dry it does not.

**Water gathers.** Level ground is not equally wet. A slow noise makes patches of a few decimetres, damp here and running
there. Close to puddles there is more, and the shader knows that they are close from the coarse
[mip levels](../01-interactive-core/06-textures-and-mipmaps.md) of the roughness: in there, a puddle has already
blurred into its surroundings. And there is more at the foot of a kerb. How far that is, is the third number of a square.

**Stones and drops.** Both are something round on a surface. Space is divided into cells of a few
millimetres, and in each floats a ball, somewhere, of some size. Where a ball cuts the surface there is a disc, and
that is the drop, or the top of a stone. It needs no texture coordinates and has no seams, works on a floor as on a
handlebar, and costs one look at one cell. How much of the surface the discs cover is known as well:
as large a share as the balls fill of space. (Delesse found that in 1847, for minerals in cut rock.) The grid of cells stands
askew, so that no wall runs along it.

**A stone is no drop.** A drop is round. From its middle to its rim it leans more and more, so somewhere on it there is
always a place that mirrors a lamp: every drop shows every lamp, and each at the same spot. Broken stone is flat on top, stands a little
askew, and falls off at its edge. So each stone gets a tilt of its own, a slope of up to 0.15 along both axes, for the inner
three quarters of its radius, and only the rim leans like that of a drop. Now a stone shows a lamp only when its tilt happens to fit.
Few flash, most stay dark, and that is how wet asphalt sparkles.

**Where a drop stays.** On what moves, a drop must stay where it is. So each surface has a *home*, in which cells are
counted: the world for what stands still, the space of its object for what moves in one piece, and the texture
coordinates for what a [skin](../06-moving-worlds/04-skins.md) bends. Where those are missing, there are no single drops.

**Finer than a pixel.** At three metres a pixel is 3 mm wide, and drops are 4 to 14. Drawn all the same they would
sparkle with every step of the camera. So they fade into the roughness when they get finer than a pixel, or finer than
the [cone](../05-real-time/03-faster-paths.md) of a ray. But which roughness? The flat paint between the drops still makes a sharp highlight, only
there is less of it. We take the roughness whose highlight is as bright in its middle as both together. From near and far it
is the same to 1 %.

**After a bounce.** There nobody sees single drops, stones or patches. What counts there is how much light comes back. So what a path of
the real-time renderer meets after its first surface is wet on average: one look at the map instead of four, and
the mean of the noise instead of the noise. Only in a [mirror](../05-real-time/11-mirrors.md) one does look, and the reference always looks
closely.

**What it leaves out.** Nothing gets wet or dries as time passes. These drops do not run; those on
[window panes](09-water-that-runs.md) do. What stands below a roof that moves, like somebody below an umbrella, is as wet as without it.

## In our code

How far gusts carry rain under a roof, and how wet a place is:

{{code: src/base/shaders/wet.slang#blown-in}}

{{code: src/base/shaders/wet.slang#wetness}}

What that does to a material, and the drops and stones on it:

{{code: src/base/shaders/wet.slang#wetted}}

{{code: src/base/shaders/wet.slang#round}}

The short version, for what a path meets after a bounce:

{{code: src/base/shaders/wet.slang#wetted-on-average}}

What the map knows of the surroundings of each square:

{{code: src/base/rain_map.cpp#shelter}}

What is free, the way out, and what follows from it for a square:

{{code: src/base/rain_rooms.cpp#full}}

{{code: src/base/rain_rooms.cpp#way-in}}

{{code: src/base/rain_rooms.cpp#rooms}}

With `rain` everything is wet that rain reaches; `wet=0` to `1` sets it alone, also without rain. A material's
`extras` may have `porosity` (0 to 1) and `grain`, the size in metres of the stones that stick out of water; for the lane's
asphalt 0.008. `tools/model_file.h` writes them.

The path tracers have a variant of their shader for wet scenes, made when it is first needed. The one for dry
scenes stays as it was.

## Checking it

{{figure: figures/05-wet-crates.png}}

    realtime_on_cpu assets/models/night_alley/night_alley.gltf 0.1,1.15,4.9,-33,-9 --fov 34 --size 960x540
        --frames 12 --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0
        --set light_regions=1 --set rt_light_candidates=4 --set time=3 --set exposure=2
    above: --set rain=0     below: --set rain=1

`wet_on_cpu` asks the shader for single places:

| What | Result |
|------|--------|
| colours of wet things, against the light followed bounce by bounce | 0.00002 off |
| 25 cm under the edge of a roof 3 m high, and of one 1 m high | 0.61 and 0.06 of the wetness outside; 2 m under it none |
| a wall: at its foot, and above | 1.00, and 0.27 in streaks |
| drops cover, on floors and slopes | 0.215 of the surface, as calculated |
| a highlight on drops from afar, compared with close by | 0.99 times as bright; on stones 0.97 to 0.98 |
| the flat part of a stone | 0.56 of its disc, with a slope of 0.115 on average, both as calculated |
| the same drop on a thing in two poses, one of them mirrored | the same normal |
| places far outside the map, or that are no numbers | nothing is read beside the map |

{{figure: figures/05-wet-stones.png}}

    realtime_on_cpu assets/models/night_alley/night_alley.gltf 0.05,0.45,3.35,8,-35 --fov 30 --size 960x540
        --frames 16 --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0
        --set light_regions=1 --set rt_light_candidates=4 --set time=3 --set exposure=2 --set rain=1
        --set rings=0 --set streaks=0 --set splashes=0
    left: --set break=231

From afar, where stones are only roughness, the ground must send back as much light as close by. By day, 45 cm above the asphalt,
the two are 0.9 % apart; with round stones it had been 1.9 %.

{{figure: figures/05-wet-indoors.png}}

    vkplay --model assets/models/night_alley/night_alley.gltf --camera 1.75,1.75,-6.2,-95,-20
        --environment assets/models/night_alley/night_sky.hdr --set renderer=2 --set upscaler=3 --set quality=1
        --set sun_strength=0 --set exposure=1.5 --set rain=1 --set time=3 --frames 60
    left: --set break=230

`rain_map` builds a street with one house and asks for places in it, at the strongest gust. On the
sill of an open window it is wet, on the bench behind it dry; in the doorway wet, two steps further dry; before a pane wet, behind it
dry; in a shed dry below the top of its wall and wet above. Under a bridge and an awning not one square differs. Then it asks for
the sewing machine and the lamp in the mender's workshop of the real lane, and for the ground below the edge of the bar's awning.

How good is that as a whole? Rays can tell: from 15 000 visible places under the roofs of the lane, in 48 directions, against gusts of
16 strengths. The wetness of the map (0 to 1) was off by 0.46 on average (root of the mean square) and is now by 0.19; in the
dyer's court, 9 000 places, by 0.33 and 0.20. What is left is mostly rain that the map lets in between closely
packed things, as before. The other way round, 0.8 % of the places are dry though rain should reach them: the shelf of the vending
machine, sills behind bars, the last centimetres before an iron fence.

In a test yard the reference path tracer and its [fast version](../05-real-time/03-faster-paths.md) are 0.11 of 255 apart, and the mean
light of the real-time paths, which are wet on average after a bounce, is off by 0.38 %. With `wet=0` rain leaves the picture as it is, bit for bit.

**Does the lane get darker?** The street, as a mean of 48 frames without a filter, before drops had their final size:

| | dry | wet | |
|---|---|---|---|
| whole picture | 0.0246 | 0.0247 | |
| far down the street, seen flat | 0.0721 | 0.0800 | +11 % |
| asphalt before the camera | 0.0142 | 0.0134 | −6 % |
| brick wall | 0.0071 | 0.0066 | −7 % |

So as much light comes back as before. It only comes from elsewhere: less from the stones, more from the
lamps, mirrored in the water between them.

**What it costs.** The lane with somebody who walks, on the RTX 2000 Ada, 1920×1080 from 1280×720 with Ray
Reconstruction, median of three runs, in ms:

| | G-buffer | guides | paths | whole frame |
|---|---|---|---|---|
| rain, but nothing wet | 0.45 | 0.72 | 6.65 | 16.14 |
| everything looked at closely | 0.58 | 0.69 | 7.80 | 17.0 |
| wet on average after a bounce | 0.59 | 0.72 | 6.90 | 16.49 |

So wet things cost 0.35 ms of the frame. We had hoped for 0.25.

With our own denoiser and upscaler (1280×720 to 1920×1080), before and after the same change:

| | G-buffer | paths | denoiser | whole frame |
|---|---|---|---|---|
| rain, but nothing wet | 0.38 | 7.48 | 3.30 | 14.27 |
| everything looked at closely | | 8.84 | | 15.3 |
| wet on average after a bounce | 0.51 | 8.13 | 3.40 | 15.19 |

The paths take 0.65 ms longer here, not 0.25. That is probably the [mirrors](../05-real-time/11-mirrors.md): only our own denoiser looks through them, and what is
seen there is still looked at closely. It has not been measured apart (`rt_mirrors=0` would tell).

**What the rooms and the flat stones cost.** To load: the map of the lane took 86 to 109 ms and now takes about 160, on a PC with
12 threads. Per frame: the shader reads the same four squares, and a stone needs one more tilt. The same lane, on the RTX 3080, median of
three runs, the three programs taking turns, in ms:

| | G-buffer | paths | whole frame |
|---|---|---|---|
| Ray Reconstruction, only roofs | 0.234 | 3.11 | 9.56 |
| with rooms | 0.244 | 3.20 | 9.67 |
| with rooms and flat stones | 0.246 | 3.23 | 9.67 |
| our denoiser, only roofs | 0.232 | 3.76 | 7.19 |
| with rooms | 0.233 | 3.70 | 7.09 |
| with rooms and flat stones | 0.232 | 3.66 | 7.06 |

From one round to the next the paths differ by up to 0.3 ms, because the card changes its clock. Within a round the new ones were
sometimes slower and sometimes faster, by up to 0.18 ms. So a cost of the paths, if there is one, is too small for this series to
show. The G-buffer takes 0.002 to 0.004 ms longer, and that in nearly every round.

Dry scenes give the same pictures as before, bit for bit, with every renderer. Their paths have a shader without any of this.
The rasterizer only has a branch more: 0.72 ms instead of 0.69 in the dyer's court, where 0.03 ms is also what two runs differ by.

    python tools/measure/wet.py

**Is it calm?** Glossy ground is hard for a denoiser, and drops as fine as a pixel may sparkle when the camera moves. A still
picture cannot show that, so films are held against the reference, frame by frame (steps of 255, RTX 2000 Ada):

| | denoiser | error, dry -> wet | flicker | swim | the 0.1 % of pixels that change most |
|---|---|---|---|---|---|
| the lane | Ray Reconstruction | 8.5 -> 9.5 | 6.9 -> 8.2 | 1.09 -> 1.18 | 106 -> 112 |
| | ours | 12.4 -> 13.0 | 9.2 -> 10.2 | 1.63 -> 1.71 | 134 -> 136 |
| the street between the puddles | Ray Reconstruction | 7.3 -> 8.3 | 5.8 -> 7.3 | 0.96 -> 1.09 | 88 -> 96 |
| | ours | 10.0 -> 10.7 | 7.3 -> 8.7 | 1.42 -> 1.57 | 109 -> 114 |
| the mender's shop | Ray Reconstruction | 7.2 -> 8.2 | 8.9 -> 10.2 | 2.05 -> 2.28 | 96 -> 101 |
| | ours | 10.4 -> 11.0 | 12.6 -> 13.4 | 2.92 -> 3.06 | 149 -> 149 |
| crates, cat and shutter | Ray Reconstruction | 7.3 -> 8.7 | 8.7 -> 10.7 | 1.58 -> 1.78 | 99 -> 105 |
| | ours | 11.4 -> 12.3 | 12.8 -> 14.3 | 2.49 -> 2.64 | 152 -> 155 |

    python tools/measure/wet.py film truth
    python tools/measure/wet.py --report

So glossy ground swims by 5 to 13 % more, and single pixels flicker by 7 to 26 % more. The last column would tell of
sparkling, since only few pixels do it: it grows by 10 % at most. The drops fade early enough. (An hour for all of it.)

The films are from before the rooms and the flat stones.

**What makes it swim?** To find out, each part was switched off by itself, without a graphics card: our denoiser, a camera that
stands still, no streaks and no rings. In the street swim is 0.841 when it is dry and 0.901 when it is wet, at the crates 0.289 and
0.312. So much of that surplus goes away, always compared with the wet picture of the same sampling:

| Switched off | the street | crates and cat |
|---|---|---|
| all of it (dry) | 0.060 | 0.022 |
| the patches of standing water | 0.028 | 0.003 |
| the drops | 0.002* | 0.013 |
| wetness of what light meets later | 0.001* | 0.011 |
| the tilt of stones and drops | 0.001* | 0.005* |
| everything but the darker colour | 0.033 | 0.015 |

Means of three samplings, which differ by up to 0.012; with a star, one sampling. The parts overlap, so they do not add up. The
switches were written for this and are not in the program; the stones were still round.

    realtime_on_cpu assets/models/night_alley/night_alley.gltf 0.1,1.15,4.9,0,-20 --fov 20 --size 320x180
        --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0 --set light_regions=1
        --set rt_light_candidates=4 --set time=3 --set exposure=1.4 --set rain=1 --set rings=0
        --set streaks=0 --set splashes=0 --frames 24 --noise 12
    dry: --set wet=0     the crates: 0.1,1.15,4.9,-34,-10

There is not one cause. In the street half of the surplus comes from the patches of standing water. The other half is there even
when the ground only gets darker, probably because the calm light goes, the one that comes from everywhere, and the noisy mirrored one
stays. At the crates it is mostly the drops, and what light meets later has a share. The tilt of the stones, which one would suspect
first, does next to nothing.

Three things were tried against it, and none was kept. Standing water as smooth as a [mirror](../05-real-time/11-mirrors.md), so that the
denoiser can look through it (roughness 0.10 instead of 0.12): more swim, 0.892 instead of 0.883. Rougher water, 0.20: 0.876, an
eighth of the surplus, and all reflections in the street get blurred for it. Leaving dry what light meets later: that is
mistake 215, and the light would be off by 1 %. What is left is the noise of the paths themselves, and that is not a
matter of wet ground.

In the mender's shop the rooms have helped, though they were not made for it. There wet things added 5 to 7 % of swim as long
as it rained in, and now 1 to 3 % (three samplings, 0.462 on average before and 0.446 now, dry 0.437).

**Mistakes made on purpose**, each caught:

| `break=` | Mistake | How it shows |
|---|---|---|
| 210 | light that the water sends down is lost | colours up to 0.47 off |
| 211 | metal and paint soak water up, too | 0.16 |
| 212 | roofs keep nothing dry | 2 m under a roof it is wet |
| 213 | drops stay behind when a thing moves | normals 0.18 apart |
| 214 | drops finer than a pixel are drawn all the same | from afar a fifth of the surface is tilted, instead of nothing |
| 870 | drops have one size on everything | on the coat up to 14.8 mm wide instead of 5.3 |
| 215 | only what the camera sees is wet, not what light meets later | mean light 1.05 % off |
| 216 | walls are as wet as the ground | over 0.9 where 0.27 is right |
| 230 | walls keep no rain out, there are only roofs | the mender's bench is wet; mean light of a picture of it 4.8 % off |
| 231 | stones are as round as drops | nothing of them is flat; mean light close to the asphalt 3.0 % off |
| 860 | wet soil has no skin, as if it were dry | it mirrors nothing |

## What went wrong

**A lacquered floor.** The first wet street shone like a gymnasium. The film had filled the bumps, we thought, and filled fewer
of them; it still shone. The bumps were never there: the lane's asphalt has 5 mm between two texels, and its normal map leans
by 0.044 on average. When it is dry nobody notices, because its roughness stands in for the stones. The film took the
roughness away, and nothing was left. Now the stones are put back, but only where there is water between them.

**Asphalt made of beads.** Those stones were at first made like the drops, since the balls were there already. From one metre
up it looked right. From close by the street was strewn with beads, each with the same small lights at the same spot. Now they are flat on top, and
the film on them is smoother, 0.15 instead of 0.30: what spread the light of the street before was the roughness of each stone, now
it is that no two stand alike. Both together do not make it swim more (0.883 and 0.903 in two samplings of the street, 0.887 and 0.904
with round stones).

**Drops like dust.** The first drops were as large as real ones, 4 to 9 mm. In a picture of the bicycle they looked like
noise. As with the [streaks](04-rain.md), more than the truth is needed: there is now a second, larger size.

**Drops like blisters.** Three days later somebody looked at the lane as if for the first time, and what they saw first was a yellow raincoat, a metre before the camera, with blisters. What helps a crate three metres away is wrong on a back that fills a quarter of the picture:
up to 15 mm, and on cloth, where cells are counted in texture coordinates, up to 21. Which size is right depends on how close one gets to a thing. So a material that soaks nothing up may say how large its drops are, by the same number that means the size of stones for asphalt:
5 mm on the coats. Everything else keeps its large ones. (Mistake 870: one size on everything.)

At first the size of the cells became a number that is read, where it had been one that is written in the shader. Everything else should have stayed as it was, bit for bit, and it did not: in the lane 0.014 % of the pixels were one step of 255 off. A compiler works out beforehand what is constant, and the card
rounds differently when it has to divide by itself. Now not the drops get smaller, but the world gets larger for them, by a factor that is 1 for everything else. Times 1 changes nothing.

**One drop as large as a sleeve.** On what bends, the cells are counted in texture coordinates. A reviewer asked what
happens to a skin without any. All of it lies in one cell then: in the test, 608 of 4000 places tilted together like a single drop.
Where texture coordinates are missing or stand still there are only drops as roughness now.

**A shortcut that was wrong by a metre.** How far it is to the edge of the roof was first handed on from square to square:
each asks its neighbours what they know. That is quick, and the lane looked right. Only a comparison with asking all squares
showed it: 7 cm off on average, over a metre in places. A neighbour under a higher roof knows where rain gets lower than *its*
roof, and that need not be lower than mine. Now all squares within reach are asked, the closest first.

**A sill that did more harm than good.** A wall that rain must get over seemed as important as a lintel that it must get under. So the map
first had both heights. Against the rays it got worse: below awnings the error rose from 0.21 to 0.30, in doorways from 0.25 to 0.31. Rain falls
steeply, 12 cm aside for each metre at most. Behind a sill 1 m high only the first 12 cm are out of its reach, two squares, and the map was wrong about
which two more often than right. Now a sill decides whether rain gets in at all, and is then forgotten.

**The shed that stayed wet.** A shed with a wall of 1.5 m below a roof at 3 m was to be dry behind that wall, and in the first
test it was not. The way out had led over the wall and down to the street, and the program took the street for the top of the wall. In
the lane nothing showed it: no wall there ends below its roof. That is what made-up scenes are for.

**A millisecond for what nobody sees.** The first version looked at every surface that any path met as closely as at the
one before the camera: four squares of the map, 24 random corners of the noise, stones, drops, one more look into a texture. The paths took
1.1 ms longer, four times what we wanted to spend on all of it, and the lane fell below 60 frames per second. Now it is a quarter of a
millisecond, for the same light: 0.06 % less in the lane.

**A test that changed nothing.** Mistake 215 made no difference at all, to the last digit. The mistake was fine; the
program that was asked had been built before it was written.

## Try it yourself

**1. Why wet brick is redder.** Take a brick that returns 0.40 of the red light, 0.15 of the green and 0.10 of the blue. Work out with the formula of this chapter (p = 0.472) what it returns when it is wet. How many times as much red as blue is it, dry and wet?

**2. Near or far?** The camera is 45 cm above the wet street and looks down at it, with one of the mistakes of the table. Where in the picture is something wrong, at our feet or further away? What would it do when the camera moves?

    vkplay --model assets/models/night_alley/night_alley.gltf \
        --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0 \
        --camera 0.05,0.45,3.35,8,-35 --size 640x360 --frames 40 --set exposure=2 \
        --set renderer=2 --set upscaler=3 --set quality=1 --set rain=1 --set time=3 \
        --set rings=0 --set streaks=0 --set splashes=0 --set break=214 --screenshot x.png

### Answers

**1.** 0.26, 0.085 and 0.055: red keeps 65 % of its light, blue only 55. So the ratio grows from 4 to 4.7. Nobody has painted anything. Whatever is dark in a colour is dark because light was swallowed, and below water it is swallowed several times.

**2.** At the upper edge, where the damp ground between the puddles lies four or five metres away: it is full of single grains, and in motion they would sparkle. The drops and stones there are finer than a pixel (mistake 214), so each pixel meets one of them or none. At our feet nothing changes. In the right picture they have become roughness, and the ground is a smooth sheen.

## Further reading

- Anders Ångström, *The Albedo of Various Surfaces of Ground*, Geografiska Annaler, 1925: the formula above
- John Lekner and Michael Dorf, *Why some things are darker when wet*, Applied Optics, 1988
- Henrik Wann Jensen, Justin Legakis and Julie Dorsey, *Rendering of Wet Materials*, 1999: also with light that wanders
  below the surface
- Sébastien Lagarde, *Water drop*, a series of articles from 2012 and 2013: how games do it
