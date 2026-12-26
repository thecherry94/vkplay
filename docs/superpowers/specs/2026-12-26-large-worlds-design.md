# Large worlds: loading while somebody walks. Design

2026-12-26, stage 1: numbers and a plan, no engine code. What others do, with links: [2026-12-26-streaming](../research/2026-12-26-streaming.md). Nothing here is decided yet.

Where a number comes from: **[M]** measured for this paper on the RTX 3080 (driver 620.70.06, PCIe 3.0 with four lanes, a busy computer) by throwaway programs that are not committed; **[A]** arithmetic on our real files, no card; **[B]** our book or
handoff; **[Q]** quoted, link in the research note; **[C]** calculated from the others; **[G]** a guess.

## In short

1. **What fills the card is not what I expected.** In the land it is our own table of triangles, 610 of 1564 MiB, and half of that says nothing: it belongs to grass and leaves that the wind bends, and of those only one bit is read. In the town it is textures, 400 of 735 MiB. Of the 267 that belong to its houses one place needs 129 at most.
2. **So first make the world lighter, then load it in pieces.** A triangle at rest costs 180 to 205 bytes and can cost 83. That takes some hours, makes the land 40 % smaller, and lets twice as many triangles into the same memory.
3. **Then a tree of squares with one rule for near and far:** a square is shown simpler as long as nobody could see the difference, less than one pixel. 100 squares are enough for 4 x 4 km and 115 for 8 x 8. Memory then follows from the rule, about 1.4 GiB [G], and no longer from the size of the world. Every place is there exactly once, the coarsest never leaves, so no ray ever finds a hole.
4. **The card has time for it:** 100,000 triangles built beside a frame cost it 0.1 ms, and a car at 108 km/h needs a twentieth of that, if my guess of what a square holds is right.
5. **The risk is the look of far things, not the loading.** So a film decides before step 4 is built.

I propose to build steps 1 to 3 (17 hours of my time), and to decide about 4 to 6 (25 more) when they are measured.

## 1. What we have

**On the card, in MiB** [M], as `show` starts the scenes (1920x1080, `quality=3`):

| | lane | court | town with people | land |
|---|---|---|---|---|
| **table of triangles**, 96 bytes each | 43 | 48 | 121 | **610** |
| vertices and indices | 12 | 11 | 54 | 310 |
| structures of meshes; of it bent ones, with their working memory | 14; 4 | 13; 0 | 59; 24 | 384; 262 |
| top level (two, one per frame in flight) and objects | 0.4 | 0.2 | 8 | 169 |
| **textures** | 159 | 33 | **400** | 91 |
| lamps, their groups and regions | 7 | 7 | 92 | 0 |
| **the scene, all of these** | **235** | **112** | **735** | **1564** |
| bytes per stored triangle, without textures and lamps | 201 | 182 | 186 | 205 |
| the program at most, while loading | 1041 | 791 | 1524 | 2634 |
| milliseconds a frame | 5.9 | 6.1 | 6.2 | 7.2 |

The renderer itself, with an almost empty scene, takes 715 MiB: G-buffer, history, shaders and Ray Reconstruction; 391 with our own denoiser instead. The desktop and others held 1477. On the disk the lane has 27 MB, the town 29 more, the land 353, and the compressed textures of all scenes 762.

**Opening, in ms** [M], everything cached, a busy computer (quiet ones: [B], "Opening quickly"):

| | lane | court | town | land |
|---|---|---|---|---|
| the file, tangents, textures | 206 | 130 | 780, **4926** the first time from the hard disk | 808 |
| to the card, with the sky | 212 | 133 | 364 | 885 |
| structures | 39 | 17 | 61 | 153 |
| table of triangles | 52 | 43 | 116 | 432 |
| lamps and regions | 25 | 9 | 86 | 0 |
| rain map and drips, beside the others | 296 | 87 | 641 | 3 |

