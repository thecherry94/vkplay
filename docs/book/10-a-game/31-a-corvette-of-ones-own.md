# A corvette of one's own

{{figure: figures/10-petrel.png}}

## Why

Large ships were something that one fights, or that one is glad to have beside oneself. Whoever has shot one down wants to have one. And a second ship is worth more than a second weapon only if it asks for another way to play.

## The idea

**Commanded, not flown.** A fighter is a gun with a seat. The Petrel turns by twenty degrees a second, and whoever flies it like a fighter never hits anybody. So its weapons do not follow the hand. Six turrets with people in them shoot at whoever they see; the player says whom they shall take, and lays the ship so that most of them see him. One long gun in the bow follows
the nose, so there is always a choice: the side to him, or the bow.

**The same number.** The rules know the player by the number of his ship. Raiders hunt it, turrets ride on it, the camera follows it. When he goes over to another ship, the old one is taken out of the world and the new one gets its number. Nothing that means him had to learn that he can have another ship.

**On credit.** It costs 48,000. A price that takes three weeks is a wall; one that is paid in an evening is nothing. So 9,000 are enough to fly away in it, and a quarter of what each job pays goes to the yard until the rest is paid.

## The details

{{code: src/game/life/docking.cpp#boards}}

**A berth that it fits into.** The way into the harbour is 190 metres wide, and behind it there is no room for 150 metres to turn. So it has a quay, 340 metres above the axis of the drum, on a mast with a lift. It comes in 48 metres beside the quay and then goes sideways to its arms, and it leaves in the same way. At the smaller stations it is moored in free space.

**Somebody lies there.** As long as he is not out in it, the corvette lies at the quay, his own or the one that is for sale. For the rules it is a ship of nobody's that cannot be broken, so one can fly round it but not through it.

**Orders.** A gunner looks around eight times a second for whoever is nearest. Whom the captain has named counts as if he were a hundred times closer, if the turret can see him at all. While the trigger is held they fire without a pause, and after seven seconds the ship is too hot for that.

## In our code

What he owns and owes is in `Purse` (`src/game/life/purse.h`), the exchange of ships in `fight_boards` (`src/game/fight.cpp`), the orders in `GunnerOrders` ({{file: src/game/pilots/gunner.h}}). The numbers are `petrel.*` in `assets/game/tuning.txt`; it has the hull of the Watch's corvette, and so its measured shape. `tools/space/quay.py` builds the quay.

## Checking it

{{file: src/game/tests/test_petrel.cpp}} buys it and goes aboard, and back with a hold that is too full; flies to all nine stations and away again and counts everything that touches it; looks for a quarter of an hour who else comes close to where it lies; and lets a simple hand fight. Six raiders cost it 2 percent of its hull, the raiders' corvette 29, and that one with three raiders 57.

## What went wrong

**A tanker through the living room.** The first moorings were 330 metres before each dock for guests. At the fuel depot that is where tankers fly in. The places were then measured, ten for each station in two different days: 500 metres before the dock and 350 above it nobody comes closer than 106 metres to its middle.

**And another one.** The quay stood before the mouth of the harbour, where the picture was best. In twenty-five minutes one hauler flew right through the ship that lay there. Now it stands above the drum, inside the ball around Kestrel that all ways avoid.

**Too good at first.** With a shield of 1,200 and a long gun of twice the strength it won against the raiders' corvette in 44 seconds without a scratch.

**Arms in the way.** It was to leave the quay straight ahead. With its engines it is 62 metres wide, in the middle only 24, and the arms reach for the middle.

## Further reading

- *A ship with others on it* in this part, for turrets that ride and shields that cover them.
