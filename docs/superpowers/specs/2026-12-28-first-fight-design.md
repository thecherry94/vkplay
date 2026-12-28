# The first fight: a space game as the test of the engine

28 December 2026. Marks: **[P]** said or chosen by Philipp, **[C]** my call, to be corrected by Philipp or by what is measured. Everything without a mark is a fact about the code of 07803559.
State: read by a fresh reviewer, corrected, **approved by Philipp on 2026-12-28.** The plan: [first fight](../plans/2026-12-28-first-fight.md).

## Why

Philipp wants a game like Elite Dangerous, "but less boring and more intense and action heavy", that "also feels like Freelancer. A healthy mix" [P]. Singleplayer, multiplayer perhaps later; a persistent, generated universe at real scale; normal flight, combat, supercruise, jumps;
leaving the ship, visiting and taking stations; ships to customise; ballistic weapons, lasers, missiles, mines, rockets, energy shields; factions large and small that change the world by themselves: trade, war, diplomacy, joining and founding them [P].

What bored them in Elite: "essentially just space trucking or killing criminals in mining locations by tediously hunting for them". Repetition is fine, "but the kind of repetition was anti-fun" [P].

**The engine stays the main thing**, and the game "could prove it to be a good test" [P]. So whatever another game could use goes into the engine, with its price in milliseconds and its chapter in the book. The game holds only what belongs to it.

### The whole way, for orientation

1. **One fight** (this document). 2. One solar system at real scale: fast travel, traffic, ambushes. 3. Living factions, and jobs. 4. Leaving the ship. 5. The galaxy. Each step is something to play, and each gets a design of its own. Nothing of 2 to 5 is built now; what they need from step 1 stands under "What later steps rely on".

Three rules for all of them [C, shown to Philipp, who did not object]: action finds the player, nobody searches empty space; no empty flight lasts longer than a minute or two; every job changes something. Jobs are generated, with "follow up tasks and jobs depending on random events or how the player handles a mission" [P]; the reason for a job comes from the state of the world, chance decides what happens on the way [C].

## What there is at the end of this step

One starts the program and flies a small fighter in an asteroid field. A large station stands a few kilometres away, a planet fills a quarter of the sky, the sun is hard and white. Three waves of enemies come: two, then three, then four with a heavier one among them. Two or three friends help. The fight takes three to five minutes. One wins or dies; a key begins anew.

**It is good when** Philipp, after the first flights, wants another round. That is asked twice: with plain shapes (part 2), and at the end. If the answer in part 2 is no, the flying is changed, and nothing further is built until it is yes.

**How it is to look** (Philipp, 2026-12-28): "We can use simplified models and effects for now but remember: Our bare minimum goal is at least the graphics fidelity of Elite Dangerous. We strive to surpass it." So parts 3 and 4 are done when our pictures of a ship close by, a station, rocks, the planet and an explosion hold up beside those of Elite.

### Not in this step

Trade, jobs, factions, money, customising, saving; docking and walking; supercruise and jumps; mines and unguided rockets (the same machinery as missiles, later); landing on or flying close to the planet; multiplayer; speech, music; a gamepad.

### What would make it a failure

- A pretty fight that is no fun.
- A fun fight that needed special ways through the renderer that no other game could use.
- Having to search for one's enemies.
- Anything below 60 frames a second on either card.

## The place [C]

A layer of rocks, 20 x 20 km wide and 4 km thick, with a dozen dense clumps some 3 km across and little in between. The station stands at its edge, and one starts beside the nearest clump. Waves arrive so that the fight happens in or at a clump: rocks are cover and danger, not scenery. All rocks are placed once, when the scene is loaded; nothing is streamed in this step.
Enemies follow whoever flies away. Farther than 30 km from the middle a warning appears, and after 20 seconds the fight ends as lost. A field without an end belongs to step 2.

## Approaches

| | What | For | Against |
|---|---|---|---|
| A | plain shapes in today's engine, a few kilometres | flying soonest | distances and the connection to the renderer are built twice; hardly tests the engine |
| B | the engine first: distances, planets, explosions, then the game | thorough | long without knowing whether it is fun |
| **C** | **both together: real distances in the game from the first day, the picture always near the ship; plain shapes until flying is fun, then engine pieces, models last** | early to play, nothing thrown away, each engine piece is tested in a game at once | some more work at the start than A |

Philipp chose **C** [P].

## How it is cut

