# The first fight: how far it is

The memory of [the plan](2026-12-28-first-fight.md), for whoever goes on, on whichever computer. A line for each task that is done, each decision that the plan did not contain, and what comes next. Newest at the bottom of each part.

## Next

- Branch `fight`: task 6 (the program hands over the controls), then 7 and 8.
- Branch `fight-rules`: tasks 1 to 5.

## Done

- Task 1, branch `fight-rules`: a ship that flies. `ctest --test-dir build/linux-release -R ^game_flight$`: passed. Build only these: `cmake --build --preset linux-release --target test_flight`.
- Task 2: numbers in `assets/game/tuning.txt`, read again while the game runs. `ctest --test-dir build/linux-release -R ^game_`: 2 of 2 passed.
- Task 3: 5000 rocks from a seed, a grid that finds them, ships that bounce off rocks and each other. `ctest --test-dir build/linux-release -R ^game_`: 3 of 3 passed.
- Task 4: laser, gun, missiles, flares, shield, hull, wrecks, events. `ctest --test-dir build/linux-release -R ^game_`: 4 of 4 passed.
- Task 5: pilots, waves, recordings, `check_fight`. `ctest --test-dir build/linux-release -R "^(game_|fight_)"`: 7 of 7 passed; debug with undefined-behaviour traps: 6 of 6 (before variables were renamed). `check_fight fights=4000 seed=300`: no faults, 55.3 % won, median 237 s.

## Decided on the way

- Ruling: work began on the PC at home, before task 0 (the laptop is green), since Philipp said on 2026-12-28 "we can start working on this PC now, too". Task 0 is done whenever the laptop is next used, at the latest before task 15. If wrong: faults that only MSVC finds come late.
- Ruling: this file is in Git instead of in a folder that Git ignores, since two computers share it.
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
- Ruling: two thirds of the rocks have a radius of 8 m or more (139 of 5000 above 100 m), and waves prefer directions with large rocks. With mostly small ones only 9 % of a fight was near a large rock. If wrong (too expensive to draw, too full): `rocks_scatter`.
- Ruling: difficulty is set so that a bot of skill 0.5 wins about half. How that compares with a person nobody knows: `pilot.enemy_skill` (0.75) is the first number to change after Philipp has flown.
