# Fresh eyes: what a stranger sees first
Date: 2026-12-25. Asked for by the main session: a critic who has not worked on the renderer looks, judges and explains, and builds nothing. State of the code: dac1c3d, RTX 3080.

**In one paragraph.** The light is right. Beside the reference path tracer the real-time picture shows nothing that a person would point at, in four scenes. What gives us away is what is *drawn over* the picture (rain),
what is done to it *at the very end* (tone, exposure), and what the scenes *do not have* (hair, folds, wear, light that comes through cloth). Five of the twelve faults below went away or shrank clearly in trials that cost no time on the card or nearly none.

**How it was done.** 67 pictures of `land`, `town`, `lane`, `court`, `court-dusk`, `dusk` with the options of `show.sh` (1920x1080, quality 3, 90 frames), and of the town by day (the same options without `town_sky.hdr`, with `time_of_day`), then as many for trials, and
8 films of 3 to 4 seconds, looked at as rows of single frames. Eye height mostly 1.6 to 1.7 m. Pictures, films, scripts and trial scenes: `out/fresh/` (not in Git). Contact sheet: `out/fresh/worst.png`, numbered as here.

**What to be careful with.** "Sure" is my own estimate of how many strangers out of a hundred would see it at normal size. No person has judged anything. I am a model that looks at pictures, and at films only frame by frame: flicker, stutter and the feeling of
movement I cannot judge. `CLAUDE.md` with its "Known gaps" came with my task, so I had seen that list before I looked; the handoff, the best-parts plan and `people-up-close` I read only after my own list was finished.
Marks: **[M]** measured here, **[C]** calculated, **[G]** guess. All else has its source.

## Part 1. The first second, scene by scene
| Scene | Photograph? | What says so |
|---|---|---|
| `land`, afternoon | **Nearly.** With 70 % clouds and under a grey sky: yes, for some seconds | the clouds first (cotton, blurred edge), then the edge of the track, then trees as dark cut-outs |
| `land`, evening | **No** | clouds are flat peach-coloured paper with a white rim |
| `land`, one looks down, or leaves the meadow | **No** | pebbles are smooth pills; under the grass and beside the meadow lies a plain green sheet |
| `town` by night | **A film still, nearly**, in the square most of all | white needles of rain; people nearly black; a pink veil in front of the arcade |
| `town` by day, grey | **Yes at first glance**: the best street we have | paint without wear, the cat, then people |
| `town` by day, sun | A very good game | the same, and hair |
| `lane`, rain | A very good game, not a photograph | the rain, the figure in the coat, all in one brown |
| `dusk` after sunset, dry | **Nearly**: the best picture by lamplight | the figure, the cat |
| `court` by day | A demo of a good engine. Close to the pool: **nearly a photograph** | cloth like felt in pure colours, everything clean, toy proportions |
| `court-dusk` | The same; the fire is good | half of the picture is black: 49 % of the pixels are below 25 of 255 [M] |

**What is better than one would expect**, so that nobody spends time there: water in the pool, puddles, wet asphalt and setts, copper and brass, light and shadow in rooms, distant land and air, the meadow from 2 m on, the calm of the picture while one walks or turns.

## Part 2. The list, by how soon it is noticed
### 1. Rain is made of white needles. Sure: 95. Lane and town, all the time
In a photograph rain by night is a faint shimmer that lights up only in front of lamps. Ours are hard, separate, upright strokes, just as strong in front of a dark wall.
- **Cause: the renderer, one number.** `rain.slang`, `HIDES = 0.8`. A drop of 3 mm that falls 0.22 m during the exposure covers each place for 1.4 % of that time [C]; ours hides up to 80 %. The book knows it ("More than is true").
- **Trial:** the shader compiled with 0.2 and with 0.05. **0.2 looks like rain in a film**, in the lane as in the square; at 0.05 it is hardly raining. No cost.
- Belongs to it: splashes are groups of round white dots, and rings on puddles are thin bright wires.

