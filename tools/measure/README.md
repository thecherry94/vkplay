# tools/measure: is a new version calmer, faster to react, and still right?

One script for the questions that a single picture cannot answer. It compares
*variants*: folders with the programs of a release build, each with settings if
wanted. Python 3.9 and Pillow, Windows and Linux; results go to `build/measure`.

    python tools/measure/measure.py selftest
    python tools/measure/measure.py same swim shadow trails truth time --old ../before/build/release
    python tools/measure/measure.py swim shadow --view street wind --upscaler 1 2 --variant plain=build/release:denoise_steps=59

Everything but `selftest` and `mask` needs the graphics card. All programs are
started through `tools/run/card.py`: one at a time, with a time limit and a look
at the driver's log afterwards. The first failure ends the series; that is on purpose.
All steps with two variants and one upscaler take about half an hour.

| Step | Question | How | Good is |
|---|---|---|---|
| `same` | Is a change without effect where it should have none? | four flights through the court, where nothing moves, compared byte by byte | `the same, bit for bit` |
| `swim` | Does noise crawl over walls and water? | two films with other random numbers differ by noise alone; means of 8 x 8 pixels, their change from frame to frame, in steps of 255. With the walker in the picture also apart for where they change it, and elsewhere. To be trusted only where the camera stands still (`lamps neon bar passer wind`) | small. 5 % more is just about measurable |
| `shadow` | Is light late? | somebody walks past the bar. The reference says where their shadow was 15 frames ago and is no more, and where it has come. There a film is compared with the same moment held still, in per cent of the change | 0 % missing; 100 %: nothing of it has arrived |
| `trails` | Do moving things leave pale copies in mirrors? | `trails.cmake` in the puddle, only where `puddle_mask.png` is white | few per cent left |
| `truth` | Are the puddles right, and as soft as the water is rough? | against the reference with 4000 paths per pixel | the error; `mean light off` near 0 |
| `time` | What does it cost? | 1920x1080, 200 frames, three times in turns, the middle of the medians | |

**Reference pictures** are made by the first run of `shadow` and `truth` and used again. After any
change to the scenes, the materials or the path tracer they are wrong: `--again`. For `shadow`
these are four pictures with 2000 paths per pixel (the lane with the walker and without, `night_alley_walker.gltf` and
`night_alley_moving.gltf`, 7.5 and 7.75 seconds after the start) and four of base colours alone, which tell where the figure is.
`places.png` beside them shows what is judged: white where the shadow has gone, grey where it has come. Look at it before
believing a number.

`puddle_mask.png` is white where the walker, or anything else that moves, was seen in the puddle between 4 and
4.75 seconds. The step `mask` makes it on the CPU; needed after a change of the figure or of the pose.

**Numbers to compare with** (RTX 2000 Ada, 2026-12-23, 640x360, `shadow`: how much of the change is missing after 15 frames):

| | shadow gone (light +17.5 %) | shadow come (-14.8 %) |
|---|---|---|
| our denoiser and our upscaler | 67 % | 82 % |
| our denoiser and DLSS | 80 % | 102 % |
| Ray Reconstruction | 46 % | 111 % |

The same on an RTX 3080, without and with `--variant on=<folder>:moving_shadows=1`:

| | gone, off | on | come, off | on |
|---|---|---|---|---|
| our denoiser and our upscaler | 66 % | 18 % | 81 % | 25 % |
| our denoiser and DLSS | 80 % | 19 % | 102 % | 27 % |
| Ray Reconstruction | 44 % | 19 % | 113 % | 31 % |

How that works: the book, "Shadows on time". What was tried and lost: `docs/superpowers/research/changed-light.md`.
`--set view=18` shows the share of the light alone.

`live.py` tells what a compute shader has to remember, during each ray and where it is most, with the line of the source; no graphics
card needed. Good for finding the place and for comparing two versions; what the driver makes of it says `vkplay --shader-stats`:

    slangc src/base/shaders/realtime_paths.slang -target spirv -profile spirv_1_6 -fvk-use-entrypoint-name -matrix-layout-column-major -g1 -o paths.spv
    python tools/measure/live.py paths.spv cs_paths 65902 --what

The number is the sum of the features, as in the log. In the Linux container slangc is `build/linux-release/_deps/slang-src/bin/slangc`. Test: `live_values`
(mistakes 282 to 284), on `live_test.slang`, which is small enough to count by hand.

`passes.py` says where the time of a frame goes, pass by pass, for two or more builds or settings that take turns. Its views are the
scenes as `show.sh` shows them, among them the whole walk through the lane. Use it to judge a change that should save time:

    python tools/measure/passes.py before=<folder of the old build> now=build/release --view walk court --quality 1 3

With `--write` it keeps the times of one build in a file. The book's map of a frame ("The rest of the frame") is drawn from one: after a change to the order of
the passes or their times, measure `tools/book/frame_lane.json` anew (the command is at the top of `passes.py`), then run `tools/book/make_diagrams.py`.

`wet.py` in this folder asks the same of wet surfaces and splashes, and compares with the reference, since drops sparkle in every film alike.
Its options are at its top.
`glass.py` does the same for thin glass: soundness from harmless to demanding, stills, and the lane with panes beside the lane without.

`water.py` does it for drops on window panes and water that drips from edges: soundness, and each part on and off in turns.

Without a GPU: `realtime_on_cpu --noise N` gives `swim` for small pictures, and `--late N` what `shadow` asks; see the top of its source.
`tools/films` compares films with the reference frame by frame; use it for changes of the paths themselves.

`copies.py` puts one of our scenes there 1, 4, 16 and 64 times and prints one table of what grows: loading, memory on the card by kind, time per pass, and the
time of the processor. Read it after every change that goes through all objects. RTX 3080, 2026-12-24: 6.68, 7.00, 7.20, 7.18 ms per frame
(book, "A town out of one street").

`opening.py` says how long somebody waits before the first picture, step by step, for builds that take turns: everything in its cache, with shaders the driver has never
seen, or with new textures as well (book, "Opening quickly"). `opening_times` beside the program does the processor's part of it without a card,
with a checksum of what each step makes. Compare those after every change to loading: they must stay the same.

    python tools/measure/opening.py before=<folder of the old build> now=build/release --scene lane lanes --start second shaders

`limits.py` asks something else: is every scene of `show` still within its time at 2560x1440? Run it before a push.
