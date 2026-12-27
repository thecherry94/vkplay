# What grows follows whoever walks

## Why

Our [land](04-open-land.md) had grass where we thought that somebody would walk: along the track, around the hamlet, beside the roads. The fields between them were a green sheet. Nobody could have grass everywhere, or so we said, since even these strips were 107,000 squares of plants, a third of all objects in the land.

{{figure: figures/07-grows.png}}

    vkplay --model assets/made/land/land.gltf --camera -272,-41.22,-430,90,-5 --size 1280x720 --frames 90 \
        --set renderer=2 --set upscaler=3 --set quality=3 --set local_tone=0.4 --set time_of_day=15.5 \
        --set day_of_year=170 --set day_speed=0 --set clouds=0.3 --set haze=0.2 --set cloud_shadows=1 \
        --set wind=1 --set exposure=1 --set auto_exposure=1 --set bloom=0.05 --screenshot grows.png
    (as above, with) --set grow=0        what was there before

But whoever leaves the track stands on that sheet after a minute, and an engine for games cannot know where somebody will walk. The other way round is cheaper *and* better: plants only stand where somebody is, and there they always do.

## The idea

**A map says what grows, and the camera decides what stands.** The map has one number for each square metre: meadow with sorrel, wheat, nothing. Around the camera it becomes plants, in squares of 1 metre close by, of 4 and of 8 further out, each larger one with fewer and broader blades. After 300 metres they end, and the painted land goes on, as bright as they are.

**The same place, the same blades.** Which of a kind's squares stands somewhere, and how it is turned, follows from the number of its place and from nothing else. Whoever comes back finds the flower they saw, though it has been away meanwhile. Nothing about it has to be remembered.

**Only distance counts, never where one looks.** Games that draw their grass leave out what is behind the camera. Our rays go everywhere: into shadows, puddles and windows. So everything within reach is there, once, for all rays.

## The details

**From large to small.** The land is divided into squares of 8 metres. Is one further away than 90 metres, and does the same thing grow on all of it? Then it stands there as it is. If not, it is divided into four, and each of them is asked the same with 45 metres, and at last into single ones. So none overlaps another and none is missing, however ragged the edge of a field is, and roads stay free.

