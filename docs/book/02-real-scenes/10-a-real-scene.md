# Real scenes, measured

## Why

A test scene made by us contains only what we thought of. Models made by
artists contain the rest: odd textures, sheets with two sides, thousands
of pieces. And only a scene of real size says whether the renderer is
fast.

## The idea

Khronos, the organisation behind glTF and Vulkan, maintains a collection
of sample models. Three are used here:

- **Metal-Rough Spheres**: a chart. Smooth to rough from left to right,
  non-metal to metal from bottom to top.
- **Damaged Helmet**: one object using every kind of texture, from
  scratched metal to glowing displays.
- **Sponza**: the courtyard of a palace, 262 267 triangles, 103 objects,
  25 materials, 69 textures. The standard test scene of computer graphics
  for twenty years.

## The details

**Not in our repository.** Their licences differ, and not all allow
passing the files on. A script downloads them at a fixed revision and
compares checksums. Tests that need them are reported as disabled when
they are missing. For the same reason this chapter shows only the chart;
the commands for the others are below.

**A baseline.** One [benchmark](07-measuring.md) result is committed. A
comparison script reports the difference per pass and fails above 15 %. It
refuses to compare different GPUs, builds, models, settings, cameras or sizes.
The one in the repository is from the day step 3 was finished: Sponza in 1.25 ms,
a ray for the sun's shadow in every pixel included.

## In our code

{{file: scripts/fetch-models.cmake}}

{{file: scripts/benchmark-compare.cmake}}

## Checking it

{{figure: figures/02-metal-rough-spheres.png}}

"Metal-Rough Spheres" from the glTF Sample Assets, by Analytical
Graphics, Inc., licensed CC BY 4.0. The picture is from step 2. The rough metals
at the upper right are
[brighter](02-physically-based-materials.md#light-that-meets-several-facets) today.

    cmake -P scripts/fetch-models.cmake
    build/debug/vkplay.exe --model assets/downloaded/MetalRoughSpheres/glTF/MetalRoughSpheres.gltf --size 960x540 --camera 0,0,17,0,0 --screenshot docs/book/figures/02-metal-rough-spheres.png
    build/debug/vkplay.exe --model assets/downloaded/DamagedHelmet/glTF/DamagedHelmet.gltf --camera 2.2,0.6,1.8,50,-10 --screenshot helmet.png
    build/debug/vkplay.exe --model assets/downloaded/Sponza/glTF/Sponza.gltf --screenshot sponza.png

**Speed.** Sponza from its start view at 1920×1080, release build, GPU
time per frame at the end of step 2, median:

| GPU | frame | of which tone mapping |
|-----|-------|------|
| NVIDIA RTX 2000 Ada (laptop) | 0.91 to 0.94 ms | 0.05 ms |
| Intel Arc Pro (integrated) | 2.35 ms | |

Sixty frames per second allow 16.6 ms. The remaining fifteen are the
budget for everything that makes light behave like light: shadows,
bounces, reflections.

**Two GPUs, one picture.** The same Sponza view on both differs by 0.46
of 255 on average; 0.05 % of the pixels differ by more than 20, at edges.

**What is missing in the picture** is plain to see: no shadows. Sunlight
passes through walls and lights the ground under the arches. That is
where [ray tracing](../03-first-rays/01-acceleration-structures.md) begins.

## What went wrong

**The comparison compared a helmet with a palace.** The first result
files recorded the scene as "model" but not which one. Measured against
Sponza's baseline, the helmet was reported as "90 % faster". The file
name, the settings and the kind of build are now part of the result.

**A decision came late:** pictures of the helmet and of Sponza were already
made for this chapter when their licences were read. The helmet's is partly
non-commercial and Sponza's terms could not be found where its licence file
points. They were left out.

## Further reading

- glTF Sample Assets: <https://github.com/KhronosGroup/glTF-Sample-Assets>
- Morgan McGuire's Computer Graphics Archive: <https://casual-effects.com/data/>
