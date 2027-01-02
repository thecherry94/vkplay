# Contents

## Before you start

1. [Foreword](00-front/01-foreword.md)
2. [How to read this book](00-front/02-how-to-read.md)
3. [A map of the program](00-front/03-a-map-of-the-program.md)

## Part 0 — Foundation

{{figure: figures/00-triangle.png}}

1. [The loop: build, render, look](00-foundation/01-the-loop.md)
2. [Instance, GPU and device](00-foundation/02-instance-and-device.md)
3. [The first triangle](00-foundation/03-first-triangle.md)
4. [Frames and the swapchain](00-foundation/04-frames-and-swapchain.md)
5. [Synchronisation](00-foundation/05-synchronisation.md)
6. [Validation as a test](00-foundation/06-validation-as-a-test.md)

## Part 1 — Interactive core

{{figure: figures/01-shapes-start.png}}

1. [The camera](01-interactive-core/01-camera.md)
2. [Projection and reversed depth](01-interactive-core/02-projection-reversed-z.md)
3. [Meshes](01-interactive-core/03-meshes.md)
4. [The depth buffer](01-interactive-core/04-depth-buffer.md)
5. [Pipelines](01-interactive-core/05-pipelines.md)
6. [Textures and mipmaps](01-interactive-core/06-textures-and-mipmaps.md)
7. [Getting data to shaders](01-interactive-core/07-binding-data.md)
8. [First light](01-interactive-core/08-simple-lighting.md)
9. [A panel on screen, a hand on the camera](01-interactive-core/09-debug-ui.md)

## Part 2 — Real scenes

{{figure: figures/02-test-scene.png}}

1. [Rendering without a window](02-real-scenes/01-without-a-window.md)
2. [Physically based materials](02-real-scenes/02-physically-based-materials.md)
3. [Normal maps and occlusion](02-real-scenes/03-normal-maps-and-occlusion.md)
4. [HDR and tone mapping](02-real-scenes/04-hdr-and-tone-mapping.md)
5. [Loading a real scene](02-real-scenes/05-loading-gltf.md)
6. [One table for all textures](02-real-scenes/06-one-table-for-all-textures.md)
7. [Measuring the GPU](02-real-scenes/07-measuring.md)
8. [Even motion](02-real-scenes/08-even-motion.md)
9. [Drawing only what is in view](02-real-scenes/09-view-culling.md)
10. [Real scenes, measured](02-real-scenes/10-a-real-scene.md)
11. [Lean scene data](02-real-scenes/11-lean-scene-data.md)

## Part 3 — First rays

{{figure: figures/03-shadows.png}}

1. [Acceleration structures](03-first-rays/01-acceleration-structures.md)
2. [The G-buffer](03-first-rays/02-g-buffer.md)
3. [Shadows by ray](03-first-rays/03-shadows-by-ray.md)
4. [Proving a picture right](03-first-rays/04-proving-a-picture-right.md)
5. [Round things from few triangles](03-first-rays/05-round-things-from-few-triangles.md)

## Part 4 — Path tracing

{{figure: figures/04-room.png}}

1. [Light from everywhere](04-path-tracing/01-light-from-everywhere.md)
2. [Following light](04-path-tracing/02-following-light.md)
3. [Proving it right](04-path-tracing/03-proving-it-right.md)

## Part 5 — Real time

{{figure: figures/05-court.png}}

1. [Motion and history](05-real-time/01-motion-and-history.md)
2. [How a GPU runs a shader](05-real-time/02-how-a-gpu-runs-a-shader.md)
3. [Faster paths](05-real-time/03-faster-paths.md)
4. [One path per pixel](05-real-time/04-real-time-paths.md)
5. [From noise to a picture](05-real-time/05-denoising.md)
6. [Judging moving pictures](05-real-time/06-judging-moving-pictures.md)
7. [A network that removes noise](05-real-time/07-ray-reconstruction.md)
8. [Choosing lamps](05-real-time/08-choosing-lamps.md)
9. [Reservoirs](05-real-time/09-reservoirs.md)
10. [One ray for all lights](05-real-time/10-one-ray-for-all-lights.md)
11. [Looking through mirrors](05-real-time/11-mirrors.md)
12. [Through the lens](05-real-time/12-through-the-lens.md)
13. [Tone by area](05-real-time/13-tone-by-area.md)
14. [Displays that shine](05-real-time/14-displays-that-shine.md)