```
src/game/          the game's rules. Plain C++, no Vulkan, no window, no ImGui.
  sim/             the state of the world, and one function: step(world, inputs, 1/120 s)
  pilots/          those who fly by themselves; they see the world and make inputs, as a player does
src/scenes/space/  the scene: reads the keys, calls the sim, tells the renderer what is where, draws the HUD
src/base/, src/scenes/model/   the engine
```

**The sim** [C]:
- Positions and speeds in 64 bits, metres from the middle of the star system. At the Earth's distance from the sun neighbouring numbers of 32 bits are 16 km apart, those of 64 bits 0.03 mm.
- A fixed step of 1/120 s, however fast pictures come; the picture shows a mean of the last two steps. The same inputs give the same fight, bit for bit, on one machine; chance comes from one seeded generator.
- It takes **inputs** (stick, thrust, triggers), never "what the player wants to happen". The pilots of the enemies make the same inputs. That is what leaves multiplayer possible, and what lets fights run without a picture.
- It tells what happened as a list of events (shot, hit on shield or hull with place and direction, explosion, ship gone). Picture, sound and later factions read these; nobody writes back.

**The renderer has to become something a game can drive.** Today `ModelScene` is a class nobody outside `model_scene.cpp` can see, and only scripts (`--things`, `--lamps`) and the key L make anything come and go. Wanted: a narrow interface that a scene owns and talks to: load a model with its places, spawn, move, remove (`Comings`, `Meshes`), lamps (`FreeLamps`), effects,
the surroundings, the shift of the origin (below), the camera. The scene that `--model` shows becomes its first user, and its pictures stay the same bit for bit (`same-frames`).
The interface is put over the class where it stands, in `src/scenes/model`; `src/scenes/space` may include that one header and nothing else from there. That is an exception to the rule that scenes do not use each other, until the renderer moves out of `scenes` in one go, a pure renaming on a day without open branches [C].

**The program hands over the controls.** `app.cpp` owns the camera, and `CameraPose` knows only yaw and pitch, limited to 89 degrees. A ship rolls and turns over. A scene may say that it drives: it then gets the raw keys and the mouse, and gives a view with any orientation. The matrices behind it are general already. Fly camera and walker stay as they are.

## Real distances

The game counts from the middle of the system, the picture from a point near the ship, the **origin**. When the ship is more than 2 km from it, the origin jumps to the ship [C]. In that frame everything that is drawn shifts by the same vector: camera, things at rest and in motion, lamps, sparks, **and all that is remembered from the frame before**, so that motion vectors, Ray Reconstruction and
the exposure notice nothing. It is not a cut. At 300 m/s that happens every seven seconds, so it may not cost a visible pause: at most 1 ms more in that frame than in its neighbours.

What is far:
- **The station and rocks up to 50 km away** are ordinary triangles; near the eye the numbers are fine, and far away nobody sees 4 mm. What has to be checked is the start of shadow rays there (`leaving_offset`; the limit `kFarthestCopy` is 4096 m for this reason).
- **The planet** is part of the surroundings in this step, computed as a ball with air around it: a picture on the sky, a light from its bright side, and a shadow when the sun sets behind it. One cannot get nearer. Stars and a faint milky way likewise. The hours of the day (`day_sky`) stay for the ground; space is a third kind of surroundings beside day and night.

Tests: the same view at 0 km and at 10^9 km from the middle gives the same picture, bit for bit (the origin stands on whole metres, the things of the test on 1/1024 m, which 64 bits hold exactly even there); a flight through ten shifts looks like the same flight without one; mistakes: the frame before is not shifted, lamps are not shifted.

## Flying [the mix: P, numbers: C]

**With assist, like Freelancer:** the ship turns towards the mouse pointer and flies where its nose points. **Weapons shoot at the pointer**, as far as it lies within 24 degrees of the nose [C; 12 at first, see "The first flight"]; so an input holds turning, thrust, a direction of aim and the triggers. W and S are more and less speed, A and D slide sideways, Shift is the boost, the wheel rolls. **One key (Space) held: the assist is off.** The pointer still turns the ship, but the ship keeps its way, turns freely, and shoots backwards. Released, the engines bend its way back within one to two seconds.

First numbers, all in one text file that is read again when it changes, so that they can be tuned while flying:

| | Fighter | Heavy |
|---|---|---|
| Length | 18 m | 35 m |
| Speed, boost | 180, 400 m/s | 120, 220 m/s |
| Turning | 90 degrees a second | 45 |
| To full speed | 1.5 s | 3 s |

There is a highest speed, against physics and on purpose: fights happen where one sees the other. Things collide: ships are a few balls and boxes for this, asteroids balls or convex shapes. Rocks hurt, and push away.

