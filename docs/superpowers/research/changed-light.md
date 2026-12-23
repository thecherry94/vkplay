# Light that has changed: shadows of moving things come too late

Date: 2026-12-23. State: the way is found. On the CPU a shadow that glides over the front of the bar is in time to a quarter, but a quarter more noise
crawls; on the street the shadow that has come is still two thirds late. **Nothing of it is in the renderer yet**, whose shaders are the same
bytes as without this branch.
Everything here is on the branch `changed-light`. Measured on the RTX 2000 Ada where it says "card", else with the
renderer's own shaders on the CPU (`realtime_on_cpu`).

## The problem
Somebody walks past the bar in the night lane, and their shadow glides over its front and over the street. We compare a film
with the same moment held still for as long, where the reference says the shadow has just gone or just come. After 15 frames, a
quarter of a second, this much of the change is **missing** (card, 640x360, `tools/measure/measure.py shadow`):

| | shadow gone (light +17.5 %) | shadow come (-14.8 %) |
|---|---|---|
| our denoiser + our upscaler | 67 % | 82 % |
| our denoiser + DLSS | 80 % | 102 % |
| Ray Reconstruction | 46 % | 111 % |

- The raw light is **not** late: +0.6 +- 1.9 % and -1.0 +- 2.5 % off (card, 8 seeds, no filter). All of it is memory.
- Our denoiser alone, before any upscaler: 62 and 45 % (CPU, front of the bar). The upscaler adds its own.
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

## Third result: the light can be split, and then the memory is right again
A shadow ray that is blocked knows *what* blocks it. If that can move, the light it stood for has been taken away by a moving
thing. So per pixel, without one more ray:

    what would arrive without moving things = arrived + lost      does not change while somebody walks: long memory, as today
    share that moving things take away      = lost / (arrived + lost)      changes: short memory, wide area
    picture                                 = denoised(arrived + lost) * (1 - share)

Where nothing moving casts a shadow the share is exactly 0. If it is *known* (`detector=4`), 2 and -4 % are missing at the bar, -1
and 39 % on the street. **So the split catches the change, and all that is left is to estimate the share well.**

What we learned about estimating it (front of the bar; f: frames in its mean, p: passes of 3x3 averages with doubled distance):

| | gone | come | swim |
|---|---|---|---|
| lost light itself, f 4, p 4 | 29 % | 20 % | 1.02 |
| the *share*, so that a bright path stands on both sides of the fraction | 28 % | 24 % | 0.77 |
| and paths count at most 4 times the usual brightness | 23 % | 30 % | 0.63 |
| f 5, p 5 | 29 % | 37 % | 0.52 |
| at most 8 times, carried on in a straight line (double exponential), f 12, p 5 | 38 % | 24 % | 0.50 |
| at most 8 times, **the memory follows the shadow**, f 10, p 4 | 33 % | 22 % | 0.48 |
| the same, f 8, p 5 | 28 % | 24 % | 0.48 |
| the same, f 16, p 4 | 53 % | 30 % | 0.44 |
| no limit, f 8, p 5 | 29 % | 23 % | 0.51 |
| **the same, and as narrow as the shadow is sharp (below), 0.03: what `moving_shadows=1` does now** | **27 %** | **17 %** | **0.56** |
| 0.025 | 27 % | 17 % | 0.58 |
| 0.04 | 28 % | 17 % | 0.54 |
| 0.03, f 12 | 40 % | 22 % | 0.49 |

*Follows the shadow*: the blocked ray also knows how the thing that blocks it has moved (`way_of`). The line from the lamp through
the place where it was a frame ago meets the ground where the shadow was. That is a motion vector for shadows
(`shadow_came` in `realtime_paths.slang`); the mean of the neighbourhood's is used, weighted by lost light.

One path tells little: on the front of the bar 57 % bring nothing, and 2048 pixels are as good as about 250 yes-or-no
answers. 32 lamp candidates instead of 4 hardly change that.

