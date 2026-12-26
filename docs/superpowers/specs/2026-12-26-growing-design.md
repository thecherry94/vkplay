# What grows follows whoever walks. Design

2026-12-26, stage 1: numbers, a probe and a plan, no engine code that stays. It is step 4 of [Large worlds](2026-12-26-large-worlds-design.md) for everything that grows on the ground, and simpler than that step, since plants need no file of their own. Nothing here is decided yet.

Where a number comes from: **[P]** the probe (RTX 3080, 1920x1080, `quality=3`, by day, wind); **[A]** counted in our files or with the land's own rules, no card; **[W]** measured for "Large worlds"; **[C]** calculated from the others; **[G]** a guess. The probe is a throwaway: `../research/growing-probe.patch`.

## In short

1. **It works, and it is worth it.** Where one walks, runs or drives through a green sheet today, there is a meadow with flowers in the probe. It costs what our meadow costs beside its track: 7.4 ms a frame instead of 4.8 for the empty sheet.
2. **How far the fine squares reach costs the card nothing**: 1.9 ms of paths with 20 m as with 75. So they may reach 45 m.
3. **The change before one's eyes was the risk, and it lies elsewhere than we thought.** At 30 and 66 m hardly anybody will see it. At 5 and 12 m, where today's three finest kinds meet, everybody would. One kind instead of three cures that, for 0.2 ms at most.
4. **From above it is not good yet.** From a hill, a roof or in flight, squares of 4 and 8 m are up to twice as bright as those of one. That is so beside our ways already; once it travels with whoever looks, it will be noticed. The cause is found, and a first try took most of it away: the sheet below has to be as dark as the meadow that grows on it.
5. **Half of the top level belongs to this design**: 129,000 of 251,000 entries, not 200,000 of 337,000 objects. 109,000 of them go, and 98 MiB. What remains is mostly trees.
6. **No thread, no waiting.** What stands around a place is worked out in 2 ms; after a jump the first picture is whole.

I propose to build it in the order of part 7.

## 1. What there is, and what one place needs

Entries in the top level of the larger world today [A]. (The log counts 337,156 objects, since a tree has a wood and a crown; here each placed thing counts once.)

| what grows low: meadow, corn, lawn, clumps | tiny things on the track: stones, clods, straw | trees, bushes, woods | farms, gardens | the town |
|---|---|---|---|---|
| **107,343** | **21,431** | 93,831 | 6694 | 21,549 |

An entry takes 850 bytes in the two top levels and 100 more in the table of objects [P].

What one place needs [A], with squares of 1, 4 and 8 m that reach so many metres:

| | 30 / 66 / 300 | 45 / 90 / 300 | 60 / 120 / 400 | today, within 200 m |
|---|---|---|---|---|
| open meadow | 8226 | 12,226 | 21,980 | 4243 |
| our meadow, on the track | 6523 | 10,384 | 17,401 | 32,323 |
| where three fields meet | 9705 | **13,720** | 23,376 | 27,424 |

Small things come on top, at most 4500 within 60 m. **So 45 / 90 / 300, and 20,000 places reserved.** The top level falls to 142,000 entries [C], and every field is fine.

While one moves [A]: every half metre on foot some 60 squares come, 132 at most, and as many go. By car, at 108 km/h, 370 every three metres, ten times a second; in a flight at 360 km/h 1250 [C].

## 2. The probe

An open field far from all ways, with every fineness of every square in it; the wind's pass shows one of them at each place, by its distance to the camera.
**Films, today above, the probe below:** `out/ground/grow_walk.mp4`, `grow_run.mp4`, `grow_car.mp4` (1.4, 5 and 30 m a second); a picture: `out/ground/v/grow.png`.

**Does one see squares change?** The strictest test: the camera rests, no wind blows, and only the rings travel on. Whatever changes in such a film is a change of squares. The number is `seen` (`tools/films/eye.py`): 1 is just visible, and Philipp's own limit lies between 11.5 and 15.8, but for whole pictures. Here it is given for the field, and for the strip of it that is worst.

| what travels | field | worst strip |
|---|---|---|
| nothing: this is noise | 1.2 | 1.3 |
| **today's kinds**, 5 / 12 / 30 / 66 m, walking | **16.7** | **26.9** |
| one kind of 1 m squares, 30 / 66 m, walking | 2.2 | 5.8 |
| the same, running | 3.2 | 8.5 |
| 30 / 66 m, by car | 3.7 | 7.4 |
| **45 / 90 m, running** | **1.8** | **4.0** |

When one really walks, all of the picture moves and hides more. So: a hard change, no fading, one kind of square of 1 m.

**What it costs**, ms, two rounds each, the camera at rest:

