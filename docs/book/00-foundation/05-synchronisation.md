# Synchronisation

## Why

The GPU begins our commands in the order in which they were recorded. It
does not finish them in that order, and it does not finish one before it
begins the next. First draw a triangle, then copy the picture to the window:
the copy may start while half of the triangle is missing.

Nothing in Vulkan prevents this unless the program asks for it. Forgetting to
ask is the mistake that is hardest to find, because on the machine at hand the
picture is usually right. The GPU just happens to be done in time.

## The idea

**Beginning is not finishing.** A GPU is many units that work at the same
time. A command passes through some of them, one after the other, and each such
step is called a **stage**. A triangle goes through the vertex shader, the
fragment shader and the *colour output*, which puts the results into the image.
A copy has a single stage of its own. As soon as a unit is free it takes the
next command, whoever that belongs to. This is what makes a GPU fast, and why
order has to be asked for.

**Finished is not seen.** Every unit has a cache, a small and quick memory of
its own between itself and the GPU's large one. What it writes lies there
first. A second unit that reads the same pixel looks into the large memory, or
into its own cache, where an older value may lie. So a wait alone is not enough.
Two things must happen besides:

- What was written is carried out to where others can get at it: it is made
  **available**.
- The reader lets go of old values and fetches the new ones: what was written
  becomes **visible** to that reader.