### 2. Evening and morning skies are flat paper. Sure: 95, whenever the sun is low
- **Cause: the last step.** The clouds in the picture have shape and light; two stops darker one sees all of it. `tonemap.slang` has one curve for the whole picture: exposed for the meadow, the sky runs into the shoulder, and Neutral makes one colour of it. ACES turns the sky white, `warm` helps little (both tried).
- **Trial:** the picture rendered two stops darker, then brightened **by area** (guided filter over 121 pixels, contrast between areas reduced to 0.55), done in Python on the finished picture. The evening sky is whole and the meadow as bright as before. The same
  brings back the clouds round the morning sun, colour in the noon sky over the street, and the shaded side of the lane at dusk. The largest single gain of all trials.

### 3. Hair. Sure: 90 by day within 3 m, 40 by night
Grey slabs with a hard shine on the man at the arcade; a cast helmet on the woman with the books. Skin and clothes are clearly better than the hair, and by night all of it is forgiven.
- **Cause: scene and material.** Few cards, painted hair, lit like a plastic surface (`make_people`, material `... hair`, roughness 0.45). The reference shows the same slabs (seen in a noisy picture of one path per pixel). Branch `faces` is about to work on it; I found nothing against its plan.

### 4. Umbrellas, awnings and cloth let no light through. Sure: 80 at dusk, less by night
Against the sky real umbrellas glow in their colour. Ours are black lids.
- **Cause: scene content only.** The renderer has been able to do it since the open land (`KHR_materials_diffuse_transmission`, `leaf_from` in `gltf_materials.cpp`); no cloth asks for it.
- **Trial:** 0.35 written into the lane's cloth and awnings. **The lane at dusk becomes another place.** 5.27 to 5.31 ms [M]. In the court (0.4) the gain is small, since one looks at the lit side.

### 5. By night the eye does not get used to the dark. Sure: 80
Before a shop wall 65 % of the pixels are below 25 of 255, looking down in the long street 74 % [M]. People by night are silhouettes.
- **Cause: a setting.** `show.sh` switches `auto_exposure` on for `land`, `dusk` and `court-dusk`, not for `lane` and `town`. **Trial:** switched on with strength 0.5, walls and ground are there again; a little too bright, 0.3 may do. In the lane the frame takes as long as before (5.74 and 5.68 ms) [M].

### 6. The figure in the yellow coat. Sure: 90, since the lane is built around it
Hardly a fold, one even colour, a hood like a potato. By day it is a toy, close up in the shade a yellow area.
- **Cause: geometry and material** (`oilskin.cpp`). A real raincoat has creases of 1 to 5 cm that the light catches everywhere. The cloth was let fall once; what is missing are the small folds. Cheapest proof: Blender's cloth with a finer mesh, one pose, baked into the normal map. Not tried.

### 7. Everything has just been painted. Sure: 80 by day
Vending machines, crates, bins, walls, awnings: pure colours, no fading, no dirt where hands, feet and rain get to. The cracks in the plaster look drawn.
- **Cause: scene content** (tints in `tools/town/pictures.cpp`, `tools/night_alley/materials.cpp`). **Trial:** 84 of 195 materials with 40 % less colour and 10 % darker. The street moves clearly towards a photograph; the fruit must keep its colour. Wear itself was not tried.

### 8. The ground at one's feet. Sure: 85 when one looks down
The track in `land`: pebbles like pills, all of one kind, and an edge like a carpet's. Between the blades, and in the field beside the meadow (`--camera -80,-39.5,-912,60,2`), a smooth green sheet with tufts at even distances. In the square one texel is 5.5 mm wide (2048 for 11.2 m), a pixel at one's feet 1.8 mm [C].
- **Cause: content** (`tools/land/ground.cpp`, `pictures.cpp`). **Trial, does real relief help?** Setts and bricks as triangles, with exactly the heights that our normal maps stand for (16 and 9 mm): **no difference to be seen** from 1.65 m. With three times those heights (48 and 27 mm) every stone stands
  out. So the technique is not what is missing, but stones that are really that uneven. 2.9 million triangles that fill the view cost 0.49 ms (3.11 to 3.60) [M].

