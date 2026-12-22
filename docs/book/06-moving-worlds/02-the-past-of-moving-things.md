# The past of moving things

*(GAP marks what only a GPU can tell. This chapter was written before the
code had run on one.)*

## Why

One path per pixel is mostly noise. The picture is calm only because each
pixel remembers its last frames: our
[upscaler](../05-real-time/01-motion-and-history.md), our
[denoiser](../05-real-time/05-denoising.md) and NVIDIA's networks all live on
that. To remember, a pixel has to find its own past, and until now that
question had a simple answer: only the camera moves.

If a thing moves and nobody says so, one of two things happens. Either its
past is looked for in the wrong place, and it leaves a trail. Or the past is
found, taken for something else, and thrown away, and the thing is noisy for as
long as it moves.

## The idea

One more thing to know per pixel: **how far the point seen there has come by itself
since the last frame**, in metres, in the world. Everything else follows. The
place a point had before is its place now, plus the camera's step, less the
way the point has come.

It answers both questions that history asks. *Where on the screen was this?*
Project the old place. *Is what I find there the same thing?* Compare with
the depth the old place had.

{{diagram: diagrams/moved-depth.svg}}

The second is easily forgotten, because the first alone looks right for
anything that moves across the picture. It fails for what comes nearer or
goes away: the drawing's post is found at the right place, but at a depth
that, as far as the renderer knows, belongs to something else.

## The details

**The difference, not the old place.** The usual way hands every object its
previous matrix, and the shader transforms each corner twice. Ten kilometres
from the origin a 32-bit float is accurate to a millimetre, and the
two transforms round separately for every corner. We subtract the matrices
instead, once, on the CPU. A corner times that small matrix is the way it
has come: all corners agree about it, and for what stands still it is exactly
0.

**One more image.** Beside the six colour images the rasterizer writes there
is a seventh, `moved`, with four 16-bit floats per pixel. It is cleared to zero, and only
things that can move write it. A scene in which nothing can move does not
have the image, and its shaders do not ask.

**Tolerance hides mistakes.** The denoiser forgives a deviation of 1 % of
the distance, because depth is never exact. A box that moves at one metre per
second comes 17 mm per frame; seen from three metres, 30 mm are forgiven. So a denoiser that knows nothing of movement looks fine until
something is fast.

**In a mirror** the image of a thing moves in its own way. If the mirror
itself moves, only the part of its movement along its normal counts: a mirror
that slides within its own plane shows the same picture, one that comes
nearer by 1 cm brings the image nearer by 2. The movement of the things *seen* in a
mirror is not known to us. Their history is found where a still thing's
would be, and refused if it does not fit. In water and other smooth surfaces
that costs little: colour, glow and sun of what they show are new in every
frame, and only the rest of its light comes from the past.

**The reference starts again.** Its sum is only right if every sample shows
the same scene. As soon as one matrix has changed, the sum is thrown away.
That is why a finished picture of a moving scene needs the clock held:
`--set time=1.3`.

**What still has no motion.** The shadow of a moving thing glides over a floor
that stands still. The floor's own past is found, and in the upscaler's
history it says "lit". Only the comparison with the neighbours' new colours
corrects that. The light of a moving lamp has the same problem.

**Lamps that move** are not chosen on purpose. The [list of
lamps](../05-real-time/06-choosing-lamps.md) holds their corners as places in the world and is made once, so
a lamp that has moved on would still be aimed at where it was. We leave out
everything that can move. Nothing else is needed: whoever hits a lamp that is
not in the list counts all of its light. Such lamps are found by chance, and
are as noisy as all lamps were before there was a list.

## In our code

The rasterizer finds the way of each corner, blends it across the triangle
and writes it down:

