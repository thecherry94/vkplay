# The quarter around the mender's lane: where everything comes from

An original scene: a small quarter of an invented town at night, in which "the umbrella mender's lane"
(`../night_alley`) is one street among several. Geometry, plan and signs with their invented letters are written by
`tools/town`; nothing was modelled after an existing place, brand, game or film. Camera poses: `poses.txt`. Two ways through
it: `flight.txt` (from the lane over the square, down the long street, back over the roofs) and `walk.txt`.

The lane is not stored again. `town.gltf` begins with everything that `night_alley_walker.gltf` says and points at the lane's own
`.bin` files and pictures, so this folder needs the folder `night_alley` beside it. Only the two walls that
closed the lane's cross street show nothing here, because the street goes on.

## The files here

| File | What |
|------|------|
| `town.gltf`, `town.bin`, `town_2.bin` | the lane, and the quarter around it |
| `town_sky.hdr` | low clouds that the town lights from below |
| `steam.txt` | eight places where steam rises, five of them in the lane |
| `particles.txt` | the loose contact of the noodle bar's sign, and the wind, as in the lane |
| `crumpled.txt` | seven things that have to fall, sag or crumple: tarpaulins, tied sheets, sacks |
| `textures/town_*` | painted by our own code |

Make it again (the photographs are only needed for the pictures of the roads):

    cmake -P scripts/fetch-night-alley-sources.cmake
    build/linux-release/make_town assets/models/night_alley/night_alley_walker.gltf assets/models/town assets/downloaded/night_alley_sources

With `own` in place of the last folder it makes the pictures that need no photographs, which is all but the roads.

The committed files come from GCC in the Linux container. Another compiler asks for random numbers in another
order here and there, and its town differs in details.

`crumpled.txt` was made with Blender 5.2.2, its cloth, without a window and without rendering anything. No exporter is used; the script writes
plain numbers:

    blender --background --factory-startup --threads 2 --python tools/town/blender/crumpled.py -- assets/models/town/crumpled.txt

## With somebody real in the lane

`scripts/dev.sh person` (or `cmake -P scripts/fetch-person.cmake`) also writes
`assets/downloaded/town_person/town_person.gltf`: the same town around the lane with the person described in
`../night_alley/SOURCES.md`. It is never committed.

## Painted by our own code (`tools/town/pictures.cpp`)

`town_signs_light`, `town_boards_base`, `town_windows_light`, `town_goods_base`, `town_tiles_*`, `town_stucco_*`,
`town_setts_*`, `town_far_*`, and the sky. `town_prints` (notices, stickers, slips with prices, all in invented letters) and `town_flags` by `tools/town/small.cpp`. `town_road_a_*` and `town_road_b_*` too, with the
stones and the colour of the asphalt taken from a photograph.

## From photographs

No new ones. The roads use `asphalt_02` (Rob Tuytel, https://polyhaven.com/a/asphalt_02, CC0 1.0). Brick, tiles, concrete, plaster, wood and iron
are the lane's textures in other tints; `../night_alley/SOURCES.md` lists all of them, CC0 1.0 from Poly Haven.

## The people in its streets

`people.txt` says who is there and what they do (`--set people=1`; `src/base/people.h`). The two cats are ours: shape, joints and movements are
calculated by `tools/cat`, which writes `../cat`. The people are fourteen characters of the
Microsoft Rocketbox Avatar Library (MIT, https://github.com/microsoft/Microsoft-Rocketbox, read on 2026-12-24) and 98 of its recorded
movements. `scripts/dev.sh people` (or `cmake -P scripts/fetch-people.cmake`) fetches them with checksums into the git-ignored
`assets/downloaded/rocketbox`, and `make_people` writes `assets/downloaded/people/people.gltf`. Neither is ever committed.
