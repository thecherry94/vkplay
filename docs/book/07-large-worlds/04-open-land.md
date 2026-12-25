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

**A ray does not mind.** To find what it hits it goes down a [tree of boxes](../03-first-rays/01-acceleration-structures.md), and a thousand times as many triangles make that tree only ten steps deeper. So the number of triangles that stand there hardly matters. What matters is how many are stored: six million here. They have to fit into memory, and, more than that, into the small fast memory
close to where rays are calculated.

So everything in this land is a repetition, and the whole art is to choose what is repeated:

1. **Of near things a few pieces, placed often.** 42 different squares of meadow, one metre each, are placed 25,000 times: turned by quarter turns, scaled in height, leaning, following the slope.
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

**A share of the leaves.** Take a quarter of the leaves away and make the others larger by √(4/3), and just as much light gets through the crown. Robert Cook and others found that in 2007 for a film. At 18, 130 and 480 metres from the track a lime goes from 1.3 million triangles to 203,000, then 53,000, then 11,000. Beyond that a whole piece of wood, 46 metres wide, is one object.

**A place has more than a position.** 125,000 things are placed. (The card counts 150,000 objects, since a tree is two: its wood and its leaves.) As objects of a glTF file, each with its line of text, that would be a file of 30 MB, and slow to read. The extension `EXT_mesh_gpu_instancing` puts them into lists of numbers: position, turn, scale. We add two of our own, which others ignore: how much the ground rises here, along x and z, and how far a plant leans. A square of meadow on a slope is not tilted. It is
sheared: its feet go up and down with the ground, and its blades go on standing upright.

**Trees grow.** A crown is a cloud of points that want light. Twigs grow towards the nearest ones, each point that is reached disappears, and so on until none is left (Runions and others 2007). The thickness of a branch follows from what hangs on it. A lime, an oak, a birch and a bush differ in a table of thirty numbers: the shape of the cloud, how far twigs droop, how
leaves sit on a shoot. The clouds are what makes a tree look like a tree. A crown in which leaves are spread evenly is a green ball; a real one has lobes, with dark gaps between.

**Water makes the land.** Noise gives hills like a crumpled cloth. Real valleys have been cut by water, and one sees it although one could not say how. So the ground is lifted a little, water runs down over it and takes away the more the more of it comes together and the steeper it falls, and this again and again. In the end brooks run where they must, and the hamlet stands where hamlets do.

**Seven kinds of meadow.** Tall grass, flowers, damp and lush, dry, buttercups, sorrel, trodden. They run into each other in patches of 5 to 30 metres. Where two kinds meet, each takes on the mean height of both.

**No scene in Git.** The files have 310 MB. The program that writes it has 2700 lines and needs half a minute. So we keep the program, and `make_land fresh` writes the land wherever it is wanted, if it is not there or older than the program. `scripts/show.sh land` does that by itself.

