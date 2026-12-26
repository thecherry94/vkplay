# Where a town ends

## Why

The [larger world](07-a-world-out-of-several-files.md) has a road that leads into the town, and whoever comes by it saw the backs of its houses: ten metres of bare wall, one beside the other, standing on bare concrete, and then hay. All of that had been built to be seen from the street. It was the back of a stage.

A real town has no such line. It frays. Behind the last houses are yards, then garages and things that have no other place, then gardens, then a house or two, then grass.

{{figure: figures/07-outskirts.png}}

    scripts/show.sh world        # makes the world at the first start
    vkplay --model assets/made/world/world.txt --camera 38.9,1.55,51,-2,1 --size 960x540 \
        --set time_of_day=15.5 --set day_of_year=170 --set day_speed=0 --set clouds=0.3 --set haze=0.2 --set cloud_shadows=1 --set exposure=1 --set auto_exposure=1 \
        --set renderer=2 --set upscaler=3 --set quality=1 --frames 60

## The idea

**Four belts, each thinner than the last.** Counted from the walls outwards: *yards*, as deep as their owner could get; a *lane* of gravel with garages, a builder's yard, pallets, a boat below its cover; *allotments* on both sides of the road; one or two *houses* among them. After 60 to 75 metres it is over.

**Dense where people walk, green where they do not.** The town has three roads and nine sides without one. At the first road everything may be looked at from three metres, at the others from fifteen. On the nine sides stands a hedge that nobody has cut for twenty years, with trees in it. It hides that the ground of the town is a plate with straight edges.

## The details

**An allotment is a farm without a house.** The [hamlet](06-a-hamlet.md) has its farms from plans: here a garden, there gravel, a gate, a fence. Four more plans, eleven metres of road each, say where a hut stands, a butt below its roof, beds, a tunnel of foil, a compost heap, three fruit trees. All that asks the ground what it is, asks these plans as well, so hay ends where a garden begins.

**Walls of another model.** The town is a file of its own, made by a program of its own, and the program that makes the land knows nothing of its houses. A door has to hang on a wall all the same. So the walls are a table, eighteen or nineteen of them for each quarter: from where to where, how far south, how high. No hand has typed it:

    check_world assets/made/world/town_1.gltf --backs

And if a house moves one day, `check_world` finds a door without a wall.

{{code: tools/land/outskirts.cpp#backs}}

**What a back gets.** Below four metres all of these walls were bare. Now each has a door with a step and a sheet of iron above it, windows with bars, pipes from the gutter with rust below their brackets, and either a roof on posts with firewood under it or a plant. The two walls beside the mouth of the street are the largest things one sees on arriving, so they got something as large: an advertisement for umbrellas that somebody has painted there long ago and that is half gone, and a climber up to the eaves beside the lighter patch where a shed has stood.

**Paint that falls off.** The advertisement is a picture with holes. What is painted twice lasts longer than what is painted once, rain takes it off from below, and flakes fall where noise is low. Where it is gone there is no brown paint: there is a hole in the picture, and one sees the wall.

**One object for eleven metres.** A clipped hedge as in the hamlet needs two objects for each metre and a half. All around three quarters that would be three kilometres. This one is a heap of 3400 leaves with a dark inside, eleven metres long, one mesh and one object, in three forms. A leaf is as large as a hand and a half; from sixty metres that is two pixels.

## In our code

| What | Where |
|---|---|
| What stands where, and the walls | `tools/land/outskirts.cpp` |
| Huts, garages, fences, pallets, the advertisement | `tools/land/yards.cpp`, one list in {{file: tools/land/outskirts.h}} |
| Plans of allotments | `allotment` in `tools/land/farm.cpp` |
| What one stands on: concrete, gravel or ground | `floor_height` in `tools/land/world.cpp` |

## Checking it

`check_world` had looked at the ground from the street to the road. Now it also asks:

- whether each door, window and climber has a wall behind it, in its own plane, a hand's breadth to both sides (45 of them at the first road);
- whether huts, garages, pallets and trailers stand on the ground (172);
- whether anything reaches into the road within seventy metres;
- how often somebody in the fields, who looks at the foot of the town, sees green instead: 92 times in 100. Without trees and hedges it is 18; before there was a belt it was 26.

The damages `off_wall`, `in_air`, `across` and `open` must each be noticed. `world_on_foot` sends six people through yards and gardens by chance, for four minutes each. Two hours of that on the finished world, and four on the way there, found nothing wrong.

The plain land, without a town, keeps every byte.

**What it costs.** By day, RTX 3080, 1920×1080 out of 960×540 paths; the mean of two rounds of 300 frames each, both worlds taking turns:

| | before | with outskirts |
|---|---|---|
| first road, 50 m before the street | 6.67 ms | 6.78 |
| first road, 15 m | 7.04 ms | 7.14 |
| a garden gate beside it | 6.42 ms | 6.59 |
| second road, 50 m | 6.36 ms | 6.82 |
| second road, 15 m | 6.47 ms | 6.87 |

The second road pays more than the first, nearly all of it for the paths. Why, nobody has looked into yet. All three roads together bring 12,000 objects, of 337,000, and 32 MiB, of 3326.

## What went wrong

**A meadow through the gravel.** A farm in the hamlet is surrounded by thirteen metres of grass, so that no wheat stands at its door. An allotment is a farm, and thirteen metres from the first ones lies the concrete of the town. So grass grew on the ground below the gravel, and its tips came through it. It looked like a green field between road and garages, and rather well. Only when somebody asked why there was nothing in that field did we see that there ought to have been no field.

**Twelve thousand objects are soon gone.** The first version had eighteen thousand, and most were weeds: grass along each fence, clumps between stones, behind walls that nobody passes. Now grass along a fence grows only where people walk, within twenty metres of a road, and the yards at the other two roads have a fifth of the weeds.

**A damage that had been moved.** `blocked` puts a kerb across the way and must be noticed. The check now looks at more of the town, so the first piece of that stone it found was no longer a kerb. Told to take a small one, it took the sill of a window, which hangs half a metre below its own origin: four times as large and put across the road, it lay under the road. Nothing had been damaged, and nothing was noticed.

**An empty town is quick.** To see what the outskirts cost, a world with them was measured against one without. It was faster than before and took 266 MiB less memory, although more stood in it. The land had been made anew and the town copied beside it, but not the three small text files in which its people, its steam and its sparks are written. So nobody lived in the new one. A number that is too good is a fault that has not been found yet.

## Try it yourself

**1. A door that has lost its wall.** Let `check_world` pull a door out of its wall, and read what it says. How far may a wall be away from the door's own plane before it complains, and why not zero?

    check_world assets/made/world/world.txt --catch off_wall

**2. How much green?** 92 of 100 looks at the foot of the town end in a tree or a hedge. The hedge is left out at one place in eight. How many looks would you expect through these gaps if there were nothing else, and what closes the others?

### Answers

**1.** *There is no wall behind a back door at −56.7, 20.4.* It allows six centimetres. The door was drawn for a wall in its plane, but climbers, pipes and signs sit a few millimetres before it, the table of walls is rounded to a centimetre, and plaster is not flat.

**2.** Twelve. Trees and bushes stand in their own rows, without regard to the gaps, and close a third of them.

## Further reading

- Thomas Sieverts, *Zwischenstadt*, 1997 (in English *Cities Without Cities*): what lies between town and land, and that nobody has planned it