A **barrier** is a command that asks for all of this at once.
Everything of one kind that was recorded before it must be finished, and what
that wrote available. Only then may anything of another kind that comes after
it begin, and to that the writes are visible. If an image is involved, the
barrier can also change its [layout](03-first-triangle.md#the-details) on the
way.

{{diagram: diagrams/barrier.svg}}

The times are invented, the order follows from the rules. In the upper half
the copy starts right after the triangle and takes pixels that nobody has written
yet. In the lower half it waits for the colour output, and for nothing else. The
dark bars are the barriers: caches are written out, the image is rearranged.

Look at the second triangle. Its vertices and fragments are calculated
while the first picture is still being copied, because they do not touch the
image. Only its colour output has to wait. That is what stages are for: whoever
names as little as is needed lets the rest go on.

## The details

**Three ways to wait.** They differ in who waits, and for whom:

| | Who waits | For whom | In our frame |
|---|---|---|---|
| Fence | the CPU | the GPU, until it has finished what was submitted together | before a [frame slot](04-frames-and-swapchain.md#the-idea) is used again |
| Semaphore | the GPU, or the display | the window system, or another queue | until the window's image is ours; until it can be shown |
| Barrier | later commands | earlier commands in the same queue | between drawing and copying |

A fence is also what keeps the CPU from [writing into a buffer that the GPU
still reads](../01-interactive-core/07-binding-data.md#the-details).

**One barrier, word by word.** After the triangle has been drawn,
`display_image_end_frame` records this one. The names are Vulkan's without their
prefixes:

| Asked for | Ours says | Which means |
|---|---|---|
| source stage | `COLOR_ATTACHMENT_OUTPUT` | wait until earlier drawing is through its colour output |
| source access | `COLOR_ATTACHMENT_WRITE` | make available what it wrote there |
| destination stage | `ALL_TRANSFER` | hold back later copies, and only those |
| destination access | `TRANSFER_READ` | make the pixels visible to what they read |
| old layout | `COLOR_ATTACHMENT_OPTIMAL` | so the pixels are arranged now |
| new layout | `TRANSFER_SRC_OPTIMAL` | so a copy wants them |

The layout changes in the middle, after the writes are available and before
the copy looks. Two rules help with the stages. A source stage includes the stages before it: when
the colour output is done, so are the shaders that fed it. And a
destination stage includes those after it. (That goes for the waiting. An access
counts only together with a stage that is named.)

**The one before the triangle** is read the same way. It waits for the *last*
frame's copy (`ALL_TRANSFER`) and holds back the colour output. The copy only
read. Reading leaves nothing behind that others would have to see, so here the wait
is all that counts, and the access that is named there has no effect. The old
layout is `UNDEFINED`. That says: the old picture is not needed. It saves the
GPU the work of keeping it. Said by mistake, it throws away a picture that
somebody still wanted.

**It reaches back beyond its own command buffer**, to everything that was
submitted to the queue before. That is why the frame that is drawn now can wait
for the copy of the last one without a semaphore.

**Two waits must meet.** The image of the window becomes ours when the
*acquired* semaphore says so. The [submission](04-frames-and-swapchain.md#in-our-code) makes the stage
`ALL_TRANSFER` wait for it. The first barrier for that image names `ALL_TRANSFER`
as its source, although we have never copied anything into this image before. It is
there to hook onto that wait. Without a common stage the layout could change
while the display still shows the image.

**Barriers without an image.** A barrier can also speak of all memory at once.
It then has stages and accesses, but no layouts. Our [compute
passes](../03-first-rays/01-acceleration-structures.md#the-details) keep their
images in one layout for good, `GENERAL`, in which they can be read and
written, and share one such barrier: `compute_barrier` in
{{file: src/base/compute_images.cpp}}

**When the CPU reads.** A fence says that the GPU has finished. It does not
say that the CPU sees the result. For that the last command is a barrier whose
destination is the stage `HOST`, Vulkan's name for the CPU. The other direction
needs nothing: what the CPU has written before a submission is visible to the
GPU.

**What it costs.** While something waits, units stand idle. Small passes one
after the other lose the most. A path traced picture in 20 pieces had [20
waits](../05-real-time/03-faster-paths.md#the-details) where one is enough, and
three passes that need nothing of each other took 0.53 ms in turn and 0.28 ms
[side by side](../05b-air-fire-water-glass/12-the-rest-of-the-frame.md#the-details). So a
barrier belongs where somebody reads what somebody else has written, and nowhere else.
Neither mistake shows in the picture. One too few is a matter of luck, one too many
only costs time.

**Who notices a missing one?** Validation, as far as it can see. The [next
chapter](06-validation-as-a-test.md#the-details) explains the switches:

| | Copies, clears, drawing into images | What compute shaders do with images | Buffers behind [addresses](../02-real-scenes/06-one-table-for-all-textures.md#the-details) |
|---|---|---|---|
| Validation as it comes | no | no | no |
| `--validate` | yes | no | no |
| `--validate-shaders` | yes | yes | no |

In the last column there is only care, and tests that leave a barrier out on
purpose to see whether anybody complains.

## In our code

Filling in the structure, the same for every barrier around a whole image:

{{file: src/base/vk_util.cpp}}

The two barriers of this chapter:

{{code: src/base/display_image.cpp#frame-barriers}}

The one that meets a semaphore is the first in `record_blit_to_swapchain`, listed in
[Frames and the swapchain](04-frames-and-swapchain.md#in-our-code). A loop that is mostly
barriers makes the [mip levels](../01-interactive-core/06-textures-and-mipmaps.md#in-our-code)
of a texture.

## Checking it

    build/debug/vkplay.exe --validate --inject-error sync --list-gpus

copies twice into the same bytes with nothing between. The log names the
hazard, `WRITE_AFTER_WRITE`, and the exit code is 3. The test
`sync_validation_enabled` demands both. `waiting_gpu_break_341` leaves out a barrier
between two compute passes, `waiting_gpu_break_366` one between building a
[search structure](../03-first-rays/01-acceleration-structures.md) and searching
it. With `--validate-shaders` both are refused before they reach the GPU.

## What went wrong

**Three wrong barriers, and every test passed.** They were put in on purpose
while the [G-buffer](../03-first-rays/02-g-buffer.md#what-went-wrong) was
tested: one waited for the wrong stage, one did not name the write, one did not wait
for the frame before. The pictures were right and validation was silent. It took
two days until we knew [why](06-validation-as-a-test.md#what-went-wrong).

**Right by the specification, black on one GPU.** The barrier between our
compute passes once named exactly what was meant, storage writes and then
reads. On Intel's GPU a pass that followed one with rays still saw the values of
the last frame, and [steam was black](../05b-air-fire-water-glass/03-steam.md#what-went-wrong). With "any
access" at the same place it is right. A narrow barrier is only as good as the driver
that reads it.

**Two that were missing, found by writing this chapter.** We compared our code
with the paragraph about the CPU above. The paths' counters had their
barrier to `HOST`. The two functions that bring pictures and buffers back,
`display_image_read_pixels` and `buffer_read`, wait for the fence and then
simply read. Every screenshot of every test has gone through them, none was
ever wrong, and validation has never said a word. Now both have their barrier.
No test of ours can tell the difference, and none ever could: here only
reading helps.

## Try it yourself

**1. Two copies.** This copies 64 bytes into a buffer, and at once 64 bytes into the same buffer again. What does the log
complain about? And which four things would a barrier between the two copies have to name?

    vkplay --validate --inject-error sync --list-gpus

**2. A barrier that waits for nobody.** In `display_image_end_frame`, listed above, write `VK_PIPELINE_STAGE_2_NONE, 0` in place of
the colour output and what it wrote. The change of layout stays. Will the triangle be damaged? Will validation notice? Decide first,
then build and run both:

    vkplay --scene triangle --screenshot x.png
    vkplay --scene triangle --screenshot x.png --validate

(`git checkout src/base/display_image.cpp` takes it back.)

**3. Sixty-eight waits or one.** The [path tracer](../04-path-tracing/02-following-light.md) of part 4 sends a picture of this size off in
68 pieces that need nothing of each other. With `fast_bands=0` a barrier stands behind each piece, with `fast_bands=1` only behind the last. What
will that do to the time? Look at the line `paths` in the table that is printed, and then run it again with `fast_bands=1`:

    vkplay --model assets/models/test_scene.gltf --size 1920x1080 --frames 60 \
        --set renderer=1 --set fast=1 --set bounces=16 --set fast_bands=0 --benchmark x.json

Ask the same of a room, in which paths go from wall to wall and are much longer: `--model assets/models/path_scene.gltf --camera 0,1.5,3.5,0,0`.

### Answers

**1.** `WRITE_AFTER_WRITE`: both write the same bytes, and nothing says which comes last. The barrier has to name the stage `COPY` with the access
`TRANSFER_WRITE` as its source, and the same two as its destination.

**2.** The picture is the same file as before. With `--validate` the frame is refused before the GPU gets it, and the exit code is 1. The message is
worth a second look: it does not speak of the copy, but of the change of layout, which is a write of its own and collides with the triangle's.

**3.** On an RTX 3080 1.6 to 1.8 ms with 68 waits and 0.5 to 0.6 with one. In the room it is 7.5 and 3.1. A wait does not cost anything by itself. It costs what
the GPU could have done meanwhile: at the end of each piece a few last paths are still on their way, and everybody else stands idle.

## Further reading

- Vulkan specification, "Synchronization and Cache Control":
  <https://docs.vulkan.org/spec/latest/chapters/synchronization.html>
- Vulkan Guide, "Synchronization Examples", the usual cases to look up:
  <https://docs.vulkan.org/guide/latest/synchronization_examples.html>
- Hans-Kristian Arntzen, "Yet another blog explaining Vulkan synchronization",
  2019:
  <https://themaister.net/blog/2019/08/14/yet-another-blog-explaining-vulkan-synchronization/>
- Matt Pettineo, "Breaking Down Barriers", 2018, what the hardware does:
  <https://therealmjp.github.io/posts/breaking-down-barriers-part-1-whats-a-barrier/>
