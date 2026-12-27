# Things that come and go while the scene runs

26 December 2026. A design with two probes. Step 1 is built (book, "Things that come and go"); what differs from this text stands at its end. [M] measured on the RTX 3080, 1920x1080, `quality=3`; [A] counted in the code; [G] guessed.

## In short

Today everything is known when a scene is loaded. A game spawns and removes, grass grows around whoever walks (`grows`), and a world in squares is the same thing on a larger scale. All three need one mechanism, and more than half of it is there: an entry of the top level may be empty, and `accel_move` builds instead of refitting when one is filled or emptied.

**Recommendation: numbers are reserved when the scene is loaded, in runs. One place, `Comings`, collects all changes, writes the tables in one pass and builds the top level at most once in a tenth of a second for everybody.** An object keeps its number for as long as it is there. Objects first (6 hours [G]), meshes that arrive after that.

The price [M, part 5]: a frame in which something comes or goes takes 0.1 ms longer in the lane, 0.3 in the town and 0.9 in the world, whether it is one object or a hundred; with 10,000 at once 0.6 to 1.4. It is paid twice, since there are two top levels. 10,000 places kept free cost nothing that can be measured in the world, and at most 0.1 ms elsewhere.

## 1. What one object leaves behind today [A]

| Table | Bytes | Who reads it | For something new |
|---|---|---|---|
| object (`GpuInstance`), one per part of its mesh | 80 | every hit | written |
| entry in the lists of both top levels, one per object | 2 x 64 | the build | written, one list per frame |
| where its triangles begin (`CompactTriangles::first`) | 4 | paths | the same as any other object of its mesh |
| its lamps (`LightListRef::first`) | 4 | every hit | `kNoLight`: what glows is found by chance until its piece brings a list |
| age (`AgedThing`) | 40 | where the scene has an age | `look` only; no ground, so no dark foot |
| movement (`GpuMovement`) | 48 | only what sways or moves | zero |
| where its bent vertices begin (`first_way`) | 4 | only what sways or moves | that of its mesh |
| how it leans (`SwayPlace`) | 48 | `cs_lean` | written |

About 210 bytes for something at rest, 310 for something in the wind. 10,000 of them at once are 2 to 3 MB.

## 2. Who believes that objects never change [A]

| | What it believes | What to do |
|---|---|---|
| The order of the table | rests, sways, moves, travels, bends: ranges, and `first_mover`, `movement`, `first_way` count from their beginnings | reserve a run at the end of **each** range that is wanted. Nothing ever moves up |
| Top level | refits as long as the same entries are empty | builds when they change. Exists already |
| Motion vectors | a number is the same thing in both frames | a new object has movement 0. A number rests for two frames before it is given out again |
| History (Ray Reconstruction, our denoiser, fog, steam) | keeps light and depth, no numbers | nothing. What pops up is new surface, like what a corner uncovers |
| Reference, `rt_sum` | the scene stands still | begins again (`reference_restarts`) |
| Drawing without view rays (`Model::draws`) | a list made once | entries for the run, `hidden` until something is there. Large scenes use view rays and need nothing |
| Rain map, drips | made once from everything | what comes does not keep rain off. Good enough for things; squares of the world bring their own piece of map (step 6 of the large design) |
| Lamps: list, table, regions | made once | things: a free lamp (`free-lamps`), and a mark on the object, so that a path does not count its glowing triangles twice. Squares: a new table from a thread, exchanged as a whole |
| Panes, clear bodies | chosen from a list made once | not in the first step: such meshes are refused with a sentence |
| Textures by distance | boxes made once | boxes of a run are asked for like those of what moves |
| Somebody on foot | asks with rays | nothing. What appears around him holds him, so a game must not spawn there |

## 3. How it works

**Kinds of numbers.** An object has one entry (in the top level) and as many rows as its mesh has parts. A run has a kind (rests, sways, moves) and a size; both are fixed when the scene is loaded. Inside a run a plain list of free numbers does; `grows` keeps its own, in a run of 20,000 (fine squares up to 45 m away: 13,700, and 4500 small things at most [A, `ground`]).

**Meshes are named when a run is reserved.** Then none has to stand in the scene for its own sake. A mesh that wind bends and that is named counts as one that stands many times: `sway_tables` skips what stands nowhere, and then nobody would bend it.

