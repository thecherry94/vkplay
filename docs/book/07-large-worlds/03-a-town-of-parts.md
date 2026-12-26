# A town of parts

## Why

[The first town](01-a-town-out-of-one-street.md) was one street, 64 times. It answered a question about time and memory. But nobody wants to walk there: after the second corner one
knows that one has been here before.

A real quarter of a town has a few hundred houses. To make each of them by hand is work for years. To store each of them would take gigabytes. So a town has to be made
of **parts** that return. The question of this chapter is how often a part may return before somebody notices, and what one can do about it.

{{figure: figures/07-quarter.png}}

## The idea

What do people recognise? Those who built the large worlds of Fallout and Skyrim have a word for the moment in which it happens, *art fatigue*, and they made an observation that
helps a lot: repeated things are noticed much earlier than repeated walls. A barrel with a crack is remembered. A wall with the same crack is just a wall.

At night, in a street full of lights, it is the signs. After them come the shops, then whatever stands on the pavement, and last the windows. Nobody has ever remembered a window.

And what is expensive? Exactly the other way round. A shop full of shelves has up to thirteen thousand triangles, a wall with holes for its windows hardly more than a hundred.

So the two can be separated:

1. **What is expensive is stored once** and placed often: 14 kinds of ground floors, windows, roofs, tanks, lamps.
2. **What is remembered is never close to its twin.** For signs we make that a rule and check it.
3. **What is cheap is made anew for each house.** Every one of them has its own wall, with holes where the parts go. So the same shop stands beside other doors, under other windows,
   behind another colour.

The rest is what every builder of towns knows: give people something to walk towards.

## The details

**The plan.** Seven streets, two of them dead ends, a square, a railway that crosses. The lane of the chapters before is one of the streets, and nothing in it was changed.

{{diagram: diagrams/town-plan.svg}}

Along each line of the plan stand houses, side by side, between 4.9 and 8.6 metres wide, no two fronts in one plane. A *style* says what belongs together: an old house of
wood has two floors, laths before its windows and a roof of tiles; flats have balconies one above the other, and tanks on a flat roof. The rest is chance.

**Chance that remembers.** Chance alone does not look like chance. With 36 pictures for signs and a hundred places where they hang, the same one will hang twice in one view somewhere, and that is the place everybody looks at. So whoever
takes a sign writes down where. The next one starts at a random number, goes through all of them, and takes the first that has not been used within 90 metres. If there is none, it takes the one that is farthest away.
Shops do the same with 32 metres, the colours of walls with 21.

**A file that goes on where another one ends.** The town needs the lane, the figure that walks through it, wind and umbrellas. All of that is in a file already, 11 MB of it. The town's file does not copy
them. glTF is a text full of lists: meshes, materials, objects, each known by its number in the list. If the lane's lists come first, all of its numbers stay right without anybody understanding them. We only count how many there are, and
begin our own numbers after them. The big binary files stay where they are, and the new file names them. A town with the [real person](../06-moving-worlds/05-somebody-walks.md) in its lane is the same program with
another file to begin with.

**A window is a list of two.** Six kinds of windows, four colours of frame, and behind the glass one of 21 things: that makes several hundred windows, and 4.1 MB in the first version. But a mesh in a glTF file is only a list
of pieces, and two lists may name the same piece. So a frame is stored once, and what is behind the glass is stored once, and each window is a list of the two. The same frame in another colour is the same
corners with another material. 4.1 MB became 0.4.

**Behind the glass.** Most windows are dark. Of the lit ones most show a curtain, paper or a blind, painted. In every fourth there is a room: a box 1.5 metres deep with a lamp under its ceiling. From the street one sees the ceiling, and it moves
against the frame while one walks past. That is all it takes to believe in a room.

**Shops are lamps.** A shop is a room with real tubes in it, and a [path tracer](../04-path-tracing/02-following-light.md) does the rest. The light on the wet pavement before a laundry is the light of that laundry. We never placed a light to
make a street look good; we placed shops, and between them shutters, so that the eye can rest.

**Something to walk towards.** At the end of the cross street stands a tree, a ginkgo; the yellow leaves in the lane have always come from there. Behind it is the gate of the long street, behind that a train that waits on its bridge, and at the end a tower
with a round sign. One always sees the next one. The street lamps have hoods like umbrellas, because an umbrella mender lives in the lane.