**Building structures** [M]:

| | |
|---|---|
| many meshes at once, quick to trace, per million triangles | 3.4 ms (land), 3.7 (court), 7.1 (town, 1122 small meshes); the compute queue is as fast |
| one mesh alone: 1000 / 21,000 / 77,000 / 200,000 / 1.3 million triangles | 0.25 / 0.39 / 0.64 / 0.97 / 4.5 ms |
| making compact | 0.14 ms per million; 70 bytes a triangle become 33 to 37 |
| top level (an object is a placed mesh: 185,000 in the land, 7900 in the town) of 5000 / 50,000 / 100,000 / 185,000 / 739,000 objects, built | 0.22 / 0.40 / 0.55 / 0.87 / 2.5 ms |
| the same, refitted | 0.03 / 0.07 / 0.12 / 0.19 / 0.69 ms; 33 MiB per 100,000 objects, each of the two |
| structures whose corners a shader can read (`VK_KHR_ray_tracing_position_fetch`) | **the same size, the same speed.** Reading corners there: 0.85 ms for a test of four rays a pixel in the land, from our table 0.89, by index and vertices 0.90; town 0.26, 0.25, 0.25; court 0.27, 0.29, 0.29 |
| rays in the land if only objects within 150 m were there | 0.66 ms instead of 0.82; in the town no difference |
| the driver offers | clusters (256 triangles), partitions, position fetch, GDeflate on the card; no structures built by the processor |
| taking memory from the driver: 1 / 64 / 256 MiB | 0.09 / 0.77 / 2.7 ms of the processor |
| copying to the card | 3.0 GB/s, by any queue |

**Beside a frame** [M]: a dispatch of rays as the frame, something else sent at the same moment.

| ms, middle and slowest of 60 | by a queue of its own | inside the frame |
|---|---|---|
| rays alone | 0.82, 0.90 | |
| 8 MiB sent | 0.92, 2.06 | 3.61, 4.16 |
| 32 MiB sent | 1.27, 2.84 | 12.35, 13.45 |
| 33,000 triangles built | 0.84, 1.07 | 1.28, 1.49 |
| 108,000 triangles built | 0.91, 1.14 | 1.47, 1.90 |
| 416,000 triangles built | 0.95, 1.12 | 2.46, 2.87 |

**From the disk** [M]: the project lies on a hard disk with 5400 turns a minute: 132 MB/s in one piece, 31 MB/s in scattered pieces of 1 MiB, 15 in pieces of 256 KiB; one jump takes 11 to 12 ms. So what
is needed together must lie together. Zstd (level 3) makes our compressed textures 1.9 times smaller, the land's geometry 1.9 times, the town's 4.4 times, and one core of this busy computer unpacks 0.9 to 1.3 GB/s.
An SSD was not measured (NVMe [Q]: 3 GB/s and more).

**How much is needed at one place** [A]: every texture only as fine as one pixel of 1920x1080 can show, in all directions, walls ignored.

| | textures there are | wanted at one place, middle / most | along the whole way |
|---|---|---|---|
| lane | 118.5 MiB | 80.7 / 91.8 | 114.3 |
| town | 266.5 | 79.8 / 129.1 | 192.6 |
| land | 90.7 | 63.4 / 76.7 | 76.8 |

So one place needs 60 to 130 MiB of textures, however large the world is.

## 2. What does not fit, and when

**Limits that our scenes are close to:** the table holds 8,388,608 triangles; the land alone has 79 % of that, land and town together 95. One thing more, and the whole scene loses the table, which is worth 30 % of the path time [B]. A million glowing triangles are allowed; a quarter of the town has 209,000. And without any message: spread over 4 x 4 km, a region
for choosing lamps would be 43 m wide instead of 6, and a square of the rain map 4 m [C].

**A game's world** [C], as an example: 4 x 4 km, three kinds of land like ours, four towns of four quarters (each with 0.63 million triangles of its own [A]), 2000 textures of 2048 x 2048 [G]:

