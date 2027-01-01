# A ship that turns

{{figure: figures/10-harrier.png}}

## Why

The Harrier is the first better ship that one buys, and the one that the Watch flies. Its task fits into one sentence: point the nose first, then shoot everything at once. Its key B throws the bow round while the ship flies on as it flew: 168 degrees in 0.7 seconds, where it turns 37 otherwise.

Until 2027 none of that was to be seen. It had been built from the kit of the corvettes, four times too large and then made smaller, and looked like a second Sparrow: a pointed body, two round engines behind, two fins. Worse, nobody could have said what made it turn. So it got a body that begins with that question.

## The idea

**The longest lever.** Whoever wants to turn something heavy pushes at its ends. Ahead of each shoulder a drum lies in a fork, with two mouths up and two down, and behind each of them, as far back as possible, stands an engine. What lies between has nothing to do but hold them apart, so it is a girder that one can look through. From above the ship is a kite between four blocks, and no other ship of ours is like that.

**The mechanism moves.** The drums turn with the stick, and gas comes out of them as hard as the ship is being pulled: both the same way when the nose goes up or down, against each other when it rolls or swings to the side. At the snap turn they give all they have. One can see why this ship turns, and from outside one can see a moment earlier that it will.

**What is solid, what is machine.** The blocks are blue, the hull is grey, whatever joins them is black. Armour stops where nobody would pay for it: along the girder, and on the back between the end of the cabin roof and the stern, where five pipes lie open.

{{figure: figures/10-seat-harrier.png}}

**The smallest bridge of a navy.** Everything the pilot reads hangs on a rail of two steel tubes that bends around the seat. Each screen sits on a carriage with four rollers and a brake, and between them one looks through to the ship. There is a gyroscope in a cage, and an engine telegraph as old steamers had it.

## The details

A drum is one matrix. It lies in its block, which is rolled outwards by 14 degrees, and turns around its own axis. How far follows from how the ship is being pulled, and a second of one's time at the stick is enough to see the rule.

{{code: src/scenes/space/mounts.cpp#drums}}

What "being pulled" means is worked out from the ship alone, for everybody who flies one: how much its turning has changed within the last tenth of a second, and a third of what it turns with now. Nothing is asked about the stick, so a pilot of the program moves the drums as well as somebody at the keys.

The weapons lie in holes below doors and stand on jacks as in the other ships ([a ship that looks built](36-a-ship-that-looks-built.md)). The large gun has the whole belly for itself, 5.65 metres long.

## In our code

{{file: tools/space/harrier.py}} builds the hull in two minutes, {{file: tools/space/cockpit_harrier.py}} the room in four seconds. Its seat is a row in `cockpit.cpp`, its holes are in `mounts.cpp`, the gas is `drums_blow` in `fight_shown.cpp`.

## Checking it

`test_space` follows each weapon through every position, as for the others, and asks of the drums that they never leave their forks, that both look up and down at rest, and that roll and yaw turn them against each other. It also looks out of the seat in 460 directions at each side, from 25 to 135 degrees and from 34 degrees down to 4 up, and counts how many of them meet the ship.

## What went wrong

**A ship one could not see from its seat.** The first body passed every check but that one: 31 of 460 looks met it, where the Shrike has 91, the Gyrfalcon 87 and the Buzzard 72. The hull fell away below the sill of the glass. Raising the seat by ten centimetres and both shoulders by twenty made it 41. A map of what stood in the way, a letter for each look, showed that the rail covers everything ahead, so only what stands high beside the seat can help. Now an armoured collar runs along the glass. It was made for that number, 80 to 83, and it is what gives the ship its neck when one looks at it from outside.

**Names on the wrong side.** Letters are laid on from the right and from the left, onto whatever looks there. The inner side of an engine at the left looks to the right as well, so HARRIER stood there a second time, in a mirror, since both sides of the ship share their picture. Sides that look to the hull have no letters now.

**An engine too many.** The grille in the stern was made of bright steel. In the light of the two engines it shone as blue as they do, and from behind the ship had three.

## Further reading

- Pictures of the reaction control thrusters of any spacecraft that docks: they sit in groups, as far from the middle as its builders could get them, and for the reason given above.
- [The next ship](34-the-next-ship.md) says what key B does, and [a room for each ship](37-a-room-for-each-ship.md) how rooms are built.