**Where a formula ends.** Our [own shapes](../05b-air-fire-water-glass/01-a-street-at-night.md#the-details) are boxes, tubes, turned bodies and sheets with a formula. A tarpaulin over crates has none. It is where it is because it fell there. So for seven things we let cloth fall
in Blender, by a script and without a window, and keep about a thousand triangles of each.

**What the renderer had to learn.** Three things, and all are about lamps that are somewhere else.

*The end of the world.* From the roofs one looks out over a few hundred metres of other houses, and hills. Nobody will ever go there. But the [map of the rain](../05b-air-fire-water-glass/04-rain.md) and the
[regions of the lamps](../05-real-time/10-one-ray-for-all-lights.md) covered all of it, with a fixed number of squares. So a square had 0.7 metres instead of 0.25, and a region 24 metres instead of 8. Now those houses say that no rain ever gets to
them, which is true of what nobody sees closely, and neither table counts them.

*The fog.* The [fog](../05b-air-fire-water-glass/02-light-in-the-air.md) looks at eight points on lamps and sends a ray to one. It drew them from the list of all lamps. In the lane that was good enough. In a town with 162 000 glowing triangles, nearly all
of these points are in other streets. The lamp close by is found once in many frames, and then it counts for all the times it was missed: coloured dots in the haze around every sign.

Regions know which lamps are close. But close to what? A line of sight runs through many regions. So four places on the line are asked, as far apart as makes each stand for a quarter of the fog one sees, and they take turns in drawing lamps. Now a lamp may be
drawn by one place although another would have drawn it far more often. If it were weighed by the chance of the one that drew it, it would again count too much. What counts is how likely it is for all four together,

    p = (p₁ + p₂ + p₃ + p₄) / 4

This is the *balance heuristic* of Eric Veach, and it holds however badly one of the four guesses. (With eight places a single frame was off by 164 % instead of 167. So four it is.)

*The groups.* The regions do not name lamps but groups of them, and there was one group for every 1024 glowing triangles. A string of bulbs, two signs and a shop were one group then. Whoever wanted the bulb beside him got
the shop. Now a scene with many lamps has a group for every 256, and twice as many regions. And the fog asks the regions only in such a scene. One street has so few lamps that it finds the right ones anyway: with regions the lane cost 0.03 ms more, for a picture that nobody could tell from the one before. So it draws as before.

*Puffs.* Something was still left, right beside the bulbs. Fog that is a hand's breadth away from a bulb glows fifty times as bright as fog at five metres. A line of sight that passes so close would have to ask for exactly this bulb. But a region is six metres wide and only knows who is in the neighbourhood, and there hang bright signs. So the bulb is
seldom drawn, and then its light comes in a puff: beside it, or before the leaves of the tree, a glow appears and fades within half a second. For a scene that asks the regions the blur of the fog now takes [one step more](#checking-it), its widest one, which reads eight pixels away in the fog's small picture. That costs 0.01 ms from 960×540, 0.02 from 1280×720.

{{figure: figures/07-roofs.png}}

(The figures: `vkplay --model assets/models/town/town.gltf` with the poses `gate` and `roofs` of `assets/models/town/poses.txt`, and with what `scripts/show.sh town` sets.)

## In our code

Chance that remembers:

{{code: tools/town/houses.cpp#fresh}}

A wall in as few rectangles as its holes allow:

{{code: tools/town/houses.cpp#wall}}

A whole house:

{{code: tools/town/houses.cpp#house}}

The file that goes on where another one ends:

{{code: tools/model_file.cpp#begin-with}}

Roof tiles that overlap, and a tree:

{{code: tools/town/roofs.cpp#roof-tiles}}

{{code: tools/town/places.cpp#tree}}

Lamps for a whole line of sight:

{{code: src/base/shaders/lights.slang#lamp-point-along}}

## Checking it

What there is, and what it costs on an RTX 3080:

| | one lane | 64 lanes | the quarter |
|---|---|---|---|
| different things to see | 1 | 1 | 219 houses |
| triangles stored | 0.32 million | 0.32 | 1.12 |
| triangles placed | 0.46 million | 29 | 7.5 |
| objects | 934 | 59 776 | 25 648 |
| glowing triangles | 9090 | 581 760 | 161 298 |
| files, MB, with their pictures | 24 | 24 | 29 more |

The flight, 45 seconds with rain, fog, steam and somebody who walks in the lane, 1920×1080 made by [Ray Reconstruction](../05-real-time/07-ray-reconstruction.md):

| | the walk through the lane, median | the flight through the quarter, median | 95 of 100 are faster than |
|---|---|---|---|
| from 640×360 (`quality=3`) | 5.8 ms | 6.1 ms | 7.2 ms |
| from 1280×720 (`quality=1`) | 9.0 ms | 9.6 ms | 10.7 ms |

The quarter has sixteen times the triangles and eighteen times the lamps of the lane, and costs 0.3 to 0.7 ms more. The light in the steam takes 0.3 of it, finding the visible surfaces 0.1 to 0.2, and the paths, which carry all of the light, 0.05 to 0.25.
That is what a tree of boxes does: sixteen times as much is four steps more on the way down.

Once in a run or so a frame takes 6 to 11 ms longer than the others. We looked for the place in the flight and found none: it is another frame each time, one run had no such frame, and the lane alone has them as well. But they had something in common: nearly all came about four seconds after the start. So we asked
the card for its clock and its power four times a second (`nvidia-smi --query-gpu=clocks.sm,power.draw,clocks_event_reasons.active -lms 250`). It begins with 318 watts. After two seconds it reports *software thermal slowdown* and goes down to 250. While its clock jumps between 1650 and 1770 MHz, until it has found a rate it can keep, there comes
the slow frame. The records of a whole day say the same; the processor of the card is never above 75 °C then, so it is probably its memory that gets too hot. It is the heat of this one card, and no change to the scene would have cured it. To see it, the
benchmark had to learn to say not only how slow the slowest frame was but *which* one.

**No two alike.** `town_scene` looks at every sign and every board, finds out which part of the large picture it shows, and asks how far it is to the next that shows the same. Among 269 of them the closest two of a kind are 30.2 metres apart. With less than 30 the check fails.

{{code: tools/check_town.cpp#twins}}

**Free ways.** Chance puts bicycles, crates and scooters before the houses. Can one still walk there? Rays go along the middle of every street, at the height of shins, hips and heads. Nobody had expected what they met. See below.

{{code: tools/check_town.cpp#free-way}}

**Water that goes on.** The roads are laid in pieces with two pictures that take turns. `town_scene` looks straight down on both sides of every end, every two centimetres across: is there water here and none there, at the same height? 88 ends, none torn.

{{code: tools/check_town.cpp#seams}}

**Signs by day.** Whatever glows with a picture must have a picture as its colour, too. 17 materials do.

**One loose contact.** The sign of the lane's noodle bar flickers now and then. A small file beside the model says which *material* does that, by its name. In the lane one sign has it. In the town, which took its colours from the lane, 17 other things had it as well, the gate and the tower among them, and all would have failed in the same
moment. `town_scene` asks where such a material hangs, and how far from the contact.

**Harm on purpose.** Twelve tests damage the town before they check it: a stall in the road, a missing ground, a sign beside its twin, a wall inside out. Each must be noticed.

**The same file again.** `town_is_what_is_written` runs the program once more and compares every byte.

**The fog.** `fog_on_cpu` puts two lamps among 600 others that are four kilometres away. The mean of a thousand frames is right to 0.2 %. A single frame is off by 167 % now, and was by 1717 %. With mistake 461 a lamp is not
paid for being close, with mistake 462 the four places lie evenly along the line.

In the picture, a camera that stands still, no rain: by how many of 255 steps do patches of 16 pixels change from frame to frame?

| the lane, looking at the round sign | |
|---|---|
| in its own scene | 0.27 |
| as a street of the town | 0.73 |
| the fog draws from places that see the fog | 0.46 |
| and more groups | 0.37 |
| no lamps in the fog at all | 0.30 |

And while one flies over the square, in the rain: how much of the puffs does an eye see? `eye.py` compares with a film in which each pixel of the fog looks at 32 times as many lamps. One second of the flight each, after 13 and after 17 seconds. The eye rests while the camera flies,
so compare these numbers with each other, not with those of the [films](../05-real-time/05-denoising.md) in which it follows the wall.

| the fog over the square | seen |
|---|---|
| as before | 11.9, 14.4 |
| it remembers 64 frames instead of 32 | 11.6, 14.0 |
| it looks at 16 lamps instead of 8 | 12.5, 11.9 |
| it believes nothing that is 16 times as bright as the mean so far | 11.5, 13.9, and 7 % of the light in the picture is missing |
| **its blur takes a fourth step** | 9.2, 9.9 |

`town_gpu_mist_is_calm` holds that for ten frames of the lamps' light alone: 3.7 steps of 255 off instead of 4.9 (mistake 553).

## What went wrong

**The question that found it.** After the fog had learned to use regions, soft patches were still left in the mist. We measured with 16 and with 32 looks at lamps instead of 8. With 32 the patches were a third weaker, for 1.2 ms. Then somebody asked a better question: the lane by itself never had such patches, so why
the same lane in the town? The same camera, the same lamps close by. It could not be a matter of more looks. A map of where the picture changed showed the rest at a glance: all patches were in the *sky*.

A line of sight into the sky is ten kilometres long. The places were spread along it as if the fog were everywhere alike. But fog lies on the ground, and nearly all one sees of it is in the first twenty metres. So all of them stood kilometres beyond the last house and asked which lamps were close.

**Shelves in the road.** The garage has a shelf on its left wall and one on its right. The second is the first, turned round. Its place on the wall was turned as well, and so it hung in the street, a metre and a half up, three times in the town. We had looked at every shop from the front, at close range, and never seen it. The check
for free ways found it in ten seconds.

**A check that always said yes.** The same check had printed *8 ways are free* the day it was written, below the errors it had just reported. Nobody read the errors, because they came after forty others.

**The same board twice.** The first version of the check for twins compared *meshes*, and only those of signs with light in them. It was content: 49 metres at least. Then we looked at a film of the walk, and above the laundry hung the same wooden board as across the street. A shop
that was closed had drawn number 3 of the lit signs, could not light it, and hung up board number 3 instead, which nobody had written down. And a wide board and a narrow one with the same letters are two meshes. When the check compared what is *written* there, it found 35 pairs, the closest 5.7 metres
apart. A check only knows the mistakes one has thought of; so somebody still has to look.

**A wall of towers.** The first far town was so high that the quarter lay in a hole between skyscrapers. It was right by the numbers, blocks of 9 to 27 metres. But the eye compares. Now they are a third lower and fewer windows are lit, and hills stand behind them.

**62 megabytes.** That was the first file. More than half of it were roofs, 35 MB: a roof of tiles has 30 000 triangles, and it had been stored anew for each width, each depth and each of twelve numbers for a colour, though there are three colours. Three widths, stretched a little, one slope placed twice, and colours by another
name for the same corners: now it is one.

{{figure: figures/07-town-by-day.png}}

    vkplay --model assets/models/town/town.gltf --camera 36.9,1.62,-43,4,2 --size 1920x1080 --frames 90
        --set renderer=2 --set upscaler=3 --set quality=3 --set local_tone=0.5 --set bloom=0.05 --set auto_exposure=1
        --set exposure=1 --set steam=1 --set particles=1 --set wind=1 --set people=1 --set time_of_day=14
        --set day_speed=0 --set clouds=0.4 --set time=20 --set time=-1@1

**Puddles with a straight edge.** By night nobody saw it. By day, in the first picture of the walk, a puddle ended right before one's feet in a line across the street, as if cut with a knife, and 11.2 metres further on there was the next. Each picture of a road
fitted to its own other end, but two of them take turns: `b` had water across 31 % of both its ends, `a` had none. Looking for that with a program found more than eyes had. 87 of 94 ends were torn, up to 66 % of the width: every road ended with a piece that was cut
somewhere, and at the mouths of streets the water stopped where the other ground began. Now both pictures are dry at their ends, with a ragged border, no piece is cut but all are stretched a little, and a row of stones lies across the mouth of a street, as it does in real ones.

**Blank by day.** The signs were made for the night, as pictures of light. Their paint was an even grey. By day no lamp of ours can be seen against the sun, and 185 signs were 185 grey boards. The same picture as colour was nearly all it took. Only the lanterns needed one
of their own: the light of a bulb behind paper is orange, and as paint it made them look like clay.

**Toys.** The books in the bookshop were boxes in nine colours, and it looked like a shop for building blocks. One picture with 32 backs of books made a bookshop of it. It cost 90 kilobytes.

## Try it yourself

**1. The same sign twice.** Suppose chance alone chose among 36 pictures, and ten signs hang in one view. How likely is it that at least two of them are the same? With how many signs is it more likely than not?

**2. Four places that draw.** One place on the line of sight would draw a certain lamp with the chance 0.2, the three others with 0.0004 each. One of these three draws it. The light is divided by the chance. By how much is it too bright if one takes the chance of the place that drew it, and not the mean of all four?

### Answers

**1.** 1 − 36/36 · 35/36 · ... · 27/36 = 75 %. Eight signs are enough for more than half. It is the riddle of the birthdays: what counts is not the number of signs but that of pairs, and ten signs make 45. So a town needs somebody who writes down what hangs where.

**2.** The mean is 0.0503, so it is 126 times too bright, once in a while. On average over all frames both are right. But the one shows a flash that the fog remembers for half a second, and the other a calm haze.

## Further reading

- Joel Burgess and Nathan Purkeypile, [Skyrim's Modular Approach to Level Design](https://www.gamedeveloper.com/design/skyrim-s-modular-approach-to-level-design), 2013: kits, art fatigue, and what is noticed first
- Eric Veach, [Robust Monte Carlo Methods for Light Transport Simulation](https://graphics.stanford.edu/papers/veach_thesis/), 1997, chapter 9: how to combine several ways to choose the same thing
