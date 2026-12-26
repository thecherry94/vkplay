# A world out of several files

## Why

We had a town in which one could not leave, and a land in which there was no town. Each was a model of its own, made by a program of its own, and each ended somewhere: the town behind painted blocks, on a dark round plate, with paper hills around it.

A game wants to walk from the one into the other. And whoever wants to [load a world in pieces](05-lighter-triangles.md) one day first needs a world that is worth it, and that still fits into memory as a whole. Otherwise nobody could say whether what was loaded in pieces looks right.

{{figure: figures/07-world.png}}

    scripts/show.sh world        # makes the world at the first start, about two minutes

## The idea

Nothing is merged on the disk. A small text says what stands where:

    place town_1.gltf 0 0 0
    place land.gltf -60 40.798 996
    place town_2.gltf 370 -7.985 -294
    place town_3.gltf -1010 -22.046 -234

The files are read side by side, and joined in memory into one model, as if somebody had drawn all of it in one piece. The renderer does not know that there were four.

## The details

**Three towns, one set of parts.** The [quarters](03-a-town-of-parts.md) differ in their houses, but their shops, windows, lamps and pictures are the same. Each file brings all of them along. Joined carelessly, the same laundry would lie in memory three times. So every picture, every material and every mesh is compared with what is there already: first a checksum, and where two
of those agree, byte by byte. The three quarters have 84 to 87 textures each and the land has 30. Joined there are 117 of them, and they take 352 MiB instead of 789.

That is also why a mesh is compared only after its materials: two meshes with the same corners in different colours are two.

**The first one is the home.** A town has more than triangles. Lamps sway, a man walks through the lane, twenty people have their ways, steam rises over a kitchen, and most of that stands in small text files beside the model, with places counted from its middle. To move all of it along would take a rule for each of these files. Instead the first model in the list must stand in
the middle of the world and is not turned. What lies beside it counts. In all others things hang still and nobody walks. That is a limit, and an honest one: the list is refused, with the line, if the first place is not 0 0 0.

**Ground.** The land has hills, and a town is flat. Where a quarter stands, the land is lifted or lowered to the mean height that it had there, and within 70 metres it gets back to where it was. The step from the one height to the other must not be seen, so it begins and ends level:

    share = s² · (3 − 2s),  s from 0 at 70 metres to 1 at the edge

Nothing grows inside, the woods keep 40 metres away, and a road leads from the southern street of each quarter to the one that has always gone through the hamlet. The ground is a grid of lines that lie further apart the further one gets from the track. At the edges of a quarter it needed lines of its own, or the slope would have run under the houses.

**Where the town ends.** The town had been made to be looked at from inside. Its ground is a plate with straight edges, 17 cm above the land, and one could look under it. A town in a meadow must not end like a cake that has been cut.

The way out needs no cutting and no hole. A sheet of gravel goes around the plate, from four metres inside it to ten metres outside, one point for each metre. Inside it lies a hand's breadth below the concrete, outside it goes down into the meadow, and all over it has bumps of a few centimetres. So it comes out of the concrete here and disappears there, and out in the grass the same.
Both borders are where two uneven things meet, and that is a line nobody has to draw:

{{diagram: diagrams/world-rim.svg}}

How far a border moves for a bump depends on how flat the two meet. The sheet goes down by 3.6 cm a metre. A bump of 5 cm therefore moves the border by 1.4 metres.

The road begins as high as the street ends and gets down to the land within 14 metres. The kerbs of the street go down into the ground with their last stones. And the farmer does not sow up to the wall: hay and corn keep a distance that wavers, and wild grass has the strip between.

**A house in the way.** The southern street had been closed by a house at its end, and behind it stood five rows of blocks with painted windows, for whoever looks down from a roof. For the world both are gone, and the street goes on into the fields.

**How far can one go?** The numbers for places are stored with 24 bits. Four kilometres from the middle two neighbouring ones are half a millimetre apart, and that is what a shadow ray needs to get off its surface. So a world may reach 4 km in each direction, and a list that says more is refused.

## In our code

What the list may say:

