# A lake

## Why

[The pool](10-water-one-looks-into.md) is a metre and a half wide. Its rings come from one stream, and one stands before it and looks down. A lake is another thing. One stands at its edge and looks *across*. The water begins at one's feet with stones in it, and it ends three kilometres
away as a bright line below the other shore. In between lies everything that water can look like.

{{figure: figures/05-lake.png}}

    scripts/dev.sh show lake, or without a window, once the land is made:
    vkplay --model assets/made/lake/land.gltf --camera -450,-42.2,-369,62,-4 --size 2560x1440
        --set time_of_day=19 --set day_of_year=170 --set day_speed=0 --set clouds=0.3 --set haze=0.2 --set cloud_shadows=1 --set wind=1
        --set exposure=1 --set auto_exposure=1 --set local_tone=0.4 --set renderer=2 --set upscaler=3 --set render_lines=540 --frames 60

## The idea

Take a photograph of a lake and ask of each part of the water: what am I looking at? There are only four answers.

- **The sky and the far shore**, mirrored. At a flat angle water mirrors nearly everything, at a steep one 2 %.
- **The ground**, close by, where one looks down steeply and it is shallow.
- **The water itself.** Light goes in, and a little of it is thrown back by the water and by what drifts in it, green-blue, since red is lost first.
- **The sun**, in thousands of flashes.

How much there is of each depends on how the surface stands towards us. And that is decided by waves, which the wind makes. So a lake is made of two questions. How do the waves lean? And what does one see in water that leans like that?

**Waves are slopes.** A light wind of 4 metres a second makes waves on a small lake that are 3 to 4 centimetres high and 70 centimetres long. Nobody sees 3 centimetres of height from 20 metres away. What one sees is that the water leans, by up to ten degrees, and so mirrors another piece of the sky. Our lake is a level sheet of two triangles for each of its
pieces. Its waves exist only as slopes. We have compared that with a real relief of waves, on paper: what is mirrored lies at most 3.6 degrees from where it should be.

**Far waves are a roughness.** At 20 metres a pixel covers more than a whole wave. There is no single slope in it any more, but thousands of them. What is left of the waves is *how much their slopes differ*. A smooth lake mirrors the hill as a picture, one with wind as a smear, just as polished and brushed metal do.

## The details

**Which waves there are in which wind** people have measured, from towers in the North Sea and from photographs of the sun's glitter. Two of these measurements are enough for us. JONSWAP (1973) says how high waves of each length get when wind has blown over so many metres of water. Cox and Munk (1954) say how much all slopes together vary: `0.003 + 0.00512 · wind speed`. The first one
is trusted down to waves of 5 cm, and all shorter ones share what is then still missing from the second.

