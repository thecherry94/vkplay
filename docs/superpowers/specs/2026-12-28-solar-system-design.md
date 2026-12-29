# One solar system: getting from place to place

28 December 2026. Marks as in the design of the [first fight](2026-12-28-first-fight-design.md): **[P]** said or chosen by Philipp, **[C]** my call, to be corrected. Everything without a mark is a fact about the code or a calculation.
State: read by a fresh reader and corrected; **approved by Philipp on 2026-12-28** ("Build it").

## Why

Step 2 of the game: "realistic scales and distances, different forms of travel (normal, combat, super-cruise, jumping)" [P]. The fight is good; now there have to be places, ways between them, and things that happen on the way. What bored Philipp in Elite was "essentially just space trucking" and "tediously hunting" [P]. So travelling itself has to be worth playing.

For the engine: planets one really approaches, a sky that changes while one flies, and places that are loaded on the way. No scene of ours does any of that yet.

**Rules that stay** (first design): action finds the player; no empty flight longer than a minute or two; the look of Elite is the least; 60 frames a second at least, 100 and more on the RTX 3080.

## What there is at the end

One system: a sun, three planets, four moons, a belt of asteroids, and six places to go to. One leaves the station Kestrel, turns towards a planet that is a dot, switches on the fast drive, and the dot grows into a world. On the way one may be caught, and is in a fight as today's. Between the three busiest places there are lanes: quicker, full of traders and patrols, and raiders know that, too. Beside the lanes it is slower and quiet, and one finds things.

**It is good when** Philipp flies somewhere without having to, to see what is there.

### Not in this step

Landing on planets; docking and walking; trade, jobs, money, factions with a will of their own (step 3); other stars; saving. Whoever dies begins again at the last station they were near.

### What would make it a failure

- Pointing at a dot and waiting.
- A loading screen, or a pause that one notices.
- Ambushes so often that one no longer wants to travel.

## Approaches

| | What | For | Against |
|---|---|---|---|
| Lanes | gates connect all places, as in Freelancer | always traffic, easy to fill with events | one watches; space is a set of rails |
| Free flight | a fast drive everywhere, by hand, as in Elite | freedom, scale one can feel | the middle of each trip is empty |
| **The mix** | free fast flight everywhere, lanes between busy places | each trip is a choice between fast and quiet | the most work |

Philipp chose **the mix** [P]. It is built so that the first playable piece is only the free flight, which the mix needs anyway.

## The fast drive [C]

- **On and off.** One key. It loads for three seconds, in which the ship still flies; then the stars stretch and one is off. The same key lets go. It works anywhere but within 3 km of a station or in the middle of rocks; enemies do not forbid it, a hit throws the loading back by a second. So one can flee, but has to earn it.
- **Steering is the same as always**, the mouse, only that the ship turns more slowly. No other view, no other scene.
- **Speed follows from what is near**: per second a third of the distance to the nearest body, and no more than a third of the distance to the goal if one has chosen one. A body is a sun, a planet, a moon (from its ground) or a place. So far out one is faster than light, and beside a moon one can still steer. Nobody has to brake by hand.
- **There is something to do.** Who passes close to a planet or a moon, lower than a third of its radius, charges the drive: for the next 20 seconds it takes 0.45 of the distance a second instead of a third. So the straight line is the lazy way, and a curve around a moon is the quick one. Clouds of dust and ice lie across many ways and slow one down; one flies around them, or hides in them from raiders.

| From, to | Straight | Charged all the way | Top speed, straight |
|---|---|---|---|
| a station and a moon close by, 60,000 km | 54 s | 40 s | 10,000 km/s |
| a planet and its moon, 384,000 km | 65 s | 49 s | 64,000 km/s |
| two planets, 150 million km | 101 s | 75 s | 83 times light |
| the outermost planet, 780 million km | 111 s | 82 s | 430 times light |

  (Calculated with a drive that lets go 4 km from the goal.) So distances are real, and no trip is longer than two minutes. The planets stand still; days and orbits are left out.
