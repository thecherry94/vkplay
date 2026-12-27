# Free lamps: lamps that travel, change, appear and vanish. Design

2026-12-26, stage 1: numbers from a probe, and a plan. Approved the same evening, with step 3 before step 2. **What was built is in the book, "Lamps that come and go".** Where it differs from this plan:

- **A pass of its own** for the light on what one sees (`free_light.slang`), beside the paths. In the shader of the paths, as in the probe, the first lamp alone cost 0.38 ms without a single ray more.
- **Cells by blocks:** who can be strong in a block of 4 x 4 x 4 cells is found first, by many short threads.
- **The beam in fog is worked out**, not found by chance. Only whether something is in its way is remembered, for 8 frames.
- **The body of a lamp** is weighed against the lamp, as lamps of the list are against a bounce; no rule by roughness.
- **No border between two ways.** All lamps of a cell go past the denoiser, not the two brightest: what they bring without shadows is calculated, and only the blocked share needs rays. A soft border between the second lamp and the third was built first, and flickered.

Where a number comes from: **[M]** measured with the probe on the RTX 3080 (driver 620.70.06, 1920x1080 or 1280x720, `quality=3`, a busy computer); **[B]** our book or notes; **[Q]** quoted, link at the end; **[C]** calculated; **[G]** a guess.

A *free lamp* here is a ball that glows, to all sides or through a cone. The lamps we have are triangles of the scene.

## In short

1. **Choosing the lamp is the easy half.** A list of its own, made anew in every frame, does it. With 300 lamps by night in the town all of what I propose costs 1.8 ms, with one lamp 0.5 to 0.7.
2. **The hard half is Ray Reconstruction.** A lamp that is switched on is there in the first frame, to 93 %. But light that *glides* it shows 4 to 12 frames late, and calmer light does not help: what is late is its memory, not our light.
3. **The way out is a door that it has itself.** It takes a second picture that it only enlarges and lays over its own. The light of a small lamp needs no denoiser: it can be calculated, and one ray says whether it is there. Laid over like that, the headlights of a car are 1.8 frames late instead of 5, and the light of a whole film is half as wrong.
4. **What is left to do by hand** is the edge of soft shadows. A small filter that remembers nothing does it.

I propose to build it like this: the two brightest free lamps of each pixel are laid over; all others, and all light that has bounced, go the usual way. First the usual way for all of them, which is needed in any case. Then Philipp sees the films, and says whether the second half is worth its price.

The probe: [free-lamps-probe.patch](../research/free-lamps-probe.patch), on 7297e74. It is not meant to be merged.

## 1. What happens today

A lamp that moves is in the list with its corners brought up to date, but the regions, which say what is close, are made once. A lamp that appears is in no list. Three films, each beside the same moment held still:

- **switch**: a ball of 5 cm in a room begins to glow;
- **car**: two headlights, 13,000 candela each, drive past at 12 m/s through the long street;
- **torch**: 6,500 candela, carried through the lane at 1.4 m/s, beside the eye.

*Late*: how much of the light of 15 frames ago is still in the picture, times 15, in blocks of 8x8 pixels, only where the change stands out from the noise. *Noise*: how far two films with other random numbers are apart in the same blocks.

| [M] | glowing triangles, as today | the same, but loaded far from where they are now |
|---|---|---|
| switch: arrived after 1, 2, 5, 12 frames | 93, 98, 98, 99 % | |
| car: frames late | 10.8 | 10.1 |
| car: noise | 2.4 % | 3.4 % |
| torch: frames late | 4.6 | 4.5 |
| torch: noise | 1.6 % | 2.1 % |

So a lamp that has left its regions is about 40 % noisier in the car's film and 30 % in the torch's. That is the smaller fault. Five to eleven frames are a twelfth to a fifth of a second: at 12 m/s the light lies up to two metres behind the car.

Our own denoiser is worse, 16 frames in the test with two lamps [B]. It rests, by Philipp's decision, and I leave it alone.

## 2. What Ray Reconstruction does with light that moves

Four ways to hand it the same free lamps:

| [M] | switch: after 1 frame | car: late, noise | torch: late, noise |
|---|---|---|---|
| **a** one ray for lamp and sky together, as today | 96 % | 5.1, 2.1 % | 3.8, 2.0 % |
| **b** two rays of their own, light into the same picture | 96 % | 5.0, 1.7 % | 3.6, 1.8 % |
| **c** two rays, light laid over, nothing filtered | 99 % | 1.9, 1.5 % | 3.3, 2.2 % |
| **d** as c, the shadow's edge filtered, cloth on both sides | 99 % | 1.8, 1.6 % | 2.3, 1.7 % |

