# Rain

2026-12-23. `--set rain=0..1`, off by default. CPU-tested by the agent that builds
it, run on the GPU by the main session.

**As built:** the squares are not walked per pixel but once for each of 4096 directions
(`cs_rain_rows`): 0.235 ms instead of 0.875. In real time the rings
are not a change of the surface but drawn over the finished picture (`rings_after.slang`), since the
denoiser either lost them or let them trail; the surfaces have them in the reference and where no
mirror distance is known. Numbers: `docs/book/05-real-time/13-rain.md`.

## What one should see

Fine streaks that light up near lamps and signs, rings that spread on puddles, and
nothing of either under roofs, awnings and in covered passages. Walls and dry ground
stay as calm as without rain. `rain=0` is today's picture bit for bit and costs nothing.
At most 0.5 ms at 1920x1080 for all of it.

## Three parts that know little of each other

**Where it rains** (`rain_map`, C++). A height map from above: per square of the ground
the highest surface over it, made once on the CPU from the triangles, at most 1024 x 1024
squares of at least 5 cm. A drop at the height y is there if y is above the map. It does
not depend on the camera. Parts with holes (leaves) are left out; what moves counts where
it is when the clock is at 0.

**Streaks** (`rain.slang`). A compute pass after the upscaler, at output size, before
the bloom: no denoiser, no history sees them, so they cannot make anything restless. No
particles: the ground is divided into squares with one vertical line of falling drops
each, and a pixel follows its line of sight from square to square (at most 60, up to 12 m
away) and asks how close it passes. Place and moment of every drop are calculated from
the square's number and the clock, so the CPU and the GPU agree, and `time=` holds them.
A streak thinner than a pixel is fainter, not absent.

How bright a drop is comes from a coarse grid of cells in the world, as for the steam: a few
thousand rays per frame, a mean over many frames. Light is scattered evenly to all
sides, so that the cells do not depend on the camera and never have to forget.

**Rings** (`rain_rings.slang`). A change of the normal of smooth, level surfaces (the
mirrors of `mirrors.slang`), inside the surface functions that the rasterizer, the real-time
paths and the reference share. Each square of the ground has a drop now and then, at a new
place each time; its ring grows and fades within half a second. Rings finer than a pixel fade
out in the rasterizer, as a mip level would do it. Only the visible surface has them in real
time; the reference has them everywhere.

## The risk

Rings change what a puddle shows, and the denoiser recognises its past by just that. So
the noise in puddles may grow and boil. Measured before it is called done: noise, flicker
and swim with and without rings, `realtime_on_cpu --noise`, in the lane's puddles and on a wall
beside them. If it cannot be made calm, the streaks are delivered alone.

## Tests

- The map against triangles whose shadow is known; damaged models; time and memory.
- Streaks against lines worked out in double precision, drop by drop; none below a roof;
  brightness against the exact light of two lamps; `rain=0` bit for bit.
- Rings: slope against the derivative of the height; no ring under a roof; the reference and
  the real-time paths agree on the mean light of a rained-on puddle.
- Deliberate mistakes 200 to 206.

## Left out

Wetness that comes and goes, splashes, drops that run down walls and glass, wind that
changes, things that move above the ground as roofs.
