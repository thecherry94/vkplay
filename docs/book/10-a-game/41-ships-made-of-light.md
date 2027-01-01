# Ships made of light

{{figure: figures/10-holo.png}}

## Why

On the displays a ship was its outline from above, drawn out of the shape that shots meet. It said where the engines are, and nothing of what makes a Harrier a Harrier. Philipp chose three pictures of how displays ought to look, and in all of them ships, weapons and stations stand there as lines of light with faint faces. In those pictures a minute of work of a modelling program stands behind every ship. In the game it has to turn with the ship that it shows, in a tenth of a millisecond.

## The idea

**The mesh is there already.** Whatever flies near the player lies on the card, with every triangle. So a display does not need a model of its own, only another look at the same one: from an eye that is infinitely far away, into a small picture, without light, colour or texture. Two numbers are enough for each pixel: which way the surface faces, and how near it is.

**A line is where something changes.** Between two neighbouring pixels there are three reasons for a line. One sees the ship and the other does not: that is the outline, the strongest. Both see it, but one much farther away: a wing ends before the hull. Or both lie on the same spot, and the surface turns between them: an edge. Nobody has to tell the program where the edges of a ship are, and a new ship has its hologram on the day on which it is built.

**What does not turn is drawn once.** Weapons, wares and stations always stand there the same way. Blender draws them beforehand by the same rule, with more time, and the game only loads one picture with all of them.

## The details

**Draw larger, then take the mean.** A line that is one pixel wide and either there or not crawls like a row of ants as soon as it moves. So everything is drawn with twice as many pixels each way, and lines are found there: each pixel notes whether one runs between it and its neighbour to the right, and the one below. Then each pixel that is kept is made of the thirty-six around it, those in the middle counting seven times as much as those at the side. That gives lines of a pixel and a half to two, with soft sides.

**As bright whichever way it points.** A line that runs straight down leaves a mark in every row, one that runs across leaves one in every column. A slanting one leaves some of both, and if one simply counted them, it would be 1.4 times as strong. If one only asked whether there is a mark of either kind, it would depend on which way it slants: 0.7 times as strong in one direction and 1.4 times in the other. But the two counts are the two short sides of a triangle whose long side is the line. So they are kept apart, and its length is the root of the sum of their squares.

