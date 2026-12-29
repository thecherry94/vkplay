# Places that load while one flies: Implementation Plan

> Prepared, not built. Philipp, 2026-12-29: "For now you can already prepare everything needed for that change." It is Task 9 ("Places that arrive") of [the star system's plan](2026-12-28-solar-system.md), worked out.
> Steps use checkbox (`- [ ]`) syntax. **[M]** measured (here: read from the log of `space_gpu_nest`, release, RTX 3080, 2026-12-29 02:55, or from the book), **[C]** computed from file sizes and code, **[G]** a guess.
> Nothing was built or run for this plan. Line numbers are those of 2026-12-29; `src/game`, `src/scenes/space` and the nest were being changed meanwhile.

> **Built on 2026-12-29, tasks 1 to 7, simpler than planned.** No model file was changed and there is no `crew.gltf`: `things.txt` says `without=<object>`, and the object arrives later out of the same file. All `.hull` files are still read at the start. Not built: tasks 8 and 9 (variants, rocks at run time). The fault in `world_rays.cpp` is mended: the table has a bit for every material that may arrive, and such a thing is a wall for somebody on foot, also where it has holes.
> Measured: Kestrel to the mine at 2560x1440, RTX 3080: median 4.31 and 4.33 ms (all resident: 4.22 and 4.25), slowest frame 9.2 and 9.0 ms (13.3 and 7.2); three lanes round and round: 9.4 ms at most. On the card 848 MiB instead of 601: it pays from the tenth place on.

**Goal:** a station, a mine, a hideout is read while one flies there and let go afterwards, whatever their number, and no frame stutters. Asteroids made at run time come in by the same door.

## What is there

`Meshes` (`src/base/meshes.*`) does the hard part already: a file is read by a thread, copied and built by a second queue, put into the scene by `Comings`, and its room is used again.

| Limit | Value | Where |
|---|---|---|
| copied in a frame | 1 MiB, one mesh after the other | `meshes.cpp:25` |
| threads that read | 2, at the lowest priority | `meshes.cpp:23` |
| triangles in one piece | 100,000, then halved; at most 3.2 million in a file | `arrival.h:32`, `arrival.cpp:173` |
| table of triangles | 8,388,608 of 96 bytes, scene and room together | `compact_triangles.h:48` |
| room | taken once at the start; 64 materials and 64 textures unless said otherwise; 100 bytes of structure per triangle | `meshes.h:32`, `meshes.cpp:477` |
| meshes at a time | 1024 | `meshes.h:37` |
| parts of a thing | at most 64; each **piece** takes a place, and a run's `parts` must be at least the piece's | `comings.h:39`, `comings.cpp:176` |
| table of textures | 4096 | `texture_table.h:9` |
| cost for the picture | median +0.16 to 0.25 ms while meshes stand there, slowest hundredth unchanged, at most 0.8 ms of the frame's thread [M, book "Meshes that arrive"] | |

**Works for a place as it is:** quantized normals (undone by the loader), `KHR_materials_emissive_strength`, roundness (`arrival.cpp:50`), stone (it travels as `grain` in the material; the shader for it is made because the resident rocks have it, `model_scene.cpp:413`), a station that turns (`Kind::Moves`, all pieces go along, `comings.cpp:255`), a middle of the world that jumps (`Stage::shift`). Instanced tables are written out as triangles, and no place has any. Nothing in a place bends, so `kNoEntries` never comes up.

**Lamps are no obstacle.** Even today no surface of a place is in the list of lamps: all of them stand in reserved places, which `light_list.cpp:158,199` skips. The log says "lamps 0.00 MiB" [M]. What lights a place are free lamps (`mine_shown.cpp:105`, `nest_shown.cpp:22`). So the picture loses nothing.

## What is missing

1. **`Stage` cannot do it.** It knows meshes by name only (`stage.h:32-36`); room can be asked for by a `--things` script alone (`opening.cpp:82`).
2. **A file becomes one mesh.** `one_mesh` (`arrival.cpp:15`) throws all objects together. `nest.gltf` has eight, `mine.gltf` four, all at the origin: the barge would sit in the pit.
3. **Pictures come along each time.** Mine and nest have 49.3 MiB of them, station and yard 33.3 [M]. Today 83 textures of ten files are 31 on the card, 150.9 MiB [M]; `Meshes::read` compares with nobody and brings copies: 33 to 49 more frames for each place, and up to 99 MiB for two.
4. **No room means never.** `take_room` (`meshes.cpp:208`) refuses for good, also if room gets free three frames later.
5. **Nobody can wait for it.** `wait_for_threads` covers the threads; when the card is done is told by a fence (`beside.cpp:74`). So the *frame* in which a mesh is ready differs from run to run.
6. **Small things live in the places' files but are used elsewhere:** boats and barges fly in the lanes (`fight_shown.cpp:115-116`).
7. **The game:** `comes` compares file names (`fight_shown.cpp:153`), one run per place; all `.hull` files are read at the start (`system.cpp:143`, 13.5 MB for three); lamps of mine, yard and nest are numbers in headers. The nest has `nest.den` beside its hull now: that is the right form for all.
8. **A fault to mend on the way:** `world_rays.cpp:27` makes the table `soft` for the scene's own materials only, `world_rays.slang:59` reads it with any material's number. Somebody on foot beside a thing that has arrived reads behind the buffer. Does not happen in space today (no such rays), but will in stations.

Ages: what arrives looks new (`comings.cpp:214`). No place uses them. Left alone.

## How much, and how long

The large body of each place, without small things [C]:

| | triangles | pieces, parts | to copy | frames | with own pictures | on the card, with structures |
|---|---|---|---|---|---|---|
| station | 268,650 | 4, 20 | 37.8 MiB | 38 | 72 | 45.9 MiB |
| mine | 239,336 | 4, 22 | 30.4 | 31 | 80 | 37.5 |
| shipyard | 265,586 | 4, 25 | 37.3 | 38 | 71 | 45.2 |
| nest | 365,846 | 4, 26 | 44.6 | 45 | 94 | 55.5 |

- **Reading:** 210 to 230 ms for each file, while ten were read at once [M; the nest had 265,000 triangles then, 398,000 now]. Joining, cutting, packing: 0.1 to 0.3 s [G]. Building: two rounds to the card for each piece, about 8 to 12 frames [G].
- **In all 1.0 to 1.5 s at 60 pictures a second** [C, with those guesses], 2.3 at most with own pictures. From a cold hard disk +0.5 s [G].
- **An empty texture cache** would compress ten pictures of 2048 x 2048 on that thread: seconds, not measured. Shared pictures that stay resident make this go away.
- **Rules:** `place_things` "some milliseconds" (its header), a nest's ways 0.2 s (`ways.h`), reading its hull 6 MB. All on a thread already, but for the hull.

What the game leaves [C from `drive.cpp`, `lane.cpp`, `system.txt`]:

| | seconds |
|---|---|
| fast drive, from 1500 km (`kPlaceShows`) to letting go at 4 km | 17.8; charged 13.2 |
| lane, last 1500 km | 9.2 |
| lane, from its first ring, where the goal is known | 25 |
| shortest trip by hand (60,000 km), from "Goes" | 50 to 54 |
| until the place one leaves is out of sight (1500 km) | 13.9 by drive, 9.3 by lane |

So **time is there, six times over**, even if one asks no earlier than today. The budget of 1 MiB a frame stays.

**Memory, honestly:** the four bodies take 184 MiB now. Two berths of 450,000 triangles and vertices, with 45 bytes of structure for each triangle (31 are used [M]), take 155 MiB. That saves next to nothing with four places. Each further one costs 46 MiB today and none then; a dozen would be 550 MiB. The gain is the number of places, not today's frame. 837,000 triangles stay resident (rocks, ships, wrecks, gates).

## Decision

**Two berths for places, resident pictures and small things, one file per place, asked for when the goal is known.** In `things.txt` remain shapes, ships, wrecks, the gate, and a new `crew.gltf` with everything small that moves (boat, barge, miner, catcher, tug, panel, turret, dish, reactor, people in suits: 9,400 triangles, 1.5 MiB). The ten pictures of stone, plates and hull stay too (49.3 MiB). What arrives is only the large body, and it wears those pictures.

Why not otherwise:
- *All resident, as today:* 46 MiB and a longer start for each variant. Twenty places would be 900 MiB.
- *Another scene at each arrival, behind a flash:* loads for about two seconds [M: 1.8 s for the scene, with validation], and the ship, its wingman and the sky would have to outlive it.
- *Cut places into squares like the large world:* a place is 1 to 2 km wide and seen as a whole. Pieces are enough.
- *Own pictures for each place, unshared:* works without any change in the loader, and doubles time and memory. Kept as what happens for pictures that nobody else has.

**Which two:** where one begins again when lost (`last_station`), and the one that is seen or flown to. Only from the nest to a new place three are wanted: then the nest has to be out of sight first (13.9 s), and 36 s are left of the shortest trip.

**If it is late all the same,** rules and picture stay together: `journey_at` is called only when both are there, so nobody hits what he does not see. The drive then comes no closer than 40 km and says "resolving", instead of letting go in empty space.

## Tasks

### Task 1: A mesh out of a file by name, and `soft`
**Files:** `src/base/arrival.{h,cpp}`, `meshes.{h,cpp}`, `world_rays.cpp`, `tests/test_arrival.cpp`.
**Interface:** `arrival_read(file, pictures, out, most, std::string_view object = {})`, `Meshes::load(file, object = {})`: only the nodes of that name; a name that is not there refuses with a sentence. `soft` gets room for `ModelData::room.materials`, and `Meshes` writes the bits of what arrives.
- [ ] `arrival`: from a file with three objects at one place exactly the triangles of one; whole and in pieces; an unknown name. `soft`: number of bits covers every material the room can give (processor only: never try the wrong address on the card).
**Cost:** nothing in a frame. A file is parsed once for each name asked for, 0.2 s on a thread.

### Task 2: Pictures that are there already
**Files:** `gltf_pictures.cpp`, `model_data.h` (`PictureSettings`), `model.{h,cpp}`, `meshes.cpp`, `tests/test_arrival.cpp`, `things_tests.cmake`.
**Interface:** `struct KnownTexture { uint32_t number, width, height; }`; `Model::known` by the cache's key (also of textures not compressed yet, whose key lies in `ModelData::uncompressed`); `PictureSettings::known`, a pointer to that table: a hit keeps the number and unpacks nothing. Read by threads, never written after loading.
The key holds the picture's bytes and its role, so the "lid" of the book (same picture, another use) gets its own copy as before. The ten files agree in all roles today: 31 of 31 [M].
With textures by distance on (over 300 MiB, not the case in space), sizes in materials change on the way: then nothing is shared, and the log says so.
- [ ] A file whose pictures are all resident takes 0 textures and copies no image (say both numbers in the log: "10 pictures, 10 were here"). Load and unload it: the scene's own pictures are still there. Then one picture of its own among them.
**Cost:** saves 33 to 49 MiB and as many frames for each place.

### Task 3: Waiting for room, and waiting on purpose
**Files:** `meshes.{h,cpp}`, `beside.{h,cpp}`, `room.*`, `tests/test_comings.cpp`, `things_tests.cmake`.
**Interface:** `MeshRoom::berths = 1`: the room is divided into so many equal ones, each a `Room` of its own, and `load(file, object, berth)` says into which. In one large room gaps would decide: after places of 350,000 and 390,000, 60,000 are left in a corner of 800,000, and the next place of 400,000 does not fit although there is room for it. A mesh that finds its berth full while something is leaving it waits, and keeps what it has read; it is refused only when nothing leaves any more. `bool Meshes::finish(Gpu&)`: everything asked for is ready when it returns; between two frames, never while one is recorded; waits for the fences, and with one queue only sends the work by itself. It leaves the barrier of `beside.cpp:95` owed to the next frame.
- [ ] Played by chance on the processor: places of 150,000 to 400,000 triangles, in pieces of at most 100,000, one in each of two berths, 10,000 changes: whatever is no larger than a berth always fits. `finish` in frame 0 gives the same bits as resident; `--late`; once with one queue only.
**Cost:** nothing without waiting.

### Task 4: `Stage` hands it on
**Files:** `stage.h`, `model_scene.cpp`, `opening.{h,cpp}`, `test_stage.cpp`.
**Interface:**
```cpp
std::optional<MeshRoom> StageWish::room;                                                  // beside the runs, one of which has only `parts`
virtual Handle arrives(const std::filesystem::path& file, std::string_view object, uint32_t berth) = 0;
enum class Arriving { Comes, Ready, Never };
virtual Arriving how_far(Handle mesh) const = 0;
virtual Handle spawn(uint32_t run, Handle mesh, const glm::mat4& world, bool now = false) = 0;
virtual bool leaves(Handle mesh) = 0;      // Comings::forget, then unload; false: something of it still stands there, ask again
virtual bool finish_arriving() = 0;        // for runs without a window
```
- [ ] `test_stage arrives`: a body resident and arrived, same bits with `upscaler=0 denoise=0`; there and back five times, and the log's bytes on the card are those after the first time. Mistake 1030 (a free number: ask the table first): one frame slot does not hear of its textures; must be seen.
**Cost:** 155 MiB, taken at the start. If the room is refused (`meshes_room_problem`), the game loads `things_all.txt` with everything, and says so.

### Task 5: Files in their new form
**Files:** `tools/space/{station,mine,shipyard,nest}.py`, `assets/models/space/things.txt`, new `crew.gltf`, `things_all.txt`; `fight_shown.*`. **Only when whoever is at the nest has finished.**
Runs: per-place runs go; two new ones, `Rests` and `Moves`, 16 places of 40 parts each (2 places x (4 pieces + switched lights), 26 parts today). `nest_lit` and `nest_dark` (13,428 triangles each) arrive by name out of the nest's file. Room: 2 berths, together 900,000 / 900,000 (the nest needs 393,000 with its lights), 128 materials (two nests have 70, so 64 would refuse), 32 textures, 40 MiB of structures.
- [ ] With `things_all.txt` nothing changes: `mine_*`, `space_*`, and a picture at each place against the build before. A place's name that is resident is taken from there, else it arrives: so one program can do both, and Task 6 has its truth.
**Cost:** 1280 rows reserved, 0.1 MiB.

### Task 6: The game asks
**Files:** `src/game/journey.{h,cpp}`, `sim/system.cpp`, `sim/drive.*`, new `src/scenes/space/place_loader.{h,cpp}`, `space_scene.cpp`, `hud.cpp`.
**Interface:** `std::vector<size_t> places_wanted(const Journey&)`: at most two, the first first (goal from `Goes` and `LaneTakes` on; who has no goal: nearest within `kPlaceShows`; and `last_station`). `Place::shape`, `den` are read by `place_things` on its thread and forgotten with it; `system_load` only asks whether the file is there and reads its head. `place_loader` is a small machine without Vulkan (wants, has, leaves) over an interface that a test can play.
`things_come_and_go` calls `journey_at` when rules **and** mesh are ready. The drive holds at 40 km until then. A damaged file: the place stays away, HUD and log say so, the drive lets go at 40 km.
- [ ] `game_places` (processor): 1000 trips by chance with goals changed on the way, ambushes, death while something loads: never three at once, never the last station gone, never `here` without a mesh; ten simulated seconds of delay hold the ship at 40 km, and it arrives after that.
- [ ] `space_gpu_*` as they are; new: Kestrel, mine, yard, Kestrel, nest and back in one run, "0 refused" and "could not come" absent.
**Cost:** no frame above 16 ms on the RTX 3080 (`each_ms`, `impatient=1`); limit of `space` (4.2 ms) stays.

### Task 7: Seen, measured, written down
- [ ] A film of each arrival, `tools/films/jumps.py`, beside the resident one: a place appears as a pixel, not as a thing. `--pace` on Philipp's screen is Philipp's to start.
- [ ] A trip measured in turns, resident and arriving, five each; start of the program before and after (`tools/measure/opening.py`). Chapter in `docs/book/10-a-game`, CLAUDE.md, `check_station` and `hulls.py` with the new files. Then the switch: `things.txt` becomes the short one.

### Task 8: Variants out of files (before any generator)
- [ ] `system.txt` names `file=nest_3`; each variant is a `.gltf`, a `.hull`, a `.den`; lamps of mine and yard move into such a text as well. `nest.py seed=`: 20 MB for each (14.8 + 6.0), so written into `assets/made`, not committed.

### Task 9: Rocks at run time
**Recommendation:** a C++ tool first, `make_nest <seed> <folder>`, which writes the same three files; then the same functions on a thread while one flies. One way in, and every rock can be looked at and checked.
- To become C++: the formula (`solid`, `empty`, caves, craters: 100 lines), `layers` and `skin` (`stone.py`, 90 lines), where things hang (`wall`), and the hull. To stay Python: the furniture, as finished modules in a resident file that a den places. Otherwise 570 lines of `nest.py` and 420 of `girders.py` would follow.
- **Rock:** 208 x 155 x 174 = 5.6 million corners. Python takes 20 s on one core [M, book]; C++ 1 to 3 s [G]. **Hull:** 216 x 151 x 185 cells; for the rock itself the formula gives the sign and a distance transform the metres, 0.2 to 0.5 s [G]; modules bring small hulls of their own. **Ways:** already C++, on a thread, 0.2 s. All of it fits into 25 s on one thread at the lowest priority.
- `Meshes` then needs `load(ModelData&&, name)`; `arrival_from` has that form already (`arrival.h:41`).
- [ ] The same seed gives the same bytes twice; 200 seeds on the processor: each mouth reaches hall and core with 12 m to each side, no lamp in rock, triangles within a berth.

## Runs without a window

| | today | with this plan |
|---|---|---|
| picture tests | `patient_`: the frame waits for `place_things` (`space_scene.cpp:259`) | it waits for `finish_arriving` too: a place is there in the frame in which it is wanted, whatever disk and card do |
| `visit=`, `begin_at=`, another round | `begin()` works synchronously | `begin()` calls `finish_arriving`; in a window as well, once, behind the first picture |
| `same-frames.cmake` | has no run in space | must stay all the same; Task 5 compares places by itself |
| `--late` | | `finish` writes only into room that no frame reads; tested in Task 3 |
| benchmarks | `impatient=1` frees only light and shaders; `SpaceScene::patient_` and `ModelScene::patient_` look at the window alone (`space_scene.cpp:134`, `model_scene.cpp:358`) | both also obey `impatient`: 1 measures loading beside the picture, 0 repeats to the bit. A benchmark's second is about 0.4 s by the clock, so 17.8 s are 7: still enough |

## Risks

- **The numbers with [G].** Task 1 ends with measuring them on a thread, `arrival_read` alone, for all four files. If a place takes over 4 s, asking as soon as the goal is known is no comfort any more but needed.
- **Memory of the driver.** Staging (up to 45 MiB) and loose structures are made on a thread and freed in one frame (`meshes.cpp:393`). Measured so far with 200,000 triangles, not with 366,000. If a frame shows it: free one buffer a frame.
- **On Windows** the threads that unpack pictures do not inherit the low priority (`platform.cpp:22`). Matters only for pictures that are not resident.
- **Pieces of up to 26 parts, all with the place's full list of materials:** rows, not triangles. A place with more than 40 is refused; `nest.py` must print its number.
- **While a place is near and one is fast,** the middle of the world jumps in many frames and all 10,000 resting rows are written anew, 0.9 ms each time [M, book, 5,000 things]. That is so today; loading comes on top. Showing rocks from 100 km on only would save it: measure first.
- **Two agents in the same files.** Tasks 1 to 4 touch `src/base` and `src/scenes/model` only and can be done now; 5 and 6 wait for the nest.