- **Arriving.** 4 km from a place the drive lets go by itself, the ship comes out with 400 m/s and slows down on its own, and the place is there: ten seconds later one is beside it.
- **Ground.** Nobody lands in this step. All places are in orbit, none lower than 1000 km. The drive lets go 200 km above a ground, and at 50 km the ship is turned away, gently and always.

## What happens on the way [C]

- **Caught.** Raiders in fast flight come from behind; a warning with their direction. Then a pull: a ring drifts over the picture, and whoever keeps the nose in it for six seconds of ten gets away. Whoever does not, or lets go on purpose, falls out into a fight: two to four raiders at once, no waves, beside whatever is there: wreckage, some rocks, or nothing but a planet. In free flight at most one in three trips, never two in a row, and never within the first 15 seconds. Whoever gets his drive loaded in the middle of a fight may flee; that is no defeat.
- **Not alone.** One wingman flies along everywhere, also in fast flight, and fights as the friends do today. If lost, another one waits at the next station. The fights are weighed for two against so many, by the same made-up fights as before (about half of them won).
- **Damage.** The shield comes back as today. The hull comes back in fast flight, up to six tenths, so nobody is stuck. All of it, missiles and flares come back within 1 km of a station, without docking.
- **Signs.** Weak lights beside the way: a distress call (true or a trap), a wreck, somebody else's fight, a hidden raiders' camp. One may let go there or fly past. Two or three are in sight on every trip.
- **Others.** Ships in fast flight are streaks that go from somewhere to somewhere; one can follow them.

## Lanes [C]

- Three places in the neighbourhood of the ringed planet, not more than 60,000 km apart, form a triangle: Kestrel, the shipyard, the mine. Flying into the first ring takes the ship along: about 25 seconds from one to the next, half the time of free flight.
- At that speed everything beside the lane is a streak, and that is how it is shown: rings that flash by, oncoming traders as lines of light. Whoever travels the same way at the same time is really there, some hundred metres away: ships that one sees, talks to later, and can shoot. One can leave at any time.
- Raiders break a ring: then everybody who travels that way falls out there, and there is a fight with traders and patrols in it, on both sides. One in two trips through a lane, so more often than in free flight, but one is not alone.

## Places [C]

Six: Kestrel at the ringed planet, now a safe place where one begins; a mine at a moon without air; a shipyard; a small raiders' station in the belt; a wreck of a very large ship; a lonely listening post. In the first piece only Kestrel and the mine. A place is a small file: what stands where, which rocks, who is there. It is made on another thread while one is under way, and put into the scene in the frames before one arrives.
The three waves of today stay as they are, as a start of their own (`arena=1`): `limits.py` goes on measuring them, and it is a quick fight for whoever wants one.

## What the engine needs

1. **Bodies in the sky that move and grow.** Today the surroundings know one planet, fixed when the scene is loaded: a direction and half its width. Eyes already see it worked out for each pixel (`space_eyes.slang`), so for them it only takes a list of bodies that is written anew in every frame, each with a surface of its own: seas and clouds, bare rock, gas in bands. The light from the surroundings is a picture made once on the processor (`environment_build_space`); it has to follow slowly, made on the card or on another thread, and mixed over.
   Noise is worked out for the pixel's size, down to about a thousandth of the radius today; from 1000 km above the ground that has to be finer. The shadow of a planet falls on ships that are behind it: that exists (`space_sun_hidden`), all at once; it becomes a dusk.
   A planet that grows is no sky: to `sky_motion.slang` and `traced.slang` all of it is infinitely far away, and only turning gives it motion. Bodies need motion of their own from how they came closer, or Ray Reconstruction smears the best picture of this step. That belongs to the first piece.
2. **Places that come and go, with their models.** `Comings` puts thousands of things there and takes them away; `Meshes` lets models arrive while the scene runs, but `Stage` does not hand that on yet. So: `Stage` learns to load a place's file and to forget it, things come spread over frames, and there is room for the two largest places, not for all six. Rocks are scattered on another thread.
3. **Numbers.** The game counts in 64 bits; at 780 million km neighbours are 0.12 mm apart. The picture's middle jumps every 2 km today; in fast flight nothing near exists but one's own ship, so then the middle goes along with it, and only the bodies change.
4. **The look of speed**: stars and dust that stretch, the drive's light on one's own hull, the picture's angle a little wider. All of it in `effects.*`, which remembers nothing.
5. **Sound**: loading, the jump, the hum, falling out.

