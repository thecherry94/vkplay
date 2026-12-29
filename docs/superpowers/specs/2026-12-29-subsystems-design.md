# What a ship is made of

Philipp, 2026-12-29: "I want subsystems that can be individually targeted just like in Elite Dangerous. Laser weapons can't really damage them but [once] shields are down ballistics can penetrate them more easily.
Things such as engines, life support, weapon systems themselves, power generator, etc. can all be individually damaged. Make a damage HUD for the ships for this." And: "These sub-systems are less relevant for smaller
ships but in the future I want to have larger bulkier combat vehicles. Ranging from all sizes up to super-destroyer capital ship."

What it is for: a choice in a fight. Take the ship apart where it hurts you most, or shoot at all of it. On a fighter that is a detail, on a capital ship it is the fight. What would make it a failure: bookkeeping that
nobody feels, or a fighter that is helpless after the first hit.

## What happens

- A ship has **parts**, each with a place in its hull, a size and a health from 1 to 0. Six kinds for now: engine, generator, shield generator, weapon, life support, sensors. A fighter has eight parts, a freighter
  four, a capital ship would have dozens, several of a kind.
- **What a hit does.** Shield first, as today. Then the hull takes its points, as today; and what lies on the way of the shot behind that place is hurt as well, by a share that belongs to the weapon: laser 0.12, gun
  1.0, missile 0.7 to everything within 4 m. A hull that is nearly gone lets more through: the share grows from its number at a whole hull to one and a half times that.
- **What a part does when it is hurt.** From 1 to 0.5: nothing. Below, it works worse in proportion, and its ship smokes there. At 0 it is out:
  engine: that share of speed, turning and boost is gone (two engines, one out: half), never less than a fifth, so that nobody is a stone;
  generator: the laser heats twice as fast, the shield comes back at half its speed, no boost;
  shield generator: the shield does not come back;
  weapon: that one does not shoot;
  life support: air for 120 seconds, told by a clock; a station or a repair ends it (the player only);
  sensors: no missile finds a target, and marks tremble.
- **Repairs.** A part that is out comes back to 0.25 by itself after 40 seconds, once: somebody on board has done what he could. Stations mend all of it, as they mend the hull.
- **Aiming at a part.** `Y` goes through the parts of the target, after the last one: all of it. The gun's mark then lies on that part. Whoever aims there hits it, since a shot has a way.
- **Raiders** do not choose parts, except the best of them (skill above 0.75), who go for engines.

## What one sees

- **The target's panel**: its shape from above as lines, out of its own measured hull, with a mark for each part: blue whole, amber hurt, red out. The chosen one has corners, its name and a bar.
- **One's own**: the same, smaller, at the lower left, only as long as something is hurt.
- Smoke and sparks where a part is out. An engine that is out has no flame.

## How

- `src/game/sim/parts.*`: `PartNumbers {kind, place, radius, points}` for each kind of ship, read from `assets/game/parts.txt` (a line for each part), as many as a file says, up to 64. `Ship::parts`: healths, as many.
  Nothing in it knows how large a ship is, so a capital ship is a longer file.
- `weapons.cpp`: `hurt` gets the way of the shot in the ship's own frame.
- Flight, laser, shield, missiles ask `works(ship, kind)`, a share.
- A shape for the display: `hull_outline`, from the measured distances, once for each kind.

## Approaches

1. Balls in the hull that a shot's way meets (chosen): one hits what one aims at, and the measured hull is there already.
2. Chance alone, as many games do: simple, but aiming at a part would be a menu, not a shot.
3. Meshes for each part: exact, and work for every ship; balls are enough to be believed.

## As built (2026-12-29)

Key N instead of Y, since Y and Z change places on a German keyboard. Our fighter has nine parts, the raiders' ships seven and eight. Freighters and other craft have none yet: they fly on rails, and an engine that is
out would change nothing. A part that somebody on board has brought back is 0.35 whole. The drive's two uses (a tap, a hold) and that everything around a place goes on meanwhile were built with it.

## Later

Power between engines, weapons and shield. Parts that break off. Capital ships. Buying better parts in the yard.
