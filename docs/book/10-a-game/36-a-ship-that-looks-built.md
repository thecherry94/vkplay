# A ship that looks built

{{figure: figures/10-gyrfalcon.png}}

## Why

The two ships of the last chapter had a good outline and flew. Then Philipp saw them from close by: "their 3D models are still extremely crude looking". So they got armour that was screwed on, hatches, radiators, eight times as many triangles, and the answer was: "still looks too cartoonish and not real enough". More had not helped. Something was wrong with the way the surface was made.

## The idea

We put a picture of ours beside pictures of ships that look real, in full size, and looked for differences that have a name.

| | ours | theirs |
|---|---|---|
| between two plates | a dark gap of three centimetres and a half | a line as thin as a finger |
| brightness of the paint | nearly white | a middle grey that shines like satin |
| what sits on the hull | lies on it, in a black frame | is sunk into it |
| the seat | dark glass | glass, and behind it a lit cabin |
| light | from outside only | small lamps that wash over the plates |

The first line is the one that matters. **Black outlines around white shapes are what a cartoon is.** Plates with gaps between them draw exactly that, and each further plate drew one more outline.

## The details

**One skin.** A hull is still written as a few cross-sections. But between two of them there is a curve through each corner, which never swings beyond its points, so whatever was straight stays straight. Creases are rounded by a few centimetres. There a highlight can run along, and one reads the shape from it.

