# Weapons out

{{figure: figures/10-weapons-out.png}}

## Why

Until now a fight began with a shot. In a film it begins earlier: hatches open, something heavy comes out and locks, and everybody knows what will happen now. That second belongs to the fight. It also gives everybody else something to see: a ship with its guns out in front of a station means something, and the people there should notice.

## The idea

**One number.** How far the weapons are out is a number from 0 to 1 that belongs to the rules. Whoever wants them out makes it grow, everything else makes it shrink, and only at 1 do triggers do anything. Pictures, sounds and marks follow from that number and remember nothing. So one can think better of it on the way, and nothing has to be wound back.

**Everybody keeps to it.** Raiders, patrols and the wingman have the same number and the same second. A rule only for the player would be a punishment.

**It must not cost a fight.** A trigger puts the weapons out as well, and if it is still held when they lock, they shoot. The key is there for whoever wants to be ready, or to look peaceful again.

## The details

**The rule.** Out takes 1.1 seconds, in 0.9. Flares are no weapon and always work.

{{code: src/game/sim/weapons.cpp#mounts}}

**Held in.** While the drive loads, in fast flight, in a lane and in a berth the weapons stay in the hull, whatever the hand says. So a flight out of a fight now has a price: three seconds without guns. And whoever is torn out of fast flight has to put them out first.

**Parts that move.** Our fighter now consists of fifteen things in the renderer: the ship, six lids, the two lasers and their arms, and five for the gun: a pair of arms twice, a sled between them, the gun, its barrel. Each part is a mesh of its own in the ship's file, and for each picture a function says where it is. Every part has its own stretch of the one number: lids first, then the arms, the barrels last. The stretches overlap, or it would look like a list being worked through.

{{code: src/scenes/space/mounts.cpp#mounts-of}}

A barrel overshoots by 3.5 percent and comes back. Nobody sees that it is 5 centimetres, but without it it seems to weigh nothing.

**Arms that keep the laser level.** An arm turns by 72 degrees, and the laser at its end does not turn with it. In a real machine a second arm would do that. Here it is enough not to turn it. At the end each laser looks where the pilot does, a moment late.

**A bay has to be there before one can open it.** The model is cut by a script, so a bay with ribs, pipes and lamps is a function more. What moves is left out when the script asks what can be seen and how much light gets where: a closed lid would make the bay under it black for ever, and behind a barrel that slides away a wall would be missing.

{{code: tools/space/fighter.py#weapon-bay}}

**A gun in the belly.** The gun for shells lies in a bay below the cockpit. Two pairs of arms let down a sled, both turned by the same angle around two axes, so that it stays level; they are one mesh, used twice. The gun hangs from a ring in the middle of the sled and turns there. Then the barrel slides 1.45 metres out of its case. To the sides the gun follows the pilot's aim all the way, up and down only a little: there is a ship above it.

{{figure: figures/10-belly-gun.png}}

{{code: tools/space/fighter.py#gun-bay}}

**Where a shot begins.** For the rules a shot leaves the middle of the ship: that is simple, fair, and one aims with it. One sees it leave the barrel. The picture moves it there and takes the difference away again within a third of a second, when the shot is 300 metres off. Raiders have two barrels, and they shoot in turn. Which one it was follows from the step in which the shot was fired, so nobody has to remember it.

**What others say.** Only in peace. A station gives no berth to a ship with its weapons out, and takes one back. A patrol says "weapons away" once; after nine seconds it goes into his file. Whoever looks into the barrels from close by says so, and after six seconds of it he runs.

{{code: src/game/life/contact.cpp#drawn}}

## In our code

`Ship::armed` and `ShipInput::armed` in `src/game/sim/world.h`, `mounts_step` in `weapons.cpp`, `weapons_held` in `journey.cpp`. Pilots put their weapons out within 2 km of an enemy (`pilot.cpp`). `src/scenes/space/mounts.*` says where parts are, `FightShown::mounts_show` moves them and lights the bays. In `tools/space`, `Ship.add(..., moves=...)` makes a part a mesh of its own.

## Checking it

`game_weapons` holds all triggers with the weapons in and expects nothing for five seconds, then the first shot 1.1 seconds after the wish, then half the time for half the way. `game_journey` lets the drive load while the hand insists. `game_contact` flies up to a trader and to a patrol, once obeying and once not. `space_steering_and_marks` goes through the number in 132 steps and asks whether a part ever jumps. `nothing_clips` in the same test loads the real model, puts points on every part, no farther apart than 6 centimetres, and moves them through 41 positions and seven aims. No point may lie inside of a lid, or deeper in the hull than the hull goes at that place. A look from below at every place says how deep that is, and since a bay is open, one sees its end there: so the same rule holds for what lies in the bay.

`check_ship.py` compares the hinges in the model with those in the program and notices a lid that is hinged elsewhere.

Three hundred fights between pilots, before and after: 57.3 and 57.0 percent won, the median 173 and 169 seconds. With 300 fights such a number is uncertain by 3 percent, so the balance has not moved.

## What went wrong

**Nobody would have seen it.** The first version worked in every test. From where the player looks, 34 metres behind his ship, a laser was 15 pixels wide on a screen of 2560x1440 and stood in the shade of a fin. It became 40 percent thicker, got two amber lamps at its back, lids that are orange inside, and a light in the bay that pulses while something moves. What a part looks like is decided where the camera stands.

**Two barrels for one gun.** At first our fighter kept the two barrels that it had always had below its wings, and both flashed at every shot. The shots came out of the middle. The player saw it at once: "when shooting there are gun flare effects on the left and to the right of the ship despite there being only one installed", and the barrels themselves he could not see at all from behind. They had been decoration since the first model, and nobody had asked what they shoot. Now there is one gun, one flash, one light, and the shot comes out of it.

**Through the hatch.** In the first version the gun turned around its rear end, where one pair of arms held it. Then a barrel of four and a half metres sweeps almost two metres to the side, through a lid that hangs down beside it. In the pictures that had been looked at the pilot aimed straight ahead. The player saw it in the first film: "When the gun pivots it clips through the opened hatch". The lids now fold back until they lie flat, the gun hangs below them, and it turns around its middle. The test that was written for it also found a fault that nobody had seen: a laser that looked far up dipped its rear end 18 centimetres into the engine.

**Runs want equals.** Places for moving things are reserved in runs, and all meshes of a run must have the same number of materials. A barrel has one, a lid two. The scene refused to open, and said why.

**A hand that let go.** The measured hand of `check_hand` holds the trigger only while it is on its target. It knew nothing of the new key, so its weapons went back in after every burst. It won fewer fights than it has to, and the test said so. In the game the wish stays until F is pressed; now the measured hand keeps it as well.

## Further reading

- Frank Thomas, Ollie Johnston, *The Illusion of Life: Disney Animation* (1981): overlapping action, and why heavy things move a little too far.
