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
5. [Synchronisation](00-foundation/06-synchronisation.md)
5. [Validation as a test](00-foundation/05-validation-as-a-test.md)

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

## Part 4 — Path tracing

{{figure: figures/04-room.png}}

1. [Light from everywhere](04-path-tracing/01-light-from-everywhere.md)
2. [Following light](04-path-tracing/02-following-light.md)
3. [Proving it right](04-path-tracing/03-proving-it-right.md)

## Part 5 — Real time

{{figure: figures/05-court.png}}

1. [Motion and history](05-real-time/01-motion-and-history.md)
2. [How a GPU runs a shader](05-real-time/23-how-a-gpu-runs-a-shader.md)
2. [Faster paths](05-real-time/02-faster-paths.md)
3. [One path per pixel](05-real-time/03-real-time-paths.md)
4. [From noise to a picture](05-real-time/04-denoising.md)
5. [Judging moving pictures](05-real-time/24-judging-moving-pictures.md)
5. [A network that removes noise](05-real-time/05-ray-reconstruction.md)
6. [Choosing lamps](05-real-time/06-choosing-lamps.md)
7. [Reservoirs](05-real-time/25-reservoirs.md)
7. [One ray for all lights](05-real-time/07-one-ray-for-all-lights.md)
8. [Looking through mirrors](05-real-time/08-mirrors.md)
9. [Through the lens](05-real-time/09-through-the-lens.md)
10. [A street at night](05-real-time/10-a-street-at-night.md)
11. [Light in the air](05-real-time/11-light-in-the-air.md)
12. [Steam](05-real-time/12-steam.md)
13. [Rain](05-real-time/13-rain.md)
14. [Wet things](05-real-time/14-wet.md)
15. [Glass](05-real-time/15-glass.md)
16. [Shadows on time](05-real-time/16-shadows-on-time.md)
17. [Water that runs](05-real-time/18-water-that-runs.md)
18. [The rest of the frame](05-real-time/19-the-rest-of-the-frame.md)
19. [Water one looks into](05-real-time/20-water-one-looks-into.md)
20. [Glass that bends](05-real-time/21-glass-that-bends.md)
21. [Light through leaves](05-real-time/22-light-through-leaves.md)

## Part 6 — Moving worlds

{{figure: figures/06-four-moments.png}}

1. [Things that move](06-moving-worlds/01-things-that-move.md)
2. [The past of moving things](06-moving-worlds/02-the-past-of-moving-things.md)
3. [Skins](06-moving-worlds/03-skins.md)
4. [Somebody walks](06-moving-worlds/04-somebody-walks.md)
5. [Fire and sparks](06-moving-worlds/05-fire-and-sparks.md)
6. [A street full of people](06-moving-worlds/06-a-street-full-of-people.md)
7. [Wind over land](06-moving-worlds/07-wind-over-land.md)

## Part 7 — Large worlds

{{figure: figures/07-town.png}}

1. [A town out of one street](07-large-worlds/01-a-town-out-of-one-street.md)
2. [Opening quickly](07-large-worlds/02-opening-quickly.md)
3. [A town of parts](07-large-worlds/03-a-town-of-parts.md)
4. [Open land](07-large-worlds/04-open-land.md)

## Part 8 — The sky

{{figure: figures/08-clouds.png}}

1. [The colour of the hour](08-sky/01-the-colour-of-the-hour.md)
2. [Where the land ends](08-sky/02-where-the-land-ends.md)
3. [Clouds in the picture of the sky](08-sky/03-clouds-in-the-picture-of-the-sky.md)
4. [Air before the hills](08-sky/04-air-before-the-hills.md)

## Part 9 — In the world

{{figure: figures/09-on-foot.png}}

1. [On foot](09-in-the-world/01-on-foot.md)