| GiB on the card | today | with step 1 | and step 3 | and steps 4, 5 |
|---|---|---|---|---|
| triangles, 31 million stored; the table would have to allow more than today | 5.7 | 2.8 | 2.8 | 1.0 [G] |
| textures | 10.4 | 10.4 | 0.2 | 0.2 |
| objects and top level, 0.7 million | 0.6 | 0.6 | 0.6 | 0.05 |
| lamps, 3.3 million | not possible | not possible | not possible | 0.1 |
| **together** | **17** | **14** | **3.6** | **1.4** |

The laptop has 8 GB; the renderer and Windows take about 2 of them [G].

## 3. The idea

**A tree of squares.** The world is a square; cut into four, and each again, down to 32 m. The smallest hold everything as it is today. Every larger one has a **stand-in**: the same place, simpler, and the file says by how many centimetres it may be wrong. The largest
stand-ins cover the whole world and never leave the memory.

**One rule for near and far:** a square is shown by its four parts if its stand-in could be wrong by more than one pixel, otherwise by the stand-in. A pixel at 1080 lines and our 60 degrees is 0.107 % of the distance [C]:

| side of a square | its stand-in may be wrong by | and is good enough from |
|---|---|---|
| 32 m | - (everything is there) | 0 m |
| 64 m | 5 cm | 47 m |
| 128 m | 10 cm | 94 m |
| 256 m | 20 cm | 187 m |
| 512 m | 40 cm | 374 m |
| 1024 m | 80 cm | 748 m |

With this rule a world of 4 x 4 km needs **100 squares at a time (at most 115), one of 8 x 8 km 115 (133)** [A]. A world four times as large costs fifteen squares more.

**Every place is there exactly once.** Either the four parts or their stand-in stand in the top level, never both. So there is one top level and one ray as today, no masks, no second search, and what the picture shows is what rays meet: above a million placed triangles our first
surface already comes from a ray. The two great troubles of others, near and far that overlap (+44 % ray time [Q]) and rays that see another surface than the picture, cannot arise.

**What is a stand-in made of?** Not of one melted mesh, at first. The town stores 1.1 million triangles and shows 7.8 million, since its parts return [A]; who melts it has to store all of them. So the stand-ins of 64 and 128 m are the same places with *coarser meshes*: a mesh may name its coarser self in the file. Our trees and squares of meadow
have those already. From 256 m on everything is melted, made simpler and painted with pictures taken from the original. That small things are left out does not suffice: at 190 m the town would still have 97 % of its parts, while 73 % of its stored triangles are smaller than a pixel [A].

**A ray never meets nothing.** What has not been loaded yet is not missing. It is coarser for a moment.

## 4. What rays see of what is far

Rays go behind the camera, into mirrors and to the sun. Is the distance *from the camera* the right measure for them?

- **Mirrors.** Light from a thing by way of a flat mirror has come further than the straight way (two sides of a triangle are longer than the third). So the thing looks smaller in the mirror than it would look directly, and a stand-in that is good enough for the eye is good enough
  for the mirror. Only hollow mirrors enlarge; ours are vats and spoons.
- **Shadows of the sun.** Something at a distance *d* throws a shadow whose edge is as wide as the sun looks: 0.93 % of *d*. Its stand-in may be wrong by 0.107 % of *d*. The blur is almost nine times larger than the error [C].
- **Bounce light and lamps** see things from closer, but average over them. What counts is colour and power. So a stand-in must send out exactly as much light as what it stands for, and have its mean colour; the maker checks both.
- **Behind the camera** counts like in front of it: only the distance decides, never where one looks. So turning round loads nothing.

**From one to the other:** a hard change, in one frame, at an error under a pixel. Ray Reconstruction fades it by itself over some frames; NVIDIA's newest forest relies on that and does nothing else [Q]. A film decides whether that is enough for us, before anything is built on it (step 4).