| | frame | paths | G-buffer |
|---|---|---|---|
| today, the green sheet (one round) | 4.76 | 0.60 | 0.19 |
| today's kinds, 1 m squares up to 20 / 30 / 45 / 75 m | 7.32 / 7.31 / 7.34 / 7.33 | 1.90 / 1.89 / 1.88 / 1.88 | 0.86 / 0.87 / 0.87 / 0.86 |
| only the finest kind, up to 30 m (today's kinds in that run: 7.44) | 7.61 | 2.04 | 0.96 |
| only the second kind (the same run) | 7.38 | 1.89 | 0.88 |

Only the second kind would also save 880,000 triangles that the wind bends, some 110 MiB, and only the finest 380,000, some 50 [C]. A film at one's feet decides.

**From above** (`out/ground/v/grow_above.png`; left as it is, right with the darker sheet) the field is a patchwork. Squares of 4 and 8 m have 30 and 7.5 % of the blades, one sees the ground between them, and the ground is the bright sheet. With earth below them instead it was no better, only brown. So I painted the sheet as dark as a fine meadow looks from above, 0.4 of what it is today. How much brighter than squares of 1 m, in green, seen from 60 m up, 20 degrees downwards:

| | squares of 4 m | of 8 m |
|---|---|---|
| today's sheet | 1.2 to 1.3 | 1.8 to 2.1 |
| the sheet at 0.4 | 1.0 to 1.15 | 1.1 to 1.3 |

It also hides where the squares end at 300 m, for whoever flies. **But it makes the whole valley darker, and that is for Philipp's eye, or yours**: the other way is to make the fine meadow brighter. One of the two is wrong today, and I do not know which.

**Wheat** gets a quarter brighter from 1 m to 4 m squares, a pale band that walks along and is seen on foot as well; those of 8 m are almost white from above. A first try at one number in `crops.cpp` brought the 25 % down to 17.

## 3. The idea

**The file says what grows where, not each square.** A map with one byte per square metre: a number in a short list of kinds (six meadows, lawn, five crops, each with the direction of its rows). Coarser beside it: how tall it is, and which way rain has laid it. Three by three kilometres are 9 MB, 4.7 in memory, since half of its pieces of 32 m hold one kind only [A]. Heights are not in it: they come from the triangles of the ground that is drawn, so feet always stand on it.

**The engine decides, by distance alone**, from squares of 8 m down to the size that the distance asks for, as `fill` in `places.cpp` does today: none overlaps, none is missing, and one that hangs over a road is divided. Which mesh a square has and how it is turned follows from the number of its place. So whoever comes back finds the same blade.

**Small things are lists**, sixteen bytes each, by the same pieces of 32 m, and there within 60 m.

**What one sees and what rays meet is the same.** Every place is there once, in one top level. Shadows, mirrors and what lies behind one follow by themselves, since only distance counts and never where one looks.

## 4. A step, and what a frame may cost

Squares are chosen for a point that follows the camera in steps of half a metre, or of what one covers in a tenth of a second, if that is more. In between nothing changes.

| | cost |
|---|---|
| choosing: 2 ms for everything [A], spread over the frames before the next step | 0.2 ms of the processor in a frame [G] |
| sending 64 bytes for each new square; a compute pass writes the tables. After a jump 1 MB | below 0.05 ms [G] |
| **a new top level**: a place that was empty can only be filled when it is built, not when it is refitted, and there are two. Built and refitted: 1.1 and 0.20 ms with 198,000 entries, 1.4 and 0.36 with 251,000 [P]; with 142,000 about 0.8 and 0.15 [C] | **+0.65 ms in two frames after each other**, 3 times a second when one walks, 10 times when one runs or drives |

Building it beside the frame, by the second queue, would take that to 0.1 ms [W], but one frame would have to wait for another. Only if somebody sees the step. More worth it: one place in the engine that collects who wants to change something, so that grass, the squares of a large world and doors share one build. `worlds` is designing that; what I need of it is one run of 20,000 numbers among the things that sway.

## 5. Where it lives

- `src/base/growth_map.*`: the file, every number in it checked.
- `src/base/growth.*`: plain functions, tested without a card. *Map and point in, sorted squares out; what comes and what goes; which number is free; a square's matrix from the ground below it.*
- `src/base/shaders/grow.slang`: writes new squares into the tables, from a pattern of their mesh.
- **Wind**: nothing new; a new square gets its row in `sway.*` and no movement in its first frame. **On foot**: all of it is `soft`. **`renderer=1`**: the same function of the camera's place, without steps. **Textures by distance**: those of plants stay whole. **Scenes without a map** keep every bit.

## 6. What it does to the rest

- **`make_land`** writes the map and the lists. `meadow`, `crops`, lawns and clumps lose their loops, `from_ways` its meaning for plants, the second and third road of the town their own grass: 200 to 250 lines [G]. Making the map took 17 s on all threads of a busy computer [A]; asking for whole pieces first has to bring that to 3.
- **`show land`, `show world`** get slower where they were empty, up to what our meadow costs, and no slower there.
- **The laptop**: 98 MiB less; the open field 12 ms instead of 7.6 [C, 1.6 times ours], and 16.7 are allowed.
- **Trees** stay as they are: 94,000 entries, 61,000 of them pieces of far woods. The same function could choose their fineness by the distance to the camera. But a tree changes against the sky: that needs a film of its own. With it the top level comes near the 50,000 that "Large worlds" asks for [G].

## 7. In which order

| | what one gets | how one knows that it is right |
|---|---|---|
| 1 | **colours**: all sizes of a kind, and the sheet beyond them, equally bright from above and from the side. Useful at once, whatever comes after | pictures from 2, 15 and 60 m up, sun before and behind; the sizes within 10 % of each other |
| 2 | `make_land` writes map and lists beside today's objects; `growth_map.*`, `growth.*` | where grass stands today the map gives the same squares; nothing twice, nothing missing, never more than there are places; damaged files refused |
| 3 | the squares on the card, `--set grow=1`, off | films beside today, `--validate-shaders`, `--late`, the slowest frame on foot and by car |
| 4 | small things from lists; today's loops go; `show land` and `show world` with it | the same places as before; `check_walk` across the fields |
| 5 | the chapter; mistakes 910 to 939 | |

By the clock the outskirts took me three hours and the hamlet eight, a good part of it waiting for the card. This is six to seven [G]. After step 3 is a good place to stop and look.

## 8. What others do

Looked at once, half an hour. [R] read in the source, [T] read through a tool, so check before quoting.

- **NVIDIA's forest, 2026** [T]: tufts and debris "scattered around the viewpoint", by default within 200 m on a grid of 0.5 m, the same for the same seed; plants change their level hard, and Ray Reconstruction "crossfades between LODs over multiple frames" ([text](https://github.com/NVIDIA-RTX/Whitepapers/blob/main/blogs_demos/forest_blog/README.md), [reference](https://github.com/nvpro-samples/vk_forest_ray_tracing/blob/main/docs/REFERENCE.md)).
- **Unreal, PCG at runtime** [T]: a radius for each size of grid, larger grids further out; what was made goes at a multiple of that radius; a budget of time per frame ([manual](https://dev.epicgames.com/documentation/unreal-engine/using-pcg-generation-modes-in-unreal-engine)).
- ***Horizon Zero Dawn*, 2017** [R, our library]: painted maps, 1 m a texel for each layer of plants, 4 MB per square kilometre for all; "deterministic, locally stable"; 100,000 objects, 0.25 ms of the card.
- ***Assassin's Creed Shadows*, 2025** [R, [plants](../research/plants.md)]: rays do not see grass at all.

Ours is the same idea with one difference: our rays do see it, so the price is the top level and not the placing. Hence squares of 1 to 8 m: in tufts of half a metre a field would be 100,000 objects within 90 m [C]. Nothing was found on *Crimson Desert* or *The Witcher 4*.

## 9. Unsure, and not checked

- **The floor.** Away from the ways the ground wears the picture of the land from above, 40 cm a pixel, 6.5 m beyond the middle 1.6 km. In a tall meadow one does not see it (`out/ground/v/up_feet.png`); on stubble, a mown meadow or between young maize one will. There it needs its close picture near the camera, a mixture by distance in the shader of every surface. Not measured.
- **Beyond the three kilometres** the sheet begins again, some 18 minutes on foot from the hamlet. The map can grow: ten times the area is 45 MB.
- **Mown fields, hay and maize** were not in the probe, nor steep ground: a square of 8 m is flat, and where the ground bends, its edges float or sink.
- **The probe never built a top level because of a step**, and holds every mesh of the meadow twice, which costs it 0.2 to 0.3 ms. The cost of a step is put together from single measurements.
- Films of two seconds, one field, one hour of the day. No night, no rain, not on the laptop, and nobody but me has looked at them.

## 10. What was built, and what became different

Built the same day, on the branch `grows`; the chapter is "What grows follows whoever walks".

- **No shader of its own.** `grow.slang` was not needed: `comings.*` writes the rows, 64 bytes and more for each new square, and shares its build of the top level with everybody else who changes something.
- **A thread after all.** Choosing takes 5 to 7 ms of a core and up to 16 on a busy computer, not 2. So it is done beside the frames, and what it finds is always handed in 0.04 seconds later.
- **No squares of 1 m where an edge is further away than halfway between 45 and 90 m.** Otherwise one place needed up to 27,000 of them. Now 18,152 are the most, small things included.
- **Whoever flies** has no fine squares below them: distance counts height as well, from 16 m above the ground on, in steps of 8.
- **Hay lies in rows by the map**, as wheel marks do in wheat, and not from a list.
- **The colours** were measured and not chosen by eye (chapter "Open land").
- `growth_ground` finds the height below a square in a grid of the ground's own triangles, which is made when the scene is loaded, in 0.12 seconds.

**Trees by their distance to the camera** (94,000 entries of the top level) are not built. A film would have to show, before anybody does: somebody walks towards a lime, an oak and a birch, from 500 metres to 10, by day, with the sky behind the crowns, once with today's crowns and once with those that change at 18, 130 and 480 metres from the *camera*. Then the strictest test for them: the camera rests, no wind blows, and only the change of a crown is in the film. A meadow hides its change among a hundred thousand blades of the same colour; a crown changes its outline against a bright sky, one tree at a time. If `seen` stays below 3 in the strip with the crowns, it can be built with the same lists. If not, a tree would have to change bough by bough.
