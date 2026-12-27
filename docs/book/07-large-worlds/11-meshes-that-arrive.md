# Meshes that arrive

## Why

[Things may come and go](../06-moving-worlds/11-things-that-come-and-go.md) while a scene runs, but until now only things whose mesh had been there from the start. A game knows a thousand meshes and shows fifty. And a world that one walks through for an hour does not fit into the memory of any card.

So a file has to be read, checked, compressed, brought to the card and built into a structure for rays, while the picture goes on. Each of these steps can take longer than a whole picture may: at 170 pictures a second there are 5.9 ms for everything.

## The idea

**Nobody waits.** Whoever wants a mesh gets a handle at once, and asks from time to time whether it is ready. Until then the thing is not there. That is worse than a thing that is there, and much better than a picture that stops.

**Whatever can be done elsewhere is done elsewhere.** Threads read the file and make everything of it that the card wants. A *second queue* of the card brings it there and builds the structure. Cards have several of them, so that work for computing can run beside the drawing. The frame only hands things from one to the other.

**Room is taken once.** Shaders find triangles by numbers in a few large buffers. When a scene is loaded, room is left behind what is in them. A mesh that arrives gets a piece of it and gives it back when it leaves.

## The details

**Shifting numbers.** A file knows nothing of the others in the buffer: its first vertex is number 0. All functions that make rows for the card go on counting like that. Only at the very end, when it is known where the mesh will lie, everything is shifted once: the first index, the first vertex, the material that each triangle names. So the functions that load a scene also load what arrives, and there is no second way that could be wrong in its own manner.

**A little at a time.** The second queue does not stop the first one, but both share the way into the card's memory. We copied 8 MiB at once and the picture took 2.7 ms longer, although it had nothing to do with it. So one MiB is copied in a frame at most, textures by whole rows of blocks.

**Large meshes.** The structure of 100,000 triangles is built beside the picture without a trace: 7.30 ms instead of 7.29 for the slowest frame in a hundred. Within the frame it was 7.71. With 500,000 triangles even the second queue leaves one, 7.98 ms. Nobody can interrupt a build. So a mesh with more than 100,000 triangles is halved where its triangles lie farthest apart, and its halves again, until each piece is small enough. The pieces lie side by side, their boxes hardly overlap, and rays do not mind. For whoever put it into the scene it is still one thing.

**What it comes to.** The town in the open land, 2560x1440 with 540 lines rendered, RTX 3080. Twice a second a mesh arrives, and two seconds later it leaves again:

| | median | 99 % |
|---|---|---|
| nothing arrives | 7.21 ms | 8.49 |
| 4,900 triangles, three pictures of 1024 x 1024 | 7.29 | 8.57 |
| 90,000 triangles | 7.33 | 8.51 |
| 90,000 and three pictures | 7.38 | 8.56 |
| 400,000 and three pictures | 7.44 | 8.64 |

These are the times of the card. By the clock, 400,000 triangles did leave a trace at first: 10.4 ms instead of 8.5 for the slowest frame in a hundred. The threads that cut up the mesh took the processor's cores away from the one that draws. Since they step back behind it, it is 8.9 against 8.7.

One thing is missing in this measurement. The room asked for was so large that the world had to do without its table of triangles, which may have 8,388,608 entries at most. So those entries were not copied, 96 bytes for each triangle. In a frame it is one MiB at most either way, but a mesh would take more frames to arrive.

**Compacting.** How large a structure will be is not known beforehand, only how large it can be at most. So it is built in borrowed memory first, the card says how large it has become, and a copy without the gaps moves to where it stays. For the night lane that makes 37 MiB of 80. The next piece is built in the meantime.

**Going.** A mesh may only leave when nothing of it stands in the scene. Then its room rests for some frames, like the [places](../06-moving-worlds/11-things-that-come-and-go.md) of things, since frames that are still being drawn may read it.

**With one queue only.** Not every card has a second one. Then the same pieces of work go into the picture, one in each. It takes the same number of frames, and each of them a little longer.

**What does not work yet.** Joints, movements, wind that bends, glass and water: they need tables that are made when a scene is loaded. What glows is found by chance only, like all things that come. And the textures of what arrives always come whole, not [by distance](10-textures-by-distance.md).

## In our code

A file becomes pieces, and their numbers are shifted:

{{code: src/base/arrival.cpp#arrival-pieces}}

Room that is handed out:

{{code: src/base/room.h#room}}

The way to the card, on the second queue:

{{code: src/base/meshes.cpp#meshes-send}}

And what a frame does for it:

{{code: src/base/meshes.cpp#meshes-frame}}

## Checking it

**Without a card.** The test `arrival` puts a file into the middle of large buffers full of random numbers and reads every triangle back the way a shader would. Each must be there once, in its place, not turned around, whether the file is cut into one piece or into sixteen. The test `comings` hands out room by chance over 60,000 frames and holds it against a list of who has which number.

**With one** (tests `things_gpu_arrives_*`): drum, stool, bicycle and cat are cut out of the lane into files of their own. Then they arrive in the same lane, and the picture has to have the same bits as if the lane's own things had been put there. Once more with every mesh in pieces of at most 700 triangles, and once in room that others have used before, with two files in between that are no meshes at all.

## What went wrong

**A test that was right by luck.** To compare two heaps of triangles we sorted them, and took two corners for the same if they were less than a tenth of a millimetre apart. That is no order: A can be like B and B like C, but A not like C, and then the result of sorting depends on where one begins. For a drum it went well. For a cat of 19,360 triangles it found 8758 in the wrong place, and every one of them was right.

**The lid.** The cover of a drain that arrived looked different by one step of 255 from the same cover in the lane. It was no mistake. Its pictures are worn by other things in the lane too, and [smaller versions of a picture](../02-real-scenes/11-lean-scene-data.md) are made by what it is needed for. In a file of its own it is needed for less. It is no longer in the test.

## Try it yourself

**1. How long?** A car has 90,000 triangles, 60,000 vertices of 28 bytes, and four textures of 5.6 MiB each. An entry in the table of triangles has 96 bytes, an index 4. How many frames does it take until it is on the card, if one MiB goes there in each? How long is that at 60 pictures a second?

**2. Where to cut?** A fence is 40 m long, 1 m high and has 300,000 triangles. Into how many pieces is it cut, and how long is each? What would happen to the rays if the cut ran along its length instead?

**3. Try it.** Write a script that lets a mesh arrive and leave again ten times. Watch the log: which numbers tell you that nothing has been forgotten?

### Answers

**1.** Triangles 8.2 MiB, indices 1.0, vertices 1.6, textures 22.4: 33 MiB, so 34 frames, more than half a second. Textures are two thirds of it. That is why a world has to ask for things some seconds before one sees them.

**2.** Halved until no piece has more than 100,000: four pieces with 75,000 each. The longest side is cut each time, so each is 10 m long. Cut along the length, every ray that meets the fence would have to look into all the pieces lying above each other, because their boxes would be as long as the fence.

**3.** `10 meshes arrived, 0 did not, 10 have gone`. If the room is hardly larger than the mesh, the eleventh would be refused if only one of them had not given back its own.

## Further reading

- [Textures by distance](10-textures-by-distance.md): the same way of thinking, for pictures
- Khronos, [Vulkan guide, queues](https://docs.vulkan.org/guide/latest/queues.html): what the families of queues can do