{{code: tools/space/flowing.py#flow}}

**Seams that nobody drew by hand.** Seams, screws and lids are not in the shape but in the ship's own picture: how high the surface is there, how dark, how rough. Each pixel of that picture knows where on the ship it lies, in metres. A field of plates is made by dividing: a seam through the plate, two smaller ones, and so on, now and then with a step in it, until a plate is small enough. What makes it look designed is the measure in which it is divided. It does not run along x and z but along the creases, from 0 at one to 1 at the next, so seams converge towards the nose as the hull does. How far a pixel is from a seam follows from how fast that measure changes there:

{{code: tools/space/plated.py#fields}}

**Two sides share one picture.** The left side is the mirror image of the right one and uses the same pixels, so there are twice as many for each. Only plates with letters have pictures of their own on both sides.

**Things sit in holes.** A vent is cut out of the hull, with slats in it and a ring of metal around it that stands out by seven millimetres. The same goes for thrusters, radiators and open bays with pipes. No thing needs a black frame any more to be seen: it has a shadow of its own.

**Lamps.** About thirty on each ship, a wedge as long as a hand with a lens. Each is a real lamp with a cone ([lamps that come and go](../06-moving-worlds/12-lamps-that-come-and-go.md)). They cost nearly nothing, and they show the shape of the side that no sun gets to. Before, a light went along with the camera so that one could see one's ship at all; light from where one looks makes everything flat, and it is less than half as strong now.

{{figure: figures/10-cabin.png}}

**Glass.** The engine could look through panes, but only through those that stood in a scene from the start. Things that come and go were refused if any of them was glass. For the eye there was nothing to add: panes are found by a ray of their own among all that is there. So a thing may be glass now if all of it is. What it does not do is to take its share from light that passes it, which nobody has seen. Behind it there are a seat, somebody in it, screens, a door to the rest of the ship.

**What moves is held.** Philipp on the first pictures: "the weapon hardpoints are floating. They have no support connectors that move and pivot them out of their boxes in the hull". There was a post below each weapon. It lay on the floor of its hole, since it had been turned around the wrong axis, and nobody had looked. Now each stands on a jack, as below a lift table: two pairs of arms with elbows, a ram that pulls the elbows together, a table, and on it a fork in which the weapon turns.

{{figure: figures/10-jack.png}}

Only one thing has to be worked out, how far the elbows stand from the middle. Two arms of the same length between the floor and the table: half the height is one side of a triangle, the arm is the long one, and Pythagoras says the rest.

{{code: src/scenes/space/mounts.cpp#jack}}

## In our code

{{file: tools/space/flowing.py}} makes hulls and what is sunk into them, {{file: tools/space/fittings.py}} keeps account of the holes of each body, {{file: tools/space/plated.py}} paints, {{file: tools/space/cabin.py}} is the seat, {{file: tools/space/jack.py}} the jack. {{file: tools/space/gyrfalcon.py}} and {{file: tools/space/shrike.py}} are the ships, each a minute and a half in Blender with a picture of 4096 pixels (`VKPLAY_SHEET=2048` for a draft). The scripts write their lamps into {{file: assets/game/hulls/lamps.txt}}. `--set photo=30 photo_around=150 photo_up=22` puts a camera beside the ship, without the light that otherwise goes along with it.

## Checking it

`test_space` follows every jack through 45 steps, with each weapon and nine directions: each pin has to lie in its eye, the rod has to stay in its cylinder, the table below its weapon, nothing in the floor, a wall or a door. `space_gpu_cabin_*` looks for a white helmet and the light of screens behind the glass of both ships, and `test_things` says what may be glass.

On an RTX 3080 at 2560x1440 from 540 lines, a Gyrfalcon beside three raiders costs 4.90 ms where the red Sparrow costs 4.67; from 960 lines it is 11.9 to 11.0. Scenes without such a ship did not change.

## What went wrong

**More of the same.** The second skin was a lot of work and answered the wrong question. It asked what was missing on the plates, and not what a plate looked like. A picture of the goal beside ours would have said it in a minute.

**A rod longer than its cylinder.** For the guns below the Gyrfalcon the elbows came so close together that the rod would have left its cylinder at the other end, by four centimetres. No picture showed it. The test did, on its first run.

**Letters in a mirror.** Plates with letters were cut out of the hull so that each side could have its own. A later step joins whatever lies in one plane, and joined them again, so on the left side one read DANGER backwards. They are of another stuff now, which that step leaves alone.

**A hull over the seat.** The Shrike's cabin was finished, and through its glass one saw plates: the hull ran on below it. That is why the test looks for a helmet, and not only for glass.

**Wings that were only stuck in.** "The wings on the Gyrfalcon don't look like they are properly attached to the rest of the chassis. Can you see it?" They were slabs that ended in its side. The hull gets narrower to both ends, and a straight root does not, so the corner at the rear hung beside it, more than a metre from anything. A wing begins deep in the hull now, and a collar lies over the crease all around it, with straps where the spars run through ({{file: tools/space/joints.py}}). The Shrike and the Buzzard had the same fault.

**Openings below something else.** After that a camera went around all thirteen ships, eight views of each (`--set visit=4 --set poses=<kind>` with `photo=`). It found a launcher half below an arm, a grille half below a bridge, and words that ran on under a fin. So each opening is asked two things when a ship is finished: is the sky above its rim free, and is it open at all? For now and then a cut is not made, and the skin lies over the hole as if nothing were there.

**A triangle across a ring.** In one radiator of the Shrike, and only on its left side, lay a grey triangle. When its wing had got a new root, the whole radiator was covered, as if nobody had cut a hole. Both came from the same step. Before a mesh is written, corners that are nearly the same are joined and faces in one plane are merged, which saves many triangles. A face with a hole in it does not always survive that: a seam leads from its edge to the hole, and when two corners of the seam become one, the face turns over and lies across the opening. The area tells. If it is not what it was before, less is joined (`triangles_of` in `yard.py`). The first repair measured the area after the corners had been joined, and so compared the mistake with itself.

**Machinery that was not there.** One stuff was missing in the list of the kit, and whatever was made of it was left out without a word, on both ships, until a new weapon had one material less than it should.

## Further reading

- F. N. Fritsch, R. E. Carlson, *Monotone Piecewise Cubic Interpolation*, SIAM Journal on Numerical Analysis 17, 1980: curves that do not swing over their points.
- What is common to the ships of other games, in our own words: `docs/superpowers/research/ships/elite_looks.md`.
