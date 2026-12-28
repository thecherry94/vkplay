# The first fight: how far it is

The memory of [the plan](2026-12-28-first-fight.md), for whoever goes on, on whichever computer. A line for each task that is done, each decision that the plan did not contain, and what comes next. Newest at the bottom of each part.

## Next

- Branch `fight`: task 6 (the program hands over the controls), then 7 and 8.
- Branch `fight-rules`: tasks 1 to 5.

## Done

- Task 1, branch `fight-rules`: a ship that flies. `ctest --test-dir build/linux-release -R ^game_flight$`: passed. Build only these: `cmake --build --preset linux-release --target test_flight`.
- Task 2: numbers in `assets/game/tuning.txt`, read again while the game runs. `ctest --test-dir build/linux-release -R ^game_`: 2 of 2 passed.
- Task 3: 5000 rocks from a seed, a grid that finds them, ships that bounce off rocks and each other. `ctest --test-dir build/linux-release -R ^game_`: 3 of 3 passed.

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