**A change** is a list: *this number becomes this row*, or *this number becomes empty*. Whoever sways hands in the whole `SwayPlace`, since its ripples follow from the width of its mesh; the rest is copied from a pattern of the mesh. Whoever wants something hands in lists, whenever they like. Nothing happens until `record`, once in a frame:

1. Is anything waiting, and was the last change long enough ago? If not: refit, as today.
2. The rows go into the tables, by one copy from memory of this frame's slot, after the frame before has read them.
3. This frame's list gets the entries, and this frame's top level is **built**. In the next frame the other list, and the other build.
4. From then on nobody refers to what has gone. In the third frame its number is free. The memory of a mesh goes back once the third frame has begun.

**Why wait and collect?** Because a build costs what the whole scene costs, not what has changed: 0.9 ms in the world, twice, once for each frame in flight. Ten times a second is often enough for grass (0.3 s on foot, 0.1 s by car) and squares. A game can say *now*, for a shot or a door; then it is this frame, and the next change waits longer.

**A mesh that arrives** goes the way the large design describes (part 5): threads read and check it, a second queue sends it, its structure is built and made compact, and only when all of that is done the handle says *ready*. Its triangles and structures lie in memory that was taken at the start (`VmaVirtualBlock`). An object whose mesh is not ready stays out, and comes with the next change after it is.

## 4. The smallest interface a game would like

```cpp
struct Handle { uint32_t number = 0, turn = 0; };        // turn: how often the number was given out. An old handle finds nobody
enum class Kind { Rests, Sways, Moves };
struct Thing { Handle mesh; glm::mat4 world; Kind kind = Kind::Rests; float sways = 0; bool lamp_of_its_own = false; };

Handle comings_mesh(Comings&, const std::filesystem::path& file);        // reads beside the game; asks nobody to wait
bool   comings_ready(const Comings&, Handle mesh);
Handle comings_spawn(Comings&, const Thing&, bool now = false);          // 0: the run is full, and the log has said so once
void   comings_move(Comings&, Handle, const glm::mat4& world);           // only Kind::Moves; seen in this frame, with motion vectors
void   comings_remove(Comings&, Handle, bool now = false);
Run    comings_reserve(Comings&, Kind, uint32_t count, std::span<const uint32_t> meshes);      // when the scene is loaded; for whoever keeps his own list, as grass does
```

Handles of a slot and a turn: `free-lamps` want to use the same form for lamps.

## 5. The probe

A run of N crates (1,404 triangles, one mesh) reserved at the end of what rests, 80 m above the street, so that hardly a ray meets them. All of them come in one frame and go in the next, over and over: rows, entries and a build in **every** frame. So the medians are the price of a frame in which something changes.

Median of two rounds, in ms; "moving" is the pass that places what moves and refits or builds the top level.

| | nothing changes: frame, moving | 1 object in every frame | 100 | 10,000 |
|---|---|---|---|---|
| lane | 5.51, 0.13 | 5.59, 0.24 | 5.63, 0.24 | 6.17, 0.49 |
| town | 6.01, 0.14 | 6.29, 0.37 | 6.31, 0.37 | 6.70, 0.60 |
| world | 6.21, 0.36 | 7.09, 1.21 | 7.08, 1.21 | 7.61, 1.47 |

(The first column has the run in it, with nothing in it; the other columns are compared with that.) Of what 10,000 cost, 0.27 ms are the copy of their rows, 0.8 MB. The processor needs 0.2 ms to write them.

**What follows:** the number of things does not matter, the number of *frames in which something changes* does. At ten changes a second twenty frames of sixty carry 0.9 ms more in the world. A game that says *now* in every frame pays it always, and that is still a frame of 7.1 ms.

## 6. Partitioned top levels: measured, and not used

`VK_NV_partitioned_acceleration_structure` (NVIDIA alone) builds only those parts of the top level anew in which something has changed. The world's 235,890 entries in squares of 32, 64 and 128 m, what moves in the global partition, one structure built in place; tracing by the same shaders, only the descriptor is another kind. Under validation nothing is reported, and the pictures are the same (lane: bit for bit; town: one pixel by 1 of 255). [M] Median frame in ms, mean of two rounds:

