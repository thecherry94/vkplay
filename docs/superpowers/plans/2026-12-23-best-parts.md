# The best parts of others, in the order we build them
Date: 2026-12-23. Philipp's wish: "frankenstein together the best parts of each project and technique on the web. In a good way."

Three notes say what others do, how it fits our files and what speaks against it: [light](../research/best-parts-light.md),
[air and water](../research/best-parts-air-and-water.md), [worlds and characters](../research/best-parts-worlds-and-characters.md). This is the order made from
them, and the reason for it: first what repairs a fault one sees, cheapest trial first; then what several later things stand on; then new things. Numbers with "?"
are calculated, not measured. Titles in quotation marks, like "Fire and sparks", are chapters of the book. Each row stands alone: a branch, a switch, a test that fails without it, its passage in the book. **A row whose gate fails is taken
out again, and the note says why.** Code only from MIT, BSD, Apache and the like, with its origin; from all others the idea.

**The first gate of every row, since the evening of 2026-12-23: a person must see it.** Philipp: "if you go beyond human perception it doesn't help us at all". Before anything is built against a fault,
a film of today's picture and one without the fault (the reference, or perfect light) are put side by side. If nobody can tell them apart at normal size and speed, the row is dropped. This does not touch rows
that save time without changing the picture; those go first. Rows that must pass it before anybody starts: 1.3, 1.4, 1.5, 1.6, all of "Calmer or truer" in 1b, and of our own faults the mirror images on curved
things and the filter's guess of the noise. Already seen by somebody, or wrong at a glance: light that crawls over walls, the pool that is a mosaic (to be looked at once more, in motion).

**NVIDIA's denoiser is the standard, ours rests** (Philipp, 2026-12-23). So these rest as well, with everything found out about them: 1.4 and 1.5; in 1b the soft edges of sun shadows, the filter's guess of the
noise, the arithmetic in `denoise.slang`, and calmer light as an end in itself; in 1c gathering before filtering, old rays traced again, neighbours by likeness. Rows about light itself stay if they
save time or show something with Ray Reconstruction. Every gate that says `swim` or `seen` now means: with `upscaler=3`.

## 0. Being built (2026-12-23)
| What | Taken from | Gate |
|---|---|---|
| Shadows of moving things on time (`changed-light`) | our own trial; Zeng and others 2021 for following shadows | **merged, off by default.** A third of the change missing after 15 frames: reached (19 to 31 %, before 44 to 113). 0.25 ms: missed (0.37). Swim + 5 %: reached with our upscaler, missed with Ray Reconstruction (+8 to 14 %) |
| Mirror images without trails (`rr-mirrors`) | RTX Remix (MIT): the mask that makes Ray Reconstruction forget; Bevy Solari (MIT/Apache), RTXPT (idea): guides of what the mirror shows | **merged.** A fifth left after 15 frames instead of a third: 7 % at 640x360, 12 % at 1920x1080 (before: 35 and 20.5). The mask forgets nothing; only the guides helped |
| Glass within its budget (`glass`) | panes by arithmetic, our own | **merged.** 0.24 ms in the lane on the RTX 3080, 0.32 in the shop (aim there 0.22); 0.4 ms on the laptop: about 0.43 expected, not measured |
| No rain in houses, calmer wet ground, stones instead of beads (`rain-indoors`) | our own | **merged.** Swim no more than dry ground + 5 %: not reached in the street, reached in the shop |
| Faster paths on the RTX 3080 (`ray-speed`) | our own measurements | **merged.** No part switched on that costs time: reached; groups of 32 threads are a fifth faster where lamps are chosen |
| The light cache, step 1.1, on the processor only (`light-cache`) | our shelved branch; Cyberpunk 2077 (idea) | **right now, and rests on its branch.** Sponza -0.02 % (0.12) instead of +1.43: no division, and filling paths that find no cell go on. But beside early roulette and three surfaces it saves only 14 % of the rays in Sponza, 20 in the court and 4 in the lane, and a lookup makes the shader remember more: no gain to be expected where we play, so no stage 2 |
| Better yardsticks, a and f of "Smaller still" (`yardsticks`) | castleCSF; Jung 2020 | **merged.** They order what we know correctly: `seen` all eight pairs, `swim` five. From now on the gates above mean `seen` where the camera moves |

