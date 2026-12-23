# Light that has changed: what we tried before splitting it

Date: 2026-12-23. The way that won is in the renderer (`--set moving_shadows=1`, `src/base/moving_shadows.h`) and explained in the book,
[Shadows on time](../../book/05-real-time/16-shadows-on-time.md). This note keeps what lost, with its numbers, and what is still open.
Measured with `realtime_on_cpu` unless a card is named. *Missing*: how much of the change of the last 15 frames has not arrived in the
picture; *swim*: noise that crawls (`tools/measure/README.md`).

## Where the delay comes from
- The raw light is **not** late: +0.6 +- 1.9 % and -1.0 +- 2.5 % off (RTX 2000 Ada, 8 seeds, no filter). All of it is memory.
- Our denoiser alone, before any upscaler: 62 and 45 % are missing (front of the bar). The upscaler adds its own.
- Ray Reconstruction reads its responsivity mask, but only with preset F, which is the default, and it is no remedy: a mask of 1
  everywhere brings the shadow that has come from +16.3 to +15.5 % off. Presets D and E are worse in the puddle. (Branch `rr-presets`.)

## First result: do not forget, bring the past to the new level
What would a *perfect* detector of changes bring? 16 paths per pixel with the same random numbers in every frame: what differs
from the frame before is change and not noise (`--late 16 --set detector=1..4`). Front of the bar:

| the denoiser is told | gone: missing | come: missing | swim |
|---|---|---|---|
| nothing (today) | 62 % | 45 % | 0.44 |
| 1: shorten the memory as in A-SVGF (Schied et al. 2018) | 51 % | 35 % | 0.68 |
| 2: shorten it until it lags by 3 % | 18 % | 24 % | 1.72 |
| 3: multiply the past by "light now / light before" | -4 % | 0 % | 0.44 |

A soft shadow that glides changes light by about 1 % per frame. A-SVGF shortens the memory by just that share, which is
nothing. Whoever shortens it enough has no memory left, and four times the noise. Nothing has to be forgotten, though: the past is
right but for its level. (*Swim*: noise that crawls, see `tools/measure/README.md`.)

## Second result: that factor cannot be had from a few paths
| detector that a renderer could afford | gone | come | swim |
|---|---|---|---|
| one path in 9 pixels traced again with the numbers of the frame before, spread over 21 pixels | 19 % | 27 % | 1.45 |
| the same over 45 pixels | 22 % | 28 % | 1.18 |
| the denoiser's fast mean (6 frames) against its slow one over a wide area, if 1 to 3 standard errors apart | 45 % | 39 % | 0.48 |
| the same without asking for certainty | 41 % | 32 % | 0.66 |

Per frame only 1 or 2 paths in a hundred change from lit to shaded. The fast mean is late itself, by five frames.

## Third result: how to estimate the share
The first version on the CPU averaged pixels instead of tiles and took all lost light together (front of the bar; f: frames in its mean,
p: passes of 3x3 averages with doubled distance; off: 62 and 45 % missing, swim 0.44).

| | gone | come | swim |
|---|---|---|---|
| lost light itself instead of its share, f 4, p 4 | 29 % | 20 % | 1.02 |
| the *share*, so that a bright path stands on both sides of the fraction | 28 % | 24 % | 0.77 |
| and paths count at most 4 times the usual brightness | 23 % | 30 % | 0.63 |
| f 5, p 5 | 29 % | 37 % | 0.52 |
| at most 8 times, carried on in a straight line (double exponential), f 12, p 5 | 38 % | 24 % | 0.50 |
| at most 8 times, the memory follows the shadow, f 8, p 5 | 28 % | 24 % | 0.48 |
| the same, f 16, p 4 | 53 % | 30 % | 0.44 |
| no limit, and as narrow as the shadow is sharp, 0.03 | 27 % | 17 % | 0.56 |

A limit for bright paths is wrong on the street: they belong to the very lamps that the walker stands in front of, and with it 117 % of the shadow
that has come were missing there. 32 lamp candidates instead of 4 hardly change the noise of the share.

