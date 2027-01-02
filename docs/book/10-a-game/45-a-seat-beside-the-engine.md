# A seat beside the engine

{{figure: figures/10-gnat.png}}

## Why

The Gnat is the smallest thing that fights: it comes in threes to sixes, and one hit is enough ([a purse for raiders](32-a-purse-for-raiders.md)). It had been put together from tubes and boxes, 724 triangles with a blob of dark glass, and seen from a Sparrow at 300 metres that was enough. Then Philipp chose its new shape from three drawings and said what else it is to be: "Gnat can be the crappy starter ship or one of them. For this Gnat C is perfect."

So one ship has two lives. Six of them have to fit into a frame beside everything else, and one of them has to be somebody's first own ship, seen from a hand's breadth away, with a place to sit in.

## The idea

**The mass sits beside the pilot, not behind.** Every other ship of ours is a body with somebody in the middle. Here two hulls are bolted together: at the left a high box of armour over the one engine, at the right a lower one, farther ahead, with the seat. Nothing is alike on both sides, and that is what one remembers.

**Flat plates, and few of them.** All of it, the pilot behind his glass and four doors included, is 20,500 triangles; a Lancer has 76,600. The box is ten planes, the body around the seat ten, and below them lie two dark hulls. They are not modelled corner by corner but as what lies behind a list of planes. Then the gap between armour and hull, or the thickness of a plate at the stern, is the same list moved inwards by five centimetres.

**Mended, not dirty.** What makes a cheap ship believable is not rust all over. It is a plate from another ship, a sheet with six screws over a hole, a lever that is bolted onto the stump of the first one. Each of them is a thing somebody did on purpose.

{{figure: figures/10-seat-gnat.png}}

**A tub as wide as a pair of shoulders.** The room is 96 centimetres wide, the Buzzard's 2.37 metres. There is one large pane ahead, a round scope, two small screens that are no pair, and beside the left sill, so close that one could touch it, the box with the engine in it.

## The details

A plane is a place on it and the way it looks. A hull is a large cube from which everything beyond each plane has been cut away.

