# People one can look at from one to two metres
Date: 2026-12-25. Status: design note, accepted as the plan: steps 0 to 3 are built next, one after the other; step 4 only if step 0 shows it; 5 and 6 wait. Nothing was built or drawn with our renderer; files were read, models measured on the processor.

Marks: **[O]** measured today in our own files, **[C]** calculated here, **[I]** my judgement, **[A]** only the abstract or a report was read, not the paper.
Everything else carries its source. Estimates of time on the card are all [C] and stand for "before anybody has measured".

## The recommendation
1. **Bring the eyes and the face to life first, then the shine of the skin, then what is under it.** What studies and Capcom report points the same way: life sits in the eyes and in the
   movement round them. In the one experiment that changed both, taking away the movement of the upper face cost realism, and a much simpler model did not (62 people, one figure).
2. **It costs almost nothing, because we already have it.** Our note says faces do not move. That is only half true [O]: the recordings we fetched contain blinks, glances and talking lips, on 28 face
   joints that our cast already carries. Whoever *stands* in the town blinks. Whoever *walks* there does not, and those are the ones who pass at 1.5 metres. No morph targets are needed for this.
3. **Eyes need the right curve, not a new shader.** Our eyeballs are plain balls of 30 to 35 mm. A real cornea is curved far more strongly, so it mirrors three to four times as much of the surroundings [C],
   and there is nearly always a lamp in it. Capcom had to paint that point of light in by hand.
4. **Light under the skin is worth less than its fame at this distance.** In a face, red light travels 1.8 mm. That is one pixel at 1.5 m [C]. So: a film from Blender with and without it decides, *before* a shader is written.
   If it passes: one probe ray, in a pass of its own for skin pixels, never a blur.
5. **No strands of hair, still.** On an RTX 5080 they add 4.4 ms to a path-traced frame. Better light on the cards we have, and on the hair that is painted on the heads.
6. **Better heads exist since July 2026**: Google's GNM Head, Apache 2.0, with real eyeballs, teeth and tongue. It has no pictures of skin. Worth it for the two to four people who come close, and only after steps 1 to 3.

## How large is a face?
Everything below follows from this table [C]. Height 1080 pixels; with `quality=3` we draw half as many and Ray Reconstruction enlarges. Our camera has 60 degrees; 35 is a portrait lens.

| Lens, distance | pixels per mm: seen / drawn | iris, 12 mm | open eye, 30 x 10 mm | face, 15 x 22 cm | share of the picture | way of red light, 1.8 mm |
|---|---|---|---|---|---|---|
| 60 degrees, 2 m | 0.47 / 0.23 | 5.6 | 14 x 5 | 70 x 103 | 0.3 % | 0.8 |
| **60 degrees, 1.5 m** | **0.62 / 0.31** | **7.5** | **19 x 6** | **94 x 137** | **0.5 %** | **1.1** |
| 60 degrees, 1 m | 0.94 / 0.47 | 11 | 28 x 9 | 140 x 206 | 1.1 % | 1.7 |
| 35 degrees, 1.5 m | 1.14 / 0.57 | 14 | 34 x 11 | 171 x 251 | 1.6 % | 2.1 |
| 35 degrees, 1 m | 1.71 / 0.86 | 21 | 51 x 17 | 257 x 377 | 3.7 % | 3.1 |

- **Pores (0.1 to 0.3 mm) are far below a pixel.** Nobody sees one. What they do is widen and break up the shine. So they belong into the roughness, not into a finer picture.
- **Our face pictures are fine enough.** Halved to 1024 they hold 1.6 to 1.8 texels per mm on a face [O], twice what the screen shows at 1 m. The full 2048 would cost 4 MB more per picture and show nothing.
- **Costs per pixel hardly matter** until a face fills the picture: at 1.5 m it is 2,500 drawn pixels.
- **Turning an eye by one degree moves the iris by 0.17 pixel** at 1.5 m. Small errors of gaze are invisible; glances of 10 to 25 degrees, and the head that follows, are what one sees.
- Half the pixels may be the real limit. **A free experiment before all others:** today's face at `quality=1` beside `quality=3`. The blind test has already found the face first, at 4.

