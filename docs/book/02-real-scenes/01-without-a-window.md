# Rendering without a window

## Why

Until now a [screenshot](../00-foundation/01-the-loop.md) was taken by opening
an invisible window, presenting frames to it, and saving the last one. That
ties a picture to things it does not need: a desktop session, a window system
willing to present to a window nobody sees, and the display's refresh rate.
The last one hurts most. Presenting waits for the display, so 1200 frames take
20 seconds on a 60 Hz screen however fast the GPU is. Speed cannot be
[measured](07-measuring.md) that way, and a path tracer that needs a thousand
frames for one picture would be unusable.

## The idea

A window is only one possible destination for a finished frame. Our
scenes already draw into an image of our own, which is copied to the
window afterwards. Leave the copy out and nothing about the frame
changes. What remains is a loop that records commands, submits them, and
waits only when it would otherwise overtake the GPU.

## The details

**What drops out.** No window system is initialised, no surface (Vulkan's
side of a window) and no swapchain is created, the swapchain extension is not enabled, and the
GPU is not asked whether it can present. A GPU without any display
support would do.

**What stays.** Two [frames in
flight](../00-foundation/04-frames-and-swapchain.md), each with its own
command buffer and fence. Before a slot is reused, its fence is waited for.
That is the only point where the CPU stops.

**The semaphores disappear too.** They ordered our work against the
window system's. With no window system there is nothing to order
against; submissions to one queue start in order, and the barriers in
the command buffers do the rest.

**One recording function.** The windowed and the windowless loop call
the same function to record a frame. If they had separate copies, a
screenshot would slowly stop showing what the window shows.

## In our code

Recording a frame, for either loop:

{{code: src/base/app.cpp#frame}}

The windowless loop:

{{code: src/base/headless.cpp#headless-run}}

(`late` is for a test, which [Skins](../06-moving-worlds/03-skins.md) explains.)

## Checking it

`screenshot_is_not_vsynced` renders 1200 frames and must finish within
10 seconds. Before the change it was stopped at the limit; after it, the
whole run including start-up took 0.41 seconds on the RTX 2000 Ada.
Every other image test now runs this way as well, and none of their
expected colours had to change. By hand:

    build/debug/vkplay.exe --scene triangle --size 640x360 --frames 1200 --screenshot shot.png

`--frames` says how many frames are drawn before the picture is saved. Without it
there are 3.

## What went wrong

Nothing in the renderer. The tests had a flaw that only mattered once
they ran at the same time: all of them wrote the same log file. Each
test now has its own working directory.

## Further reading

- Vulkan specification, "Queue Submission" and "Implicit Synchronization Guarantees"