## 5. Who decides, and what a frame may cost

**A plain function on the processor**, tested without a card: *place and speed of the camera, the tree, what is there, how much memory is left* go in, *a sorted list of what to fetch and what to drop* comes out. It looks two seconds ahead along the way. Of missing squares the one
comes first whose stand-in is wrong by the most pixels per byte to load. A square is dropped only when it is 1.3 times as far away as where it came in, so nobody can walk to and fro on a border. If memory gets short, the pixel in the rule grows: the world gets coarser, never slower,
and nothing is ever asked for that does not fit.

**The way of a square:** read and unpack (threads) → check every number in it, as today (`scene_data_problem`, `accel_*_problem`; threads) → send (copy queue) → build its structures (compute queue) → ask their size, make them compact → *in one frame its objects enter the list of the top
level, and those of its stand-in leave it* → two frames later the old memory is free.

| In each frame at most | It costs the frame | It is enough for |
|---|---|---|
| 4 MiB sent, by the copy queue | 8 MiB: +0.10 ms in the middle, but once +1.2 [M]; half of it to be on the safe side | 250 MB a second, 7 times what the car needs |
| 100,000 triangles built, by the compute queue | +0.09 ms, slowest +0.2 [M] | 6 million triangles a second |
| structures made compact | 0.01 ms [M] | all that were built |
| one new top level instead of a refit, when squares change | 50,000 objects: +0.33 ms; 185,000: +0.68 [M] | |
| the decision, lists of objects | 0.2 ms of the processor [G] | |

Together about 0.5 ms in a frame in which everything happens at once, below the 1 ms that is allowed. **The top level is the largest item, so the number of objects must stay below about 50,000** [G]; the land has 185,000 today.

**How fast is that enough?** [A] A walk brings 0.6 squares a second, a run 1.8, a car at 108 km/h 13, a flight at 360 km/h 44. With 20,000 triangles that only it has per square [G] (the fullest 64 m of the town have 222,000 [A], an empty meadow none) the car needs 0.26 million triangles a second, a twentieth of what may be built, and some 35 MB a second with its textures [G]. The flight needs three times that.

**Memory is taken once, at the start**: one large buffer each for triangles, structures, objects, lamps, rain, and heaps for textures by size. Places in them are given out by arithmetic (`VmaVirtualBlock` is in our allocator already). Nothing is allocated while somebody plays.
(Asking the driver takes 0.8 ms for 64 MiB [M].) The budget is what the card has, less the renderer, less a reserve: 6 GiB here, about 4.5 on the laptop [G]. Linux does not push anything out when the card is full [Q], so we must never ask for more.

## 6. How the rest copes

| | Today | In a large world |
|---|---|---|
| Parts that return (windows, trees, squares of meadow) | one mesh, many places | the same, loaded with the first square that names it, dropped with the last |
| Objects | one table, numbers fixed for ever | each square gets a run of numbers; free places have no structure, which Vulkan allows |
| Top level | refitted, built anew when something comes or goes | the same; see the budget |
| Wind | leaning in one pass over all places, shared meshes bent | the same lists, per square. Only the two finest sizes sway |
| People, cats, lamps that sway | follow from the clock alone | belong to the smallest square that holds their whole way. Whoever arrives late is right at once, since nobody needs their past |
| A train, a car | - | belong to the world, always there |
| Wet surfaces, dripping edges | one map of the whole scene, 1024 x 1024 | made beforehand per 32 m square, 128 x 128 (25 cm, as in the town), 128 KiB; the shader finds it through a small table. Stand-ins count as open to the sky |
| Lamps | one list; groups and regions over the whole scene, made in 0.1 to 0.3 s | each square brings its groups ready. The table *which groups are close to here* covers only a window of about 200 m around the camera, is made on a thread when squares have changed, and swapped as a whole. Choosing and weighing use the same table, so it stays right, whatever is in it. Far lamps are the glowing triangles of stand-ins |
| Fog, steam, fire | ask the lamps' regions; lists beside the model | the same; the lists come per square, the nearest eight steams as today |
| Panes | 16 chosen by the camera from all | from those of the finest squares |
| A pool | one per scene | the nearest one |
| Sky, air, clouds and their shadows | know no triangles | nothing changes |
| Somebody on foot | asks the card with rays | the same. He never falls through, for something is always there. Until the square under his feet is whole he gets no answers, and without answers he stands still already |
| Memory of the picture (Ray Reconstruction) | motion and depth | a changed square has not moved, and lies at most a pixel off |
| Numbers far from the middle | fine up to 4 km (`kFarthestCopy`) | enough for 8 x 8 km. Places are stored relative to their square, so a middle that travels can come later |

