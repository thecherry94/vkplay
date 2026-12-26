# A hamlet one can walk into

## Why

From the meadow one sees a hamlet in the valley, a church and some roofs, thirty pixels high. A track leads there. Whoever follows it for ten minutes wants to arrive somewhere.

What stood there were eighteen boxes with a roof and black holes for windows, in the middle of a field of wheat. That is enough for thirty pixels. At the garden gate it is not a poor house but no house at all.

{{figure: figures/07-hamlet-road.png}}

    make_land fresh assets/made/land
    vkplay --model assets/made/land/land.gltf --camera -209.9,-44.35,-773.38,-87.4,0 --size 960x540 \
        --set time_of_day=15.5 --set day_of_year=170 --set day_speed=0 --set clouds=0.3 --set haze=0.2 --set cloud_shadows=1 --set exposure=1 --set auto_exposure=1 \
        --set renderer=2 --set upscaler=3 --set quality=1 --frames 60

## The idea

**A house is a list of parts.** There are 35 different windows, with frame, glass and a curtain behind it, and they stand in 280 places. Four panels make every fence, three pieces every hedge. The same holds for shutters, doors, steps, gutters and a metre of eaves. What a house has for itself is only its walls and its roof, and even those are shared by all houses of its kind.

**A farm is a plan.** Not a house was put down by hand. Four drawings say where in metres, counted from the edge of the way, a house stands, a barn, a garden, where gravel lies and where wheels go. Each drawing can be turned over like a sheet of tracing paper. Four plans, seven houses and three barns make fifteen farms, and no two look alike.

**The ground asks the plan.** Everything that grows asks one question of the place where it wants to stand: what are you? A field, a meadow for cows, a lawn, gravel, a bed, the floor of a house. The answer is worked out from the plans, so wheat stops where a farm begins, and nobody has to draw where it stops.

## The details

{{figure: figures/07-hamlet-gate.png}}

    (as above, with) --camera -73.03,-40.08,-690.11,-41.7,-8

**A wall with holes.** A window does not lie on a wall, it sits in it, twelve centimetres deep. That shadow at its edge is what makes a wall thick. So walls have holes. All edges of all holes are drawn through from one side of the wall to the other, and each field of that grid is a rectangle or nothing. That makes more triangles than needed, but neighbours always share their corners. If a long edge met two short ones, a ray could slip through between them, and one would see a point of light in a dark wall.