## Part 5b — Air, fire, water, glass

{{figure: figures/05-rain.png}}

1. [A street at night](05b-air-fire-water-glass/01-a-street-at-night.md)
2. [Light in the air](05b-air-fire-water-glass/02-light-in-the-air.md)
3. [Steam](05b-air-fire-water-glass/03-steam.md)
4. [Rain](05b-air-fire-water-glass/04-rain.md)
5. [Wet things](05b-air-fire-water-glass/05-wet.md)
6. [Used things](05b-air-fire-water-glass/06-used-things.md)
7. [Fire and sparks](05b-air-fire-water-glass/07-fire-and-sparks.md)
8. [Glass](05b-air-fire-water-glass/08-glass.md)
9. [Water that runs](05b-air-fire-water-glass/09-water-that-runs.md)
10. [Water one looks into](05b-air-fire-water-glass/10-water-one-looks-into.md)
11. [Glass that bends](05b-air-fire-water-glass/11-glass-that-bends.md)
12. [Light through leaves](05b-air-fire-water-glass/12-light-through-leaves.md)
13. [The rest of the frame](05b-air-fire-water-glass/13-the-rest-of-the-frame.md)
14. [A lake](05b-air-fire-water-glass/14-a-lake.md)

## Part 6 — Moving worlds

{{figure: figures/06-four-moments.png}}

1. [Things that move](06-moving-worlds/01-things-that-move.md)
2. [The past of moving things](06-moving-worlds/02-the-past-of-moving-things.md)
3. [Shadows on time](06-moving-worlds/03-shadows-on-time.md)
4. [Skins](06-moving-worlds/04-skins.md)
5. [Somebody walks](06-moving-worlds/05-somebody-walks.md)
6. [A street full of people](06-moving-worlds/06-a-street-full-of-people.md)
7. [Faces that live](06-moving-worlds/07-faces.md)
8. [Clothes with folds](06-moving-worlds/08-clothes-with-folds.md)
9. [Somebody in the way](06-moving-worlds/09-somebody-in-the-way.md)
10. [Wind over land](06-moving-worlds/10-wind-over-land.md)
11. [Things that come and go](06-moving-worlds/11-things-that-come-and-go.md)
12. [Lamps that come and go](06-moving-worlds/12-lamps-that-come-and-go.md)

## Part 7 — Large worlds

{{figure: figures/07-town.png}}

1. [A town out of one street](07-large-worlds/01-a-town-out-of-one-street.md)
2. [Opening quickly](07-large-worlds/02-opening-quickly.md)
3. [A town of parts](07-large-worlds/03-a-town-of-parts.md)
4. [Open land](07-large-worlds/04-open-land.md)
5. [Lighter triangles](07-large-worlds/05-lighter-triangles.md)
6. [A hamlet one can walk into](07-large-worlds/06-a-hamlet.md)
7. [A world out of several files](07-large-worlds/07-a-world-out-of-several-files.md)
8. [Where a town ends](07-large-worlds/08-where-a-town-ends.md)
9. [Small things](07-large-worlds/09-small-things.md)
10. [Textures by distance](07-large-worlds/10-textures-by-distance.md)
11. [Meshes that arrive](07-large-worlds/11-meshes-that-arrive.md)
12. [What grows follows whoever walks](07-large-worlds/12-what-grows-follows-whoever-walks.md)

## Part 8 — The sky

{{figure: figures/08-clouds.png}}