**Where it is not good enough: the street** (today 58 and 76 % missing, swim 0.443):

| on the street | gone | come | swim |
|---|---|---|---|
| f 8, p 5, paths count at most 8 times the usual brightness | -23 % | 117 % | 0.44 |
| f 8, p 5, no limit | -7 % | 89 % | 0.45 |
| f 6, p 4, no limit | -3 % | 61 % | 0.53 |
| f 8, p 3, no limit | -8 % | 61 % | 0.64 |
| **f 8, p 5, no limit, as narrow as the shadow is sharp, 0.03** | **-9 %** | **64 %** | **0.48** |
| 0.025 | -9 % | 61 % | 0.49 |
| 0.04 | -8 % | 71 % | 0.47 |
| 0.1 | -7 % | 88 % | 0.45 |
| 0.03, f 12 | -15 % | 66 % | 0.45 |

Light that comes is right as soon as nothing limits bright paths: they belong to the very lamps that the walker stands in front of.
Where the shadow has just come the wide average washes it out. Narrower ones are better there and swim. The best of both is a width
that fits each shadow: the blocked ray knows how far away the thing is that casts it, and the farther, the softer its edge. So
each place is averaged over `moving_softness` metres for every metre to that thing, at most over what p passes reach. A lantern 15 cm
in radius and 5 m away would call for 0.03, and that is the default.

**Lanterns that sway, nobody walking:** swim 0.629 before, 0.640 after (f 10, p 4, limit 8). No problem.

## What to do next
1. Less noise in the share, so that narrow averages do not swim: the bar is at a third and less missing, but at 0.56 instead of 0.44. Not
   tried yet: random numbers for the lamp rays that are spread evenly over neighbouring pixels (in the softening of mirrors, `even_noise` in
   `realtime_compose.slang`, that took swim from 1.73 to 1.25); the size of the chosen lamp in the width; one motion vector per lamp instead of the mean of all.
   Goal: at most a third missing in both views, swim at most 5 % up. On the street 39 % is the bound for shadows that have come (1342 pixels);
   find out what that rest is.
2. Later surfaces: what a path loses on its further way counts in the share, but has no motion vector (8 % of the lost light).
3. Then the renderer: `lost` as a written image of `cs_paths` (all of it is there, behind `MOVING_SHADOWS`), the share at a quarter of the size in
   each direction with its own history, multiplied in `cs_compose`. Reckoned, not measured: 0.15 to 0.2 ms at 1280x720.
   With a moving camera the history needs the camera's motion as well; the CPU version has none.
4. The upscaler remembers too. Its history can be multiplied by `(1 - share now) / (1 - share before)`.
5. **DLSS and Ray Reconstruction** cannot be corrected inside, but their input can: hand them the light *without* the shadows of moving things and
   multiply their result by `1 - share`. The delay would be gone with every upscaler. To be watched: edges of things in front of a shadow, since the share is not
   anti-aliased.
6. A mask for others (0 = as before, 1 = forget everything) falls out of the share's change from frame to frame.
7. Lamps that themselves move are not covered. Their light could be split off in the same way, being known by their number in the list.

## How to measure
    realtime_on_cpu assets/models/night_alley/night_alley_walker.gltf 0.75,1.45,0.2,48,-15 --fov 16.4 --size 160x90 --frames 46
        --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0 --set exposure=1.3 --set from=7
        --late 16 --noise 16 [--set moving_shadows=1 (moving_frames, moving_passes, moving_limit, moving_softness)] [--set detector=1..4]

The front of the bar; the street is `0.75,1.45,0.2,24,-36`. `--late` prints what is missing, `--noise` the swim. One to three minutes each
in a release build. The camera has to stand still. On the card: `tools/measure/measure.py shadow swim`.

All variants of the tables, also those that lost, are in commit `e507374` (settings `lag_*`; that commit is for the CPU tool only, its shaders
do not fit the renderer). Since then only the version that follows the shadow is left.