{{code: src/scenes/model/model.slang#moving}}

The motion vector:

{{code: src/base/shaders/motion.slang#motion-vector}}

The upscaler asks whether something stood in front:

{{code: src/base/shaders/taa_core.slang#disocclusion}}

The denoiser does the same with planes, and follows mirror images:

{{code: src/base/shaders/denoise.slang#same-surface}}

{{code: src/base/shaders/denoise.slang#mirror-history}}

{{code: src/base/shaders/denoise.slang#mirror-motion}}

## Checking it

A picture of the light hardly shows whether history was used: outdoors there
is little noise. The number of frames in each pixel's mean shows nothing
else:

    vkplay --model models/moving_scene.gltf --camera 0.3,1.3,0.6,0,-6 --set renderer=2 --set view=15 --set animate=4 --frames 24 --screenshot x.png

{{figure: figures/06-frames-in-the-mean.png}}

Above, the right picture: the front of the sliding box and the growing cube are
as white as the wall behind them. The grey trail is the background that the
box has just uncovered, and has to be there. In the middle the denoiser is
not told of the movement (mistake 106), and surfaces that move in the
direction they face, like the box's left side, start again in every frame. Below, motion vectors point the
wrong way (108).

Between two runs with different random numbers these pictures differ by 0.5
of 255 steps, with a mistake by 5.4 (106) to 27 (108). So one limit
separates them without doubt: `moving_cpu_frames_*` on the CPU,
`moving_gpu_frames_*` in the renderer.

The filters are tested alone as well, on small worlds that are calculated
exactly, with a post and a floor that move:

| | right | mistake |
|---|---|---|
| `taa_on_cpu`: noise left inside a post that goes away | 4.6 % | 11.9 % (105) |
| `taa_on_cpu`: whole picture, a post slides past, in steps of 255 | 5.4 | 8.5 (108) |
| `denoiser_on_cpu`: noise left on a post that goes away, in units of light | 0.12 | 1.73 (106) |
| `denoiser_on_cpu`: stripes seen in a floor that sinks | 0.27 | 0.42 (106) |
| `denoiser_on_cpu`: the same in water, without noise and filter | 0.18 | 0.46 (106) |

`motion_on_cpu` compares motion vectors with double precision, half of the
points with a movement of their own of up to a tenth of their distance: the
worst is off by 0.0003 pixels, 10 km from the origin as well as at it.

| N | Mistake | Noticed by |
|---|---|---|
| 101 | nothing has ever moved | `moving_things`, `moving_cpu_frames_101` |
| 102 | the way of two frames instead of one | `moving_things`, `moving_cpu_frames_102` |
| 105 | the upscaler ignores it | `taa_on_cpu` |
| 106 | the denoiser ignores it | `denoiser_on_cpu`, `moving_cpu_frames_106` |
| 107 | the reference goes on adding up | `moving_gpu_sum_107` |
| 108 | motion vectors with the wrong sign | `taa_on_cpu`, `moving_cpu_frames_108` |
| 109 | lamps that move are in the list, at their first place | `path_cpu_moving_lamps_*`, `moving_cpu_lamps_109` |

GAP: our upscaler, DLSS and Ray Reconstruction on the moving scene (`taa_things_*`,
`moving_gpu_dlss`, `moving_gpu_reconstruction`), and what the seventh image
costs.

## What went wrong

**A mistake that made the picture better.** The first test for 105 compared
whole pictures of a post that goes away. With the mistake the error was 4.37,
without it 4.63. History thrown away means fresh samples, and at the edges
of a moving thing those are closer to the truth than old ones; the edges
decide the error of the whole picture. What is lost is the calm *inside*. The
test now looks only there, at a post with noise on it: 4.6 % against 11.9 %.

**A test that saw nothing.** The same happened with the denoiser. In the
moving scene, outdoors and with little noise, the error of the light was
between 1.6 and 1.9 steps for the right version and for three broken ones alike.
The test compares the number of frames in the mean instead, with everything
moving four times as fast.

**Half a mirror.** The first draft moved the mirrored image with the mirror's
own movement, as if it were painted on. In the floor that sinks, that
left an error of 0.24; doubling the part along the normal gave 0.21. (With
the denoiser as it was then.)

**One image too many.** The denoiser gets its images as push descriptors, and
Vulkan promises only 32 of those. It had 26 of its own beside the 6 of the
G-buffer: exactly 32. `moved` was the thirty-third. The compiler does not count, and no
test without a GPU can notice. It was found by reading, before the first run.
Now `moved` shares its number with an image that only later passes read, and
the program counts.

**Light from an empty place.** The list of lamps and the things that move were
built at the same time, each without the other. Put together without a further
thought, they gave a picture of two lamps, one of which had slid away, with
35 % too much light. Rays were aimed at the place where that lamp had been,
found nothing in the way, and brought its light. Others met the lamp by chance
where it was now, and brought it again, a little weaker, because somebody
seemed to be aiming at it already.

**Stripes in the wrong direction.** Water that sinks takes its picture along,
twice as far. The test for that said that the correction made things worse:
an error of 0.112 with it, 0.076 without. The world of that test has upright
stripes on the wall, and the picture moves up and down, along them. A wrong
place costs nothing there, and the right one lies between two pixels, where
reading blurs a little. With stripes that lie, across the movement, it is 0.18
with the correction and 0.46 without.

## Further reading

- NVIDIA, *DLSS Programming Guide*: motion vectors of moving objects
- L. Yang and others, *A Survey of Temporal Antialiasing Techniques*,
  Eurographics 2020
- D. Zhdan, *ReBLUR: A Hierarchical Recurrent Denoiser*, Ray Tracing Gems II,
  2021: following what mirrors show