{{code: tools/land/houses.cpp#walls}}

**A roof is teeth.** Tiles lie on each other, so a roof has steps, 16 centimetres long and two high. They are real here, one long tooth for each row. Single tiles are painted. (Only the slates of the church have no teeth; see below.) Old rafters give way: the ridge hangs through by seven centimetres, and this is what tells an old roof from a new one at two hundred metres.

{{code: tools/land/houses.cpp#roof}}

**Behind the glass there is nothing.** A room behind each window would be a waste. The pane is a picture: a curtain, a blind, a plant on the sill, darkness, eight of them, on a surface that is as smooth as glass. By day one sees mostly what it mirrors. No two panes of old glass lie in quite the same plane, so each is turned by a fraction of a degree, and the sky breaks from one to the next.

**The plan.** This is all that a farm is, and one line of it is one thing that stands there:

{{code: tools/land/farm.cpp#farm}}

Its ways are more than drawing: gravel stays bare where wheels and boots go, and grass comes back where they do not. So the yard has a middle and corners, and one sees where the barn door is by looking at the ground.

**What are you?** The question is asked a few hundred thousand times while the land is made: for each square of meadow, wheat, lawn, for each tuft.

{{code: tools/land/farm.cpp#ground-at}}

**Fine where people walk.** As in the [open land](04-open-land.md), fineness goes by ways and not by the camera, and the road and one yard are ways now. Within six metres grass is laid in squares of one metre; beyond, in squares of two, four or eight, thinner and with wider blades. Here one finds out what the smallest squares cost: each is an object for the card, and a hamlet full of edges is full of small squares. A size of two metres between those of one and four took 3,500 of them away.

**Things that hang.** Wind lets everything lean that stands: the higher, the further. Washing stands on its head. Its upper edge is held, and its lower edge goes along. So a piece of cloth is a plant that grows downwards, and the pass that leans plants needs one line for it: the axis points down, and the wind goes by how long it is, not by its sign. It swings after the gust like a pendulum of 1.3 metres, later than the grass and earlier than a lime ([Wind over land](../06-moving-worlds/10-wind-over-land.md)).

{{figure: figures/07-hamlet-square.png}}

    (as above, with) --camera -79,-39.6,-768,-140,-2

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
- nothing stands before a door, and no light comes through one;
- no wheat stands in a yard, and nothing grows on the road;
- the walk of `hamlet.txt` is free, 30 centimetres to each side, through both gates of the garden;
- no square of meadow is missing between a farm and its field.

Each has a damage that must be noticed: `hangs`, `no_wall`, `sown`, `gate_shut`. The tests are `land_check_catches_*`. That cloth hangs is asked by the test `sway` (mistake 861).

**What it costs**, on the RTX 3080, 640×360 to 1920×1080 by Ray Reconstruction (`quality=3`), with wind, clouds and their shadows; the median of 300 frames, the mean of three to five runs, in ms:

| | eighteen boxes in a field | the hamlet |
|---|---|---|
| on the track, 40 metres before the first farm | 5.8 | 6.9 |
| at the gate of the garden | 6.2 | 6.5 |
| in the yard | 6.0 | 6.1 |
| on the road between the houses | 5.2 | 6.5 |
| on the square, under the lime tree | 6.0 | 7.1 |
| back from the other end of the valley | 5.4 | 5.8 |
| the walk through the meadow | 7.3 | 7.4 |

On the track, the road and the square that is 1.1 to 1.3 ms more, twice the 0.6 that had been allowed beside houses. It stays for two reasons: no place in the hamlet is dearer than the walk through the meadow one comes from, and what one pays for is grass where a flat sheet was. Take all houses, fences and sheds out of the scene and leave the grass: the square still costs as much. On the track it is 0.2 less, between the houses 0.45.

**If a slower card needs some of it back.** Two ways seemed obvious, and both were tried. Let grass along the road and in the yards get coarse at half the distance: 0.03 to 0.13 ms. Leave 40 blades in a hundred away, from twelve metres on: 0.03 to 0.12 ms, and 69 MiB of memory. So neither brings half of it back. Grass costs because it is there: a ray that enters it has to look around among blades, and whether there are a hundred or sixty hardly matters. What would bring back 0.45 between the houses is to have no houses, and the rest is only to be had with a flat lawn beside the road, painted, as the far fields are.

On the card all of the land takes 1478 MiB; it was 1260 before there was a road or a farm. Of the 950,000 triangles that have been added, the walls and roofs of all houses, barns and of the church are 140,000; grass and hedges are 370,000.

## What went wrong

**A field up to the door.** On the first farm wheat stood one step from the wall of the barn, because fields knew nothing of farms and only kept clear of houses. No farmer sows where the cows come out. Now a belt of thirteen metres around each farm belongs to grass, and between it and the last row of corn `check_land` found the next fault: gaps of one metre, where the field said it had ended and the farm said it had not begun.

**A gate that was open and yet in the way.** The first gate stood open by 62 degrees, which looks open. `gate_shut` was to prove that a closed one is noticed; the check complained about the open one. A wing of a metre that leans into its own gateway leaves 63 centimetres. Gates stand open by 84 degrees now.

**Church windows with a dark corner.** The stone around a pointed window is a fan of strips from the arch to the edge of the hole. No strip ends exactly in the upper corners, so both were cut off, and one looked past the stone into the wall: a small brown triangle at each window. From the meadow nobody could have seen it, from the churchyard it was the first thing. Each corner has a stone of its own now.

**Hedges cut with a saw.** A hedge is made of pieces of one and a half metres, dark inside. Wherever one ended one looked into it, at a flat black board. It has ends now, a hand's breadth of leaves that look along it.

**Houses with their back to the street.** Rooms look to the yard, so walls at the back got few windows, and by chance some got none. In a street half of the houses stand with their back to it: a white sheet twelve metres wide. Fewer windows are left out now.

**Wires in dashes.** Laths, slats, rows of tiles and wires are what flickers when somebody walks past. The first three stay calm in the films. The wires did not. There were four of them, each 11 millimetres thick, and in every still picture they were fine lines. At 25 metres one pixel of the small picture that is traced is five centimetres wide, so one ray in five hits such a wire. While the camera rests, the frames add up to a line. While one walks, there were four rows of dashes that crawl. Hardly any village has such wires any more: today it is one cable, four insulated wires twisted together, four centimetres thick. So there is one line now where there were four, and three rays in four hit it.

**A moiré on the church.** Slates had been given the same teeth as tiles, two centimetres high. From the churchyard, below the eaves and against the sun, one looks along the roof, and there a row is about as high as a pixel. Those two patterns, rows and pixels, made a third, herringbones as large as a window. With teeth of one centimetre it was paler and still there. Slates are thin; now their rows are only painted, and a painted picture is averaged before it is looked at.

**Doors that nobody could open.** The film of the walk ends at the door of the church. That was the first time anybody looked at it from two metres: a row of stones, the foot of the wall, ran across it as high as one's knee, and between its boards one saw the sky, since a church that nobody enters has no floor and no other side. `check_land` now looks at each door from outside, and found one more fault that nobody had seen. A plan that is turned over takes its paths and benches along, but a house is no drawing: its door stays on the side where it is. One farm had a bench before its door and a path that led to a wall. Now the house moves until its door is where the path ends.

**A hole in a wood, because a lawn had changed.** After the lawns had been made thinner, `check_land` found a gap in the grass nine hundred metres away, beside the track where the walk begins. Both had drawn their chances from one row of random numbers, first the lawns, then the track. Each has dice of its own now.

## Try it yourself

**1. Against the wind.** Behind the garden of the first farm hangs washing. Make this picture, and another one with `--set break=861`. In one of the two the washing hangs into the wind. How can one tell, without knowing where the wind comes from?

    vkplay --model assets/made/land/land.gltf --camera -56.2,-39.9,-689.8,18,-3 --size 640x360 --frames 90 \
        --set renderer=2 --set upscaler=3 --set quality=1 --set wind=1 --set breeze=1.6 \
        --set time_of_day=15.5 --set day_of_year=170 --set day_speed=0 --set exposure=1 --set auto_exposure=1 --screenshot washing.png

**2. A bench in the air.** `check_land` lifts a bench by 25 centimetres and says where. How does it know that this is wrong, although nobody has told it how high a bench has to stand? And would it notice a bench that has sunk into the ground by as much?

    check_land assets/made/land/land.gltf --catch hangs

### Answers

**1.** In the second. Leaves, grass and washing stand in the same wind, so all of them have to lean the same way. In the first picture the lower ends of the sheets go to the right, as the grass does; with the mistake they go to the left. In the shader that is one sign: what hangs has its axis pointing down, and somebody has multiplied by it.

**2.** It sends a ray down through the middle of the bench and asks whether it meets anything but the bench, down to 12 centimetres below its feet. In the air there is nothing: *a bench at (-72.0, -714.1) stands on nothing*. A bench that has sunk passes, since the ray meets the ground on its way. Many things here are meant to reach into the ground, such as posts and walls; so nobody asks that, and one has to look.

## Further reading

- Pascal Müller, Peter Wonka, Simon Haegler, Andreas Ulmer and Luc Van Gool, "Procedural Modeling of Buildings", 2006: houses from rules
- Yoav Parish and Pascal Müller, "Procedural Modeling of Cities", 2001
- Khronos, [EXT_mesh_gpu_instancing](https://github.com/KhronosGroup/glTF/blob/main/extensions/2.0/Vendor/EXT_mesh_gpu_instancing/README.md)
