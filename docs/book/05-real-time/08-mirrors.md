# Looking through mirrors

## Why

When somebody saw the dyer's court [swim](04-denoising.md#checking-it), the water was the first
place where we looked. The pool was full of orange specks that crawled about, and the
neon sign in it dragged trails behind.

{{figure: figures/05-pool.png}}

    vkplay --model assets/models/showcase/showcase.gltf --camera -0.4,0.75,3.3,14,-24
        --path move:0.02,0,0 --frames 60 --size 960x360 --set renderer=2
        --set upscaler=2 --set quality=1 --set rt_mirrors=0 (below: 1)
        --set sun_azimuth=62 --set sun_elevation=40 --set sun_size=0.53
        --set exposure=1.4 --screenshot pool.png

[The denoiser](04-denoising.md) makes a picture calm by averaging neighbours
and earlier frames. On a wall that works, because light changes slowly along a
wall. Along the water it changes as fast as the picture that is seen in it:
every pixel shows something else. An average there blurs the picture or, if
the filter is careful, removes nothing.

## The idea

Through a smooth mirror one sees another surface, as sharply as if it were
right there. So treat it as if it were right there. One ray in the exact mirror
direction finds that surface. From then on the pixel belongs to it: its colour
and its glow are read, the sun is looked for from there, and only the rest of
its light is left to a random path.

What the filter gets is then the light that falls on the *mirrored* wall, and
that changes as slowly as on any wall. The method is known as *primary surface
replacement*.

## The details

**What is exact.** The colour, the glow and the sunlight of the mirrored
surface contain no chance at all. The neon sign in the pool, once the noisiest
thing in the picture, has no noise any more.

