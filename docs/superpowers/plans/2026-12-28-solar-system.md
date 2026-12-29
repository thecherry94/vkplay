# One solar system, pieces 1 and 2: Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task (Philipp's way since the first fight: here, by whoever leads, no agent per task). Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** One flies from Kestrel to a mine at a moon, by hand, in about a minute, and sees worlds grow on the way.

**Architecture:** The game knows the system in 64 bits and says in every frame where each body stands, how large it is and what its ground is like. The renderer draws bodies per pixel in the sky's shader and gives them motion of their own; their light follows on another thread. The drive is a rule like flying; places are files that arrive while one is under way.

**Tech Stack:** as before: C++20, Vulkan 1.4, Slang; rules in `src/game` without Vulkan.

**Spec:** [One solar system](../specs/2026-12-28-solar-system-design.md)

## Global Constraints

- 60 frames a second at least on both cards; the arena's limit in `tools/measure/limits.py` stays; no frame above 16 ms on the RTX 3080 during a trip.
- Every scene without `space=1` keeps its bits: `scripts/same-frames.cmake` against `build/before-main`.
- Trips: 60,000 km 54 s, 384,000 km 65 s, 150 million km 101 s, 780 million km 111 s, each within a tenth. Drive: 1/3 of the distance per second, 0.45 for 20 s after passing a body below a third of its radius; loads 3 s; lets go 4 km from a place, 200 km above a ground; ship turned away at 50 km.
- `src/game` includes nothing of Vulkan, no scene. Files from outside are checked. New data layouts on the card run with `VKPLAY_GPU=none --validate` first.
- One program on the card at a time; Philipp uses this computer: four threads stay free.

## Review Focus

- The nose exactly on a body's middle, or the camera inside its air: no NaN, no black pixel.
- Two bodies on top of each other, a ring between them: the nearer one hides.
- Turning the drive off beside nothing at all, millions of kilometres from anywhere: one can fly, turn it on again, and is not lost.
- The window closed, or the ship destroyed, while a place is loading.
- A goal behind a planet: the straight way leads through it.

---

### Task 1: Bodies as data
**Files:** create `src/base/space_bodies.{h,cpp}`, `src/base/tests/test_space_bodies.cpp`; modify `src/base/CMakeLists.txt`.
**Produces:** `enum class Ground : uint8_t { Seas, Rock, Gas, Ice }`; `struct SkyBody { glm::vec3 to; float half; Ground ground; float seed; glm::vec3 axis; float ring, air; glm::vec3 tint; glm::vec3 was; float half_was; }` (`to`: of length 1; `half`: sine of half its width; `was`, `half_was`: a frame ago); `constexpr uint32_t kMostBodies = 8`; `struct SpaceBodies { glm::vec3 to_sun; float sun; std::vector<SkyBody> all; }`; `SkyBody body_seen(glm::dvec3 from, glm::dvec3 middle, double radius)`; `float sun_left(const SpaceBodies&, float sun_half)`: the share of the sun's disc that no body hides, with a soft edge; `SpaceBodies bodies_checked(...)`: odd numbers become sensible ones, the farthest first.
- [ ] Test `space_bodies_on_cpu`: a moon of 1737 km seen from 384,400 km is 0.518 degrees wide; `sun_left` is 1 beside, 0 behind, 0.5 +- 0.03 at the edge; NaN and 20 bodies are survived; order is by distance.
- [ ] Watch it fail, implement, pass, commit.

### Task 2: Eyes see all of them
**Files:** `src/base/shaders/space_eyes.slang`, `src/base/space_sky.{h,cpp}`, `src/scenes/model/surroundings.{h,cpp}`, `model_scene.cpp`, `stage.h`.
**Produces:** `virtual void Stage::bodies(const SpaceBodies&)`, said once a frame; without it the settings' one planet stands there as today. The list is written into the buffer of `space_eyes` by `vkCmdUpdateBuffer` at the start of the frame, with a barrier on both sides.
- [ ] `test_stage bodies`: three bodies at known directions, one before another, picture without a denoiser; the middle of each has its colour, the pixel count of each disc is within 2 % of the calculation, the nearer hides the farther. `VKPLAY_GPU=none --validate` first.
- [ ] The grounds: `Seas` as today; `Rock` with craters in four sizes; `Gas` in bands that are stirred; `Ice` with cracks. Detail down to a pixel at 200 km above the ground (13 layers).
- [ ] Look at each from 5, 1.5 and 1.03 radii. Commit.

