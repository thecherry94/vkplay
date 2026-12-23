# Glass: thin panes

Status: steps 1 to 5 are built and tested on the CPU, on the branch `glass`. On a GPU validation is clean and the pictures are right; its cost was too high and
has to be taken again (point 3 below). Nothing is
merged into `next`. **To go on, read "Where this stands" at the end first.** The design is of 2026-12-23. The points marked *code* are where
the code asked for something else than the first plan.

## What a pane is

Thin, flat, clear: light goes straight on, nothing bends, nothing blurs. With F the share one face reflects
(Fresnel, exact and not Schlick's fit; index `ior`, usually 1.5), both faces and all bounces between them give

    mirrors = 2 F / (1 + F)        passes = (1 - mirrors) * tint

*Code:* worked out for each half of the light (polarisation) and then averaged. One mean F for both makes a pane mirror up to 8.4 % too much.
Straight on, 7.7 % and 92.3 %. A pane has no front and no back. It does not glow.

Files: `KHR_materials_transmission` without a texture on something that is not metal. The tint is the base colour with its
texture, `ior` comes from `KHR_materials_ior`. `KHR_materials_volume`: a warning, and drawn thin. A
factor below 0.5, a transmission texture, holes (`MASK`) or emission: opaque as before, with a warning. `alphaMode: BLEND` alone stays opaque.
Solid glass comes later. For it the material has room (`ior` is stored), and nothing else is prepared.

## In the scene

- **The loader splits** a mesh with both kinds of parts into two meshes and two placed nodes, panes in the second. Then
  a whole object of the acceleration structure is pane or not, and the rest of the engine (moving, skins, numbering) needs to know nothing.
- **Instance mask**: 1 = everything else, 2 = panes. All rays ask for 1 unless they say otherwise, so they never touch a pane.
  Panes are not opaque to the hardware, and their geometry is marked so that no candidate is reported twice: a pane counted twice would darken twice.
- A ray passes at most **8 panes**. The ninth is a wall.

## The reference (both path tracers)

At a pane chance decides: with probability `mirrors` the path is thrown back, by a white, smooth metal with the pane's
roughness, else it goes on, times the tint. The probability is the share, so nothing has to be weighted. *Code:* this way sun,
lamps and sky in the pane need no code of their own, since that metal gets its light like all others. Passing is no
bounce. For weighing lamps against chance, the ray still starts where it was last scattered, not at the pane. Shadow rays multiply by `passes` per pane.

Exact answers: a floor in the sun under a pane; one tinted pane in white light, `mirrors + passes`; two panes before a glowing wall,
`(1 - m) / (1 + m)`; the furnace, white; a lamp behind a pane, integrated on a grid.

## Real time

- The G-buffer leaves panes out. *Code:* they are **found by a ray** from the eye that sees only panes and ends at the
  G-buffer's depth, not drawn. One search gives the nearest pane and the product of all that light passes, in any order, without
  sorting, and it runs in our tests without a GPU. It is asked only inside the rectangles that the panes' boxes cover on the screen.
- *Code:* **the pane takes the mirror's place** in its pixel (`cs_mirrors`, the images `mirror_*`). Our denoiser already follows such
  pictures by the distance of what is seen in them. It is told of a pane by the sign of a number it
  reads anyway, since all its 32 bindings are taken. All light of the surface behind, diffuse and mirrored, shares the diffuse image there.
- In the pane: one ray, then glow, sun, and one shared ray for sky and lamp. Light that bounced further is asked for only by chance, with twice the share that the pane mirrors.
- `seen = passes * behind + mirrors * mirrored`, in `realtime_compose`. Only the nearest pane mirrors.
- *Code:* later rays do not follow what panes throw back. For light from everywhere (sky, bounced light) a pane therefore takes only its tint,
  as if it mirrored what is as bright as what it keeps out; sun and lamps lose the exact share. The panes behind the nearest
  one that the eye looks through follow the same rule.
- Ray Reconstruction gets the sum. *Code:* depth, normals and mirror distance stay those of the surface behind, all three, as its guide asks
  (3.4.1: consistent), and the two albedos are blended: `passes * behind`, plus `mirrors` in the specular one.
- `renderer=0` goes on drawing panes as opaque plates that throw shadows.

**Order:** paths, denoiser, **glass**, fog and steam, upscaler, rings, rain. Glass comes before the fog because fog is laid over what
is behind the pane as far as that is away; in front of the pane that is right, and rooms behind panes are shallow. It comes
before the upscaler because its edges and its noise need smoothing. Rain falls in front of it, and the height map keeps it out of rooms.

## Cost

No panes: the shaders are compiled without them (a feature bit), no image, no pass, the same picture bit for bit. With panes in
the lane at 1920x1080, Ray Reconstruction, quality 1: at most 0.4 ms.

## Mistakes

190 one face instead of two; 191 the light that passes is not reduced by what is mirrored; 192 no tint; 193 shadow rays stop at panes;
194 lamps weighed from the pane; 195 mirrored light added without taking it from behind; 196 the mirror picture sticks to the pane; 197 later rays forget panes.

## Steps

1. Loader, masks, checks. 2. Reference and exact answers. 3. Real-time rays. 4. What the eye sees, denoiser, Ray Reconstruction. 5. The lane. 6. Measuring, chapter 6.5.

## Where this stands

Written on 2026-12-23 for whoever goes on, on another machine, without the conversation this came from.

### Done

| Step | State |
|---|---|
| 1 Loader, masks, checks | done, tested |
| 2 Both reference path tracers | done, tested against exact answers and each other |
| 3 Real-time rays | done, tested on the CPU |
| 4 What the eye sees, denoiser, guides for Ray Reconstruction | done; denoiser tested on the CPU, the guides ran on a GPU without complaints |
| 5 The lane | done: shop window, vending machine, three house windows |
| 6 Measuring on the GPU | right, but 1.7 to 2.0 ms where 0.4 are allowed: point 3 of "What comes next" |

The chapter is `docs/book/05-real-time/15-glass.md` (beside mirrors and rain, not in part 6). It ends its *Checking it* with a **GAP**: what is still to be measured.

The tests that need no GPU, in a build folder:

    ctest -R "^(model_features|accel_plan|pane_areas|path_plan)$"                 # loader, structures, rectangles, budget
    ctest -R "^reference_.*(panes|glass)"                                         # exact answers; the double-precision tracer
    ctest -R "^path_cpu_reference_(panes|glass|break_19)"                         # the shader against that
    ctest -R "^glass_cpu_"                                                        # real time

Look at the list with `-N` first; none of these may start `vkplay`. Numbers seen: the exact answers are met within 0.04 to 0.3 %, less than
the noise. At night the two path tracers differ by 0.12 % +- 0.08 % (lamps chosen) and 0.10 % +- 0.10 % (lamps by chance) with
8192 paths. The unfiltered mean in real time is 3.0 % darker than the reference by day and 9 % by night, see below.

**Without glass nothing changes.** Pictures of scenes without panes are the same bit for bit as at the commit 96baeee, where the branch
began. To repeat that: check out 96baeee somewhere else, build `path_on_cpu` and `realtime_on_cpu` there and here (release), then

    cmake -DBASE=<that checkout> -P scripts/same-pictures.cmake

It takes the models from there, because the lane has changed here. (Seen with thirteen such pictures, before the script existed; three of them again with the script.)

**After `next` was merged** (wet surfaces): 147 of 147 tests passed that have to do with glass, wet surfaces, rain, rings, the lane, the
structures and the book (`tools/run/suite.py build/release cpu -R ...`), and all fourteen pictures of `same-pictures` are those of `next` 0ab557a, bit for bit.
Glass that stands in the rain shows what the reference shows.

**What was run before that**, on Windows: 534 of the 697 tests that need no GPU, all passed. Not run: 81 `realtime_cpu_*`, 77 `path_cpu_*` and 5
`moving_cpu_*` of scenes without glass, whose shaders give the same bits as before. Run them once after merging. Release and debug build; on Linux
the branch has not been built.

### What comes next, in this order

1. **Merge.** `next` as of 2026-12-23, 11:15, is in this branch: wet surfaces, splashes, Linux. Not in it is `changed-light`, which changes
   `denoiser.*`, `taa*` and `realtime_paths.*` as this does. Never merge the lane's `.gltf` and `.bin` files by hand: take the tools' side of both and
   run `make_night_alley assets/models/night_alley`. All three files belong together.
2. **The tests on a GPU.** `python tools/measure/glass.py` has run on the RTX 2000 Ada on 2026-12-23: all 20 validation runs clean, no driver events,
   the pictures right. Once more with the boxes of point 3: all clean again. Then:

       python tools/run/suite.py <build> gpu -R "^(gpu_accel|shader_capabilities)"
       python tools/run/suite.py <build> gpu -R "^glass_gpu_"
       python tools/run/suite.py <build> gpu -R "^pathtrace_(panes|panes_metal|glass|glass_night)(_is_right)?$"

   And the old ones for `renderer=2`, `realtime_gpu_*`: the descriptor set has one binding more (24 of at most 32), the push constants 8 bytes more.
3. **The cost.** The limit is 0.4 ms at 1920x1080. Measured, median of three, with panes / without, in ms:

   | | paths | frame |
   |---|---|---|
   | lane, Ray Reconstruction quality 1 | 7.50 / 5.94 | 14.18 / 12.89 |
   | lane, our denoiser | 8.16 / 6.53 | 12.63 / 11.04 |
   | shop, Ray Reconstruction | 7.40 / not taken | 14.02 / not taken |

   So 1.3 to 1.6 ms, and not from the panes in the picture (`cs_panes`) but from every later ray: a second search after each hit, and shadow rays that
   stopped at panes. **Since then** a ray looks for panes only if its way crosses one of at most eight boxes around them (`pane_boxes` in `panes.cpp`,
   `near_pane` in `realtime_paths.slang`), and shadow rays ask for solid things as ever. On the CPU the lane needs 5.07 rays per pixel, 4.07 without that of the eye;
   it was 7.45, and is 4.01 without glass. The pictures are the same bit for bit.

   **With the boxes it is no faster, although hardly any ray is asked for** (`tools/measure/glass.py time`, median of three, with panes / without):

   | | paths | frame |
   |---|---|---|
   | lane, Ray Reconstruction quality 1 | 7.85 / 5.83 | 14.48 / 12.75 |
   | lane, our denoiser | 8.46 / 6.48 | 12.87 / 10.97 |
   | shop, Ray Reconstruction | 7.71 / 5.72 | 14.38 / 12.57 |
   | shop, our denoiser | 8.02 / 6.15 | 12.33 / 10.43 |

   So it is not the rays. It is the code: `panes_between` with its ray query, the triangle and the material it reads, stands in the shader of every
   path, and a GPU keeps registers for the largest thing a shader *might* do. Proven by compiling `realtime_paths.slang` without it, place by place
   (the still lane, Ray Reconstruction quality 1, "paths" in ms, median of three, the picture's own panes still there):

   | the code looks for panes | paths |
   |---|---|
   | after each hit and on shadow rays (as it is) | 6.99 |
   | on shadow rays only (`reaching`) | 6.29 |
   | after each hit only (`arriving_light`, `look_in_mirror`) | 5.87 |
   | nowhere: only the eye sees panes | 5.69 |
   | the same lane without glass | 5.40 |

   **What to do, in this order.** (a) No search in these places at all: the panes of a scene are few, flat and mostly without a texture. Put them into the frame
   data as parallelograms (corner, two edges, tint, index), as the boxes are now, and intersect the ray with them by arithmetic; a few dot products need
   no ray query and no material. Panes that are no parallelograms, or have a texture: their mean tint, or the old way in a shader of its own. (b) If that is
   not enough, move the question out of `cs_paths`: write down the few pixels whose rays cross a box, and ask for those in a pass of its own (`vkCmdDispatchIndirect`, as
   the rings do). (c) A smaller `panes_between` for light alone, without the nearest hit. The limit stays 0.4 ms, and what the eye sees takes 0.3 of it.
4. **Look at films** of the lane, with our denoiser and with Ray Reconstruction (`tools/films/films.py`; its `truth` of the lane must be made anew).
   Ray Reconstruction gets blended albedos, and depth, normals and mirror distance of the surface behind. If mirrored pictures drag or
   blur in windows, its guide (3.4.8) says what else to try: give it those three from the pane, but then all three.
5. Fill the GAP in the chapter, and add to `CLAUDE.md` what is proposed below.

### What the code does not show

- **The pane pretends to be a mirror.** In its pixel, `mirror_*` and `specular_light` hold what is seen in the pane, and `diffuse_light` holds *all* light of
  the surface behind. `specular_light.a` is negative there: minus the distance to the pane. The denoiser learns of panes
  from that sign alone, and marks them in its guide with a roughness of -1, because its 32 bindings are all in use.
- **`LightSignals::pane` has two meanings.** Alpha above 0: there is a pane. Alpha 0: rgb is the colour that tinted panes give the sun on this surface.
- **Glass has no field of its own in the stored material.** Wet surfaces took the last 16 bits. A pane is never metal, so `metallic` holds minus its index of refraction.
  Whoever reads `metallic` must clamp it, as all three readers do. Shared numbers: feature bit 16384 (wet 8192), instance flag 64 (moves 16, bends 32), mistakes 190-198.
- **Rain leaves panes dry**, in all renderers: no film of water, no drops, no rings on one that lies flat. What the pane mirrors is wet, and so is what is
  behind it, unless a roof is above. The map of heights takes panes for roofs, so it is dry below one that lies flat, and splashes land on it.
- **Panes must have `NO_DUPLICATE_ANY_HIT_INVOCATION`** in the structure. The hardware may otherwise report a triangle twice, and a pane
  would darken twice. And they must never get opacity micromaps, or the hardware would take them for walls without asking.
- The stand-in for rays on the CPU (`src/scenes/model/cpu/raytrace.slang`) has the same functions as `shaders/raytrace.slang`. Change both.
- `realtime_on_cpu.cpp` and its like hand images to the shaders in the order in which slangc lists the globals. After adding one, look at `struct GlobalParams` in the
  generated `*_on_cpu.cpp`: the order is that of declaration in the shader, and a wrong one shows as nonsense, not as an error.
- **The sun in a smooth pane** makes a patch of light on a wall that paths hardly ever find, and then with enormous weight. Therefore the panes in
  `glass.gltf` have a roughness of 0.2. `panes.gltf` has the smooth ones, without sun where that matters.
- The night room is 9 % too dark in real time mostly because the lamp stands under a hood of glass, and because its panes are rough, which real
  time does not show. If lamps too lost only the tint, it would be 4.4 %. But a lamp behind a single window would then be 8 % too bright.

### Tried or considered, and dropped

- **One mean F for both halves of the light**, as in the first plan: simpler, but wrong by up to 8.4 %.
- **Drawing panes with the rasterizer:** needs sorting or two passes and another shader for the material, and could not have been tested without a GPU.
  If finding them by rays turns out too slow, this is the way: the depth to test against is there.
- **The exact share for every pane and every ray:** glass boxes got black rims, and everything behind windows was up to 20 % too dark.
- **Panes that show their picture by chance**, one of several per frame: more noise, for a case that is rare.
- **An additional image for the denoiser:** no binding left.
- **Drops on panes:** `wetted` could be asked in `cs_panes`, where the pane's surface is known. But then they would only mirror otherwise, and what one sees
  through a drop is what makes it a drop. Not begun.
- **Solid glass**, frosted glass in real time, panes that glow: not begun. `ior` is stored per material.

### Lines for CLAUDE.md, once this is merged

- Thin glass (`KHR_materials_transmission`): `glass.slang`, `panes.*`. Panes have an instance mask of their own (`kPanes`); rays see them only if they ask.
  `renderer=0` draws them as plates. `pane_boxes=0`: every ray looks for panes, for comparing. Mistakes 190-198.
- `python tools/measure/glass.py`: glass on the card, soundness, stills, cost.
- `cmake -DBASE=<checkout before> -P scripts/same-pictures.cmake`: does a change leave other scenes alone, bit for bit? No GPU needed.
- Known gaps: the list "What is missing" in the chapter on glass. And in the list of step 2, transmission is no longer among what is "named but not drawn".