**Finding it again.** The image of the mirrored surface stands [behind the
mirror](04-denoising.md#the-details), and is looked for there in the previous
picture. Waves move that image about by some pixels. That does no harm: the
previous pixel is asked where in the world the surface was that *it* saw, and
if it was the same wall, its light fits, a hand's breadth further or not.

**When the thing moves.** In the [night lane](10-a-street-at-night.md) somebody [walks](../06-moving-worlds/04-somebody-walks.md)
past a puddle at 1 m/s, 17 mm per frame. The image in the puddle walks, too: as far as the figure, and mirrored. If the
filter does not know that, it takes the past from a place 17 mm off. It even accepts it,
since from the eye by way of the puddle to the figure it is 2.5 to 3 metres, and 1 % of that is forgiven. The light on the
coat is smeared over the coat. But the ray that finds the figure also learns which triangle it has hit, and [how far
each corner has come](../06-moving-worlds/02-the-past-of-moving-things.md) is known. So with the place it brings back the way, in
an image that exists only in scenes in which something can move.

In a ball the thing is seen smaller, and its way is shorter by the same factor, 1/(1 + 2d/R) for a thing at the
distance d in a ball of radius R. For a lamp two metres away in a ball of 10 cm that is a fortieth. How
round a surface is the filter reads from the normals a few pixels to either side, and it has to look along the
line on which the *image* moves.

One place is left to the old way: the rim of the thing. Seen at a flat angle nearly everything shines, and
what shines at the rim of a wet coat is the teal sign behind it. That light belongs to the rim and stays there,
while the cloth moves on below. Below a cosine of 0.35 the filter looks for it on the spot.

**Neighbours** are compared in the same way, by the planes and normals of the
surfaces they see and not of the water, which is the same everywhere.

**Too perfect.** Real water is not a perfect mirror. It consists of tiny
facets that lean a little to all sides, and a few lean a lot. With a roughness
of 0.045 half of the mirrored light leaves within 0.23 degrees of the exact
direction, but one part in seven is more than half a degree off. A neon sign
is bright enough for that seventh to be seen: in the correct picture it stands
in a soft glow. A ray in a random direction per frame would bring the
glow back, and the noise with it.

But a facet that leans looks where a neighbouring pixel has looked already. So
each pixel looks aside in sixteen such directions: from the facet follows the
direction, from the direction the place in the picture, and there the light is
picked up. No ray is traced for it.

**What a look stands for.** Sixteen looks for a glow that covers hundreds of pixels: a small lamp is met by one of
them or by none, and that is decided anew in every frame. The picture is right on average, and it crawls. But
a look need not be content with one pixel. It is one of sixteen that are as likely as each other, so it stands for a sixteenth of
the mirrored light, and how large the area is from which that comes, the formula for the facets tells. Where they are likely
the area is small, far out it is large. So the look takes the *mean* over that area (Colbert and Křivánek call this filtered
importance sampling). Adding up all those pixels would be far too much work. Instead the mirror picture is made
smaller five times, by half each time, and the look reads one pixel of the size that fits.

Two limits keep the picture sharp. An area smaller than a pixel is a pixel, exactly, not something interpolated between
four. And an area is never wider than 0.7 times its distance from the middle. What lies far out comes from a wide
ring rather than from one spot, and a square as large as that ring would reach back over the middle and beyond.

**Which way each pixel looks** need not be left to chance either. With dice, neighbours happen to look the same way, and then a whole
patch is too bright. *Interleaved gradient noise* gives any few pixels side by side numbers that are spread evenly. Where one looks to the
left, the next one looks to the right, and together they have seen everything.

**How much does it return?** Water returns nearly all light at a very flat angle and next
to none seen from above: 77 % at 3 degrees, 59 at 6, 34 at 12, 11 at 24. Everywhere else in
this renderer that share is divided out before the filter and multiplied
again after it, so a rough formula does no harm. Here it is only multiplied, and
must be right. The sixteen looks give it for free: each stands for a facet, and what
a facet returns is known exactly. Their mean is what the mirror returns.

**How rough may a mirror be?** Up to 0.1. That is a measured limit, see below.

## In our code

{{code: src/base/shaders/realtime_paths.slang#mirrors}}

{{code: src/base/shaders/denoise.slang#mirror-history}}

{{code: src/base/shaders/realtime_compose.slang#mirror-levels}}

{{code: src/base/shaders/realtime_compose.slang#mirror-blur}}

How far a point that a ray has hit has come by itself:

{{code: src/base/shaders/ways.slang#way-of}}

What counts as a mirror:

{{file: src/base/shaders/mirrors.slang}}

## Checking it

A still picture says little about crawling specks. So `tools/films/films.py`
films four short flights through the court, and compares each of five frames
with the correct picture of the same view, 3000 paths per pixel. "Flicker" is
the error of the *change* from one frame to the next, like swim but in smaller blocks:
a picture that is wrong but calm has none. Both in steps of 255, after averaging 4x4 pixels, on the
flight over the pool:

| | error | flicker |
|---|---|---|
| light filtered on the water | 6.31 | 5.61 |
| looking through, exact mirrors | 7.10 | 5.48 |
| 4 looks aside | 6.24 | 5.48 |
| 16 looks aside | 5.98 | 5.36 |
| 32 looks aside | 5.95 | 5.34 |
| the same up to a roughness of 0.2 | 6.14 | 5.34 |
| NVIDIA's Ray Reconstruction | 4.93 | 3.88 |

Most of what is left is not in the pool but on the walls around it. These films are older
than the chapter on [lamps](06-choosing-lamps.md): small ones were still found by chance.

`realtime_cpu_water_returns` looks at water, rougher water and gold in white light, at a
flat angle, where nothing is seen but how much they return. The mean is 0.01 % off. In one frame
sixteen looks scatter by up to 3 %, most where the water is rough.

`realtime_cpu_pool` keeps it that way: error 8.9 in a view of the pool, 13.0
with `rt_mirrors=0`. `realtime_gpu_signals_mirror` checks that the GPU gets
the same picture as the CPU.

Ray Reconstruction does not get these mirrors. It is told how the *water* lies
and expects the noise that goes with it. With less noise its picture became
worse, 9.4 instead of 8.1 (without the averaging over 4x4).

**Somebody in the puddle.** The last picture of a film at real speed is held against the same moment held still
for as long, which has the best past there can be. The mean of four films with different noise shows what
is wrong in every one of them, in steps of 255, counted where something that moves is seen in the puddle
(`realtime_on_cpu`, 240x135 pixels as fine as in a large picture; 172 is the old way):

| | | always wrong | on the thing | at its edges | noise |
|---|---|---|---|---|---|
| the walker, close | before | 3.8 | 3.4 | 4.9 | 2.9 |
| | now | 3.3 | 2.5 | 5.0 | 2.5 |
| the walker and umbrellas, further off | before | 3.1 | 3.0 | 3.2 | 3.0 |
| | now | 3.1 | 2.4 | 4.4 | 2.8 |

The folds of the coat, which had been smeared to a brown surface, are back. The edges further off are worse than before. The map of
the differences shows most of it on a leg that swings. We think that its past used to be refused, because it is so fast, and its light was new
in every frame: noisy, but right. Now it is followed, and light that has changed on the way comes late, as on everything that
moves and is seen directly.

The noise in this table is that of the light alone: the sixteen looks aside had the same random numbers in all films.
With other ones the swim of the puddle, the noise that crawls, is 3.2 before and after (`--noise 24`, four pairs of films): nearly all
of it comes from those looks, which meet a bright lamp or miss it. So the mirror image is truer now, and not calmer. The dyer's
court, where nothing moves, stays the same bit for bit.

On the RTX 2000 Ada, a quarter of a second after the walker has moved on (`check_trails` with a mask of what moves in
mirrors, 640x360):

| left of the old picture | before | now |
|---|---|---|
| our denoiser and our upscaler | 2.1 % | 1.7 % |
| our denoiser and DLSS | 7.8 % | 7.6 % |
| Ray Reconstruction | 35.2 % | 35.2 % |

What is always wrong fell from 1.8 to 1.3 steps with our upscaler, from 2.3 to 1.9 with DLSS. It costs 0.13 ms of 15 at
1920x1080. One has to enlarge the puddle to see any of this. What
remains are places that the figure has just uncovered: they have no past, whatever one knows about movement.

**Ray Reconstruction** smears the walker in the puddle until umbrella and coat are hardly a shape. It works out from the
distance of a mirrored thing where its image was, as if only the camera moved. We gave it motion vectors of the mirrored
things instead, which NVIDIA's guide allows (3.4.8) and `motion_on_cpu` found right to 0.0004 pixels.
Then 30 to 31 % were left instead of 35: real, and hardly to be seen. We suspected that the network cannot know when a mirror
shows something new, since the guides describe the puddle, and that one stays as it is. The guide has a mask for
such places (3.4.14, "rain drops in puddles"). It brought nothing we could measure, 30 %. Whether the network took any notice of it we do not
know. Was the mask read at all? A day later we asked that first, as we should have
done before: with 1 everywhere the picture does change, so it is read. (Only the preset F reads it, which is the default.) But 31 % of
the old image are left instead of 35. It is a hint and not an order. The presets D and E leave 78 and 68 %. The trials are in the branches `moving-mirrors-rr` and
`rr-presets`; here Ray Reconstruction still gets the
distance.

**A calm glow** (2026-12-23). Sixteen looks aside, new in every frame, used to read one pixel each, and met a small
bright lamp or missed it. Behind an upscaler that was hardly seen as long as the camera rested: 0.14 steps with DLSS. (Ours
did not calm it for [another reason](01-motion-and-history.md#checking-it).) Walking past the puddle under the lamps it was half of all swim:

| swim, camera walking | no upscaler | ours | DLSS |
|---|---|---|---|
| puddle, softened | 1.28 | 1.17 | 1.39 |
| puddle, exact mirrors (`rt_mirror_blur=0`) | 0.78 | 0.70 | 0.71 |
| the court's pool, softened | 0.85 | 0.57 | 0.77 |
| the court's pool, exact mirrors | | 0.54 | 0.69 |

What did not help: looks that fill the gaps of the frames before (0.84 instead of 0.85 behind our upscaler, at
rest); one even pattern shared by eight frames, which was noisier and 2.5 % darker; every other look as if the water were rougher, with
less weight; the same looks in every frame, whose grain then never goes away. What did, one after the other, on the CPU in the puddle under the lamps, without an
upscaler. "Too soft" is how far the mean of many pictures is from that of 64 looks of the old kind, in blocks of 8 x 8 pixels:

| 16 looks per pixel | swim | too soft, steps of 255 |
|---|---|---|
| one pixel each, by dice | 3.13 | 0.4 |
| the same, neighbours turned evenly | 2.83 | 0.7 |
| the mean over the area each stands for, by dice | 1.73 | 1.5 |
| both | 1.25 | 1.5 |
| both, areas no wider than 0.7 times their distance | 1.55 | 0.7 |
| the same with smaller pictures instead of adding up: what we do | 1.50 | 0.8 |
| the same with 32 looks | 1.04 | 0.6 |
| no softening at all | 0.49 | |

(A mean of so many pictures still has some noise of its own, so 0.4 to 0.7 is as good as nothing.)
At the neon sign it is 3.49 before and 1.66 after. All in all the picture gets neither darker nor brighter, 0.25 % at most, nor do its
brightest pixels. `realtime_cpu_glow_*` asks for both, calm *and* soft, because each is easily had at the cost of the other.
Ray Reconstruction does not use this step.

On the card, in the lane, without an upscaler, the error against the reference falls from 8.1 to 6.9 steps of 255 under the lamps and from
8.9 to 7.8 at the neon sign; the mean light stays within 0.1 % of what it was. Putting the picture together takes 1.29 ms
instead of 1.15 at 1920x1080 with a puddle filling the view, and 0.56 instead of 0.47 at two thirds of that size. With 32 looks the
error would be 6.3 and 7.3, but the time 2.06 ms, so it stays at 16.

| N | Mistake | Noticed by |
|---|---|---|
| 172 | things seen in mirrors are taken for still | `denoiser_on_cpu`, `moving_cpu_puddle_172` |
| 173 | a ball is taken for flat | `denoiser_on_cpu` |
| 175 | the light at the rim is taken along | `denoiser_on_cpu` |
| 177 | a look aside reads one pixel, whatever it stands for | `realtime_cpu_glow_177` |
| 178 | areas far out reach back over the middle | `realtime_cpu_glow_178_is_soft` |

## What went wrong

**Sharper and yet worse.** The first version looked much better and was
measured to be worse, 7.10 instead of 6.31. A map of the differences showed
where: at the neon sign and at the bright window, nowhere else. The mirror was
too perfect, see above. Without the measurement the thin, crisp sign in the
water would have passed for progress.

**Water that was too dark.** Up to that test, the share came from the fitted formula
that divides the light for the filter (Karis, 2014). For smooth water it is 7 % too low at 3
degrees, 14 % at 12, and too high from above. The test lost 12 % of its light. No test before it had noticed. They compared filtered pictures, whose limits were wide, or sums of
many frames, for which the mirrors are switched off. It came out in the
[night lane](10-a-street-at-night.md), where the wet ground was 8.6 % too dark: with `rt_mirrors=0` it was
not. After this repair and the next one it is 0.8 % too bright.

**Two kinds of light in one picture.** Wet ground *beside* puddles was too dark as well, up to 29 %
where it was nearly smooth. The paths were right, and so was the filter over neighbours, which
never mixes a mirror with its surroundings. The fault was in the denoiser's history. The image "specular
light" means something else on a mirror: the light that falls on what is *seen in it*, without that
thing's own glow. Of a bright window there is hardly any. A moving camera reads between four old
pixels, and at the edge of a puddle some of them had been water. So darkness crept into the
ground, a little in every frame. Now only pixels of the same kind count, also
among the eight further out that the curve reads. In a ground full of small puddles
2.7 % of all light had been missing, now 0.1 % is too much (`realtime_cpu_puddles_0`;
71 mixes them again).

{{code: src/base/shaders/denoise.slang#own-kind}}

**A puddle too bright, for once.** After the repair one puddle with the image of some
lanterns was 19 % too bright. We thought of ripples: a lantern stands high, so it is
mirrored by those that lean towards us, and they return less. That sounded right, was
built, and changed 19.1 to 18.7. The real answer was duller. From other places
the same puddle was up to 16 % too dark or 18 % too bright. Each pixel looks in one
exact direction, only a few of them meet a lantern, and *how many* is chance. Over
24 places the mean is 0.2 % off, give or take 1.9 %. A single picture cannot tell
a wrong mean from bad luck.

**A ball at rest.** The first version that followed mirrored things measured how round a surface is along the way that the
*camera* had taken over it, as was right for still things. A camera at rest takes no way, so the ball counted as flat, the
image was looked for much too far away, and the ball became worse than before: error 0.44 instead of 0.29. It is 0.22 with
the right line. The question "and if the camera stands still?" came from somebody who had not written it.

**The wrong pixels.** The first numbers for the walker in the puddle were 3.6 before and 3.2 after, hardly worth the work. To
pick the pixels in whose mirror something moves, we had asked for those whose mirrored distance (view 17) had changed
since the frame before. But behind the filter the program on the CPU showed the filter's variance in that view, and that changes wherever any
path has touched something that moves: 57 % of the picture instead of 23 %. Counted in the right places it was 4.4 and 3.6, with
nearly half of the noise gone. It was found when the distances were to be written down here and all came out as zero. What a mask selects has to be
looked at before anything is averaged over it.

**Another coat.** Then one view seemed to get much worse, 5.7 instead of 3.7, with a dark line along every seam. The films held still were an
hour older than the others, and in that hour the walker had been given a new coat, with seams. Pictures that are compared must
come from one program and one model. Measured again like that the area was better, but the *rim* was
worse all the same, 5.7 instead of 3.2. That was the shine of the sign, and it is how the exception above came to be.

**The same dice.** The sixteen looks aside drew their random numbers from the number of the frame, not from the seed. Two films
with different seeds had the same noise there, and in the difference that is meant to show noise it cancelled out. So the
largest source of noise in the puddle was invisible to our measure of noise. By that measure the swim had fallen from 1.01 to
0.65, and that was the reason why following mirrored things was built at all. It is 3.18 and 3.15. When a number makes a
decision, ask first what it cannot see.

**A halo with corners.** If chance makes the noise, why not do without it? The same sixteen looks for every pixel in every
frame, each with its area, are a fixed filter: swim fell to 0.34, less than with exact mirrors. But the neon ring then stood in a square
glow with hard edges, sixteen pale copies of itself, and was up to 4.5 steps off in whole blocks. No measure of noise says a word about that. The mean of many
pictures, held against the slow and right way, does. So a little chance stays, evenly spread.

**A setting without effect.** Four films with four widths of the random
directions came out the same to the last digit. The number was written into
the frame's data and, later in the same frame, overwritten by the pass that
puts the picture together. Identical numbers where different ones are expected
are worth a second look.

**The brass jug.** If mirrors are good for water, why not for the jug
(roughness 0.16) and the copper vat? Because their blur reaches over so many
pixels that sixteen looks aside are again a noisy sample, on a surface whose
curves send them to the wrong places. Over three flights with metal in the
picture the error rose: 7.04 with a limit of 0.1, 7.41 with 0.2, 7.62 with
0.3.

## Further reading

- Colbert and Křivánek, "GPU-Based Importance Sampling", GPU Gems 3,
  chapter 20: a sample reads the mean over the area it stands for.
- Jimenez, "Next Generation Post Processing in Call of Duty: Advanced
  Warfare", SIGGRAPH 2014, for interleaved gradient noise.
- NVIDIA, "Ray Tracing Gems II", chapter 25 on temporally reliable motion
  vectors, for following things in mirrors.
- NVIDIA's path tracing sample, RTXPT, follows mirrors and glass with "stable
  planes", a relative of this method: https://github.com/NVIDIA-RTX/RTXPT
