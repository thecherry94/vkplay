# Armour that ends

{{figure: figures/10-bulwark.png}}

## Why

*Do not stay in front of it* is the sentence of the Bulwark ([a purse for raiders](32-a-purse-for-raiders.md)). By the rules only half of whatever hits its bow counts, and behind it there is nothing of the kind. Until January 2027 it looked like this: a Marabou with a wall of riveted plates on struts before it. One understood it at once, and nobody would have built it. From close by, parts of it hung in the air.

Its new body was drawn before it was built, three of them, and Philipp chose one: a broad flat wedge, two engines under roofs of their own, an open trench between them. "But it needs to be much higher quality and polish for the actual game." So this chapter is about the way from a drawing to a ship.

## The idea

**The armour is a thing of its own, and it ends.** A shell lies over a dark hull, with a gap between the two that one can look into. At the bow it is thickest. It wraps the shoulders and stops, in a slant one sees from behind, and there its edge shows how thick it was. Nobody has to be told what that means.

**What is behind it is bare.** The trench behind the seat holds all that feeds the engines: tanks, a pump, two pipes as thick as a thigh, combs that give off heat. Every line in it begins at something and ends in something. Between the blocks of the engines and their mouths there is no skin at all, only struts.

{{figure: figures/10-bulwark-behind.png}}

{{figure: figures/10-bulwark-open.png}}

**Its weapons are not seen before they are needed.** A gun lies in each shoulder, a laser in the belly below each, six missiles at the left under lids. Shut, all doors are level with the armour ([every weapon its own door](40-every-weapon-its-own-door.md)).

## The details

**Flat faces.** A hull is written as a few cross-sections, and between two of them lies a face with four corners. Four corners need not lie in one plane. If they do not, the face is twisted, and light runs over it in a band that no steel plate would show. There is a simple way to be sure. Cut a plane by two others that are parallel, and the two lines are parallel as well. So if the shoulder falls by the same angle in every cross-section, every face of it is flat. Here it falls by 0.40 metres for each metre outwards, everywhere, and the slope below by 0.48. The drawing did not do that. Keeping to it moved corners of the hull by up to 60 centimetres at the stern, where the armour has ended, and by 40 or less before that, which nobody sees in a ship of 33 metres.

**Three hulls.** The same cross-sections are used three times: for the outside of the armour, 42 centimetres farther out than the dark hull, for its inside, 13 centimetres farther out, and for the hull itself. The second is cut out of the first. What is left is a shell 29 centimetres thick over a gap of 13, and every opening in it, the notch in the bow, the trench, the joint across the shoulder, shows both by itself. Steel brackets stand in the gap wherever one can see into it.

**Heavy from ahead.** Seen from its bow the drawing was flat, and looked lighter than it should. The outline was not to be touched. So the face of the bow was moved back by 24 centimetres, and on it lie three slabs at each side, bolted down, which reach as far as the old face did. Now there are edges where nothing but a line was, and a slab shows its thickness from everywhere.

**Hits.** What has been stopped by these slabs is still to be seen: a dent, a rim of bare metal, paint that has burnt around it. These plates are the only ones with a picture for each side of the ship. All others share theirs with their mirror image, and two shots that have hit exactly opposite each other would give that away.

