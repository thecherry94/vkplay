# The first fight: how far it is

The memory of [the plan](2026-12-28-first-fight.md), for whoever goes on, on whichever computer. A line for each task that is done, each decision that the plan did not contain, and what comes next. Newest at the bottom of each part.

## Next

- Task 15 is under way: `show space` can be flown on Linux. **Ask Philipp one thing: do they want another round, and if not, what gets in the way.** (On 2026-12-28 at 04:22 they answered "Another round!" by a button, two minutes after it was ready, and no log shows a flight: so that is no verdict yet. Ask again once they have flown.) Change `assets/game/tuning.txt` with them while they fly.
- Owed: the whole test suites on card and processor (processor: 336 of 1236 passed, none failed, then stopped so that Philipp could play; the names of the others are in `out/suite_left.names` on the PC at home; card: not begun); the test `shift_far_away` for a `Fight`; then task 0 on the laptop, and `fight` into `main`.
- After their yes: plans for how it is to look (at least like Elite Dangerous, better if we can): ships, rocks, planet, station, explosions.

## Done

- Task 6, the program hands over the controls: `gpu_drive`, `motion_on_cpu`, `gpu_motion`, `camera`; 42 tests of the program on the card; `same-frames` 20 of 20 the same bits. Two deliberate damages (no shift of what is remembered, no HUD) are caught by `gpu_drive`.
- Task 7, the renderer as a game sees it (`src/scenes/model/stage.h`): `stage_gpu_*`; `things*`, `*_free_*`, `gpu_drive` on the card, 105 of 105; `same-frames` 20 of 20 the same bits.
- Task 8, the shift of the origin (`Stage::shift`, `Comings::shift`, `camera_shifted`): `stage_gpu_shift_*` with mistakes 1010 to 1012; 101 card tests of what it touches; `same-frames` 20 of 20. RTX 3080, 2560x1440, 5,060 things up to 40 km away: 4.07 ms a frame, 4.93 with a shift (`test_stage field`). Chapter "A middle that travels".
- Task 1, branch `fight-rules`: a ship that flies. `ctest --test-dir build/linux-release -R ^game_flight$`: passed. Build only these: `cmake --build --preset linux-release --target test_flight`.
- Task 2: numbers in `assets/game/tuning.txt`, read again while the game runs. `ctest --test-dir build/linux-release -R ^game_`: 2 of 2 passed.
- Task 3: 5000 rocks from a seed, a grid that finds them, ships that bounce off rocks and each other. `ctest --test-dir build/linux-release -R ^game_`: 3 of 3 passed.
- Task 4: laser, gun, missiles, flares, shield, hull, wrecks, events. `ctest --test-dir build/linux-release -R ^game_`: 4 of 4 passed.
- Task 5: pilots, waves, recordings, `check_fight`. `ctest --test-dir build/linux-release -R "^(game_|fight_)"`: 7 of 7 passed; debug with undefined-behaviour traps: 6 of 6. `check_fight fights=4000 seed=300`: no faults, 55.3 % won, median 237 s.
- Task 9, plain shapes: `space_shapes_are_what_is_written`. Task 10, space around it: `space_sky`. Task 12, effects: `effects_on_cpu`, `stage_gpu_effects_*` with mistake 1015. Tasks 11, 13, 14, the scene, its marks and its sounds: `space_steering_and_marks`, `space_gpu_*`, `space_keys_selftest`, `sound`. 133 card tests of what all this touches, `same-frames` 20 of 20.
- Three whole fights between bots (15,000 pictures each, RTX 3080, 2560x1440): no fault, no warning; 3.9 ms in the median, worst second 4.5, one processor core 0.33 ms, 604 MiB.

## The first flight

- 2026-12-28: "It was fun but the enemies are kind of hard to hit in a frustrating way. But other than that it feels good". Answered by help for the hand (`aim_from_pointer`, `hand.*` in `tuning.txt`), measured by `check_hand` (test `fight_can_be_aimed`); the story stands in the design. **Philipp has to try that version; if hitting is no longer frustrating, part 2 is done** and the plans for the look may begin.

## Decided on the way

