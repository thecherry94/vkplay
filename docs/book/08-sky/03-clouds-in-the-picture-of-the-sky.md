# Clouds in the picture of the sky

## Why

A clear sky is a gradient. Correct, and soon forgotten. What people photograph are clouds: lit from below when the sun has just gone, mirrored in a puddle, or passing before the sun so that a courtyard goes dull and bright again.

Clouds one can fly through cost one of the best known games 2 to 4 ms in every frame (Nubis, 2023). We walk through streets. For us a cloud is something far away that lights the scene, and we have a place for such things already.

{{figure: figures/08-clouds.png}}

    vkplay --model assets/models/night_alley/night_alley.gltf --camera 0,8.6,6.6,0,9 --set north=100 --set time_of_day=17.95 --set clouds=0.5 ...

## The idea

**Paint them into the sky's picture.** Then everything that knows the sky knows clouds: light on walls, mirrors, puddles, all three renderers, without a line of new code there.

**Slowly.** Clouds are looked through once for every direction of the upper half of the sky, a million of them, and that takes a card a while. But a cloud two kilometres away hardly changes within four seconds. So each frame does a two-hundred-and-fifty-sixth part of it.

**Keep the light apart.** If the finished colour were stored, a red evening would reach the clouds four seconds late. So the map stores for each direction how much of the sun's light comes from there, how much of the light from above, how much of that from below, and how much of the sky
behind shows through. The colours are multiplied in when the sky is painted. The idea is that of Gran Turismo 7.

## The details

**Three maps.** Two are shown, blended from the older to the newer one. The third is being made. When it is done, the blend has just arrived at the newer map, the oldest one is free, and all change places. Nothing jumps, because at that moment only one map is visible:

{{diagram: diagrams/cloud-maps.svg}}

