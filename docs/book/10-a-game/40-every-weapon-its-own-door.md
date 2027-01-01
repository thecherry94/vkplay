# Every weapon its own door

{{figure: figures/10-lancer-open.png}}

## Why

A Lancer comes from far away, straight and fast, shows a lamp, shoots once and is gone. That is its sentence ([a purse for raiders](32-a-purse-for-raiders.md)), and the rules keep to it: it does not shoot before the lamp has grown for 1.2 seconds. But its body said nothing of that. It was a Skua in other paint with a lamp stuck on its nose, and from a kilometre away one could not tell the two apart.

Its first body of its own was wrong as well, and how it became the second is most of this chapter.

## The idea

**One closed hull, and a beak that is solid.** Who flies straight at people wants the thickest armour ahead. So the crest runs down in one line to a hard brow, and from there the bow falls steeply to a chin that is ahead of it, as on an icebreaker. A forged bar lies over that edge. Nothing in it opens, and there is no gap down its middle.

**Each weapon has a compartment of its own, and one sees which.** On the crest, before the seat, lies a long slot with two doors; out of it rises the lance. In each flank is a hole with a single door that swings up, and a gun comes out sideways. Shut, all of them are level with the hull, as in *Elite Dangerous*. The doors are dark on a light hull, so that one can count them before they open.

**Every strength has its other side.** What is behind the armour is all engine, and nothing covers it: three mouths above each other, pumps, pipes, an open frame. Who steps aside and lets him pass has that before his guns.

{{figure: figures/10-lancer.png}}

**The only ship that stands upright.** All others are wide and flat. The lines of this one lean: the chin is ahead of the crown, and body, frame and engines follow the same slant.

## The details

The jacks that carry the weapons are those of our own ships ([a ship that looks built](36-a-ship-that-looks-built.md)), a little smaller. The lance turns on its fork close to its rear end. Turned in its middle, its rear would have swung into the wall of its slot as soon as it aimed aside. The crest also falls away ahead of it by 14.5 degrees, so it lies slanted in its compartment and levels itself on the way out.

{{code: src/scenes/space/mounts.cpp#lance}}

A gun on a flank may not aim everywhere: inwards there is the hull, above it its own door. It stops before both. For the rules they are one gun, whose shells leave the right and the left barrel in turn.

The warning is the lamp of the rules, drawn: the number that they count up before he may shoot. Light runs through the coils to the tip of the lance and grows there. So the picture cannot promise anything that the rules do not keep.

{{code: src/scenes/space/fight_shown.cpp#lancer-lamp}}

## In our code

{{file: tools/space/lancer.py}} builds it, doors and lance included, and prints where each compartment lies; the same numbers stand in `mounts.cpp`. Nobody of ours sits in it, so it has no room to be seen from inside, but a pilot behind glass. `--set lancer=1` lets one fly it all the same, from outside: a held trigger loads the lance first (`loads_first`). `photo_theirs=1` puts the camera beside the raider who is closest.

## Checking it

`test_space` takes the Lancer through the same check as our own ships: every position between in and out, every corner of the cone it may aim in, each joint of its three jacks. Nothing may go through a door, a wall or a floor by more than 1.2 centimetres, and shut, all of it lies at least nine centimetres below the skin; here it is 16. `game_raiders` counts the passes of a Lancer and that none of them shoots before its time.

## What went wrong

**A pistachio.** The first bow was two blades of armour with the gun between them, which swung apart by 13 degrees while it loaded. It was a clear idea: the warning as a mechanism. Philipp flew it and said: "It looks like a pistachio that won't open properly. Each weapon hardpoint should get its [own] distinctive compartment slot." That was right. A warning that one has to explain is not one, and a bow with a gap down its middle looks weak however thick its sides are.

**A barrel below the cockpit.** The next draft gave the lance a long house on top of the hull. It was a compartment, but one that always stuck out. "Remember, retractable weapon compartments just like in ED." The house went, and what it had held went into the hull.

**Jacks stretched too far.** At first the jacks were as small as the guns. They reached, but the cylinder between their elbows would have had to be a third of a metre shorter than it is. Nobody would have seen that in a picture. The check that measures each rod did.

**A star nobody saw.** From beside the ship the light at the tip looked right. From the seat of whoever is meant, at 1.4 kilometres, it was a few pixels below the marks of the target. Far away it is now about three times as large, and close by it stays small.

**A grille beside its plane.** Philipp looked at a picture of the finished ship and wrote: "The gills of the vent or whatever that is is not positioned correctly. See it?" It was 32 centimetres off: wider than the slope it had been put on, and half of it over the edge. Nothing had ever asked whether the rim of an opening lies on the hull. Now `laid` in {{file: tools/space/fittings.py}} does, for every opening of every ship, and there were more: on the Lancer three others, on the Harrier six, two each on the Shrike and the Buzzard, and on the Gyrfalcon as well. Those on the wrong place were moved. Those on a gently curved back, a few centimetres off, bend with it now, as sheet metal would. More than six centimetres stop the program.

**Engines one could look through.** The plates on the mouths seemed to float beside nothing. The tubes below them were there, but inside out: their walls looked inwards, and what looks away from the eye is not drawn. The function that makes such tubes had been wrong from the beginning, for the engines of the Shrike, the Gyrfalcon, the Buzzard and the Harrier as well, where plates and glow had hidden it. All of them have been built anew.

**A ship too many.** With the new Lancer no station arrived any more: the one table that holds all triangles was full. Every one of our own ships lay in it twice, as it is and with its engines dead, 130,000 triangles for three plates that do not shine. What burns is a small thing of its own now, which goes when the engines do.

**Ghosts.** While that was changed, somebody read what happens when a fight begins anew. Hulls, glass and pilots of the new ships were forgotten there: they stayed where they had been, and as there are four places for each kind, after the fourth fight there was none for the player. A test starts eighteen fights one after the other now: the first version of it had seven, and with 14 places for glass it would not have noticed those.

**The wrong engine went dark.** A Lancer has three nozzles above each other and two engines, one above and one below. The program took the first engine for the first nozzle, the second for the second, and nothing for the third. So whoever shot its lower engine to pieces saw the middle one go out, and the lowest burnt on. The Buzzard and both corvettes of ours had a middle nozzle that nothing could put out. Which engine feeds which nozzle is written down now (`Engines::engine`); one that lies between two hangs on both: with one of them gone it stutters, with both it is dark.

**A lance that was out, and shone.** Its two weapons stood in the list of parts as `weapon`, a word for guns that are good for everything a raider fires. That was true of the ship before. Now one of them is the lance and the other the guns, and with the lance shot to pieces the rules let it shoot on, half as strong, while its beam was drawn by whether the guns were whole. It was also drawn twice, once for each of two lasers at the same place. They are called `laser` and `gun` now, and each is gone when it is gone.

## Further reading

- Bows of icebreakers and of old rams, whose chin is ahead of their deck.
- *Elite Dangerous* and its hardpoints: hatches that are the hull again when they are shut.
- [A ship that turns](39-a-ship-that-turns.md): another body that begins with what it is for.