**Camera** [C, approved]: behind the ship, as in Freelancer, a little late, so that one feels turns; V looks from the nose without a cockpit. A modelled cockpit would come with step 4.

## Fighting [weapons and shields: P, the rest: C]

- **Laser:** hits at once where one aims, good against shields, heats the weapon. **Gun:** shots of 900 m/s, good against hulls; a mark shows where to aim. **Missiles:** few, they need two seconds of aim, and can be shaken off by a hard turn with boost or by flares.
- **Shield:** comes back after four seconds without a hit. Hits light it up where they land. **Hull:** does not come back; below a third it smokes and sparks.
- A light enemy lasts 4 to 8 seconds under good fire, the player about 20 under that of two. Whoever is destroyed bursts into pieces that go on flying.
- **Pilots:** each has an aim (attack, break off, chase away, help). At most two shoot at the player at the same time, the others position themselves; they miss more when the player flies well. They dodge rocks. They never win by numbers that the player does not have.
- **Nobody searches:** waves come out of the direction one looks into, with a flash one cannot miss; marks at the edge of the picture show everybody within 8 km.

**HUD** [C]: aim, mark for leading, own shield and hull, speed, heat, missiles, target with distance, marks at the edge. Drawn with ImGui's lines over the finished picture: plain, thin, readable. No windows.

**Sound** [C]: the engine has none. A fight without sound cannot be judged, so a small module enters `src/base` in part 2: play a sound at a place, loop, volume; by miniaudio (one file, public domain or MIT-0), fetched by CMake at a fixed version. Sounds are computed by a tool of our own at first. Without a sound device everything runs as before; tests never need one. On Linux the program runs in a container that has no way to the sound yet: `dev.sh` has to hand it in, before Philipp flies there.

## Engine pieces that the fight asks for

Each has a switch, a price measured before and after, a test with a deliberate mistake, and a chapter.

1. **An interface for games**, 2. **the shift of the origin**, 3. **a view with any orientation**, 4. **space as surroundings**: above.
5. **Effects a game can start at any time**: bright streaks for shots, beams for lasers, flashes, engine glow, sparks, smoke lit by the explosion, shields. The existing fire and sparks come from a text file that is read once (at most 4 fires, 8 sources, 1024 sparks). Wanted: one pool on the card for all of them, thousands at a time, drawn after the upscaler as sparks are today; what is
   bright also becomes a lamp (`FreeLamps`: 512 at a time, up to 8 looked at one by one). Lamps last at least three frames and fade, since Ray Reconstruction shows light about five frames late (`lamps_apart` three sooner): judged by a film. With more than 8 lamps the choice goes by cells that reach 256 m sideways and 128 m up and down from the camera; beyond, lamps are likely to be noisy, so the cells have to grow with distance.
   Glowing triangles (`light_list`) lie in world space on the card with a table of regions, and what comes through `Comings` is not among them. So the space scene has no such list: windows and engines are seen to glow, and what is to light its surroundings is a `FreeLamp`: some 60 floodlights at the station, two for each ship [C]. Then the shift has nothing to move there.
6. **Many things that move fast**: the fight has about 14 ships and 60 pieces at a time. Places are reserved for 40 ships, 200 pieces, 64 missiles. Today `Kind::Moves` was measured with 20 to 50 things. Measure first; optimise only if the fight needs it.
7. **An asteroid field**: some 5,000 rocks of 2 to 400 m, from about 20 shapes, resting, in the place described above. Where they are follows from a seed, so that the game knows them without the card.

