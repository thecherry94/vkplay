# A hamlet one can walk into

## Why

From the meadow one sees a hamlet in the valley, a church and some roofs, thirty pixels high. A track leads there. Whoever follows it for ten minutes wants to arrive somewhere.

What stood there were eighteen boxes with a roof and black holes for windows, in the middle of a field of wheat. That is enough for thirty pixels. At the garden gate it is not a poor house but no house at all.

{{figure: figures/07-hamlet-road.png}}

    make_land fresh assets/made/land
    vkplay --model assets/made/land/land.gltf --camera @@ROADPOSE@@ --size 960x540 \
        --set time_of_day=15.5 --set day_of_year=170 --set day_speed=0 --set clouds=0.3 --set haze=0.2 --set cloud_shadows=1 --set exposure=1 --set auto_exposure=1 \
        --set renderer=2 --set upscaler=3 --set quality=1 --frames 60

## The idea

**A house is a list of parts.** There are 35 different windows, with frame, glass and a curtain behind it, and they stand in 280 places. Four panels make every fence, three pieces every hedge. The same holds for shutters, doors, steps, gutters and a metre of eaves. What a house has for itself is only its walls and its roof, and even those are shared by all houses of its kind.

**A farm is a plan.** Not a house was put down by hand. Four drawings say where in metres, counted from the edge of the way, a house stands, a barn, a garden, where gravel lies and where wheels go. Each drawing can be turned over like a sheet of tracing paper. Four plans, seven houses and three barns make fifteen farms, and no two look alike.

**The ground asks the plan.** Everything that grows asks one question of the place where it wants to stand: what are you? A field, a meadow for cows, a lawn, gravel, a bed, the floor of a house. The answer is worked out from the plans, so wheat stops where a farm begins, and nobody has to draw where it stops.

## The details

**A wall with holes.** A window does not lie on a wall, it sits in it, eleven centimetres deep. That shadow at its edge is what makes a wall thick. So walls have holes. All edges of all holes are drawn through from one side of the wall to the other, and each field of that grid is a rectangle or nothing. That makes more triangles than needed, but neighbours always share their corners. If a long edge met two short ones, a ray could slip through between them, and one would see a point of light in a dark wall.

