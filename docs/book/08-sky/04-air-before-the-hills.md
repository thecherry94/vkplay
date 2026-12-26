# Air before the hills

## Why

In a lane one sees 30 metres far, and there air is nothing. In open land one sees ten kilometres, and there it is half the picture. Far hills are pale and blue. The next range before them is less so, the wood in front of it is green. That is how an eye knows which is which: a landscape without
air looks like a model on a table.

{{figure: figures/08-hills.png}}

    vkplay --model assets/made/land/land.gltf --camera 8,-11.7,-112,12,-4 --size 1920x1080
        --set time_of_day=15.5 --set day_of_year=170 --set day_speed=0 --set clouds=0.3 --set haze=0.2 --set cloud_shadows=1 --set exposure=1 --set auto_exposure=1
        --set renderer=2 --set upscaler=3 --set quality=1 --frames 60
    (above; and below it with --set air=0; both cut out)

## The idea

Two things happen to light on its way from a hill. **Some of it is lost**: thrown aside by molecules and by haze. **Other light is added**: sunlight that never saw the hill, thrown towards us by the same air. With each kilometre there is less of the hill and more of the air, until only air is left. And what does air look like that never
ends? That is the horizon. So a hill fades into exactly the colour of the sky behind it.

We have that air already. [The colour of the hour](01-the-colour-of-the-hour.md) comes from a walk along each ray through the air, in 32 steps. For a hill one would only have to end the walk where the hill stands. But that would be 32 steps for each pixel. Near the ground there is a shorter way.

**Over a few kilometres air is the same everywhere.** It gets thinner with height, by half every 5.5 kilometres (haze sooner, by half every 830 metres). For somebody in a valley who looks at a hill it is as good as even. The sun is as bright in all of it. Then all steps are alike, and the walk is one line:

    what arrives = hill · T + horizon · (1 - T)        with T = e^(-lost · distance)

## The details

**Lost.** At the usual haze (`haze=0.1`) a green light loses 7 % in a kilometre and 30 % in five; red 24 % in five, blue 38 %. The hill is not only paler but redder. What the air adds is bluer, and wins.

