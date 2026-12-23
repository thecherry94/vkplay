# The best parts of others, in the order we build them
Date: 2026-12-23. Philipp's wish: "frankenstein together the best parts of each project and technique on the web. In a good way."

Three notes say what others do, how it fits our files and what speaks against it: [light](../research/best-parts-light.md),
[air and water](../research/best-parts-air-and-water.md), [worlds and characters](../research/best-parts-worlds-and-characters.md). This is the order made from
them, and the reason for it: first what repairs a fault one sees, cheapest trial first; then what several later things stand on; then new things. Numbers with "?"
are calculated, not measured. Each row stands alone: a branch, a switch, a test that fails without it, its passage in the book. **A row whose gate fails is taken
out again, and the note says why.** Code only from MIT, BSD, Apache and the like, with its origin; from all others the idea.

## 0. Being built (2026-12-23)
| What | Taken from | Gate |
|---|---|---|
| Shadows of moving things on time (`changed-light`) | our own trial; Zeng and others 2021 for following shadows | a third of the change missing after 15 frames, 0.25 ms |
| Mirror images without trails (`rr-mirrors`) | RTX Remix (MIT): the mask that makes Ray Reconstruction forget; Bevy Solari (MIT/Apache), RTXPT (idea): guides of what the mirror shows | a fifth left after 15 frames instead of a third |
| Glass within its budget (`glass`) | panes by arithmetic, our own | 0.4 ms on the laptop |
| No rain in houses, calmer wet ground, stones instead of beads (`rain-indoors`) | our own | swim no more than dry ground + 5 % |
| Faster paths on the RTX 3080 (`ray-speed`) | our own measurements | no part switched on that costs time |

## 1. Repairs, small
| | What one will see | Part, note | Gate |
|---|---|---|---|
| 1.1 | **the shelved light cache comes back**: shorter paths, more speed | light, 3: divide by a number without the view. On the CPU first, then its first run on a card | Sponza within 0.5 % instead of 1.4 %; at least 1 ms saved |
| 1.2 | water **drips from awnings and roofs**; streets **dry** after the rain | air, 5 (drying: Wicked Engine, MIT) | none for dripping; two numbers for the scene, no more |
| 1.3 | steam that does not flicker while one walks | air, 1 (a): light keeps its direction | error while walking under 8 % (12 today) |
| 1.4 | **light of moving lamps** on time, with our denoiser | light, 7 (Epic, idea) | under 8 frames behind (16 today) |
| 1.5 | **joints between bricks** stay dark, with our denoiser | light, 4 (idea of NRD; maths: BakingLab, MIT) | half of the lost contrast back; swim + 5 % at most |

1.4 and 1.5 both change `denoise.slang`, as the shadows do: one after the other, and after the shadows are merged.

## 2. One store of light in the air
Air, 1 (b) to (e): cells fixed to the world that know how much light there is and where it comes from. **Fog in mirrors** comes first, then the rain reads it, then
**particles** (air, 4): smoke, sparks, dust, in a ray structure of their own, so that the path shader does not carry them. Gates: 0.3 ms for the store, 0.05 ms for
an empty particle system. After it solid glass (behind the mirrors' guides) and moving puddles (air, 6: Remix, MIT) are small steps.

## 3. A large world (step 7)
Not by hiding what is hidden: the raster half is 2 to 4 % of our frame. Memory and rays come first. In the order of the note's table, 7.1 to 7.8: a dense test scene
that measures all others; **one triangle table per mesh**; levels of detail that raster and rays share (after Timberdoodle, Apache 2.0); textures on demand (after
Wicked Engine, MIT).

## 4. People (step 9, may start any time)
A **real head and body** for the walker (ICT-FaceKit and Rocketbox, both MIT), with a recorded walk; then skin with one ray under the surface; hair as cards.
Needs one thing first: a tool that turns the files into our glTF, since we have no morph targets.

## 5. The sky (step 8)
Time of day from small tables (Hillaire, MIT), then clouds painted into the sky picture (after Wicked Engine, MIT), so that they light the scene and stand in puddles.

## Trials, on the CPU, whenever there is time
- **ORCA** (light, 5): could halve the path time?, but neighbours would be wrong together, which is what we call swim. Dropped if swim grows by 10 %.
- **More paths where there is no past** (light, 6). Dropped below 25 % less error in the first 8 frames behind the walker.
- **Glints** (light, 8): only after the flat stones, and only if wet ground is calm by then.

## Decided against, so that nobody looks again
Clusters (Nanite, Mega Geometry) before levels per object have been measured; reservoirs; a fog grid in front of the camera; NRD as a whole; tracing fewer pixels
and letting Ray Reconstruction fill in, at our picture size; strands of hair; neural textures. The reasons stand in the three notes.