**The wind.** What one sees is up to eight seconds old. At ten metres per second a cloud has gone 80 metres by then. So the map is not read in the direction one looks, but where the cloud stood when the map was made: follow the ray up to the height of the undersides, which one sees best, go back against the wind, and look there. {{code: src/base/shaders/day_sky.slang#drift}}

**What a cloud is made of.** Two pictures of noise in three dimensions, made once at the start. The first has large lumps. The second has round heads in three sizes; it is read twice, the second time almost four times as fine, so that there are heads from 300 metres down to 20. They eat away at the lumps: above they themselves stay standing, like a cauliflower, and
below only the wisps between them do. A rule adds what every cloud has in common: a lower side that is almost level, where rising air has cooled down enough; a top that rises the higher the more cloud there is; and more water the higher the air has risen, so that a kilometre up a cloud is almost five times as dense. {{code: src/base/shaders/cloud_shape.slang#shape}}

**Where a cloud ends.** A wide, soft pattern says where there are clouds at all. It must not say where one of them ends. It only sets how large a lump has to be, and where the pattern fades out no lump is large enough. So it is always a lump that ends a cloud.

**How ragged is it?** The outline of a cloud gets longer the closer one looks, and how fast it does is called its *fractal dimension*. For a pebble it is 1. For clouds in pictures taken from satellites it is 1.35 (Lovejoy, 1982), and for small clouds others found 1.27. Ours have 1.17.

**Steps.** A ray takes wide steps through clear air. When it meets a cloud it goes back one step and begins again with fine ones. Otherwise the edge of a cloud is wherever a step happens to end, and neighbours disagree about it.

**Light that has lost its way.** This is the heart of it. In a cloud light is scattered dozens of times and nothing is swallowed, which is why clouds are white. Programs help themselves with a sum: straight light, light for which the cloud is half as thick, a quarter as thick, and so on, with weights
that look good.

We let light wander through layers of cloud by chance and compared. The usual sum, with the best weights there are, is off by more than a factor of two. The reason is not the weights. The sum only knows how much cloud lies between a point and the sun. But light that wanders does not remember the sun. What counts is which side is closer: the lit one, or the
one behind, where light gets out and is lost. So the light that wanders falls off evenly, in a straight line, from the lit side of the cloud to the other. That takes two more numbers, and the error falls from 118 % to 44. {{code: src/base/shaders/clouds.slang#many-times}}

The line is drawn across the cloud and not along the light, since whoever wanders takes the short way out. Drawn along the light it fits just as well on average, 41 %, but it is less than half as steep, because it has to suit a low sun whose light crosses the layer at a slant. Then the dark side of a cloud is not dark.

**Steps towards the sun.** Eight of them, each twice as long as the one before, from 40 metres to five kilometres. The first three see the small heads, so that these shade each other. The next two see lumps. The last three are longer than a cloud, and one point says little about kilometres; half of what they say is the mean around it.

**Light from above and from below** wanders in from both sides and shares the cloud between them, by the same straight line. It gives a cloud its dark belly.

One sees the difference in bad weather. Before, a closed cover was as blue as the sky above it. Now it is grey.

**The sun behind a cloud.** The sun is no part of the picture; every surface sends its own ray to it. So the card looks at the clouds in 32 directions around the sun and tells the processor what is left, two frames later. One number for the whole scene. Since it looks at a disc a little wider than the sun, the light fades and does not
switch.

**Shadows that travel.** So the sun goes out everywhere at once. In a lane that is right; the next cloud's edge is a hundred metres away and nobody can see so far. On [open land](../07-large-worlds/04-open-land.md) it is wrong: there the shadow of a cloud lies on one hill while the next one is in the sun, and it wanders. So for such a scene
(`cloud_shadows=1`) a second map is made, of the land from above, 256 × 256 places that lie 64 metres apart. From each of them a walk of 16 steps goes towards the sun, through the same clouds. What it finds is a share between 0 and 1, and with it each surface weighs its sunlight. That map follows the clock: it is made anew in every frame, so there is nothing to blend and nothing to move.
{{code: src/base/shaders/clouds.slang#shade}} {{code: src/base/shaders/cloud_shade.slang#sunlight-on}}

**Rain.** It never falls from a blue sky: with rain at least 80 % of it are covered.

**What it costs.** RTX 3080, the court at 1920×1080 with [Ray Reconstruction](../05-real-time/07-ray-reconstruction.md), against a clear sky with a held clock; five runs of each, taking turns, without the upscaler, whose time drifts with the card's clock rate. Milliseconds per frame:

| | from 960×540 (`quality=3`) | from 1280×720 (`quality=1`) |
|---|---|---|
| clouds at rest: only the other light | 0.007 ± 0.003 | −0.02 ± 0.03 |
| drifting clouds, held clock | 0.182 ± 0.003 | 0.19 ± 0.01 |
| drifting clouds, a clock 60 times as fast as a real one | 0.183 ± 0.004 | 0.21 ± 0.02 |

Painting the sky takes 0.04 ms of it, in every ninth frame 0.08. The maps are made beside the paths, which take 0.14 ms longer for it. That is so whether one sees the sky or not.

## In our code

| What | Where |
|---|---|
| Settings, turns of the maps | `src/base/clouds.*`, {{code: src/base/clouds.cpp#turns}} |
| The noise | {{code: src/base/shaders/clouds.slang#lumps}} |
| The walk through the layer | {{code: src/base/shaders/clouds.slang#march}} |
| Clouds before the sky, and the air before them | {{code: src/base/shaders/day_sky.slang#lay}} |
| What is left of the sun | {{code: src/base/day_sky.cpp#cover}} |
| The fit | `tools/sky/cloud_light.py` |

Settings: `clouds` (share of the sky they cover), `cloud_wind` (m/s), `cloud_wind_from` (compass), `cloud_height` (km). They need `time_of_day`.

## Checking it

`clouds_on_cpu` runs without a card.

- Each map says when it was made, so what is shown is a time as well. It has to run as evenly as the clock. If a finished map is shown at once (mistake 407), it jumps by four seconds.
- A map that is read further to windward has to look like a new one. After 200 metres of wind it is 2.8 % off; without the wind (408) 7.8 %.
- `clouds=0.5` covers 47 % of the sky on average, 0.8 covers 85 %. A closed cover lets 9 % of the sunlight through, as a dull day does.
- `day_gpu_clouds_*`: clouds that have drifted for five seconds against a run that begins at that moment, in the simple renderer and in the reference.
- Whoever stands in the shadow of a cloud sees it before the sun. So the map of the land must say of a place what the sky's picture says in the direction of the sun, although one walks up from the ground and the other out from the eye. For 240 skies: 51 % shade against 48 %, and they contradict each other in 7 of 100, at edges. If shadows lie straight below their clouds
  (mistake 542) it is 34.
- Under clouds that let 60 % of the light through, a gap 2.5 degrees above the horizon has 0.75 of the light of a clear sky, and one at 40 degrees 0.96 (`day_sky_on_cpu`). With mistake 544 it is 0.99 and 1.00.
- For eyes: `test_clouds look out/sky.ppm 17.95 0.5 0 20 2048 1920` draws a part of the sky as the map holds it, on the processor and without a renderer, a denoiser or an upscaler behind it.
- The outline has a fractal dimension between 1.1 and 1.4. The first clouds, with 1.03, fail.
- A held clock ends all work, so that a reference can add up its samples.

## What went wrong

**Clouds like watercolour.** The first version had good light, and clouds with an outline as smooth as a pebble. The obvious suspects were the size of the sky's picture, which has a third of the screen's pixels in each direction, and the denoiser. Neither had to do with it: marched in three times the resolution, without anything
behind it, the cloud was just as smooth. There were three causes, all in the cloud:

- It was cut off where the pattern of the cover ended, instead of fading out there. So the pattern drew the outline, and it is made of waves many kilometres long.
- The small heads were turned round. Above they were eaten away and the gaps between them stayed. And they moved the edge by so little that nobody could have seen either.
- The steps towards the sun did not know the heads, so nothing on the cloud had a dark side.

Each was repaired by itself and looked at by itself, beside photographs.

{{figure: figures/08-outlines.png}}

    test_clouds look out/sky.ppm 17.95 0.5 0 20 2048 960

The fractal dimension of the outline puts a number on it. Our first clouds had 1.03, hardly more than a pebble. Now they have 1.17, and real ones, with 1.27 to 1.35, are still more ragged.

**Bad weather in blue.** The first closed cover was blue. The formula for wandering light had been taken over with weights that looked right by day, on single clouds. Thick clouds showed what it could not do. Only the comparison with light by chance said that no weights would have
helped.

**A stripe to the horizon.** Straight ahead stood a small tower of streaks. All layers of noise are zero on the planes of their grid, and the camera stood on such a plane and looked along it. Now the grid is turned, and we do not stand on it.

**Combs.** The first clouds had edges like combs. Each texel began its walk a little further on than its neighbour, a usual trick against stripes, and with wide steps every texel found the edge of the cloud somewhere else.

**Waiting for one thread.** Making a map took 0.64 ms per frame at first. It keeps very few threads busy, but each of them read the noise up to two thousand times, one read after the other, because each step asked a question before the next one began. The whole frame waited for the slowest of them.
Three things helped, and one that seemed obvious did not:

- *Ask later.* Without branches the card sends for all reads towards the sun at once. 0.41 ms were left.
- *Begin at the right moment.* The paths take 3.7 ms and begin with a barrier. What starts before it is waited for; what starts right after it runs beside them.
- *Read less in a row.* Close to a point its own cover will do. 25 reads instead of 48 for each lit point, and a thread took half as long. (The clouds of today need 38, and it pays.)
- Half as many threads per frame changed nothing one could measure.

And during these measurements the clouds were drawn twice in every frame, by an old call that had been left behind the paths. The sum of all passes was 0.5 ms shorter than the frame, and both suspects, a barrier and a pass, were innocent. Only a list of when each pass begins and ends showed the same name twice. Since then the work of a frame can be done only once.

**Too much shade.** The map of shadows first used the function that looks for light *inside* a cloud. It takes steps that double, and for the long ones the mean of the neighbourhood, which is right for light that wanders. A shadow does not wander: 65 % of the land was dark. More steps did not help, 68 %. What helped was to ask for the heads as well, those round shapes at the
outline of a cloud that make it smaller than the lump it is cut from.

**A half that was not half.** `clouds=0.7` closed 96 % of the sky, and 0.15 did nothing at all. The number went straight into a threshold for noise, and noise has its values crowded in the middle. Now the curve is measured once and turned round.

**A reference that never began.** Clouds drift, so the sky was painted anew in every frame, also when the clock was held. A picture that adds up samples starts again whenever the sky changes. It would have stayed at its first sample for ever. Now everything rests when both maps are what one would make
now.

**White flecks in a grey bank.** When the [open land](../07-large-worlds/04-open-land.md) was there, one looked over the woods at the horizon for the first time, and in the grey clouds down there lay small white bars. They were gaps, one row of the map high. My first guess was their colour. Near the
horizon gaps are closed on purpose, and I thought that they were filled with the colour of the last wisp in them, which glows when the sun is behind it. So I gave them the colour of the clouds beside them. The flecks stayed as they were. Then I looked at what stands *around* them, and that was the
mistake: a cloud far away is seen through a hundred kilometres of air, and we had made that air darker, for it lies in the shade of the clouds. In the gap beside it the same air was as bright as under a clear sky. Air does not know whether there is a cloud behind it. Now both have the same air before them,
the formula has become shorter, and nothing in it is divided by nearly nothing any more.

## Try it yourself

**1. Clouds and shade.** This is the town at two in the afternoon without a cloud. What will three tenths of a sky full of clouds do to the *shade* between the houses, as long as the sun itself still shines? Look at the grey wall at the right and the red one left of it, which has the sun. Then run it with `clouds=0.3`, and at last with 0.9.

    vkplay --model assets/models/town/town.gltf --camera -14,30,46,-20,2 --size 640x360 --frames 60 \
        --set time_of_day=14 --set north=100 --set day_speed=0 --set exposure=0.8 \
        --set auto_exposure=1 --set exposure_strength=0.5 --set renderer=2 --set upscaler=3 --set quality=1 \
        --set clouds=0 --screenshot x.png

### Answers

**1.** It gets brighter and loses its blue. A cloud in the sun is much brighter than blue sky, and it shines into the shade: the red wall is 5.6 times as bright as the grey one without clouds and 3.5 times with them. With 0.9 there are no shadows any more, in the whole town at once,
since a single number says what the clouds leave of the sun. That holds for a town. For open land it does not.

## Further reading

- Kentaro Suzuki, Kenichiro Yasutomi, [Realistic Real-time Sky Dome Rendering in Gran Turismo 7](https://www.polyphony.co.jp/publications/), GDC 2023: clouds as a map that holds light and not colours.
- Andrew Schneider, [Nubis Cubed](https://advances.realtimerendering.com/s2023/Nubis%20Cubed%20(Advances%202023).pdf), SIGGRAPH 2023: clouds one can fly through, what they are made of and what they cost.
- Magnus Wrenninge, Chris Kulla, Viktor Lundqvist, Oz: The Great and Volumetric, SIGGRAPH Talks 2013: the sum of ever thinner clouds that we measured ourselves against.
- Shaun Lovejoy, [Area-Perimeter Relation for Rain and Cloud Areas](https://doi.org/10.1126/science.216.4542.185), Science 216, 1982: how ragged the outline of a cloud is, from one kilometre to a thousand.
- Craig F. Bohren, Multiple scattering of light and some of its observable consequences, American Journal of Physics 55, 1987: why a cloud is white above and grey below, with a straight line and little else.
