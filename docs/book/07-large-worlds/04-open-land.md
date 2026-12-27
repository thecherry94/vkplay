# Open land

## Why

A town hides most of itself: behind each corner it begins anew. A meadow hides nothing. One sees the blade beside one's shoe, the lime tree a stone's throw away, the wood on the slope and the mountain behind it, all at once, and each of them is made of leaves.

How many? A square metre of meadow has a thousand blades. A lime has a hundred thousand leaves. The view from the track has two thousand million triangles in it.

{{figure: figures/07-land-track.png}}

    make_land fresh assets/made/land
    vkplay --model assets/made/land/land.gltf --camera -1.6,6.79,40,-9,1 --size 960x540
        --set time_of_day=15.5 --set day_of_year=170 --set day_speed=0 --set clouds=0.3 --set haze=0.2 --set cloud_shadows=1 --set exposure=1 --set auto_exposure=1
        --set renderer=2 --set upscaler=3 --set quality=1 --frames 60

## The idea

**A ray does not mind.** To find what it hits it goes down a [tree of boxes](../03-first-rays/01-acceleration-structures.md), and a thousand times as many triangles make that tree only ten steps deeper. So the number of triangles that stand there hardly matters. What matters is how many are stored: seven million here. They have to fit into memory, and, more than that, into the small fast memory
close to where rays are calculated.

So everything in this land is a repetition, and the whole art is to choose what is repeated:

1. **Of near things a few pieces, placed often.** 18 different squares of meadow, one metre each, stand some thousands of times around whoever looks: turned by quarter turns, scaled in height, leaning, following the slope. Which of them stand where is a [chapter of its own](12-what-grows-follows-whoever-walks.md).
2. **Of far things fewer leaves, but larger ones.** Not other things, not pictures: the same trees.
3. **How fine something is depends on where people walk,** not on where the camera is. So nothing is ever exchanged while one looks at it.

## The details

**Real leaves.** The usual way to draw a bough is a picture with holes on a flat card. For rays that is the wrong way: at each hole a ray has to stop, a program looks at the picture and sends the ray on. We measured both, 25 limes of the same shape:

| | triangles in a tree | time for the paths |
|---|---|---|
| a picture with holes for each shoot | 83,000 | 1.60 ms |
| every leaf by itself, two triangles | 294,000 | 1.05 ms |
| every leaf, six triangles, bent along the middle | 660,000 | 1.19 ms |

Eight times the triangles, and a quarter less time.

**How large a square?** Grass that is cut into pieces overlaps at the seams, and where boxes overlap a ray must look into both. So large squares should be faster. They are not: with squares of one metre the paths took 1.51 ms, with eight metres 2.12. All rays read the same few megabytes again and again when little is stored. That outweighs the seams.

**A share of the leaves.** Take a quarter of the leaves away and make the others larger by √(4/3), and just as much light gets through the crown. Robert Cook and others found that in 2007 for a film. At 18, 130 and 480 metres from the track a lime goes from 1.3 million triangles to 203,000, then 53,000, then 11,000. Grass thins out in the same way, at 45 and 90 metres from the camera. Beyond that a whole piece of wood, 46 metres wide, is one object.

**A place has more than a position.** 97,000 things are placed, and that is without the grass, which comes and goes. (The card counts 125,000 objects, since a tree is several: its wood, its twigs and its leaves.) As objects of a glTF file, each with its line of text, that would be a file of more than 20 MB, and slow to read. The extension `EXT_mesh_gpu_instancing` puts them into lists of numbers: position, turn, scale. We add two of our own, which others ignore: how much the ground rises here, along x and z, and how far a plant leans. A square of meadow on a slope is not tilted. It is
sheared: its feet go up and down with the ground, and its blades go on standing upright.

**Trees grow.** A crown is a cloud of points that want light. Twigs grow towards the nearest ones, each point that is reached disappears, and so on until none is left (Runions and others 2007). The thickness of a branch follows from what hangs on it. A lime, an oak, a birch and a bush differ in a table of thirty numbers: the shape of the cloud, how far twigs droop, how
leaves sit on a shoot. The clouds are what makes a tree look like a tree. A crown in which leaves are spread evenly is a green ball; a real one has lobes, with dark gaps between.