## 1. What gives a person away first
| | What | What is known | How sure |
|---|---|---|---|
| 1 | **Eyes without life**: no point of light, no glance, no blink | People who judged morphs between doll and human went by the eyes, then the mouth ([Looser and Wheatley 2010](https://www.psychologicalscience.org/news/releases/what-makes-a-face-look-alive-study-says-its-in-the-eyes.html)) [A]. Virtual faces had fewer reflections on the cornea and smoother skin than photographs; taking both out of photographs made those look less human ([Vaitonytė and others 2021](https://research.tilburguniversity.edu/en/publications/realism-of-the-face-lies-in-skin-and-eyes-evidence-from-virtual-a/)) [A]; in their [follow-up on memory](https://link.springer.com/10.1186/s41235-022-00445-y) eyes counted more than skin [A]. Capcom, *PRAGMATA*: without a highlight the heroine had "dead" eyes; now one is always painted in, also during play, and at the size of a game it changes the impression greatly ([Famitsu on CEDEC 2026](https://www.famitsu.com/article/202607/82539)) [A] | high |
| 2 | **A still upper face** | [Amadou and others 2025](https://arxiv.org/abs/2509.17803), 62 people, films of 20 seconds: without movement of the upper face a MetaHuman was rated less realistic (p = 0.004). Her much simpler model (level 4 instead of 0) made no significant difference to that; to how attractive and present she seemed, looks counted as well | fair: one figure, online |
| 3 | **Eyes that do not fit the face**: too large, or painted beside a photographed skin | [MacDorman and others 2009](https://scholarworks.indianapolis.iu.edu/items/e8fb6458-ddad-4067-b877-1207d720ba0c) [A] | high |
| 4 | **Skin that shines evenly**, like plastic | "smoother skin" above; *The Callisto Protocol* fitted its skin to photographs with two lobes of shine and light thrown back at the lamp (library, p 20-120) | high for stills |
| 5 | **Hair**: a hard outline, no light through it | no study found that separates it; the games in section 3 spend 2 to 5 ms on it | [I] |
| 6 | **No light under the skin**: grey shadow edges, dark ears | no study found that measures it alone at a distance; see the table above | [I]: visible in ears against the light, hardly elsewhere |
| 7 | **Teeth** | only when somebody talks; three people of 21 do | [I] |
| 8 | **Clothes** that do not swing | at 1.5 m they are mostly outside the picture; from 3 m they come before hair | [I] |

Two warnings. Viewers tell a rendered portrait from a photograph with 91 % accuracy in six seconds, by the whole face as much as by single features, eyes above all
([Raiturkar, Farid, Jain](https://farid.berkeley.edu/downloads/publications/tr18a.pdf)), so no single step will make it a photograph. And these studies use faces that fill a screen; at 94 x 137 pixels I expect movement to gain
and skin to lose weight [I].

## 2. Skin
**How far light travels in a face** was measured on 149 people ([Weyrich and others 2006](https://cdfg.csail.mit.edu/pdf/journal/2006-weyrich-analysis-of-human-faces-using-a-measurement-based-skin.pdf), table 1). The means for a cheek turn into 1.8 mm red, 1.0
green, 0.65 blue [C]. The usual numbers of games (3.7, 1.4, 0.7; from [Jensen 2001](https://www.cs.cornell.edu/courses/cs667/2005sp/readings/jensen01.pdf)) come from an *arm*, which its authors call more translucent. Take the face's.

| Way | With Ray Reconstruction | Cost | Verdict |
|---|---|---|---|
| **Random walk**: follow the light from bump to bump inside | noisy, unbiased | many rays per pixel; for film renderers | **the reference path tracer**: it needs no new assumption and is right for ears |
| **One probe ray**: draw a distance from Burley's profile, step aside, a short ray finds the skin there, light *that* point | each pixel draws its own sample, so nothing is smeared before the denoiser. NVIDIA's own renderer does it with one sample and lets Ray Reconstruction clean up (talk of 2025, library) | [0.43 ms](https://cg.ivd.kit.edu/publications/2024/restir-sss/restir-sss.pdf) on an RTX 3070 for one sample, picture size not stated; ours below | **take this, if the film says so** |
| **Blur on the screen**, separable or not | needs the diffuse light alone. We have that only *before* Ray Reconstruction, small and noisy; afterwards light and shine are one picture. Capcom got flickering cheeks and ghosts in hair from it and repaired them with a guide (*Mishima 2026*, library, p 30-32) | a few tenths of a ms [I] | no |
| **One random neighbour** on the screen instead of the mean: Remedy's cure for the sparkle such a blur causes (our notes on *Alan Wake 2*) | works | almost nothing | no: at 1.5 m the neighbour is half a drawn pixel away, and ears need what the screen does not show |
| Reservoirs on top (ReSTIR SSS, RTXCR) | samples of neighbours depend on each other | 2.7 to 5.9 ms on an RTX 3070 | no |

**What NVIDIA's guide says** ([as of August 2026](https://github.com/NVIDIA/DLSS/blob/main/doc/DLSS-RR%20Integration%20Guide.pdf), 3.4.12 and 3.5): there is an optional input for skin, one number per pixel, the brightness after
the blur minus before it, times the colour, 0 elsewhere. It is meant for blurs. A probe ray blurs nothing, so we leave it empty. All samples must be independent, guides free of noise: the colour of the skin and its normal stay those of the visible point, and only the light comes from beside it.

**How it fits our code.** The visible surface lights diffuse and mirrored light from one place, and `sun_visibility` holds one number for both. Skin needs two places. So it gets what clear bodies have: its pixels are marked, `cs_paths` leaves them alone, and a
program of their own, made of the same source, does them. The shader of all other pixels then remembers nothing new. For each skin pixel:
1. the shine, at the visible point: one lamp, and the path if chance says "mirrored";
2. a colour channel and a distance by chance (exact formula: [Golubev 2019](https://zero-radiance.github.io/post/sampling-diffusion/)), a probe ray of a few millimetres through *this person only*, or a collar would shine red;
3. of all skin the probe crosses, one hit by chance. The far side of an ear counts too, and that is what makes it glow [I];
4. there: sun, sky, lamp, path, as on a white wall with the normal of that place; the colour of the visible point is multiplied at the end, so the pictures stay sharp.

The formula assumes thick, flat skin; NVIDIA found it wrong for thin parts and adds two more rays there. We start without them and look at an ear beside the random walk.

**Cost** [C]: three more rays per skin pixel (probe, second lamp, second sun). From today's 1.9 ms for 518,000 drawn pixels with about six rays each: 0.02 ms at 1.5 m, about 0.35 ms with a face that fills a third of the picture, about 0.6 on the laptop.

**Two kinds of shine** come first, they are cheaper and count at every distance: 2.5 to 3 % mirrored light instead of 4 (measured papers use an index of 1.38), a wide lobe and a narrow one, greasier on nose and forehead (Weyrich found the smoothest skin on the
nose), wet lips. Epic also uses two lobes ([Digital Humans](https://dev.epicgames.com/documentation/en-us/unreal-engine/digital-humans?application_version=4.27)), and widens the shine by the bumps too fine to be drawn.

**Material data.** One flag "skin" in the glTF `extras`, beside `porosity`, with the three distances for the whole head (not per texel). Thickness maps are not needed, since rays find it. Hands get the flag as well. Clothes do not. Rocketbox's specular pictures give the greasy
places; they are nearly black, so they need a scale of their own. `sheltered` shares its byte with `grain`, which skin does not use.

## 3. Hair
**What others pay**

| Who | What | Time | Card |
|---|---|---|---|
| *Indiana Jones*, drawn strands, 2025 (library, slide "Approximate timings") | an average shot | 1.6 to 2.4 ms | consoles |
| *Dragon Age: The Veilguard*, 2025 (library) | up to 8 heads | 3 ms, 2 more for movement; cards for passers-by, lashes and brows | budget at 60 fps |
| *Indiana Jones*, **strands in rays**, 2026 (library) | as crossed strips, the way for cards like ours | **+1.7 first ray, +1.7 paths, +1.0 building = 4.4 ms, 155 MB** | RTX 5080, 1440p |
| the same with NVIDIA's spheres (LSS) | needs RTX 50 | +2.4 ms, 43 MB | RTX 5080 |
| [Lipp and others, July 2026](https://arxiv.org/abs/2607.04230), the fastest drawing I found | one head, near / far | 3.4 / 0.4 ms | RTX 5080, 1080p |
| *PRAGMATA* | under 20,000 strands, 430,000 moving points instead of 22 joints (Famitsu) | not told | |

An RTX 3080 has no LSS. If it is half as fast in rays as a 5080, which is my guess and rather kind, strands in rays would cost us 8 to 9 ms [C]. **The decision against strands stands**, for this card and the laptop, now with numbers from finished games.
What would reopen it: a card with LSS, or a scene with a single heroine. Then the way of *Resident Evil Requiem* is the first to look at: strands for the eye, a plain mesh for all rays (*Mishima 2026*, p 43-45; it needs a rasterizer of its own).

**What we should do instead.** Much of the hair in our cast is not even cards: on the heads I looked at it is *painted* on the scalp, with 200 to 1,100 triangles of cards around, and three men have none [O]. Both are lit like any other surface today. Three things, in this order:
1. **Light along the strand**: a shine that runs across the hair as a band (R), a second, coloured and shifted one (TRT), and light that comes through from behind (TT). Model: Marschner's, in the cheap form of
   [Karis 2016](https://blog.selfshadow.com/publications/s2016-shading-course/karis/s2016_pbs_epic_hair.pdf), "far field", which NVIDIA and MachineGames also chose because it is less noisy. The reference uses the same function; its tests are those of
   [Pharr 2016](https://www.pbrt.org/hair.pdf): nothing gained in a white room, sampling agrees with the formula. Code from the papers; RTXCR is under NVIDIA's terms.
   The tool works out the direction of the hair from the picture and writes it beside the normal.
2. **Darker towards the scalp**, by a picture the tool calculates: cards have no depth, and hair without its own shadow looks like a wig [I]. MachineGames calls that shadow indispensable.
3. **A thin outer layer of cards** with single hairs, for the outline. Made in Blender from strands we comb ourselves and baked, for the few who come close; at most 10,000 triangles a head.

RTX 3080: holes in cards cost there as leaves do, since micromaps are not accelerated. Item 3 must be measured, items 1 and 2 cost next to nothing.

## 4. Eyes and faces that move
**What the files hold** [O], measured in `assets/downloaded/people` (81 joints a skeleton, 28 of them in the face: eyes, upper and lower lids, five for the brows, jaw, lips, cheeks, nose, tongue):

| Movement | Blinks | Eyes | Mouth |
|---|---|---|---|
| standing, men, 34.5 s | 9, lids closed over half for 0.3 s | 16 degrees, jumps up to 170 degrees/s, at rest half the time | lip 1 mm |
| talking, 35.6 s | 11 | 17 degrees | jaw 4 degrees, lip 6 mm |
| looking about, 12 s | 4 | 23 degrees, up to 380 degrees/s | lip 4 mm |
| holding an umbrella, 42 s | 13 | 16 degrees | jaw 2 degrees |
| **walking (`walk_neutral`)** | **none**, in no gait we have | men 0, women 3 degrees | jaw under 1 degree |

The lids really close: open 6.0 to 8.8 mm, at the deepest point of a blink the edges overlap by 0.1 to 2.6 mm, in all four heads I tried. The man in the lane has blinks and glances of our own already (6.4).

**The smallest thing that makes a face alive**, therefore: people who walk borrow the 28 face joints from a long recording of somebody standing. `people.cpp` already borrows an arm that way for umbrellas.
Then **somebody looks at you**: within 4 metres and in front of him, the eyes come to the camera for one or two seconds and go on, as strangers do. Eyes first, the head 0.2 seconds later, lids follow downwards. A jump lasts 23 ms and 2.7 more per degree
(Collewijn 1988, quoted by [Duchowski and others 2017](https://bop.unibe.ch/JEMR/article/download/3603/Duchowski_JEMR_10-3-4/13042)). It is a function of the clock and the camera, so films stay repeatable. People prefer a gaze of [about three seconds](https://www.bps.org.uk/research-digest/psychologists-have-identified-length-eye-contact-people-find-most-comfortable) from an actor;
for a passer-by I would stay below [I]. Breathing is in the standing recordings (chest and shoulders); under a coat at this size nobody will see more.
Blinks of our own should fall fast, rise slowly, close fully and last 0.3 s: rated most natural by [Trutoiu and others 2011](https://la.disneyresearch.com/wp-content/uploads/Modeling-and-Animating-Eye-Blinks-Paper.pdf).

**Morph targets: not now.** The joints do blinks, glances, brows and simple talking. If somebody is to smile or speak a sentence, Rocketbox has the shapes: since 2022 every body also comes as `<name>_facial.fbx` with 175 of them,
among them the 52 that telephones record, 15 for speech and the 48 of the muscle system FACS [O: opened one]. All 14 of ours exist, about 2 MB each, MIT. The pass that adds them before the skin would take under 0.02 ms [C].

**The eye itself.** Rocketbox's eyeball is a half shell of 73 corners, a plain ball of 15 to 18 mm radius with an iris of 11 mm painted on [O]. A cornea has a radius of 7.8 mm. Between the lids it therefore turns its surface by 47 degrees to the side instead of 19 to 22, and
mirrors 4.9 steradians of the surroundings instead of 1.3 to 1.6 [C]. That is the point of light Capcom paints. We get it by arithmetic, in three parts:
- **normals of a cornea** on the ball they have, written by `make_people`. Not a real bulge: it would stand out 1.4 mm [C] and may pierce the closing lid;
- **a highlight that holds still.** A lamp of 30 cm at 3 m is 0.4 mm wide in that mirror, an eighth of a drawn pixel, and jitter would hit it in one frame out of some seventy [C]. So the eye's roughness is widened by how much its normals differ within the pixel
  ([Tokuyoshi and Kaplanyan 2021](https://www.jcgt.org/published/0010/02/02/paper-lowres.pdf)); the reference, which averages, keeps the sharp one. If Ray Reconstruction still swallows it: draw it after the upscaler, as we do with rings on puddles;
- **a white that is not white**, a little red in the corners, wet along the lower lid. The shadow of the lids comes from the rays by itself.

4 % mirrored light, as today, lies inside what eye doctors measure (2.5 to 5.5 %, because of the tear film; *Callisto Protocol*, p 36-42). Bending the view through the cornea onto a deeper iris shifts it by a pixel at 1.5 m: leave it out until a portrait lens is used.

## 5. Better heads
| Head | Licence, access | Size, format | Shape | Pictures | Verdict |
|---|---|---|---|---|---|
| **[GNM Head 4.0](https://huggingface.co/google/gnm-v4)**, Google, December 2026 (first in July) | Apache 2.0, plain download, SHA-256 published (checked: `89bfb586...`) | 53.8 MB, `.npz`, read without Python's pickle | 17,821 corners, 35,324 triangles: skin 12,466, two eyes with sclera, iris, pupil and outer shell, teeth, gums, tongue. 253 numbers for who it is, 383 for expression, joints for neck, head, eyes [O]. Clean quads, good lids and ears (I drew three) | **none**: no colour, no pores, no lashes, no hair | **take it** for those who come close |
| **[Rocketbox](https://github.com/microsoft/Microsoft-Rocketbox)**, what we have | MIT, script | 0.5 MB, with shapes 2 MB, FBX | 1,800 corners, edges of 6 mm in the face [O]; body and movements fit | photographs of 2048: colour, normal, specular; lashes; no thickness | **stays** for everybody else |
| [ICT-FaceKit](https://github.com/ICT-VGL/ICT-FaceKit) | MIT | 158 OBJ files, 405 MB | 26,719 corners; also tear fluid, shade over the eye, lashes; 100 shapes for who it is, 57 for expression; untouched since 2020 | none | second choice; its lashes and tear line are worth borrowing |
| [Lee Perry-Smith](https://github.com/mrdoob/three.js/tree/dev/examples/models/gltf/LeePerrySmith), one scanned man | CC BY 3.0 | 2.1 MB, glb and jpg | 9,279 corners, 17,684 triangles; no hair, eyes shut by the look of its picture [O] | colour, specular, normal at 1024, height at 4096 | **take it as a yardstick**: skin shaders are judged on a real scan, not on a game's head |
| [MHR](https://github.com/facebookresearch/MHR), Meta | Apache 2.0 | 24 MB for level 1 | whole body, 72 expressions; not opened | none | no need while Rocketbox's bodies do |
| [MakeHuman packs](https://static.makehumancommunity.org/assets/assetpacks/index.html) | CC0 | skins 99 and 72 MB, lashes 3 MB | whole people | colour only; not opened | spare part: lashes |
| [Digital Emily 2](https://vgl.ict.usc.edu/Data/DigitalEmily2/) | "research and illustration", not commercial, not to be passed on | not stated | film quality | everything: single scattering, displacement of pores | **no**: terms |
| Claire of RTXCR, MetaHuman, FLAME 2023 Open, 3D Scan Store | NVIDIA's own licence; login; registration; page refuses programs | | | | see the last section |

So **no free head has good geometry and good skin at once**. The way out [I]: fit GNM's 253 numbers to a Rocketbox head, lay that head's own photographs over it by the nearest place, and hang it on the same skeleton. Same person, same clothes, seven times the corners in the skin, real eyes and teeth.
Cost: about 0.05 to 0.1 ms a head for bending and refitting [C, from our table in 6.3]. Fitting is one linear problem with a dozen landmarks. The seam at the collar and the lashes are the unpleasant part.

## Clothes by day (asked and built on 2026-12-25)
Cycles drew two bodies, `man_suit` and `woman_skirt`, with one change at a time, single pictures, 48 samples. Share of the cloth that differs by more than 10 of 255 from today's picture:

| change | sun | shade | verdict |
|---|---|---|---|
| folds in the shape, from the relief's heights | 14 % | 10 % | **built** (book, "Clothes with folds") |
| fuzz (a paler rim) | 11 % | 11 % | the rim alone; not worth a branch in `pbr.slang` |
| painted folds taken out of the colours | 4 % | 4 % | no |
| uneven colour and gloss | 3 % | 1 % | no |
| a skirt that has fallen as cloth (of the skirt) | 22 % | 17 % | a little wider, not better |

Under a street lamp at night none of them can be seen. Still open: cloth that swings while somebody walks (row 8 above). All bodies of a sex share one skeleton, so joints for a skirt would have to go into all of them.

## 6. The plan
One branch each, each behind a switch. "Film" always means: today beside the improvement, 10 seconds at 1920x1080, `quality=3`, normal speed, three places: **A** a passer-by at 1.5 m in light from a shop window, **B** somebody who stands and waits, camera drifting past at 1.5 m, **C** the same at 17:30 with a low
sun behind. Unlabelled for Philipp, as before. Times on the RTX 3080. Days are guesses, tests, films and book included; read them as sizes beside each other.

**Step 0, small, no code of ours.** Films A to C of today, also at `quality=1`, and today's Rocketbox head in Blender's Cycles on the processor, at the same size in pixels, four times: as it is; with cornea; with two lobes; with a random walk under the skin. This says what each later step can bring at most, and orders them.

*Done on 2026-12-25* (places and films: `tools/films/faces.py`; heads: `tools/people/cycles_face.py`; book, "Faces that live"). At the size of a film:
- `quality=1` beside 3: lashes and irises a little sharper if one stops the film, nothing in motion. Half the pixels are not the limit.
- **Cornea** (step 2): cannot be seen, neither before the arcade nor in the low sun nor at a stall among small lamps: a few pixels per eye change, by 21 to 29 steps of 255. These were stills. The same head for two seconds in motion (Cycles, clip B, a glance and a turn): taken out frame by frame and
  four times as large, the two are hard to tell apart. Our meter for changes does find some in the eyes, up to 30 times what can just be seen in a laboratory, on 454 pixels, and nothing elsewhere. So a person has to say it: `out/faces/blind/eyes_which_is_different.mp4` shows three, one of them different (key beside it). Until somebody finds it, step 2 is not built. What one does see at any size is an eye that is too dark or too bright as a whole.
- **Two lobes** (step 3): cannot be seen side by side, 2 to 3 steps on average over the face.
- **Light under the skin** (step 4): cannot be seen before the arcade (4 steps); with the sun low behind somebody the ear glows red, and that one sees at once. Nowhere else.
- What disturbed more than any of these: hair that is painted on the head shone in the sun like a bald one, and the stick of an umbrella went through the head of whoever looked to that side. Both are done.
- **Hair** (step 5, items 1 and 2), compared in Cycles and in our renderer, at half past five: without the mirroring part it is hair at once. Strands drawn into the picture and the normal bring next to nothing on top, a shine by strands makes a ring around the skull that looks like plastic again, and a fringe of
  1000 cards around the outline is a slight fuzz that one finds only by laying the pictures side by side. So: no shader for hair, no fringe.

**Step 1. Faces that live: one day.**
- One sees: passers-by blink, glance aside, and one of them looks at you for a second and turns his head after it. Today they stare ahead like masks.
- How: `people.*` borrows the face as it borrows an arm, each person starting elsewhere in the recording; the gaze as in section 4. Whoever carries an umbrella needs two loans, arm and face.
- Cost: nothing on the card, these joints are bent already. Processor: under 0.05 ms more than today's 0.33.
- Test: `check_people` counts lids that really meet, 8 to 30 a minute for everybody, eyes never beyond 30 degrees, no jump of the head, never two people in step. Mistakes: face not borrowed (finds "0 blinks"); all on one clock.
- Stays if: people say which clip is alive, unasked, in A. **The gate decides on the glance at the camera separately**: some find it uncanny.

**Step 2. Eyes that catch the light: two days.**
- One sees: a small steady point in each eye that wanders when he turns, and no more chalk-white eyeballs.
- Cost: under 0.02 ms [C]. Mostly `tools/people`; in the shader only the widened roughness.
- Test: a test ball with one lamp. Position of the highlight against exact mirror arithmetic within 0.2 pixel, its light over 60 frames against the reference within 10 %, `seen` no higher than today. Mistakes: normals of the plain ball; roughness not widened (flickers).
- Stays if: seen in A or B.

**Step 3. Skin that shines like skin: two days.**
- One sees: soft sheen on cheeks, tighter on nose, forehead and lips, no plastic.
- Cost: 0.02 ms at 1.5 m [C]. The program for skin pixels is made here, and step 4 goes into it. `cs_paths` keeps its limit of 540 bytes, the new one gets a `remembered_*` test of its own.
- Test: `gpu_pbr` gets the second lobe (white room, reciprocity, sampling); fast against reference on the Perry-Smith head within 1 %. Mistakes: lobes add up to more than 1; skin pixels drawn by both programs or by none.
- Stays if: seen in B.

**Step 4. Light under the skin: five days, only if step 0 showed it.**
- One sees: ears and nostrils that glow in C, reddish instead of grey edges of shadow, softer bumps.
- Cost: 0.02 ms at 1.5 m, 0.35 with a face over a third of the picture, 0.6 on the laptop [C]. Dropped above 1 ms there.
- Test: reference with a random walk (colour to medium by [Chiang, Kutz, Burley 2016](https://media.disneyanimation.com/uploads/production/publication_asset/153/asset/siggraph2016SSS.pdf)); first a thick flat slab under a narrow beam against Burley's curve, then the ear and the head, fast against reference: mean within 2 %, worst region 5, ears by eye. Heads are open at the
  neck: a walk that leaves there counts as lost. Mistakes: probe may hit clothes; distance not divided by its probability; sun counted twice.
- With our own denoiser and on a card without Ray Reconstruction it must work too: light without the colour of the skin, as now.

**Step 5. Hair: three days** for light along the strand and the dark scalp, two more for new outer cards.
- One sees: a band of light on the hair that moves as he turns, and a bright rim against the light, in C.
- Cost: under 0.05 ms, new cards 0.05 to 0.1 where they are in view [C]. Test: Pharr's two; a ball of cards against the reference; mistake: direction of the hair turned by 90 degrees.

**Step 6. New heads for two to four people: six to eight days.** GNM fitted to their own heads.
- One sees: round outlines of cheek, ear and lid at 1 m. At 1.5 m perhaps nothing: so first the fitted head beside the old one in Cycles, and stop there if nobody can tell.
- Cost: 0.05 to 0.1 ms a head, 5 to 10 MB. Test: fit within 1 mm in the face, lids meet, no gap at the collar over all 98 movements (`check_people`).

**Step 7, rests. Smiles and speech** by morph targets, when a scene has somebody who speaks.

All of 1 to 5 together: about 0.15 ms at 1.5 m, 0.5 ms in a close-up, against 5.3 to 7.5 ms today and 16.7 allowed.
**What may go first**: 7, then 6, then the new cards in 5, then 4. Steps 1 to 3 are the core: five days.

## What is uncertain
- **Faces in our night are dark.** In today's films the eyes of the man with the umbrella cannot be made out at 4 m [O]. Steps 1 and 2 show only where light falls on a face. The places for films must have it, and perhaps the scenes a lamp or two more at the height of faces.
- **What Ray Reconstruction makes of a highlight smaller than a pixel**: unknown, and we know it makes small lamps 13 to 17 % too dark. Preset F has a "responsivity mask" (range -1 to 1) for such places; for mirrors it brought us little.
- Whether anybody sees step 4 at 60 degrees. My guess: in C yes, in A no.
- All times are calculated. The studies I could only read as abstracts are marked.
- **NVIDIA's DLSS 5** (since September 2026) repaints faces, skin and hair with a network, from the finished picture and its motion. [RTX 50 only](https://developer.nvidia.com/blog/whats-new-for-game-developers-dlss-5-with-3d-guided-neural-rendering-nvidia-ace-updates-and-new-rtx-kit-capabilities/), so nothing for our cards, and [much criticised](https://www.redsharknews.com/nvidia-dlss-5-neural-rendering-backlash) for changing faces. It is a reason not to put weeks into step 6.

## For Philipp, not urgent
**MetaHuman** would be the largest jump in quality: scanned skin, eyes, hair. By reports its terms have allowed other engines [since June 2025](https://www.cgchannel.com/2025/06/you-can-now-sell-metahumans-or-use-them-in-unity-or-godot/). It needs an account with Epic, accepting their terms, and Unreal on Windows to export. The terms were
[changed again on 30 October 2026](https://www.unrealengine.com/en-US/eula-change-log/unreal); I could not read what that means for them. Only Philipp can decide that and do it. Steps 1 to 5 serve such a head as well, so nothing waits for it.

## Out of reach
| What | Where | What for |
|---|---|---|
| Jiho Choi, Xiangshun Bei (NVIDIA), *Manicured Characters: Path-Traced Hair and Skin in AAA Games*, GDC 2026; slides not found, only a film | https://www.youtube.com/watch?v=mTR8NxkYzw0 | times and trouble with skin by probe rays, from a finished game: step 4 |
| Kenji Irie, Serina Ohara (CAPCOM), the face and hair of Diana in *PRAGMATA*, CEDEC 2026; only press reports | https://www.famitsu.com/article/202607/82539 | the painted highlight, the rig, the cost of strands |
| Vaitonytė, Blomsma, Alimardani, Louwerse, *Realism of the face lies in skin and eyes*, 2021; page refuses programs | https://doaj.org/article/341dc5b8369044e98604654003db1446 | how much each of the two counts, in numbers |
| Ruhland and others, *A Review of Eye Gaze in Virtual Agents, Social Robotics and HCI*, 2015; the same | https://diglib.eg.org/handle/10.1111/cgf12603 | rules for lids, head and eyes together: step 1 |
| MetaHuman licence (leads to a login) | https://www.metahuman.com/license | the question above |
| 3D Scan Store, free head with 8K maps; the page refuses programs, licence unknown | https://www.3dscanstore.com/blog/Free-3D-Head-Model | a second real scan, with open eyes |
| FLAME 2023 Open, a head model, CC BY 4.0; wants a registration | https://flame.is.tue.mpg.de | not needed since GNM |

Already in the library and used here: Zhang and d'Eon 2025 (skin), Jimenez and Petersen 2023 (Callisto), Kulikov 2025 and Kulikov and Choi 2026 (hair), Garg and others 2025 (Dragon Age), Mishima 2026 (RE ENGINE), our notes on *Alan Wake 2*.
**By the way:** `dlss-notes.md` should name the guide's version 08 (June 2026): it now describes the responsivity mask, for preset F only, and tells to apply depth of field after Ray Reconstruction or to hand over a guide.
