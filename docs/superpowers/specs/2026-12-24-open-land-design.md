# Open land: a meadow, trees, hills

2026-12-24, branch `open-land`. Sources and measurements: `../research/plants.md`. The generator is `tools/land/`; how to call it stands in its `main.cpp`.

**As built, 2026-12-25.** What follows below is the plan of stage 1. Decisions since then, and where they differ:

- **No scene in Git, and no lists that are melted.** `make_land fresh <folder>` writes 310 MB in half a minute, where and when it is wanted. Places are lists (`EXT_mesh_gpu_instancing`); trees and squares are stored as triangles.
- **The scene grew**: five kinds of trees, woods with edges and clearings, fields with rows and hedges, a hamlet, a road, brooks, seven kinds of meadow in patches. 6.0 million triangles stored, 2017 placed, 125,000 objects, 1.1 GB on the card without wind and 1.35 with it.
- **Wind** as planned in two layers, but both on the card: 33,000 objects lean by a compute pass that writes into the list of the top level; 58 meshes with 3.0 million triangles are bent, half of them in each frame. Gusts are fronts, not noise.
- **Leaves**: one side is chosen by chance; the G-buffer keeps the number of the material. **Air**: a closed form with the numbers of `air.*`, not looked up in the sky.
- **Mistakes** are 530 to 543, not 520 to 536: 530-535 wind, 536-539 leaves, 540, 541 and 543 air, 542 shadows of clouds.
- **Shadows of clouds** travel over the land after all (`cloud_shadows=1`, 0.1 ms).
- **At one's feet** (2026-12-25, after `../research/2026-12-25-fresh-eyes.md`): the track, the ground under the grass, fields beside the ways, stalks and twigs for the leaves, bark. Leaves turn on their stalks, trees lag behind the gust. 6.4 million triangles, 185,000 objects,
  1.5 GB on the card. Mistakes 700 to 703. What belongs at one's feet is in `../research/plants.md`, "At one's feet".
- The book has it all: "Light through leaves", "Wind over land", "Open land", "Air before the hills".

## What one should see

A field track goes through a hay meadow in June to a lime tree and on to where the land falls away. Behind the valley fields, woods, hills, haze, clouds. One walks through the grass, looks up into the
crown against the sun, stands at the edge and looks far. A gust runs over the meadow and arrives at the tree. At first glance, and in a film, a photograph.

## What is made how

| Part | How | Why |
|---|---|---|
| Hills | 12.6 × 12.6 km, 420 × 420 cells, lifted and cut by its own water for 26 million years (stream power law), 7 s | noise has hollows that lead nowhere, and one sees it |
| Ground | one grid without seams, half a metre fine beside the track, each line 9 % further from the last one away from it; our own small hollows and ruts | no holes, 0.2 million triangles for all of it |
| Meadow | squares, laid on the slope by a matrix that shears: plants stay upright. 1000 blades, 115 stalks with heads and up to 60 flowers on a square metre; 11 kinds or so, four ways round | **measured**: the fewer different triangles, the faster |
| further away | from 26 m squares of 4 m with a third of the blades, from 62 m of 8 m with a thirteenth, each blade as much wider; from 230 m a picture of the fields | a blade is far below a pixel |
| Trees | wood grows towards marks in clouds (space colonisation), 91,000 leaves of six triangles; three kinds more in stage 2 (birch, oak or beech, spruce) | **measured**: pictures with holes cost 35 to 40 % more |
| further away | 35 %, 6 %, 1 % and 0.35 % of the leaves, each larger so that the area stays; woods in pieces of 48 m, some forty trees in one mesh | the same shape from all sides, no holes |
| Stones, bark, track, soil | calculated, like the pictures of our other scenes | |

How fine a thing is depends on its distance from the *track*, not from the camera. So nothing ever changes while one looks. Whoever flies elsewhere finds coarser grass there; if that is not good enough, the choice moves to
the renderer, which rebuilds its top level in each frame for the wind anyway.

## What changes in the renderer

1. **Leaves.** A material gets the share of its scattered light that goes through, and a tint for it: `KHR_materials_diffuse_transmission`. At a bounce chance decides between the two sides, so a path costs what it did; the sun
   counts on both sides at the visible surface. In all three renderers, in the CPU reference first. Exact answers to test against: a leaf in uniform light returns R + T; one lit from behind shows T cos / π.
2. **Surfaces without a skin.** Land seen from afar must not mirror. At a flat angle Fresnel's law makes any smooth-skinned thing a mirror of the sky, and a kilometre of meadow turned grey, then black. It is made
   of a million upright things and has no skin. `KHR_materials_specular` with factor 0 says so.
3. **Air in front of things.** The sky knows air, the land does not: far hills are as green as near ones, and that gives the picture away before anything else. Light of a surface times what the air lets through, plus the
   light of the air, from the tables of `air.*`. For all scenes with `time_of_day`; the town gains as well.