{{code: tools/space/bulwark.py#bulwark-hits}}

## In our code

{{file: tools/space/bulwark.py}} builds it in the way of [the last ships](36-a-ship-that-looks-built.md), in a little over two minutes with its picture of 4096 pixels, and prints where each compartment lies. The same numbers stand once more where the weapons move:

{{code: src/scenes/space/mounts.cpp#bulwark-weapons}}

It has places of its own among the things of a fight (`kLarge` in {{file: src/scenes/space/fight_shown.cpp}}), glass with a crew of two behind it (`seat_of`), 23 lamps on and in its hull and wreckage of its own. Nobody of ours flies it, so it has no room to be seen from inside. What it can do did not change: the numbers in `tuning.txt` are the old ones.

## Checking it

The script itself turns each door and each lid through its whole way and counts how many triangles go through the ship. That has to be none, in six positions.

{{code: tools/space/bulwark.py#bulwark-clear}}

`test_space` takes its four weapons through the same check as those of all other ships: 45 positions, nine directions, nothing in a door, a wall or a floor, every joint of four jacks in its place, and shut, all of it below the skin. `space_gpu_bulwark` is a fight seen from beside one, until it breaks apart. `space_gpu_cabin_bulwark` looks for the white helmets behind its glass.

Whether the new shape makes it stronger or weaker was asked with `check_fight`, before and after. Against a pilot of our own in the Sparrow (`practice=4 fights=200 skill=0.8`) a Bulwark and a Skua are beaten in 26 fights of 100, as before. In the Shrike, against one more Skua, it was 64 and is 59 (`practice=9 fights=150`), and in an arena with nothing but Bulwarks 59 and 61. With so few fights, four or five in a hundred are chance.

## What went wrong

**Ten minutes for a sheet of paper.** The first try did not come back. It was stopped after nine minutes, and a look into the running program showed it where nobody had expected it: laying the pieces of the skin side by side on their picture. Pieces end every five metres, so that none of them decides how small all others get, and which triangle belongs to which piece was decided by its middle. Other ships are curved, and made of many small triangles. This one is flat from end to end, and some of its triangles are as long as the ship. Divided by their middles they gave pieces like splinters of glass, which fit beside nothing. Now the hull is really cut every five metres, and the same step takes 14 seconds.

**Pipes that ended in the open.** In the drawing the pipes of the trench simply stop at the stern. In the first model they went on, bent outwards, and ended beside the engine: the thickest of them lay across the edge of the block, half in it and half in the air. One did not see it from behind, only from above. Now a pipe is told where on the face of the block it goes in, comes to that place at a right angle, and has a flange there.

**An engine one could look through.** From ahead the ring around each mouth was not there. Its faces looked the other way, and what looks away from the eye is not drawn. That has happened before with the same function ([every weapon its own door](40-every-weapon-its-own-door.md)): what it runs along on its way back is the outside, and this ring ran from the outside in.

**Flowers on the armour.** The first hits had rays, as in pictures of bullet holes. There were 34 of them, and they looked like flowers that somebody had painted. Without rays, half as many, and with the edge of the soot torn by noise, they look like something that has happened.

**A gun that put its elbow into the door.** The shoulder falls away ahead of the gun, by nine degrees. A gun that looks straight ahead therefore already dips its rear, and one that looked up as well went four centimetres into its own open door. The jack below it was too small for the height it had to reach, and its rod was four centimetres longer than its cylinder. `test_space` said both on its first run. The jack is larger now, the gun rises 12 centimetres higher, and it does not look up by more than nine degrees.

**More paint than memory.** The picture of 4096 by 4096 pixels is worked out pixel by pixel, each knowing where on the ship it lies. Every intermediate result was kept for all eleven million of them at once. With a picture a quarter as large that took 2.4 gigabytes, so this one would have needed more than seven. A pixel does not ask its neighbours, except for the slope at the very end. So noise and wear are worked out for half a million pixels at a time (`used` in {{file: tools/space/plated.py}}), and Blender's allocator gives back what has been freed (`freed_at_once` in {{file: tools/space/hull_kit.py}}). It is less than four gigabytes now, and not a pixel differs.

**Edges in the wrong paint.** When an edge is rounded, new faces come into being, and Blender has to be told what they are made of. Without a word they are of the first stuff in the list, which is the light paint. So everything dark had thin light edges, on this ship and on those before it, and one took it for wear. Now they are of what lies beside them (`rounded_creases` in {{file: tools/space/flowing.py}}).

**Light through a slit.** In the compartments of the guns there are lamps, and a door needs a gap of a centimetre to turn. Shut, two bright lines ran along each of them. A ledge lies below that gap now, as in any real door.

## Further reading

- Tanks of the 1970s and later whose front is many times as thick as their rear, and whose engine lies there under a grille.
- [The flying tank](38-the-flying-tank.md), which has its armour everywhere, and pays for it with its speed.
- The three drawings, and the rules they follow: `docs/superpowers/research/ships/drawn`, `tools/draw/README.md`.
