# Clouds in the picture of the sky

## Why

A clear sky is a gradient. Correct, and soon forgotten. What people photograph are clouds: white towers over a meadow in June, a rim of light when the sun is behind them, a courtyard that goes dull and bright again.

And clouds are easy to get wrong. Everybody has looked at them for a lifetime. Our first ones were right on average, in brightness, in colour and in the share of the sky they covered, and a stranger said at once: cotton.

{{figure: figures/08-cumulus.png}}

    scripts/dev.sh show land --camera 5.7,13.95,83.82,-50,9 --set time_of_day=14 --frames 90 --screenshot out/cumulus.png

Clouds one can fly through cost one of the best known games 2 to 4 ms in every frame (Nubis, 2023). We walk. For somebody who walks a cloud is something far away that lights the scene, and we have a place for such things already.

## The idea

**Paint them into the sky's picture.** Then everything that knows the sky knows clouds: light on walls, mirrors, puddles, all three renderers.

**Slowly.** Clouds are looked through once for every direction of the upper half of the sky, two million of them, and that takes a card a while. But a cloud two kilometres away hardly changes within four seconds. So each frame does a two-hundred-and-fifty-sixth part of it.

**Keep the light apart.** If the finished colour were stored, a red evening would reach the clouds four seconds late. So the map stores for each direction how much of the sun's light comes from there, how much of the light from above, and how much of the sky
behind shows through. The colours are multiplied in when the sky is painted. The idea is that of Gran Turismo 7.

**Ask the truth.** Light in a cloud is scattered dozens of times. Nobody can calculate that in a millisecond, so every program has a formula that looks good. But on a processor, with minutes instead of milliseconds, one can follow light through the very same cloud, droplet by droplet. That tells what the formula
should have said.

## The details

### What a cloud is made of

**One level below, domes above.** Air that rises cools down, and at one height it cannot hold its water any more. All clouds of an afternoon begin at that height, so their undersides are level. Above it warm air shoots up in bubbles, and each bubble is a round head.

So a cloud is made of *domes* that stand on a level. They come from a picture of noise in three dimensions, in two sizes, a kilometre wide and half a kilometre. A wide, soft pattern says how much cloud there is in a region. Where there is little, only the tips of the domes stand out, and they are flat. Where there is much, they grow together
and tower up. That is one line of arithmetic: a place belongs to the cloud if the dome there is larger than what is asked for at this height.

