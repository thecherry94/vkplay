# The colour of the hour

## Why

Our courtyard had a sun that one could put anywhere, and a sky that did not care where. Blue above, pale below, always the same. With the sun on the horizon it was noon with long shadows.

At night there was a [picture of a night](../04-path-tracing/01-light-from-everywhere.md#the-details), painted by formula. Between the two lay nothing: no morning, no evening, no dusk in which the lamps of a street take over
from the sky. That hour is the one photographers wait for.

{{figure: figures/08-dusk.png}}

    vkplay --model assets/models/night_alley/night_alley.gltf --camera 0.1,1.15,4.9,0,-4 --set north=100
        --set time_of_day=18.5 --set renderer=2 --set upscaler=3 --set auto_exposure=1 ...

Now there is one number, the time of day, and the rest follows from it. The [town](../07-large-worlds/03-a-town-of-parts.md) from above at half past twelve, half past five, half past six and eleven at night:

{{figure: figures/08-hours.png}}

    vkplay --model assets/models/town/town.gltf --camera -14,30,46,-20,2 --set north=100 --set clouds=0.35 --set stars=1 --size 1280x720 --frames 120
        --set renderer=2 --set upscaler=3 --set quality=1 --set exposure=0.8 --set auto_exposure=1 --set exposure_strength=0.5 --set bloom=0.05
        --set day_speed=0 --set time_of_day=12.5 (17.5, 18.5, 23)

## The idea

**Air is not empty.** Sunlight on its way to us meets molecules, and now and then one of them throws a bit of light aside. What is thrown aside comes to us from all directions: that is the sky. What is left comes from
the sun.

**Short waves are thrown aside more often.** A molecule is far smaller than a wave of light, and then the chance goes with one over the fourth power of the wavelength: three to four times as often for blue light as for red. This is **Rayleigh scattering**. That one fact makes the sky blue *and* the evening sun red. In the evening
light comes in flat and has a far longer way through the air:

{{diagram: diagrams/sun-colours.svg}}

With the sun at 60 degrees 66 % of the blue and 80 % of the orange light arrive. At 5 degrees it is 2 % and 14 %.

**Haze is the second half.** Fine dust near the ground scatters light of all colours, and most of it nearly straight on. Its grains are about as large as a wave, and the theory for those is Gustav Mie's, so this is called **Mie scattering**. It is the bright glow around the sun and the white of the horizon.

**So we calculate air, not a sky.** Go along each line of sight, ask at every step how much sunlight arrives there and how much of it turns towards us. The hour only decides where the sun stands.

## The details

**Light that is scattered twice.** Often light turns not once but many times before it reaches us. Without it the sky is 45 % darker. To follow it exactly takes thousands of paths for each direction.
Hillaire found in 2020 a short way: light that has been scattered twice comes from nearly everywhere alike. So one number per height is enough, and each further round has the same share of the one before:

$$
1 + a + a^2 + a^3 + ... = \frac{1}{1 - a}
$$

Two small tables hold what is expensive: how much sunlight arrives at a height, 256 x 64 numbers, and how much light wanders around there, 64 x 32. They depend on the air alone, not on the hour. {{code: src/base/air.cpp#around}}
makes the second one.

**A small correction with a large effect.** Haze sends light forwards. Four tenths of what it scatters go on so nearly straight that they had better count as not scattered at all, or the sky near the horizon gets a
fifth too dark at sunset. That one number brings the error over the whole sky from 15 % down to 9.

**Three colours, but which?** A screen has red, green and blue, so one calculates three colours. Most programs take light of 680, 550 and 440 nanometres for them. By day nobody notices. After sunset it goes wrong:

| sun 4 degrees below the horizon, straight up | red | green | blue |
|---|---|---|---|
| 45 wavelengths, the truth | 0.55 | 1.01 | 2.29 |
| 680, 550 and 440 nm as red, green, blue | 1.08 | 0.87 | 2.09 |
| ours | 0.58 | 1.00 | 2.27 |

Twice the red it should have: the blue hour turns purple. Red on a screen is no pure colour but a wide mixture, and a pure one behaves differently in air, above all in ozone. Ghost of Tsushima met the same thing and
[chose its three colours on purpose](https://advances.realtimerendering.com/s2021/jpatry_advances2021.pdf). So did we: a small program tries all threes and finds for each the matrix that turns it into red, green
and blue. 620, 530 and 450 nm win. All it costs is one matrix for each entry of a small table.

**Real light.** A clear noon gives 100 000 lux, a street under lamps 10, and a sky over a town at night less than one. The picture used to hide that, with a day about as bright as a night. For a dusk it has to be true, since what one wants to
see is which of the two lights is the stronger one, minute by minute. So the sky now has the strength it has, one unit being about 13 lux, and the picture is exposed for its hour, like a photograph: by 10.6 [stops](../02-real-scenes/04-hdr-and-tone-mapping.md#the-details)
less at noon, by nothing at night. A lantern that glows in the evening is then a pale thing by day, without anybody having switched it off.

**No switch between day and night.** The night's picture is simply added, always. By day it is less than a ten-thousandth of the light and nobody can tell. When the sun is far enough below the horizon it is all that is left. Only the one strong
light in the scene has to change its place, from the sun to the moon. It does so between 4 and 9 degrees below the horizon, where both are dark.

**Making it while it runs.** The picture of the sky has two million texels, and the [tables for choosing directions](../04-path-tracing/01-light-from-everywhere.md#the-details) hang on it. Both must be made anew when the sun moves. So the work comes in rounds
of nine frames: eight paint an eighth of the picture each, the ninth makes the tables. While the clock stands still nothing is done at all.

**A table made by one thread.** Choosing a direction by its brightness needs an alias table for each row. Making one is a chain: every step needs the one before. Our first version read the picture's memory in that chain, 768 times, and waited each
time. It took 0.19 ms with sixteen threads at work and the rest of the card idle. Now a group of 256 threads fetches the numbers first, all at once, into the small fast memory that a group shares. Then one of them does the
chain: 0.04 ms. {{code: src/base/shaders/day_sky.slang#sweep}}

## In our code

| What | Where |
|---|---|
| Air, its tables, the place of the sun | `src/base/air.*`, {{code: src/base/air.cpp#walk}} |
| Which three colours | {{code: src/base/air.cpp#colours}}, `tools/sky/colours.py` |
| How haze scatters, by Mie's theory | `tools/sky/haze.py` |
| The same walk on the card | {{code: src/base/shaders/air.slang#along}} |
| Sun, moon, exposure for an hour | {{code: src/base/day_sky.cpp#moment}}, {{code: src/base/day_sky.cpp#stops}} |
| Who paints what in which frame | {{code: src/base/day_sky.cpp#slice}} |
| Painting | {{code: src/base/shaders/day_sky.slang#paint}} |
| The sun one looks at | {{code: src/base/shaders/environment.slang#disc}} |

Settings: `time_of_day` (hours; without it the older sky is used), `day_speed` (times faster than real), `latitude`, `day_of_year`, `north`, `haze`.

## Checking it

- `air` compares the sky with light that wanders through the air by chance, scattered as often as it likes: 36 colours, 5.6 % off on average, 12 % at most. And our three colours with 45: 3.4 % off, where the
  neighbours of the usual three (685, 555, 445 nm) are 104 %.
- The same test asks how bright it gets on the ground, from noon to dusk, and compares with the formula of the US Naval Observatory, made from measurements. By day we are within 25 %. Nine degrees below the
  horizon, where two millionths of the light are left, ours is brighter by a factor of 1.8.
- `day_sky_on_cpu` runs the shader on the processor: the painted picture against the walk in double precision (0.02 %), what the tables promise against what they do, a whole day in steps of six seconds
  without a jump. `gpu_day_sky` holds the card against it: 0.1 %.
- `day_gpu_*`: all three renderers show the same sky and the same light, and a clock that has stopped leaves the picture of its moment.

To see it: `scripts/dev.sh run --scene model --set time_of_day=17.5 --camera 0,1.7,6,90,10 --screenshot out/evening.png`.

## What went wrong

**Fog that forgot.** Fog and steam [remember their light](../05b-air-fire-water-glass/02-light-in-the-air.md) over many frames, and forget sooner when it changes. How much it changes was judged for each colour of the sun by itself. A
setting sun loses its blue first. When next to nothing of it was left, it lost a tenth of that from frame to frame, and the memory was emptied each time, for the sake of light nobody could see. The steam fell into blocks. After sunset it was the other way round: the
sun was out, nothing seemed to change, and nobody told the fog that the sky was getting darker. Now the change is judged against the light of sun and sky together (mistake 405).

**A repair that was worse.** The first idea was to let the air remember six times as long while a clock runs, for less noise. Measured against a clock that had been held at the same moment, the fog of the lane then ran 6.6 of 255 behind the
light at 500 times the real speed. With the short memory it is 2.4. The idea is gone.

**A guard who does not look.** The sky is made in up to six passes, and each has to wait for the one before. To have validation watch over that we gave the shader its buffers in the way validation is said to see. Then we took out every single wait, and it said nothing. The buffers went back to where they
had been, and `frames_in_flight` now reads the list of commands itself: between two passes there has to be a wait (mistake 406).

**Too good a disguise.** A deliberate mistake told the path tracer wrong chances for its directions, two thousand times too small. The picture stayed right. Light is looked for [in two ways](../04-path-tracing/02-following-light.md), each weighed by its chance, and the
second quietly took over all the work. The mistake that is tested now says *twice as likely*, which no other way can make good.

**An address compared with nothing.** One comparison of a pointer with `nullptr` in a shader, and the program asked every graphics card for 64-bit integers. Validation said so on the first run, on the processor, before a card had seen it.

**A clock that thought everything over again.** The hour was the speed times all the seconds that had passed. That is right until somebody changes the speed. After five minutes at noon, 60 times as fast meant 17:00 at once, and back at speed 0 it was noon again, while the clouds leapt by kilometres.
What has a rate that can change must be added up from frame to frame.

**Half a sky.** The first piece of the sky that is made also served as the answer to the question whether there is one. If the card had no memory left for the second piece, the next frame found the first, took the sky for complete, and drew with shaders that did not exist. What cannot be finished is now taken down
again, and made anew when there is memory.

## Try it yourself

**1. From one height to another.** With the sun at 60 degrees 66 % of the blue and 80 % of the orange light arrive. Its way through the air is then 1/sin 60° = 1.15 times as long as straight down. At 5 degrees it is 10.4 times as long. What arrives there? Work it out before you look at the numbers in the chapter.
(Each piece of the way takes the same share of what is left.)

**2. An evening without dust.** What will be missing in this evening sky if the air has no haze, `haze=0`? Name two things. Then make the same picture with 0.1, the usual, and with 0.5:

    vkplay --model assets/models/town/town.gltf --camera -14,30,46,-20,2 --size 640x360 --frames 60 \
        --set time_of_day=17.5 --set north=100 --set clouds=0 --set day_speed=0 --set exposure=0.8 \
        --set auto_exposure=1 --set exposure_strength=0.5 --set renderer=2 --set upscaler=3 --set quality=1 \
        --set haze=0 --screenshot x.png

### Answers

**1.** Straight down 0.66^(1/1.15) = 70 % of the blue gets through and 82 % of the orange. Ten times that way leaves 0.70¹⁰·⁴ = 2 % of the blue and 13 % of the orange. So orange is six times as strong as blue, and nothing but the way has changed.

**2.** The wide glow around the sun, and the pale colours: without haze the sun is a small dot in a blue sky that is yellow only close to the horizon. With 0.5 half of the sky glows orange. Molecules throw light to all sides, dust nearly straight on, so only dust makes a sunset large.

## Further reading

- Sébastien Hillaire, [A Scalable and Production Ready Sky and Atmosphere Rendering Technique](https://sebh.github.io/publications/egsr2020.pdf), 2020, with [code](https://github.com/sebh/UnrealEngineSkyAtmosphere) (MIT): the tables, and light that is scattered many times.
- Eric Bruneton, [Precomputed Atmospheric Scattering](https://ebruneton.github.io/precomputed_atmospheric_scattering/), 2017: the layout of the first table, and code that explains itself.
- Kentaro Suzuki, Kenichiro Yasutomi, [Realistic Real-time Sky Dome Rendering in Gran Turismo 7](https://www.polyphony.co.jp/publications/), GDC 2023: how much of a sky is haze, and that haze is not white.
- Simon Schneegans and others, [Physically Based Real-Time Rendering of Atmospheres using Mie Theory](https://diglib.eg.org/items/1fb6b85a-b3f8-4817-975f-f65634020f03/full), 2024: the grains our haze is made of.
- P. M. Janiczek, J. A. DeYoung, [Computer Programs for Sun and Moon Illuminance](https://archive.org/details/DTIC_ADA182110), US Naval Observatory, 1987: what we measure our days with.
- Lorenz Hübschle-Schneider, Peter Sanders, Parallel Weighted Random Sampling, 2019: the alias table made with two fingers.
