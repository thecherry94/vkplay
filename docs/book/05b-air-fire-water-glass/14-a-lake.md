# A lake

## Why

[The pool](10-water-one-looks-into.md) is a metre and a half wide. Its rings come from one stream, and one stands before it and looks down. A lake is another thing. One stands at its edge and looks *across*. The water begins at one's feet with stones in it, and it ends three kilometres
away as a bright line below the other shore. In between lies everything that water can look like.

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

## What went wrong

**Water that was too bright, but only far away.** Five facets are a sample, and so is their size. The first version divided the light of the five by the area *of the same five*. If few of them happen to be turned towards us, the area is small, and those few count too much. On average that does not cancel out. Close by nobody would notice. But at 2 degrees above the water, in a fresh wind, the lake was
7.6 % too bright, and our photographs had said that something was. How large all facets are together can be worked out exactly, and then the error is 0.3 %.

**A lake without an end.** In the evening the water in the west ran together with the sky into one bright area. That looked like the glare of a low sun, or like a missing roughness, and we were about to look for it in the shader. It was the land. Water has carved our valley, and it can only do so if it gets out somewhere: the valley is open to the west. Our sheet of water simply ended there, with nothing behind
it but sky. Real lakes in such valleys lie behind something, often a ridge that a glacier has left. Now ours does as well.

## Further reading

- Jerry Tessendorf, "Simulating Ocean Water" (2004): waves by Fourier transform.
- Charles Cox and Walter Munk, "Measurement of the Roughness of the Sea Surface from Photographs of the Sun's Glitter" (1954).
- Klaus Hasselmann and others, "Measurements of wind-wave growth and swell decay during the Joint North Sea Wave Project" (1973).
- Marc Olano and Dan Baker, "LEAN Mapping" (2010): slopes and their squares.
- Eric Bruneton, Fabrice Neyret and Nicolas Holzschuch, "Real-time Realistic Ocean Lighting using Seamless Transitions from Geometry to BRDF" (2010).