**Heads on heads.** From these domes a second noise eats. It has round heads in five sizes, from 230 metres down to 15. They are read with two reads, since a picture has four channels and one can keep a size in each. Above, the heads stand out as in a cauliflower. At the lower side, where a cloud dissolves, wisps take their place. How deep they eat is counted in metres. So one has to know how steep the dome is at this place, and that follows from the noise that has been read anyway, since the form of the domes is known. {{code: src/base/shaders/cloud_shape.slang#shape}}

**A cloud has an edge.** Within twenty or thirty metres it goes from nothing to thick. If it takes a hundred metres instead, all the heads are there and nobody sees them.

**The heads rise.** The air in a cloud goes up at a metre or two per second. So the noise moves up through the clouds at 1.5 m/s, while the clouds themselves stay where they are. In a fast film one sees them boil.

### How far to the next cloud?

The number that says whether a place is in a cloud also says how far away the next one is, because it never falls off faster than so much per kilometre. That is worth more than it seems. In clear air a ray goes exactly as far as it safely can: hundreds of metres between two clouds, a few metres beside one. (The idea is Hart's *sphere tracing*, 1996; Nubis does the same with
distances that were calculated beforehand.) {{code: src/base/shaders/clouds.slang#march}}

A texel of the map needs 278 reads of the noise that way. With our first method, wide steps of even length that became short ones at a cloud, it was 1481.

### Light that has lost its way

A droplet sends light almost straight on. After a few droplets it is still roughly on its way; after a dozen it has forgotten where it came from, and wanders. Nothing is swallowed. So for each point the light of the sun has three parts:

- *Straight*: it came through whatever stands before the point and was turned once. An exponential, and exact.
- *Turned a few times*: it falls off much slower, and is spread wider.
- *Wandering*: here it does not matter how much cloud lies before the point, but which side is closer: the lit one, or the one behind, where light gets out and is lost. So this part falls off in a straight line from one side to the other. (Bohren explains it with nothing but coins.)

{{code: src/base/shaders/cloud_light.slang#many-times}}

These parts have nine numbers. To find them, light walks by chance: from a point in a cloud from droplet to droplet, 128 times, at more than ten thousand points and five hours of the day. {{code: src/base/tests/test_cloud_walk.slang#walk}} A small program then looks for the numbers that agree best (`tools/sky/cloud_light.py`).

**Clouds in the shadow of clouds.** In the evening the sun stands so low that one cloud lies in the shadow of another, kilometres away. A read there says either cloud or no cloud. Our first version took the mean of what may be there. That is wrong, and one sees it: light that finds a gap comes through completely, and the mean of a gap and of a cloud is a thin cloud,
everywhere. So four reads further away now give a *share*: that much of the sunlight arrives, and arrives undimmed. {{code: src/base/shaders/cloud_light.slang#others}}

{{figure: figures/08-clouds.png}}

    vkplay --model assets/models/night_alley/night_alley.gltf --camera 0,8.6,6.6,0,9 --size 1280x720 --frames 90 \
        --set renderer=2 --set upscaler=3 --set quality=1 --set north=100 --set time_of_day=17.95 --set day_speed=0 --set clouds=0.5 --set steam=1 \
        --set exposure=0.8 --set auto_exposure=1 --set exposure_strength=0.5 --set bloom=0.05 --screenshot x.png

**Light from above and from below** wanders in from both sides and shares the cloud between them, by the same straight line. It gives a cloud its grey belly. How much cloud lies above a point and below it needs no reads at all: the shape knows how high it is.

Here is what that makes of the sun's light, against the walk by chance. A third of the places each time, in the order of our own brightness; 1 is right:

| | the darkest third | the brightest third | all |
|---|---|---|---|
| 14:00, single clouds | 0.74 | 1.22 | 1.08 |
| 17:00 | 0.56 | 1.31 | 1.02 |
| 18:30 | 0.51 | 1.01 | 0.89 |
| 18:30, 70 % covered | 0.89 | 0.82 | 0.81 |
| noon, closed | 0.83 | 0.99 | 0.92 |

### A square map

What is the best shape for a map of the sky? Rows and columns, as on a globe, are the obvious one. But then as many texels lie in the smallest circle overhead as along the whole horizon, and it is at the horizon where clouds are small and where one looks.

So the map is a square. Its middle is straight up and its whole edge is the horizon. {{code: src/base/shaders/cloud_map.slang#square}}

{{diagram: diagrams/cloud-square.svg}}

It has 1536 × 1536 texels, 2.25 times as many as the old map, and near the horizon they are two to three times as fine.

**Eyes read the map themselves.** This is easy to miss. The sky's picture, into which the clouds are painted, has a texel for three pixels: enough for light. Whoever makes the map finer and still looks at the picture sees no difference at all. So a pixel that shows the sky reads the map, and only light, mirrors and puddles take the picture. {{code: src/base/shaders/environment.slang#seen}}

### Clouds that move

**Three maps.** Two are shown, blended from the older to the newer one. The third is being made. When it is done, the blend has just arrived at the newer map, the oldest one is free, and all change places. Nothing jumps, because at that moment only one map is visible:

{{diagram: diagrams/cloud-maps.svg}}

**The wind, and we.** What one sees is up to eight seconds old. Meanwhile the wind has carried the clouds on, and perhaps we have walked. So the map is not read in the direction one looks, but where the cloud stood when the map was made: follow the ray up to the cloud, go back against the wind, and look there. {{code: src/base/shaders/sky_seen.slang#drift}}

How far up *is* the cloud? Its lower side is at 1300 metres and its top perhaps at 2500, and for our eyes the top moves a good deal slower. If all of it is taken for one level, the two maps that are blended show a tower in two places, twenty metres apart: in the middle of each blend it is a little out of focus, every four seconds. So the map also keeps how high the cloud is.
There was room for that. A map has four numbers per texel, and one of them was not needed: whatever does not show the sky is lit from above or from below, so the light from below is what is left.

**From where one stands.** A map shows the sky from one place. If that is always the middle of the world, somebody in a village a kilometre away sees the clouds over the middle of the world, while the shadows on the fields come from the clouds over the village. So the map is made for where the camera is.

**Other clouds.** Whoever asks for many clouds instead of few sees the sky fade into them within three seconds. Their shadows on the land come with them. They could be there at once, and in our first film they were: the meadow went dark under a blue sky. (Mistake 763.)

**The sun behind a cloud.** The sun is no part of the picture; every surface sends its own ray to it. So the card looks at the clouds in 32 directions around the sun and tells the processor what is left, two frames later. One number for the whole scene. Since it looks at a disc a little wider than the sun, the light fades and does not
switch.

**Shadows that travel.** So the sun goes out everywhere at once. In a lane that is right; the next cloud's edge is a hundred metres away and nobody can see so far. On [open land](../07-large-worlds/04-open-land.md) it is wrong: there the shadow of a cloud lies on one hill while the next one is in the sun, and it wanders. So for such a scene
(`cloud_shadows=1`) a second map is made, of the land from above, 256 × 256 places that lie 64 metres apart. From each of them a walk of 16 steps goes towards the sun, through the same clouds. What it finds is a share between 0 and 1, and with it each surface weighs its sunlight. That map follows the clock: it is made anew in every frame, so there is nothing to blend and nothing to move.
{{code: src/base/shaders/clouds.slang#shade}} {{code: src/base/shaders/cloud_shade.slang#sunlight-on}}

**Rain.** It never falls from a blue sky: with rain at least 80 % of it are covered.

### Why no real volume?

Games in which one flies look through the clouds for every pixel, in every frame. We could do that now, with the same shape and the same light. What would it cost, and bring?

| | the map | each pixel, in every frame |
|---|---|---|
| Reads of the noise per frame | 2.6 million | 45 to 115 million, at 960 × 540, depending on how much sky one sees |
| Time on the RTX 3080 | 0.15 ms, painting the sky included | 0.5 to 1.3 ms, if they go as fast as those for the shadows on the land (calculated, not built); Nubis, 2023: 2 to 4 ms |
| Beside it | the maps, 57 MB | something that calms its noise over time |
| Somebody walks or drives | right, but for a few pixels in the first seconds | right |
| A hill reaches into a cloud, somebody flies through one | wrong | right |

For somebody on foot the two pictures are the same. So a volume is something to build on the day when somebody flies, or when a mountain is higher than 1300 metres.

### What it costs

RTX 3080, 1920 × 1080 with [Ray Reconstruction](../05-real-time/07-ray-reconstruction.md) from 960 × 540, six runs of each, taking turns. Milliseconds per frame, against the same scene without a cloud:

| | the clouds of cotton | the clouds of this chapter |
|---|---|---|
| the court, 40 % covered | 0.21 | 0.15 |
| the same in a time lapse, 600 times as fast | | 0.49 |

Within these runs the difference lay between 0.12 and 0.37, so the second decimal is not to be trusted. In the land, where one sees much sky, everything together (shape, light, the larger map, pixels that read it, the shadows on the fields) is 0.03 to 0.05 ms *faster* than before, in three measurements. The parts of the last one:

| land, 30 % covered | before | now |
|---|---|---|
| the map, beside the paths | 1.10 | 0.62 |
| paths, which wait for the same memory | 2.06 | 2.04 |
| shadows on the land | 0.063 | 0.026 |
| the sky's picture | 0.042 | 0.051 |
| pixels that show the sky read the map | | 0.027 |
| the whole frame | 7.34 | 7.29 |

The map takes 0.6 ms and yet costs so little because it runs beside the paths, on a card that has threads to spare. In a time lapse the clouds go as fast as a storm. A map that is a second old would then have to be pushed aside by kilometres, and it tears. So there the maps are made up to eight times as often, and that costs.

## In our code

| What | Where |
|---|---|
| Settings, turns of the maps | `src/base/clouds.*`, {{code: src/base/clouds.cpp#turns}} |
| The noise | {{code: src/base/shaders/clouds.slang#lumps}} |
| The shape | {{code: src/base/shaders/cloud_shape.slang#shape}} |
| The light | {{code: src/base/shaders/cloud_light.slang#many-times}} |
| Where a direction lies on the map | {{code: src/base/shaders/cloud_map.slang#square}} |
| Clouds before the sky, and the air before them | {{code: src/base/shaders/sky_seen.slang#lay}} |
| What is left of the sun | {{code: src/base/day_sky.cpp#cover}} |
| The fit | `tools/sky/cloud_light.py` |

Settings: `clouds` (share of the sky they cover), `cloud_wind` (m/s), `cloud_wind_from` (compass), `cloud_height` (km). They need `time_of_day`.

## Checking it

`clouds_on_cpu` runs without a card, in half a minute.

- *Shape.* From above, on ten by ten kilometres: undersides are level but for 15 metres. 57 towers, and 200 metres below their tops half of them are more than 890 metres wide; one in 28 is a spike, narrower than a single head. If the clouds are twice as high (mistake 752), one in 5 is.
- *Clear air is clear.* In eight skies the test counts crumbs, pieces of cloud of less than 40 texels that hang there by themselves: 26 in a sky on average. With heads that eat as deep on a flat dome as on a steep one (mistake 753) there are 84.
- *Steps.* Whoever takes four times as many steps, a quarter as long, sees the same but for 0.6 % of the sky. If the steps are used up before a ray is through (750), 2.4 % of the sky are open that should not be.
- *Light*: the table above. If no cloud stands in the shadow of another one (751), the evening has twice the light it should have.
- *The square*: there and back a place moves by a thousandth of a texel.
- *Moving.* A map that is ten seconds old, made 150 metres away, against one that is made here and now: 2.1 % off, high towers 11 %. Without the wind (408) 8.7 and 25, with all clouds on one level (760) 2.3 and 17.
- *Turns.* Each map says when it was made, so what is shown is a time as well. It has to run as evenly as the clock. If a finished map is shown at once (407), it jumps by four seconds.
- *Shadows.* Whoever stands in the shadow of a cloud sees it before the sun. So the map of the land must say of a place what the sky's picture, made for somebody who stands there, says in the direction of the sun, although one walks up from the ground and the other out from the eye. For 240 skies and as many places up to 1.7 kilometres from the middle they contradict each other
  in 3 of 100, at edges. If the sky stays behind when one walks away (761) it is 29, and if shadows lie straight below their clouds (542) 38.
- `clouds=0.5` covers 49 % of the sky on average, 0.8 covers 82 %. A closed cover lets 11 % of the sunlight through, as a dull day does.
- On the card, `day_gpu_*`: clouds that have drifted for five seconds against a run that begins at that moment; the sky 900 metres to windward against the one that the wind brings from there; and that eyes do not get the coarse picture (762).
- Under clouds that let 60 % of the light through, a gap 2.5 degrees above the horizon has 0.75 of the light of a clear sky, and one at 40 degrees 0.96 (`day_sky_on_cpu`). With mistake 544 it is 0.99 and 1.00.
- For eyes: `test_clouds look out/sky.ppm 17.95 0.5 0 20 1536 1920` draws a part of the sky as the map holds it, on the processor and without a renderer, a denoiser or an upscaler behind it.
- A held clock ends all work, so that a reference can add up its samples.

## What went wrong

**Clouds of cotton.** In the lane one sees a strip of sky, and there our clouds had been good enough for weeks. Then there was a meadow with half a picture of sky, and somebody who had never seen the project wrote: smooth inside, soft at the edge, no towers. The map was coarse, a texel for three pixels, and that was the obvious suspect. But a map sixteen times as fine only cleaned the edge.

{{figure: figures/08-cotton.png}}

It took four things, and three of them had nothing to do with resolution:

- *The edge was a slope.* From nothing to thick it took about a hundred metres.
- *Pieces were missing.* This was a plain mistake that nobody had noticed, because clouds may look like anything. A ray had 200 steps. If it passed close to one cloud it used them up there, and reported clear sky, whatever came behind. So the lit tops were bitten off. We found it only when the slow walk by chance, which knows no steps, drew a larger cloud than the picture did: 51 % of the view instead of 45.
- *The shade was too light.* In the evening the darkest tenth of the clouds had ten times the sunlight it should have. That was the "peach-coloured paper": without shade there is no shape.
- And in the end the map, but not by itself.

**A finer map that changed nothing.** We tried the square map, with seven times as many texels at the horizon, and the picture stayed as it was. To the pixel. The clouds go through the picture of the sky, and that is as coarse as the old map had been. Two sieves behind each other: whoever makes one of them finer still gets what the other lets through.

**A formula that did not believe its own numbers.** The first fit against the truth used what the shader finds with its few reads: so much cloud before this point, so much light. The result had shades that were too light and tops that were too dull, whatever we tried. The reason is an old one from statistics. What the shader finds is wrong now and then, and a formula that is fitted to
a measure with errors learns to trust it less. So it says something in the middle, always. Fitted to the *true* thickness instead, with the shader's reads put in afterwards, the darkest tenth at noon came down from 1.8 times the truth to 1.4, and in the evening the rims began to glow.

**Terraces.** Then there were level bands in the shade of each cloud, as on a map of a mountain. The steps towards the sun double in length, 15 metres, 30, 60, up to half a kilometre. Each asks one place, which is either cloud or not. So the outline of the cloud was stamped onto its own shade once for each step. Now a long step asks how *full* its half kilometre is, and near an outline the answer is something between.

**Towers like church spires.** The first domes were cones, then balls that were cut off, and both end in a point as soon as they are stretched. A real tower is as wide at its shoulders as below. The noise now holds domes with steep sides and flat tops, and a test counts spikes.

**Crumbs beside the towers.** Right of the highest cloud of the meadow hung a swarm of a dozen crumbs, and on its top stood something like grey smoke. The heads took a fixed share of `s`, and on the flat top of a dome `s` hardly grows: the same share is half a kilometre deep there, and nothing is left but what lies between the heads. Now the depth is counted in metres: 26 crumbs in a sky instead of 82, one tower in 28 a spike instead of one in 11, and an outline that is a little less ragged, 1.09 instead of 1.15. None of eleven other settings that we tried kept the old raggedness without the swarm.

**Clouds like watercolour.** The very first version had an outline as smooth as a pebble. It was cut off where the pattern of the cover ended, instead of fading out there, so the pattern drew the outline, and it is made of waves many kilometres long. Ever since it is the domes that end a cloud.

**Bad weather in blue.** The first closed cover was blue. The formula for wandering light had been taken over with weights that looked right by day, on single clouds. Thick clouds showed what it could not do.

**A stripe to the horizon.** Straight ahead stood a small tower of streaks. All layers of noise are zero on the planes of their grid, and the camera stood on such a plane and looked along it. Now the grid is turned, and we do not stand on it.

**Waiting for one thread.** Making a map took 0.64 ms per frame at first. It keeps very few threads busy, but each of them read the noise up to two thousand times, one read after the other, because each step asked a question before the next one began. The whole frame waited for the slowest of them. What helped most was to ask later: without branches the card sends for all reads towards the sun at once. And to begin at the right
moment: the paths begin with a barrier, and what starts right after it runs beside them.

During these measurements the clouds were drawn twice in every frame, by an old call that had been left behind the paths. The sum of all passes was 0.5 ms shorter than the frame, and both suspects, a barrier and a pass, were innocent. Only a list of when each pass begins and ends showed the same name twice. Since then the work of a frame can be done only once.

**A half that was not half.** `clouds=0.7` closed 96 % of the sky, and 0.15 did nothing at all. The number went straight into a threshold for noise, and noise has its values crowded in the middle. Now the curve is measured once and turned round (`test_clouds curve`), after every change of the shape.

**A reference that never began.** Clouds drift, so the sky was painted anew in every frame, also when the clock was held. A picture that adds up samples starts again whenever the sky changes. It would have stayed at its first sample for ever. Now everything rests when both maps are what one would make
now. When the maps learned to follow the camera, this nearly came back: every centimetre would have been another place. So they are made for places on a grid 16 metres wide.

**A reference that never began, again.** When eyes learned to read the map of the clouds themselves, the picture of the sky got a note that says where to find it, and that is another place in each of two frames. The path tracer compares all it is told with what it was told in the frame before, saw 1, 2, 1, 2, and began anew each time. Every reference under clouds had only the samples of its last frame, 4 instead of 256, and looked like a somewhat noisy picture. No test counted. One does now, and the tool that makes films refuses a truth that has fewer samples than it was asked for.

**White flecks in a grey bank.** Over the woods at the horizon lay small white bars in the grey clouds. They were gaps, one row of the map high. A cloud far away is seen through a hundred kilometres of air, and we had made that air darker, for it lies in the shade of the clouds. In the gap beside it the same air was as bright as under a clear sky. Air does not know whether there is a cloud behind it.
Now both have the same air before them.

## Try it yourself

**1. Clouds and shade.** This is the town at two in the afternoon without a cloud. What will three tenths of a sky full of clouds do to the *shade* between the houses, as long as the sun itself still shines? Look at the grey wall at the right and the red one left of it, which has the sun. Then run it with `clouds=0.3`, and at last with 0.9.

    vkplay --model assets/models/town/town.gltf --camera -14,30,46,-20,2 --size 640x360 --frames 60 \
        --set time_of_day=14 --set north=100 --set day_speed=0 --set exposure=0.8 \
        --set auto_exposure=1 --set exposure_strength=0.5 --set renderer=2 --set upscaler=3 --set quality=1 \
        --set clouds=0 --screenshot x.png

**2. The coarse sieve.** Which parts of this picture change with `break=762`, which gives eyes the picture of the sky instead of the map? Say it before you look.

    vkplay --model assets/models/showcase/showcase.gltf --camera 0,50,0,40,25 --size 1920x1080 --frames 60 \
        --set time_of_day=15 --set north=90 --set clouds=0.5 --set day_speed=0 --screenshot x.png

### Answers

**1.** It gets brighter and loses its blue. A cloud in the sun is much brighter than blue sky, and it shines into the shade: on the screen the red wall is 7.7 times as bright as the grey one without clouds, and 4.3 times with them. Without clouds the grey wall is almost four times as blue as it is red, with them not even one and a half times. With 0.9 there are no shadows any more, in the whole town at once,
since a single number says what the clouds leave of the sun, and the grey wall is the brighter one of the two. That holds for a town. For [open land](../07-large-worlds/04-open-land.md) it does not.

**2.** Only the edges of the clouds, and their small heads: they get softer, by about three pixels. In less than one of a hundred pixels of the sky the difference is larger than 8 of 255 steps. The ground does not change by a single bit, since it has always been lit by the picture, and the picture is right on average.

## Further reading

- Kentaro Suzuki, Kenichiro Yasutomi, [Realistic Real-time Sky Dome Rendering in Gran Turismo 7](https://www.polyphony.co.jp/publications/), GDC 2023: clouds as a map that holds light and not colours, square and finer at the horizon.
- Andrew Schneider, [Nubis Cubed](https://advances.realtimerendering.com/s2023/Nubis%20Cubed%20(Advances%202023).pdf), SIGGRAPH 2023: clouds one can fly through, what they are made of and what they cost.
- John C. Hart, Sphere Tracing: A Geometric Method for the Antialiased Ray Tracing of Implicit Surfaces, The Visual Computer 12, 1996: steps as long as the way that is certainly free.
- E. R. Woodcock and others, Techniques Used in the GEM Code for Monte Carlo Neutronics Calculations, 1965: how to walk by chance through something of uneven thickness, without error.
- Craig F. Bohren, Multiple scattering of light and some of its observable consequences, American Journal of Physics 55, 1987: why a cloud is white above and grey below, with a straight line and little else.
- Shaun Lovejoy, [Area-Perimeter Relation for Rain and Cloud Areas](https://doi.org/10.1126/science.216.4542.185), Science 216, 1982: how ragged the outline of a cloud is, from one kilometre to a thousand. Real ones have a fractal dimension of 1.35, ours 1.09, a pebble 1.