**Prices.** At 2560x1440 with `render_lines=540` on the RTX 3080: 7 ms for a quiet view, 10 ms in the worst second of the fight (100 frames a second is Philipp's goal). On the RTX 2000 Ada at 1920x1080: 16 ms in the worst second. The sim with 40 ships: 0.5 ms of one core per picture. These hold for the replay of a recorded fight. A second replay between bots, with 40 ships, shows where it breaks; it has to stay above 60 frames a second and has no other limit.
`limits.py` starts `show.sh`, knows only the RTX 3080 and compares the median: it learns `show.ps1`, limits for each card, and the slowest second. The work goes on on the laptop, so its limit decides from day to day, and that of the RTX 3080 is asked whenever Philipp lets the PC at home be used. Neither has a number for the laptop today: that comes first.

## Models

"You can use Blender to create own models or pull them from somewhere" [P].

- **Part 2, plain shapes:** wedges and boxes from a small generator, coloured by side. Meant to look plain.
- **Rocks:** shapes measured by NASA (Bennu and others; [free to use](https://science.nasa.gov/3d-resources/), credit asked), fetched by a script, and our own by Blender. Which file has which terms is read before it is taken.
- **Ships and station:** own ones, by Blender without a window, from scripts in `tools/space/` that can be run again: one fighter for the player, one light and one heavy enemy, one station of repeated parts. A search on 28 December found no realistic ones under a clear free licence; the free sets are toy-like, realistic ones are sold or need an account. If our own look poor, Philipp may
  buy or pick a set: then it is fetched, never committed. Surfaces from Poly Haven (CC0), as in the lane.
- Look [C, approved]: used, heavy, believable machines, bare metal and worn paint; colours tell the sides apart.
- Before an own ship goes into the game it is shown to Philipp in one picture beside a photograph of real spacecraft.

## The first flight

Philipp, 2026-12-28, after 3.5 minutes and two waves: "It was fun but the enemies are kind of hard to hit in a frustrating way. But other than that it feels good". So steering, speed and camera stay.

`check_hand` is a made-up hand on a mouse, 0.22 s late and with a tremble. It said why: it hit with 23 % of its laser time and 9 % of its shots. The weapons did not reach where the pointer was (12 degrees), a hand cannot follow what rushes past at 90 metres, a hull 500 metres away is half a degree wide, and enemies spent much of the time behind rocks. Besides, the
picture told it the wrong way round: when one hit somebody, one's own shield lit up and the edges of the picture turned red.
Now a pointer within 3 degrees of an enemy hits him, the gun leads by itself, the weapons reach 24 degrees, light enemies fly 160 instead of 180 m/s and hide in 7 of 10 cases instead of always, and a mark shows each hit: 53 % and 33 %. Less hiding would not help more, and the fight would leave the rocks. That enemies turn away earlier was tried and made it worse.

## The order of work

0. **The laptop is green:** builds with MSVC, all tests, a time for every scene (the hand-over plan says how).
1. **Ground.** The sim with flying and shooting, tested without a card; the interface for games; the free view; the shift of the origin. *Done when* a bot flies a square around the station in a film without a window, and all old pictures are the same.
2. **Plain shapes, the fight.** Everything under "Flying" and "Fighting", HUD, sound. For this the engine pieces 4, 5 and 7 are there in their first version, on their final interface and plain to look at: black sky with stars, sun and a flat planet; the pool of effects with simple dots, streaks and flashes; the rocks as grey lumps. Without them one feels neither speed nor hits, and a "no" would not mean the flying. **Philipp flies.** Numbers are tuned with them until it is fun.
3. **Engine pieces** 4 to 7 as they are to look and to cost, one at a time, each into the running game.
4. **Models**, then the last round of tuning. **Philipp flies again.**

## How it is checked

- **Without a card:** flying (reaches what the table says, comes to rest, the assist takes back the way), hits, shields, the same inputs give the same fight; `check_fight`: hundreds of fights between bots with different seeds: nobody flies through rocks, nothing becomes NaN, every fight ends, a bot of middling skill wins about half of them. As `check_walk` did for walking, this is where faults will be found.
- **With a card:** `--fight <recording>` plays inputs back; the same frames each time; validation; the prices above. No test needs a window or a sound device.
- **Windows and Linux** give the same outcome of a recorded fight within a tolerance, not bit for bit: `sin` and its like differ between libraries. (Multiplayer would let one computer decide.)

## What later steps rely on

64-bit positions and the shift (2, 5); inputs and events instead of direct calls (3, multiplayer); the game's state in plain structures that can be written to a file (3: persistence); surroundings that can be exchanged while running (2, 5); ships as models with named places for weapons and engines (customising).

## Left to whoever builds it

Names, files, how the interface looks in detail, the structure of the effects' pool, how pilots choose, all numbers after tuning.

## Ideas for later

- **Giants with caves** (Philipp, 2026-12-28: "spicing things up with a few rare HUGE ASS GIGANTIC asteroids that are so large they even have small caves you can fly through. Just for the future; not priority."). One to three in a field, one to five kilometres wide, with tunnels of 40 to 80 metres, halls, daylight at the end; a chase through one, somebody who lies in wait, later a pirates' base.
  What it takes: for the rules such a rock can be no ball (`touch.*`, `ray_to_rock`): a field of distances that both the game and the mesh are made from, so that what one sees is what one hits. Pilots need ways through it, or have to stay outside and wait at the exits. The mesh in pieces, finer than the small rocks, since one flies at ten metres from the walls. In the dark inside only lamps, engines and shots
  give light: that is where traced light is at its best.
