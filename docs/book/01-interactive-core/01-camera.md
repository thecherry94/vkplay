# The camera

## Why

A [triangle](../00-foundation/03-first-triangle.md) given directly in screen
coordinates needs no camera. A world does: objects have positions in metres,
and the picture depends on where the viewer stands and which way they look.
The camera is the piece that turns "a cube at the origin, a viewer four metres
back" into "these pixels".

It is also the first place where conventions must be fixed for good. Which way
is up, which way is forward, what a positive angle means: every later part of
the renderer ([loaded models](../02-real-scenes/05-loading-gltf.md), [ray
generation](../03-first-rays/02-g-buffer.md), [motion
vectors](../05-real-time/01-motion-and-history.md)) silently assumes the
answers.

## The idea

A **pose** says where the camera is and how it is turned: a position and
two angles. *Yaw* turns the head left and right, *pitch* tilts it up and
down. There is no roll; a flying camera does not need it.

The **view matrix** converts points from the world into the camera's own
frame, in which the camera sits at the origin and looks straight ahead.
It is simply the inverse of "where the camera is": if the camera stands
3 m to the right, the world appears 3 m to the left.

The **fly controller** changes the pose from keyboard and mouse input:
turn first, then move along the new viewing direction.

The projection (the lens) is the [next
chapter](02-projection-reversed-z.md).

## The details

**Conventions.** Right-handed, +Y up, metres. With both angles zero the
camera looks along −Z. Positive yaw turns left (counter-clockwise seen
from above), positive pitch looks up. These are the conventions of the
glTF format, so models load without conversion later.

**Viewing direction.** From yaw ψ and pitch θ:

    forward = ( −sin ψ · cos θ,  sin θ,  −cos ψ · cos θ )

Check: ψ = θ = 0 gives (0, 0, −1); ψ = 90° gives (−1, 0, 0), which is to
the left of −Z; θ = 90° gives straight up.

**View matrix.** The camera's placement is: translate to the position,
rotate by yaw about Y, rotate by pitch about X. The view matrix undoes
that, so the inverse steps in the opposite order:

    view = Rx(−θ) · Ry(−ψ) · T(−position)

Building it from two rotations, rather than from a "look at this point"
helper with a fixed up vector, means looking straight down is not a
special case. Screenshots from directly above rely on that.

**Flying.** Forward and backward follow the viewing direction including
its tilt (look up and fly forward to climb). Sideways stays level.
Up and down use the world's up, independent of the tilt. If two movement
keys are held, the direction is scaled back to length one so diagonal
flight is not faster.

**Pitch stops at ±89°** in the controller, so the view cannot flip over
the top. A pose given on the command line may still say ±90°.

**The time step is clamped to 0.1 s.** Movement is speed × time. After a
pause (dragging the window, a breakpoint) the measured time since the
last frame can be seconds, and the camera would leap.

**A pose is text.** `x,y,z,yaw,pitch`, two decimals. `--camera` takes it,
the on-screen panel shows it. Any view found by flying around can be
reproduced in a screenshot, to within a centimetre and a hundredth of a
degree, which is how views are handed between a person and the automated
checks.

## In our code

The pose and its conventions. (The two smoothers near the end came later, see
[Even motion](../02-real-scenes/08-even-motion.md).)

{{file: src/base/camera.h}}

Direction and view matrix:

{{code: src/base/camera.cpp#forward}}

{{code: src/base/camera.cpp#view}}

The fly controller:

{{code: src/base/camera.cpp#fly}}

## Checking it

All of this is pure maths, so it is unit-tested without a GPU
(`src/base/tests/test_camera.cpp`, test `camera`): the direction for
known angles; a point one metre ahead of an arbitrary pose lands on the
view's −Z axis; looking straight down works; movement follows the view;
fast is 4×; diagonal is not faster; pitch is clamped; the pose survives
being written as text and read back; malformed text is rejected.

## What went wrong

Nothing. The tests were written from the conventions before the code, and
the code passed on the first build. The real test of the conventions was the
first [lit mesh](08-simple-lighting.md): a sign error here shows as a
mirrored or inside-out picture. There was none.

## Try it yourself

**1. From straight above.** The cube stands in the middle of the ground. The red sphere is at (0.6, 0.5, −1). Write down a pose
six metres above the ground that looks straight down on the cube. In which corner of the picture will the sphere be? Then run it with your numbers in place of these:

    vkplay --scene shapes --size 640x360 --camera 0,1.5,4,0,-12 --screenshot x.png

**2. Look at it.** You stand at (4, 0.5, 3), your eyes as high as the middle of the sphere. Which yaw puts the sphere into the middle of the picture? Work it out and try it.

### Answers

**1.** `--camera 0,6,0,0,-90`, and the sphere is at the upper right. With a yaw of 0 the camera looks along −Z, and when it tips forward, what was ahead of it comes to the top.

**2.** From there to the sphere it is −3.4 along x and −4 along z. The viewing direction is (−sin ψ, 0, −cos ψ), so tan ψ = 3.4 / 4 and ψ = 40.4°: `--camera 4,0.5,3,40.4,0`. It is
positive because one turns left.

## Further reading

- glTF 2.0 specification, "Coordinate System and Units"
- Any linear-algebra text on change of basis; the view matrix is one
