# Clothes with folds

## Why

The [people in our streets](06-a-street-full-of-people.md) wear coats of 2000 to 3400 triangles. All their folds are painted into a [normal map](../02-real-scenes/03-normal-maps-and-occlusion.md): the light bends as if there were folds, and the cloth itself is as smooth as a stove pipe. In rain, at night, nobody minds. By day, two metres away, one sees
it at the outline. Trousers bunch over a shoe, and still their outline is drawn with a ruler. And a fold that is only painted throws no shadow.

{{figure: figures/06-folds.png}}

(The people are from Microsoft's Rocketbox library, MIT licence. To see one of them, put a text file `people.txt` beside a copy of the town, with these lines: `cast downloaded/people/people.gltf`, `person one man_hood`, `gait walk_neutral`, `round 31 0 -17  31 0 -30  35 0 -30  35 0 -17`. Then:)

    vkplay --model <copy>/town_person.gltf --size 1920x1080 --frames 40 \
        --camera 29.6,1.05,-19.6,-45,-4 --set renderer=2 --set upscaler=3 --set quality=1 \
        --set time_of_day=11 --set day_speed=0 --set clouds=0 --set exposure=0.8 --set auto_exposure=1 \
        --set exposure_strength=0.5 --set people=1 --set time=2.95 --screenshot folds.png

## The idea

**The relief knows the shape.** A normal map is a picture of slopes: at each pixel it says how steeply the cloth rises to the right and upwards. Whoever knows all slopes of a hill can work out its height. So the shape of the folds need not be modelled, it is in the file already.

**Cut only where it is needed.** The tool that makes our cast lays the cloth over the triangles and measures. An edge whose middle is more than 3 millimetres off gets a new corner there. Then every corner moves outwards or inwards by its height. A smooth sleeve stays as it was, and a trouser leg over a shoe gets all the
triangles it wants.

**Leave the light alone.** The normals stay those of the smooth body, and the normal map stays on it. Had we let the normals follow the new shape, each fold would count twice, once in the triangles and once in the picture. So the shape is there for the outline and for shadows. How bright a fold is, the picture goes on saying.

All of that happens once, on the processor, when the cast is made. The renderer does not know about it. It bends a few more corners.

## The details

**Is it worth it?** Before we wrote any of it, Blender's Cycles drew two of our people with everything that we could think of, in the sun, in the shade and under a street lamp:

| changed | in the sun, share of the cloth that looks different |
|---|---|
| folds in the shape | 14 % |
| fuzz, a paler rim as of wool | 11 %, the rim alone |
| shadows that were painted into the colours taken out | 4 % |
| uneven colour and gloss | 3 % |
| a skirt that has fallen as cloth | 22 % of the skirt: a little wider, but no better |

(Different: by more than 10 steps of 255. Measured on a man in a suit, the last line on a woman in a skirt.) In the shade folds in the shape still change 10 %. Under a lamp at night none of the five can be seen. So we built the first line of the table and nothing else.

**From slopes to heights.** Each pixel wants to be as much higher than its neighbour as the slope between the two says. No heights fulfil all these wishes exactly, since a normal map has only 8 bits, so we look for those that miss them least. That is a [Poisson equation](https://en.wikipedia.org/wiki/Poisson%27s_equation), and the simplest way to solve it is to let the
pixels take turns: each goes where its four neighbours want it, 160 times over. There is a fifth, weak wish: to be at height 0. It makes wide forms fade: waves of 10 centimetres keep nine tenths of their height, waves of 28 half of it. The widest forms are shoulders and thighs, and those are in the triangles already.

**The rim of a piece.** A picture of clothes is a tailor's pattern: a sleeve here, half a back there. The two sides of a seam lie in different places of the picture, and nothing says how high one is above the other. So heights fade to 0 over the last 8 pixels, a centimetre and a half, before the rim of a piece.

**Seams must not tear.** The same edge belongs to two triangles, one on either side of the seam, with different places in the picture. If only one of them is cut, a gap opens as soon as the new corner moves. So edges are counted by *where their ends are in the world*. Both sides are asked, and both are cut if one wants it. The new corner is one place, and hangs on the same
joints with the same weights on both sides. So it stays one place in all movements.

**Round where the body is round.** The new corner of a flat edge would lie inside a round arm. So it first moves out by an eighth of the edge's length times the angle between the normals at its ends, which is where a smooth curve through both ends would have its middle. Only then comes the fold.

**Nothing comes through.** She wears a skirt, and above it a jacket, half a centimetre away. If the skirt has a fold there that goes out by 5 millimetres, and the jacket one that goes in, the skirt looks through. And that depends on how she stands. So the tool finds out which piece lies above which: from each corner a line goes outwards and inwards, and all lines between
two pieces vote. Then it bends the body into 400 poses from all 49 movements of its sex and measures the room between the two layers. Each gets half of what is left above 4 millimetres. What usually lies closer than that moves in a little, folds or not.

After that it asks again, in 1500 poses. If something below comes out further than it did without folds, the folds go at that place. In the end the worst that is left on all 14 bodies is 1.1 millimetres.

**What it costs.** 35,348 triangles, nine tenths of what all clothes had before. With people all along the street that adds 0.02 ms to a frame of 6.8 at `quality=3`, and 0.03 ms to one of 10.9 at `quality=1` (RTX 3080, 1920x1080, six runs each in turns), and 12 MiB of its memory. Making the cast takes a few minutes longer.

## The relief that was upside down

Slopes can be wrong in a way that heights cannot. As soon as we asked for heights, some pieces had none that fitted: whatever the pixels agreed on, its slopes were not those in the picture.

There are two customs for normal maps. In one of them green means "faces up", in the other "faces down". Everybody has mixed them up once, and then all looks as if it were lit from below. In this library green is up. But in 26 pieces of cloth, on 8 of the 14 bodies, the *folds* are the other way round, while their seams, buttons and pockets are right. It looks as if somebody
had put two maps together, one of each kind.

{{figure: figures/06-upside-down.png}}

    make_people <rocketbox> before break=636
    make_people <rocketbox> after

(The lower left quarter of `woman_glasses_body_normal.jpg`, lit from above: on the left as the library has it, in the middle put right. On the right the heights that follow, white is outwards.)

Can a program see that? It can go for a walk. Take a step to the right on a hill and then one up, or first one up and then one to the right: you arrive at the same place, at the same height. That only works out if the slope to the right changes upwards as much as the slope upwards changes to the right:

$$ \frac{\partial}{\partial y} \frac{\partial h}{\partial x} = \frac{\partial}{\partial x} \frac{\partial h}{\partial y} $$

A picture with green the wrong way round has the wrong sign on one side of this, everywhere. So the tool compares the two sides over a whole piece. A real relief gets a correlation of about 0.9. Those 26 got between -0.3 and -1. **They are the slopes of nothing at all**: no cloth in the world has them.

That says that one of the two colours is wrong, red or green, but not which. The crease that is ironed into a trouser leg helps. It runs from top to bottom, so only red shows it, and by red it is a ridge, as it should be. So green it is.

The cure must only touch what is wrong. So it takes the coarse part of green, everything wider than about a centimetre, and turns that around. Seams and buttons stay.

Nobody had noticed. A fold that is lit from below still looks like a fold.

## In our code

Is a relief the right way up?

{{code: tools/people/relief.cpp#upright}}

From slopes to heights:

{{code: tools/people/relief.cpp#heights}}

Cutting, with both sides of a seam in step:

{{code: tools/people/folds.cpp#cut}}

Who is worn above whom:

{{code: tools/people/folds.cpp#layers}}

All of it for one body:

{{code: tools/people/main.cpp#fold-clothes}}

## Checking it

`people_folds` works on cloth that it makes itself, so that it knows the truth:

- Hills whose height is a formula. Their slopes give the heights back, 6 % off. A piece with green exchanged is found, and after the cure green is off by 1.3 steps of 255 instead of 37. The piece beside it stays the same, byte for byte.
- A sleeve with a seam at the back, straight and with a bent elbow. No edge is open. In the middle of its triangles it is 1.3 millimetres away from where the relief wants it, on average.
- A skirt below a jacket that slides when an arm goes up, with folds that run against each other.
- A leg of two pieces that are sewn together, and the same with a boot, of which not a corner may move.

`people_folds_in_all_movements` asks the same of the real clothes, if the library is there: is each relief the right way up, and does nothing come through by more than 3 millimetres in any movement? The program that makes the cast says both, with names, each time it runs.

| N | Mistake | Noticed by |
|---|---|---|
| 636 | the relief is believed as it is | `people_folds_break_636`, `people_folds_in_all_movements_break_636` |
| 637 | each side of a seam is cut as it likes | `people_folds_break_637`: 54 open edges |
| 638 | nobody looks what is worn above and below | `people_folds_break_638`: the skirt comes out by 10 mm; `people_folds_in_all_movements_break_638` |
| 639 | the two sides of a seam count as two layers | `people_folds_break_639` |
| 640 | shoes are made as round as sleeves | `people_folds_break_640` |

## What went wrong

**The weather in the test.** To find out whose clothes looked worst, we stood all 14 on the square at eleven in the morning, and ranked them. A cloud was before the sun. In that flat light all of them looked like painted wood, and the ranking said more about the cloud than about the cloth.

**A straight line in a bent world.** We first measured the room between two layers against the triangle that lay above a corner while somebody stood with spread arms. In the test the jacket slid 10 centimetres up, and that triangle was somewhere else. Its plane went on straight where the cloth did not, and the skirt seemed to come out by 2 centimetres. Now a new line is sent in each pose.

**Both of them below.** At a seam two pieces touch, so the distance is 0, and each took the other for the layer above. Cuffs moved in by 12 millimetres where a hand begins, and the check said that the hand came through. Now two pieces are no layers where they share a corner.

**An arm that was too thin.** The rule for round edges had the wrong sign. New corners went inwards by 3 millimetres instead of outwards. The test with the sleeve found it before there was a picture: the cloth was 4.4 millimetres off on average, and is 1.3 now.

**Round soles.** Shoes got no folds, but the rule for round edges had cut them all the same. A sole became a little rounder, and grew 3 millimetres into the ground. Nobody would have seen that. `check_people`, which follows everybody through the town for 500 seconds, found a boot 15 millimetres deep in the
street. Now shoes stay as they are, and all feet stand where they stood.

**A cure for a fault that was gone.** The plan also said: take away the triangles that nobody can see, such as the upper end of the skirt. It comes through the jacket as a small black spot. We wrote it, with rays from every triangle to everywhere, in 40 poses. Of 67,461 triangles 528 were never seen, and 46 of them could go without a risk. The black
spot was gone already, because the skirt had moved in. So this code is not here any more.

**What is left.** In the low sun one sees shadows with straight edges on a sleeve now and then. They are no folds. They come from the coarse triangles, whose own shadow begins at a straight edge where the light should fade. This fault is as old as [our first shadow rays](../03-first-rays/03-shadows-by-ray.md), and it wants a cure in the renderer, not in the clothes.

## Further reading

- Blender Foundation, *Cycles*: the path tracer that drew the comparisons
- Robert Frankot and Rama Chellappa, *A Method for Enforcing Integrability in Shape from Shading Algorithms*, 1988: why not every picture of slopes belongs to a shape, and what to do about it
- Alex Vlachos and others, *Curved PN Triangles*, 2001: where the middle of an edge lies if the body is round
- Johannes Hanika, *Hacking the Shadow Terminator*, in *Ray Tracing Gems II*, 2021: the straight edges that are left