### 9. Clouds are cotton. Sure: 70 in `land`, 10 in the town
Smooth inside, soft at the edge, no towers of small bulges, no hard light against shade. In `land` they fill nearly half of the picture.
- **Cause: the shape more than the map.** One texel of `kCloudMap` is about three pixels wide in the middle of the picture, more at its edges [C], but a map 16 times as fine (`test_clouds look`, 8192) only cleans the edge; the body stays smooth. Missing is fine detail in `cloud_shape.slang` and stronger shade inside.
- With 70 % cover or more the fault is gone, and the picture is our best.

### 10. Steam seen from close by is a veil with an edge. Sure: 70 where it happens
In the long street, from 2.8 m, the plume at (38.6, -52) covers a quarter of the picture in even pink and ends in a visible line; in the lane it is a grey smear on the coat.
- **Cause:** not the fog (`fog=0` changes nothing), but the plume (`steam=0`: gone). Lit by the neon sign it is one colour, without inner shape. Repair (not tried): finer billows and less density close to the camera (`steam_column.slang`).

### 11. Few corners close up. Sure: 60
Paper lanterns have 14 sides and one counts them from 3 m (`signs.cpp`, `lantern`). Leaves at the rim of the lime are pentagons that hang in the air without a twig. Grass stalks right before the camera are bent sticks. **Cause: content.** Also here: **leaves hardly move.** They may flutter by 1 cm at most (`bend.slang`),
one pixel at 10 m [C]; in half a second no leaf in the film turns, while the meadow below is blown about. Sure: 50, only in motion.

### 12. The village is a model railway, the cats are clay. Sure: 80 for whoever walks there
All houses have the same black windows; from the meadow one sees no door, no gutter, no garden and no fence (`tools/land/places.cpp`). The cat has no fur. **Cause: content.**

**Seen, but further down.** Hills shine white before a darker sky with `clouds=1 haze=0.5`: impossible in nature and seen by anybody, but only in thick haze (`air_near` gets a fixed 0.3 of the light under clouds, not what our clouds let through). Lamplight colours whole pictures orange-brown: a camera would take back
about half; the lane gains a little (trial in Python). A picture that turns is razor sharp in every frame (1.8 degrees a frame, about 30 pixels). The round dials of the meters on the walls have corners.

### Can the renderer not do it, or does the scene not have it?
**Trial:** 254 to 256 paths per pixel (`renderer=1`) beside real time, everything at rest, for court, town by day, `land` and lane. At half size I cannot tell them apart (the pair from the town is very dark, since I forgot the automatic exposure there; it says little). Mean brightness, real time against reference: 69.8 and 72.2, 13.6 and 14.0, 143.5 and 143.9, 40.9 and 42.3 of 255 [M].
The faults that these views contain are in the reference as well: cloth, coat, clean paint, clouds, ground, leaves. Rain, steam and tone are not a matter of paths: they come later or are left out there.

| The renderer | The scene |
|---|---|
| 1 rain, 2 tone, 9 clouds, 10 steam, flutter in 11; half of 3 (shine along the hair) | 4 cloth, 5 (a setting), 6 coat, 7 wear, 8 ground, 11 corners, 12 village and cats; the other half of 3 |