{{code: src/base/growth.cpp#growth-squares}}

**One kind of small square.** Beside the track there had been three, with fewer blades from 5 metres on, and again from 12. As long as they lay still nobody saw it. When they travel with the camera, everybody does: in a film in which only the squares moved, that change was seventeen times as visible as what is *just* visible. At 45 and 90 metres it is two. So there is one kind up to 45 metres. No fading from one to the next: it would need both at once.

**Where corn and grass meet** both keep their edges in single metres up to 90 metres, not only to 45. A field of wheat ends in a wall, and from most sides that wall is dark. If the squares before it or in it end a metre earlier than a moment ago, a dark band gets wider or narrower, and that is seen from far away. A border between two meadows is not.

**From above** distance counts as well, not only the way over the ground. Whoever flies sees where one size of square ends and the next begins, as a patch that travels along below them. So the fine ones draw in as one climbs, twice as fast as the distance alone would ask for, and at 48 metres only the largest are left.

**Its feet on the ground.** The map knows no heights. They come from the triangles of the ground that is drawn, for the middle of each square and for its slope, so a meadow stands on what one sees. The ground has 405,000 triangles, most of them in the ruts of the track, where some are a centimetre wide. A grid of 8 metres finds the right one, and where it has more than 24 in a cell, a second grid within that cell.

{{code: src/base/growth.cpp#growth-ground}}

**A step.** The squares are chosen for a point that follows the camera in steps of half a metre, or of what it covers in a tenth of a second, if that is more. In between nothing is done. A step on foot changes about 120 squares of 13,000. To find out which ones takes 5 to 7 milliseconds, as long as a whole picture may take, so another thread does it. Its answer is always handed in 0.04 seconds after the question, even if it was ready before: then the same walk gives the same film, on every computer. Only in a window no frame waits, whatever happens. If the answer is late, the squares are late, and nobody sees that. A late frame is seen by everybody.

{{code: src/base/growing.cpp#growing-step}}

**Coming and going** is not a matter of grass. [Things that come and go](../06-moving-worlds/11-things-that-come-and-go.md) have reserved places, 20,000 for what sways here, and changes are collected. A place needs 13,000 of them on an average and 18,887 at most: `check_land` looks for the greediest one.

**Small things.** Stones in the ruts, tufts beside a wall, straw: 51,000 of them, each put there by hand or by a rule that knows the wall. They cannot come from a map with a number for each metre. So they are a list, sorted by pieces of 32 metres, and each says from which distance on nobody will miss it: 30 metres for a pebble, 110 for a tussock along a wall.

**The map in memory.** Three by three kilometres would be nine million numbers. But it consists of pieces of 32 metres, and one that has a single kind is a single number: half of them are. Its heights and the direction in which rain has laid the grass are coarser, every 4 and 8 metres. With the list of small things that makes 9.0 MB.

{{code: src/base/growth_map.h#growth-kind}}

## In our code

`make_land` asks the same rules as before what grows where, but writes down the answer instead of an object (`tools/land/growth.cpp`). What it writes, `land.growth`, lies beside `land.gltf`, and nothing in it is believed:

{{code: src/base/growth_map.cpp#growth-problem}}

`growth.h` turns map and place into a list of squares and has no idea of graphics cards. `growing.h` hands in the difference to the step before.

## Checking it

- `growth`: the choice of squares, on a made-up map with roads, fields and corn that lies askew. For some thousand spots around many places: is there exactly one square where something grows, and none where nothing does? Mistakes 911, 912, 914 and 919: a large square stays when it is divided; large ones ask only for their middle; feet do not follow the ground; which blades stand there depends on the way. And damaged files are refused.
- `land_*`: `check_land` puts up all that the map says between the meadow and the hamlet, a square for each metre, and then asks what it always asked: is there a hole in the meadow, does grass stand in a stone, is a door overgrown?
- `growing_gpu_*`: somebody walks through a small scene, and somebody else has stood at the end of that way from the start. Both pictures are the same, bit for bit. 915: what goes stays there; 916: whoever stays is taken for somebody else.
- `grows_selftest_*`: a real window on a screen that nobody sees. The choosing is held up until five frames have asked for it in vain (917). No frame may have waited, and when somebody has stood still for a while, the squares are those that a run without a window has at that place. 918: the window waits after all.
- `tools/measure/growing.py`: does one see it? The strictest test there is: the camera rests, no wind blows, and only the squares travel (`grow_drift`).

**What it costs**, on the RTX 3080 at 2560×1440, 960×540 of it rendered, in ms. The land before had its squares beside the ways only, and there both cameras go. Four rounds of 600 frames for each number, old and new in turns:

| | on foot, before | on foot, now | by car, before | by car, now |
|---|---|---|---|---|
| median | 8.00 | 7.38 | 8.18 | 7.70 |
| 99 of 100 frames below | 9.2 | 8.6 | 11.4 | 11.6 |
| a frame in which squares change | | 7.95 | | 8.26 |

It is faster because the top level has more than a third fewer entries, and because the finest of the old squares are gone. The card holds 160 MiB less. In the open field, where there had been nothing, a frame costs 6.9 instead of 5.1 ms (1920×1080, 960×540 of it rendered).

## What went wrong

- **The tests looked where the grass was.** All of our films had been made beside the track. The pale mint of the valley, the corn like snow from above, the flicker at 5 and 12 metres: everything was there before, and nobody had stood in a place where one sees it.
- **27,000 instead of 13,000.** Where a square of 8 metres does not fit it is divided, down to single metres, also 250 metres away. Along the edges of the fields these small ones were more than all others together. Now nothing is divided that far from halfway between 45 and 90 metres on; an edge may end up to three metres too early there, over land that is painted in the same colour.
- **A strip without grass at each door.** Between a wall and a gravel yard one metre was left, and the map said "meadow". From the inside it looked like a door that nobody has opened in years. `check_land` found it, since it asks for free doors; the old land had gravel there by chance.
- **A field that was right from three sides.** Far wheat became a dark green slab when one looked against the sun, though its light had been measured. The test had asked for green only ([How bright is a field?](04-open-land.md)).
- **The dark front of a field.** In the strictest film one strip was still nine times as visible as what is just visible, when all the rest had gone quiet: where a meadow meets wheat. Two guesses were wrong. It was neither the wheat's colour nor the wheat's edge, but the grass before it, which got thinner and showed more of the shade behind.
- **The culprit that was none.** Some runs had single frames of a tenth of a second and more, and the old land seemed to have none. The thread that chooses was the natural suspect. So the program learned to say where a slow frame has spent its time (`frame_stamps.h`), and old and new took turns: all of them stood inside the graphics driver, no frame had waited for the squares, and the old land had one as well.
- **Runs that changed their numbers.** First what rests was reserved, then what sways, so said the list, but the model sorts its objects the other way round. Each square was offered to a run for stones and politely refused, and the picture showed bare earth.

## Further reading

- [Rendering Dense, Dynamic Forests](https://github.com/NVIDIA-RTX/Whitepapers/blob/main/blogs_demos/forest_blog/README.md), NVIDIA 2026: plants scattered around the viewpoint, the same ones at each visit, with rays.
- *GPU-Based Procedural Placement in Horizon Zero Dawn*, Jaap van Muijden, GDC 2017: painted maps, and what stands there follows from them.