In the game's rules (`src/game`, without Vulkan as before): `sim/system.*` (bodies and places, from a text file `assets/game/system.txt`), `sim/drive.*` (loading, speed, letting go), `travel.*` (who is under way, ambushes, signs). Today a `Fight` owns everything: the world, the player's ship, rocks, station, pilots. That is taken apart: the world and the player outlive each fight, pilots exist without one, and a fight is only who attacks whom, waves, and how it ends. `fight_begin` puts the pieces together again for the arena; its fights must come out alike in the statistics of `check_fight`, not bit for bit, and old recordings may be lost.

## In which order

Each piece is played before the next one is begun.

1. **Bodies** (engine): sun, planets and moons from a list that changes in every frame, light that follows. Seen in films, with a camera that flies by itself.
2. **The drive**: Kestrel, the mine, and the way between them. **Question to Philipp: is flying there fun, even when nothing happens?** If not, the drive is changed until it is.
3. **Ambushes and signs.** Question: does one want to set off again afterwards?
4. **Lanes and traffic.**
5. **The other four places**, and the belt.

## How it is checked

- Without a card: trips take the times in the table, within a tenth; the quick curve around a moon is quicker than the straight line; nobody ends inside a planet, whatever the mouse does (thousands of trips flown by chance, as `check_fight` does for fights); a trip is the same for the same inputs; damaged system files are refused.
- On the card: a body at a known place covers the right pixels; the light on a white ball beside a planet agrees with a calculation; a flight of two minutes without a frame above 16 ms on the RTX 3080, places coming and going included.
- The limit for the arena in `limits.py` stays what it is; a trip gets one of its own.

## What later steps rely on

Places and bodies with names and in files (step 3: who owns them), traffic as ships with a goal instead of scenery (trade), the drive as a part that one can exchange (customising), the system as something that can be made from a number (step 5).

## Left to whoever builds it

Names, files, exact numbers after flying, how the drive looks and sounds, how the ring of the pull is drawn.

## After this step: visiting worlds

Philipp, 2026-12-28, about the first approach to the moon: "Will we also be able to approach and visit planets like in Elite Dangerous? The sense of scale in this game is insane. I want to capture this feeling." So this is a goal, not an idea: down through the air, low over mountains, and landing. It gets a design of its own.
What it takes: ground as a mesh that gets finer around whoever comes down, made on the card from the same formulas that draw the world from far away, so that nothing changes when the one takes over from the other (somewhere between 200 and 50 km); structures for rays over it that are built while one flies; gravity, air that brakes and burns; places on the ground. The open land (`tools/land`) and its grass around the camera are the other end of that road.

## Worlds that stand still, and lanes [P]

**Decided by Philipp on 2026-12-29: "Lanes, no orbits".** Worlds, moons and places stand still, and lanes stay. What follows are the question and the reasons.

"How are we going to manage these lanes into the lore when planets move around a star's orbit and moons around planet orbit's? Or should we go for a simpler model like Freelancer with some Elite Dangerous feeling?"
The proposal, now the decision: worlds stand still while one plays, as they do now. What it would be otherwise, with an Earth's mass for Aster: the planet 30 km/s around its sun, Pell 2.7 km/s around the planet (once in 37 hours), Kestrel, were it in a free orbit, once in three hours. In the 25 seconds of a ride Pell moves 66 km.
And in the lore: lanes only exist between places around the same planet. That whole family flies around the sun together, so between its members only the slow movement is left, and the rings follow it with engines of their own. Between planets no lane can last, for these drift by tens of kilometres each second against each other. So there one needs the fast drive, and lanes are what makes the neighbourhood of a planet a neighbourhood. The stations hold their place with engines as well.