{{code: src/base/world_file.h#world-lines}}

Everything stored once:

{{code: src/base/world_file.cpp#join}}

The ground under a town:

{{code: tools/land/world.cpp#joint}}

## Checking it

**Lists that are wrong.** `world_file` reads broken ones: words that are no numbers, places too far away, a first place that is not the middle, files that are not there. Each is refused with the line it stands in. It also joins small models and asks of each part whether it stands where it should, with the material and the picture that it has in its own file.

**The edge.** Nobody can look at each metre of it after every change, so `check_world` does. It sends rays straight down, every five centimetres along the way out and every ten along 164 metres of the edge, and asks how high the ground is. From the street to the road no step is higher than 11 mm. Along the edge none is higher than 25 mm, and that is the end of a path that people have trodden. The gravel reaches 6.0 metres into the
meadow, 1.5 more or less. Then the program damages the scene in five ways: a road that has sunk by 6 cm, no gravel, gravel with a straight border, a stone in the way, kerbs that end as if sawn off. Each must be noticed. What stands there since then has checks and damages of its own, in the [next chapter](08-where-a-town-ends.md).

**Nothing else has changed.** With the places for a town left out, `make_land` writes the same bytes as before, and `make_town` the same town.

**Is it fast enough?** Three ways lead through this world, and `tools/measure/world.py` sends the camera along all of them. RTX 3080, 1920×1080 out of 960×540 paths, medians of two rounds:

| | whole frame | 95 of 100 frames below | slowest frame |
|---|---|---|---|
| on foot, from the lane into the meadow (today the way begins at the end of the street) | 7.35 ms | 7.87 | 12.1 |
| by car, 108 km/h along the valley | 6.75 ms | 7.52 | 10.5 |
| flying low over everything, 360 km/h | 6.60 ms | 8.51 | 10.1 |

The view from the hill, the one in the picture above, is the dearest: 8.67 ms. It had been 9.67. Two things had been at work there for nobody: lamps in broad daylight ([Choosing lamps](../05-real-time/08-choosing-lamps.md#checking-it)) and steam over pots a kilometre away ([Steam](../05b-air-fire-water-glass/03-steam.md#the-details)). A world finds such things. In a lane nobody notices them, since there everything is close.

Everything together takes 3146 MiB of the card, with the images of the picture and NVIDIA's network. On a laptop with 8 GB that leaves room for a desktop. It is the last world for which that will be true, and that is why it was made.

## What went wrong

**A town like a cake.** The first version had a flat place for each quarter, a road, and a gate through the last houses. From a kilometre away it was beautiful at once. From fifty metres one saw a dark plate with a straight edge, the hay ending beside the road in steps of a metre, and from five metres a gap of 17 cm in which one could look under the town. All of that had been
right for a town that nobody can leave.

**A border that was a line after all.** The first sheet of gravel looked uneven in the picture. The check said that its border varied by 38 cm along 160 metres. To move it by a metre takes a bump of 3.6 cm, and most of them had hardly half of that. Now broader and higher ones lie beneath the small ones.

**A damage that hit nothing.** The road later got a new picture and with it a new name for its material. The test that lets it sink went on looking for the old name, moved nothing, and reported that nothing had been noticed. That was luck: it could as well have been written the other way round. A damage that finds nothing to damage is an error now.

## Try it yourself

**1. A world of your own.** Write this into a file `mine.txt` and open it with `--model mine.txt`. Then write `100` for the first 0. What does the program say, and why does it insist?

    place models/showcase/showcase.gltf 0 0 0
    place models/night_alley/night_alley.gltf 60 0 0
    place models/night_alley/night_alley.gltf 60 0 60 180

**2. How large is a place?** The same lane stands there twice. How many bytes does the second one take on the card, if it has 934 parts in 417 objects? A part needs an entry of 80 bytes. An object needs about 850 in the tree above all objects: that is what 235,840 of them take in our world, 190.7 MiB. Compare it with the 231 MiB of a lane by itself.

### Answers

**1.** With 100 it says

    mine.txt, line 1: expected 'place <file> x y z [yaw]', at most 64 of them within 4096 m, the first at 0 0 0

The first model is the home. The fire in the court, steam and people stand in small files beside it, with places counted from its middle, and nobody moves those along. A home that stands somewhere else would have its fire burning beside the vat.

**2.** 934 · 80 + 417 · 850 = 429,170 bytes, 0.4 MiB, a five-hundredth of the first one. The program says the same in its own way: with one lane or with two there are 732,034 triangles, 170 materials and 95 textures, and only the number of parts grows from 1276 to 2210. That is why a world may repeat its parts, but not its pictures.

## Further reading

- Sergey Makeev, *SLIM: Scaling User-Generated 3D Worlds on Roblox*, SIGGRAPH 2026: what happens if everybody may add to a world, and why the same thing is recognised by a checksum of its contents
- Astrid Huntjens, [Streaming the World of Horizon Zero Dawn](https://d3d3g8mu99pzk9.cloudfront.net/AstridHuntjens/Streaming%20the%20world%20of%20Horizon%20Zero%20Dawn.pdf), 2017: a world of 300,000 files, and who decides which of them are needed