(The free lamps shine through a cone, the triangles of section 1 to all sides, so the two tables cannot be compared number by number.)

- **a against b:** b has nearly no noise in it, and is as late. So neither more candidates nor reservoirs would make moving light arrive sooner.
- **b against c:** what is left in c is light that has bounced; that still goes through Ray Reconstruction.
- The masks that are meant for this do little: 1 everywhere in the responsivity mask took a shadow from 16.3 to 15.5 % off, and the other one does not forget at all [B]. Capcom drives such a mask with the share of light that comes from lamps that change [Q 1]. With our measurements in hand I would not rely on it.

**The door:** `pInTransparencyLayer`, meant for particles: "will not be denoised and upscaled only" [Q 2]. With an alpha of 0 it is added.

**How it looks.** The whole film of the car, 1920x1080, every second picture beside the same moment held still:

| [M] steps of 255 | b, the usual way | d, laid over |
|---|---|---|
| wrong light, in blocks of 8x8 pixels | 9.2 | 4.9 |
| the worst moment | 16.1 | 7.6 |

In the usual way the cone is too weak while it moves, and leaves a brown trail behind. Laid over it lies where it should. Its weak spot is sharpness: what is laid over is a quarter of the pixels enlarged. While the light moves, asphalt in it is a little coarser, and hard edges of shadows showed steps until I made no edge sharper than a pixel. At rest there is nothing to see of that.

## 3. Which lamp

**With few lamps, all of them.** Up to 8 are looked at by every surface [G: where the cells begin to pay was not measured; with 20 they do, 1.16 ms against 1.43].

**With many, cells around the camera**, made anew in each frame by a compute shader: 3 levels of 32 x 16 x 32 cells, the finest 1 m wide, each level four times coarser, so 256 m to each side. A cell holds the 8 lamps that are strongest there, by distance and by their cone. For all others each pixel draws one from a table of all free lamps. So no lamp is ever forgotten, and on average the light is right.

