# Frames and the swapchain

## Why

A window shows a sequence of images. The GPU works asynchronously: the
program records commands and submits them, and the GPU carries them out
some time later. Between the two sits the question this chapter answers:
who may touch which image when, and what happens when the window changes
size or disappears.

Getting this wrong does not give a wrong picture. It gives a program that
works on one machine and flickers, stalls or crashes on another.

## The idea

The **swapchain** is a small set of images owned by the window system.
Per frame the program borrows one (*acquire*), fills it, and hands it
back to be shown (*present*).

To keep the CPU from waiting on the GPU, two frames may be in progress at
once (**frames in flight**). Each has its own command buffer and its own
synchronisation objects, so recording frame N+1 never disturbs frame N,
which the GPU may still be executing.

Three kinds of object order the work:

- A **fence** lets the CPU wait for the GPU: "frame slot 0 is finished,
  its command buffer may be reused".
- A **semaphore** orders GPU work against other GPU or window-system
  work: "do not write to the swapchain image before it has really been
  acquired", "do not present before rendering has finished".
- A **barrier** inside a command buffer orders uses of one image and
  changes its layout: "the copy out of this image must finish before it
  is drawn into again".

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
3. Reset the fence and the command pool, record the frame.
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

**Present mode** is FIFO (vsync): always available, no tearing, and the
frame rate is capped at the display's. Performance measurement will need
an uncapped mode later.

**Formats.** The swapchain prefers an 8-bit sRGB format so that the copy
from our sRGB offscreen image is a plain copy of values.

## In our code

What each frame in flight owns:

{{code: src/base/presenter.h#frame-slot}}

One frame, start to finish:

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
(a later addition, see the chapter on the panel), resizes to 800×600,
then to 1600×900, minimises for half a second, restores, and closes. It
fails if the script gets stuck, if fewer than 150 frames were shown, or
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

## Further reading

- Vulkan specification, chapters "Window System Integration" and
  "Synchronization and Cache Control"
- Khronos, "Understanding Vulkan Synchronization":
  <https://www.khronos.org/blog/understanding-vulkan-synchronization>
- Vulkan Guide, "Swapchain Semaphore Reuse":
  <https://docs.vulkan.org/guide/latest/swapchain_semaphore_reuse.html>
