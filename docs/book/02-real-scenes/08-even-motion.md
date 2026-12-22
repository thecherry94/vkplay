# Even motion

## Why

The [last chapter](07-measuring.md) gave us a number for "fast". Here is a
case where the number was excellent and the result was not. A frame took 1.5
ms to draw, the screen showed 60 pictures a second, and flying through Sponza,
the largest of our [real scenes](10-a-real-scene.md), still felt like 20 to
30. A frame rate says how many pictures arrive. It does not say whether what
they show moves evenly.

(This happened in step 3, when the renderer already traced
[shadows](../03-first-rays/03-shadows-by-ray.md). It is told here because
it is a story about measuring.)

## The idea

Three things must be even: when pictures appear, how far the scene moves
from one to the next, and how old the player's input is when it is used.
The first is the display's doing. The other two are ours.

## The details

**Frames drawn in pairs.** With
[vsync](../00-foundation/04-frames-and-swapchain.md#the-details) a program is
held back when it asks for the next image. On some runs ours was let through
twice in a row and then held for two refreshes: steps of 1 ms and 32 ms in
turn. The display still got a new picture every 16.7 ms, but the camera had
moved by the time that passed between the *drawing* of two frames: a tiny
step, a double step, a tiny step. That looks like half the frame rate. Whether
a run fell into this rhythm was chance.

{{diagram: diagrams/frame-pairs.svg}}

Both halves show seven pictures in the same time. On the right two
neighbours are nearly the same picture, so the eye counts three jumps
where there should be six.

**The cure: keep in step with the display.** An extension
(`VK_KHR_present_wait`) tells when a picture has reached the screen. We wait
for the previous one before starting the next. (When a frame keeps the GPU
busy for 8 ms or more we let one queue up, or every second refresh would be
missed.) Where it is missing, as on our Intel GPU, the mean of the last eight
steps serves instead.

**Uneven mouse reports.** The mouse on the test machine reported 125
times a second. Two reports fall into most frames, one or three into
some: in a recording, one turning frame in seven. Movement is now collected
and handed out over a few frames, all of it, with a time constant of
25 ms.

**Old input.** The program read the mouse and then waited for the
display. By the time the frame was handed over, the movement was
16.6 ms old. Waiting first and reading afterwards makes it 0.2 ms.

## In our code

{{code: src/base/camera.cpp#smooth-look}}

{{code: src/base/app.cpp#main-loop}}

## Checking it

    build/release/vkplay.exe --model <file> --pace 200

opens a window, turns the camera by itself and reports the time between
frames and the age of the input. `--trace <file>` records what mouse and
keys delivered in every frame. After the changes the camera turned by
0.656 to 0.678 degrees per frame in five runs on two GPUs; before, one
run in four alternated between steps of 1 and 32 ms.

## What went wrong

**The wrong thing was measured.** "1.5 ms, far below the 16.6 allowed"
was true and answered another question. It was the person flying who
noticed. The first test then turned the camera more slowly than the
person had, looked smooth, and nearly led to blaming the mouse alone.
Only recording every single step showed the pairs.

## Further reading

- Vulkan specification, `VK_KHR_present_wait`
- Alen Ladavac, "The Elusive Frame Timing", Game Developers Conference 2018
