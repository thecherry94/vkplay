# Used things

## Why

By day a stranger sees at once that something is wrong with our town. The light is right, the shadows are, the puddles are. But the
house is ochre from its foot to its roof, the door is green in every corner, and the vending machine has left the factory this morning.
Nobody ever leaned a bicycle against that wall.

{{figure: figures/05-used-front.png}}

    vkplay --model assets/models/town/town.gltf --camera 36.2,2,-56.5,-75,16 --size 1920x1080 --frames 90
        --set renderer=2 --set upscaler=3 --set quality=3 --set local_tone=0.5 --set tone_by_sun=0 --set bloom=0.05
        --set time_of_day=11 --set day_of_year=170 --set day_speed=0 --set clouds=0.3 --set auto_exposure=1 --set exposure=1
    left: --set age=0

## The idea

Three things happen to whatever stands outside for thirty years. The weather takes its colour. Dirt settles on it, everywhere a
little, and much where water carries it or splashes it up. And where the paint is off, iron rusts.

One could paint all that into every picture. But then each crate has the same stain, the pictures get ten times as large, and no picture
knows how high the pavement is before this one house. So it is a matter of the renderer, like [wetness](05-wet.md): a function between
reading a material and lighting it. A material only says how old it is.

What the function has to know about the place is found out once, when the scene is loaded: where the ground is, and what hangs above.

## The details

**New paint is as pure as ours.** The first guess was that our colours were wrong. They are not. Take as *purity* one minus the smallest of
the three channels over the largest. The red patch of a colour chart, measured, has 0.91, the yellow one 0.98; our red plastic has 0.96.
What is missing is not in the paint but on it.

**What the weather takes.** The binder of old paint crumbles, and its pigment lies bare as a white powder: *chalk*. A film of it over a
tenth of a red wall is enough to bring its purity from 0.96 down to 0.87. Wood goes grey by itself. So we take a share of the colour away, after its picture has been read,
since in wood and brick the colour is in the picture. In five photographs of such streets that we looked at, the large faces are grey, cream and beige, but vending machines, awnings
and scooters are as bright as ever. So cedar and sheet iron lose 45 % of their colour, plaster 30, and what a factory has painted 10.

**No two houses are of the same year.** Each thing takes a number from the place where it stands. It is 0.70 to 1.20 times as old as its material says, and its
colour 0.55 to 1.45 times as pale. Without that all plaster in the street turns the same grey, and one has traded one kind of new for another.

**Dirt.** It is a dark brown layer that hides a share of what is below it. Everywhere there is a thin film, thicker in patches: noise of several sizes, added up. It belongs to
the thing and not to the world, so a crate that moves takes it along (the *home* of the chapter on [wet things](05-wet.md)). Enamel holds less of it than plaster does.

**The foot.** Rain splashes earth up, shoes and brooms do the rest: up to 34 cm on plaster, 14 on enamel, with a ragged edge. That needs one number: how high
is this point above the ground? It is harder than it sounds.

{{diagram: diagrams/worn-foot.svg}}

The lower end of the house is no answer: its walls reach down below the pavement. Nor is height 0: there is a kerb, there are steps, and a crate may stand on a
balcony. The map of the [rain](04-rain.md) knows how high things are, but only the highest, and that is the awning. So each thing asks for itself. It has a box around it, seen from above, and along the four
sides of the box, every 25 cm, it looks straight down and writes down where the ground is. A wall that looks to the street asks the list of the side that looks to the street. Between two places it goes on straight, as on a
slope; if they are more than 5 cm apart, there is a step, and the closer one counts. A crate on top of another one finds only that other one, which is no ground, and so it has no foot at all. Nor has a sign on a wall.

Looking down from 46 000 places through a million triangles sounds like work for rays. It is not. The places are sorted into squares, and each triangle that faces upwards goes once
through the few places above it. Nothing has to be built first.

**Below a sill.** Glass takes no water in. All rain that hits a window runs down, over the sill, and with it the dust of months; most of it at the two ends, where the sill stops. Engineers call the result a moustache.
Coolers do the same, with rust from their brackets. A mesh says where it does that: the middle of an edge, half its width, how far down. It says so once, and every window of this kind in the town leaves its streaks. The strength and the length come from
the place again: one sill in four leaves hardly any.