## Part 3. What the best of 2026 show and we do not
| What one sees there | Who | Source |
|---|---|---|
| **No flat surface**: stones, bricks and bark with real depth. "Virtually no flat surfaces", at the price of flicker at edges. How it is done is disputed | Crimson Desert | [finalboss.io on Digital Foundry](https://finalboss.io/crimson-desert-on-ps5-pro-keeps-its-wild), [80.lv](https://80.lv/articles/how-to-create-rich-surface-details-like-crimson-desert-using-pom-silhouettes) |
| **People first**: hair in strands with light through it, skin, sweat, make-up; hundreds at once | GTA 6, Digital Foundry's best graphics of 2026 | [Push Square](https://www.pushsquare.com/news/2026/08/tech-experts-call-gta-6-the-most-impressive-example-of-real-time-rendering-weve-ever-seen), [ranking](https://multiplayer.it/notizie/la-top-ten-dei-giochi-con-la-migliore-grafica-del-2026-secondo-digital-foundry.html) |
| **Many people, and clothes that move with them** | GTA 6 | [Vandal on the same analysis](https://vandal.elespanol.com/noticia/2026240028/digital-foundry-analiza-los-graficos-de-gta-6-quiza-lo-mas-impresionante-que-hemos-visto-en-tiempo-real/) |
| **A forest that moves plant by plant**: 60 million plants, 4K, over 60 pictures a second on an RTX 4090, 6 GB; needs Ada or newer | NVIDIA, open source | [wccftech](https://wccftech.com/nvidia-releases-rtx-mega-geometry-forest-demo-with-60-million-animated-plants-running-at-over-60-fps-on-an-rtx-4090-with-just-6-gb-of-vram/?type=Games) |
| **Things that sit on the ground, faces in indirect light** | Resident Evil Requiem, Pragmata | [NVIDIA and Capcom](https://developer.nvidia.com/blog/qa-how-capcom-brought-path-tracing-to-re-engine-across-pragmata-and-resident-evil-requiem/). We have this, except for faces |
| **Tone made for the eye**: one operator for normal and HDR screens, with code under MIT; local tone mapping in Ghost of Tsushima | Gran Turismo 7 | [course 2025](https://blog.selfshadow.com/publications/s2025-shading-course/), [Wronski](https://bartwronski.com/2022/02/28/exposure-fusion-local-tonemapping-for-real-time-rendering/) |
| **Shine and depth painted by a network** (DLSS 5) | NBA 2K27 | [NVIDIA](https://developer.nvidia.com/blog/whats-new-for-game-developers-dlss-5-with-3d-guided-neural-rendering-nvidia-ace-updates-and-new-rtx-kit-capabilities): RTX 50 only, so not for our cards |

Two warnings from the same sources. Capcom writes that path tracing made faults in *assets* easier to see, so they had to tighten the rules for them: that is where we stand. And what reviewers held against Gears of War: E-Day was chromatic aberration and
film grain that cannot be switched off ([Pure Xbox](https://www.purexbox.com/news/2026/08/digital-foundry-shares-highly-impressive-analysis-from-gears-of-war-e-days-beta-on-xbox)). I read reports of Digital Foundry's work, not the videos themselves. The talks of SIGGRAPH 2026
([programme](https://advances.realtimerendering.com/s2026/index.html): ORCA, rays per pixel by need, tessellation) are mostly about speed, not about anything one sees.

## Part 4. The ten, in order
Milliseconds: RTX 3080, 1920x1080, quality 3. Today: lane 5.75, town 5.62, land 6.44, dusk 5.27 [M]. Days are guesses for one agent.

| | What one will see | How | ms | Days | Try first |
|---|---|---|---|---|---|
| **1** | **Skies with shape and shade with detail in the same picture**, in every scene | local tone mapping: brightness by area from a small guided filter or bilateral grid, in linear light before the curve; exposure fusion is the other way (Wronski) | 0.1 to 0.3 [G]; the curve takes 0.03 today | 3 to 4 | done in Python; next a film with the sun coming in, to look for halos and pumping |
| **2** | **Rain as in a film** | `HIDES` 0.2, more and finer strokes, splashes without dots, softer rings | 0 | 1 | done; Philipp chooses between 0.8, 0.4 and 0.2 in a film |
| **3** | **Umbrellas, awnings, lanterns, washing that glow against the light** | transmission in our own glTF files, 0.2 to 0.4 by kind of cloth | 0.04 [M] | 1 | done for the lane; raincoat and court need a look at the shaded side |
| **4** | **People who hold up at 2 m by day**: hair first, then folds in the coat and in clothes | shine along the strand and darker roots (plan in `people-up-close`), a second layer of cards; folds baked from Blender's cloth | 0.1 to 0.3 [G] | 6 to 10 | one head and one coat in Blender beside ours, at 100 pixels a face |
| **5** | **A street that is used**: faded paint, dirt at the foot of walls and round handles, stains below sills, scratches, litter | calmer tints first; then wear by rule while the scene is made (edges, height, what is under a ledge), decals for what is single | 0 to 0.2 [G] | 4 to 6 | tints: done, seen. One vending machine and one wall by hand |
| **6** | **Ground and stone one believes at one's feet** | content with real relief of 3 to 6 cm: setts, broken kerbs, stones and clods as triangles near the ways; a torn edge for the track; soil instead of green sheets | 0.5 if all of the view [M] | 5 to 7 | done: today's heights are not worth it, three times as much is |
| **7** | **Clouds with towers and shade** | fine billows on the lit side, wisps below, stronger shade inside; a finer map only after that | 0 to 0.3 [G] | 4 to 5 | `test_clouds look` against a photograph, on the processor |
| **8** | **Trees and grass that live and hold up close** | leaves turn on their stalks (30 degrees and more), twigs to the last leaf, round stalks near the camera, lanterns with 32 sides | 0.1 [G] | 3 | a film with 5 cm of flutter: one number in `bend.slang` |
| **9** | **Places that are lived in**: gardens, fences, doors, gutters, wires, a cart; fields that are fields | content; the town shows that we can | 0.1 to 0.3 [G] | 5 to 8 | one farm, seen from the track |
| **10** | **A camera instead of a window**: soft corners, a little grain in the dark, half a white balance; motion blur for whoever wants it | one pass at the end, each part with its own switch, off by default until Philipp has seen it | 0.1; motion blur 0.3 to 0.5 [G] | 2 to 4 | trial in Python: the grey street gained, `land` did not |

**An afternoon that needs no plan**, all proven above and nearly free: `HIDES` to 0.2; `auto_exposure` in `lane` and `town`; light through the lane's umbrellas; lanterns with more sides; steam that thins out close to the camera; light in the haze from what the clouds let through.

**Why this order.** 1 to 3 are proven, cost less than half a millisecond together and are seen in the first second. 4 and 6 are what the winners of 2026 are praised for, and 5 is what our best pictures lack most. 7 to 9 make `land` as good as the street. 10 is taste, and the last thing to add, since it hides faults that should be repaired.

### The candidates I was asked to weigh
| | Verdict |
|---|---|
| Better tone mapping | **1**, but local. Another curve for the whole picture is not enough: three were tried |
| Rich materials | thin cloth **3**, wear **5**. Layers of lacquer: nobody will miss them. Wetness is good already |
| Hair and skin | hair **4**. Skin holds up in both light and shade at 1.2 m; after hair |
| Decals and dirt | **5** |
| Geometry up close | **6**, as content. Displacement or parallax of today's pictures: not seen, do not build |
| Vegetation | **8** |
| Denser scenes | **9** |
| Camera effects | **10**. Depth of field was not tried; for somebody who walks and looks around, it is wrong more often than right [G] |
| HDR output | not in the ten: only on an HDR screen, which I cannot judge. After 1, with Gran Turismo's operator |
| More bounces, a light cache | **no** for the picture (reference, above). For speed: another question |
| Volumetric light | fog is fine; only the steam (10 in part 2) |
| Detail on demand | not seen today. It becomes needed when 6 and 9 bring more triangles and finer pictures |

## Where this differs from the lists we have
**On none of them:** rain that is too solid (the book calls it intended), the evening sky, no adaptation in lane and town, too much and too clean colour, steam from close by, white hills in haze, leaves that hardly flutter, the bare fields, lanterns with corners.
**On a list, and I would move it up:** light through umbrellas (row 1.7 of the best-parts plan, still open; since the open land it needs no shader any more).
**On a list as settled, and I half disagree:** clouds. "Dropped, nobody sees it" is right for the *edges*, and was judged in the lane, where little sky is seen. In `land` one sees the *body* at once.
**On a list, and I agree:** hair next; no strands on our cards; no reservoirs; no light cache for the picture; bark like wet clay.
**On the lists, and I did not notice it in any picture:** lamps 13 to 17 % too dark in Ray Reconstruction, late shadows, facets at shadow edges, fog missing in mirrors, 2 to 4 % less light. By the rule at the top of `CLAUDE.md` these can rest.
