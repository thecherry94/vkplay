# Textures by distance

## Why

Three quarters of the town in the open land wear 214 textures, and all of them lie on the card in full, 352 MiB, wherever one stands. Out in the meadow nobody can read the label on a bottle 300 metres away, and yet its finest texels are there.

Today that fits. A world several times as large, each part with pictures of its own, would not. This chapter fetches textures while somebody walks: the finer the closer. It is the first thing here that is loaded while the picture goes on, and the easiest one to begin with, because a texture that is late is not missing. It is only a little blurred.

## The idea

A texture is a chain of [levels](../01-interactive-core/06-textures-and-mipmaps.md), each half as wide as the one before. The finest level alone is three quarters of all bytes. From twice as far away one needs one level less.

So for each texture we ask how close the closest thing is that wears it, and how densely the picture lies on that thing. The two say which level has as many texels as the picture has pixels. Everything finer stays on the disk.

Two rules decide how the rest is built:

- **Nobody ever waits.** The frame does not wait for the disk, not for a thread, not even for a lock.
- **What is seen has arrived before.** We ask for the place where somebody will be in a second, not only for where they are.

## The details

**Only the distance counts.** Whoever thinks of a camera wants to leave out what lies behind it. Rays go there too: a puddle shows the wall behind us. And who turns round quickly would see blurred walls for a moment. So the direction never counts.

**The wish.** A wall has a texture of 2048 texels that repeats every 2 metres, so 1,024 texels lie on a metre. A camera with a picture 1,080 pixels high and an angle of 60 degrees sees a metre at a distance of one metre as 935 pixels. At 8 metres those are 117 pixels for 1,024 texels, nearly 9 texels for each pixel, and level 3 is enough (2³ = 8). NVIDIA's upscaler wants one level finer than that, so it gets level 2.

A thing is not a point. We put a box round everything that wears the same texture within 8 metres, and take the distance to the box.

**The loosest place decides.** A picture may lie unevenly on a part. Where it is stretched, fewer texels lie on a metre, and a finer level is needed from the same distance. So in a box the loosest density counts, not the densest. If a picture is stretched in one direction only, that direction counts: along the other one the [filter](../01-interactive-core/06-textures-and-mipmaps.md) takes several samples
side by side, up to 16, each as fine as the loose direction wants. And a tenth of the area may lie even looser without being asked, since one splinter with hardly any picture on it should not make a whole wall fine.

**A budget.** All textures together get a fixed amount of memory. If the wishes do not fit, all of them get one level less, and one more, until they do. That way everything is a bit blurred instead of some things very much. Textures that nobody needs so fine any more go after four seconds at the earliest: whoever turns back at once finds everything as it was.

**What is always there.** The levels up to 64 texels, 5 KB for each texture, are there from the start and never go. So the world opens with those alone, and gets sharp within the first seconds.

{{figure: figures/07-textures-first-look.png}}

    vkplay --model assets/downloaded/town_person/town_person.gltf --flight assets/models/town/walk.txt --size 1280x720 --set time_of_day=14 \
        --set renderer=2 --set upscaler=3 --set quality=3 --set stream=2 --frames 16 --screenshot first-look.png

(The computer must not have read the files of the cache before, or everything is there at once. The picture on the right has `stream=0`.)

Leaves and fences stay whole at all times, because rays look for their holes in the finest level.

**Who walks takes a box along.** People move, and the box of where they stood when the scene was loaded says nothing. Whoever draws them knows a box for each part in every frame anyway, and the thread that thinks gets those along with the question. They are made 2 metres larger all round, since somebody who walks is elsewhere by the time a texture arrives.

**First something of everything.** A slow disk needs seconds for all that one place wants. If the finest level of a wall were fetched first, half of the street would be a blur meanwhile. So a texture gets two levels finer at most in one go, and the one that is furthest behind goes first. The way there costs a sixteenth more to read, for everything is read twice but the finest two levels.

**Exchanging a picture that is being looked at.** The size of an image on the card is fixed for good. So a finer texture is a new image, and the old one goes once nobody reads it any more. Three things have to agree at every moment: the table that says which image belongs to which number, the image itself, and the size that each material tells the rays (they work out from it which level to read). And two frames are always on their way at the same time.