**Textures** keep their number and change their size: a new image, the coarse levels copied over on the card, the finer ones from the file, the entry in the table exchanged. There are two tables, one per frame in flight, so no entry changes while it is read. How fine follows from the
distance and from how densely the picture lies on the triangles, both known per square beforehand: no reading back from the card, and the same way gives the same pictures. (4A Games do it like that up to 1024 texels [Q]; my table in part 1 is this very rule.) No sparse images: binding pages stalls on NVIDIA [Q].

## 7. Files

- **Source stays glTF.** `make_town`, `make_land` and later an editor write what they write today, and a text file says what stands where: `place <file> x y z yaw`.
- **`make_world`** makes the world from it, beforehand: cuts it into squares, makes the stand-ins, and writes `world.index` (always in memory: box, error, bytes, names of parts; some 200 bytes a square) and `world.data`: everything as the card wants it, in pieces of 1 MiB,
  neighbours beside each other. Each piece carries the checksum of what it was made from, so after a change only what has changed is made anew. It can be thrown away at any time.
- **Nothing in it is believed.** The same checks as for models today run per square, on the thread that reads it, before the card sees an address. A damaged square is refused with a sentence, and its stand-in stays.
- Compression (zstd) has a field in the index and comes only when a disk turns out to be too slow.
- The world is never committed: `assets/made/world`, like the land.

## 8. Jumping

The function of part 5 takes more than one place. *Look at that place* loads it while one is still here; the jump itself is the cut that exists already (`--path cut:`, the history begins anew). Whoever jumps without a warning waits until the squares within 47 m are whole.
What that takes [C]: the parts of a land that is not there yet, some 500 MB, are 0.2 s to the card and 0.02 s of building; from an NVMe disk 0.2 s more, from this hard disk four. Inside the same land the parts are there already: some 200 MB of squares, 0.1 s and 1.5 s.

## 9. Small scenes stay as they are

A glTF file goes the way it goes today: one piece, all of it, no thread, no budget. The world is a second way *into the same tables*, and the shaders do not know which way was taken. For lane and court `same-frames.cmake` and `same_models.py` must show no difference, bit for bit, after every step; for town and land after every step but 1b, which rounds.

## 10. In which order

Each step is useful alone and could be the last one. Times are mine, tests, measuring and the chapter included, without waiting for the card; basis: "On foot" took about 8 hours, people 5.5, copies 5, opening 4 (git, 24 and 25 December).

