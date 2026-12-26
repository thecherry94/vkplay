# Lighter triangles

## Why

[The land](04-open-land.md) shows two and a half thousand million triangles and stores six and a half million of them. That took 1.5 GB of the graphics card's memory. A laptop has eight, and a world is more than one meadow.

So before anything is loaded and thrown away again while somebody walks, there is a simpler question: what is all that memory for? Nobody had asked it since the land was made. Each part had been right when it was written.

| MiB on the card | lane | town with its people | land |
|---|---|---|---|
| [triangles in one piece](../05-real-time/03-faster-paths.md#the-details) | 43 | 121 | **610** |
| vertices and indices | 12 | 54 | 310 |
| [trees of boxes](../03-first-rays/01-acceleration-structures.md) for the meshes | 14 | 59 | 384 |
| the tree above all objects, and their places | 0.4 | 8 | 169 |
| textures | 159 | 400 | 91 |
| lamps | 7 | 92 | 0 |

## The idea

A table that makes things faster is a **copy**. All that stands in it could be found somewhere else, only more slowly. So for each entry one may ask two questions. Is it ever read? And if it is, does it say anything that the reader does not know already?

## The details

**What nobody reads.** A path that hits a triangle wants its corners, normals and texture coordinates in one piece of 96 bytes. For a blade of grass that is no use: [the wind bends it](../06-moving-worlds/08-wind-over-land.md), and where it is now only its vertices know. The same goes for [whoever walks](../06-moving-worlds/04-skins.md). So the
shader read the 96 bytes, looked at one number in them that said *this one bends*, and went to the vertices.

Half of the land's triangles bend. They took 305 MiB, to say one bit each, and the same bit for all triangles of a tree.

There is a better place for that bit. To find a triangle the shader first asks at which entry its object begins. For an object that bends there is no such entry, and a number that cannot be one says so. Now the shader knows it before it has read anything.

**A number that must not be followed.** Until now each number in that list led to a triangle, a wrong one perhaps, but one that exists. Now there is one that leads out of the table, and a graphics card that reads there can take the whole driver down. So the shader may never forget to ask. Two things see to that: whoever makes the table
says whether such objects are in it, and the renderer then chooses the shader that asks; and before the card gets the table, the processor goes through all objects once: who bends must have no triangles, who rests must have some, and all of them must lie inside.

**What nobody needs.** Now the table had 306 MiB left in the land, and the next plan was ready: half as much for each triangle, by packing it more tightly. It would have been four hours' work. Before that we asked the second question of all tables. What is it worth?

It had been worth much. When it was made it took [a fifth off the time of all paths](../05-real-time/03-faster-paths.md#checking-it), in Sponza and in the court. Nobody had asked in the land. So the program ran with the table and without it, in turns, the only difference being who tells the path about its triangle:

@@TABLE@@

Nothing. Why? The table saves reading: one piece of 96 bytes instead of an object, three indices and three corners, one after the other. That matters while a card waits for such reads. In a large scene it waits for something else. A ray goes through more boxes on its way, each of them somewhere else in memory, and what is read at its end is a small part of
all. And where hundreds of thousands of things repeat, many have to be brought to their place by their object's matrix, so the table saves less to begin with.

So the scenes with many triangles do without, and nothing had to be packed. The border is the million that [already decides](01-a-town-out-of-one-street.md#the-details) whether triangles are drawn or found by rays. Below it the table stays.

**What had to come along.** One thing had been tied to the table: [ray cones](../05-real-time/03-faster-paths.md#the-details), which read coarser textures after a bounce. They need to know how finely a texture lies on a triangle, and that number stood in the table. Two edges of the triangle and two of the texture say it as well. So whoever asks the vertices
works it out from what he has read anyway, and the picture stays as calm as it was.

## In our code

{{code: src/base/compact_triangles.cpp#compact}}

{{code: src/base/shaders/compact.slang#compact-triangle}}

{{code: src/base/shaders/path_surface.slang#compact-hit}}

The way by the vertices, with a cone or without:

{{code: src/base/shaders/path_surface.slang#hit-surface}}

## Checking it

**The same picture, first part.** Everything that is bent was looked up at its vertices before, and is now. So nothing may change, not a single bit. The four scenes as `show` starts them, with Ray Reconstruction at 1920×1080, and the twenty short runs of `scripts/same-frames.cmake` give the same files as before, on the RTX 3080.

| MiB on the card | before | nothing for what bends | no table in large scenes |
|---|---|---|---|
| lane, with a man in a raincoat | 234.8 | 231.3 | the same |
| the dyer's court | 112.4 | 112.4 | the same |
@@MEMORY@@

**The same time.** One might hope that a shader is faster if it need not read 96 bytes for nothing. In the land the paths take 0.03 of 2.05 ms less. That is no more than two runs of the same program differ, so it does not count as a gain.

@@SECOND@@

**Both ways to a hit.** `moving_hits_bent` looks up 330,000 hits in a scene with skins, once by the vertices and once by the table. On what bends the answers are the same to the last bit, since the table sends the shader to the vertices. On the floor beside it they are not quite: its texture coordinates have
[16 bits in the vertices](../02-real-scenes/11-lean-scene-data.md) and whole floats in the table, and the colours are up to 0.004 apart.

**What must not reach the card.** `fast_rays` damages a table in five ways: an object too few, a triangle too few, one that rests and has no entry, one that bends and has some, and nobody says that something bends. Each must be refused with a sentence.

## What went wrong

**A mistake that had become dangerous.** One of our deliberate mistakes, 165, takes people as they stood when they were loaded. It did so by telling the shader that nothing bends. With the new table it would have sent every ray that hits somebody to an entry that does not exist. Now the mistake is made
earlier: the table is written as if nothing bent. The picture is as wrong as before, and every number leads somewhere. Whoever changes what is stored has to go through the mistakes as well, for they are code that runs.

**Nobody had looked.** The table was made for the lane, in which it takes 43 MiB. Bent triangles came later, 38,600 of them for one man in a raincoat, 3.5 MiB, not worth a thought. Then came a meadow. Nothing was wrong, no test failed, and it was not slow. Only a list of *what lies where* could show it, and we wrote that list for another reason.

**A plan with numbers, and still wrong.** The plan for the lighter table had a design, a measured hope (corners can be read out of the tree of boxes as fast as from a table) and a limit at which it was to be dropped. All it lacked was the simplest rival: no table at all. It took a switch that had been there for three days, and one evening in the line for the graphics card.

## Try it yourself

**1. How much for one bit?** The [man in the raincoat](../06-moving-worlds/05-somebody-walks.md) has 38,578 triangles. How many bytes did the table spend on him, and how many does it spend now?

**2. As they were loaded.** Look at this scene twice, the second time with `break=165` added. What is wrong with the bent things, and where does one see it best?

    vkplay --model assets/models/skin_scene.gltf --camera 0,1.3,2.2,0,-8 --size 640x360 --set renderer=1 --set fast=1 \
        --set time=1.3 --set samples=64 --screenshot x.png

### Answers

**1.** 38,578 · 96 = 3,703,488 bytes, 3.5 MiB. Now nothing at all. The number that says *he bends* stands in the list of where each object begins, and that list had a place for him before.

**2.** With the mistake the elbows of the bent posts are dark, and the blue post, which has turned about itself, has black stripes. Each hit takes its place and its normal from the post as it stood when it was loaded. Where the post has not moved, that is right. Where it has, the light starts inside of it or
on a side that faces away. Below the elbows, where nothing has moved, one sees no difference at all. The log tells the two apart as well: 14 triangles in one piece, and 5534.

## Further reading

- Khronos, [Vulkan Specification](https://registry.khronos.org/vulkan/specs/latest/html/vkspec.html), "Robustness": what happens to reads outside of a buffer, and why that does not help whoever reads through an address
- Luc Leblanc and Melino Conte, [Raytracing the World of Assassin's Creed Shadows](https://advances.realtimerendering.com/s2025/index.html), 2025: a whole town in 16 bytes per triangle, for light that is only looked at indirectly
