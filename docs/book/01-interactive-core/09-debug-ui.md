# A panel on screen, a hand on the camera

## Why

From here on the renderer grows parameters faster than anyone can
remember command-line options for them: light directions, debug views,
later sample counts and denoiser settings. Changing a value and seeing
the picture change in the same instant is how rendering work actually
gets done. And a camera that can only be placed by typing numbers is
enough for automated checks but not for looking around.

Both arrive together because they share the mouse and keyboard, and
must agree on who gets them.

## The idea

**Immediate-mode UI.** Dear ImGui has no widget objects to create and
keep in step with the program's state. Every frame, the program simply
calls a function per widget, handing it the variable it edits:
`SliderFloat("sun azimuth", &azimuth, ...)`. The library returns
triangles to draw. A debug control costs one line next to the code it
affects.

**Where it is drawn.** Into the same offscreen image as the scene, after
the scene, in a second rendering pass that keeps what is already there.
The image stays "the finished frame": what the window shows and what a
screenshot saves.

**Who gets the input.** The UI is asked first. While the pointer is over
the panel or a text field has focus, the camera ignores mouse and
keyboard.

**The fly camera.** Hold the right mouse button and move the mouse to
look; W A S D to move, E and Q up and down, Shift for 4×; the wheel
changes speed. The maths is in [The camera](01-camera.md); this chapter adds the
glue to the window system. (Much later the same keys learn to
[walk](../09-in-the-world/01-on-foot.md); F switches between the two.)

## The details

**The colour problem.** Our image has an sRGB format: the GPU encodes
whatever a shader writes. That is right for scenes, which compute in
linear light. Dear ImGui does not: its colours are already sRGB-encoded
values and it blends them as they are. Written through the sRGB image
they would be encoded a second time and the whole UI would look pale
and washed out. The fix is to draw the UI through a second *view* of the
same image with the format `R8G8B8A8_UNORM`, which stores values
unchanged. An image that will be viewed in more than one format must say
so when it is created (`MUTABLE_FORMAT`), with the list of formats.

**Layout for the image, not the window.** In screenshot mode there is no
window. The UI is laid out for the image's size.