{{code: tools/land/houses.cpp#walls}}

**A roof is teeth.** Tiles lie on each other, so a roof has steps, 16 centimetres long and two high. They are real here, one long tooth for each row. Single tiles are painted. Old rafters give way: the ridge hangs through by a few centimetres, and this is what tells an old roof from a new one at two hundred metres.

{{code: tools/land/houses.cpp#roof}}

**Behind the glass.** A room behind each window would be a waste. Behind the pane, 6 centimetres deep, hangs a picture: a curtain, a blind, a plant on the sill, darkness. Since it lies deeper than the glass, it moves against the frame as one walks by. The pane itself mirrors the sky, and what one sees of a window by day is mostly that.

**The plan.** This is all that a farm is, and one line of it is one thing that stands there:

{{code: tools/land/farm.cpp#farm}}

Its ways are more than drawing: gravel stays bare where wheels and boots go, and grass comes back where they do not. So the yard has a middle and corners, and one sees where the barn door is by looking at the ground.

**What are you?** The question is asked a few hundred thousand times while the land is made: for each square of meadow, wheat, lawn, for each tuft.

{{code: tools/land/farm.cpp#ground-at}}

**Fine where people walk.** As in the [open land](04-open-land.md), fineness goes by ways and not by the camera, and the road and one yard are ways now. Within six metres grass is laid in squares of one metre; beyond, in squares of two, four or eight, thinner and with wider blades. Here one finds out what the smallest squares cost: each is an object for the card, and a hamlet full of edges is full of small squares. A size of two metres between those of one and four took 3,500 of them away.

**Things that hang.** Wind lets everything lean that stands: the higher, the further. Washing stands on its head. Its upper edge is held, and its lower edge goes along. So a piece of cloth is a plant that grows downwards, and the pass that leans plants needs one line for it: the axis points down, and the wind goes by how long it is, not by its sign. It swings after the gust like a pendulum of 1.3 metres, later than the grass and earlier than a lime ([Wind over land](../06-moving-worlds/09-wind-over-land.md)).

**Nothing to read.** On the board beside the lime hang four sheets of paper with grey lines, the bus stop has a timetable of grey lines, and the stones in the churchyard are blank. A name would be somebody's.

## In our code

| What | Where |
|---|---|
| All parts, in one list | {{file: tools/land/home.h}} |
| Houses and barns | `tools/land/houses.cpp` |
| Farms: plans, ground, gardens | `tools/land/farm.cpp` |
| The church and the square | {{code: tools/land/church.cpp#church}} |
| Fences, hedges, walls, beds | `tools/land/around.cpp` |
| The road, its verge and its patches | `tools/land/road.cpp` |

`make_land` also writes `steam.txt` (smoke from two chimneys), `people.txt` (two cats) and `hamlet.txt`, a walk through a garden and a yard to the door of the church.

## Checking it

A person who builds puts things down wrongly in ways that no arithmetic notices. So `check_land` asks of the hamlet what somebody would see:

{{code: tools/check_land.cpp#farms}}

- 688 things stand on something, and 441 windows and doors have a wall on both sides, a hand's breadth away;
- no wheat stands in a yard, and nothing grows on the road;
- the walk of `hamlet.txt` is free, 30 centimetres to each side, through both gates of the garden;
- no square of meadow is missing between a farm and its field.

Each has a damage that must be noticed: `hangs`, `no_wall`, `sown`, `gate_shut`. The tests are `land_check_catches_*`. That cloth hangs is asked by the test `sway` (mistake 861).

@@COST@@

## What went wrong

**A field up to the door.** On the first farm wheat stood one step from the wall of the barn, because fields knew nothing of farms and only kept clear of houses. No farmer sows where the cows come out. Now a belt of thirteen metres around each farm belongs to grass, and between it and the last row of corn `check_land` found the next fault: gaps of one metre, where the field said it had ended and the farm said it had not begun.

**A gate that was open and yet in the way.** The first gate stood open by 62 degrees, which looks open. `gate_shut` was to prove that a closed one is noticed; the check complained about the open one. A wing of a metre that leans into its own gateway leaves 63 centimetres. Gates stand open by 84 degrees now.

**Church windows with a dark corner.** The stone around a pointed window is a fan of strips from the arch to the edge of the hole. No strip ends exactly in the upper corners, so both were cut off, and one looked past the stone into the wall: a small brown triangle at each window. From the meadow nobody could have seen it, from the churchyard it was the first thing. Each corner has a stone of its own now.

**Hedges cut with a saw.** A hedge is made of pieces of one and a half metres, dark inside. Wherever one ended one looked into it, at a flat black board. It has ends now, a hand's breadth of leaves that look along it.

**Houses with their back to the street.** Rooms look to the yard, so walls at the back got few windows, and by chance some got none. In a street half of the houses stand with their back to it: a white sheet twelve metres wide. Fewer windows are left out now.

**A film that had to wait.** Laths, slats and rows of tiles are the kind of pattern that flickers when somebody walks past, so they were to be filmed before twenty more fences were built. The card was busy, and the fences were built first. All of them come from four panels, so one place would have had to change. In the film each lath stays a lath from frame to frame.

## Try it yourself

@@TRY@@

## Further reading

- Pascal Müller, Peter Wonka, Simon Haegler, Andreas Ulmer and Luc Van Gool, "Procedural Modeling of Buildings", 2006: houses from rules
- Yoav Parish and Pascal Müller, "Procedural Modeling of Cities", 2001
- Khronos, [EXT_mesh_gpu_instancing](https://github.com/KhronosGroup/glTF/blob/main/extensions/2.0/Vendor/EXT_mesh_gpu_instancing/README.md)