## 1. Repairs, small
| | What one will see | Part, note | Gate |
|---|---|---|---|
| 1.1 | **the shelved light cache comes back**: shorter paths, more speed | light, 3: divide by a number without the view, or do not divide at all, as Cyberpunk's cache does. On the CPU first, then its first run on a card | Sponza within 0.5 % instead of 1.4 %; at least 1 ms saved |
| 1.2 | (**done**, with drops on panes; drying is left) water **drips from awnings and roofs**; streets **dry** after the rain | air, 5 (drying: Wicked Engine, MIT) | none for dripping; two numbers for the scene, no more |
| 1.3 | steam that does not flicker while one walks | air, 1 (a): light keeps its direction | error while walking under 8 % (12 today) |
| 1.4 | **light of moving lamps** on time, with our denoiser | light, 7 (Epic, idea) | under 8 frames behind (16 today) |
| 1.5 | **joints between bricks** stay dark, with our denoiser | light, 4 (idea of NRD; maths: BakingLab, MIT) | half of the lost contrast back; swim + 5 % at most |
| 1.6 | **round things in the sun lose their faceted shadow edge** | Hanika, *Ray Tracing Gems II*, ch. 4: the shadow ray starts on the rounded surface. The test "is the light above the triangle" must go as well, or nothing changes; both path tracers get it | step at the edge of the test ball below 0.02 of its brightness (0.08 today, calculated); flat things stay the same to the bit |
| 1.7 | **light shines through umbrellas and cloth** | *Alan Wake 2* (idea), for thin sheets only: a share per material in the glTF file (`extras`, like porosity), no thickness | the undersides of the hung umbrellas about a third brighter, in the cloth's colour; all renderers agree with the CPU reference; other materials the same to the bit |

1.1 was to go first (it now rests, see 0): every finished path tracer whose makers have told how it works follows one or two bounces and reads the rest from such a cache (007 First Light: 24.2 to
8.3 ms on their card). Cyberpunk 2077's is built like ours: 4 % of the paths fill it, two surfaces longer than the others, and end in it. Two refinements after that: a cell that also holds
the start of the ray is not read (007), and a path ends when the noise it has gathered asks for it, not always at the same surface (Dittebrandt 2025, ch. 7).

