# The flying tank

{{figure: figures/10-buzzard.png}}

## Why

Three ships that one can buy were made to go somewhere: the Harrier to be flown well, the Gyrfalcon to come and be gone, the Shrike to aim once. None of them stays. The Buzzard is for a pilot who would rather be the place to which the others come. It is the slowest and turns the least, 42 degrees a second, and has more shield and hull than anything else one flies alone.

Such a ship is easily dull. If one can neither chase nor flee, there has to be something else to decide, and for the Buzzard that is what it shoots with. A large laser on each pod and a large gun on its roof all follow the pointer, and together they empty their store faster than it fills.

## The idea

**The answer to being surrounded.** Small ships and missiles are what a slow one cannot get away from. So its key B is a wave of splinters to all sides, as tanks throw them. Missiles within 220 metres end. A Gnat within 130 metres is gone, and a Skua loses a part of its shield. The price is paid by the guns: a third of their store. Whoever throws splinters has less to shoot with for some seconds, and with a store that is nearly empty there are none.

**Bursts, not lines.** The first picture of it was made of streaks that flew out to all sides, and it looked drawn. Now the launchers on the hull go off with fire and smoke, and within a quarter of a second there are some thirty small bursts around the ship, each with a flash, a ball of fire that turns to smoke, and a few sparks. Straight ahead there are none, or one would lose sight of whom one shoots at.

{{figure: figures/10-splinters.png}}

**Nothing is in the middle.** The pilot sits at the left, the gun lies at the right. That gives it a face. It also found every place in the program where somebody had taken for granted that eyes are in the middle of a ship.

## The details

The wave runs out in half a second. In each step whatever is within its reach by then is looked at: missiles that are inside end, ships are hurt once, when it passes them. What has no part in the fight, a ferry or a freighter, is left alone.

{{code: src/game/sim/weapons.cpp#splinters}}

What one sees comes from the same event and has a life of its own: bursts that wait for their moment and drift along with the ship.

{{code: src/scenes/space/splinters_shown.cpp#splinters-shown}}

## In our code

{{file: tools/space/buzzard.py}} builds the hull, {{file: tools/space/cockpit_buzzard.py}} the room ([a room for each ship](37-a-room-for-each-ship.md)). Its numbers stand in `assets/game/tuning.txt` under `buzzard.` and `splinters.`, its weapons in `arms_built`, how they come out in `holes_of` in `mounts.cpp`.

## Checking it

`game_ability` puts missiles, two Gnats, a Skua and a shuttle around one and presses the key. `game_climb` buys it and takes it into the harbours of all ten stations. `test_space` follows each of its weapons out of its hole, and looks out of its seat. In `check_fight practice=10 flies=1` a pilot of the program who does not know the key wins 70 of 100 against a Marabou and four Gnats. The first idea, two Skuas more, he lost forty times out of forty.

## What went wrong

**A beam through the pilot.** One's own beams pass beside the canopy ([a place to sit](26-a-place-to-sit.md)). Beside meant 1.6 metres from the middle of the ship, and he sits 3.3 metres to the left of it. The test looks at 3750 aims from each seat, so it said so before anybody saw it.

**A long gun on a flat roof.** The rail gun is so long that its rear end dipped 29 centimetres into the roof when it looked up. It looks up by six degrees at most now, and its jack is a little larger. Shots do not mind: they fly where the pilot aims.

**A test that ran away.** The first test of the splinters failed, with all missiles still there. It had let them fly away from the ship, and they were faster than the wave.

## Further reading

- Photographs of the launchers on the turret of a tank, and of what they throw: a half circle of small clouds within a second or two. The dischargers on this hull are modelled after their arrangement, in rows and tilted outwards.
- [A purse for raiders](32-a-purse-for-raiders.md) says how ships end, and [Effects without memory](05-effects-without-memory.md) what flashes, fire and smoke are made of here.
