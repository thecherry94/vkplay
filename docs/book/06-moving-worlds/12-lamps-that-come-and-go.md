# Lamps that come and go

## Why

Somebody switches on a torch. A car drives past. A spell flies through a hall and is gone. In a game such lamps are the ones people look at, and our renderer knew
nothing of them. Its lamps are triangles that glow, all of them in one [list](../05-real-time/08-choosing-lamps.md). That list is made once, when the scene is loaded, and with it a table for each
region that says which lamps are close. For the town that takes 95 ms on all cores of the processor. A lamp may sway where it hangs, but one that leaves its region is still said to be at home, and one that
was not there at the start is in no list at all.

So these lamps get a list of their own, which is made anew in every frame.

## The idea

A lamp here is a ball that glows, to all sides or through a cone. It has no triangles, and no ray can hit it. That sounds like a step back, and it makes everything easier:

- What a small ball brings to a place can be **calculated**: its light, divided by the square of the distance. Only one question needs a ray, whether something is in the way.
- Since no path can meet it by chance, there is nothing to weigh against each other. All of its light comes from asking for it.

{{figure: figures/06-torch.png}}

A torch in the lane, which is the key L. The light that it throws on the wall lights the rest of the lane in turn: that part comes from the paths, as for every other lamp.

    vkplay --model assets/models/night_alley/night_alley.gltf \
        --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0 \
        --set renderer=2 --set upscaler=3 --set quality=1 --set tonemapper=4 --set torch=300 \
        --camera 0.1,1.6,4.6,0,-6 --size 1280x720 --frames 60 --screenshot torch.png

With one lamp there is nothing to choose. With three hundred, each surface needs those that matter where it is. They travel, so no table can be made beforehand. But the card can make one in a
tenth of a millisecond, if the question is asked in the right order.

## The details

**Cells around the camera.** Space is divided into cells of one metre, 32 by 16 by 32 of them, with the camera in the middle. Around those lie as many of four metres, and around those again as many of sixteen: 256 metres to each side. For each
cell the card finds the eight lamps that are strongest there. A lamp counts with the point of the cell that is closest to it, and a cone counts only where it reaches.

{{diagram: diagrams/lamp-cells.svg}}

**Blocks first.** 49,152 cells times 300 lamps are fifteen million questions. Most of them are pointless: what is weak in one cell is weak in its neighbours, too. So blocks of 4 × 4 × 4 cells come first. For each lamp we calculate the least that it brings anywhere in the block,
and the most. Take eight lamps, and the least that the weakest of them brings: whoever brings less than that even at its best place is beaten by eight others in every cell of the block. What is left is a short list, 50 lamps of 300 on average, and only that is looked at cell by cell.

The first version of this was no quicker than all cells at once. A thread for each block went through 300 lamps one after the other, and there are only 768 blocks: next to nothing for a card that has room for some ten thousand threads at a time. Now a thread takes 32 lamps of a block, or an eighth of them, and the list of a block is a bit for each lamp. Nobody has to count how
long the list is, and it has the same order each time. That took the cells for 300 lamps from 0.27 ms to 0.11.