A streak is made of threads, two sizes of them, each with a length of its own. When a thread gets thinner than a pixel, it fades into the mean of all threads; else it would flicker while one walks by. The same holds for the patches of the film.

But which of 4 000 marks concern a pixel? Around them lies a grid of cells, a good metre wide. Each cell has a list of the marks that reach into it, at most eight; if there are more, the smallest are left out, and the log says how many. A pixel looks into one cell.

**Rust.** It is only where water stays: along the lower edge of a sheet, at the foot of a door, around hinges and brackets. In the first trial it was also in the middle of the door, a speck here, a speck there. That looked like a mistake in the
picture, and it was one: paint does not come off where nothing happens.

**After a bounce.** There nobody sees patches or streaks. What counts there is how bright the wall is, and of which colour. So a path that has bounced takes the mean of everything, and for that it reads a single number of the thing it has hit. Nothing
of it is carried along to the next ray, which is what [costs](../05-real-time/03-faster-paths.md) in such a shader.

**Then it rains.** Age comes first, wetness second. So the dirt gets wet as well, and a dirty foot turns nearly black, as it does.

**What we left out.** Each part was switched off by itself, and we counted how many pixels then change by more than one can just notice (2.3 in the CIELAB space):

| | machines, 2.7 m away | house front, 5 m | crates, 2 m | street |
|---|---|---|---|---|
| chalk | 35 % | 24 % | 12 % | 23 % |
| film of dirt | 16 % | 4 % | 5 % | 7 % |
| foot | 10 % | 0.9 % | 8 % | 2.8 % |
| streaks | 0 | 2.2 % | 0 | 2.7 % |
| dust on top of things | 0.1 % | 0.3 % | 1.7 % | 0.3 % |
| dirt in grooves | 0 | 0 | 1.2 % | 0 |
| a tone of its own for each thing | 0.2 % | 0.1 % | 0 | 0.1 % |
| chipped edges | 0.4 % | 0 | 0.7 % | 0.1 % |

That was the trial, by day under a grey sky. The first four were built, the last four were not. Chipped edges would even have been free: how strongly a triangle's normals spread tells whether it is an edge. But light flecks on the rim of a crate looked like
holes in the picture, not like wear.

## In our code

What there is to know of a thing, and how it is found:

