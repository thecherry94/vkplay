# Frames and the swapchain

## Why

The [triangle](03-first-triangle.md) was one picture. A window shows a
sequence of them, and three parties work on it at the same time. The program
records commands into a command buffer and submits it to the queue. The GPU
carries the commands out some time later. And the display fetches a new
picture at its own steady rate, say every 16.7 milliseconds. Between them sits
the question this chapter answers: who may touch which image when, and what
happens when the window changes size or disappears.

Getting this wrong does not give a wrong picture. It gives a program that
works on one machine and flickers, stalls or crashes on another.

## The idea

The **swapchain** is a small set of images owned by the window system.
Per frame the program borrows one (*acquire*), fills it, and hands it
back to be shown (*present*).

To keep the CPU from waiting on the GPU, two frames may be in progress at
once (**frames in flight**). Each has its own command buffer and its own
synchronisation objects, together called a **frame slot**, so recording
frame N+1 never disturbs frame N, which the GPU may still be executing.

{{diagram: diagrams/frame-timeline.svg}}

The times are invented, 6 ms to record and 15 ms to draw, but the order
follows from the rules. If CPU and GPU took turns, a frame would need 21
ms, and the display, which asks for one every 16.7 ms, would now and then
have to show the same picture twice. Overlapped, the GPU finishes one every
15 ms. The price is visible too: frame 2 uses slot 0 again, so the CPU
cannot record it before the GPU has finished frame 0. And a picture is
seen a good while after it was recorded; [Even
motion](../02-real-scenes/08-even-motion.md) comes back to that.

Two kinds of object order the work:

- A **fence** lets the CPU wait for the GPU: "frame slot 0 is finished,
  its command buffer may be reused".
- A **semaphore** orders GPU work against other GPU or window-system
  work: "do not write to the swapchain image before it has really been
  acquired", "do not present before rendering has finished".

What the GPU does within a frame has to be ordered as well, by barriers. They have
the [next chapter](05-synchronisation.md) to themselves.

The scene does not draw into the swapchain image. It draws into our own
offscreen image, which is then scaled onto the swapchain image. That
keeps the scene independent of the window's size and format, and it is
the image a screenshot reads.

## The details

**One frame**, in order:

1. Wait for this slot's fence (the frame that used the slot two frames
   ago has finished).
2. Acquire a swapchain image; the slot's *acquired* semaphore will signal
   when it is really ours.
3. Reset the fence and the command pool, from which the slot's command
   buffer takes its memory, and record the frame.
4. Submit: wait for *acquired*, signal the image's *present-ready*
   semaphore, signal the fence when done.
5. Present, waiting for *present-ready*.

**The fence is reset only after a successful acquire.** If acquiring
fails because the swapchain is out of date, the frame is abandoned. Had
the fence been reset first, nothing would ever signal it again and the
next wait on this slot would hang forever.

**Present semaphores belong to swapchain images, not to frame slots.** A
semaphore passed to present may stay in use until that same image is
acquired again. With one per frame slot it can be reused while the
window system still holds it. One per swapchain image avoids that.

**Resizing.** When the window size changes, the swapchain becomes *out of
date* (must be rebuilt) or *suboptimal* (still works, should be rebuilt).
Rebuilding passes the old swapchain to the new one's creation, then waits
for the GPU to go idle before destroying the old one, because frames in
flight may still use its images.

**Minimised.** A minimised window has size 0×0 and a swapchain cannot be
created for it. The presenter stays "stale" and the loop waits for events
instead of spinning.

**Present mode** is FIFO, better known as vsync: finished pictures wait in line,
and the display takes one at each refresh. It is always available, never shows
half of one picture and half of the next, and the
frame rate is capped at the display's. (`--present mailbox` or `immediate`
asks for another one, where the driver has it.) To measure performance we [leave the
window out](../02-real-scenes/01-without-a-window.md) instead.

**Formats.** The swapchain prefers an 8-bit sRGB format so that the copy
from our sRGB offscreen image is a plain copy of values.

## In our code

What each frame in flight owns:

{{code: src/base/presenter.h#frame-slot}}

One frame, start to finish. The first of the three functions was added
later and is explained in [Even motion](../02-real-scenes/08-even-motion.md):

{{code: src/base/presenter.cpp#frame}}

Scaling the offscreen image onto the swapchain image:

{{code: src/base/presenter.cpp#blit}}

Rebuilding when the window changed:

{{code: src/base/presenter.cpp#prepare}}

The swapchain itself: size, creation, retiring the old one:

{{code: src/base/swapchain.cpp#extent}}

{{code: src/base/swapchain.cpp#create-info}}

{{code: src/base/swapchain.cpp#retire-old}}

The loop that drives it:

{{code: src/base/app.cpp#main-loop}}

## Checking it

Resizing cannot be seen in a screenshot, so there is a second scripted
mode:

    build/debug/vkplay.exe --validate --selftest

opens a visible window, shows 30 frames, hides the UI panel for 30 more
(a later addition, see [the chapter on the
panel](../01-interactive-core/09-debug-ui.md#what-went-wrong)), resizes to 800×600,
then to 1600×900, minimises for half a second, restores, and closes. (Under
Wayland on Linux a program cannot bring its minimised window back, so there it
does not minimise.) It fails if the script gets stuck, if fewer than 150 frames were shown, or
if validation reported anything. The script:

{{file: src/base/selftest.cpp}}

## What went wrong

**The self-test proves less than it seems to.** It asserts the number of
frames and that every phase was reached, not that the swapchain really
had the new size in each phase or that a minimised window was ever seen.
The log shows the sizes (1280×720 → 800×600 → 1600×900) and they were
right when read by eye, but a test that only a person completes is not
finished. This is still open.

**A stale flag that was never set.** While reorganising the code, the
presenter's "must rebuild" flag was found not to be set at the start of a
rebuild that then stopped early because the window had become minimised.
The frame after that would have used a swapchain of the wrong size.
Nothing had failed yet; it was found by reading.

## Try it yourself

**1. Who waits for whom?** The CPU prepares a frame while the GPU still draws the one before. The table that is printed says how long the GPU takes for a frame, and `x.json` holds
two more numbers: `processor_ms_per_frame`, the work of the CPU, and `wall_ms_per_frame`, the time from one frame to the next. What must the third be if they work at the same time,
and what if they took turns? Try it with a scene that keeps the GPU busy:

    vkplay --model assets/models/night_alley/night_alley.gltf \
        --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0 \
        --camera 0.1,1.15,4.9,0,-4 --size 1920x1080 --frames 300 --set renderer=2 \
        --set upscaler=3 --set quality=1 --benchmark x.json

### Answers

**1.** The larger of the two if they work side by side, and their sum if they take turns. Here the GPU, an RTX 3080, took 6.79 ms and the CPU 0.54, and it was 6.97 from
one frame to the next, not 7.33. That is what the second frame in flight is for.

## Further reading

- Vulkan specification, chapters "Window System Integration" and
  "Synchronization and Cache Control"
- Khronos, "Understanding Vulkan Synchronization":
  <https://www.khronos.org/blog/understanding-vulkan-synchronization>
- Vulkan Guide, "Swapchain Semaphore Reuse":
  <https://docs.vulkan.org/guide/latest/swapchain_semaphore_reuse.html>