Each of the two therefore has a table of its own. The order is:

1. A thread reads the file and makes the new image.
2. Over some frames its levels are copied, at most 4 MiB in each, the coarsest first.
3. In the frame in which the last row arrives, that frame's table gets the new image, and the card writes the new size into the materials, after the frame before has read them.
4. In the next frame the other table follows.
5. Another frame later nobody can be reading the old image. A thread gives its memory back.

**The one time that somebody waits.** Before the first picture the program has worked for a second or for twenty anyway. So in a window that picture waits until nothing in sight is more than one level too coarse, which nobody sees, but never longer than two seconds. On a disk that is slow or busy the rest arrives while one looks.

**Shown in a hurry.** At the very first start nothing is in the cache. Compressing takes long, so new textures are [shown uncompressed](02-opening-quickly.md) and compressed meanwhile. They used to stay like that until the program ended, at four times the memory. Now that is one more exchange: as soon as the compressed file is there, the texture is fetched like any other.

**Reading half a file.** In our [cache](../02-real-scenes/11-lean-scene-data.md) the smallest level has always come first. So the coarse part of a texture is the beginning of its file, one short read. Its checksum was one for the whole texture, though, and of no use for a part. Now each level has one of its own as well.

## In our code

It is on by itself in a window, if all textures together would take more than 300 MiB. A small scene would gain nothing, and from a cold disk one would see a blur for nothing. To know the sum the coarse levels are read first, and if it is small, the rest right after them. Without a window it is off, so that pictures stay the same (`--set stream=0..3`, `texture_memory`).

What is wanted, plain arithmetic without a card or a disk:

{{code: src/base/texture_wishes.cpp#wishes}}

What to do about it, within the budget:

{{code: src/base/texture_wishes.cpp#plan}}

The thread that thinks holds the lock only to take a question and to leave an answer:

{{code: src/base/texture_stream.cpp#think}}

A frame only tries the lock. If a thread has it just then, the frame goes on without, and asks again in the next one:

{{code: src/base/texture_stream.cpp#stream-frame}}

The first picture is the one that waits:

{{code: src/base/texture_stream.cpp#first-look}}

And the moment of the exchange:

{{code: src/base/texture_stream.cpp#exchange}}

## Checking it

**By arithmetic one can do by hand** (test `texture_wishes`): a wall, a picture, a distance, and the level that must come out. The plan is played through 200 times with random budgets and random delays. It may never take more than there is, never ask twice and never ask for nothing, and once the wishes stay the same it has to come to rest.

**Every byte once** (test `texture_stream`): 300 textures of odd sizes are cut into copies for frames of odd sizes. Each byte has to arrive once and in its place, the coarse levels first.

**In the program** (tests `stream_gpu_*`): somebody flies through the lane, with the stream and without. The last pictures have to agree up to a few pixels in a thousand. With hardly any memory, with files that are gone (`break=852`), and with materials that are not told the new size (`break=854`), they must *not* agree, and the program must go on.

A picture must not depend on how fast somebody's disk is. So without a window every frame waits until all that was ordered has been read. That is the one exception from "nobody ever waits", and `stream=2` turns it off, for measuring.

**What it costs and what it saves.** Three quarters of the town in the open land, 1920x1080, `quality=3`, RTX 3080, two rounds each:

| | all textures | fetched |
|---|---|---|
| on foot: median, slowest frame of the card | 7.14 ms, 11.3 | 6.95 ms, 11.4 |
| by car, 108 km/h | 6.69 ms, 9.9 | 6.66 ms, 10.1 |
| memory of the card that the program holds | 3154 MiB | 2898 MiB |

The stream never took more than 1.7 ms of the thread that draws. When everything had arrived once, no texture was too coarse for the place where the camera was, at 882 looks on foot and 890 by car. And from a disk whose files were not in the computer's memory everything had arrived after 4 seconds on foot and 2 by car, and nothing was late afterwards either.

**How fast may one move?** By car 9 textures are exchanged in a second, with 0.64 MiB each, and in a flight at 360 km/h 24. Our hard disk can bring about 60 in a second (12 ms to find a file, then 132 MB/s). So things should be late from about 200 metres a second on. An SSD would bring 700, but the stream orders 160 in a second at most, so with one it is some 600 metres a second. These speeds are calculated, not driven, and a place full of pictures that nobody has seen yet asks for more.

**A film is slower than life.** To write one second of film takes the program several seconds, and a disk has all that time as well. It would look better than any disk is. So in such a run what was read arrives only when as much time has passed in the scene as reading it took by the clock.

## What went wrong

**The wrong end.** At first the *densest* place decided how fine a texture had to be, "so that it is fine enough everywhere". It is the other way round: where a picture lies densely there are more than enough texels for a pixel. In the lane both looked the same, because all pictures lie evenly there, and the comparison of pictures passed. It came out in the court, in a test for something else, where a blue cloth was a little too coarse. Looking for the reason meant reading the rule once more, slowly.

**And the cloth was still too coarse.** It hung at the right edge of the picture. There things are drawn larger than their distance says: a flat picture of a wide view stretches them, by up to 1 / cos² of the angle, 2.4 times in the corner of ours. The camera was turned until the cloth hung in the middle, and not one bit differed any more. We left it like that. At 1920x1080 no pixel in court, lane and town differs by more than
2 of 255, and to be right in the corners as well every texture would have to be up to a level finer, wherever it hangs, at up to four times the memory.

**Whose slow frame is it?** At the first measurement single frames took 85 to 493 ms by the clock, and it would have been easy to blame the overloaded computer. Or the stream. So the threads now leave marks of what they are doing, and when a frame is slow the log says what that was. On a quiet computer two frames of nearly 390 ms turned up: one with the stream, at a moment when none of its threads had anything to do, and one in
a run without any stream.

**Small blocks.** The memory saved is less than the textures that are missing, for our allocator holds blocks of 256 MiB, and one of those only goes back when nothing is in it any more. So the textures got blocks of their own, of 32 MiB. That brought 64 MiB less on foot and 32 more by car, and for each new block the driver had to be asked in the middle of a run. Once making an image took 53 ms, and two frames just then took 41 and 42. They went out again.

**Two textures, one word.** A material keeps the sizes of its four textures in one number. When two of them were exchanged in the same frame, the card was told to write that number twice, without an order between the two. [Synchronisation validation](../00-foundation/05-synchronisation.md) said so at the first run. Now each material is written once in a frame, after all exchanges.

## Try it yourself

**1. Which level?** A label is 10 cm wide and has 512 texels across. You stand 3 metres away, the picture is 1,080 pixels high with an angle of 60 degrees, and there is no upscaler. Which level is enough? And with NVIDIA's upscaler?

**2. How long?** 100 textures are missing 1 MiB each. How many frames does their way to the card take at least, and how long is that at 60 frames a second? What would a frame cost if all came at once, at 12 GB a second?

**3. Look at it.** Start the lane with little room, and then with a lot:

    vkplay --model assets/models/night_alley/night_alley.gltf --camera 0.15,1.62,4,0,1 --frames 60 \
        --set stream=1 --set texture_memory=16 --screenshot little.png

What does the log say at the end about what was wanted and what was there?

### Answers

**1.** 512 texels on 0.1 m are 5,120 on a metre. A metre at 3 metres is 935 / 3 = 312 pixels. That makes 16.4 texels for each pixel, and level 4 is enough (2⁴ = 16). NVIDIA's upscaler wants one finer, level 3.

**2.** 4 MiB in each frame make 25 frames, 0.4 seconds. All at once would be 105 MB, 8.7 ms: more than half of a frame at 60 a second, and everybody would see it.

**3.** That some are coarser than wanted, and by how many levels all wishes were cut. With `texture_memory=512` both numbers are 0.

## Further reading

- [The chapter on lean scene data](../02-real-scenes/11-lean-scene-data.md): what lies in the cache, and why blocks of 4 by 4 texels
- [Khronos, KTX 2.0](https://registry.khronos.org/KTX/specs/2.0/ktxspec.v2.html): the file format, with the smallest level first for this very purpose