It is: a room with 40 lamps, 128 frames added up, mean light by every way of choosing 0.0800 to 0.0802 [M, on the processor's driver].

*What went wrong in the probe:* at first the cell drew that one lamp, for all its pixels together. Right on average as well, and yet the street was full of bright squares with sharp edges, a cell each, that came and went. No denoiser can take that for noise.

**At the visible surface** the two brightest get a ray each and are laid over. The rest is one candidate more in the ray that lamp and sky share already, and so costs no ray. **After a bounce** one lamp is drawn from the cell without looking, and joins the shared ray as well.

| [M] by night in the long street, 1920x1080 | whole frame | more than without |
|---|---|---|
| none | 5.63 | |
| 1 lamp, two rays, not laid over | 6.01 | 0.39 |
| 1 lamp, as proposed | 6.17 | 0.54 |
| 20 lamps, as proposed | 6.99 | 1.37 |
| 300 lamps, not laid over | 6.95 | 1.33 |
| 300 lamps, as proposed | 7.40 | 1.78 |
| of that, filling the cells | | 0.31 |

Two rounds, taking turns; the card was hot for a moment. An earlier probe, on a cooler card, had 0.66, 1.31 and 1.72 more for the three proposed rows.

Noise and lateness with many, all of them wandering at 2 m/s or less and turning about:

| [M] | 20 lamps: late, noise | 300 lamps: late, noise |
|---|---|---|
| two rays, the usual way | 12.5, 1.2 % | 12.4, 2.9 % |
| as proposed | 2.8, 1.3 % | 5.7, 2.2 % |

With 300, only 4 % of the picture changes enough to be judged, so that column is rough.

**Scenes without free lamps** keep their shaders, since the code is only in a variant of its own (`kFreeInShader`), and with that their bits.

## 4. What I would not build

- **Regions that are refreshed.** Making those of the town takes 95 ms on all cores, and 75 MiB [M]. Even the part near a lamp would be late and would hitch, and it would not touch the lateness of section 2.
- **Reservoirs.** They were refused because lamps at rest are calm enough [B]. Our own note says to ask again when lamps move. I did: the choice is not what is wrong. Capcom left them out as well, for their cost [Q 1], and NVIDIA's own path tracer switches them off when Ray Reconstruction is on [Q 3].
- **A list of the lamps that a tile of the screen has seen lately**, as in Unreal's MegaLights [Q 4] and in RTXPT [Q 3]. It finds lamps behind walls out, which our cells cannot. But it lives in the past, and RTXPT needs a pass of its own to help lamps that have just appeared. To be asked again if hundreds of lamps stand behind walls.
- **Triangles in the free list.** A thing that arrives with 200 glowing triangles gets one ball for its light, or belongs to the pieces of world that `worlds` loads.

## 5. How a game uses it

    struct FreeLamp { place, radius; light (what arrives a metre away, straight ahead); ahead, cone, edge; body; };
    FreeLampId id = lamp_add(lamps, {...});     // slot and generation, the same form as for objects, if `worlds` gets one
    lamp_change(lamps, id, {...});
    lamp_remove(lamps, id);                     // an old id does nothing

Plain structs, free functions, 512 at most. The list goes to the card once a frame, 48 bytes a lamp. Nothing on the card remembers a lamp's number, so numbers may change at any time.

**The body.** What one sees of a lamp is a thing of the scene that glows. Its light must not count twice. So its instance says that a free lamp stands for it: the eye and smooth mirrors see it glow, all other rays find it dark. Where a surface is smooth enough to show it (roughness up to 0.1, `is_mirror`), the lamp leaves out its highlight, for there the body is seen itself.

**Where they come from in our scenes**
- `KHR_lights_punctual` in glTF files, which we do not read at all today, with the movement of its node;
- things that glow, move and are small, such as the signs with a loose contact: marked in the file;
- a torch for whoever walks, on the key L, and in films by a setting.

**Who has to see them**

| | how |
|---|---|
| surfaces, first and later ones | section 3 |
| skin, hair, cloth, leaves | like surfaces; cloth from both sides, or it sparkles in the layer (seen in the probe) |
| puddles and other mirrors | the body, by the path's own ray |
| glass and water that one looks into | their pass asks the cells as later surfaces do |
| fog, steam, rain | they ask the cells beside the regions. **Fog remembers 32 frames, so a torch's beam in it will trail.** Not measured yet, and the part of this plan that I am least sure of |
| the reference | the same list, all lamps looked at: what all others are checked against |

**By day** a lamp that would bring less than a thousandth of the daylight half a metre away is left out on the processor. If none is left, the shader is the one without. The shader for the open sky (`others_business`) needs the cell's word: where a free lamp counts, the pixel belongs to the other one. Not tried.

## 6. In which order

1. List, interface, cells; surfaces by the usual way (b); the reference. Mean light against the reference, one mistake for each weight.
2. The layer, the shadow's edge, cloth. Tests: how late, by `trails.cmake`; `same-frames` for scenes without.
3. The torch on a key, `KHR_lights_punctual`, bodies.
4. Fog and steam: measure first how late a beam is, then decide.
5. Glass, water, rain, day.

After 2 and 3 there is something to walk around with. Mistakes 960 to 989.

## 7. Unsure, and not checked

- **The layer belongs to NVIDIA.** Without Ray Reconstruction the light goes the usual way, and is as late as today. What another version of its network makes of the layer nobody knows; a test has to watch it.
- **From two lamps to three.** If a lamp falls from second to third place, its light changes from the layer to the usual way, which takes some frames to show it. A soft border between the two should hide that [G]. Not tried.
- **Large lamps.** The edge of their shadow is wide, and one ray per pixel leaves much to the small filter. Above some size, a lamp should go the usual way [G].
- **Bounced light** of a lamp that glides stays 5 frames late or more.
- **The RTX 2000 Ada** was not measured, neither was `quality=1`.
- The probe's shader holds all the ways that I compared, side by side. With one of them alone it should be a little faster [G].
- **`films.py noise` was not used.** My measure of noise and lateness is one of my own, because the lamps move and the cameras of those clips do. It says how much, not what an eye sees.

## Sources

Read on 2026-12-26, newest first. The searches found no talk that says how a game treats its flashlight: neither for Alan Wake 2 nor for Cyberpunk 2077 nor for Doom: The Dark Ages, whose interview with NVIDIA says nothing about choosing lamps.

1. Capcom, [path tracing in RE ENGINE](https://docswell.com/s/CAPCOM_RandD/5DM2NL-gdc2026-implementing-real-time-path-tracing-in-re-engine), GDC 2026, slides 12, 14, 19, 39, 58: a grid of bit masks for lamps, 32 candidates, and a mask for the denoiser from the share of light that comes from animated lamps. Read through a summary of the page.
2. NVIDIA, DLSS-RR Integration Guide, August 2026, section 3.4.10.
3. [RTXPT](https://github.com/NVIDIA-RTX/RTXPT), `Docs/Design.md` and `NEEATConfig.h` (our copy of it, NVIDIA's terms: idea only): 128 candidates per 8x8 pixels from what was seen in the last frame, more weight for lamps that are new or have changed.
4. Epic, [MegaLights](https://www.advances.realtimerendering.com/s2025/content/MegaLights_Stochastic_Direct_Lighting_2025.pdf), SIGGRAPH 2025: visible lamps per 8x8 pixels, a fifth of all samples for hidden ones; 5.5 ms on a PS5 with everything.