For 1.4 the way of *Alan Wake 2* was looked at (Aho 2024: repeat a ninth of last frame's samples and see how much they changed): not better for a lamp that glides, since a change of
1 % per frame would still lag 23 frames (calculated). To be tried beside ours: multiply the past by what the lamp gives here now, over what it gave a frame ago, without shadows; no rays needed.
1.6 and 1.7 wait until glass, shadows and ray speed are merged: they touch every place that asks for light.

1.4 and 1.5 both change `denoise.slang`, as the shadows do: one after the other, and after the shadows are merged.

## 1b. Found by reading (evening of 2026-12-23)
Philipp fetched *Ray Tracing Gems* (2019), Bitterli's and von Bülow's theses, Persson's talks and Epic's talk on open worlds. Their readers also looked into our code. "Checked" means that we
repeated the finding ourselves; gains with "?" are guesses. In each group the first row goes first. All of it waits until shadows, mirrors and glass are merged, since they touch the same shaders.

**First a measurement that orders the rest:** what would perfect light of the later surfaces still bring, counted as noise alone (`realtime_on_cpu --paths --noise`, judged by `eye.py`)? By a reader's
calculation bounced light makes 61 % of the error in the passage, lamps 1 to 2 %. If eight times the bounces take away less than a quarter of `seen`, work on noise stops here.

| Our own faults | Where | Gate |
|---|---|---|
| **Done** ("Normal maps and occlusion"; hardly to be seen behind Ray Reconstruction). The **pool in the dyer's court is a mosaic** of level plates about 3 cm wide: its normal map holds four values per channel. Checked | `tools/showcase_textures.cpp`, `water()`: store the slopes many times steeper and take that back with `normal_scale` | over 100 values per channel, the same mean slope; mirrored lines without steps; then new film truths of the court |
| **Soft edges of sun shadows**: the filter divides by the brightness of the mirrored light where it means a number of frames, left over from ee110f8. Checked | `denoise.slang`, `out_sun`: no division | a new case in `test_denoiser`: a shining floor as calm as a dull one |
| **Mirror images on curved things** stand at the wrong depth when seen at a slant (at 60 degrees up to twice as far or half as near; right only from straight ahead). Checked | `mirror_image.slang`, `motion_in_mirror`: one depth along the plane of view, one across; the book, "From noise to a picture" and "Looking through mirrors" | a cylinder in `test_denoiser` within 0.1 pixel; flat water the same to the bit |
| **The filter's guess of the noise** is about twice too high once the memory is full (a running mean over 32 frames is worth 63), and too low after the first pass. Checked, the first half | `denoise.slang`, the end of the pass over time and the a-trous passes | `seen` - 3 %, error not up |

| Speed | Where | Gate |
|---|---|---|
| **Done** (paths 19 % faster in the lane with panes, 24 % in the court, with the two rows below). **One lamp weighed against none**: later surfaces look at one candidate, and its weight cancels out. There the shader remembers most (748 bytes; 536 elsewhere). Checked by calculation | `lights.slang`, `choose_light`: a way of its own for one candidate. Before it, an hour for the ceiling: `cs_paths` with an unused shared array, and without lamps | the same picture to the bit; paths 3 % faster in court and lane |
| **Done.** **The visible surface kept during the whole path** (76 to 104 bytes), finished results in `cs_mirrors` (44 to 60) | `realtime_paths.slang` | need below 128 registers; 2 % |
| **Done** for the fog (0.06 ms); steam and rain have too few threads to gain. With it: one wait for all rays, uniform buffers, guide rays only from mirrors, 0.56 ms in all ("The rest of the frame"). **Groups of 32 threads** for the rays of the fog, light on rain and steam, compose | their entry points, chosen as in `fast_worth_it` | the same to the bit, 5 % per pass |
| Five exponents where two do; distance to a plane by four numbers; `slangc -O3` | `denoise.slang` | 3 % of the filter; 2 % |

| Calmer or truer | Where | Gate |
|---|---|---|
| **Shine made wider after a rough bounce** (not the cure for the specks on the tiles: a limit on light changed nothing there) instead of a limit on light (Gems, ch. 17): in a small model 24 times less scatter for 2 % of that light | `realtime_paths.slang`, `arriving_light`, after `rain_on_later`; never in the reference | flicker - 10 % in court or wet lane, `seen` up in none, mean light within 0.3 % |
| **DLSS and our TAA** get depth and motion of mirror images too, as Ray Reconstruction does | from the guides | walking past the puddle as calm as without an upscaler |
| Textures seen in water are read 3 to 4 levels too fine with Ray Reconstruction: a ray's cone must begin as wide as its pixel | `realtime_paths.slang`, one line | `realtime_gpu_converges_*` unchanged, `seen` and time not up |
| **Dropped** 2026-12-24: filmed in court and lane, nobody could tell the difference ("Normal maps and occlusion"). **Bumps in low sun are too bright** (a plane under a sun at 5 degrees: 42 %, with the factor 14 %; Gems, ch. 12) | with 1.6, in both path tracers | mean light against the sine of the sun's height, within 0.02 |
| The share of mirrored light by eq. 4 of Gems, ch. 32, instead of Karis' fit: 5 to 7 % off instead of 15 to 18 | `material_split.slang`, `lighting.slang` | mean tests unchanged |

What this adds to the rows above. **1.1**: neighbour cells are averaged only when reading, or an error creeps from cell to cell; judge the cache behind the filter, by two films with different seeds.
**1.5**: filter the light together with its direction (a sum of light x direction), then ask how the bump stands to it: 33.8 to 0.8 % error with one low lamp, in a small model. **1.6**: the G-buffer has
neither the rounded normal nor the corners of a triangle; first the lift, then our offset of the ray, which is as good as the book's. Bitterli confirms: no reservoirs for lamps in our scenes.
For the book: a chapter "What a line of shader code costs" (outline in the notes on Persson), and a script that counts what a shader remembers (`build/measure/live.py`, to go into `tools/`).

## 1c. From finished games of 2025 and 2026
Talks with everything that was said, all in the library. Best first; what is being tried is marked.

| | From | Where it goes, gate |
|---|---|---|
| **Bright lamps behind walls** win the choice for nothing and bring heavy noise: choose by a number that flattens, `x / (1 + 16 x)` (being tried) | Capcom, *Resident Evil Requiem*, p 99-117 | `choose_light`; noise by `seen` 5 % lower in one place, higher in none |
| **Bounced light from a store that needs no past** (ORCA): 24.3 to 7.0 ms on a PS5 Pro, a prototype | Codemasters, *F1 25*, p 87; EA's own slides are here | moves ORCA from the trials to **the first alternative if the light cache (1.1) fails its gate** |
| Slanted rain gets under an eave: a second depth map along the falling rain | Ubisoft, *Assassin's Creed Shadows*, p 124-125 | `rain_map.*`; only if a slant shows in the lane |
| **Water that runs**, with drops over edges and foam: 0.13 ms on an RTX 3080, with code | Tencent, 2023, p 28-58 | 1.2 (awnings that drip, gutters, puddles that fill), then step 8 |
| **One wind for smoke, plants and clothes** that flows round walls: 0.6 ms on a PS5 | Capcom, VORTEXEL, p 74-101 | section 2, with the particles |
| **Rays say what belongs into the ray structures**: a thing is a box until it is hit often enough | Ubisoft, *Anno 117*, p 92-102 | step 7, before any fixed distance |
| Fine haze scatters bluish; without it fog looks grey and sunsets pale | Polyphony, *Gran Turismo 7*, slides 85-109 | step 8, time of day |

From research and card makers, all of 2026:

| | From | Where it goes, gate |
|---|---|---|
| **Gather and enlarge first, then filter.** Averaging frames at render size averages the jitter away, and shadow edges get jagged. That is our order today | O'Neil (Arm), p 26-27 | our denoiser and TAA: a trial on the processor, edges of shadows against the reference; sharper at the same `seen` |
| **Old rays traced again every third frame**: where the light has changed, the past counts less at once | de Winther (Traverse), p 27-45 | 1.4, and late shadows with our own denoiser; before any mask |
| Pixels that race for a cell of the light cache: the card's order of work decides, and the light is wrong on one side. Shuffle the pixels | Nielsen (Unity), p 36-41 | 1.1, on the card; his whole cache takes 1.03 ms on an RTX 3080 Ti, diffuse light only |
| Neighbours chosen by likeness, not by chance | Junkins (NVIDIA), slides 55-79 | the repair of short histories, at fences and leaves; `seen` 5 % lower there |
| **How many groups of our shader fit on the card**, measured in plain Vulkan | Dolp (KIT), p 37-42 | `tools/measure`; it tells whether memory or something else limits the path pass |
| Plants for rays: three crossed triangles instead of a twig | van Antwerpen (NVIDIA), p 10-15 | step 7; micromaps cost time on the RTX 3080, so measured there first |

What they agree on, and we too: the cost of a path tracer is registers, what it remembers across a ray, and paths that part ways (*F1 25*, p 83); DLSS Ray Reconstruction takes about 4 ms there, too.

### Smaller still: a few lines each, from the library
Each is one number or one line behind a switch, with a measurement. Sources: the catalogue in [library.md](../research/library.md).
| | What | Why | Gate |
|---|---|---|---|
| a, **done** | `swim` judged over 60 frames, each speed weighted by what the eye sees (castleCSF) | today it compares neighbouring frames of short clips: patches that crawl slowly are hardly counted, and those the eye sees best. **Before the next change to the denoiser**, since every gate above uses it | the order of our known settings, old against new measure, beside each other |
| b | running means rounded up or down by chance instead of to the nearest step (Croci 2022) | a calm pixel that started 5 % off stays about 1 % off for ever (calculated) | that per cent gone in `denoiser_on_cpu`, no more noise |
| c | drops fall as fast as their size says: drizzle 2 m/s, heavy rain 8 (Stull 2017) | light rain is only thinner today, it does not look lighter | the look |
| d | fog dims the lamps on surfaces, and gives back the light that arrives through it (Sun 2005); both or neither | surfaces are lit as if the air were clear | the reference, once it has fog |
| e | the narrow glow of real droplets (Jendersie and d'Eon 2023) beside our 0.6 | halos round lamps; seen from the side real fog is far darker | the look; ours may stay right for haze |
| f, **done** | `compare` also looks at how all regions differ, not only the worst (Jung 2020) | an error that is small everywhere passes today | finds a deliberate error of 0.5 % that passes now; the reference against itself does not fail |

## 2. One store of light in the air
**Looked at again on 2026-12-24** in trial films: smoke, dust and fog in puddles were not noticed or looked worse, so nothing is built for them; fire and sparks are there without a store ("Fire and sparks"). What follows is the older plan.
Air, 1 (b) to (e): cells fixed to the world that know how much light there is and where it comes from. **Fog in mirrors** comes first, then the rain reads it, then
**particles** (air, 4): smoke, sparks, dust, in a ray structure of their own, so that the path shader does not carry them. Gates: 0.3 ms for the store, 0.05 ms for
an empty particle system. Solid glass and water that moves are **done** ("Water one looks into", "Glass that bends", 2026-12-24).

## 3. A large world (step 7)
**Begun on 2026-12-24** (book, "A town out of one street"): `copies=N`, triangles once per mesh, the G-buffer by view rays, panes by where one stands. 64 lanes: 10.16 -> 7.18 ms, one lane 6.68. What the plan below got wrong: hidden
things cost most (26 % of the frame at 64), and larger lamp regions hardly show. **Loading is done** (7.2: first picture of 64 lanes after 1.1 s instead of 7.0, of one after 0.6 instead of 1.4, the very first start 5.5 instead of 27). Next, in this order: lamp tables that grow with the copies
(71 MiB), a scene with *different* houses and far views (**done** on 2026-12-24, "A town of parts": `show town`, 219 houses, 7.5 million placed triangles, 5.8 to 6.2 ms at quality 3), then levels of detail and textures on demand. Measure on the laptop where drawing and rays cross (`kMostTrianglesDrawn`).

Not by hiding what is hidden: the raster half is 2 to 4 % of our frame. Memory and rays come first. In the order of the note's table, 7.1 to 7.8: a dense test scene
that measures all others; **one triangle table per mesh**; levels of detail that raster and rays share (after Timberdoodle, Apache 2.0); textures on demand (after
Wicked Engine, MIT).

After Epic's talk (2022) it begins with a scene that costs nothing: **the lane 1, 4, 16 and 64 times** (`--set copies=N`; N=1 the same to the bit). By calculation it loses the triangle table at 19 copies,
and at 64 the regions for choosing lamps have grown from 1.4 to 5.7 m, which means more grain and no warning: so **lamp regions that stay with the camera** belong to this step. Far houses as one mesh each,
for the eye *and* for rays, only if the view from the roof needs it: Epic keeps everything up to 150 m and only some 200 melted houses up to 1 km. Not: coarse things for rays under a fine picture, because our
shadow rays start on what is drawn.

## 4. People (step 9, may start any time)
A **real head and body** for the walker, with a recorded walk (**done** 2026-12-24 with Rocketbox), and a street full of them (**done** the same day, "A street full of people"); then what one sees from close up, in the order of [people-up-close](../research/people-up-close.md) (2026-12-25): faces that live, eyes that catch the light, two kinds of shine; light under
the skin only if a film from Blender shows that anybody sees it at 1.5 m; hair as cards, lit along the strand.
The tool that reads such files is there (`tools/person.*`). A face that moves needs neither morph targets nor more joints: the recordings hold blinks and glances on 28 joints, only not where somebody walks.

## 5. The sky (step 8)
**Merged on 2026-12-24** (book, part "The sky"), seen in `show.sh dusk`. Next there: shadows of clouds that travel over a town instead of one number for all of it.
Looked at and dropped on 2026-12-24, since nobody sees it in a film at normal size:
- *Edges of clouds that are stepped like texels* (outline 1.17, real ones 1.27 to 1.35). Beside films with a map 16 times as fine and a picture of the sky 4 times as fine they cannot be told apart, not even from high above the roofs at dawn and dusk (`eye.py`: 1.2 in `show.sh dusk`, 2.6 to 3.4 with half the picture full of sky). Enlarged one sees steps, but Ray Reconstruction smooths them and haze hides the far ones.
  If a scene ever needs it: the same number of texels as squares around the zenith, denser towards the horizon (`theta = 90 degrees * r^(1/2)` or `r^(2/3)`, Gran Turismo 7, slide 254), has half the texel size at the horizon for nothing. But then the eye has to read the maps themselves, since the picture of the sky is as coarse.
- *Red specks in the undersides of clouds just after sunset*: there in the map, not found in films from 17:59 to 18:07 with 35 and 60 % of cover, and on to 18:16 with 35. Haze and the fading sun hide them.
- *Clouds and land that do not shift with the camera*: calculated, not filmed. Somebody who walks 60 metres in 45 seconds would see a cloud two kilometres away shift by less than 2 degrees, while the wind moves it by nearly 13.
The plan was: time of day from small tables (Hillaire, MIT), then clouds painted into the sky picture (after Wicked Engine, MIT), so that they light the scene and stand in puddles.

## Trials, on the CPU, whenever there is time
- **ORCA** (light, 5; see 1c): could halve the path time?, but neighbours would be wrong together, which is what we call swim. Dropped if swim grows by 10 %.
- **More paths where there is no past** (light, 6). Dropped below 25 % less error in the first 8 frames behind the walker.
- **Leaves without holes for bounce rays**: each triangle shrunk by its mean opacity and taken as solid (Leblanc and Conte 2025: 60 % of the time). For the RTX 3080, where
  micromaps cost time. Dropped if the reference shows more than 1 % of light too much or too little.
- **Lamps in real units** (Lagarde and de Rousiers 2014; a measured street in Gran Turismo 7, 2025): one number says how many cd/m² our 1 is. First only a table of our lamps
  beside real ones; large flat signs look too bright by it. A chapter for the book either way, and the base for HDR output, for which our present curve does not serve.
- **Paths sorted by what comes next** (SER; *Alan Wake 2*: 5.9 to 3.3 ms on an RTX 4080). Our first try lost, but it was a whole ray tracing pipeline. Untried: the same ray queries in a ray
  generation shader, sorted by "path ends" first and material second. On the laptop, after 1.1; the RTX 3080 cannot do it. Dropped if it does not beat compute by 10 %.
- **Bent triangles out of the triangle table**: 96 bytes each, of which one mark is read. Part of "one table per mesh" (7.2), possible any time.
- **Glints** (light, 8): only after the flat stones, and only if wet ground is calm by then.

## Experiments of our own (after a solid base)
Philipp, 2026-12-23: "trying out stuff no one else has yet or was unsuccessful with". The reason: cards only get dearer, so "we need to [...] optimize software for our current hardware the
best way we can to squeeze out the last bit of performance". Measured on the cards we have. Whether an idea is new has **not** been looked up for any of these; that is the first step of each, and if
others failed, why. Each gets a limit in time and a gate, and what fails goes into the book.

- **A picture maker of our own instead of the largest item.** On the RTX 3080 Ray Reconstruction takes 4.7 of the 10.1 ms, more than the light itself (3.4). Our own denoiser and upscaler take 1.5, and
  look worse. In between lies a small network, trained on nothing but our own scenes and references, which we can make in any number, and which knows what we know (fog, mirrors, wet ground, moving shadows).
  Two finds make it more than a dream: the network need not paint, only set the numbers that we set by hand (how far to trust the past, how wide to filter), and may then be tiny (O'Neil, Arm, 2026,
  p 18-22); and an open compiler turns a trained network into plain Vulkan shaders, faster than NVIDIA's own in its makers' test (Sassie and others, KIT, 2026, p 27-37). First step: his numbers on our card.
- **Rays where an eye would see the error.** `eye.py` knows how visible a wrong change is by its size, speed and brightness. A cheap form of it in the shader could spread the paths: more where patches
  would be seen crawling, fewer where nobody can notice.
- **A program that tunes itself.** The same trick gained a tenth on one card and cost a sixth on the other. Instead of rules: measure the variants once per card, in the first seconds, and keep the winner.
- **A search for shaders that remember less.** What a shader remembers across a ray can be counted without a card (`live.py`). So a script could try many equal ways to write it and hand the best to the card.

## Decided against, so that nobody looks again
Clusters (Nanite, Mega Geometry) before levels per object have been measured; reservoirs; a fog grid in front of the camera; NRD as a whole; tracing fewer pixels
and letting Ray Reconstruction fill in, at our picture size; strands of hair; neural textures. The reasons stand in the three notes.