**Screenshots stay reproducible.** In a screenshot the UI is off unless
`--ui` is given; with it, the UI gets no input, a fixed time step and no
DPI scaling, so the same command gives the same picture on the same GPU.
(Across GPUs the panel differs, because it prints the GPU's name.)
In a real window the UI is scaled by the monitor's DPI factor, because a
13-pixel font on a high-density laptop screen is unreadable.

**An abandoned frame.** The UI for a frame is built before the frame is
recorded. If the frame is then dropped because the swapchain went [out of
date](../00-foundation/04-frames-and-swapchain.md#the-details), the UI's frame
must still be closed, or the library rightly complains at the next one.

**Buffers per frame in flight.** The backend keeps its vertex buffers
for a number of frames before reusing them; it is told one more than
our frames in flight.

**The pose as text.** The panel shows the current pose exactly as
`--camera` takes it. Fly somewhere, read the line, and the view can be
reproduced in a screenshot, by a person or by a test.

**Speed in ratios.** Each wheel notch multiplies the speed by 1.2,
between 0.1 and 100 m/s. Equal steps in ratio feel the same in a room
and across a landscape; equal steps in metres per second feel right in
neither.

## In our code

Setting the library up for dynamic rendering, with Vulkan's functions
from volk:

{{code: src/base/ui.cpp#init}}

The base's part of the panel:

{{code: src/base/ui.cpp#panel}}

Drawing it over the scene:

{{code: src/base/ui.cpp#render}}

The image with two views:

{{code: src/base/display_image.cpp#two-views}}

Mouse and keyboard to camera input:

{{code: src/base/app.cpp#fly-input}}

A scene's own controls are one function. In `shapes`: two sliders for
the sun and a switch that shows surface normals as colours
({{file: src/scenes/shapes/shapes_scene.cpp}}, `ShapesScene::ui`).

The scene that shows models has more than a hundred. All of them can also be
set by name on the command line (`--set fog=0.04`), and `--help` lists
them. At first each lived in four places: its variable, a line that
knew its name, a slider, a sentence in the help. They drifted apart. When
somebody counted, 55 of 99 names were missing in the help. Now one table has a
line for each, with its name, its limits, a few words, and the place where its
value is kept:

{{code: src/scenes/model/model_settings.h#setting}}

Command line, help and tests go through that table
({{file: src/scenes/model/model_settings.cpp}}). A slider gets its limits from it. In what order
the sliders stand, and when one of them is of use at all, is still written by
hand: that is what a panel is ({{file: src/scenes/model/model_panel.cpp}}). It
is told what the scene has, and draws nothing else. So a test can
draw it without a window, a scene or a graphics card, and read what stands in it: the
library writes down as text what it would have drawn (`test_model_panel`).

## Checking it

{{figure: figures/01-shapes-ui.png}}

    build/debug/vkplay.exe --scene shapes --size 960x540 --ui --screenshot docs/book/figures/01-shapes-ui.png

The test `shapes_ui_content` compares this frame with and without
`--ui`: every pixel outside the panel's rectangle must be identical, and
the panel must be there. Measured: 86 400 of 86 400 pixels inside
changed, 0 outside.

`--selftest` runs the scene with the UI in a real window, with input
and DPI scaling as a person would get them, through both resizes and
the minimise, under validation.

What no test covers: the mapping from real mouse and key presses to
camera input. The controller behind it is unit-tested; the glue is a
few lines and has to be tried by hand.

## What went wrong

**Hiding the panel let its input pile up.** With the panel hidden (F1)
the first version skipped the UI's frame entirely. But the window keeps
delivering every mouse move, click and key press to the UI library,
which queues them until its next frame, and that frame never came. An
independent reviewer measured it with a small harness: after one minute
of flying with the panel hidden, 7683 events were waiting; when the
panel was shown again it ignored the mouse for three seconds while
working through them, and an old click landed on a checkbox. Nothing
had failed, because no test ever hid the panel. Fix: a hidden panel
still runs its frame, without building or drawing anything, so input is
consumed as it arrives. The self-test now hides the panel for 30 frames
while mouse events come in and fails if they pile up; before the fix it
reported 30 events waiting.

**The image checks were weaker than they looked.** The same review
broke the renderer on purpose in four ways (textures read without sRGB
decoding, mip levels made without filtering, the UI drawn through the
sRGB view, the cube's texture mirrored), and every test still passed.
The checks asserted "differs", "is even", "changed inside the panel",
never an actual colour. They now assert the values derived in the
chapters: ground squares 179 and 71, [distant ground
139](06-textures-and-mipmaps.md#checking-it), the cube's
top-left cell (32, 65, 99), green growing to the right and blue
downwards, the panel's title bar (41, 74, 122). Re-broken the same way,
four tests fail. A check that has never been seen to fail on a wrong
picture has not been tested.

**The largest number chose the smallest value.** A setting that is one of a
few choices arrives as a number with a fraction, like all others. The first version made
it a whole number and kept that between its limits. But a whole number of 32
bits ends at two billion, and what becomes of a larger one is not defined in
C++. With us it became the smallest there is, so `tonemapper=1e10` chose
number 0 and not the last. First the limits, then the conversion: in this
order nothing can go wrong. We noticed it when we wrote down what every
name does with 17 odd values, before the table took over from a chain of
a hundred `if`s. The test `model_settings` still compares with that list.

**Beyond that, nothing unexpected, and that needs a note of its own.** The UI
backend's interface changes between releases (fields of its setup structure
were moved in 2025, texture handling was reworked). Code written from memory
of an older version would not have compiled, or worse, would have. The
backend's header for exactly the pinned version was read before any code was
written against it. For third-party code that moves this fast, that is the
method, not a precaution.

**Two kinds of pixels.** Under Wayland, on a screen that is scaled, a
window is measured in units that are larger than pixels, and the mouse
comes in them too. We told the UI its size in pixels. At 150 % the edge of
the panel was drawn at pixel 370, and the mouse had to point at pixel 555
to touch it. Now the panel is laid out in units of the window, and each of
them is drawn with so many pixels. None of our screens is scaled: only the
arithmetic is tested (`ui_layout`).

## Further reading

- Dear ImGui: <https://github.com/ocornut/imgui>, especially
  `docs/BACKENDS.md` and the comments at the top of
  `backends/imgui_impl_vulkan.h`
- Casey Muratori, "Immediate-Mode Graphical User Interfaces", 2005
- Vulkan specification, "Image Views" (format compatibility, mutable format)
