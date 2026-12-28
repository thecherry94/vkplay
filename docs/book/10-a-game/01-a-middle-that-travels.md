# A middle that travels

## Why

A game in space has distances that no scene of ours ever had. The Earth is 150 million kilometres from the sun. A ship in between has to fly past a rock at a distance of ten metres, and nothing may tremble.

The graphics card counts with numbers of 32 bits. Such a number has 24 binary digits, wherever its point stands. Close to zero they are finer than anybody needs. At 4 km from the middle of the world
neighbouring numbers are half a millimetre apart, at 50 km 4 mm. At the distance of the Earth from the sun it is 16 *kilometres*: there is no place between here and there.

## The idea

**Count twice.** The game counts with 64 bits, from the middle of the star system. There the gap between neighbours is 0.03 mm, also beside the Earth. The picture counts with 32 bits, from a middle that lies close to the ship. What is close to the ship has small numbers, and those are
fine. What is far away has coarse ones, but it is far away: at 50 km a pixel of a screen with 1440 lines covers 40 metres, and the numbers are 4 mm apart.

**The middle has to come along.** One could put it into the ship and keep it there. Then the ship would stand still, and every rock would move past it in every frame. All tables of the scene would have to be written anew each time. So the middle rests instead, and jumps to the ship when that has gone
2 km. At 300 metres a second that is every seven seconds.

**Nobody may see the jump.** In that one frame everything gets another place: things, lamps, and whoever looks. All by the same amount, so the picture is the same. But a picture of ours is made from many frames. What has been learnt about the light at a place on a wall is looked up in the frame before, and for that one has to know
[where that place was](../05-real-time/01-motion-and-history.md). So whatever is remembered of the frame before has to jump as well. If that is forgotten, the whole world seems to have flown past at 2 km in a sixtieth of a second.

## The details

**Whole metres.** The jump goes by whole metres. A sum of two numbers of 32 bits is exact when the result needs no more than 24 digits, and whole metres add no new digits at the fine end. A place that was good to a tenth of a millimetre stays so.

**A tree that leans as a whole.** Rays find things through [a tree of boxes](../03-first-rays/01-acceleration-structures.md). It is dear to build and cheap to correct: a refit keeps who is whose neighbour, and only moves the boxes. Usually that is bad for a tree in which things
[come from afar](../06-moving-worlds/11-things-that-come-and-go.md), since old neighbours stay neighbours over a large distance. Here everybody moves alike, so the neighbours are still the right ones, and a refit gives as good a tree as before.

One thing is easily overlooked. A place where nobody stands any more is still in that tree, with a mark that no ray sees it. It has to jump too. Otherwise its box, and every box around it, reaches from the old middle to the new one.

**What rests, what moves, what waits.** What moves is written anew in every frame anyway; only its place a frame ago has to jump, since the difference of the two is its movement. What rests is written once, all rows in one copy. And somebody who has been told to come, but is not there yet, has a place in the old numbers.

## In our code

Whoever writes a scene says where it looks from, in {{code: src/base/scene.h#scene-view}}, and `shifted` is the jump. The frame loop then moves the camera it remembers:

{{code: src/base/camera.cpp#shifted}}

The old view is worked out from the new place. To add the jump to the old matrix would be shorter, but there two large numbers would have to cancel each other.

`Stage::shift` tells the things and the lamps. The things that come and go keep, for every place, who stands there and where, and move all of it:

{{code: src/base/comings.cpp#shift}}

{{code: src/base/comings.cpp#shifted-rows}}

## Checking it

`test_stage shift` lets a camera travel past four drums by night, lying a little on its side, beside two lamps. One drum travels, one goes and comes back. In frame 20 the middle jumps by 2.3 km, or it does not. Up to that frame both films are the same, bit for bit. After it, 9 of 57,600 pixels in the worst picture
differ by more than 8 steps of 255: a ray that just hits an edge in one film just misses it in the other, since the last digits are rounded differently.

Three mistakes show what the test can see. What moves keeps its old place of a frame ago (`break=1010`): 207 pixels. The lamps stay behind (1011): 734. What rests stays behind (1012): 791. Two further tests ask the frame loop itself (`gpu_drive`) and the motion vectors (`motion_on_cpu`), also upside down.

**What it costs**, measured on the RTX 3080 at 2560x1440, with 5,000 things at rest up to 40 km away and 60 that move: a frame takes 4.07 ms in the mean, one with a jump 4.93. That is once in seven seconds, and no more than frames differ by themselves: without any jump one in a hundred takes longer than 4.8 ms.

## What went wrong

**A test that saw too little.** The first version of the film had a rope as the thing that moves, seen from six metres, in the sun, with a weak lamp. Both films looked alike, and so did those with the mistakes 1010 and 1011. The rope was a few pixels wide and the lamp did nothing beside the sun. Only by night, closer up and with a drum did 1010 show.
1011 still did not: the film told the lamp in every frame where it was, and so repaired what the mistake had broken. Now there is a second lamp that is put down once and never spoken of again.

**Drums that were red below and blue above.** In the picture with 5,000 drums all those below the middle of the world were rusty. That was no mistake of the jump. [Used things](../05b-air-fire-water-glass/06-used-things.md) get a dark foot where they stand on the ground, and a thing that comes later believes that the ground is at height zero. In space there is no ground, so models for it carry no age.

## Further reading

- Chris Thorne, *Using a Floating Origin to Improve Fidelity and Performance of Large, Distributed Virtual Worlds* (2005): gave the idea its name.
- [Emulating double precision on the GPU to render large worlds](https://godotengine.org/article/emulating-double-precision-gpu-render-large-worlds): the other way, as the Godot engine takes it. Each place becomes a pair of numbers, and every shader has to know.