| | What one gets | Measured gain or cost | Risk | Hours |
|---|---|---|---|---|
| **1. Lighter triangles** | **a)** What the wind or a skin bends gets no entry, but a bit in the object's number: the same picture, bit for bit. **b)** Things at rest get 48 bytes instead of 96: corners come out of the structure, coordinates have 16 bits as our vertices have already; their vertices and indices are no longer needed. Only in scenes above a million placed triangles, and on cards that can do it; all others keep their table | land 1564 -> **941 MiB** (a alone: 1259), town 735 -> 647 [A]. Twice as many triangles in the same table. Gate for b: paths at most 2 % slower | low; b changes pictures by rounding, and `--set view_rays=0` ends there | 1 + 4 |
| **2. A world out of several files, and the yardsticks** | `world.txt`: the town stands in the land, and one walks from the meadow into the street. Everything loaded, as today. The ways and tools of part 12 | about 1.8 GiB [C]; it is the truth for all that follows | low. Lamps at night are chosen badly until step 5 (regions of 43 m): judge it by day | 6 |
| **3. Textures by distance** | the first thing that loads while one walks, and the easiest: what is late is only blurred. Brings threads, copy queue, budgets and heaps | the town without its people 267 -> 129 MiB at most [A]; its people (134 more) were not calculated. Gate: slowest frame +1 ms, `seen` below 6.9 | low | 6 |
| **4. Stand-ins** | first a film of the town at 50 to 400 m, true and simplified, for a blind test (2 hours). Then the maker: coarser meshes by `meshoptimizer` (MIT), melted squares with pictures taken by rays; and the function that decides. All still in memory | objects in the top level 224,000 -> about 50,000 [G]: a new one takes 0.4 instead of 1.0 ms, 140 MiB less; rays in the land up to a fifth quicker. Fine grass wherever one walks, not only beside the track | **the largest: how it looks**, and how many triangles are left. Shops are rooms: painted flat they would give themselves away | 2 + 9 |
| **5. Squares come and go** | the world may be as large as one likes. Lamps, rain, people and panes come by square | about 1.4 GiB for any size [G]. Gate: the limits of part 12 | middle: memory that is freed too early. Checked on the processor | 12 |
| **6. Jumping and driving** | look at a place before one goes there; a camera that drives | under half a second from an SSD [C] | low | 2 |

After step 3 a world like the one in part 2 would need 3.6 GiB and fit whole into the RTX 3080, perhaps even into the laptop, but for its lamps. That is the point to stop and ask how large our game's world will really be.

## 11. What I would not build

| | Why not |
|---|---|
| **Clusters** (Nanite, Mega Geometry) | card and driver offer them [M], ray queries may use them [Q]. But NVIDIA's own talk traces a resting mesh 20 % faster as one structure, and its cluster renderer keeps whole, ready levels for most things [Q]. They pay when a *single* mesh is too large for one level, or when thousands deform. Then again |
| **Partitioned top level** | wins from some 100,000 objects on, and part 3 keeps us below that; one of its ways to update loses the device on computers with two graphics chips [Q], such as the laptop |
| **A second top level, masks, two rays** | nothing overlaps |
| **Sparse textures, requests from the card** | slow to bind; a distance says the same earlier |
| **Unpacking on the card, DirectStorage** | one old format in Vulkan, NVIDIA only, and it cost *Spider-Man 2* frames on Ada [Q] |
| **Networks instead of textures** | a beta, one shipped game; decoding while loading would save disk, not memory [Q] |
| **Structures from the disk** | fit one card with one driver; building is not what takes the time [M] |
| **Pictures of trees (impostors)** | measured for the land: slower than leaves, and one sees that they are flat [B] |
| **Fading between two levels** | only if the film of step 4 shows a jump |

## 12. A world to measure with

**The world:** 4 x 4 km. In the middle the land with its meadow, lime, woods and hamlet; around it five quarters of a town (more lamps are not allowed today) from `make_town` with three seeds, which it has to learn; roads between them. On the disk about 350 MB for the land, 9 MB per seed of the town, and the stand-ins, together under 600 MB [C];
nothing committed, made in a few minutes. All of it at once needs about 1.8 GiB after step 1 [C]. **That is the trick: the world must fit once, to know the truth.** Loading is then tested with a smaller *budget*, `--set world_memory=1024`: a world that is larger than its memory
proves the same, whether that is one gigabyte or ten. If the squares need less than that, the budget goes down until something has to leave.