{{code: tools/space/gnat.py#planes}}

The weapons lie in two compartments of 40 by 152 centimetres below two doors each, a laser in the edge of the box and a gun beside the seat. They are those of our other ships at half and at 0.38 of their size, on the same jacks at 0.4. What is new is that a hole may lie on a slope: whatever stands there looks neither into the skin nor so far away from it that its rear end does.

{{code: src/scenes/space/mounts.cpp#small-holes}}

Both paints share shape, relief and roughness. Only the picture of the colours is there twice, 2048 pixels wide, so the second paint costs some six megabytes on the card. The raiders' is bone with a line of red. The other is a worn grey green, with a yellow mark of which half is gone, two plates out of a bone-coloured ship and one that nobody has painted yet.

The raider keeps his numbers. For somebody who owns one there is a kind of its own, `GnatOwn`, as the Sparrow is one beside the fighter: the same shape, other numbers, and nothing of what raiders do.

**A career begins in it.** After [the first night](33-the-first-night.md) a pilot wakes up at Tarn with 140 credits, a debt of 1,500 and a Gnat, and the Sparrow for 6,000 is the first thing he saves for. So the small ship needs small work. It carries two tonnes and has one folding seat, whoever takes that pays a third of what others pay, a small lot brings what a small lot is worth, and at each station there are two parcels that fit behind any seat. Everybody else finds the same offers as before.

{{code: src/game/life/purse.h#small-work}}

**What a workshop says to somebody with 300 credits.** There are limits and ready-made fittings for the Gnat as for all ships ([room for two wishes](44-room-for-two-wishes.md)), and the cheapest of these costs 18,000. So it also says what is free, which is to aim a weapon oneself, and that a Sparrow costs 6,000 and does more for him.

**What its key does.** Every ship can do one thing that no other can ([the next ship](34-the-next-ship.md)). The Gnat's old engine gives all it has for a second and a half, twice its boost and straight ahead. Then it coughs for six seconds: no boost, no burst.

{{code: src/game/sim/ability.cpp#kick}}

Worked out on paper that was all, and it was of no use: after seven seconds he would have been as far away as if he had simply kept the boost on. But an engine that coughs cannot brake either. So the ship slides on, and now it is 24 percent farther away, on a course that its pilot can hardly change any more. Flame, light, trail and hum of an engine all follow one number, and when that one stutters, one sees and hears it at once.

## In our code

{{file: tools/space/gnat.py}} builds the ship with both paints, {{file: tools/space/cockpit_gnat.py}} the room. `--set gnat=1` flies it, `practice=12` tries it against a Skua and two of its own kind. Nobody sells it: it is a row in `kOwn` without a price, which the workshop shows only to those who have one, and `career_begins` gives it to every new pilot. Who has flown before keeps his Sparrow: until then no saved pilot said that he had one, since everybody had, so the file now says it only of those who have none.

## Checking it

`test_space` follows both weapons through every position, and from the seat it asks for five screens, a free view ahead and the ship itself at both sides. `game_climb` takes one through the workshop and into the harbours of all ten stations, and buys the first Sparrow. `game_career` flies a whole first evening, each way of it, with a minute for reading at each station: 54 to 75 minutes until the 6,000 are there, 67 on average over four of them. `game_career_fights` lets raiders tear him out of his first trips: a middling pilot of ours comes home 87 times of 100, a good one 98 times, and in a Sparrow 98 and 99. `game_raiders` and `check_fight practice=3` say that the swarm is no more dangerous than before: a pilot who flies well beats six of them always. He needs 83 seconds for that and needed 66, since the new body is compact where the old one stretched its jets to all sides, and that is harder to hit.

## What went wrong

**A ship as wide as its mirror image.** Shots and rocks meet a shape that a program measures from the model. To be fair it measures every ship together with its mirror image, so that nobody is easier to hit from one side. For a ship whose sides have nothing in common that meant 49 cubic metres instead of 38, and a block of nothing above the seat that stopped shots. The Gnat is measured as it is.

**A slope that nobody could see.** The rule for every seat is that one sees one's own ship on both sides. At the left that was no question. At the right the plate falls away from the sill, and the pilot's eyes lie eleven centimetres below the plane of it: he could not have seen a hand's breadth of it, wherever he looked. No change to the plate would have helped without another ship coming out. So something has to stand there: a rail to climb in by and a searchlight on a post. With both, 72 of 460 looks to the right meet the ship, and 203 to the left.

**A beam beside his ear.** At first the laser lay beside the seat and the gun in the edge of the box. Its beam then passed his head at 1.2 metres, and whatever is drawn so close to the eye is cut off a little before it, or it would fill the picture. So whoever looked aside while he fired saw a beam begin in the middle of nothing. `test_space` looks for just that, and found 2,214 such looks; now it finds none. The two changed places. That is better anyway: the laser lies next to what feeds it, and the gun is heard where it is.

**The rear end of a gun.** In a hole on a slope, "up" for the pilot is half sideways for the gun. Aimed as high as it goes, it put its rear end 2.1 centimetres through its own open door. It stops a little earlier now.

**Pale edges.** In the first picture a thin light line ran along every edge, straight through the red band. The edges of a hull are rounded by two narrow strips, and a strip that runs along the whole ship was too long to count as a part of the plate beside it and too narrow for a place of its own on the picture. So it got the plain colour that is kept for splinters. Now a strip narrower than five centimetres belongs to the plate beside it, however long it is.

**A fire that nobody could put out.** What burns in an engine goes when the engines are out. The rule looked at the first two parts of a ship, since every ship had two engines and they stood first in the list. The Gnat has one. Its second part, which does not exist, was always whole, so a dead Gnat would have burnt on. Now it asks for engines.

**Shots that began behind the ship.** A shot is drawn from the barrel and slides within a third of a second to where the rules have it. For that the picture has to know where the rules let it begin: half a ship ahead of its middle. It took 18 metres for the length of every light ship, and a Gnat has six. So its shots seemed to begin six metres behind its barrels.

**Figures behind the dials.** The displays came from another branch and met this seat for the first time when both were joined. In the look called Ember two round instruments stand between the screens. Here the screens are so close together that the hull's "100" and half of the enemy's name lay behind them. The test that looks for words over words said nothing, because a dial is no word. Now it knows dials as well, and it found a second place at once: while docking, on a picture of 1920 by 1200, an answer ran under the speed. In a tub as narrow as this one the words now move outwards, as far as the dials need; on no other ship does anything change, not by a pixel.

**6,000 credits in twelve minutes.** The jobs had been made for ships that carry twelve tonnes and more, and nobody had asked how long the first ship takes to earn. Somebody who chose well took four passengers at a time through a cockpit in which there is hardly room for one. That is why there is one seat now, and why it is cheap.

**A fight without a pilot.** The first numbers about his first raiders were terrible: 13 of 100 came home. They were also the same for a good pilot and a bad one, to the digit. Whoever changes into another ship leaves the pilot behind who flies it in a test, so nobody had been at the stick. Two numbers that should differ and do not are worth more than one that looks right.

**A number that did nothing.** The same showed a mistake in the kick. How well the ship brakes while the engine coughs was a number in `tuning.txt`, and with 0.35 and with 0.25 it came to rest at the same metre. Flight brakes with the stronger of two things, the grip of its jets and the push of its engine, and only the first had been made weaker.

## Further reading

- Photographs of the Rutan Boomerang and of the Blohm & Voss BV 141: two aircraft whose sides have next to nothing in common, and which flew well.
- [Every weapon its own door](40-every-weapon-its-own-door.md) says how a hatch becomes hull again, and [a room for each ship](37-a-room-for-each-ship.md) how rooms are built.
