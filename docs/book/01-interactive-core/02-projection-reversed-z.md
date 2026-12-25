# Projection and reversed depth

## Why

The projection is the camera's lens: it makes distant things small. It
also produces the depth value that decides which surface is in front.
The usual textbook projection wastes almost all of the depth buffer's
precision on the first few metres in front of the camera. In a large
world, distant surfaces then flicker through each other (*z-fighting*).
A game world with a view to the horizon needs better, and the fix costs
nothing if it is chosen at the start.

## The idea

**Perspective is a division.** Hold a sheet of glass in front of one eye
and trace on it what you see. A post twice as far away comes out half as
high:

{{diagram: diagrams/pinhole.svg}}

The straight lines form similar triangles, and all that is left of the
geometry is: height on the image = height ÷ distance, times a constant
that says how far the glass is from the eye.

**Why there is a fourth number.** A matrix can turn, scale and move a
point, but it cannot divide one coordinate by another. So the work is
shared. The projection matrix only *writes down* the divisor: it puts the
distance into a fourth coordinate, called **w**, next to x, y and z. The
GPU then divides the other three by it, for every vertex, without being
asked. Coordinates that carry their divisor along like this are called
**homogeneous**.

**Where a point passes through.** What the matrix produces, before the
division, is **clip space**. The name comes from the step the GPU takes
there: it cuts away (*clips*) what lies outside the picture, which is
simply where x or y is larger than w or smaller than −w. After the
division the picture reaches from −1 to 1 in both directions, whatever its
size in pixels. Here is one corner of the cube from the scene of this
part, on its whole way to the screen:

{{diagram: diagrams/coordinate-spaces.svg}}

You can find it in the [picture of the scene](03-meshes.md#checking-it),
the upper right corner of the cube's front. The next section calculates
it.

**Depth.** The third number says how far away the point is, so that nearer
surfaces can hide farther ones; the [depth buffer](04-depth-buffer.md) will
need it. Depth after the division is proportional to 1/distance. This is
unavoidable (it is what makes depth interpolate correctly across a triangle),
and it is the source of the precision problem: 1/distance changes quickly
close to the camera and hardly at all far away.

**Reversed depth** maps the near plane to 1 and infinity to 0, instead of
near to 0 and far to 1. Floating-point numbers are densest around 0. So
the region where 1/distance changes least (far away) gets the numbers
that are packed most tightly, and the two effects cancel almost exactly.

With that, the far plane is not needed at all: depth is simply
near / distance, which reaches 0 only at infinity.

## The details

**The matrix.** Let fov_y be the angle the lens opens from top to bottom and
f = 1 / tan(fov_y / 2). Let a be the image's width divided by its height, and n
the distance of the near plane, before which nothing is drawn. *View space* is
the camera's own frame. A point (x, y, z) in it that lies in front of the camera
(so z is negative) becomes

    x_clip = x · f / a
    y_clip = −y · f
    z_clip = n
    w_clip = −z            (the distance along the viewing axis)

After the division by w: depth = n / distance. At the near plane this is
1, far away it tends to 0.

**One corner with numbers.** The camera stands at (0, 1.5, 4), 1.5 m above
the ground, and looks down by 12°. The corner is at (0.5, 1, 0.5).

1. *View.* Seen from the camera's position the corner is at (0.5, −0.5,
   −3.5). Undoing the camera's tilt gives (0.5, 0.239, −3.527): half a
   metre to the right, a little above the line of sight, 3.527 m ahead.
2. *Clip.* The lens opens 60° from top to bottom, so f = 1 / tan 30° =
   1.732; the image is 960 × 540, so a = 1.778. Then

       x_clip = 0.5 · 1.732 / 1.778 = 0.487
       y_clip = −0.239 · 1.732 = −0.413
       z_clip = 0.1
       w_clip = 3.527

3. *Division.* 0.487 / 3.527 = 0.138, −0.413 / 3.527 = −0.117, and the
   depth is 0.1 / 3.527 = 0.028.
4. *Pixels.* From −1..1 to 0..960 is (0.138 + 1) / 2 · 960 = 546, and
   likewise (−0.117 + 1) / 2 · 540 = 238. In the screenshot the cube's
   front ends at exactly that pixel.

Twice as far away, w would be twice as large, and everything on the image
half as far from its centre.

**The Y flip lives here.** In Vulkan's clip space Y points down. The
minus sign in y_clip makes "up in the world" come out at the top of the
image. Everything after the projection is plain Vulkan convention; in
particular the viewport keeps a positive height. The
[rays of part 3](../03-first-rays/02-g-buffer.md) are built from the
numbers in this same matrix and inherit the flip without further thought.

**What changes elsewhere because depth is reversed:**

- the [depth buffer](04-depth-buffer.md) is cleared to 0 (infinitely far), not 1;
- the depth test is "greater or equal", not "less";
- the depth format is 32-bit float (`D32_SFLOAT`); the trick depends on
  floating point and gains nothing with integer depth formats.

**How much it buys.** Near plane 0.1 m, a surface 1 km away, 32-bit
float depth:

- Conventional depth (near → 0, far plane at 1 km → 1): values there are
  just below 1, where neighbouring floats are about 6·10⁻⁸ apart, and
  depth changes by only about 10⁻⁷ per metre. Two surfaces must be
  roughly **0.6 m** apart to be told apart.
- Reversed, infinite: depth is 10⁻⁴, neighbouring floats there are about
  10⁻¹¹ apart. Surfaces about **0.1 mm** apart are told apart.

More generally the smallest resolvable gap with reversed float depth is
about 10⁻⁷ × distance, at every distance.

**The near plane still matters** for a different reason: things closer
than it are cut away. 0.1 m is close enough for a walking camera.

## In our code

{{code: src/base/camera.cpp#projection}}

## Checking it

Unit tests (`camera`): a point on the near plane has depth 1; a point a
thousand kilometres away has a depth above 0 and below 10⁻⁶; nearer
points have larger depth; w equals the distance; up in the world has
negative clip-space y; a known point at a known aspect ratio lands
exactly on the image corner.

## What went wrong

Nothing. The direction of the depth test and the value the buffer is cleared to
are separate places that must agree with this matrix. What it would look like if
they did not is told where they are set, in [The depth
buffer](04-depth-buffer.md#what-went-wrong).

## Try it yourself

**1. The other corner.** The corner behind the one of the example is (0.5, 1, −0.5). Take it through the same four steps, and say before you calculate: will it be left or right of the
first, above or below? Then look for it in the picture:

    vkplay --scene shapes --size 960x540 --screenshot x.png

**2. Half of all depths.** The depth is 0.1 m divided by the distance. Which distances get the values from 0.5 to 1, the upper half of them all? And why is that no waste?

### Answers

**1.** At the pixel (532, 224), 14 to the left of the first corner and 14 above it. It is 4.51 m ahead instead of 3.53. Whatever is farther away moves towards the horizon
straight ahead, and that lies above the middle, since the camera looks down.

**2.** Those from 10 to 20 cm. All the rest of the world shares the values from 0 to 0.5. But of all numbers that a float can hold between 0 and 1 not even one in a hundred lies in that upper half:
every time a value halves there are just as many again. So the small depths of far things have the finest steps.

## Further reading

- Nathan Reed, "Depth Precision Visualized":
  <https://developer.nvidia.com/content/depth-precision-visualized>
- Lapidous and Jiao, "Optimal Depth Buffer for Low-Cost Graphics
  Hardware", 1999
- Vulkan specification, "Coordinate Transformations" and "Depth Test"