{{code: tools/land/meadow.cpp#sward}}

## In our code

| What | Where |
|---|---|
| Which square of meadow stands where | {{code: tools/land/places.cpp#meadow}} |
| Reading lists of places | {{file: src/base/model_places.cpp}} |
| Reading the meshes side by side | {{code: src/base/gltf_geometry.cpp#complete-all}} |

The rest is in `tools/land`, one file for each kind of thing.

## Checking it

`check_land` looks at the stored data: that no square of meadow is missing and none lies over another; that every tree stands on the ground; that the way is free where one walks; that the crowns of the coarser trees let as much light through as those of the finer ones; and that all of it fits. Seven damages can be done to the scene first, and each must be noticed (`land_check_catches_*`).
`land_is_made_the_same` makes it a second time and compares every byte.

**On foot.** [Somebody who walks](../09-in-the-world/01-on-foot.md) feels every triangle, and here he would stand in a wall of blades. So the materials of grass, flowers, leaves, water and twigs say that a body goes through them. Twigs are all wood that begins with less than 3.6 centimetres; what is thicker holds him up. Of the 150,000 objects 25,000 can be felt. Three hours of walks by chance, 23 kilometres,
found nobody stuck or inside of anything (`check_walk`). In deep grass a ray looks at 20 triangles at most before it meets the ground.

**What it costs**, on the RTX 3080, 640×360 to 1920×1080 by Ray Reconstruction (`quality=3`), in ms:

| | calm | wind and shadows of clouds | the same with `quality=1` |
|---|---|---|---|
| hamlet | 5.2 | 5.9 | 9.2 |
| track | 5.7 | 6.5 | 9.9 |
| up into the crown | 6.3 | 7.1 | 11.4 |
| the walk, median | 5.9 | 6.7 | 10.4 |
| the walk, slowest of 900 frames | | 7.4 | |

The slowest frame is that of a cool card. After some minutes under load it slows itself down for moments, and then single frames take up to 10.5. The paths take 1.6 to 3.2 of the time. In the lane, which has 330,000 triangles and not two thousand million, they take 2.8 at `quality=1`; here 2.8 to 5.5. On the card the scene takes 1.35 GB.

**Opening.** The first picture comes after 2.1 seconds, in six runs between 2.05 and 2.20, if the shaders have been made before and the files are still in the computer's memory. Reading takes 0.7 of it. The parts of the model are read side by side, which made that step a quarter shorter. Packing and sending everything to the card takes 0.7 as well, putting its triangles into one piece 0.34, building the
trees of boxes 0.1. Some of that runs side by side. The images the renderer needs for itself take 0.4. The very first time, when 310 MB come from a hard disk, it was 6 seconds.

## What went wrong

**29 GB.** The first look at the land on the processor was with a program that puts every placed triangle into one tree. At that time there were 609 million. The computer had 32 GB, and other work to do. Now that program keeps repeated things once as well, a tree of trees like the graphics card has, and everything runs in a container that may not have more than 8.

**Diamonds in the air.** From close by, the spikelets of the grasses were small diamonds that floated beside their stalk. The thread they hang on was there: one triangle, which came to a point exactly where the grain begins. It is now as wide at its end as where it starts, and there are two across each other, or it would vanish for anybody who sees it from its edge.

It did not end there. In the first pictures with wind, grains hung above the end of their stalk. One suspected the wind, and it was the model again: the last few of each head had been put on a line that went on where the stalk ended. So `check_land` now follows every piece down to the ground, from what it touches to what that touches. Of 111,000 pieces of plants 16,000 hung on nothing: those
grains, all daisies, which had no calyx, the petals of clover, the seeds of sorrel, and flowers of sage five centimetres above their stalk. Nobody had noticed any of these.

**The right grass in the wrong place.** The fine grass for close looks stood only beside the track. That was the rule: fineness goes by where people walk. But the camera among the flowers stands twelve metres off the track, and it had the coarse grass before its lens. Places where a camera stands count now as well.

**Turf.** Where lush, tall grass met other kinds, it looked as if somebody had laid turf: one step, and everything was a hand's breadth higher and leant the other way. Each square had asked only for its own kind. Now it asks for its neighbour's as well.

**Holes at the rim.** `check_land` found gaps of a metre along the hedge, where large squares did not fit and had been left out. Nobody had seen them. Now a square that does not fit is divided into smaller ones.

## Try it yourself

**1. Fewer and larger.** Of a lime's leaves 38 in a hundred are left beyond 18 metres, 5 in a hundred beyond 130, and 6 in a thousand beyond 480. A real leaf is 7.4 cm long. How long must those that are left be at each of the three distances, so that as much light gets through the crown? And how many pixels is that, if a pixel sees a thousandth of the distance?

**2. A square is missing.** `check_land` can damage the land before it looks at it. Take away a square of meadow, and see whether it notices. What does it have to know for that? Then try `floats` and `blocked`.

    make_land fresh assets/made/land
    check_land assets/made/land/land.gltf --catch gap

### Answers

**1.** They grow by 1/√0.38 = 1.6, by 4.5 and by 13, and are 12, 33 and 96 cm long. That is 7, 3 and 2 pixels. A leaf of a metre would be a joke beside the track, but over there it is smaller on the screen than the leaves in front of it, and nobody who keeps to the track gets closer.

**2.** It finds holes at (−21, −21) and says that 4 square metres are missing. It does not know what was there. A hole is a place without meadow that has some within three metres on all four sides; the edge of the land has not. With `floats` an oak stands 94 cm above the ground, with `blocked` leaves hang where people walk. Such a check is written once
and looks at all 150 000 objects each time. Nobody would do that by eye.

## Further reading

- Robert Cook, John Halstead, Maxwell Planck and David Ryu, "Stochastic Simplification of Aggregate Detail", 2007: fewer leaves, but larger ones
- Adam Runions, Brendan Lane and Przemyslaw Prusinkiewicz, "Modeling Trees with a Space Colonization Algorithm", 2007
- Guillaume Cordonnier and others, "Large Scale Terrain Generation from Tectonic Uplift and Fluvial Erosion", 2016
- NVIDIA, [Best Practices for Using NVIDIA RTX Ray Tracing](https://developer.nvidia.com/blog/best-practices-for-using-nvidia-rtx-ray-tracing-updated/)
- Khronos, [EXT_mesh_gpu_instancing](https://github.com/KhronosGroup/glTF/blob/main/extensions/2.0/Vendor/EXT_mesh_gpu_instancing/README.md)