**The ways**, by `--flight` and `--walk`, each repeatable: *walk*, from the lane over the square and out into the meadow, 2 minutes; *drive*, 108 km/h along the road through three quarters, 100 s; *flight*, 360 km/h above the roofs, the worst case; *turn*, on one spot; *jumps*, ten of them; *rest*, ten minutes, after which nothing may have been loaded.

| Yardstick | How | Limit |
|---|---|---|
| memory over time | sum of all pools, every frame, in the benchmark's file | never above the budget; the same after an hour as after a minute |
| slowest frame | card and processor, against the same way with everything loaded | +1 ms on the RTX 3080; under 16.7 ms on the laptop |
| too coarse, too long | per frame: how many pixels show a square that should be finer, times how long | walk and drive: 0; flight: under 1 % |
| what one notices | `films.py`, `seen`, against the film of the truth with the same random numbers | below 6.9, a difference nobody noticed [B] |
| the same twice | `--set world_waits=1`: each frame waits until everything wanted is there | the same files, bit for bit |

## 13. Tests

On the processor: the function that decides (nothing twice, nothing missing, budget kept, no to and fro on a border, a jump); places in the pools; a damaged file of every kind (as `same_models.py --damaged`); stand-ins: error, power and colour against the original. On the card: the picture with
everything loaded against today's; a square that comes and goes while rays run, with `--late` and `--validate-shaders`. Deliberate mistakes 770 to 799, free on all branches today. Those that would let the card read freed or foreign memory are caught on the processor and never run on the card:
a square freed one frame too early, an object that names a structure that has left.

## 14. Unsure, and not checked

- **The laptop.** Nothing was measured there: how fast its disk and its bus are, how much memory Windows leaves, whether Intel's card can read corners. Its frames take 1.6 times as long [B]; +1 ms here would be +1.6 there, and 13.1 of 16.7 ms in the land [C].
- **Copying beside a frame.** In the middle it costs little, but single frames took 1.2 ms longer with 8 MiB. My frame was one short dispatch; a real one is six times as long. The gate of step 3 asks this again.
- **Whether Ray Reconstruction hides a change of a pixel** in our picture. NVIDIA says so of its own.
- **Step 1b was built, measured and refused** (2026-12-26). In its simplest form: no table at all above a million placed triangles. It saved 306 MiB in the land and 99 in the town. Paths, RTX 3080, with the table and without: land 2.010 and 1.981 ms, walk with people 2.391 and 2.231, but the flight over the town 2.011 and 2.084 (+3.8 %, ten rounds, every one slower), and at
  `quality=1` 3.577 and 3.685 (+2.7 %). The limit was +3 %. By the clock it was more than the card's own time says: +0.16 and +0.22 ms a frame, unexplained; if that shows again with the table in place, it is something else. What stayed: a card without room does without the table (`compact_answer`), and ray cones no longer need it. The next one to want this memory should not
  repeat that trial, but try 48 bytes for an entry, or leave the table out of the land alone.
- **The entry of 48 bytes** was not tried. What was: corners come out of the structure as quickly as out of our table. The price of the path shader is what it remembers across rays, so step 1b is measured there first.
- **50,000 objects, 20,000 triangles per square, 1.0 GiB of triangles** are guesses, and the plan from step 4 on hangs on them. The land within 100 m has 28,000 parts of objects and 4.7 of its 6.7 million stored triangles today [A], but fine grass only beside the track. Step 4 begins with counting.
- **What a real game's world holds.** Ours is calculated, with few textures. With bought or photographed things textures come first, by far.
- **Writing straight into the card's memory** without a copy: all 10 GB can be reached here, but my measurement of its speed was wrong and is not used.
- The card slowed itself down for heat during the runs of the scenes: their times may be too long, their memory is right.
- No clusters were built, no other card was asked, and no NVMe disk was measured. Most pages of the research were read by helpers.