1. [The colour of the hour](08-sky/01-the-colour-of-the-hour.md)
2. [Where the land ends](08-sky/02-where-the-land-ends.md)
3. [Clouds in the picture of the sky](08-sky/03-clouds-in-the-picture-of-the-sky.md)
4. [Air before the hills](08-sky/04-air-before-the-hills.md)

## Part 9 — In the world

{{figure: figures/09-on-foot.png}}

1. [On foot](09-in-the-world/01-on-foot.md)

## Part 10 — A game

{{figure: figures/10-fight.png}}

1. [A world that steps](10-a-game/01-a-world-that-steps.md)
2. [Rules that tell what happened](10-a-game/02-rules-that-tell-what-happened.md)
3. [Pilots](10-a-game/03-pilots.md)
4. [A middle that travels](10-a-game/04-a-middle-that-travels.md)
5. [Effects without memory](10-a-game/05-effects-without-memory.md)
6. [Space around a ship](10-a-game/06-space-around-a-ship.md)
7. [Sounds at places](10-a-game/07-sounds-at-places.md)
8. [A ship out of a script](10-a-game/08-a-ship-out-of-a-script.md)
9. [Worlds that grow](10-a-game/09-worlds-that-grow.md)
10. [Faster than light, by hand](10-a-game/10-faster-than-light-by-hand.md)
11. [A mine out of formulas](10-a-game/11-a-mine-out-of-formulas.md)
12. [Torn out of it](10-a-game/12-torn-out-of-it.md)
13. [A lane with others in it](10-a-game/13-a-lane-with-others-in-it.md)
14. [A ship that is half done](10-a-game/14-a-ship-that-is-half-done.md)
15. [A rock with holes in it](10-a-game/15-a-rock-with-holes-in-it.md)
16. [Nobody is safe in there](10-a-game/16-nobody-is-safe-in-there.md)
17. [A voice nobody understands](10-a-game/17-a-voice-nobody-understands.md)
18. [A place that is there when you are](10-a-game/18-a-place-that-is-there-when-you-are.md)
19. [Everybody is on his way](10-a-game/19-everybody-is-on-his-way.md)
20. [They know who you are](10-a-game/20-they-know-who-you-are.md)
21. [A hall with air in it](10-a-game/21-a-hall-with-air-in-it.md)
22. [Something to do](10-a-game/22-something-to-do.md)
23. [Cockpit glass](10-a-game/23-cockpit-glass.md)
24. [Weapons out](10-a-game/24-weapons-out.md)
25. [What a ship is made of](10-a-game/25-what-a-ship-is-made-of.md)
26. [A place to sit](10-a-game/26-a-place-to-sit.md)
27. [Where the power goes](10-a-game/27-where-the-power-goes.md)
28. [A ship with others on it](10-a-game/28-a-ship-with-others-on-it.md)
29. [Another way to fly](10-a-game/29-another-way-to-fly.md)
30. [The hall below the pad](10-a-game/30-the-hall-below-the-pad.md)
31. [A corvette of one's own](10-a-game/31-a-corvette-of-ones-own.md)
32. [A purse for raiders](10-a-game/32-a-purse-for-raiders.md)
33. [The first night](10-a-game/33-the-first-night.md)
34. [The next ship](10-a-game/34-the-next-ship.md)
35. [Ships out of flat planes](10-a-game/35-ships-out-of-flat-planes.md)
36. [A ship that looks built](10-a-game/36-a-ship-that-looks-built.md)
37. [A room for each ship](10-a-game/37-a-room-for-each-ship.md)
38. [The flying tank](10-a-game/38-the-flying-tank.md)
39. [A ship that turns](10-a-game/39-a-ship-that-turns.md)
40. [Every weapon its own door](10-a-game/40-every-weapon-its-own-door.md)
41. [Ships made of light](10-a-game/41-ships-made-of-light.md)
42. [Three looks](10-a-game/42-three-looks.md)
43. [Armour that ends](10-a-game/43-armour-that-ends.md)
44. [Room for two wishes](10-a-game/44-room-for-two-wishes.md)
45. [A seat beside the engine](10-a-game/45-a-seat-beside-the-engine.md)