**Added.** `horizon` is no single colour: around the sun haze is far brighter than on the other side. So it has three parts. One is the same everywhere; one follows the [phase function](../05b-air-fire-water-glass/02-light-in-the-air.md#the-details) of the molecules, one that of haze, and both of these are worked out in each pixel from the angle to the sun. The three are found once for each frame, on the processor, by dividing
the light that a kilometre of air scatters by the light that it loses.

{{code: src/base/air.cpp#air-near}}

**Three colours that are not those of a screen.** The air is calculated for three pure colours, and a matrix makes red, green and blue out of them: red, for one, is the red of the air less a quarter of its green. For what is lost, the difference does not matter much. What is added goes through the matrix, or hills and sky would not meet in the same colour.

{{code: src/base/shaders/air_near.slang#air-before}}

**In the shade.** The sun does not shine on all air. The ten metres before a house wall lie in the shade of houses. To know for sure one would have to send a ray from the middle of the air to the sun, for each pixel. We guess: of a way of length *d* the share d² / (d + 150 m)² lies in the sun. That is 0.4 % of ten
metres in a lane, 44 % of 300 metres over roofs, 94 % of five kilometres.

**Under clouds** there is less light for the air to throw about. How much less is one number for the whole sky: the share that is open, and three tenths of the rest, which come through the clouds. The [sky above the land](02-where-the-land-ends.md) is made with the same number, and that is what matters: the hill and the sky right
above it are seen through the same air. Single shafts of light it cannot show.

**In all three renderers.** The path tracer does it for every piece of a path. In real time two pieces count: the way from the eye to what it sees, and the next one, from there to the first thing that the path meets. If a lake lies between us and the hills, that second piece is as long as the first. All later ones are short.

**Always, if there is an hour.** Every scene with `time_of_day` has it; `--set air=0` leaves it out. In a court it changes nothing that one could see: across 20 metres 0.1 % is lost. `haze` is the same number that makes the sky pale.

## In our code

| What | Where |
|---|---|
| Finding the three parts | {{code: src/base/air.cpp#air-near}} |
| In every pixel | {{code: src/base/shaders/air_near.slang#air-before}} |

## Checking it

`air` holds the one line against the walk through the air, ended where a hill stands, for five heights of the sun, four distances up to 6 km and four directions:

| haze | light added, at most off by | share left, at most off by |
|---|---|---|
| 0.05 | 12.9 % | 0.007 |
| 0.10 | 9.0 % | 0.010 |
| 0.30 | 13.5 % | 0.015 |

The worst of it is a sun half a degree high. And air without end is as bright as the sky's own horizon within 3 % with the sun at 60 degrees, 4 at 30 and 8 at 8.

`day_sky` asks the shader the same questions as the C++ code, and they agree to 0.2 %. `far.gltf` is a dark wall 1.5 km away, with black water and polished metal before it. In both it has to be as pale as beside them, times what water or metal mirrors (`air_gpu_far_*`). Mistakes: 683, see below; 1000, no air on the way from a mirror to what it shows; 540, air adds no light; 541, it does not care where the sun is; 543, it is lit in every shade.

**What it costs**: 0.01 ms. Where there is no hour of the day all pictures are the same bit for bit (`scripts/same-pictures.cmake`).

## What went wrong

**Stripes in the haze.** The first trial took the colour of the horizon from the picture of the sky, right behind the hill. There are clouds. Above each cloud a pale stripe stood on the hill, and it wandered with the wind. The mean over half the compass made it better, for 17 looks into the picture, and stripes were still
there for who knew. Light in the air before a hill has not come from behind that hill. It has to be worked out, not looked up.

**The sun through the wall.** To be sure that nothing had changed in scenes without a far view, we made pictures of three of them with and without air. The court was the same, the town a little paler in the distance. In the lane at dusk a yellow star shone above the bar. It looked like a lamp in fog, and fog in this lane is known to flare up now and then (that had [a cause as well](../07-large-worlds/02-opening-quickly.md)). It would have been easy to leave it at that. But
twice the same picture had the same star, and without fog it was still there. The sun was setting exactly behind that house. Two degrees from the sun haze is 400 times as bright as at a right angle to it, so that even ten metres of it are a lamp, if one believes that the sun shines on them.

**Half the light of clouds.** Light through clouds comes from above, from half of all directions. Its mean over *all* directions is F/2π. The first version had F/4π, as if there were a second, dark sky below that one had to count.

**Hills whiter than the sky.** That was more thought than it was worth. With half a sky of clouds nobody saw anything. Under a closed cover in thick haze the hills shone like snow before a grey sky, which no hill does, and a stranger saw it at once. The air before the hills had its own idea of light under clouds, evenly from
all sides. The sky behind them had another: as on a clear day, only less of it. Each was a fair guess. But away from the sun the first is brighter than the second, by up to 29 %, and towards the sun it was a quarter as bright. Two guesses for one thing do not meet. Now both take the same. `day_sky_on_cpu` puts a hill without end before the sky, all around and under four covers from
open to closed: it has 0.83 to 0.99 of the light of the sky one degree above it, under every cover the same. Mistake 683, air that knows nothing of the clouds, makes that 2.6 to 3.1.

{{figure: figures/08-grey-hills.png}}

    vkplay --model assets/made/land/land.gltf --camera -2.35,7.30,44.75,-22.3,1.1 --size 1920x1080 --set time_of_day=15.5 --set day_of_year=170 --set day_speed=0
        --set clouds=1 --set haze=0.5 --set cloud_shadows=1 --set wind=1 --set exposure=1 --set auto_exposure=1 --set local_tone=0.5 --set tone_by_sun=0
        --set renderer=2 --set upscaler=3 --set quality=3 --set bloom=0.05 --frames 90
    (a strip of the picture; above, as it was before. --set break=683 overdoes that)

## Try it yourself

**1. Two halves.** Air takes light away and adds light. With `break=540` it only takes away, with `air=0` it does neither. In which of the two will the hills be darkest? Look at the first, then at the second, with `--set air=0` in place of `--set break=540`. The [land](../07-large-worlds/04-open-land.md) has to be made first, which takes half a minute:

    make_land fresh assets/made/land
    vkplay --model assets/made/land/land.gltf --camera 8,-11.7,-112,12,-4 --size 640x360 --frames 60 \
        --set time_of_day=15.5 --set day_of_year=170 --set day_speed=0 --set clouds=0.3 --set haze=0.2 \
        --set exposure=1 --set auto_exposure=1 --set renderer=2 --set upscaler=3 --set quality=1 \
        --set break=540 --screenshot x.png

**2. How far does one see?** At the usual haze a green light loses 7 % in a kilometre. At what distance is a hill half air? And where is no more than 5 % of it left, the limit up to which weather reports say that one can see?

### Answers

**1.** With mistake 540: the hills are of a deep green, little more than half as bright as without any air, and not at all blue. So what makes hills pale is not that light is lost, but that other light is added.

**2.** ln 2 / 0.0726 = 9.6 km, and 41 km for 5 %. That is a clear day. [Fog](../05b-air-fire-water-glass/02-light-in-the-air.md) is what they call it when the same calculation gives less than one kilometre.

**Hills that were pale, but not in the lake.** For a while this chapter said that in real time only the way from the eye counts, since "the others are short". They were, in a meadow. Then we tried a lake with hills behind it, and the hills in the water were darker than the hills. That is a fault one takes for a property of water. The wall of the
test makes it a number: seen directly it is 126.5 bright in green, polished metal showed it at 39.0, a third. With air on that way it is 125.9. In water, 1.3 degrees below the horizon, Fresnel's formula lets 0.87 of it return, and 0.87 of it is what one sees.

## Further reading

- Marcel Minnaert, *Light and Color in the Outdoors*: chapter 11 is about just this, with things to try on a walk
- Sébastien Hillaire, "A Scalable and Production Ready Sky and Atmosphere Rendering Technique", 2020: the same air, kept in a small volume in front of the camera; what one needs when flying through it
- Eric Bruneton and Fabrice Neyret, "Precomputed Atmospheric Scattering", 2008
