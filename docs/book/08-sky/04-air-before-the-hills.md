# Air before the hills

## Why

In a lane one sees 30 metres far, and there air is nothing. In open land one sees ten kilometres, and there it is half the picture. Far hills are pale and blue. The next range before them is less so, the wood in front of it is green. That is how an eye knows which is which: a landscape without
air looks like a model on a table.

{{figure: figures/08-hills.png}}

    scripts/dev.sh gpu build/linux-release/vkplay --model build/linux-release/land/land.gltf --camera 8,-11.7,-112,12,-4 --size 1920x1080
        --set time_of_day=15.5 --set day_of_year=170 --set day_speed=0 --set clouds=0.3 --set haze=0.15 --set exposure=1 --set auto_exposure=1
        --set renderer=2 --set upscaler=3 --set quality=1 --frames 60
    (above; and below it with --set air=0; both halves cut out)

## The idea

Two things happen to light on its way from a hill. **Some of it is lost**: thrown aside by molecules and by haze. **Other light is added**: sunlight that never saw the hill, thrown towards us by the same air. With each kilometre there is less of the hill and more of the air, until only air is left. And what does air look like that never
ends? That is the horizon. So a hill fades into exactly the colour of the sky behind it.

We have that air already. [The colour of the hour](01-the-colour-of-the-hour.md) comes from a walk along each ray through the air, in 32 steps. For a hill one would only have to end the walk where the hill stands. But that would be 32 steps for each pixel. Near the ground there is a shorter way.

**Over a few kilometres air is the same everywhere.** It gets thinner with height, by half every 5.5 kilometres (haze sooner, by half every 830 metres). For somebody in a valley who looks at a hill it is as good as even. The sun is as bright in all of it. Then all steps are alike, and the walk is one line:

    what arrives = hill · T + horizon · (1 - T)        with T = e^(-lost · distance)

## The details

**Lost.** At the usual haze a green light loses 7 % in a kilometre and 30 % in five; red 24 % in five, blue 38 %. The hill is not only paler but redder. What the air adds is bluer, and wins.

**Added.** `horizon` is no single colour: around the sun haze is far brighter than on the other side. So it has three parts. One is the same everywhere; one follows the molecules' phase function, one that of haze, and both of these are worked out in each pixel from the angle to the sun. The three are found once for each frame, on the processor, by dividing
the light that a kilometre of air scatters by the light that it loses.

{{code: src/base/air.cpp#air-near}}

**Three colours that are not those of a screen.** The air is calculated for three pure colours, and a matrix makes red, green and blue out of them: red, for one, is the red of the air less a quarter of its green. For what is *lost* the difference does not matter much. What is *added* goes through the matrix, or hills and sky would not meet in the same colour.

{{code: src/base/shaders/air_near.slang#air-before}}

**Under clouds.** The sun shines on the air only where there is a gap. We take the share of the sky that is open as the share of sunlight, and let three tenths of the rest come through the clouds, from everywhere. Single shafts of light it cannot show.

**In all three renderers.** The path tracer does it for every piece of a path, so a mirror shows pale hills as well. In real time only the way from the eye to what it sees counts. The others are short.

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

`day_sky` asks the shader the same questions as the C++ code, and they agree to 0.2 %. Mistakes: 540, air adds no light; 541, it does not care where the sun is.

**What it costs**: 0.01 ms. Where there is no hour of the day all pictures are the same bit for bit (`scripts/same-pictures.cmake`).

## What went wrong

**Stripes in the haze.** The first trial took the colour of the horizon from the picture of the sky, right behind the hill. There are clouds. Above each cloud a pale stripe stood on the hill, and it wandered with the wind. The mean over half the compass made it better, for 17 looks into the picture, and stripes were still
there for who knew. Light in the air before a hill has not come from behind that hill. It has to be worked out, not looked up.

**Half the light of clouds.** Light through clouds comes from above, from half of all directions. Its mean over *all* directions is F/2π. The first version had F/4π, as if there were a second, dark sky below that one had to count.

## Further reading

- Marcel Minnaert, *Light and Color in the Outdoors*: chapter 11 is about just this, with things to try on a walk
- Sébastien Hillaire, "A Scalable and Production Ready Sky and Atmosphere Rendering Technique", 2020: the same air, kept in a small volume in front of the camera; what one needs when flying through it
- Eric Bruneton and Fabrice Neyret, "Precomputed Atmospheric Scattering", 2008