## Fourth result: two ideas that did not help the shader that won

In the renderer's shader (tiles, 8 frames, 3 passes; bar and street, missing gone / come, swim). One run each, and what is
missing differs by up to 16 points between two runs with other random numbers, so only large differences count here; swim is steadier.

| | bar | street |
|---|---|---|
| as it was | 47 / 25 %, 0.526 | 11 / 39 %, 0.469 |
| random numbers for the lamp rays spread evenly over each tile | 46 / 20 %, 0.507 | 15 / 51 %, 0.470 |
| memory of 12 frames | 57 / 32 %, 0.473 | 11 / 31 %, 0.448 |
| of 16 frames | 66 / 38 %, 0.451 | 10 / 24 %, 0.442 |
| of 5 frames, 4 passes, 0.05 | 40 / 20 %, 0.585 | 9 / 49 %, 0.474 |

Even numbers gain 4 % swim in one place and nothing in the other, and every random number in the shaders would have to carry them.
A shorter memory where the ways of the shadows in a tile disagree (several lamps, each with its own shadow) changed nothing.

## Fifth result: what the time goes for

RTX 3080, front of the bar, Ray Reconstruction (quality 1, 1920x1080), one run of `measure.py` each, 16 films for what is missing.
Goals were 33 %, 5 % more swim and 0.25 ms.

| | missing, gone / come | swim | more time |
|---|---|---|---|
| switched off | 44 / 113 % | 0.252 | 0 |
| every ray asks who stopped it, and a path that meets the walker is followed again without them | 14 / 13 % | 0.299 | 1.28 ms |
| without that second path | 17 / 26 % | 0.283 | 0.58 ms |
| only the visible surface asks (this is built) | 19 / 31 % | 0.272 | 0.37 ms: paths 0.09, share 0.28 |

All `swim` here is of cameras that stand still. The formula of the eye (`tools/films/eye.py`), given two films with other random numbers instead of a
film and the truth, finds no more noise with the feature than without: 12.5 against 12.3 at the bar with Ray Reconstruction (its two pairs of films differ by far more, 9 and 15), 7.9 and 7.9 with
DLSS, 8.9 and 9.2 with ours. That is noise alone, over 16 frames; it knows nothing of light that is late, and is not to be compared with `seen`.
There is no truth of every frame with somebody walking through the lane. It would show what the feature gains in that unit.

- Few pixels need the second path, but the card works on 32 at a time, and all wait for the one that does. Collected in a
  list and followed in a dispatch of their own, those paths should cost about their share. Not tried.
- A box round the walker, outside of which today's shader runs, was considered and not built: 52 to 60 % of the blocks of this picture
  change when the walker is in it, and outside of them the swim is nearly what it was (0.107 against 0.096).
- Timed pass by pass while all of them took 0.35 ms: gathering the tiles 0.15, the three passes over all pixels 0.04 to 0.06 each, the seven over tiles 0.06
  together. Two savings since then, both in the first, 0.06 ms.
- The paths' 0.1 ms has no single cause that we could find: without the second ray, or without the shadow's way, it was the same
  within what two runs differ by (0.1 ms).

## Still open
- **The sun.** Its shadow has a filter of its own (`denoise.slang`) and is as late as before: up to 47 % of the old picture at the front edge
  of an umbrella's shadow (`trails_gpu_room_*`). It could go the same way: the ray knows its blocker, and one way per pixel is exact there.
- **Light that moving things bring**, such as yellow light from the coat, and lamps that move themselves. Both add light instead of taking it. A second
  share, "brought / whole", would need no new idea, but a memory and a dispatch more.
- **Shadows seen in puddles** are late. `cs_mirrors` knows what it hits, but its light has no share.
- **One way per lamp.** Zeng et al. 2021 give each lamp's sample a way of its own; a tile of ours has the mean of them. Where several lanterns
  cast a shadow each, that mean is nobody's way. Not tried. Their other detail, less trust in the
  past where the ground bends, is in `alike()` already, in another form.