{{code: src/scenes/space/hologram_lines.slang#widths}}

**Deep is not the same as steep.** The plain rule for the second kind of line, with which the drafts were drawn, is a line where the depth jumps by more than so much. But along a wall that runs away from the eye the depth jumps at every pixel: with the numbers of the drafts, every face steeper than 76 degrees would light up as a whole. Each pixel knows which way its surface faces, though, so it can say how deep its neighbour ought to be if the surface simply went on. Only what differs from that is a step. Both neighbours are asked, and the smaller answer counts: where two planes meet in an edge, each of them is right about half of the way.

{{code: src/scenes/space/hologram_lines.slang#lines}}

**Normals without normals.** The way a surface faces is not read from the mesh. Two steps along the triangle, one to the next pixel and one down, span its plane. What one sees faces the eye, so two of the three numbers tell the third.

{{code: src/scenes/space/hologram.slang#flat-normal}}

**White, and how much of it.** A screen decides the colour: blue in one look, amber in another, red for an enemy. So the picture is white, and only how much of it there is changes. The card keeps one byte for each pixel, and the view of the picture says where the displays shall find it: 1, 1, 1, and that byte.

{{code: src/scenes/space/holo_shown.cpp#white}}

**Small pictures need their lines.** At half the size a mean leaves half of a line, so half of its brightness, and next to the prices of a list a station became a grey smudge. In the smaller copies of a picture the brightest of each four pixels counts as much as their mean.

{{code: src/scenes/space/hologram_lines.slang#half}}

**As large as it may be.** A ship turns, so its picture has to hold the ball around it. Half the diagonal of its box is the easy answer, but no ship fills the corners of its box, and a Skua would be a sixth smaller than it may be. The measured shape that shots meet knows the farthest point.

{{code: src/scenes/space/holo_shown.cpp#reach}}

**What belongs to it.** A ship in this game is many meshes: hull, glass, doors, drums, and weapons that lie folded behind those doors. The list of what moves comes from the same function that moves it in the world, with everything shut, and of that list only doors and what is built onto the hull are taken. 

{{code: src/scenes/space/holo_shown.cpp#parts}}

**Asked, or not there.** A display asks for a ship while it puts itself together, and gets the name of a picture that is still empty. The pass that fills it runs after the scene and before the displays are drawn, in the same frame, so nothing is late. If nobody asks, nothing runs, not even a barrier.

{{code: src/scenes/space/holo_shown.cpp#draw}}

## In our code

`holo.h` is all that a screen sees: two questions, `ship` and `picture`. {{file: src/scenes/space/holo_shown.cpp}} answers them. `Stage::lies` says where the triangles of a mesh are in the large tables, also for one that has just arrived from a file. {{file: tools/space/holo_pictures.py}} draws everything else; the models of the six wares are only for these pictures and are made there, in a few lines each.

`--set holo=1` shows his own ship and the target large in the middle of the picture, `holo=4` everything that was drawn beforehand.

**What it costs.** On an RTX 3080 at 2560x1440 two ships of together 200,000 triangles take 0.08 ms: one half for the triangles, the other for the lines. They hold 20.6 MiB on the card, of which only 0.6 are the picture itself, and the sheet with everything that was drawn beforehand 7.8. Without a question they cost nothing.

## Checking it

`space_holo` needs no card. It takes every name out of the tables of the game, weapons, wares, stations and ships for sale, and wants a picture of each that shows lines, is not cut off and is nobody else's. So a new station without a picture is noticed. It also asks of every kind of ship what belongs to it, and wants no weapon among that.

`space_gpu_holo_lines` looks at the real thing: a few percent of the square are lines, more are faint faces, the line around the ship is closed, it looks different once the ship has turned, and of a ship whose mesh is not there nothing is seen. `space_gpu_holo_rests` reads the times of the card: without a question there is no pass. `space_gpu_waiting` asks whether every pass waits for what it reads, and `arrival` that a ship which has just come from a file is drawn from the same triangles as its structure is built of. `--set break=1026`, `1027` and `1028` are the mistakes for these three.

{{figure: figures/10-holo-sheet.png}}

## What went wrong

**The same question eight times.** The first version asked each pixel for all of its eight neighbours, two to each side, in the shared memory of a group of threads. Two ships took 0.23 ms, 0.17 of it for the lines, and two thirds of the picture was empty. Now every edge is found once, by the pixel to its left or above it, and only in the part of the square that the ship fills. What made lines wide is left to the sampler. The picture is the same to the eye, and both ships take 0.08 ms.

**Brighter, and restless.** With marks that are added up instead of the strongest one taken, grilles became white patches and every small thing on the hull shouted. It also crawled. In thirty frames of a ship that turns by 12 degrees a second, 0.3 % of its pixels jumped by more than 15 % and back at once; now it was 1.1 %. Two things brought it back to 0.34 %: the sum bends down instead of being cut off at white, and edges on the hull are at most half as strong as the line around it. So it was not the way of finding lines that flickered, but too much contrast in what is small.

**A wing tip outside.** The measured shape of a ship is made of cells of half a metre, and the tip of the Gyrfalcon's wing is thinner than that. No cell lay in it, so its picture was made for a ship that reaches 19.1 metres from its middle, and the wing reaches 19.5. At most angles nobody would have seen it. The test that turns every corner of every ship found it on its first run.

**Stars that asked too early.** The new passes were to be checked with `--validate-shaders`, which nobody had ever done in space. It complained at once, and about something else: stars, sparks and lamps look up the depth of the picture at their corners, in the vertex shader, and the barrier before them let only pixel shaders wait for it. Nobody has ever seen anything of it, and no picture has changed since; but that it went well was luck.

**White masts.** In the pictures that Blender draws, the lattice of a mast is closer than the lines are wide. Everything there was a line, so Kestrel's spokes were white planks, brighter than anything else. Where more than a third of the neighbourhood is light, it now gets darker: what is large stays ahead of what is small.

**Two lamps that took half of the picture.** The quay was small and stood in a corner. Its model has two lamps that hang a hundred metres before it, and the picture was made to hold them too.

## Try it yourself

**1. Something is missing.** Run this, and once more without `break`. Which of the three kinds of lines is gone, and why does one still see where the ship ends?

    vkplay --scene space --size 1280x720 --set upscaler=1 --set save=0 \
        --set ambush=0 --set seed=2 --set visit=4 --set harrier=1 \
        --set hud=0 --set holo=3 --set break=1026 --frames 58 --screenshot x.png

### Answers

**1.** The outline. The edge of a wing still has a line where the hull turns away just before it, and the faint faces end against black. Of the square 4.3 % are lines instead of 5.7.

## Further reading

- Takafumi Saito and Tokiichiro Takahashi, *Comprehensible Rendering of 3-D Shapes*, SIGGRAPH 1990: lines from pictures of depth and normals, and why one wants them.
- [Cockpit glass](23-cockpit-glass.md): what the displays were before.