**Water makes the land.** Noise gives hills like a crumpled cloth. Real valleys have been cut by water, and one sees it although one could not say how. So the ground is lifted a little, water runs down over it and takes away the more the more of it comes together and the steeper it falls, and this again and again. In the end brooks run where they must, and the hamlet stands where hamlets do.

**Seven kinds of meadow.** Tall grass, flowers, damp and lush, dry, buttercups, sorrel, trodden. They run into each other in patches of 5 to 30 metres. Where two kinds meet, each takes on the mean height of both.

**At one's feet.** All of that is about looking far. Whoever walks also looks down, and there the land has no excuse: a stone is thirty pixels wide.

{{figure: figures/07-land-down.png}}

    (as above, with) --camera -2.2,8.3,51,16,-48

What makes a farm track look like one is that everything on it has a reason for being where it is. A wheel presses two ruts, flat below and with soft shoulders. It crushes what lies in them and pushes stones into the ground, flat side up. What it throws out lies along the ruts, and there grit is thickest. Between the ruts nobody drives, so things grow: rye grass that comes back after every wheel, plantain and clover, which lie flat. In the hollows
rain has stood, and mud has dried and burst. So nothing is strewn evenly: each stone, tuft and straw asks first how far it is from the middle of a rut.

{{code: tools/land/track.cpp#stones}}

**What is a picture and what is a thing?** Heights below two centimetres are painted, with a picture of the relief to turn the light; a trial with setts had shown that nobody sees the difference from standing height. Stones from two and a half centimetres up are real, 11,000 of them from 27 shapes, each with a depth, a tilt and a size of its own. What lies between, grit of one or two centimetres, comes in handfuls.

**Paint it as it came about.** The pictures of the ground are not made of noise that is coloured by its height. They are painted in the order in which nature did it, on a canvas that knows for each point its colour and how high it lies: first soil in crumbs, then clods, grit, stalks and leaves, one after the other, 100,000 strokes for six metres of track. What comes later covers what was there and lies on top of it. So a blade
lies *over* a stone, and the shadow in the picture and the relief agree.

{{file: tools/land/canvas.h}}

**No edge.** The track was a carpet with an edge as one cuts it with scissors. Now its picture ends, left and right, in the same dark soil with the same dead blades as the floor of the meadow, and where the one mesh dips below the other is hidden by grass that hangs over. The edge is still there. One cannot say where.

**Fields.** Beside the track to the hamlet the ground was the picture of the land from above, forty centimetres to a dot: from an aeroplane a field, from a path a green sheet. Now each crop has squares of its own, laid along its rows: wheat 12.5 cm from row to row with an ear on each stalk, hay raked into swaths, stubs of a mown meadow.

**How bright is a field?** From afar the land is a picture, and somebody has to say how bright a field is in it. A blade of grass throws back a tenth of the green light and lets another tenth through. A field of such blades is much darker, since most light that gets in among them does not come out again. So we asked our own meadow: the path tracer's shader, on the processor, sends sun and sky at a piece of it and divides what comes back by what a white sheet would send.
Then we looked for fields that somebody has measured. In per cent of red, green and blue light, as our colours count them, seen from above:

| | ours, blade by blade | measured in the field | the painted land before | and now |
|---|---|---|---|---|
| meadow, six kinds | 4–5, 5–6, 2 | 4–6, 6–7, 2–5 (three grasses) | 11, 17, 5 | 5.6, 7.5, 2.8 |
| lawn | 6, 6, 3 | 6, 6, 2 (one of these grasses) | | 6.1, 7.5, 2.9 |
| wheat with ears | 4, 5, 2.5 | 4–6, 4–6, 2–3 | 9, 14, 6 | 4.7, 5.6, 2.7 |
| barley | 8.5, 7, 3.5 | 10, 9, 4 | 24, 24, 11 | 9.7, 8.1, 3.9 |
| maize | 8, 7, 4 | 9, 7, 3 (taller than ours) | 13, 13, 6 | 8.2, 7.9, 4.1 |

The blades had been nearly right, a little poor in green and blue, and the paint two to three times too bright. It had been mixed by eye, from what one *believes* a meadow looks like. Seen at a low angle a meadow is brighter than from above, by two thirds, and wheat by a third, for then one sees tips in the sun and not the dark between them. Paint knows no such difference, so it got the middle.

{{code: tools/land/growing.cpp#sheet-colours}}

**Bark and leaves.** Ridges of bark are cells of a pattern, three centimetres wide and twenty long, whose borders are as wide in every direction. On the lowest three metres of the lime beside the track the ridges are real as well, or its outline against the sky would be a ruler's. Its leaves have twenty triangles as high as one can reach, eight above that and two further up, so the tree has no more of them than before. Each hangs on a stalk, and
the stalk on a twig.

{{figure: figures/07-land-lime.png}}

    (as above, with) --camera 8.2,-1.45,-23.5,-80,38

**No scene in Git.** The files have 440 MB. The program that writes it has 9400 lines, nearly half of them for [the hamlet](06-a-hamlet.md), and needs a minute on three cores. So we keep the program, and `make_land fresh` writes the land wherever it is wanted, if it is not there or older than the program. `scripts/show.sh land` does that by itself.

{{code: tools/land/meadow.cpp#sward}}

## In our code

| What | Where |
|---|---|
| What grows where | {{code: tools/land/growth.cpp#what-grows}} |
| The shape of the track | {{code: tools/land/ground.cpp#track-height}} |
| Rows of corn along a way | {{code: tools/land/crops.cpp#fields}} |
| Reading lists of places | {{file: src/base/model_places.cpp}} |
| Reading the meshes side by side | {{code: src/base/gltf_geometry.cpp#complete-all}} |

The rest is in `tools/land`, one file for each kind of thing.

## Checking it

`check_land` looks at the stored data: that no square of meadow is missing and none lies over another; that every tree stands on the ground; that the way is free where one walks; that the crowns of the coarser trees let as much light through as those of the finer ones; and that all of it fits. Of the track it asks that every stone lies in the ground and not above it, that no two are inside each other, and that nobody who walks there runs into anything; of the ground, that it is nowhere near a way the picture from above; and of the lime, that each leaf one can look at
begins in the very point where a stalk ends. Nineteen damages can be done to the scene first, and each must be noticed (`land_check_catches_*`).
`land_is_made_the_same` makes it a second time and compares every byte.

**On foot.** [Somebody who walks](../09-in-the-world/01-on-foot.md) feels every triangle, and here he would stand in a wall of blades. So the materials of grass, flowers, leaves, water and twigs say that a body goes through them. Twigs are all wood that begins with less than 3.6 centimetres; what is thicker holds him up. Pebbles and clods as well: he would stumble all the way. Three hours of walks by chance
found nobody stuck or inside of anything (`check_walk`). In deep grass a ray looks at 20 triangles at most before it meets the ground.

**What it costs**, on the RTX 3080, 640×360 to 1920×1080 by Ray Reconstruction (`quality=3`), in ms:

| | calm | wind and shadows of clouds | the same with `quality=1` |
|---|---|---|---|
| hamlet | 4.2 | 4.9 | 7.5 |
| track | 5.9 | 6.7 | 10.4 |
| up into the crown | 6.6 | 7.4 | 11.8 |
| the walk, median | 6.1 | 6.8 | 10.5 |
| the walk, slowest of 900 frames | | 7.4 | |

The slowest frame is that of a cool card. After some minutes under load it slows itself down for moments, and then single frames take up to 10.5. The paths take 0.8 to 3.3 of the time. In the lane, which has 330,000 triangles and not two thousand million, they take 2.8 at `quality=1`; here 1.5 to 5.8. On the card the scene took 1.56 GB; by now it is 1.26 ([Lighter triangles](05-lighter-triangles.md)). All that lies and grows at one's feet, with
the leaves that turn, costs 0.2 ms more than the land without it.

**Light.** `python3 tools/measure/canopy.py` prints the table above, and compares squares of 4 and 8 metres with those of one: in green, squares of a meadow give back between 0.8 and 1.0 times as much from 20 degrees above the ground, and up to 1.2 times from straight above. The test `land_gives_back_its_light` allows three tenths in each colour.

**Opening.** The first picture comes after 2.3 to 2.4 seconds on a computer that has other work to do, if the shaders have been made before and the files are still in the computer's memory. Reading takes 0.7 of it. The parts of the model are read side by side, which made that step a quarter shorter. Packing and sending everything to the card takes 0.7 as well, putting its triangles into one piece 0.34, building the
trees of boxes 0.1. Some of that runs side by side. The images the renderer needs for itself take 0.4. The very first time, when 310 MB come from a hard disk, it was 6 seconds.

## What went wrong

**29 GB.** The first look at the land on the processor was with a program that puts every placed triangle into one tree. At that time there were 609 million. The computer had 32 GB, and other work to do. Now that program keeps repeated things once as well, a tree of trees like the graphics card has, and everything runs in a container that may not have more than 8.

**Diamonds in the air.** From close by, the spikelets of the grasses were small diamonds that floated beside their stalk. The thread they hang on was there: one triangle, which came to a point exactly where the grain begins. It is now as wide at its end as where it starts, and there are two across each other, or it would vanish for anybody who sees it from its edge.

It did not end there. In the first pictures with wind, grains hung above the end of their stalk. One suspected the wind, and it was the model again: the last few of each head had been put on a line that went on where the stalk ended. So `check_land` now follows every piece down to the ground, from what it touches to what that touches. Of 111,000 pieces of plants 16,000 hung on nothing: those
grains, all daisies, which had no calyx, the petals of clover, the seeds of sorrel, and flowers of sage five centimetres above their stalk. Nobody had noticed any of these.

**The right grass in the wrong place.** The fine grass for close looks stood only beside the track. That was the rule: fineness goes by where people walk. But the camera among the flowers stands twelve metres off the track, and it had the coarse grass before its lens. So places where a camera stands counted as well. In the end the camera alone was left, wherever it is: [what grows follows whoever walks](12-what-grows-follows-whoever-walks.md).

**Turf.** Where lush, tall grass met other kinds, it looked as if somebody had laid turf: one step, and everything was a hand's breadth higher and leant the other way. Each square had asked only for its own kind. Now it asks for its neighbour's as well.

**Somebody looked down.** All of the land had been judged from the track, looking along it. A critic who had not built it looked at the ground and wrote: *pebbles are smooth pills, all of one kind; an edge like a carpet's; between the blades a plain green sheet*. The pebbles had been domes in a picture, one formula in two sizes. Each of these had been in view all the time.

**A chessboard from the air.** From sixty metres up the meadow was a pattern of light and dark squares. Those of eight metres were twice as bright as those of one, since they have few blades, and between them one saw the bright picture of the land. On foot nobody had noticed, as one looks along the blades there and not down between them. With bare earth below it was no better, only brown. What was needed was
a ground as dark as the meadow itself.

**Corn like snow.** Squares of wheat and barley for far looks have a sheet inside, half a metre above the ground, that stands for all the dark leaves in there. It had the material of leaves, and leaves shine. Against the sun it was a mirror: two and a half times as much light as a field gives back, and nearly white. So it was made dull, and with it the leaves above it lost the light that goes *through* them. Now the same field was a dark green slab against the sun. The measurement had said so, in red and in blue: 0.63 of what it should have been. The test asked only for green, and there it was 0.9. Now it asks for all three.

**Mud like stained glass.** Dried mud is drawn with cells around strewn points, and so was the first bark. Both looked like a church window: lines of one width, all closed. In real mud a crack begins where three meet, is widest there and thins out; many never arrive. And in cells that are long and narrow a line that is thin at the sides is thick at the ends, unless one asks how far away the border is in metres and not in cells.

**A wood that was gone by chance.** Far away a tree keeps three leaves in ten thousand. All shoots of a tree are made from 192 patterns, and from each pattern leaves were left out by chance. For a spruce that leaves less than one leaf in all the patterns together. Until then it had been one or two, by luck; then another random number was drawn somewhere else, and the furthest spruce woods had no leaf at all. The file could not even be read,
since a mesh without triangles is not allowed. Now shoots are left out, evenly along the wood, and those that stay have one leaf.

**One core at work, eleven waiting.** With the new ground the land took 0.4 seconds longer to open. The parts of a model are read side by side, and for each part with a picture of relief the loader works out which way that picture runs, triangle by triangle. The track is one part of 274,000 triangles. So all others were done, and everybody waited for the track. But whoever lays a picture along a track knows which way it runs. Now the
file says so, and nothing has to be found out.

**Trees on the track.** The new check found two birches that stood in the middle of it. They had been there from the beginning, in the wood behind the first camera, where nobody had ever turned round.

**Holes at the rim.** `check_land` found gaps of a metre along the hedge, where large squares did not fit and had been left out. Nobody had seen them. Now a square that does not fit is divided into smaller ones.

## Try it yourself

**1. Fewer and larger.** Of a lime's leaves 38 in a hundred are left beyond 18 metres, 5 in a hundred beyond 130, and 6 in a thousand beyond 480. A real leaf is 7.4 cm long. How long must those that are left be at each of the three distances, so that as much light gets through the crown? And how many pixels is that, if a pixel sees a thousandth of the distance?

**2. A square is missing.** `check_land` can damage the land before it looks at it. Take away a square of meadow, and see whether it notices. What does it have to know for that? Then try `floats` and `blocked`.

    make_land fresh assets/made/land
    check_land assets/made/land/land.gltf --catch gap

### Answers

**1.** They grow by 1/√0.38 = 1.6, by 4.5 and by 13, and are 12, 33 and 96 cm long. That is 7, 3 and 2 pixels. A leaf of a metre would be a joke beside the track, but over there it is smaller on the screen than the leaves in front of it, and nobody who keeps to the track gets closer.

**2.** It finds holes at (−21, −21) and says that 4 square metres are missing. It does not know what was there. A hole is a place without meadow that has some within three metres on all four sides; the edge of the land has not. With `floats` an oak stands 94 cm above the ground, with `blocked` leaves hang where people walk. Such a check is written once
and looks at all of it each time. Nobody would do that by eye.

## Further reading

- David Bowker and others, *Spectral Reflectances of Natural Targets for Use in Remote Sensing Studies*, NASA RP-1139, 1985: 156 curves with their numbers, grass, corn, stubble and soils among them ([here](https://ntrs.nasa.gov/citations/19850022138)). We used numbers 5, 6, 15, 71, 74 and 76
- Larry Hinzman, Marvin Bauer and Craig Daughtry, *Growth and Reflectance Characteristics of Winter Wheat Canopies*, 1984: the same field from May to July ([here](https://www.lars.purdue.edu/home/references/LTR_111484.pdf)), figure 2
- Robert Cook, John Halstead, Maxwell Planck and David Ryu, "Stochastic Simplification of Aggregate Detail", 2007: fewer leaves, but larger ones
- Adam Runions, Brendan Lane and Przemyslaw Prusinkiewicz, "Modeling Trees with a Space Colonization Algorithm", 2007
- Guillaume Cordonnier and others, "Large Scale Terrain Generation from Tectonic Uplift and Fluvial Erosion", 2016
- NVIDIA, [Best Practices for Using NVIDIA RTX Ray Tracing](https://developer.nvidia.com/blog/best-practices-for-using-nvidia-rtx-ray-tracing-updated/)
- Khronos, [EXT_mesh_gpu_instancing](https://github.com/KhronosGroup/glTF/blob/main/extensions/2.0/Vendor/EXT_mesh_gpu_instancing/README.md)