- Ruling: work began on the PC at home, before task 0 (the laptop is green), since Philipp said on 2026-12-28 "we can start working on this PC now, too". Task 0 is done whenever the laptop is next used, at the latest before task 15. If wrong: faults that only MSVC finds come late.
- Ruling: this file is in Git instead of in a folder that Git ignores, since two computers share it.
- Ruling: no chapter for task 6 alone; how a scene drives is told in the chapter of task 8, which it is made for. If wrong: a page is missing for a while.
- Ruling: keys while the window is not in front are left out in `read_controls` itself; the test the plan asks for in task 11 needs a window and goes to `press_keys.py`, on a virtual screen.
- Ruling: `Stage` is a `Scene` with a few more functions, made by `make_stage(wish)`, instead of an object that holds one: the class in `model_scene.cpp` needs no friends that way. Settings go through `set`, the model through `SceneInit::model`, so the wish holds only runs, `only_patterns` and `lamps`.
- Ruling: a shift refits the top level instead of building it anew as the plan says: everybody moves alike, so neighbours stay neighbours. Cheaper, and just as good a tree.
- Ruling: `leaving_offset` stays as it is; no test at 40 km through a narrow field of view, no mistake 1013. It grows with the distance already, by 1 cm per km, and a picture of 5,000 things up to 40 km away shows no speckles. If wrong: a thin lit gap far away that only a telescope shows.
- Ruling: the test `shift_far_away` belongs to `Fight` and comes with task 11, when both branches are together.
- Models for space carry no `age`, or else whatever lies below height 0 gets a dirty foot.
- Ruling: `log.cpp` and `platform.cpp` are compiled a second time, into a small library `vkplay_game_words`, since `vkplay_base` would bring Vulkan and all. In `vkplay`, which links both, the linker takes one of the two. If wrong: "defined twice" when linking; then the scene links `vkplay_game` without it.
- Ruling: a third `ShipKind`, `Light`, for most enemies: it flies as the table says for fighters, but has weaker weapons, shield and hull. The spec wants a fighter gone after 4 to 8 s under one laser, and the player's only after 15 to 25 s under two; one kind cannot do both. If wrong: give `light.*` the numbers of `fighter.*`.
- Ruling: `ShipNumbers` has `grip`, how hard the assist bends the way (fighter 240 m/s²), beside the time to full speed. With the acceleration of the table alone (120) a half turn needs 3 s to be taken back, and the spec says 1 to 2.
- Ruling: `Ship::rest` keeps what rounding took from `place`. Without it a flight at 10^12 m is 4.9 mm away from the same one at 0 after a minute; the plan allows 1.
- Ruling: boost has no limit in time or energy, since the spec names none. If wrong (everybody boosts always): a share like `heat`.
- Ruling: a `Tuning` that was not read from the file is all zeros; the code holds no second set of numbers. If wrong: a program that forgets to load it has ships that do not move, seen at once.
- Ruling: at least 25 m between any two rocks, so that a fighter (6 m thick) gets through everywhere and pilots never sit in a dead end. If wrong: `kRockGap` in `fight.h`, and the checksum in `test_touch`.
- Ruling: one starts at (0, 0, 7300) from the middle of the field and looks along -Z at the nearest clump, at (0, 0, 5000) for every seed; the station is at (3000, 250, 8700), 3.3 km away. Constants in `fight.h`.
- Ruling: a collision costs hull, never shield, by how much one's own speed changes: 0.0016 of the hull for each m/s above 20.
- Ruling: `world_add` also takes the `Tuning`, since a ship starts with its missiles and flares.
- Ruling: nothing hurts one's own side, and shots pass through friends. If wrong: `first_met` in `weapons.cpp`, and pilots have to learn to hold their fire.
- Ruling: a missile turns 16 degrees a second and goes off at 3 m. Then a hard turn with boost shakes it off from 0.6 to 1.7 s before the hit, and neither earlier nor later (table in the book). At 0.5 s it still hits; 30 of 36 cases from 0.5 to 1 s miss.
- Ruling: a flare always draws away every missile that follows its ship within 1000 m; they are few instead (6).
- Ruling: `Laser` is told in every step while it fires (from, to), `Explosion` also for missiles (`strength`: metres across); a ship's one is followed by `ShipGone`.
- Ruling: every pilot has a `chance` of his own, instead of one that `pilot_fly` is given: only so a fight flown by a bot can be played back by `fight_replay` without that bot.
- Ruling: `fight_record` and `fight_replay` write and read a `Recording` (seed, numbers, middle, one input a step); whoever plays it back calls `fight_begin` and `fight_step`. What the plan calls the test `fight_repeats` is part of `game_fight`.
- Ruling: a new event `Arrival` for each ship of a wave, for the flash that the design asks for.
- Ruling: `fight_by_chance` judges its 300 fights (3 seeds of 100) together. Each hundred alone would leave 40 to 60 % by mere luck now and then, above all on another system.
- Ruling: two thirds of the rocks have a radius of 8 m or more (142 of 5000 above 100 m with seed 1), and waves prefer directions with large rocks. With mostly small ones only 9 % of a fight was near a large rock. If wrong (too expensive to draw, too full): `rocks_scatter`.
- Ruling: difficulty is set so that a bot of skill 0.5 wins about half. How that compares with a person nobody knows: `pilot.enemy_skill` (0.75) is the first number to change after Philipp has flown.
- Ruling: Q and E roll, not the wheel: a wheel cannot be held.
- Ruling: no recordings for measuring yet (`--fight`, `--record-fight`): `--set bot=1 --set seed=N` gives the same fight each time.
- Ruling: stars and the sun's disc are drawn by the effects at the size of the output, not into the surroundings, where a texel is 0.18 degrees wide.
- Ruling: a weak lamp goes along with the eye and lights one's own ship, and ships lean into their turns: only for the picture.
- Ruling: the mouse is held by the window while a scene drives and the panel is closed; its pointer is one of our own. The first five frames after that are ignored, since taking the mouse is told as a movement.
- Ruling: sound opens only in a window (`SceneInit::interactive`); in the container by the socket of PulseAudio or PipeWire, which `dev.sh show` alone hands in.
