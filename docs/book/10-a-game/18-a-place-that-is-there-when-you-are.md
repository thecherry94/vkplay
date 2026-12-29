# A place that is there when you are

{{diagram: diagrams/berths.svg}}

## Why

Four places in our system: a station, a mine, a yard, a nest. All four lay on the card from the first second on, though one can only ever be at one of them. With four that is a bad habit. With the forty hideouts, wrecks and depots that a living system needs it is impossible: 46 MiB each.

So a place shall be fetched while one flies there, and let go when one has left. Nobody may notice either.

## The idea

**The way is long enough.** The fast drive takes 50 seconds at the least, and for the last eighteen of them the goal is closer than 1500 kilometres, where a station is one pixel wide. Reading its file, preparing it and bringing it to the card takes about a second. All that is needed is somebody who asks early.

**Two berths.** The [room for meshes that arrive](../07-large-worlds/11-meshes-that-arrive.md) is divided into two equal halves, each large enough for any place we have. In one lies the place where one is or to which one flies. In the other lies the last friendly station, since whoever is shot begins there again, at once.

{{code: src/scenes/space/place_loader.cpp#wanted}}

Why not one large room? Because of the gaps. After places of 350,000 and 390,000 triangles, 60,000 are left at the end of 800,000. When the first one goes, there are 410,000 free and only 350,000 in a row, and the next place of 400,000 does not fit into a room that is half empty.

**What is shared stays.** All places wear the same ten pictures: plates, hull, stone. They are 49 MiB, more than any place itself. They stay on the card, and whoever arrives with one of them takes the number that it has there. So does everything small: barges, tugs, miners, turrets. Only the large body travels.

## The details

**One file, two times.** The list of what is loaded at the start says `place mine.gltf 0 0 0 without=mine`: all of that file but this object, and all of its pictures. The object comes later, by its name, out of the same file. So nobody has to keep two files in step.

**How a picture is recognised.** Every texture has a name in [our cache](../02-real-scenes/11-lean-scene-data.md), made of the bytes of its file and of what it is used for. The scene keeps a list of these names with their numbers. A thread that reads a mesh asks that list first, and what it finds there it does not even unpack.

**Leaving takes a while.** What is taken out of the scene may still be read by frames that are on their way, so its room rests for some of them. If a place is wanted whose berth is just being left, its thread keeps what it has read, and asks again in every frame. It is refused only when nothing is leaving any more.

**The rules wait for the picture.** What stands at a place is known twice: as a mesh, and as [a grid of distances](14-a-ship-that-is-half-done.md) for whatever flies against it. Both appear in the same step. If the mesh is late, the drive slows down 40 kilometres before the goal and waits there, instead of dropping somebody into empty space in which he hits a wall that he cannot see.

{{code: src/scenes/space/place_loader.cpp#loader}}

**Runs without a window** wait on purpose. A picture for a test must not depend on how fast a disk was, so there the frame in which a place is wanted ends only when it is there (`Meshes::finish`). The same happens when a round begins.

## In our code

`src/scenes/space/place_loader.*` decides, and knows nothing of Vulkan. `src/base/meshes.*` does the work: `load(file, object, berth)`, `finish`. `StageWish::room` asks for the berths. `PictureSettings::known` is the list of pictures that are there.

## Checking it

`space_places` plays the card by chance, with things that come late, go late or never come: in 60 games with 1774 places there are never more than two, none goes that is still shown, and nobody waits longer than 95 frames. `stage_gpu_has_arrived` lets a wall arrive, go and come again five times. The picture must be the same, bit for bit, as if it had always been there. `arrival_objects` takes files apart by name, and asks whether pictures that are known keep their number. `game_fast_drive` lets a place be a minute late.

Then the trip itself, from Kestrel to the mine at 2560x1440 on an RTX 3080, all loaded and loading in turns:

| | median | 99 of 100 | slowest frame |
|---|---|---|---|
| all there | 4.22, 4.25 ms | 5.08, 5.22 | 13.3, 7.2 |
| on the way | 4.31, 4.33 ms | 5.26, 5.35 | 9.2, 9.0 |

On the round trip through all three lanes, in which places come and go five times, no frame took longer than 9.4 ms.

## What went wrong

**No room, and nobody to blame.** On the processor's own driver, which we use to try new things without risk, three of four meshes were refused: their structures did not fit. An RTX 3080 needs 31 bytes for a triangle once a structure is packed, and that is what we had reserved. The processor's driver does not pack at all and needs 100. How much a structure takes is the driver's business, so now there is room for the most.

**It does not save memory.** Two berths and the room for their structures take 848 MiB together with everything else, and before it was 601 for all four places. We had said so in the plan. It pays from the tenth place on, and from the first one that nobody has made yet.

## Further reading

- The chapters [Things that come and go](../06-moving-worlds/11-things-that-come-and-go.md) and [Meshes that arrive](../07-large-worlds/11-meshes-that-arrive.md), on which all of this stands.
