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

Perspective divides by distance: a point twice as far away lands half as
far from the centre of the image. The projection matrix arranges this by
putting the distance into the fourth coordinate (w); the GPU divides x,
y and z by w afterwards.

Depth after that division is proportional to 1/distance. This is
unavoidable (it is what makes depth interpolate correctly across a
triangle), and it is the source of the precision problem: 1/distance
changes quickly close to the camera and hardly at all far away.

**Reversed depth** maps the near plane to 1 and infinity to 0, instead of
near to 0 and far to 1. Floating-point numbers are densest around 0. So
the region where 1/distance changes least (far away) gets the numbers
that are packed most tightly, and the two effects cancel almost exactly.

With that, the far plane is not needed at all: depth is simply
near / distance, which reaches 0 only at infinity.

## The details

**The matrix.** With f = 1 / tan(fov_y / 2), the image aspect ratio a,
the near distance n, and a view-space point (x, y, z) in front of the
camera (so z is negative):

    x_clip = x · f / a
    y_clip = −y · f
    z_clip = n
    w_clip = −z            (the distance along the viewing axis)

After the division by w: depth = n / distance. At the near plane this is
1, far away it tends to 0.

**The Y flip lives here.** In Vulkan's clip space Y points down. The
minus sign in y_clip makes "up in the world" come out at the top of the
image. Everything after the projection is plain Vulkan convention; in
particular the viewport keeps a positive height. Rays for ray tracing
will later be generated from the inverse of this same matrix and inherit
the flip without further thought.

**What changes elsewhere because depth is reversed:**

- the depth buffer is cleared to 0 (infinitely far), not 1;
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

Nothing yet; see the end of the camera chapter. The depth test direction
and the clear value are separate places that must agree with this
matrix, and they are set where the first depth buffer is created.

## Further reading

- Nathan Reed, "Depth Precision Visualized":
  <https://developer.nvidia.com/content/depth-precision-visualized>
- Lapidous and Jiao, "Optimal Depth Buffer for Low-Cost Graphics
  Hardware", 1999
- Vulkan specification, "Coordinate Transformations" and "Depth Test"
