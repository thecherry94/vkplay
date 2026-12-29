# Weapons that come out of the hull

Philipp, 2026-12-29: "Also I would like to start working on better ship hardpoints soon. Like in Elite Dangerous where you actually have to deploy them with animation of arming and
retracting, etc." And, asked whether to begin: "Start hardpoints".

What it is for: a fight gets a beginning. One sees and hears that somebody means it, and whoever flies about with his guns out is seen to do so. What would make it a failure: a key that one
has to press for nothing, or a fight that is lost because of a door.

## What happens

- **F** puts the weapons out, F puts them in. A trigger puts them out as well, and shots leave as soon as they are locked: nobody loses a fight for a forgotten key. Out takes 1.1 s, in
  0.9 s; both stand in `tuning.txt`. Turning round on the way is possible at any moment.
- **Nothing fires before they are locked.** No laser, no gun, no missile; a missile does not look for its target either. Flares are no weapon and always work.
- **They are in** whenever the ship is carried or held: while the drive loads and in fast flight, in a lane, in the highway, while a station takes the ship in and in the berth. They go in by
  themselves and stay in afterwards. So whoever loads his drive in the middle of a fight has no guns meanwhile, and whoever is torn out of fast flight has to put them out first.
- **Everybody who flies follows the same rule**: raiders, the Watch, the wingman. They put them out when an enemy is within 3 km. Turrets and craft have no doors.
- **It means something to others**, in peace only: a station gives no berth to a ship with its weapons out, and takes the berth back if they come out on the way in; whoever is
  looked at over somebody's guns from close by says so, and then runs; a patrol of the Watch says "weapons away", once, and the second time it goes into his file.

## What one sees

- Our fighter: a lid of two halves on each engine opens to the sides, a laser swings up out of its bay and points ahead; its head follows the pointer. The barrel of each gun slides out of
  its house below the wing. (Changed the same evening after Philipp's flight: one gun in a bay in the belly, since one stream of shots needs one barrel.) The camera is behind and above, so what is on top of the engines is what one sees most.
- Raiders: the barrels that they have already slide out of their houses.
- Beams of our lasers begin at the lasers.
- In the display: the marks for aiming are there only with weapons out; a word says whether they are out, in, or on their way. A target whose weapons are out says so.
- Two sounds: motors, and the blow of a lock.

## Approaches

1. **Parts as things of their own**, moved by the scene (chosen). The renderer has all that: things that come, go and move, for a few hundredths of a millisecond. A part stands where a
   function of one number, 0 to 1, says.
2. A skin with joints for each ship. One thing instead of many, but bent meshes need their own structure for each ship, and ships are 100,000 triangles.
3. An animation in the glTF file. Ours run by the clock, not by a number of the game.

## How

- `ShipInput::armed`: he wants them out (a state, not a key, so it can be repeated and recorded). `Ship::armed`: 0 in, 1 locked. `Event::What::WeaponsMove`, `WeaponsLock`.
- `Journey` says when they are held in (`weapons_held`); the scene keeps what the player wants and forgets it then.
- `tools/space`: a part may be said to move (`Ship.add(..., moves="fighter_gun")`). It becomes a mesh of its own in the same file, with the same pictures. Bodies are culled and baked as if it were not there.
- `src/scenes/space/mounts.*`: where each part is at a given number; plain arithmetic, tested without a card.
- The measured hull of a ship includes its barrels, as today. Balance stays what it is; `check_fight` before and after.

## Later

Which weapon hangs on which mount, bought in the yard; doors for missiles; mounts that can be shot off.
