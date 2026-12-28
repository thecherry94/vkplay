# Worlds that grow

## Why

A planet used to stand in the sky of our fight: one, always at the same place, always as large. Whoever travels through a star system sees something else. A dot beside the sun becomes a disc, the disc gets craters, and at last it fills half of the picture. There is no moment at which one may load anything, and none at which a picture is exchanged for a better one.

## The idea

**No model.** A planet of 6,400 km with details of a kilometre would need a hundred million triangles, and the same planet from far away none at all. But a ball is easy to meet for a ray, and what its ground is like can be worked out where the ray meets it: from noise, which gives the same answer for the same place each time. So a world is a few numbers: direction, size, kind of ground, a seed.

**Only what a pixel can show.** Noise comes in layers, each twice as fine as the one before. A pixel covers a piece of ground, and layers finer than that piece are left out. Far away three layers are enough, close by there are eleven. So a moon that is one pixel wide costs next to nothing, and a world that fills the picture costs the same from any height.

**Said anew in every frame.** The game knows its system in numbers of 64 bits. For each frame it works out in which direction each body stands and how large it looks. That small list is all the renderer gets.

## The details

**The nearer one hides the farther.** Bodies are drawn one over the other, the farthest first. What counts is the distance, not how large something looks: a small moon before its large planet belongs on top.

**Craters.** The ground lies in a grid of cubes, and in most of them floats a ball. Where the ground cuts a ball there is a crater: a bowl, a rim, a slope that runs out. Seven sizes of cubes, each a third of the one before. The same formula also tells how steep the ground is, which is all that light has to know.

{{code: src/base/shaders/space_eyes.slang#craters}}

**It is no sky.** Our [upscaler](../05-real-time/01-motion-and-history.md) builds each picture out of many, and asks for every pixel where that place was a frame ago. To it the sky is infinitely far away: it moves only when somebody turns his head. A world that one flies to moves otherwise. Its middle stands still, its edge runs outwards. So each pixel of it tells how far its own piece of ground has come:

{{code: src/base/shaders/space_eyes.slang#body-motion}}

**Its light follows.** A planet beside a ship is a lamp, half a sky wide. That light is a picture of all directions, and to make it takes about 30 ms on one thread, as long as eight pictures. So another thread makes it, whenever a body has moved by two degrees or grown by a twentieth, and the frame in which it is ready copies it into whichever of two buffers nobody reads. No frame waits for it.

**The sun sets.** Behind the edge of a planet the sun does not go out like a lamp. Its disc is half a degree wide, and what is left of it shrinks as the edge moves across. Where there is air, it turns red first.

{{code: src/base/space_bodies.cpp#sun-left}}

## In our code

| File | What |
|------|------|
| `src/base/space_bodies.*` | the list, and what follows from it: order, sunset |
| `src/base/shaders/space_eyes.slang` | how a body looks: seas, rock, gas, ice, air, a ring |
| `src/base/space_sky.*` | the same, coarser, as light |
| `src/base/space_live.*` | that light while somebody travels |

## Checking it

`space_bodies_on_cpu` asks for numbers that anybody can look up: our own Moon, seen from the Earth, is 0.518 degrees wide. `space_sky` holds a white plate towards a planet and compares what it gets with what its disc must give, once with the large picture and once with the small one; a moon of two degrees gives 0.000663, and the calculation for a white ball says 0.000651. `stage_gpu_bodies` draws a moon before a planet and another one beside them, and asks for each pixel which of them it must show.

On the RTX 3080 at 2560x1440 the pass that draws the sky took 0.14 ms in the middle of a whole trip, and 0.6 at most.

## What went wrong

**Sorted by size.** The first version drew the smallest-looking body first, on the thought that what looks small is far away. A moon in front of its planet would have vanished behind it. The test for the order had been written with the same thought, and passed.

**Craters in ink.** At first every crater had a black outline. Their walls were as steep as in a cup, and a steep wall that turns away from the sun is black. Real ones are five to ten times as wide as deep. With a third of the slope they looked like the photographs.

## Further reading

- Ken Perlin, *Improving Noise* (2002).
- Inigo Quilez, *Value noise derivatives*: how to get the slope of noise together with its height.