| | today | 32 m | 64 m | 128 m |
|---|---|---|---|---|
| town, nothing changes | 5.92 | 6.15 | 6.24 | 6.14 |
| town, 1 object in every frame | 6.30 | | 6.28 | |
| world with wind, nothing changes | **6.25** | 7.14 | 7.23 | **7.24** |
| world without wind, nothing changes | 5.52 | 5.83 | 5.68 | 5.67 |
| world without wind, 1 object in every frame | 6.49 | | **5.84** | |
| world without wind, 10,000 in every frame | 7.01 | | 6.40 | |

- **It gains only where something changes and no wind blows**: 0.65 ms in such a frame. At ten changes a second that is 0.2 ms on average, and the frames in between lose as much.
- **Wind makes it pointless.** 100,000 entries lean in every frame. A refit does that in place for 0.36 ms; here every square with something leaning in it is built anew, 1.2 ms.
- **Tracing is slower**: paths 1.24 -> 1.27 to 1.29 ms in the world, view rays 0.53 -> 0.55 to 0.57. That is 2 to 4 and 4 to 8 %; our limit was 2.
- It would take 59 to 85 MiB, and be a second way that only NVIDIA's cards know. One of its ways to update loses the device on computers with two graphics chips (NVIDIA's `vk_forest_ray_tracing`); the probe did not use that one.

Ask again when hardly anything leans far away, or with several hundred thousand objects at rest. The squares were not filled evenly (5 to 42 objects on average, NVIDIA advises about 1000), so a better cut may gain a little; the wind would still decide. The probe: `docs/superpowers/research/partitions-probe.patch`, on top of `stream` a045456.

## 7. In which order

| | What one gets | Hours [G] |
|---|---|---|
| **1. Objects of meshes that are there** | `Comings` with runs, collected changes, handles; the test scene `yard` where crates come and go; `grows` can move in | 6 |
| **2. Meshes that arrive** | a file is loaded while one plays, by threads, its structure built beside the picture; memory taken once | 5 |
| **3. Lamps and panes of what arrives** | tables from a thread; marks for free lamps | 4, with `free-lamps` |

Steps 4 to 6 of the large design (the world in squares) then only decide *what* comes and goes.

**Tests:** plain functions for runs, handles and collecting (played by chance: no number given out twice, none too early, never more builds than allowed). On the card: a scene in which things came and went ends with the same bits as one in which they were from the start. `--late` for memory that two frames share.

## 8. Unsure, and not checked

- Whether popping in is seen. For grass that changes its fineness `ground` measured it with the camera at rest (`seen`, 1 is just visible): at 30 and 66 m 2.2 on foot and 3.7 by car, where the noise alone is 1.2, the worst strip of the picture 5.8 and 7.4; at 5 and 12 m 16.7, and anybody sees that. It says nothing about a thing that appears where nothing was.
- The laptop: frames there take 1.6 times as long; its builds are not measured.
- Partitions on the laptop's card. Ada may trace them better; the wind stays the same.
- Building on a second queue was measured for bottom levels (large design, part 5), not for the top level. If the price in part 5 hurts, that is the next thing to try: build the new top level beside the picture, and swap it one frame later.
- What comes in small scenes without anything that moves: they have only one top level today (`SceneAccel::tlas`), so a run needs the pair.

## 9. What was built differently (step 1)

- **Meshes are numbers of `ModelData::meshes`**, not handles: none arrive yet.
- **All meshes of a run have the same number of parts**, since a place has as many rows as its mesh has parts. Another number of parts needs another run.
- **A place rests for three frames** after it was emptied, counted from the change and not from the request.
- **The mark for things with a lamp of their own** is not there: all 32 bits of an object's flags are taken, and nobody reads it yet. It comes with free lamps.
- Things that rest in a scene where nothing else moves get the pair of top levels, and pay a refit in every frame.
- **Empty places are parked, not empty** (later the same day): they keep a structure and have mask 0. A refit may change everything about an entry except whether it takes part, so nothing has to be built when things come and go. That took the 0.9 ms of part 1 out of the frame for single things. For masses the tree goes bad (book, "Strangers"), so with more than 32 things from afar it is built as before. A tree built by the second queue was tried and left (`docs/superpowers/research/spare-top-level-probe.patch`): 9.80 ms instead of 10.21 at the 99th percentile, 8.45 without the plants.