{{code: src/base/ages.h#thing}}

{{code: src/base/ages.cpp#foot-looks}}

{{code: src/base/ages.cpp#look-down}}

{{code: src/base/ages.cpp#ages}}

The marks, and the grid around them:

{{code: src/base/ages.cpp#marks}}

{{code: src/base/ages.cpp#grid}}

What the shader makes of it, from the ground to the finished surface:

{{code: src/base/shaders/aged.slang#ground}}

{{code: src/base/shaders/aged.slang#runs}}

{{code: src/base/shaders/aged.slang#rough}}

{{code: src/base/shaders/aged.slang#aged}}

{{code: src/base/shaders/aged.slang#aged-on-average}}

In the glTF file a material says `"extras": {"age": 0.85, "pale": 0.3, "rust": 0}` and a mesh `"extras": {"marks": [...]}`, six numbers for each mark. `tools/model_file.h` writes them (`years`,
`leaves_streaks`). `--set age=0` to `1` takes all of it back or gives it.

## Checking it

{{figure: figures/05-used-door.png}}

    vkplay --model assets/models/town/town.gltf --camera 25.6,1.2,-24.5,90,-22 --size 1280x720 --frames 60
        --set renderer=2 --set upscaler=3 --set quality=1 --set time_of_day=15 --set day_of_year=170 --set day_speed=0
        --set auto_exposure=1 --set exposure=1
    left: --set age=0

`ages_on_cpu` builds a street of boxes and asks the shader for single places:

| What | Result |
|------|--------|
| the ground along a foot: on a pavement, across a kerb, along steps, under an awning, on a balcony, askew; against a slow search through all triangles | right at all of 5 628 places |
| a crate on top of another, a cooler on a wall, what moves | no foot |
| marks found through the grid, against all marks one after the other, at 60 000 places | the same |
| a wall just below a sill, and further down | 0.88 of the brightness |
| plaster from afar, and after a bounce, against close by | 0.25 % more light, both |
| enamel, likewise | 0.02 % less |
| rust on the lowest 6 cm of a door, and in its middle | on 27 %, and on nothing |
| the palest of twelve houses against the least pale | 2.2 times as pale |
| a crate in two poses, one of them mirrored | the same dirt, to 0.00001 |

A second scene, `worn.gltf`, has a wall that goes down over a kerb, a sill, a door and two crates. There the reference path tracer, its [fast version](../05-real-time/03-faster-paths.md) and the real-time paths have to show the same: the
mean light of the real-time paths is off by 0.4 % on the processor and by 0.7 % on the card. Scenes without age give the same pictures as before, bit for bit, in all twenty runs of `same-frames.cmake`.

What of a real scene stands on which ground tells `test_ages look <file>`, a line for each kind of thing. It is worth reading: see below.

**Is it calm?** Threads on a wall are what flickers first when one walks by. So somebody walks past a row of house fronts, four metres away, once with everything used and once with everything new, and each film is held against its own reference, picture by
picture, for a second (Ray Reconstruction, a quarter of the pixels, 1280×720, RTX 3080):

| | error | flicker | swim | seen by an eye |
|---|---|---|---|---|
| all new | 2.57 | 2.92 | 0.52 | 5.28 |
| used | 2.44 | 2.80 | 0.50 | 5.18 |

    python tools/films/films.py truth --clip front
    python tools/films/films.py film now --clip front -- renderer=2 upscaler=3 quality=3
    python tools/films/films.py judge now --clip front

A used wall is no less calm than a new one.

**What it costs.** A walk of 20 seconds down the long street of the town, with everybody in it, by night and in the rain, 1920×1080 from a quarter of the pixels, RTX 3080, median of four rounds in turns, in ms:

| | G-buffer | paths | whole frame |
|---|---|---|---|
| before | 0.261 | 2.162 | 6.316 |
| with used things | 0.316 | 2.199 | 6.394 |

So 0.10 ms of the frame, of which a little more than half is looking closely at what the camera sees. Within a round the difference was between 0.04 and 0.25. In the trial, where a pixel searched up to 256 marks one after the other, the G-buffer alone took 0.8 ms longer than without them.
The path shader remembers as many bytes across a ray as before, 500 and 536.

To load: 955 things in the town stand on the ground, which is found at 46 000 places, and 4 138 marks go into the grid. That takes the processor (12 threads) 22 ms at best, and it runs beside work that takes longer. Of the 1.6 seconds until the first picture 8 ms are due to it.

    python tools/measure/passes.py before=<folder> now=<folder> --view people --quality 3
    python tools/measure/opening.py before=<folder> now=<folder> --scene town

**Mistakes made on purpose**, each caught:

| `break=` | Mistake | How it shows |
|---|---|---|
| 720 | the foot is where the box around a thing ends | up to 60 cm off |
| 721 | things that move have a foot, too | they would lose their dirt when they leave |
| 722 | a mark is only in the cell where it begins | 13 % of the places below sills differ |
| 723 | all houses are of the same year | the palest is as pale as the others |
| 724 | dirt stays behind when a thing moves | colours 0.035 apart |
| 725 | patterns finer than a pixel are drawn all the same | from afar 3.4 % of grain, instead of none |
| 726 | chalk lies on enamel as on plaster | red turns pink: a third more green in it |
| 727 | streaks run on walls that look another way | 0.88 of the brightness where it should be 1 |
| 728 | what light meets after a bounce is as new | 9 % too much light from such a wall, 0.37 % in the picture of the small scene |
| 729 | the ground is at height 0 everywhere | a wall that stands a metre up has no foot |
| 730 | rust is anywhere | on 40 % of the middle of a door |

## What went wrong

**Pink machines.** The first trial put chalk on everything, and turned the street into pastels: a pink vending machine, crates like sweets. Chalk is what is left of paint when its binder is gone, on walls and on wood. Enamel does not
crumble. It gets duller and a little darker, and that is what it does now. The photographs had said so all along, since nothing in them is as red as the machines.

**A colour that would not fade.** To calm the colours we first changed the numbers that stand beside the pictures of the materials. The plaster got paler. The cedar, the most orange wall of the street, did not change at all: its number is
white, and the orange is in the picture. So a share of the colour goes after the picture has been read.

**Fifty-nine balconies that stood.** The street of boxes in the test was right at the first attempt, at every place. Then the program printed what in the town stands on what, and 59 of 152 balconies stood on the ground, 4 m above the street. Behind them runs a ledge
along the wall, close enough to be found. So did 71 windows, some crates stood on the cardboard box next to them, and a drainpipe on both. Now a low thing cannot reach far below its ground, a slim one cannot stand on two heights at once,
and a side counts only if there is ground along half of it. The two cases that were worst are in the test now.

**Rust like a leopard.** Rust was where a noise was higher than a limit, and the limit was lower at the foot of a door. That gave islands with sharp edges, all of the same size. Real rust eats its way in from the edge. Now the limit falls towards the edge
until nearly nothing of the paint is left there.

**Cracks like a thick pen.** The cracks in the plaster are the places where a slow noise is zero. They were as wide as the noise was flat: thin on its slopes, blots in its valleys. Dividing by how steep it is gives the distance to the line, and with that a crack can be
one or two millimetres wide everywhere. They also ended nowhere; now most of the wall has none.

**An address is a number, too.** The reference asked whether the address of the ages was zero. For that the compiler wanted whole numbers of 64 bits, which we have not switched on; validation said so at the first run. Now the shader asks whether there is to be any age at all, a plain number that
was there already.

**A mistake that nobody saw.** Mistake 728 was meant to change the small scene, and it did by 0.15 %, which the test let pass. The yard was open, and most light came straight from the sky. It got a side wall and a roof, and now the light below it has met one of the walls before.

**Limits that were too close.** Mistake 726 changed the light of the small scene by more than 0.4 %, which was the limit. Then the rust at the foot of the door grew, less enamel was left for chalk to lie on, it was 0.31 %, and the test said that nothing was wrong. Now each mistake has to miss
the limits that the fast path tracer must keep: an error of 0.5, where 726 has 1.4 and the fast one 0.003. And a test of something else gave way: how late is a shadow that glides over the front of the bar ([Shadows on time](../06-moving-worlds/03-shadows-on-time.md))? The wall there is darker now, so the shadow changes it by 0.96 steps
of 255 instead of 1.11, and three films were too noisy to find mistake 220. With eight they do.

## Try it yourself

**1. Who has lost his foot?** Run this and look at where things meet the pavement. The wall is wrong and the machines are right. Why only the wall?

    vkplay --model assets/models/town/town.gltf --camera 26.6,1.55,-24.6,90,-15 \
        --size 640x360 --frames 30 --set renderer=2 --set upscaler=3 --set quality=1 \
        --set time_of_day=15 --set auto_exposure=1 --set exposure=1.5 \
        --set break=720 --screenshot x.png

**2. How old is this red?** Fresh red plastic returns 0.50, 0.03 and 0.022 of the red, green and blue light. Chalk returns 0.52, 0.50 and 0.46. Which purity is left when chalk hides a tenth of the plastic, and which when it hides a fifth? And
why does the red channel hardly change?

### Answers

**1.** Mistake 720 takes the lower end of the box around a thing for its ground. A machine stands on the pavement with its lower end, so for it that is right. The house reaches 26 cm further down than the pavement in front of it, and so does its dirt: all of
the foot is below ground, where nobody sees it.

**2.** 0.87 and 0.78, from 0.96. A tenth of chalk makes 0.502, 0.077 and 0.066 of it. Red and chalk return almost the same red light, so there it does not matter what lies on top. All that fades is the *absence* of green and blue, and that is why faded red is pink and not grey.

## Further reading

- Julie Dorsey, Hans Køhling Pedersen and Pat Hanrahan, *Flow and Changes in Appearance*, SIGGRAPH 1996: water that runs down a building and takes dirt along, drop by drop
- Yanyun Chen and others, *Visual Simulation of Weathering by γ-ton Tracing*, SIGGRAPH 2005: age as something that travels through a scene like light
- Building Science Corporation, *How to Look at a House Like a Building Scientist, Part 4: Water*: where walls get wet, and why windows have moustaches
- Unity's manual on [path tracing](https://docs.unity3d.com/Packages/com.unity.render-pipelines.high-definition@16.0/manual/path-tracing-understand.html): decals in the same grid as the lights, the other way to put marks on a wall