4. **Wind**, in two layers, both calculated from place and time alone, so that motion vectors come for nothing:
   - each *stored* near kind (11 squares, one to three trees) is bent in a compute pass and refitted, once per frame, and all its places share it. Today what bends has one place, in the world; that has to change;
   - each near *square* leans with the gust that passes over it: one matrix, a shear. Far things stand still.
5. **Lists instead of triangles in the file.** `EXT_mesh_gpu_instancing`, once for places (47,000 objects are 7 MB of text today) and once, with a mark in `extras`, for *melt this into one mesh when you load it*: a tree is its wood
   and 8000 shoots, a square of meadow 500 tufts. The 214 MB of today are 200 MB of leaves
   and blades; an estimated 20 are left (wood of four kinds 8, ground 4, lists 3, pictures 5 once their relief is no longer PNG).
6. **Calm guides** for Ray Reconstruction, only if a film shows that it is needed.

## Budget (RTX 3080, 1920×1080, `quality=3`; the laptop takes 1.6 times as long)

| | now, measured | stage 2 |
|---|---|---|
| Ray Reconstruction with its guides | 2.7 ms | 2.7 |
| surfaces 0.85, paths and clouds 2.6 (they run side by side) less what overlaps, the rest 0.2 | 2.8 ms | 3.0 |
| light through leaves | in it, 0.15 | in it |
| one or two trees and the squares bent and refitted | - | 0.9 |
| the leaning squares, top level | - | 0.3 |
| air | in it, 0.05 | in it |
| **frame** | **5.0 to 5.5; on the walk 5.5, 95 of 100 under 5.9, none above 6.2** | **6.9**, limit 8; laptop 11 of 16.7 |
| card memory of the scene | 0.7 GB | 1.0 GB (what bends needs a second pose and structures for refits, four kinds of trees); 6 at most in all |
| opening, shaders cached | 2.3 s | under 2, since less is read |
| files | 225 MB, not committed | about 20 MB, limit 25 |

At `quality=1` the view along the track takes 8.7 ms. 1010 million triangles are placed, 4.4 million stored, in 47,000 objects. Light through leaves, land without a skin and the air were measured as trials that are not
committed: `water-glass` changes the same shaders.

## Left out, and why

- **Pictures of plants with holes, micromaps, impostors:** slower here, and one sees that they are flat.
- **Boughs as objects of their own:** their boxes overlap; paths 25 to 30 % slower and 0.9 ms for the top level.
- **Levels that change with the camera:** see above. **Grass that parts before one's feet, physics:** nobody walks there yet.
- **Shadows of clouds that travel over the land:** wanted, but the clouds are being changed on another branch. Proposed for afterwards.
- **Rain on this land:** its map looks at every placed triangle, a thousand million here. All materials say `sheltered`, so it stays dry. Later the map could be made from the ground alone.
- **Water in the valley:** once `water-glass` is merged.

## Tests planned (mistakes 520 to 549)

Reference scenes for leaves (nothing passes, everything passes, the tint forgotten, the sun only in front, both sides at full strength: 520 to 525); no skin, but Fresnel's edge stays (526); air: too much, not at all, wrong
direction (527 to 529); wind: the pose before is the pose now, neighbours in the same gust jump, feet slide (530 to 534); melting: a list one too short, a matrix read across (535, 536: found on the CPU). `check_land`: no gaps between squares,
nothing floats, the track is free, area of leaves the same at all levels, how close twins stand. The file again byte for byte. `scene_checks` works out every placed triangle today, which this scene does not
survive (29 GB); it needs a tree of trees first.

## What gives it away today

Looked at: five places and a walk of 20 seconds, no wind. In this order one notices:

1. **Nothing moves.** The film is a photograph through which one walks.
2. **The far woods** are one even fur over all hills: no clearings, no single dark spruces, no edge where fields begin; the haze of the trial has vertical stripes, left from the clouds it is read from.
3. **One kind of tree** in one shape. From 40 to 140 m its crown looks wiry: single leaves are thinner than a pixel, and there is too much sky between them.
4. **The valley is empty:** no hedge, brook, road, house, power line; nothing says how large it is.
5. **Fields** have straight colours without rows, and end in a line where the grass ends (230 m).
6. **Under one metre** stalks are flat ribbons, spikelets are single diamonds, foxtails brown sticks. Nobody walks with their eyes there, but a flight would show it.
7. **Straw glows orange** against the light, because one tint counts for green and dry alike.
8. The far end of the track is too dark. I have not looked for the cause.

The noise that an eye sees of a camera that stands still is 5.4 to 6.4 (`tools/films/eye.py`; a difference of 6.9 was not noticed by Philipp), most of it in the grass close by. In motion it was not measured: that needs distances, and the
tool for them works out every triangle.