### Task 3: They move, and Ray Reconstruction knows
**Files:** `src/scenes/model/traced.slang`, `src/base/shaders/sky_motion.slang` (rays only; the rasterizer's way stays infinitely far and says so in a comment).
- [ ] Test in `test_motion` (processor): a body that comes 1 % closer moves its edge by what a calculation says.
- [ ] A film of an approach at a third of the distance per second with `upscaler=3`, with and without that motion; the ground must be sharper with it. Mistake 1020: no motion of bodies. Commit.

### Task 4: Their light follows
**Files:** `src/base/space_bodies.*`, `src/scenes/model/surroundings.*`.
**Produces:** a picture of 256 x 128 for light, made on another thread whenever a body has moved by 2 degrees or grown by 5 %, copied inside a frame into the one of two buffers that is not in use; the sun times `sun_left`, reddened by the air it passes.
- [ ] Test: a white plate beside a planet gets within 3 % of what `test_space_sky` calculates; a trip in 600 frames makes no frame wait (`each_ms`). Commit.

### Task 5: Piece 1 is seen
- [ ] `--set approach=1` in the scene `space`: a camera that goes from Kestrel to the moon in 54 s by the drive's rule. A film, time per frame, chapter "Worlds that grow" in `docs/book/10-a-game`, progress, push. Film to Philipp.

### Task 6: The system in a file
**Files:** create `src/game/sim/system.{h,cpp}`, `assets/game/system.txt`, `src/game/tests/test_system.cpp`.
**Produces:** `struct Body { std::string name; glm::dvec3 place; double radius; ... }`, `struct Place { std::string name, file; glm::dvec3 place; int body; }`, `std::string system_read(std::string_view, System&)`; `double nearest_ground(const System&, glm::dvec3)`.
- [ ] Damaged files are refused with the line; the committed one holds a sun, three planets, four moons, two places, none lower than 1000 km, none inside a body. Commit.

### Task 7: The drive
**Files:** create `src/game/sim/drive.{h,cpp}`, `src/game/tests/test_drive.cpp`, `tools/check_trips.cpp`.
**Produces:** `struct Drive { enum { Off, Loads, On } state; float loaded, charged; }` in `Ship`; `void drive_step(World&, const System&, ...)`; ships in fast flight are left out of `touch_step` and `weapons_step`.
- [ ] Trips take the times above; the curve around a moon is quicker than the straight line; 1000 trips flown by chance end nowhere inside a body; the same inputs give the same trip. Commit.

### Task 8: A world without a fight
**Files:** `src/game/fight.*`, `src/scenes/space/*`.
- [ ] `World` and the player outlive a fight; pilots without one follow the player (one wingman); `arena=1` is today's fight, `check_fight` within its limits (won 40 to 60 of 100, median 180 to 300 s). Repairs near a station. Commit.

### Task 9: Places that arrive
**Files:** `src/scenes/model/stage.h`, `model_scene.cpp`, `src/scenes/space/place.{h,cpp}`, `assets/game/places/{kestrel,mine}.txt`.
- [ ] `Stage::arrives(file)`, `Stage::leaves(...)`; rocks scattered on another thread; at most 600 things a frame. Test: there and back five times, the card's memory is what it was after the first; no frame above 16 ms. Commit.

### Task 10: The mine
Done 2026-12-28: `mine.py`, `girders.py`, measured by `hulls.py` into `assets/game/places/mine.hull`; barges, gas, drill in `mine_shown.*`; 4.3 ms before the pit, 4.6 in it at 2560x1440. Philipp, of the first version with diggers on wheels: "In this setting does it even make sense to have mining vehicles like these on surface in micro-gravity?" So: anchored walkers, cutters on rails, and pairs of ships that cut with light and catch the pieces (`mine_team`). Owed: all ships there are only to be looked at.
- [x] `tools/space/mine.py` with the station's kit; `check_station`'s way of asking whether one hits what one sees. Pictures looked at. Commit.

### Task 11: How it feels
- [ ] Loading, the jump, stretched stars, the glow on the hull, a wider angle, letting go; sounds; the goal's mark with distance and seconds; the key J. Film, limits, chapter "Faster than light, by hand". Then **Philipp flies: is it fun, even when nothing happens?**

## Philipp's first flight (2026-12-28)
"This already feels extremely close to the sense of scale and depth from Elite: Dangerous with the flight controls of Freelancer." And: "I wasn't able to locate your mining station." The goal was a small green arrow at the edge of a large screen. Since then it has a colour of its own, an arrow around the middle, and a line at the top that says what to do next (`goal_advice` in `hud.cpp`). Whether the way there is fun when nothing happens is still to be answered.
After the second flight, in which they reached the mine: "It looks good so far." The first time they had not flown close enough to the waypoint: "I could have located it so visibility was not an issue but you improved it anyway." So the marks were not at fault; that one can fly past a goal in empty space without noticing was.

## Piece 3: ambushes and signs
Philipp, 2026-12-28: "Ambushes and signs. [...] make the interception thrilling like in Elite Dangerous where it actually feels like you have to fight against the enemy trying to drag you out of your super-cruise. When the player fails it really should feel like you were ripped out of it tumbling about before going into normal flight."
- [x] Ambushes: `pull.*`, `ambush.*`, `ambush_shown.cpp`, chapter "Torn out of it". Begins 8 to 12 s after the drive has gone (the design said not before 15: on the way to the mine one would be there before it is decided). `--set ambush=1`: on each trip.
- [x] Signs beside the way: a distress call (true or a trap), a wreck. `signs.*`, `signs_shown.cpp`, `--set signs=1..3`, `approach=3`. Left out: a fight between others, a raiders' camp. The wreck is not solid.

Philipp after flying the ambush: "It feels very good! Escaping them is a little bit too easy but maybe that is just easy difficulty novice raiders AI or something. [...] You captured the core feeling of what I wanted!" So raiders have ranks since then: novices, veterans, aces. Of the raiders one sees beside the ship: "added a complete different feeling than what I am used from Elite Dangerous. I can't really say yet if that is better yet, though. We'll keep it for now." An open question, not a verdict: other ways would be to hide them until the pull, or to show only some ranks.

Later the same evening: "The aces are fucking insane, [...] The way it should be for now." Aces stay as strong as they are. Of signals they flew past: "I kept shooting past the signals"; the game had forgotten them, mended. And of the trap: "Bro you nailed it with the fake signal and stuff."

## Piece 4: lanes and traffic
- [x] One lane, Kestrel to Pellworm: `sim/lane.*`, `lane_shown.cpp`, `gate.py`, chapter "A lane with others in it". Broken by raiders on two rides in five, with a patrol of two.
- [x] Philipp of the first version: "The lane rings are too closely spaced together. Also the transitions are off. Kind of feel like cut off and abrupt." One ring a second now, one set of rings inside and outside, nothing jumps (`no_jumps` in `test_lane`, `tools/films/jumps.py`).
- Philipp after flying the reworked one (2026-12-29): "It feels very good so far." Said of the whole flight, not of ring spacing or worlds that stand still; these stay as they are until they say otherwise.
- [x] The shipyard Morrow, and with it the other two lanes (2026-12-29): `shipyard.py`, `yard_shown.*`, chapter "A ship that is half done". 51,000 km from Kestrel, 54,000 from the mine. Philipp after two flights with it (2026-12-29): "Everything is looking good so far." Asked again on 2026-12-29 whether to keep lanes and whether planets should have orbits; Philipp's answer the same day: "Lanes, no orbits". Other places for the planets at each start was only an idea of Claude's; nobody has asked for it.
- [ ] Others in the lane are only to be looked at: one cannot shoot them, and they do not fall out with the player when it breaks.

## Piece 5: the other places
- [x] The raiders' nest Shrike (2026-12-29): `stone.py`, `nest.py`, `src/game/nest.*`, `nest_shown.*`, chapter "A rock with holes in it". 196 million km from Kestrel, no lane. It is also the first of the giant asteroids with caves that Philipp had wished for. Flown by Philipp the same day: "this is a good prototype base foundation for a type of mission that you could get at stations", with five wishes, all built (chapters 16 and 17):
  - more signs of life; raiders who follow into the caves ("it robs you of immersion if you can just fly inside INTO THEIR hideout and be safe"); turrets, "not too overpowered and annoying"; a generator whose end shuts them down; a dish outside, "far easier to destroy", or they call for help; voices on the radio, "slightly funny and unserious". After the first flight with it (2026-12-29): "I am having trouble finding the generator and coms station" (marks through rock; a trail of lights through the caves was "a little bit over the top" and is gone) and of the words: "kinda cringe. No millenial quirky chungus style humor please" (all rewritten: short, rough, no jokes).
  - A pause of about 0.4 s in some flights, not caused by heat: Philipp, "Don't focus too much on this small hiccup hitch. I didn't even notice it."
  - No two visits alike: what of the rock is used, who comes and when is thrown anew. Later: several rocks, then rocks made at run time.
- [ ] **For step 3 (jobs):** a station's police pays for clearing out a nest that has been seen. The nest is built for that; what is missing is who asks, pays and remembers.
- [ ] How the world goes on without the player, what lasts and what does not: [a design](../specs/2026-12-29-living-universe-design.md), Philipp's decisions of 2026-12-29 marked in it.
- [ ] Places that are loaded while one flies there: prepared, [plan of its own](2026-12-29-places-while-flying.md).
- [ ] The wreck of a very large ship; a lonely listening post; more of the belt.

**Checked for `main` (2026-12-28, evening):** 1627 tests on the card at 45363ce9 (before the lane) without a failure; at 351974d5 again what the lane touches: 33 on the card, two runs of 35 and 37 on the processor (some tests in both), and the limits of all scenes at 2560x1440 (space 3.67 ms of 4.2).

**Checked for `main` (2026-12-29):** the shipyard: 46 tests on the processor, 11 on the card, all limits (space 3.68 ms of 4.2; at the yard 3.9 to 4.8 at 2560x1440), no jump in 1520 pictures of film. Not run again: the long suite of the card, since of `src/base` only the words of one warning have changed. Open: once, in a flight of Philipp's with the program from before the yard, a lamp was refused because its place was no number; not found in 360,000 simulated steps, and the warning says now which one it was. Two pauses of 0.4 s in two flights: in the second one the card reported that it had been too hot.

**Checked for `main` (2026-12-29, the nest):** 63 tests on the processor, 12 on the card, all limits, `same-frames.cmake`: 20 other scenes with the same bits (the shader for stone has changed), no jump in 1500 pictures of a flight through the caves; 5.1 ms in the median and 7.3 at most at 2560x1440. Not looked at in a film: a fight inside the caves; pilots do it in `game_nest` only as far as they follow somebody in there.
