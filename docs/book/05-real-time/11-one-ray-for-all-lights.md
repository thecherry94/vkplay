# One ray for all lights

## Why

Choosing lamps on purpose made the picture much calmer
([Choosing lamps](06-choosing-lamps.md)), and it cost us our frame rate. In the
dyer's court the paths of one frame took 6.2 ms without it and 11.1 ms with it. A frame at 60 per second has 16.7 ms for
everything, and Ray Reconstruction alone needs 6.2 of them.

Most of that time goes into rays. So the question is not how to make a ray
faster, but which rays we can do without.

## The idea

At every surface a path touches, we asked each kind of light on its own: a ray
to the sun, one to the sky, one to a lamp. Most of these answers hardly
matter. By night the sky is nearly black, and still every surface sent a ray
to it.

Before any ray is sent we already know what each light *would* bring if
nothing were in the way. So let them compete for one ray. The sun promises 8,
the lamp promises 2: in eight of ten cases the ray goes to the sun, in two to the
lamp. Whoever gets it speaks for both, and its light is multiplied by 10/8 or
10/2. On average that is exactly the same light, for one ray instead of two.

## The details

**Why the mean is right.** Light i is kept with the chance wᵢ / W, where W is the
sum of all promises, and then multiplied by W / wᵢ. The two cancel, whatever the
promises are worth. This is **resampling** again, as with several candidates for
a lamp, only that here the candidates are the kinds of light. A bad promise makes
noise, never a wrong picture. The one condition: nothing that can bring light may
promise zero.

**What noise it costs.** A promise does not know what is in the way. Deep in
the passage the sun promises much and is always hidden, and the lamp waits for its
turn. Two surfaces side by side then get very different answers.

**The sun at the visible surface keeps its ray.** Its shadow has a picture of its
own, which the filter treats apart ([From noise to a picture](05-denoising.md)).
The same holds for what a mirror shows.

**The weights stay.** A lamp can be found in two ways, by the ray to it and by the
path that goes on, and each way has a weight. Those weights belong to the choice of the
*point* on the lamp. Sharing the ray comes afterwards and touches neither.

**The last look.** A path ends at its third surface. From there it was sent on once
more, only to see whether it meets the sky or something that glows. That
costs as much as any other piece of path: a search for the nearest hit, a material
and a texture. The surface can ask both on purpose instead. As nobody else
finds that light then, it gets the full weight. Smooth surfaces, with a roughness
below 0.3, still look: what a mirror reflects is found only by looking there.

| Surface | Rays before | Rays now |
|---|---|---|
| in the pixel | sun, sky, lamp, onward | sun, one for sky or lamp, onward |
| after the first bounce | sun, lamp, onward | one for sun or lamp, onward |
| after the second | sun, lamp, onward | one for sun, sky or lamp |
| at most | 10 | 6 |

**Lamps in reach of the cache.** Before one lamp is kept, eight are looked at, and
they lie anywhere in a list of 780 kB. Each look waits for memory. If the 64 pixels
of an 8×8 block draw from the same 128 slots of the table, what one of them has read
is there for the others. The slots are drawn anew for each block and each frame, with
the table's own chances, so every lamp is as likely as before. Nothing has to be
prepared or stored: the block's number starts a row of random numbers, and that row
*is* the list of slots.

## In our code

{{code: src/base/shaders/realtime_paths.slang#light-rays}}

A block's lamps:

{{code: src/base/shaders/lights.slang#blocks}}

Each part has a switch, like the other [faster paths](02-faster-paths.md):
`fast_later_ray`, `fast_visible_ray`, `fast_last_ray` and `fast_lamp_blocks`. With
all of them off the picture is the old one, bit for bit.

## Checking it

**The same light.** The mean of 512 frames without a filter must agree with the
reference. None of our reference scenes could have noticed a mistake here,
because none had more than one kind of light to choose from. `lamps_day` has sun, sky
and lamps at once, and in `lamps_day2` the surface after the first bounce is the last.

| Scene | Every light its own ray | All four switches |
|---|---|---|
| `lamps_day` | -0.02 % | less than 0.01 % |
| `lamps_day2` | less than 0.01 % | -0.02 % |

A mistake made on purpose (140), in which the light that is kept speaks for itself
alone, loses 7 to 10 % there.

**Fewer rays, more noise.** On the CPU the noise can be measured without a
reference: the same film is calculated twice with different random numbers, and
what differs is noise (`realtime_on_cpu --noise`). Swim is what changes from frame
to frame in blocks of 8×8 pixels, after our own filter, in steps of 255. Three
views from the passage:

| | rays per pixel | swim |
|---|---|---|
| lamps by chance | 4.53 | 4.85, 3.04, 5.47 |
| every light its own ray | 6.95 | 2.29, 1.30, 1.75 |
| one ray after a bounce | 6.12 | 2.27, 1.36, 2.14 |
| one ray for sky and lamp | 6.42 | 2.38, 1.36, 1.86 |
| no last look | 6.59 | 2.44, 1.33, 1.81 |
| all three | 4.88 | 2.50, 1.45, 2.33 |
| and lamps by blocks | 4.88 | 2.50, 1.43, 2.33 |
| and 2 candidates instead of 8 | 4.85 | 2.60, 1.46, 2.38 |

GAP: times and swim on the GPU, and which switches are on.

## What went wrong

**Two improvements that were none.** The kinds of light could take turns evenly
instead of by chance: numbers that differ among neighbours and move on from frame
to frame, as for the places in fog ([Light in the air](09-light-in-the-air.md)).
Swim was 2.61, 1.40 and 2.32 instead of 2.50, 1.45 and 2.33. And as the sun is mostly hidden
in the passage, its promise could count for less there. With a factor of 0.3 it was
2.61, 1.54 and 2.22. Both only moved the noise to another place, and both are gone.

**A test that agreed with everything.** Before the new scenes existed, sharing passed
all eight comparisons with a reference. Then mistake 140 passed as well. In a scene
with a single kind of light nobody has to share, so nothing can go wrong.

## Further reading

- Justin Talbot, David Cline and Parris Egbert, *Importance Resampling for Global
  Illumination*, 2005: why any promise will do
- Chris Wyman and Alexey Panteleev, *Rearchitecting Spatiotemporal Resampling for
  Production*, 2021: lamps drawn in advance for blocks of pixels, and what
  memory has to do with it
