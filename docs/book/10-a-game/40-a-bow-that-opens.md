# A bow that opens

{{figure: figures/10-lancer.png}}

## Why

A Lancer comes from far away, straight and fast, shows a lamp, shoots once and is gone. That is its sentence ([a purse for raiders](32-a-purse-for-raiders.md)), and the rules keep to it: it does not shoot before the lamp has grown for 1.2 seconds. But its body said nothing of that. It was a Skua in other paint with a lamp stuck on its nose, and from a kilometre away one could not tell the two apart.

A sentence like that is only fair if one can read it in time. So the warning became the shape.

## The idea

**The warning is a mechanism.** The bow is two blades of armour with the gun between them. Shut, they are the best protection a raider has. To shoot he has to open them, and then there is a slit of light that gets wider and wider, for 1.2 seconds, straight ahead. Nobody has to learn what that means.

**Every strength has its other side.** What is behind the blades is all engine, and nothing covers it: three mouths above each other, pumps, pipes, an open frame. Who steps aside and lets him pass has that before his guns. The two halves of the advice, step aside and then shoot at his engines, can be seen on the ship.

**The only ship that stands upright.** All others are wide and flat. This one is twice as high as its blades are wide, and its lines lean: the chin is ahead of the crown, and the body, the frame and the engines follow the same slant. From ahead it is a thin line, which is what somebody would want who flies straight at people.

{{figure: figures/10-lancer-open.png}}

## The details

Each blade turns outwards by 13 degrees around a line that leans as it does. A hinge that stood upright would have pushed the crown of the blade into the cabin while its chin was still in the way of the gun. Two rams hold each blade, and they are the ones from the jacks below our own weapons ([a ship that looks built](36-a-ship-that-looks-built.md)): a cylinder that looks at where the rod is, and a rod that looks back.

{{code: src/scenes/space/mounts.cpp#blades}}

How far the bow is open is the lamp itself: the same number that the rules count up before he may shoot. So the picture cannot promise anything that the rules do not keep. With its weapons out and nobody before it, the slit is two hands wide.

There are two lights. A weak one between the blades shows their inner sides and falls out through the three gills in each. A strong one before the bow only shines ahead, onto whoever is meant.

{{code: src/scenes/space/fight_shown.cpp#lancer-lamp}}

## In our code

{{file: tools/space/lancer.py}} builds it, blades included, and asks at six positions between shut and open whether a blade touches anything. Nobody of ours sits in it, so it has no room to be seen from inside, but a pilot behind glass. `photo_theirs=1` puts the camera beside the raider who is closest, which is how the attack was looked at.

## Checking it

`test_space` opens the bow in sixty steps: shut, a hand wide at each side with its weapons out, 1.5 metres when it shoots; no step larger than six centimetres; rams that are never pulled out of their cylinders. `game_raiders` still counts the passes of a Lancer and that none of them shoots before its time.

## What went wrong

**The body was in the way.** The first draft of the blades touched the body in 301 places, and did so while they were shut: its bow was wider than the room between them. Now it is narrow as far as the blades reach and steps out right behind them. That step is what makes them look like something that was put on.

**Engines one could look through.** The plates on the mouths seemed to float beside nothing. The tubes below them were there, but inside out: their walls looked inwards, and what looks away from the eye is not drawn. The function that makes such tubes had been wrong from the beginning, for the engines of the Shrike, the Gyrfalcon, the Buzzard and the Harrier as well, where plates and glow had hidden it. All of them have been built anew.

**A ship too many.** With the new Lancer no station arrived any more: the one table that holds all triangles was full. Every one of our own ships lay in it twice, as it is and with its engines dead, 130,000 triangles for three plates that do not shine. What burns is a small thing of its own now, which goes when the engines do.

**Ghosts.** While that was changed, somebody read what happens when a fight begins anew. Hulls, glass and pilots of the new ships were forgotten there: they stayed where they had been, and as there are four places for each kind, after the fourth fight there was none for the player. A test starts seven fights one after the other now.

**A warning nobody saw.** From beside the ship the light in the bow was too much, and covered all of it with a yellow fog. From a kilometre away, before a bright planet, it was a dot. It is two things now: up close small, so that one sees the bow; far away a star whose size on the screen no longer shrinks with the distance.

## Further reading

- Bows of icebreakers and of old rams, whose chin is ahead of their deck.
- [A ship that turns](39-a-ship-that-turns.md): another body that begins with what it is for.
