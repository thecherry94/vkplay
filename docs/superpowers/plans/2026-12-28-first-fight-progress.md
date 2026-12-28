# The first fight: how far it is

The memory of [the plan](2026-12-28-first-fight.md), for whoever goes on, on whichever computer. A line for each task that is done, each decision that the plan did not contain, and what comes next. Newest at the bottom of each part.

## Next

- Branch `fight`: task 9 (plain shapes), then 10 (space around it) and, once `fight-rules` is merged, 11.
- Branch `fight-rules`: tasks 1 to 5.

## Done

- Task 6, the program hands over the controls: `gpu_drive`, `motion_on_cpu`, `gpu_motion`, `camera`; 42 tests of the program on the card; `same-frames` 20 of 20 the same bits. Two deliberate damages (no shift of what is remembered, no HUD) are caught by `gpu_drive`.
- Task 7, the renderer as a game sees it (`src/scenes/model/stage.h`): `stage_gpu_*`; `things*`, `*_free_*`, `gpu_drive` on the card, 105 of 105; `same-frames` 20 of 20 the same bits.
- Task 8, the shift of the origin (`Stage::shift`, `Comings::shift`, `camera_shifted`): `stage_gpu_shift_*` with mistakes 1010 to 1012; 101 card tests of what it touches; `same-frames` 20 of 20. RTX 3080, 2560x1440, 5,060 things up to 40 km away: 4.07 ms a frame, 4.93 with a shift (`test_stage field`). Chapter "A middle that travels".

## Decided on the way

- Ruling: work began on the PC at home, before task 0 (the laptop is green), since Philipp said on 2026-12-28 "we can start working on this PC now, too". Task 0 is done whenever the laptop is next used, at the latest before task 15. If wrong: faults that only MSVC finds come late.
- Ruling: this file is in Git instead of in a folder that Git ignores, since two computers share it.
- Ruling: no chapter for task 6 alone; how a scene drives is told in the chapter of task 8, which it is made for. If wrong: a page is missing for a while.
- Ruling: keys while the window is not in front are left out in `read_controls` itself; the test the plan asks for in task 11 needs a window and goes to `press_keys.py`, on a virtual screen.
- Ruling: `Stage` is a `Scene` with a few more functions, made by `make_stage(wish)`, instead of an object that holds one: the class in `model_scene.cpp` needs no friends that way. Settings go through `set`, the model through `SceneInit::model`, so the wish holds only runs, `only_patterns` and `lamps`.
- Ruling: a shift refits the top level instead of building it anew as the plan says: everybody moves alike, so neighbours stay neighbours. Cheaper, and just as good a tree.
- Ruling: `leaving_offset` stays as it is; no test at 40 km through a narrow field of view, no mistake 1013. It grows with the distance already, by 1 cm per km, and a picture of 5,000 things up to 40 km away shows no speckles. If wrong: a thin lit gap far away that only a telescope shows.
- Ruling: the test `shift_far_away` belongs to `Fight` and comes with task 11, when both branches are together.
- For task 9: models for space carry no `age`, or else whatever lies below height 0 gets a dirty foot.
- After merging `fight-rules`: the chapters of part 10 have to be put in order (`tools/book/renumber.py`), "A middle that travels" after the pilots.
