# Validation as a test

## Why

Vulkan drivers do not check what they are told. Break a rule and the
result is undefined: usually the picture is fine on the machine at hand,
and wrong on another vendor's GPU, or after a driver update, or once a
month.

The checking is done by separate *validation layers* that sit between
the program and the driver during development. They only help if their
messages cannot be overlooked. A message scrolling past in a console is
overlooked.

## The idea

Turn validation messages into a test result. The program counts the
errors the layers report and, if there was at least one, exits with code
3, whatever the picture looks like. In a debug build every test that starts
the program runs with validation on.

Then prove that this safety net works, because a net that silently
reports nothing looks exactly like a program without mistakes.

## The details

**Getting the messages.** With the `VK_EXT_debug_utils` extension the
program registers a callback that receives every message with a severity
(warning, error) and a type (general, validation, performance). All are
written to the log with the prefix `vulkan:` and the message's identifier.

**What counts.** Only messages that are both *error* severity and
*validation* type. The Vulkan loader also reports errors through the same
callback, for example about a broken layer installed by some other
software; that is not a mistake in our program and must not fail it.

**Found while recording.** Many mistakes are noticed while a frame's
commands are still being recorded. Such a frame is not sent to the GPU, for
[a reason](../03-first-rays/01-acceleration-structures.md#what-went-wrong) that
part 3 tells. A picture is then missing, so the run ends with exit code 1, and
the message is in the log.

**The callback must exist.** If creating the callback fails, the program
stops. Carrying on would mean a run in which every message is lost and
which therefore looks clean.

**Messages during instance creation.** The callback is registered after
the instance exists. To also hear about problems while creating it, the
same callback description is attached to the instance creation call.

**Synchronisation validation is off by default.** The standard checks
look at each call by itself. Whether two uses of a buffer or image are
properly ordered (the subject of the [previous
chapter](05-synchronisation.md)) is checked by a
separate, more expensive part that has to be switched on, through the
`VK_EXT_layer_settings` extension and the setting `validate_sync`.

**What it still does not look at** is what shaders do. (This part is about a
kind of work that begins in [part
3](../03-first-rays/01-acceleration-structures.md#the-details): shaders that
calculate without drawing. Starting such a shader is a *dispatch*, and a pass
made of such work is a *compute pass*. Come back when you have met them.) Copies, clears and drawing name the images they
touch, but a shader may read and write any pixel of an image that is bound, or none, and the layer cannot know which. Its
setting `syncval_shader_accesses_heuristic` makes it assume the worst: that each dispatch touches every pixel of whatever its
shader mentions. Then it notices a missing barrier between two compute passes. It also objects to dispatches that write
*different* pixels of one image side by side, which we do on purpose. `--validate-shaders` switches the
setting on and leaves these objections out. Buffers that a shader reaches by their
[address](../02-real-scenes/06-one-table-for-all-textures.md#the-details) nobody watches even so.

**Testing the net.** `--inject-error validation` sends a fake validation
error through the callback. `--inject-error sync` records two copies into
the same bytes of a buffer with nothing ordering them: each call is legal
alone, only synchronisation validation objects. Both runs must end with
exit code 3.

**When validation runs.** Always in Debug builds if the layers are
installed; in any build with `--validate`, which fails if they are not.

## In our code

The callback, and what it counts:

{{code: src/base/gpu.cpp#debug-callback}}

Registering it, and refusing to run without it:

{{code: src/base/gpu.cpp#messenger}}

Switching on synchronisation validation:

{{code: src/base/gpu.cpp#sync-validation}}

What is left out with `--validate-shaders`:

{{code: src/base/gpu.cpp#side-by-side-writes}}

The deliberate offences (`many` is explained [below](#what-went-wrong)):

{{code: src/base/gpu.cpp#inject-error}}

From count to exit code:

{{code: src/base/app.cpp#exit-codes}}

The tests that keep the net itself tested:

{{code: CMakeLists.txt#self-check-tests}}

## Checking it

    build/debug/vkplay.exe --validate --inject-error sync --list-gpus
    echo $LASTEXITCODE        # 3

The log shows the hazard with its identifier
(`SYNC-HAZARD-WRITE-AFTER-WRITE`).

## What went wrong

All of these came from independent reviews of finished work, not from a
failing run. That is the point of the chapter: the net looked
fine.

**Nothing proved that a validation error fails the run.** The counting
code existed and every test passed, but no test had ever made the count
non-zero. A typo in the severity check would have gone unnoticed
indefinitely. Fix: `--inject-error validation` and a test expecting exit
code 3. The test was written first and seen failing with exit code 0.

**Synchronisation validation was not on.** The [barriers around the
triangle](05-synchronisation.md) had been "validated" by a layer
configuration that does not look at them. Fix: the layer setting, and a test
whose offence only synchronisation validation can see. Seen failing (exit code
0), then passing (exit code 3).

**It was on, and saw nothing of the compute passes.** For three days we believed that `--validate` would report a barrier that is
missing between two of them, and the rules for work on the graphics card said so. Then somebody took one out on purpose, between the paths and the pass that
puts the picture together from them, and the run ended with exit code 0. The layer had been silent about shaders all the time.
`--validate-shaders` found the missing barrier in the first frame (`READ_AFTER_WRITE`, five images), and nothing else
in four ways to light the night lane. The tests are `waiting_gpu_*`.

**The test looked for the wrong text.** The first version of that test
searched the output for `SYNC-HAZARD`. The layer puts that identifier in
a separate field (`pMessageIdName`); the message text itself says
"WRITE_AFTER_WRITE hazard detected". The test now matches that, and the
log prints the identifier as well.

**Silent after ten.** The layer reports the same kind of message ten times and
then no more, unless it is told otherwise. Of 20 offences committed on purpose,
10 were counted. That did not matter as long as the first one failed the run.
It began to matter with NVIDIA's Ray Reconstruction (part 5), whose own
synchronisation mistakes are logged but not counted: about five changes of the
quality would have used up the ten, and a mistake of ours of the same kind would
have passed. `enable_message_limit` is off now, and `--inject-error many`
expects all 20.

## Try it yourself

**1. What does it cost to be watched?** Measure the same scene as it is, then with `--validate`, then with `--validate-shaders`. Will the GPU get slower, or the CPU, or both?
Look at `frame` in the table, and at `processor_ms_per_frame` in `x.json`.

    vkplay --model assets/models/night_alley/night_alley.gltf \
        --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0 \
        --camera 0.1,1.15,4.9,0,-4 --size 1280x720 --frames 100 --set renderer=2 --benchmark x.json

**2. Who sees it?** With `break=341` a barrier between two compute passes is missing: one reads images that the other is still writing. Run this with `--validate`, and then with
`--validate-shaders` in its place. Which exit codes do you expect?

    vkplay --model assets/models/night_alley/night_alley.gltf --size 640x360 --frames 3 \
        --set renderer=2 --set denoise=0 --set fog=0.1 --set break=341 --validate --screenshot x.png

### Answers

**1.** The GPU does the same work as before, 4.1 to 4.3 ms on an RTX 3080. The CPU needs 13 ms for each frame instead of 0.4, and 16 with `--validate-shaders`: every
call is checked before the driver gets it. That is why validation is for tests, and why times are measured without it.

**2.** 0, and then 1. `--validate` does not look at what shaders read and write, so to it all is well. A test that relied on it would guard nothing here.

## Further reading

- Validation layer overview:
  <https://github.com/KhronosGroup/Vulkan-ValidationLayers/blob/main/docs/README.md>
- Synchronisation validation:
  <https://github.com/KhronosGroup/Vulkan-ValidationLayers/blob/main/docs/syncval_usage.md>
- `VK_EXT_debug_utils` and `VK_EXT_layer_settings` in the Vulkan specification
