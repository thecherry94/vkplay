# A map of the program

You can read this book without ever opening the source beside it. If you want
to walk through the program yourself, or change something in it, this page
says where things are. Come back to it when you have met the words.

## From the command line to the picture

{{diagram: diagrams/program-map.svg}}

1. `src/main.cpp` reads the options, looks up the scene by its name in
   `src/scenes/scenes.cpp`, and hands both to `app_run`.
2. `src/base/app.cpp` opens the GPU (`gpu.cpp`) and, if somebody is to watch, a
   window with its [swapchain](../00-foundation/04-frames-and-swapchain.md). It passes on
   every `--set name=value`, then calls the scene's `create`. That is where
   models are loaded and shaders are made ready. All of this happens once.
3. Then one of two loops runs. With a window it is `main_loop` in the same file,
   and `presenter.cpp` does the waiting. For a screenshot or a measurement it is
   the one in `headless.cpp`, [without a
   window](../02-real-scenes/01-without-a-window.md).
4. Both call `record_frame`, again in `app.cpp`. It works out the camera's matrices,
   gets the image ready, and asks the scene to `draw`. What a scene is told and what
   it has to do is written down in {{file: src/base/scene.h}}
5. The scene records its commands. `triangle_scene.cpp` does everything by
   itself, in less than a hundred lines. `model_scene.cpp` is long, but does
   little by itself: it calls one module after the other, those beside it and those of `src/base`, in
   the order in which the picture is made. Begin with its `draw`, which is one page and tells the whole
   story; what it calls follows below it in the same order.
6. The panel is drawn over the result (`ui.cpp`). `presenter.cpp` copies it to
   the window, or `display_image.cpp` reads it back after the last frame and
   `image_io.cpp` writes the file.

## How to read a module

Nearly everything in `src/base` comes in pairs, a header and a source file, and
many have a shader beside them: `tonemap.h`, `tonemap.cpp`, `shaders/tonemap.slang`.
Begin with the header. Its comments say what the thing is for, what it needs
and what it leaves behind. The functions are usually named alike: `..._create`
makes what lasts, `..._draw` records the work of a frame, `..._destroy` cleans up.

A shader is compiled when the program is built and becomes a file of the same name
in the folder `shaders` beside the program. The C++ side asks for it by that name when it
makes a [pipeline](../01-interactive-core/05-pipelines.md). What both sides must agree on,
such as the layout of a structure, is written twice, and a comment at each says
where the other one is.

Tests of a module are in `src/base/tests`, those of a scene in its own folder, and
those of the program as a whole in the `CMakeLists.txt` at the top.

## What is in which folder

| Folder | What |
|---|---|
| `src/base` | the foundation: GPU, window, camera, models, light, everything two scenes could share |
| `src/base/shaders` | the shaders that belong to it, and pieces that other shaders import |
| `src/base/reference` | a second [path tracer](../04-path-tracing/03-proving-it-right.md), slow and simple, that judges the first |
| `src/scenes` | one folder for each scene, with its shaders and tests |
| `tools` | programs that write our models and textures, look at models, measure, and make films and this book |
| `assets` | models and textures; what may not be passed on is downloaded into `assets/downloaded` |
| `tests`, `benchmarks` | scripts that judge a run of the program, reference pictures, committed measurements |
| `scripts`, `cmake`, `docker` | building, on Windows and on Linux |
| `docs/book` | the text you are reading |

## Where to begin if you want to change something

| You want to | Begin in | It is explained in |
|---|---|---|
| change how a surface is lit, the simplest case | `src/scenes/shapes/shapes.slang` | [First light](../01-interactive-core/08-simple-lighting.md) |
| change what a material does with light | `src/base/shaders/pbr.slang` | [Physically based materials](../02-real-scenes/02-physically-based-materials.md) |
| give the picture another look | `src/base/shaders/tonemap.slang` | [HDR and tone mapping](../02-real-scenes/04-hdr-and-tone-mapping.md) |
| see a number of a surface as a colour | `debug_view` in `src/scenes/model/lighting.slang` | [The G-buffer](../03-first-rays/02-g-buffer.md) |
| follow light in another way | `trace_path` in `src/base/shaders/pathtrace.slang` | [Following light](../04-path-tracing/02-following-light.md) |
| have a new switch or slider | the table in `src/scenes/model/model_settings.cpp`, then `model_panel.cpp` beside it | [A panel on screen](../01-interactive-core/09-debug-ui.md) |
| put a new object into the test scene | `tools/make_test_model.cpp` | [One table for all textures](../02-real-scenes/06-one-table-for-all-textures.md) |
| draw a scene of your own | a copy of `src/scenes/triangle` | below |

**A scene of your own** takes four steps. Copy the folder and rename what is in it, the tests as well. Add
the folder in `src/scenes/CMakeLists.txt`. Add one line to the list in
`src/scenes/scenes.cpp`. Build, and start the program with `--scene` and the new name.

Whatever you change, look at the picture before and after, and run the tests that
have the name of the thing in theirs. Several of them will fail if you change a
formula. That is what they are for: they know what the picture should be, and you have
just decided that it should be something else.
