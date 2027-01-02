# A purse for raiders

{{figure: figures/10-kin.png}}

## Why

Philipp flew the corvette and said what was missing: ships that one flies by hand, light, medium and heavy ones, with more and larger guns. Ships with more guns need two things that were not there. Guns have to come in sizes and in mounts, or a second one is only a number. And the fights have to bear a player who begins weak: the fighter of the first weeks was already strong enough for
anything one met. So before the first new ship comes, everything around it changed: how a ship shoots, who comes, and what somebody has at the beginning.

## The idea

**Guns are mounts.** A ship has a list of places for guns. In each lies a weapon of a size, and each is *gimballed*, so it follows the pointer by itself, or *fixed*, so it looks where the nose looks, hits two fifths harder and draws less. Whoever trusts his hand gets more out of the same hatch. Raiders shoot with the same list.

**Three sets.** A button fires whatever has been put on it, and there are three such orders: `U` takes the next. With two guns that is a luxury. With six it is the difference between a ship and a panic.

**One store.** Everything that shines or throws takes energy from one store, which fills by itself, faster with more power on the weapons. Heat stays beside it, mostly for lasers. An empty store can be waited for, a hot laser can be put away; so they are two arcs beside the crosshair and not one.

**Flares blind a gimbal.** A mount that aims for itself looks at what is bright. Whoever is aimed at and throws a flare has a few seconds in which such guns look elsewhere, as in Elite Dangerous. A fixed gun does not care.

**Attacks cost points.** How many raiders are there and how many shoot at one are two different numbers. A gang has a purse, and each attack is paid out of it: one point for a Gnat, four for a Skua, seven for something large, and two more if he comes from where one cannot see him. Whoever finds no money left flies along, in view, and waits for his turn. It is an idea of many good fights with many
enemies; here it says how dangerous beginners are (8 points) and how dangerous the best (14), without a word about how many of them there are.

**One sentence for each raider.** *It comes from far away, shows a lamp, and hits once*: the Lancer. *It is never alone, and one hit is enough*: the Gnat. *Do not stay in front of it*: the Bulwark. The first time that a kind comes, it comes alone, so that one can read its sentence before it stands in a longer text.

## The details