{{code: src/base/wind_waves.h#spectrum}}

**A map of slopes.** All of these waves are added up in every frame, 65,000 of them for each of two square maps: one is 11 metres wide, for the waves one sees, one 1.3 metres, for the ripples on them. Each wave runs at the speed that its length has. A Fourier transform adds them up in 16 steps instead of 65,000 (Tessendorf, 2004). The maps repeat, and
since 11 is no multiple of 1.3, both together do so only after 143 metres. Over them drifts a **breeze**: patches where the water is nearly calm, and others where it is ruffled. One knows them from every lake, and they hide the rest of the repetition.

**The map knows what a pixel has lost.** Beside each slope stands its square. Both are averaged on the way to the coarser levels of the map. So a single read tells two things: how the water leans on the whole, and, as the mean of the squares less the square of the mean, how much the slopes in it differ. Close by the second is nothing and far away it is everything, and between the two
there is no border that one could see (Olano and Baker, "LEAN Mapping", 2010).

{{code: src/base/shaders/lake.slang#waves-seen}}

**Five facets for thousands.** Now we know how the slopes in a pixel are spread. Five of them are picked, evenly from all, and each is a small mirror. What does it throw here, and how much of it? The five are not equally large, though. From the shore one sees a wave's near side and hardly its back, so each counts as much as it is turned towards us. That is
why far water is darker than the formula for one flat mirror says: at 2 degrees above the water it would mirror 0.8 of the light, and with waves it is 0.45.

{{code: src/base/shaders/lake.slang#facets}}

**The other shore without rays.** A ray that leaves the water at a flat angle flies for kilometres before it meets a hill, and five of them for each pixel would cost more than all the rest. So once in a while we look around from the lake, 360 degrees, and write down the light of the land and how far away it is: 1024 x 128 texels, a few columns in each frame, all of it anew in half a second.
The distance is what makes it right for other places than the one it was taken from. Only what stands within 120 metres is looked for by a ray, one for each pixel.

{{code: src/base/shaders/lake.slang#far-shore}}

**The sun** is half a degree wide, so of all facets only those that lie right to within a quarter of a degree show it. How many are that? The spread of the slopes says so, as a formula. Close by, though, "how many" is a number like 0.3. Then in most pixels there is none and in some there is one, and that is what glitter is: not a brightness but a chance. One such flash
stands for about 29 square centimetres of water. So the formula gives the mean, and chance decides how many flashes there really are.

{{code: src/base/shaders/lake_after.slang#flashes}}

**What the network is not shown.** Ray Reconstruction makes a calm picture out of a noisy one by remembering earlier ones. Whatever is new in each frame it takes for noise. It cannot know that glitter is meant. So it gets a calmer lake, without the finest waves, and those and the sun are laid over the finished picture, at its full size, where nothing smears them any more. (Rings of rain
[are drawn like that](04-rain.md) for the same reason.)

{{code: src/base/shaders/lake_after.slang#lay-waves}}

That pass works at the full size of the screen, so in it every read counts. It does not take five facets but **one look**: at the middle of what they throw back, into a small picture of the surroundings that is blurred by as much as they differ. At a flat angle that blur is tall and narrow. A slope along the view tilts what is mirrored by twice its angle, one across hardly does. That is
why every lamp and every bright cloud stands on a lake as a long streak. And two pixels side by side share the work. From the shore a wave is a slat, one pixel high and three to nine wide: each row counts, but not each column.

{{code: src/base/shaders/lake.slang#glance}}

**Waves that arrive.** In shallow water a wave is as fast as the square root of gravity times depth. On an even slope it follows that the way to the edge takes `2 · sqrt(depth / gravity) / slope` seconds. So one need not follow any wave. Whoever knows how deep the water is knows how many seconds a crest still has to go, and crests that will arrive together stand where it is equally deep. They
turn towards the shore by themselves, bend round into each bay, and get shorter, higher and steeper on the way. All it takes is a map of the depth.

{{code: src/base/shaders/water.slang#surf}}

**The edge.** What lies in the water is wet, and so is a strip above it, as far as the small waves run up: about 5 cm in height, which is most of a metre on a flat bank. Wet stones are darker, for two reasons. Half of the light that comes up through a film of water is sent down again and has to pass the stone a second time. And water fills the pores, where otherwise light is thrown back
before it has met any colour. That is why pebbles are so much more beautiful in the water than on the shelf at home.

{{code: src/base/shaders/shore.slang#wet-stone}}

## In our code

| What | Where |
|---|---|
| Waves from wind, and their maps | {{file: src/base/wind_waves.h}} |
| What a pixel of the lake shows | {{file: src/base/shaders/lake.slang}} |
| The pass that lights it, and the panorama | {{file: src/base/shaders/lake_paths.slang}} |
| Fine waves and glitter over the finished picture | {{file: src/base/shaders/lake_after.slang}} |
| When each of them runs | {{code: src/base/lake.cpp#lake-light}} |

## Checking it

**The waves** (`wind_waves_on_cpu`). At 2, 4 and 8 metres a second the slopes vary by 0.0135, 0.0239 and 0.0440; Cox and Munk's formula says 0.0132, 0.0235 and 0.0440. A wave of 1.10 m runs at 1.31 metres a second, one of 0.55 m at 0.93, as gravity wants. `gpu_wind_waves` compares the shader with the processor.

**The light** (`lake_on_cpu`). Five facets are held against a hundred thousand, at five heights above the water and in three winds: they are at most 0.7 % off. And the sun must not bring more light than there is. Suns everywhere, one beside the other, are an even sky. So their images in the water, all added up, must be as bright as the share of light that the water throws back: 0.1249 against
0.1250, and so on for six cases.

**The small pond** (`lake_gpu_*`). Its water, added up over many frames, has the light of the path tracer to 1.7 % on the whole. 1003, stones that stay dry in the water, makes that 26 %. Towards the sun 1 % is missing, and 6.6 % if there is no glitter (1005).

**What it costs**, on an RTX 3080, 540 lines rendered, 58 % of the picture water, against the same view of the same valley without it:

| | 1920x1080 | 2560x1440 |
|---|---|---|
| the waves of this moment | 0.03 ms | 0.03 ms |
| the light of the water, and the panorama | 0.23 | 0.23 |
| fine waves and glitter, at full size | 0.11 | 0.19 |
| everything else: this ground needs no paths now, and the clouds are made beside the water | -0.56 | -0.57 |
| **the whole frame** | **-0.19** | **-0.13** |

So from the shore water is cheaper than land. From the slope behind it, with less of it in the picture, it costs 0.11 ms. The first trial cost 2.4 ms. Whoever looks away starts none of these passes, and scenes without a lake keep every bit.

## What went wrong

**Water that was too bright, but only far away.** Five facets are a sample, and so is their size. The first version divided the light of the five by the area *of the same five*. If few of them happen to be turned towards us, the area is small, and those few count too much. On average that does not cancel out. Close by nobody would notice. But at 2 degrees above the water, in a fresh wind, the lake was
7.6 % too bright, and our photographs had said that something was. How large all facets are together can be worked out exactly, and then the error is 0.3 %.

**A lake without an end.** In the evening the water in the west ran together with the sky into one bright area. That looked like the glare of a low sun, or like a missing roughness, and we were about to look for it in the shader. It was the land. Water has carved our valley, and it can only do so if it gets out somewhere: the valley is open to the west. Our sheet of water simply ended there, with nothing behind
it but sky. Real lakes in such valleys lie behind something, often a ridge that a glacier has left. Now ours does as well.

**Stripes from five sharp pictures.** The pass for the fine waves took the same five facets in every pixel, since there chance would be noise that nobody cleans up. So it showed the far shore five times over, each time sharp, and at the borders of the breeze hard outlines of hills lay on the water. The sum of many frames without this pass had none of it, and that is how the culprit was
found: compare with each part left out. One blurred look cannot show an outline, and it is cheaper as well.

**A look that was too bright.** The first version of that one look was up to 14 % off. It looked where the middle of the facets looks. But facets at a flat angle throw back most of the light, so one has to look where the light is. With that repaired it was too bright nearly everywhere: the small picture is finest at the horizon, and what is even in the picture is not even in the sky. The horizon counted too
often. Now it is at most 4.2 % off, in all fifteen cases of the test.

**A dark line along the water.** Every edge had one, and every stone that nearly reached the surface wore a dark ring. We worked out for each dark pixel how deep the water is there: 0 to 5 millimetres. The rays from the ground to the sun began 5 millimetres below the surface. That had been right for the pool, which has walls. A lake has a shore, and there 5 millimetres down one is in the gravel.

**A sky that was only its zenith.** What lies under water is lit by the whole sky, and we had taken its light from straight above for all of it. On a clear day the sky is darkest there. In the big scene nobody saw it. The first test with a small pond did: its water was 15 to 22 % darker than that of the path tracer, and most of all in blue. Colour is a good witness. If all three colours are off by the same, look for a
factor; if blue is off the most, look at the sky. Now 64 directions are added up, once in a frame for the whole lake.

**Waves that were too tame.** Beside the truth our lake looked a little like oil. How strong are its waves, as a number? In the truth one cannot just measure the contrast from row to row, since its grain counts as well. So we made the same moment twice, with other random numbers. What both pictures have in common is waves, and what they have not is grain. Between 25 and 45 metres the truth has 0.11, and we had 0.03. Two
guesses followed. The network sees calm waves, perhaps it smooths them away: a trial with much calmer water changed nothing. The filter of the texture is too soft: with half the footprint it was 0.06, and nearer to the truth at every distance. It is still too tame, but it is water.

**Light below zero.** Where a ray had found something close, its light was put in place of what that facet would have seen without it: the mean of five facets, less one, plus the new one. On average that is right. In a single pixel it can be less than nothing, and in 821 of 57,600 it was. A picture with exposure and tone mapping hides that, since black is black. Only the test that compares light itself complained.

**Two metres that were 27 centimetres.** The maps of the depth were loaded like all pictures, as colours, and colours are stored bent. Nothing looked wrong. The water only paid for rays to a ground that nobody could see.

## Further reading

- Jerry Tessendorf, "Simulating Ocean Water" (2004): waves by Fourier transform.
- Charles Cox and Walter Munk, "Measurement of the Roughness of the Sea Surface from Photographs of the Sun's Glitter" (1954).
- Klaus Hasselmann and others, "Measurements of wind-wave growth and swell decay during the Joint North Sea Wave Project" (1973).
- Marc Olano and Dan Baker, "LEAN Mapping" (2010): slopes and their squares.
- Eric Bruneton, Fabrice Neyret and Nicolas Holzschuch, "Real-time Realistic Ocean Lighting using Seamless Transitions from Geometry to BRDF" (2010).
