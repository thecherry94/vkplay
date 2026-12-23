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
| No rain in houses, calmer wet ground, stones instead of beads (`rain-indoors`) | our own | **merged.** Swim no more than dry ground + 5 %: not reached in the street, reached in the shop |
| Faster paths on the RTX 3080 (`ray-speed`) | our own measurements | **merged.** No part switched on that costs time: reached; groups of 32 threads are a fifth faster where lamps are chosen |
| The light cache, step 1.1, on the processor only (`light-cache`) | our shelved branch; Cyberpunk 2077 (idea) | as in 1.1; the card comes after the merges |
| Better yardsticks, a and f of "Smaller still" (`yardsticks`) | castleCSF; Jung 2020 | they order what we know correctly, or go |

## 1. Repairs, small
| | What one will see | Part, note | Gate |
|---|---|---|---|
| 1.1 | **the shelved light cache comes back**: shorter paths, more speed | light, 3: divide by a number without the view, or do not divide at all, as Cyberpunk's cache does. On the CPU first, then its first run on a card | Sponza within 0.5 % instead of 1.4 %; at least 1 ms saved |
| 1.2 | water **drips from awnings and roofs**; streets **dry** after the rain | air, 5 (drying: Wicked Engine, MIT) | none for dripping; two numbers for the scene, no more |
| 1.3 | steam that does not flicker while one walks | air, 1 (a): light keeps its direction | error while walking under 8 % (12 today) |
| 1.4 | **light of moving lamps** on time, with our denoiser | light, 7 (Epic, idea) | under 8 frames behind (16 today) |
| 1.5 | **joints between bricks** stay dark, with our denoiser | light, 4 (idea of NRD; maths: BakingLab, MIT) | half of the lost contrast back; swim + 5 % at most |
| 1.6 | **round things in the sun lose their faceted shadow edge** | Hanika, *Ray Tracing Gems II*, ch. 4: the shadow ray starts on the rounded surface. The test "is the light above the triangle" must go as well, or nothing changes; both path tracers get it | step at the edge of the test ball below 0.02 of its brightness (0.08 today, calculated); flat things stay the same to the bit |
| 1.7 | **light shines through umbrellas and cloth** | *Alan Wake 2* (idea), for thin sheets only: a share per material in the glTF file (`extras`, like porosity), no thickness | the undersides of the hung umbrellas about a third brighter, in the cloth's colour; all renderers agree with the CPU reference; other materials the same to the bit |

1.1 goes first: every finished path tracer whose makers have told how it works follows one or two bounces and reads the rest from such a cache (007 First Light: 24.2 to
8.3 ms on their card). Cyberpunk 2077's is built like ours: 4 % of the paths fill it, two surfaces longer than the others, and end in it. Two refinements after that: a cell that also holds
the start of the ray is not read (007), and a path ends when the noise it has gathered asks for it, not always at the same surface (Dittebrandt 2025, ch. 7).

For 1.4 the way of *Alan Wake 2* was looked at (Aho 2024: repeat a ninth of last frame's samples and see how much they changed): not better for a lamp that glides, since a change of
1 % per frame would still lag 23 frames (calculated). To be tried beside ours: multiply the past by what the lamp gives here now, over what it gave a frame ago, without shadows; no rays needed.
1.6 and 1.7 wait until glass, shadows and ray speed are merged: they touch every place that asks for light.

1.4 and 1.5 both change `denoise.slang`, as the shadows do: one after the other, and after the shadows are merged.

### Smaller still: a few lines each, from the library
Each is one number or one line behind a switch, with a measurement. Sources: the catalogue in [library.md](../research/library.md).
| | What | Why | Gate |
|---|---|---|---|
| a | `swim` judged over 60 frames, each speed weighted by what the eye sees (castleCSF) | today it compares neighbouring frames of short clips: patches that crawl slowly are hardly counted, and those the eye sees best. **Before the next change to the denoiser**, since every gate above uses it | the order of our known settings, old against new measure, beside each other |
| b | running means rounded up or down by chance instead of to the nearest step (Croci 2022) | a calm pixel that started 5 % off stays about 1 % off for ever (calculated) | that per cent gone in `denoiser_on_cpu`, no more noise |
| c | drops fall as fast as their size says: drizzle 2 m/s, heavy rain 8 (Stull 2017) | light rain is only thinner today, it does not look lighter | the look |
| d | fog dims the lamps on surfaces, and gives back the light that arrives through it (Sun 2005); both or neither | surfaces are lit as if the air were clear | the reference, once it has fog |
| e | the narrow glow of real droplets (Jendersie and d'Eon 2023) beside our 0.6 | halos round lamps; seen from the side real fog is far darker | the look; ours may stay right for haze |
| f | `compare` also looks at how all regions differ, not only the worst (Jung 2020) | an error that is small everywhere passes today | finds a deliberate error of 0.5 % that passes now; the reference against itself does not fail |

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
- **Leaves without holes for bounce rays**: each triangle shrunk by its mean opacity and taken as solid (Leblanc and Conte 2025: 60 % of the time). For the RTX 3080, where
  micromaps cost time. Dropped if the reference shows more than 1 % of light too much or too little.
- **Lamps in real units** (Lagarde and de Rousiers 2014; a measured street in Gran Turismo 7, 2025): one number says how many cd/m² our 1 is. First only a table of our lamps
  beside real ones; large flat signs look too bright by it. A chapter for the book either way, and the base for HDR output, for which our present curve does not serve.
- **Paths sorted by what comes next** (SER; *Alan Wake 2*: 5.9 to 3.3 ms on an RTX 4080). Our first try lost, but it was a whole ray tracing pipeline. Untried: the same ray queries in a ray
  generation shader, sorted by "path ends" first and material second. On the laptop, after 1.1; the RTX 3080 cannot do it. Dropped if it does not beat compute by 10 %.
- **Bent triangles out of the triangle table**: 96 bytes each, of which one mark is read. Part of "one table per mesh" (7.2), possible any time.
- **Glints** (light, 8): only after the flat stones, and only if wet ground is calm by then.

## Decided against, so that nobody looks again
Clusters (Nanite, Mega Geometry) before levels per object have been measured; reservoirs; a fog grid in front of the camera; NRD as a whole; tracing fewer pixels
and letting Ray Reconstruction fill in, at our picture size; strands of hair; neural textures. The reasons stand in the three notes.
