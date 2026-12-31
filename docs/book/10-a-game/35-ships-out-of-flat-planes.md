# Ships out of flat planes

{{figure: figures/10-shrike.png}}

## Why

The first ships of the game were put together from one kit: round engines, tubes, boxes with grooves. Each of them was fine, and beside each other they looked like brothers. Philipp said so when the next one was shown: every ship needs a silhouette of its own. So before there were more of them, there had to be another way to build one.

## The idea

**Few planes, and all of them large.** We looked at some 45 ships of another game, in full size and from several sides, and wrote down in words what they have in common ({{file: docs/superpowers/research/ships/elite_looks.md}}). A hull there is a handful of large flat faces that meet in clear edges. Seams follow those faces. Small things stand in few places, and everything between them is empty.

**The outline first.** A ship is recognised by its black shape long before anybody sees a rivet. So each begins as a question that has nothing to do with parts: what does it do, and which posture says that? The Shrike lines up and shoots once: two prongs, the cockpit in the notch between them, the gun below it. The Gyrfalcon falls out of the distance on somebody: a point, and wings laid back.

**A weapon has to have been somewhere.** A gun that folds out must fit into the hull when it is folded in. That sounds like a matter of course, and it decides how large a gun may be.

## The details

**From a cage to plates.** A hull is written as a few cross-sections, each a line of corners from the top to the bottom of one half. Between them lie flat strips. Faces in one plane are joined, then seams are cut where a builder would have put them, and at last each face is made a little smaller and raised by three centimetres. What stays behind between two of them is the seam. (That is how both ships were made at first, and how their doors and small parts still are. Their hulls are another story now: [A ship that looks built](36-a-ship-that-looks-built.md).)

{{code: tools/space/facets.py#seams}}

**Holes with doors.** A place for a weapon is a frame: its middle on the skin, one axis out of the hull. From that alone follow the hole, its rim with lamps and ribs, the two doors that are the skin of the hull while they are shut, and what lifts the weapon out. The script refuses to write a ship whose weapon does not fit:

{{code: tools/space/facets.py#fits}}

**In the program** the same frames stand once more. First the doors turn, then a jack rises, then the weapon turns to where the pilot looks. It lies along its hole until it is out of it.

{{code: src/scenes/space/mounts.cpp#holes}}

**Another thing to do in each.** The Shrike's gun glows for 0.6 seconds before it goes off, so one has to go on aiming, and whoever is hit is thrown off his course. Its key shuts two plates before the bow for four seconds, and hits from ahead do a third. The Gyrfalcon dives: three seconds in which it is half as fast again and hits half again as hard, hardly turns, and has no shield. One is for standing, the other for not being there any more.

**They break where they are thin.** The script tears each hull into eight pieces, two beside each other in four rows, cut a little askew. So a Shrike that dies leaves pieces of a Shrike.

## In our code

{{file: tools/space/facets.py}} has cages, seams, plates and holes, {{file: tools/space/hull_kit.py}} what both ships share: stuffs, weapons' sizes, doors, pieces. {{file: tools/space/shrike.py}} and {{file: tools/space/gyrfalcon.py}} are the ships, each some hundred lines, with nothing baked. {{file: tools/space/outlines.py}} puts the black shapes of all ships beside each other. The rules of their keys are in {{file: src/game/sim/ability.cpp}}, the gun's picture in {{file: src/scenes/space/bow_shown.cpp}}.

## Checking it

`test_space` puts every weapon that can be bought into every hole of both ships, moves it from folded in to folded out in 44 steps, turns it to nine directions, and asks how deep any corner of it is in a door or in the wall. The answer is two millimetres at most. It also compares the mouths that one sees with the places from which the rules shoot. `game_climb` lets both fly by themselves into all ten berths: none is touched.

How strong they are was measured with a pilot of our own in the training fights made for them: the Shrike beats a Bulwark and two Skuas in 68 of 100 fights, the Gyrfalcon a Marabou and a Skua in 79. Against the best that raiders have both lose, as does everybody else.

## What went wrong

**Nine drafts in one evening** were thrown away together. Each had a gimmick for a shape: a ring, a fan of fins, a claw. They were different from each other, and none was a machine that somebody would build. A silhouette of one's own is not enough; it has to follow from what the ship is for.

**A gun of nine metres.** The first Shrike carried one along its whole length. It looked mighty, and there was no place in the hull where it could have been before. Weapons have a size now that belongs to the size of the ship.

**A floor over the hole.** Doors opened, the laser rose, all tests passed. A look from close by showed a sand-coloured plate between the doors where the hole should have been. The shoulder of the ship had both its sides already, was mirrored once more, and the copy that had no hole on this side covered the one that did. The tests had asked only about the parts that move. Now they look into each hole as well: it said one centimetre, and says 105.

{{code: src/scenes/space/test_space.cpp#open-holes}}

**Two rows too few.** With two more kinds of ship there were 32, and one table of shapes and parts still had room for 30. The last two kinds are the mouth of the black ship's beam and what feeds its shield, so everything worked until the first night came to its beam, and then the game crashed. All tests of the new ships had passed; the round of all tests before an installation found it. The count follows from the list of kinds now, a table of another size does not compile, and the tests of the rules check each access.

**A slope of a few degrees.** A laser that looks ahead in a hull that rises towards its cockpit stands askew in its hole, and went four centimetres into its door.

## Further reading

- What is common to the ships of other games, in our own words: `docs/superpowers/research/ships/elite_looks.md`, `docs/superpowers/research/ships/space_shapes.md`.