**All others.** Eight lamps of a cell are not all lamps, and to forget the rest would be a mistake that adds up. So each pixel also draws one lamp out of all, the bright ones more often, from an alias table as in [Choosing lamps](../05-real-time/08-choosing-lamps.md#the-details). If it is one of the eight, it has been asked already, and
nobody is asked this time. If not, it counts as many times as it was unlikely. On average that is all the light there is.

**Two rays where one looks.** The lamp that is brightest at a surface has a ray to itself. All others share the second: one of them is kept, as likely as the light that it promises, and stands for all. The lamp that was drawn for many never gets the first ray, however bright it seems: it is there by chance, and would flicker.

**A pass of its own.** These two rays could be sent by the shader of the paths, which asks for all other lamps, too. In the first version they were, and a single torch cost 0.38 ms without a single ray more. That shader has so much to [remember](../05-real-time/02-how-a-gpu-runs-a-shader.md) that each thing more slows down all of it. Nothing ties the two together, so the rays for free lamps are a small shader that
runs beside the paths. A torch then costs 0.17 ms.

**One lamp after a bounce.** Light that has bounced is weaker, and is spread out. There one lamp is drawn from the cell before anybody looks at the surface, each as likely as it is strong in this cell, and shares the ray that goes to the other lights anyway ([One ray for all lights](../05-real-time/10-one-ray-for-all-lights.md)).

| RTX 3080, long street of the town by night, 1920 × 1080, `quality=3` | whole frame | more than without |
|---|---|---|
| no such lamp | 5.5 ms | |
| a torch | 5.7 ms | 0.17 ms |
| two headlights | 5.7 ms | 0.23 ms |
| 20 lamps | 6.0 ms | 0.51 ms |
| 300 lamps | 6.1 ms | 0.62 to 0.66 ms |

Where there is none, a scene has the shaders that it always had, and the same picture to the last bit.

**The size of the ball** makes the edges of shadows soft: the ray goes to a random point of the side that faces us. What the lamp *lights* is worked out from its middle, without any chance. On something smooth that would be wrong: there one sees the lamp's own image, and a point has none. So for highlights the material is taken to be a little rougher, by as much as the
ball is large from here:

    α_wide^2 = α^2 + r^2 / (8 d^2)

The image of a disc of the angle r / d has this width, once one thinks of half vectors, which turn half as far as directions do.

**A thing that glows and has a lamp.** What one sees of a torch on a table is not the lamp, which nothing can hit, but its glass, a few triangles that glow. Now the light exists twice. A path that bounces off the table may hit the glass, and the table has asked the lamp already. As with the lamps of the list, each of the two ways gets a share, and the shares add up to 1. The numbers behind them
are the chance per solid angle of either. For the lamp it is 1 divided by the solid angle of the ball; for the bounce it is what the material says.

    share of the lamp = p_lamp^2 / (p_lamp^2 + p_bounce^2)

A rough table hardly ever hits the glass: the lamp gives nearly everything, and there is no noise. A wet floor nearly always hits it where its image lies: there the lamp stands back, and one sees the glass mirrored as it is. In the file nobody has to say any of this. Whatever glows on the node of a lamp, or hangs on it, is its body.
Such a lamp does not need the rougher material either: what is left of its highlight is worked out for the point that the ray goes to, on the surface as it is.

**In fog.** All other light in our [fog](../05b-air-fire-water-glass/02-light-in-the-air.md) is found by chance, one place on each line of sight per frame, and it is the mean of 32 frames that makes it calm. A torch that turns would leave its beam behind for half a second. Yet nothing about this beam is a matter of chance.

Look along a line of sight, and think of the lamp beside it. Seen from the lamp the line covers a half circle at most, and light that falls on it from the angle φ has come the distance h / cos φ, where h is how close the line passes. A piece of the line that the lamp sees under the angle dφ is h / cos² φ dφ long. So the square of the distance cancels:

    light / d^2 · dt = light / h · dφ

{{diagram: diagrams/beam-angles.svg}}

What was a peak that grows without end beside the lamp is now as even as can be. And the cone, a complicated body in space, becomes a plain **interval of angles**. Within it fog, phase function and the soft edge of the cone are smooth, and six steps are enough. This is the idea by which the fog has always chosen places for its other lamps, taken one step further: there is nothing left to choose.

Only whether something stands in the beam is still a question for a ray, one for each pixel of the fog. Its answer is yes or no, and the mean of eight frames makes a share of it. That share is all that is remembered. The light is multiplied with it afterwards and belongs to this very frame. So the beam turns with the torch at once, and only shadows within it are a few frames late.

The denoiser that comes after the fog is late with the beam, though, as it is with all light. If the lamps go past it (see below), so does the beam.

{{figure: figures/06-beam.png}}

The same command, with `--set fog=0.05`.

**Late light on surfaces.** The light of these lamps is worked out for this very frame, and has nearly no noise in it. And yet the light of a car that drives past at 12 m/s lies two metres behind the car. It is not our light that is late, but the [network that removes the noise](../05-real-time/07-ray-reconstruction.md). It keeps what it has shown before, and mixes in
what is new. That is how it gets calm, and it cannot know that this light needs no calming. Better light does not help: we gave it light without any noise, and it was as late.

There is a door past it. The network takes a second picture, meant for things such as smoke, which it only enlarges and lays over its own. If alpha is 0 there, it is added. So the light of these lamps on what one sees can go that way, `--set lamps_apart=1`. What has bounced goes the usual way.

| frames late | the usual way | past the denoiser |
|---|---|---|
| a car at 12 m/s | 4.9 | 1.9 |
| a torch in the hand of somebody who walks | 4.0 | 2.4 |
| a beam in fog that turns | 4.5 | 1.4 |
| 20 small lamps that wander over a wet street | 12.9 | 11.8 |

Whoever goes past the denoiser has to do without it. So as little as possible may be left to chance.

*How bright it is without shadows* we know. A surface looks at all eight lamps of its cell anyway, to choose from them. If it calculates in full what each of them brings, and adds that up, the sum has no noise at all.

*Sharp highlights* stay with the denoiser. The image of a lamp on a chrome rail is smaller than a pixel: one frame hits it, and the next one misses it. Only somebody who remembers can make that calm. So the highlight on anything smooth (roughness below 0.35 as a whole, up to 0.6 in part) goes the usual way, and is as late as it always was. Everything broad goes past.

That has a price, and the last line of the table shows it. Of a small lamp over a wet street one sees little but its highlight on the asphalt. With all highlights past the denoiser (mistake 975) those lamps are 2.9 frames late instead of 11.8, and the bar stools flash. A rule that tells a thin rail from a flat street would have both; we have none yet.

{{code: src/base/shaders/free_lamps.slang#free-returned}}

*How much of it is blocked* only rays can say. The two brightest lamps have one each, and one of the others is asked for all of them. Where nothing is in the way, no ray changes anything, and there is no noise either. What is left is the edge of soft shadows, where one ray for each pixel ends at a random point of the ball. There the pixel asks its neighbours on the same surface, as far away as the edge
is wide. How wide that is, it knows from whoever close by was in the shadow, and how far away the thing was that threw it. It asks which *share* of the light is missing, not how much light there is, or the pattern of the ground would be blurred as well. And it asks for each colour by itself: where a red lamp is blocked and a blue one is not, the shadow is blue. Four neighbours come first, and eight
more only where those do not agree. Nothing is remembered, so nothing is late.

No edge is made sharper than about a pixel, because this picture is a quarter of the pixels, and is enlarged as it is: a harder edge would show steps.

What does it cost? In time 0.17 ms more for a torch, and 0.4 to 0.5 ms more for 20 or 300 lamps. The network alone takes 0.1 to 0.15 ms of that for its second picture, however little is in it. The rest is the third ray, eight lamps in full, and the neighbours.

And the network adds nothing to this picture. While the light moves nobody sees that. When it rests, asphalt in the beam is a little coarser than next to it. That is why it is a switch.

**Not on the lake.** The [lake](../05b-air-fire-water-glass/14-a-lake.md) has a pass of its own, which asks for the sky, the sun and what stands close, and does not know these lamps. A torch at its shore lights the stones up to the edge of the water. What lies under the water stays dark, and the water does not mirror the lamp. A pool and solid glass do know them.

## In our code

The list with its handles is {{file: src/base/free_lamps.h}}. A handle has a number and a turn: whoever keeps one after its lamp is gone finds nobody, even if the number has been given out again.

{{code: src/base/free_lamps.cpp#handles}}

Blocks, and then the cells within each of them:

{{code: src/base/shaders/free_cells.slang#free-blocks}}

{{code: src/base/shaders/free_cells.slang#free-cells}}

Choosing where one looks, and after a bounce:

{{code: src/base/shaders/free_lamps.slang#free-choice}}

{{code: src/base/shaders/free_lamps.slang#free-one}}

The rays are in {{file: src/base/shaders/free_light.slang}}, the shares of a lamp and its body here:

{{code: src/base/shaders/free_lamps.slang#beside-body}}

And the beam:

{{code: src/base/shaders/fog_lamps.slang#beam}}

A torch may be switched on in the middle of a run, and the shader of the paths that knows such lamps takes a second to make. Nobody waits for it: it is made beside the pictures. Until it is there the torch lights what one sees, and only its bounced light is missing.

{{code: src/base/realtime_paths.cpp#made-soon}}

Lamps come from four places: a program that uses `lamp_add`, `lamp_change` and `lamp_remove`; a glTF file with `KHR_lights_punctual`, where they go wherever their nodes go; the torch, `--set torch=300`; and a script, `--lamps <file>`, which stands in for a game in films and tests.

## Checking it

`free_lamps_on_cpu` asks everything that needs no picture. Handles that come and go twenty thousand times. Each of 49,152 cells against a plain search among all lamps. And at 60 places the mean of 60,000 choices against the sum over all lamps: that is where a weight that is missing shows. Six deliberate mistakes, 960 to 965, each forget one of these weights, and each is noticed.

The tests `*_free_*` hold whole pictures against the path tracer, which looks at every lamp and has no cells. In a room with 40 lamps the real-time paths come to the same mean light within 0.03 %.

For lamps with bodies we have a better judge. The scene `bodies` holds two balls that glow, each around a lamp that gives exactly as much light. Our [independent path tracer](../04-path-tracing/03-proving-it-right.md) has never heard of the lamps. It finds the balls by chance, as it finds everything. If both agree, nothing counts twice (mistake 966 does), and no highlight is wider than it should be (976).

`free_gpu_overtaking_*` films two lamps that change places in the lane, past the denoiser, and asks how much of the light does anything but swell and fade as the lamp does (mistake 975: sharp highlights go past as well). `free_gpu_passing_*` measures how late the light of a lamp is that somebody carries at 6 m/s. Both depend on what NVIDIA's network does with its second picture, which may change with any version of it.

`beams_on_cpu` adds up the fog along each line of sight in 2000 small steps. A torch that turns by 180 degrees in a second has a beam that is 0.08 frames late.

## What went wrong

**Squares that flashed.** At first each cell drew the one lamp that stands for all others, for all its pixels together. On average that is as right. But the street was full of bright squares with sharp edges, a cell each, that came and went. A denoiser takes for noise what differs from pixel to pixel. This did not. Now each pixel draws for itself.

{{figure: figures/06-cells-that-flash.png}}

**A shader that knew every way.** The first version held several ways side by side, to compare them, in the shader of the paths. One torch cost 0.38 ms. The first guess was the arithmetic; it was the company. See "A pass of its own" above.

**Haze that was missing.** With 40 lamps in a street the fog was 17 % too dark. The eight best of a cell are asked, and they stand for all others: a cell knows how much those bring. First guess: too long pieces of the line for one cell. Shorter ones did not help. Neither did larger cells. Eight lamps alone were right, and sixteen were not, so it was the lists. A cell weighs each lamp
by its *closest* point, which is right for the question who may be strong here. For the question how much the others bring it flatters whoever is close: near lamps seemed twice as strong as they are on average, and the others half. With the mean over the cell the haze is 7 % too dark, which nobody sees.

**One struct, two layouts.** What a shader needs to know of these lamps is a struct of 64 bytes, which lies in a buffer for some passes and travels as a push constant for another. It ended with three unused numbers, written as one vector of three. Behind an address such a vector may begin at any multiple of 4 bytes; in a push constant it begins at a multiple of 16, and
everything after it had moved. The C++ side knew only the first. The validation layers said so, on the driver for the processor, where a wrong address does no harm. Now the unused numbers are plain ones, and nothing with a new layout goes to the card before it has run there.

**Black stretches in a small picture.** A test on the card lacked 1.2 % of the light, and the same test on the processor nothing. The difference sat in two upright stretches of the picture, at both edges of a tile 32 pixels wide, which were black in the first 255 frames. They were black only if triangles are drawn into the G-buffer, not if rays fill it, and only in pictures as small as this one. Why, we do not know yet. The lamps
have nothing to do with it, though that is where we looked first. Comparing single frames, both ways, showed it at once.

**Flicker, and the wrong culprit.** In the first version only the two brightest lamps went past the denoiser, and all others the usual way. A lamp that is overtaken then changes its way, and we expected it to flicker. So the border was made soft: the closer the third lamp came to the second, the more of the second one's light went the usual way. A test with two lamps that change places again and again
found 6.7 % of the light flickering, against 2.3 % in the usual way. At one place light fell to 86 % and rose to 110 % at each change: the soft border itself moved light from the quick way to the slow one, and back. We removed the border, let all lamps go past, and had explained everything. Then we measured again. It was 7.4 %.

The mean of all places had been made by a few of them. For the place in the middle of the list the border did count: 2.4 % with the soft one, 1.4 % without any, and also 1.4 % with a hard one, which nobody had expected. But at one place in a hundred it was over 28 %, and at the worst 122 %. Those were the legs of the bar stools, a pipe and a bicycle: highlights on thin metal. With the sharp highlights back at the denoiser it is
2.7 %. One number for a whole picture says that something is wrong, and not where.

**Purple shadows.** That version kept one number for each pixel, how much of the light gets here. With a red lamp and a blue one all shadows were a darker purple (mistake 972). The headlights of a car have the same colour, so no picture of ours had shown it. It came up when we read the code again because of the flicker, and it is the better reason for the new way.

**A test that passed on yesterday's program.** After that change all tests were fine at the first try. Only the new deliberate mistake was not noticed, and it changed not a single bit. The build had been cut off half way: its messages went through `head -30`, which closes the pipe after thirty lines. All those good results belonged to the old shader. A mistake that must be noticed also checks whether one tests what one thinks.

**The test was wrong, twice.** It said that rays to a ball end too close to its middle. The numbers were right, their sum was not: 200,000 numbers near 1, added up in 32 bits, lose what makes them differ from 1. And it said that the path tracer finds 5 % too much light at one place in sixty. There the only lamp had half set behind the surface. The test counted its middle, which was still up. The path tracer had counted the ball.

**A glow that nobody had asked for.** The scene `bodies` had been made for the path tracer, and the tests of the real-time paths take every scene of that kind by themselves. Nobody had run those before the lamps went into the main program. There the picture was 1.5 % too bright, on the card and on the processor alike. Seen as a whole that is nothing. By regions it was one thing only: the wet floor before the
balls, dark but for their images, had up to 2.3 times its light. The rougher material for highlights was to blame. It has the right width in the middle, but far outside a rough surface returns much more than a smooth one, and there the bounce did not stand up for its share. With the highlight worked out where the ray goes, 0.13 % are left, and the noise is a quarter of what it was (0.04 % instead of
0.17 % for the mean of the whole picture). Lamps without a body still have the rougher material. They need it, since no bounce ever finds them.

## Try it yourself

**1. No others.** Forty lamps in a room, and mistake 964: the second ray stands for all lamps but the brightest, and counts for one. What will the picture lose, and where most? Run it with `break=0` first, then with 964.

    vkplay --model assets/models/path_scene.gltf --lamps tests/lamps/many.txt \
        --camera 0,1.5,3.5,0,0 --size 640x360 --set renderer=2 --set sky=0 --set sun_strength=0 \
        --set time=1 --frames 32 --screenshot x.png

**2. How wide is a cone?** A line of sight passes a lamp at 2 m. The lamp shines at a right angle to the line, through a cone of 30 degrees to each side, and brings 100 at a distance of 1 m. How much light falls on the line as a whole, if there is no fog to weaken it and the cone has a hard edge?

### Answers

**1.** About two fifths of its light, and most of it on the walls in the back and on the left, where many lamps are about as bright as each other. The patches on the ceiling and on the right stay: there one lamp is much closer than all others, and it has a ray to itself. The dots are gone as well. They were lamps that are drawn seldom, and count many times for that.
(This picture comes from our own denoiser, which does not see the light of these lamps: with few of them there is hardly any noise in it. With many there is, and Ray Reconstruction takes it out.)

**2.** The angle covers 60 degrees, or 1.047. Light divided by how close the line passes is 100 / 2 = 50, so 50 · 1.047 = 52. No integral is needed, and no square of a distance.

## Further reading

- Christopher Kulla and Marcos Fajardo, "Importance Sampling Techniques for Path Tracing in Participating Media", EGSR 2012: equal angles along a line of sight.
- Ola Olsson, Markus Billeter and Ulf Assarsson, [Clustered Deferred and Forward Shading](https://www.cse.chalmers.se/~uffe/clustered_shading_preprint.pdf), 2012: cells that hold the lamps for the surfaces in them.
- Brian Karis, [Real Shading in Unreal Engine 4](https://blog.selfshadow.com/publications/s2013-shading-course/karis/s2013_pbs_epic_notes_v2.pdf), 2013: highlights of lamps that are balls.
- [KHR_lights_punctual](https://github.com/KhronosGroup/glTF/tree/main/extensions/2.0/Khronos/KHR_lights_punctual), how glTF writes such lamps down.
