# A mine out of formulas

{{figure: figures/10-mine.png}}

## Why

The second place in our star system had to be everything that the first is not. Kestrel is light, clean and turns. The mine is an asteroid of 900 metres that is being eaten: a pit in terraces, a drill that hangs into it from a crown of girders, a refinery, houses, a pier. And one wants to fly into the pit, between the beams, without running into something one does not see.

## The idea

**A rock is one number for each direction.** Stand in its middle and look around: how far is it to the surface? A formula answers. It takes a ball, adds some layers of noise for bumps, and some bowls with rims for craters.

**Digging is the smaller of two numbers.** The pit is a second formula of the same kind: far out at its rim, deep on its axis. Wherever its ground lies below that of the rock, somebody has dug. Because it also says *that* somebody has dug, the fresh rock gets a material of its own, and thin sheets of ore show where the pit has cut them.

**Terraces are a staircase.** Take the depth in steps of 24 metres and keep the whole ones: walls and roads. Add one step for each round about the axis, and the roads wind down as a real mine's do. One step for a round, not a third of one: only so does the end of the round meet its beginning.

{{code: tools/space/mine.py#pit}}

## The details

**Triangles where they are needed.** We begin with a die of 20 sides and cut every edge that is too long: 7 metres in the pit, 15 elsewhere. Both neighbours ask the same question about the edge they share, so they always agree, and no gap opens.

{{code: tools/space/mine.py#finer}}

**What is felt is measured.** Kestrel's shape is written down twice, once for the eye and once for the rules. For a bumpy rock full of girders nobody wants to do that. So the way of the [ships](02-rules-that-tell-what-happened.md) serves here too: a program goes through the finished model and stores for each cell of 8 metres how far it is to the nearest surface, one byte each, negative inside. The file has 3.6 MB. Whoever flies, shoots or steers asks it.

Between the cells the distance is mixed from eight of them. That mixture may say a little too much, and whoever goes on by "as far as nothing can be in the way" then ends up inside. So a ray trusts only seven tenths of what it hears.

**Lattices are solid.** A beam is 2.6 metres thick, and a cell has 8. The program that measures lets something like water pour in from outside, which keeps 7 metres away from every surface: between the beams of a girder it does not get through. No ship would either.

**Nothing has any weight.** Our first pit was full of yellow diggers, and Philipp asked whether they made sense there. They did not. On a rock of this size a machine of 100 tons presses on the ground like four kilograms, and with its first bite it would push itself off into space. So whatever works here has to hold on, or fly:

- Walkers with six legs, whose feet are drilled into the rock. Their up is wherever the rock ends, so they stand on walls as well.
- Cutters with two drums, on rails that are bolted along the terraces.
- Ships that hover and cut with light. Another ship holds a mouth of 24 metres into the stream of pieces, since nothing falls down.

{{figure: figures/10-mine-work.png}}

The pieces are remembered nowhere. Each has a number, and from that and the clock follow when it broke off, where the light met the wall at that moment, and how far it has come.

{{code: src/scenes/space/mine_shown.cpp#teams}}

The light goes to and fro along the wall, so the program that builds the mine keeps that strip free of machines.

**What else moves** is not in the file either: five barges that fetch ore, each through its own gap between the spokes of the crown; gas that burns off; the glow of the hole, sparks and dust out of it. All of it follows from the clock.

## In our code

`tools/space/girders.py` is what large things are built from, `mine.py` and `station.py` build with it. `tools/space/hulls.py` measures. `Station` in `src/game/sim/station.h` is either Kestrel or whatever has a `shape`. `src/scenes/space/mine_shown.*` is what goes on there. `--set visit=5` to `7` looks at it from close by, `--set begin_at=1` begins there.

## Checking it

`mine_is_what_is_felt` sends 60,000 rays at what is seen and at what is felt. Nine in ten of those that hit both end within a metre of each other. 1.5 % meet a thin mast that nobody feels. If the picture is moved by ten metres, the test notices (`mine_break_moved`). `game_station` lets three ships crash into the rock and the pit: none gets in. `space_steering_and_marks` follows each barge for its whole way: none comes closer to the mine than 15 metres.

It does the same for the ships that cut: there is always a wall before their light, 40 to 90 metres away, and no barge comes through.

At 2560x1440 a frame before the pit takes 4.3 ms, and 4.6 ms in it, on an RTX 3080. In front of Kestrel it is 4.2.

## What went wrong

**Diggers on wheels**, as told above. Every check was green, and it took a person to ask.
**A die.** The first picture showed magnificent machines around a rock with 20 flat sides. The loop that cuts edges stops when fewer than 40 are too long, and a die has only 30.

**No end.** With that repaired the program ran for minutes. The roads wound down by a third of a step each round, so there was a cliff where a round closes. An edge across a cliff stays too long, however often one cuts it. Now the cliff is gone, and an edge that is short as seen from the middle is not cut any more.

**Shards.** In the first pictures from inside the pit dark thorns stuck out of the sunny walls: 19 triangles that looked the wrong way, and some 60 that nearly did, because a wall was steeper than a triangle is wide. The height is a mean over five metres now, and corners that still stand out are pulled to their neighbours. None is left.

**A barge in the rock.** The barges turned round so close to the ground that their sterns were 3 metres inside. Nobody would have seen it in a picture from outside. The test did.

## Further reading

- J. C. Hart, *Sphere Tracing* (1996), for going along a ray by distances.
- P. Felzenszwalb, D. Huttenlocher, *Distance Transforms of Sampled Functions* (2012), for measuring distances one axis after the other.