{{code: src/game/sim/weapons.cpp#gun-aims}}

{{code: src/game/fight.cpp#purse}}

**Nobody waits behind one's back.** With three allowed to attack there were 1.2 on average. The others waited wherever they were, and from there their turn took ten seconds to begin. Now whoever waits flies to a place ahead of the player, where he is seen and has a short way.

**A straight line as a present.** After an attack a raider flies on for almost two seconds without a turn. To him it costs nothing, and to somebody who has just been shot at it is the moment he has been waiting for.

**The danger of a way** is a number of each place in `system.txt`. It says how likely beginners, experienced ones and the best are, and it stands beside the goal before one leaves, in the same words as on the page of a job.

{{code: src/game/life/practice.cpp#practice}}

**A fight for nothing** is a world set aside. The fight, the berth, the hall and the station's screen are put away as they are; the same rocks get one ship and a gang; and afterwards all of it is put back. So nothing has to be undone, and nothing can be forgotten. Somebody who closes the game in the middle of it is saved in his berth.

### How they end

{{figure: figures/10-ends.png}}

A raider without a hull used to be a ball of fire in the same step. "Can we also make the fighter ship destructions more epic and cinematic? Like in Freelancer and Elite [...] The ship shuts down first with quick small sub-explosions and stays intact for a while or breaks in two or three before exploding completely in debris?" To the rules nothing has changed: the ship is gone at once, whoever shot it is paid, nobody aims at it any more. What stays is a *wreck* that is still the whole ship. Its engines cough and go out, whatever hit it last throws it round, small things in it burst faster and faster, and after one and a half to three seconds so does all of it. One in three breaks into two or three parts before that, and one in six still bursts at once, since a fight needs that, too.

The eight pieces of a hull are written down with their places in it, so they lie exactly where they were when it breaks. Parts that hang together are pieces with one common place, way and turning, and an arm to each. The blasts before the last one are small on purpose: in the first version they were so large that one saw fire tumbling, and no ship.

{{code: src/game/sim/wrecks.cpp#ship-ends}}

A dark ship before a dark sky cannot be seen, and that was the next thing Philipp said: "When they die in front of the dark background of space you barely see it anymore." So the ship shows that something in it is about to give way. Currents jump over its hull, each for a tenth of a second or two, between two places that are found by following a ray inwards until the measured shape is reached. A glow in its middle flickers, and grows in the last 1.3 seconds from an eighth to all of it. Both are lamps as well, which matters more than the arcs themselves: what one recognises at 230 metres is the hull that they light. `--set visit=4 --set ends=2@60 --set apart=8` puts the three raiders that far away.

## In our code

{{file: src/game/raiders.h}} says who comes. Places and sizes of guns are in `assets/game/hulls/guns.txt`, weapons in `tuning.txt` (`size.*`, `fixed.*`, `dazzle.*`, `bow.*`, `fight.*`). `tools/space/kin.py` writes the Sparrow, which is our fighter with other paint. Lancer and Bulwark were a Skua and a Marabou in that way until January 2027 and the Gnat a few tubes; they have bodies of their own now ([every weapon its own door](40-every-weapon-its-own-door.md), [armour that ends](43-armour-that-ends.md), [a seat beside the engine](45-a-seat-beside-the-engine.md)). `kin.gltf` names the file of the
fighter instead of copying it.

## Checking it

`game_guns`, `game_raiders`, `game_practice`. `check_fight practice=1 skill=0.8` flies the fights of the workshop alone, in the Sparrow as one gets it, and says what everybody did meanwhile. A pilot who flies well wins against three beginners 96 times of 100 and needs 165 seconds, against six Gnats always, in 83 seconds, and against a Bulwark with a Skua about one time in five. On a real trip, with
a wingman, it is 100, 93 and 78 of 100 for beginners, experienced ones and the best.

## What went wrong

**Six minutes against three beginners.** The first simulated fight in the Sparrow took 367 seconds, and 13 of 60 had no end after ten minutes. A trace showed why: a raider's shield came back within 40 seconds, and a pilot who is shot at by the next one never stays with the first. With half the firepower that was enough to undo everything. Raiders' shields now need a minute or more.

**A Gnat nobody could reach.** It flew 225 metres a second, the Sparrow flies 180. What is quick on paper was only away. At 185 it is still hard to follow, and the fight takes a third of the time.

**Armour that looked at its owner.** The plates before the Bulwark got sixty smaller ones with bolts, and in the picture nothing had changed. They were all there, on the inside. The corners went round the other way, and what a plate calls its outside follows from that.

**Three of them in a file for one.** The arena said that a Bulwark is won against in 24 fights of 100. Its three waves had brought three. A number is about what has been measured, not about what one has asked.

**Help that needed nobody.** With weaker raiders the two fighters of the Watch won every fight in a broken lane, 100 of 100, and every freighter was saved while the player looked on. The tests ask for both ends of such a scale, too hard and too easy, and said so. The gangs there are larger now: 95 of 100, and three of twelve freighters are lost if nobody helps.

**A gun that nobody wanted.** After an evening with a fixed cannon Philipp wrote: "Aiming with the non gimballed weapons is really difficult for the reward they bring." Half of that was a mistake. Whoever pressed both buttons aimed for the lasers, straight at the enemy, and the cannon beside them got no lead, so against anybody who flew across it could not hit at all. Now each fixed gun
looks for itself: whoever is within 1.3 degrees of the place where its own shots would meet him is met, and at 2.8 degrees nothing helps any more. The brackets turn green when it is so. And it hits 1.4 times as hard, not 1.25.

{{code: src/game/sim/weapons.cpp#snap}}

## Further reading

- Michael Dawe, "Beyond the Kung-Fu Circle: A Flexible System for Managing NPC Attacks", *Game AI Pro*, chapter 28, 2013: attacks that cost points.
- Chris Butcher and Jaime Griesemer, "The Illusion of Intelligence", GDC 2002: enemies that one can read.
- The research behind the ships to come: `docs/superpowers/research/ships/second-draft.md`.
