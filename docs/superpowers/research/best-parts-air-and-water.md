# Air, weather, water, particles and glass: which parts to take
Date: 2026-12-23. Status: research. Nothing here was built or run; the code and the talks were read.

Facts carry their link. **[O]** seen in our own code or notes, **[C]** calculated here, **[I]** my conclusion, **[2nd]** second-hand. Copies of the projects and
talks lie in the git-ignored `build/research/air/`. Talks from SIGGRAPH's course "Advances in Real-Time Rendering" are under
[2025](https://advances.realtimerendering.com/s2025/) and [2026](https://advances.realtimerendering.com/s2026/).

**The one method that carries most wishes is a store of light in the air, fixed to the world, that keeps for each cell not one colour but also where the light comes
from.** Fog in mirrors, steam that need not forget while we walk, particles, dust, rain and drops on glass would all read it.

| Part | Where from | What it repairs or brings | Cost, card, source | Effort | How sure |
|---|---|---|---|---|---|
| 1. One store of light in the air | [dxvk-remix](https://github.com/NVIDIAGameWorks/dxvk-remix) (MIT for NVIDIA's parts); idTech 8 and MegaLights, SIGGRAPH 2025 (talks) | fog in mirrors, steam while walking, light for particles, dust, streaks | ours 0.05 to 0.3 ms [C]; MegaLights 1.4 ms for fog and particles, **PS5**, 1080p, 941 lights | medium | high; for the fog itself: medium |
| 2. Tell Ray Reconstruction about both layers of a mirror | [RTXPT](https://github.com/NVIDIA-RTX/RTXPT), `Docs/Design.md` (NVIDIA's terms: idea only) | the walker who smears in the puddle; later solid glass | no times published; a few reads per pixel | small | medium |
| 3. Wet stones with flat, tilted tops | our own `wet.slang` | asphalt that looks like beads; sparkle close by | about nothing [I] | small | beads: high; sparkle: medium |
| 4. Particles beside the path shader, not in it | dxvk-remix `pass/particles/` (MIT); idea of two ray structures also in Q2RTX (GPL) | smoke, sparks, dust, leaves, also in mirrors | no times published | medium | medium |
| 5. Drops that run, drip and dry | [raindrop-fx](https://github.com/SardineFish/raindrop-fx) (MIT); [Wicked Engine](https://github.com/turanszkij/WickedEngine) `wetmap_updateCS.hlsl` (MIT) | drops on panes, dripping roofs, streets that dry | 2 to 3 ms on the **CPU** for 600 drops in JavaScript (README) | small each | high |
| 6. Waves on a grid around the camera | dxvk-remix `pass/water_sim/` (MIT, already Slang) | feet and wheels in puddles, ponds | one pass per 1/60 s; no times published | small to medium | high |
| 7. A sky from small tables | [Hillaire 2020](https://sebh.github.io/publications/egsr2020.pdf), [code](https://github.com/sebh/UnrealEngineSkyAtmosphere) (MIT); [Bevy](https://github.com/bevyengine/bevy) (MIT/Apache) | time of day, colour of the sun, haze over distance | 0.31 ms in all, **GTX 1080**, 1280x720 | medium | high |
| 8. Clouds painted into the sky picture | Wicked Engine `volumetricCloud_*` (MIT); Nubis talks | clouds that also light the scene | direct: 2.1 to 4 ms at 960x540 (Nubis 2023); spread out: about 0.5 ms [C] | large | medium |

## The best parts

### 1. One store of light in the air
**What others do.** Remix keeps, for every cell of a grid in front of the camera, light as four numbers for brightness (one for "from everywhere", three for the
direction it comes from: spherical harmonics with two bands) and two for colour, plus an age. Fog, particles, half-transparent layers, dust and dirt on glass all
read this one store (`rtx_global_volumetrics.h`, `resolve.slangh`, `composite_alpha_blend.comp.slang`, `dust_particles_vertex.vert.slang`). idTech 8 does the same
for particles, glass and everything transparent (50 MB). *Alan Wake 2* goes the other way as well: particles write their density into the fog's grid ([Remedy, REAC
2024](https://www.enginearchitecture.org/downloads/REAC_2024_Remedy.pdf)).

**What speaks against copying Remix.** Its grid hangs on the camera. Epic tried such a grid for particles and gave it up: the cells became visible, and light shook
when the camera moved. They use a grid **fixed to the world** for particles and share only the rays with the fog, which saves about a quarter. For us there is a
second reason: a mirror looks to places outside the picture [I].

**How, for us** [I]:
- Three grids, one in the other, each 40x20x40 cells of 0.25, 0.5 and 1 m, moving with the camera in whole cells and wrapping around. 96,000 cells, 1.5 MB [C].
- Each frame 8192 cells have their turn, near ones more often: `sun_and_sky` and `lamp_at` of `air_light.slang` as today, but returning light *and the direction it
  came from*. That is 49,000 rays. By the speed of our fog (1.1 billion rays a second) 0.05 ms; by the rain's cells (2048 in 0.067 ms) 0.27 ms, RTX 2000 Ada [C].
- **Reading it is the point to get right.** Two bands with our fog's forward scattering (0.6) give 2.8 where the true curve has 10 when one looks into a lamp, and
  less than nothing when looking away from it [C]. Remix softens that with a window and lives with it. Better: from the four numbers take how one-sided the light
  is, `k = |three| / (sqrt(3) * one)`, 0 to 1. Then `k * phase(g, cosine to the mean direction) + (1 - k) / 4pi`. Exact for a single lamp, exact for even light, and
  the sum over all directions stays right [C]. Between two lamps it is a guess.
- **Order of work.** (a) The four numbers in the steam's own cells: its light is turned towards the camera today, so it holds for 7 degrees of change and is 12 %
  off while walking, 4 % at rest [O]. (b) The grid. (c) The rain's cells go, streaks and splashes read the grid. (d) *Fog in mirrors:* a pass of its own after the
  paths. It knows direction and length of the mirrored ray (`mirrors.slang`, or the distance we hand to Ray Reconstruction), takes `optical_depth` exactly, looks
  into the grid at four to eight places and dims the mirrored light. (e) Particles (part 4).
- **The fog on screen stays as it is** until the grid is shown to be as good. A lamp's glow falls with the square of the distance, and cells of 25 cm blunt it.
- **Surfaces lit as if the air were clear:** one `exp(-optical_depth)` on lamp and sun light. But then the light that the air took out must come back as glow on the
  surface, or the street only gets darker; the grid's "one" number gives an estimate [I]. We left the dimming out on purpose [O], so this is the last step.
- **Things that move:** a cell belongs to a place, not to a pixel, so nothing is dragged along. What stays is lateness: cells near moving things need a shorter
  memory (see the signed change in `best-parts-light.md`, part 3).

**Files:** `air_light.slang`, `steam.*`, `rain.*`, a new `air_store.*`; mirrors in `mirrors.slang`. **Licence:** the newest shaders that fill Remix's store are
*not* MIT, they live in NVIDIA's RTXDI repository. An older, complete set without directions is MIT in the tag
[`remix-0.1.0`](https://github.com/NVIDIAGameWorks/dxvk-remix/tree/remix-0.1.0) (`volume_integrator.slangh`, `volume_lighting.slangh`). We need neither, our own
functions do the work.

**Safety.** The shaders for Remix's store carry a warning: reading it in a branch that not all threads take led to a page fault on the GPU, in a shader that also
traces rays (`volume_lighting.slangh`, RTXDI, branch `remix`). Read the store in passes without rays, or from a buffer with clamped indices, as the rain does.

**Measure first:** (a) alone, on the CPU: the steam's error while walking. **Drop** the direction if it stays above 8 %. For the grid: light through walls (cells
half inside a room). **Drop** the coarse levels if a lit room glows through a wall by more than 5 % of its light. For the fog itself: compare the lane's fog from
the grid with 256 frames of ours.

### 2. Tell Ray Reconstruction about both layers
Ray Reconstruction (RR) is told what the *puddle* looks like, and leaves 31 to 35 % of the old image of the walker in it [O]. When we gave it the calm look through
the mirror instead, with the same guides, its picture became worse (9.4 against 8.1) [O]. NVIDIA's own path tracer meets the same case and reports something we have
not tried: RR does better when the guides of the layers are **blended into one set** than when it gets the guides of one layer only. Normals, roughness and both
albedos are weighted mostly by how much light passes through each layer; depth and motion cannot be blended and come from the layer that matters most.
- **For us:** where `mirrors.slang` calls a surface smooth, follow the mirror ray once (we trace it already for its distance), read normal, roughness and albedo
  there, and blend by Fresnel's share. Files: `guides_core.slang`, `guides.*`. The path shader is not touched.
- NVIDIA calls this a field of active research, so expect a gain in one place and a loss in another.
- **Measure first:** the walker in the puddle, and the lane at rest. **Drop** it if less than a third of the trail goes, or if the picture at rest gets 2 % worse.
- **Beside it, a one-line trial:** `best-parts-light.md` keeps `pInColorBeforeTransparency` for the day when steam goes before RR. It does already: fog and steam
  are added to the picture *before* the upscaler (`model_scene.cpp`, `fog_draw`, `steam_draw`) [O], and RR is not told. Hand over the picture without them (presets
  E and F), or give them as `pInTransparencyLayer`, which is enlarged but not denoised.

### 3. Wet stones with flat, tilted tops
**Why beads:** `round_at` cuts balls out of the ground, and `wetted` leans the normal evenly from the middle of each disc to its rim [O]. That *is* a bead: every
stone shows every lamp once, at the same place. Broken stone is flat on top, stands a little askew and has a sharp edge [I].
- **How:** per stone one more random number: a tilt with a slope of up to about 0.15, constant over the inner three quarters; the lean of today only at the rim. Cut
  the circle with two or three random straight lines, so that the outline has corners.
- **Sparkle comes with it.** A flat wet top shows a lamp only when its tilt happens to fit: few stones flash, most stay dark. For that the film on a stone must be
  smoother than today's 0.30, about 0.15, and the tilt carries the rest. `seen_from_afar` adds square slopes, so the mean stays the same if both change together
  [C].
- It lies in the shared material, so the reference shows it too and can judge it. It works only as far as single stones are seen, a few metres. Beyond that one has
  to *count* facets: glints, `best-parts-light.md`, part 8. The area-light version of those papers fits our lamps better than the first one ([Kneiphof and Klein
  2024](https://arxiv.org/abs/2408.13611)), but its code carries no licence, so only the idea is free.
- **Files:** `wet.slang` (`round_at`, `wetted`, `wetted_on_average`), new references for the `wet_*` tests. **Measure first:** swim on the lane's ground. **Drop**
  the smoother film, not the flat tops, if it grows by 5 %.

### 4. Particles beside the path shader
The lesson of the thin glass: code for panes inside every path shader cost 1.3 ms, even unused [O]. Particles must not repeat that. Both path tracers I read keep
them apart: Remix and Quake II RTX have a **second ray structure** with only particles in it, and a separate ray that collects them all without stopping. Quake II
RTX mixes each hit in front of or behind what it has, by two remembered distances, instead of sorting; Remix lights them from its store, so nothing needs denoising.
- **Movement:** take Remix's `particle_system_evolve.comp.slang` (MIT, 226 lines): a ring of particles, drag, swirling noise, and collisions with last frame's
  picture of the scene. It has a birth pass and a pass that writes quads.
- **On screen:** quads at render size, lit by one look into the store, before the upscaler, handed to RR as in part 2. Sparks glow by themselves and go *after* the
  upscaler, as the streaks of rain do; nothing smears them.
- **In mirrors:** the pass of part 1 (d) shoots its one ray through the second structure. In rough reflections Remix leaves them unlit by the store; we can leave
  them out.
- **Shadows:** first only on the air: let smoke add its density to the store's cells, so light behind it gets dimmer [I]. Shadows on surfaces need the second
  structure in the shadow rays, inside the path shader. Last, and only if the registers allow it.
- **Leaves** are not particles for us: they are solid, so `moving.*` already carries them, if hundreds are cheap.
- This changes 6.7 in `dynamic-worlds.md` (one structure, chance in every ray). Its three stacked sheets remain the right test.
- **Measure first:** an empty second structure and an unused pass: more than 0.05 ms, and it is built wrongly. Then 10,000 quads. **Drop** the rays, not the
  particles, above 0.5 ms.

### 5. Drops that run, drip and dry
Three small things, none of which needs a ray:
- **On panes.** raindrop-fx is 1200 lines and does what one watches at a window: each drop has a mass, a resistance that is drawn anew every now and then, and
  slides when its weight wins; it leaves small drops behind, swallows others and keeps their momentum, and evaporates. It draws them as slopes and shows the
  *finished* picture shifted by them. For us: 600 drops per pane near the camera on the CPU, drawn after the upscaler where the rings are drawn
  (`rings_after.slang`). The shifted picture lacks what is outside it, which nobody sees in a drop of 5 mm [I]. **Drop** it if panes at an angle show the trick.
- **From roofs.** `rain_map.*` knows the distance to every roof's edge. Pick places along the edges once, give each its own beat, and draw a streak and a splash
  there with the code of `rain.slang`. Smallest effort of all, and a street in the rain is recognised by it [I].
- **Drying.** Wicked keeps one number per vertex: rain fills it quickly, it falls by 2 % a second, four times as fast on slopes. We need less: **two numbers for the
  whole scene**, how soaked and how much water stands, moved on the CPU with a time constant each. The patterns in `wetness` then turn into thresholds, and puddles
  shrink towards their deepest place. It must stand still while the reference adds up. Puddles painted into a material (roughness up to 0.1) return early in
  `wetted` and would never dry [O].
- Water that runs down *walls* as moving slopes would be smeared like the rings were. Only drawn after the upscaler, near the camera.

### 6. Waves on a grid around the camera
Remix's newest water is a height field on a square grid around the camera, fixed to the world: per cell height, speed and spray, one step of the wave equation per
1/60 s, at most four per frame, borders that swallow waves, up to 32 pushes per frame. A push takes as much water down as it raises around it. Only the pass for the
visible surface reads the slopes; everything else sees flat water. Its
[documentation](https://github.com/NVIDIAGameWorks/dxvk-remix/blob/main/documentation/WaterSimulation.md) is good, and `water_sim.comp.slang` has 208 lines.
- **For us:** 256x256 cells of 3 cm around the camera (8 m). The walker's feet push where the skin's joints meet the ground. The slopes are added to those of the
  rings (`rain_rings.slang`), so `rings=1` draws them after the upscaler, without smear.
- What the grid lacks: height (two waters above each other share waves) and walls. `rain_map.*` could tell it where a kerb is.
- **Measure first:** one step at 256x256; I expect well under 0.05 ms [I]. **Drop** it above 0.1 ms; leave out the spray at first.
- **Open water later:** waves by Fourier transform, [GodotOceanWaves](https://github.com/2Retr0/GodotOceanWaves) (MIT, well explained: spectrum for shallow water,
  foam where waves fold, several sizes laid over each other). For rays, walk along the height field at the hit as Remix does, not a new structure per frame.

### 7. A sky from small tables
Four small pictures: how much light passes (256x64), light scattered many times (32x32), the sky as seen from here (200x100) and haze over distance (32x32x32); 0.17
ms for all four on a GTX 1080, 0.14 ms to draw. The first two change only with the weather, the third with the sun.
- **For us:** the 200x100 picture feeds `environment.*`, which wants light by direction plus tables to choose from it. The tables are made on the CPU; 20,000 texels
  should be quick [I]. The sun's colour comes from the first table: Bevy's path tracer does exactly that (`bevy_solari/src/scene/sampling.wesl`). `night_sky.*` is
  added to it and takes over by itself when the sun is down.
- The reference can trace the same air slowly: Hillaire's repository has such a path tracer to compare with.
- **A sun that creeps** does not empty the memory of fog and steam: it gets shorter by as much as the light has changed (`air_memory`, `fog.cpp`), and a day in ten
  minutes turns the sun by less than what counts [O, C]. How the memory of the paths and RR take it has to be seen.
- **Measure first:** time to rebuild the tables. **Drop** the CPU way above 2 ms per change and build them on the GPU.

### 8. Clouds painted into the sky picture
Nubis, the best known clouds, took 2.1 to 4 ms in 2023, the larger number for all of 960x540
([slides](https://advances.realtimerendering.com/s2023/Nubis%20Cubed%20(Advances%202023).pdf)). The laptop has 1.5 to 2 ms left [O]. But we walk through streets,
not through clouds. So march them **into the sky's picture**, a piece per frame: 4096x1024 texels for the upper half in 64 frames are an eighth of a 960x540 picture
per frame, about 0.5 ms [C]. Then clouds light the scene, stand in puddles and need no denoiser, all by code we have. Wicked's `volumetricCloud_renderCS.hlsl` (817
lines, MIT) is the source to work from. For shadows on the ground: one low picture of how much sun passes, as Wicked makes it
(`volumetricCloud_shadow_renderCS.hlsl`). **Drop** it for the direct way once somebody flies.

## Solid glass
RTXPT does it in two steps. A pass before the paths follows the camera ray through everything perfectly smooth, by mirror and by refraction, up to three layers; the
paths then start behind the glass. Their path shader still knows glass for later bounces; ours could do without, which is what we learned to want [I]. RR gets the
blended guides of part 2, with the motion of what is seen *through* the glass. In Remix's shadow rays light goes straight through all glass; thin panes colour it,
solid glass does not, because the way through it is not known there. Light gathered by glass (caustics) stays out: the best method of 2025 needs around [50
ms](https://research.nvidia.com/labs/rtr/publication/hedstrom2025restir). So: after part 2 has shown its worth, one layer of refraction, up to four surfaces deep,
from the G-buffer [I]. Not in the table because it hangs on part 2.

## Smoke that has a body
*Smolder* ([IO Interactive, 2026](https://advances.realtimerendering.com/s2026/content/AlexanderMueller_Smolder_Siggraph26.pdf)) is the most honest talk of all:
baked smoke in blocks of 4x4x4 with 4 bits per cell, empty blocks skipped, soft shadows as four numbers per texel. Main view, without shadow maps, 1080p: 1.1 to 3.5
ms on an **RTX 3060**, 0.6 to 1.8 ms on an **RTX 5060 Ti**. Two lessons are worth more than the code (none was published): the *light* costs, not the density, so
look up light at a half or a quarter of the steps; and with DLSS the noise must differ from pixel to pixel, half-size light made trouble. With part 1 our light
would be one look into the store, which is the expensive half of their work [I]. For the first explosion, not before.

## Looked good, not for us
- **A fog grid in front of the camera** (Unreal, idTech 8, Remix, Alan Wake 2): right for rasterizers. Ours is finer per pixel, and mirrors need the world.
- **Reservoirs in the air** (Remix; [Volumetric ReSTIR](https://research.nvidia.com/publication/2021-11_Fast-Volume-Rendering)): Remix chooses among 32 candidates
  per cell. Our 8 already do for the lane; the page names no times. To be asked again with hundreds of lamps.
- **Transparent layers without sorting** (Remedy's moments, Activision's AVBOIT, SIGGRAPH 2025): for rasterizers with much glass and smoke in several sizes. Remedy
  rejected chance because of its noise; RR changes that only perhaps.
- **NanoVDB** for smoke: the author of Smolder measured too many registers and left it. We know that illness.
- **Nubis' own cloud data and Horizon's breaking waves** ([2022](https://advances.realtimerendering.com/s2022/SIGGRAPH2022-Advances-Water-Malan.pdf)): made with
  Houdini by artists. A good way for a coast, nothing for a program that builds its scenes.
- **RTXPT for particles or fog:** I found no code for either in it.
- **Wicked's wet look** (colour towards black): ours is right and theirs is not. Only its clock is of use.

## In which order
Part 3 and the dripping roofs (small, seen at once), part 2 (small, may cure the worst fault of RR), 1 (a) and 1 (b), fog in mirrors, then particles. Sky and clouds
open step 8. Waves whenever somebody walks through a puddle and it is noticed.

## Not read, and for `wanted.md`
- *Simulating Tropical Weather in 'Far Cry 6'* (GDC 2022): wet things that move, puddles, streaks on windshields. Members only
  ([vault](https://www.gdcvault.com/play/1027675/Simulating-Tropical-Weather-in-Far)). Priority medium.
- The two GDC 2024 talks on *Cyberpunk 2077* and *Alan Wake 2* already on the list would also say how shipped path tracers show particles; I found nothing public on
  that.
- Not read: Godot's and The Forge's fog, thin films and colours of oil, Ubisoft's Atmos (only press reports), talks on rain in Forza, Death Stranding and Remember
  Me.
