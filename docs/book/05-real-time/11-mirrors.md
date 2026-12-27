# Looking through mirrors

## Why

When somebody saw the dyer's court [swim](06-judging-moving-pictures.md#the-details), the water was the first
place where we looked. The pool was full of orange specks that crawled about, and the
neon sign in it dragged trails behind.

Today that pool has [clear water](../05b-air-fire-water-glass/10-water-one-looks-into.md), which is drawn in another way. The puddles of the
night lane still show the same, before and after:

{{figure: figures/05-puddle.png}}

    vkplay --model assets/models/night_alley/night_alley.gltf --environment assets/models/night_alley/night_sky.hdr
        --camera 0.1,1.15,4.2,0,-24 --path move:0,0,-0.012 --frames 60 --size 1280x480
        --set sun_strength=0 --set exposure=2.5 --set renderer=2 --set upscaler=2 --set quality=1
        --set rt_mirrors=0 (right: 1) --screenshot puddle.png       (cut out: 420 x 300 pixels from 400,150)

[The denoiser](05-denoising.md) makes a picture calm by averaging neighbours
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

All this is for our own filter. NVIDIA's [Ray Reconstruction](07-ray-reconstruction.md), with which the picture is made today, wants the noisy light of
the water itself. It only has to be told *where the image stands* that is seen in it. That takes the same ray and the same geometry, and has a paragraph of its own
in each of the sections below.

{{diagram: diagrams/mirror-place.svg}}

For both it is the place of the image that counts, and not that of the water. A step ago the same spot of water showed something else, so what one remembers of it is of no use. The image of the lamp stands
as deep below the water as the lamp stands above it. From wherever one looks, one sees it there in a straight line, and so it can be found again like any other thing.

## The details

**What is exact.** The colour, the glow and the sunlight of the mirrored
surface contain no chance at all. The neon sign in the pool, once the noisiest
thing in the picture, has no noise any more.

**Finding it again.** The image of the mirrored surface stands [behind the
mirror](05-denoising.md#the-details), and is looked for there in the previous
picture. Waves move that image about by some pixels. That does no harm: the
previous pixel is asked where in the world the surface was that *it* saw. If
it was the same wall, its light still fits, even from a hand's breadth further on.

**When the thing moves.** In the [night lane](../05b-air-fire-water-glass/01-a-street-at-night.md) somebody [walks](../06-moving-worlds/05-somebody-walks.md)
past a puddle at 1 m/s, 17 mm per frame. The image in the puddle walks as far as the figure does, only mirrored. If the
filter does not know that, it takes the past from a place 17 mm off. It even accepts it,
since from the eye by way of the puddle to the figure it is 2.5 to 3 metres, and 1 % of that is forgiven. The light on the
coat is smeared over the coat. But the ray that finds the figure also learns which triangle it has hit, and [how far
each corner has come](../06-moving-worlds/02-the-past-of-moving-things.md) is known. So with the place it brings back the way, in
an image that exists only in scenes in which something can move.

In a ball the thing is seen smaller, and its way is shorter by the same factor, 1/(1 + 2d/R) for a thing at the
distance d in a ball of radius R. For a lamp two metres away in a ball of 10 cm that is a fortieth. How
round a surface is the filter reads from the normals a few pixels to either side, and it has to look along the
line on which the image moves.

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

**What a look stands for.** Sixteen looks are few for a glow that covers hundreds of pixels: a small lamp is met by one of
them or by none, and that is decided anew in every frame. The picture is right on average, and it crawls. But
a look need not be content with one pixel. It is one of sixteen that are as likely as each other, so it stands for a sixteenth of
the mirrored light, and how large the area is from which that comes, the formula for the facets tells. Where they are likely
the area is small, far out it is large. So the look takes the mean over that area (Colbert and Křivánek call this filtered
importance sampling). Adding up all those pixels would be far too much work. Instead the mirror picture is made
smaller five times, by half each time, and the look reads one pixel of the size that fits.

Two limits keep the picture sharp. An area smaller than a pixel is a pixel, exactly, not something interpolated between
four. And an area is never wider than 0.7 times its distance from the middle. What lies far out comes from a wide
ring rather than from one spot, and a square as large as that ring would reach back over the middle and beyond.

**Which way each pixel looks** need not be left to chance either. With dice, neighbours happen to look the same way, and then a whole
patch is too bright. *Interleaved gradient noise* gives any few pixels side by side numbers that are spread evenly. Where one looks to the
left, the next one looks to the right, and together they have seen everything.

**The same for Ray Reconstruction.** NVIDIA's [network](07-ray-reconstruction.md) filters the light itself and does not
want our mirrors. But it asks for each pixel how deep it is and how it has moved, and for a puddle the honest answers are
wrong. The water lies still, 0.6 metres away; the coat that is seen in it is three metres away and walks. Told of the water, the
network finds the water again, sees that its light has changed, and takes that for noise of the old picture. So in a smooth mirror a pixel gets the depth and
the motion of the image: as deep as the way from the eye by the mirror to the thing, moved as the thing has moved and
mirrored, by the same formula as above. All other guides stay those of the water.

There is a second input for motion vectors, for mirrored light alone (NVIDIA's guide, section 3.4.8). It takes the place of the distance, from which
the network can work out a movement only if nothing but the camera moves. At first every surface got such a vector, rough ones too, for one ray per
pixel. In a rough surface there is nothing to be seen that could move, and so by now [only mirrors ask](../05b-air-fire-water-glass/13-the-rest-of-the-frame.md#the-details); of all other
surfaces the mirrored light is said to move as they do. Both inputs are the same image then.

**How much does it return?** Water returns nearly all light at a very flat angle and next
to none seen from above: 77 % at 3 degrees, 59 at 6, 34 at 12, 11 at 24. Everywhere else in
this renderer that share is divided out before the filter and multiplied
again after it, so a rough formula does no harm. Here it is only multiplied, and
must be right. The sixteen looks give it for free: each stands for a facet, and what
a facet returns is known exactly. Their mean is what the mirror returns.

**How rough may a mirror be?** Up to 0.1. That is a measured limit, see below.

**Mirrors smaller than a pixel.** An eye is a mirror too, but a tiny ball. At 1.3 metres a rendered pixel covers almost 3 mm of it, and within these 3 mm its surface turns by 20 degrees. So the pixel sees lamps in a wide cone of directions, all at once. Our path asks one
place of it, somewhere in the pixel. Hardly ever does a lamp stand just where this one place mirrors it, and when it does, its light is far too strong: 370 times what the pixel as a whole shows of the lamp. Over a thousand frames the mean is right. In a film it is a dark eye that
flashes once in a while.

The way out is old: what is too small to be seen as a shape counts as roughness. If the normals within a pixel point in many directions, the pixel looks as if its surface were rough. How rough follows from how far the normal turns to the next pixel, right and down. The variance
of the directions is added to that of the microfacets:

    α² = α₀² + 2 · 0.16 · (turn per pixel)²

The 0.16 is the variance of a round pixel with soft edges. Which pixel? The one that is *shown*. The network puts many frames together, each shifted a little, and so it resolves more than a pixel that is rendered. At 2560×1440 from 960×540 an eye painted
with a roughness of 0.06 becomes one of 0.27, as the light sees it. The lamp now shines a little into every frame, and [the choice of lamps](08-choosing-lamps.md) finds it on purpose.

The formula is from Kaplanyan and Tokuyoshi, with one change. The normal turns by one amount to the right and by another downwards, and they add up both. For a ball that is twice too much. We take the smaller one, seen along the two axes of the bend. For a ball the brightest spot
then has just the strength it should have. A pipe is bent in one direction only, and stays as it is to the last bit, like everything flat. That is on purpose: a lamp in a chrome pipe is a line along all of it, some pixel finds it in every frame, and chrome lives by such lines.

## In our code

One ray into the mirror, and the surface it finds:

{{code: src/base/shaders/realtime_paths.slang#mirrors}}

Finding the light of that surface again in the previous frame:

{{code: src/base/shaders/denoise.slang#mirror-history}}

The mirror picture made smaller five times, and the sixteen looks aside that read it:

{{code: src/base/shaders/realtime_compose.slang#mirror-levels}}

{{code: src/base/shaders/realtime_compose.slang#mirror-blur}}

How far a point that a ray has hit has come by itself:

{{code: src/base/shaders/ways.slang#way-of}}

Where an image was, and what Ray Reconstruction gets of it:

{{code: src/base/shaders/motion.slang#motion-in-mirror}}

{{code: src/base/shaders/guides.slang#through-mirrors}}

What counts as a mirror:

{{file: src/base/shaders/mirrors.slang}}

How a curved thing smaller than a pixel gets rougher:

{{code: src/base/shaders/spread.slang#spread}}

## Checking it

### For our own filter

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
than the chapter on [lamps](08-choosing-lamps.md): small ones were still found by chance.

`realtime_cpu_water_returns` looks at water, rougher water and gold in white light, at a
flat angle, where nothing is seen but how much they return. The mean is 0.01 % off. In one frame
sixteen looks scatter by up to 3 %, most where the water is rough.

`realtime_cpu_pool` keeps it that way: error 11.5 in a view of the pool, which has [real water](../05b-air-fire-water-glass/10-water-one-looks-into.md) by now, and 21.1
with `rt_mirrors=0`. `realtime_gpu_signals_mirror` checks that the GPU gets
the same picture as the CPU.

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

**A calm glow** (2026-12-23). Sixteen looks aside, new in every frame, used to read one pixel each, and met a small
bright lamp or missed it. Behind an upscaler that was hardly seen as long as the camera rested: 0.14 steps with DLSS. (Ours
did not calm it for [another reason](../06-moving-worlds/02-the-past-of-moving-things.md#checking-it).) Walking past the puddle under the lamps it was half of all swim:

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

### For Ray Reconstruction

Ray Reconstruction does not get the light of these mirrors. It expects the noise that goes
with the water. With less noise its picture became worse, 9.4 instead of 8.1 (without the averaging over 4x4).

**The walker and Ray Reconstruction.** It used to smear the figure until umbrella and coat were hardly a shape:

{{figure: figures/05-puddle-reconstruction.png}}

    vkplay --model assets/models/night_alley/night_alley_walker.gltf
        --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0 --set exposure=1.3
        --camera 0.05,0.34,3.35,9.7,-34 --size 1920x1080 --frames 46 --set time=4 --set time=-1@1
        --set renderer=2 --set upscaler=3 --set quality=1 --set reflections=1 (middle: 2) --screenshot puddle.png

How much of the old picture is left a quarter of a second later, as in the table for the walker above, now on the RTX 3080 and for everything we tried to tell the network. "Error" is that against the reference
in the places in which the mirror shows something else than 15 frames ago, in steps of 255:

| What it is told (640x360) | left of the old picture | error |
|---|---|---|
| how far away mirrored things are | 34.6 % | 33.0 |
| how their image moves, as motion of the mirrored light | 25.0 % | 25.3 |
| the same, and a mask "react faster" (3.4.14) where the mirror shows something new | 23.8 % | 24.8 |
| the same, with another mask, "nothing here has a past", at 10, 100 or 10000 | 22 to 23 % | 23.5 to 24.1 |
| the thing's colours, and the distance | 28.2 % | 29.9 |
| the thing's colours, and the motion | 17.2 % | 20.5 |
| its normal and roughness as well | 8.7 % | 15.1 |
| **depth and motion of the image, else the water's own** | 6.9 % | 15.0 |
| all of it | 6.4 % | 14.4 |

(On the RTX 2000 Ada, some hours earlier: 35 % with the distance, 30 to 31 with the motion of the mirrored light, 30 with
"react faster" as well. The presets D and E of the network left 78 and 68 %; F is the default. Those trials are in the branches
`moving-mirrors-rr` and `rr-presets`.)

What counts is to say where the image stands. With that alone the finished program leaves 7.1 %. At 1920x1080 20.5 % become 12.1 %, or, counted against the reference, 15.7
become 3.6 %. Swim falls as well:

| swim, 1920x1080 | distance | depth and motion of the image | all of it |
|---|---|---|---|
| puddle, camera at rest | 0.545 | 0.498 | 0.474 |
| walking past the puddle under the lamps | 1.225 | 1.059 | 0.942 |
| walking past the puddle under the neon sign | 1.194 | 0.996 | 0.900 |
| walking up the street | 0.666 | 0.591 | 0.599 |

Trust the first row most. While the camera walks, swim also counts errors that stick to the ground and glide over the screen with it, and an eye
that follows the ground forgives those. Walls do not care which of the two the network is told: `seen`, the measure that follows them, says 11.5 for a gallery in
the court and 14.9 for the shop in the lane, both ways. In the rain (640x360, three pairs of films) swim falls by 11 % with the camera at rest and rises by 5 % while it
walks past the lamps, where one pair differs from the next by up to 5 %.

It costs 0.01 to 0.02 ms per frame at 1920x1080. `trails_gpu_puddle_reconstruction` asks for less than 15 %.

**Eyes.** Twenty-seven smooth dark balls a few pixels wide, and four small strong lamps behind the camera. Every row is another frame, six frames later:

{{figure: figures/05-eyes.png}}

    vkplay --model assets/models/reference/eyes.gltf --camera 0,0,0,0,0 --size 320x180 --set renderer=2 --set upscaler=1 --set scale=1 --set sky=0
           --set sun_strength=0 --set tonemapper=2 --set exposure=2.5 --set shine_spread=1 --frames 48 --record 24 --screenshot eyes.png

On the left the eyes are as painted: most are dark, and now this one, now that one lights up as a whole. On the right each has its small lights, in every frame. `check_flashes` adds up how much brighter pixels get for a moment than they are on average: with the shine spread it is a sixth, and all the
light together is the same within 2 %. The test `shine_gpu_calm` asks for less than 0.4. `shine_gpu_mirror_is_left_alone` and `shine_gpu_puddles_is_left_alone` compare a mirror and puddles byte for byte. `spread_on_cpu` looks at one pixel on a ball, asked at 200,000 places, and at pipes, which must not change.

In a film of an old man's face at 1.3 metres, 2560×1440 from 960×540, 5 seconds, the mirrored light alone and both his eyes: 24 frames had a spot brighter by more than 15 steps of 255 than was usual around them, the strongest by 109. With the shine spread there was none.

### Mistakes made on purpose

| N | Mistake | Noticed by |
|---|---|---|
| 172 | things seen in mirrors are taken for still | `denoiser_on_cpu`, `moving_cpu_puddle_172` |
| 173 | a ball is taken for flat | `denoiser_on_cpu` |
| 175 | the light at the rim is taken along | `denoiser_on_cpu` |
| 177 | a look aside reads one pixel, whatever it stands for | `realtime_cpu_glow_177` |
| 178 | areas far out reach back over the middle | `realtime_cpu_glow_178_is_soft` |
| 250 | Ray Reconstruction gets depth and motion of the mirror itself | `trails_gpu_puddle_reconstruction` (23 % are left) |
| 251 | a mirrored thing is taken for one that stands still | the same (35 %) |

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
[night lane](../05b-air-fire-water-glass/01-a-street-at-night.md), where the wet ground was 8.6 % too dark: with `rt_mirrors=0` it was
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

**Sharper and yet worse, again.** "All of it" in the table above is what others do: Bevy's Solari replaces every guide in clean mirrors, NVIDIA's RTXPT mixes
them, Alan Wake 2 replaces the two colours. In small pictures it was the best, and it is the calmest nearly everywhere. The puddle looked splendid: one
could read the sign in it. In a large picture, held still, it was 10 % further from the reference than before (5.56 instead of 5.04),
because one cannot read that sign in real water. Wet ground has a roughness, small as it is, and softens
what it shows. The network trusts its guides, and guides from an exact mirror ray have sharp edges. Half of each was 4 %
off. Depth and motion alone leave the picture at rest as it was. For a perfect mirror the rest might be right as well; we have not tried one.
A trace of it remains. Where the leaves of a plant hang in front of lamps, walking past the puddle shows a thin bright outline of a leaf that real wet ground
would blur. The error in that place is no larger than before (11.5 against 11.6 steps), but one can see it.

**A yardstick of the wrong length.** Does the mask "nothing here has a past" make the network forget? With 10000 everywhere the picture did change. How much would it
change if the past were gone? A run of a single frame was to tell. But a run with Ray Reconstruction never has
fewer than 32 frames, one for each jitter, and whoever asks for one gets 32. The log said so in its second line, and we had not read it.
So the comparison was worth nothing. Done properly, with the past really cut off one frame before the end and everything else the same, the picture is 8.1 steps away from the settled one, and 4.1 after
four frames. The mask, set in the same frames, moves it by 0.5 and 1.1, whether it says 1 or 10^30. It is read, and it forgets nothing.

**The hint that calms nothing.** "React faster", 1 everywhere, brought the error down in every view, by 7 % in a puddle held still and by 2 to 4 % while walking. That looked like a gift. It is what the words
say: less past in the picture, so it is closer to the truth in each frame and changes more from one to the next. Swim rose by 7 to 19 %.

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

**A flash in an eye.** Somebody compared three films of a face, made to find out how few pixels are enough, and saw no difference between them, but something else: "his left pupil flickered briefly weirdly brightly white for a moment". It was in all three, in some frames, and the film with the fewest
pixels had the least of it. So it had nothing to do with the question of the test. A white spot of two pixels stood in the eye for one frame, 87 steps of 255 brighter than before, and faded in the next. No measure of ours had noticed it: two pixels in one frame of 300 vanish in every mean.

**Dull chrome.** The first repair spread the shine over the whole rendered pixel, and in every direction, as the papers say. The eyes were calm, and beside them the legs of the bar stools had turned from chrome to grey plastic. The picture of what had changed showed little else. Against the reference their error had risen from 8.2 to 9.8
steps of 255. Spread over the pixel that is shown it was still 8.8. But chrome pipes had never flashed: a lamp is mirrored along all their length. Since only what is bent both ways counts, they are left alone.

## Try it yourself

**1. The water itself.** Here we walk to the right, 2 cm in each frame, and our own filter works on the light of the *water*, not on what is seen in it. What will become of the images in the puddles, and what of the puddles' edges? Then run it with `rt_mirrors=1`.

    vkplay --model assets/models/night_alley/night_alley.gltf \
        --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0 \
        --camera 0.1,1.15,4.9,0,-4 --size 640x360 --set exposure=1.5 \
        --path move:0.02,0,0 --frames 40 --set renderer=2 --set rt_mirrors=0 --screenshot x.png

**2. Too perfect.** With `rt_mirror_blur=0` no pixel looks aside: each sees its one mirrored spot and nothing else. What will the lamps in the puddle look like now? Compare with the picture without that setting.

    vkplay --model assets/models/night_alley/night_alley.gltf \
        --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0 \
        --camera 0.1,1.15,4.9,0,-4 --size 640x360 --frames 60 --set exposure=1.5 \
        --set renderer=2 --set rt_mirror_blur=0 --screenshot x.png

### Answers

**1.** The images are smeared: strings of bulbs become lines, and the red sign becomes a red cloud. The filter takes the mean of neighbours on the water and of earlier frames, and there is no such thing as *the* light of a mirror, only of things that are seen in it. It even runs over the edges, so one can hardly tell where the puddles end.

**2.** They stand there as hard dots and lines, as if somebody had laid a mirror of glass on the street. With the looks aside each has a soft edge and a faint glow. Only then is it water.

## Further reading

- Kaplanyan, Hill, Patney and Lefohn 2016, "Filtering Distributions of Normals for Shading Antialiasing", and Tokuyoshi and Kaplanyan 2019, "Improved Geometric Specular Antialiasing", for curved mirrors smaller than a pixel. Their paper of 2021, "Stable Geometric Specular
  Antialiasing with Projected-Space NDF Filtering", repairs what goes wrong at flat angles if the turning is taken from neighbouring pixels.
- Colbert and Křivánek, "GPU-Based Importance Sampling", GPU Gems 3,
  chapter 20: a sample reads the mean over the area it stands for.
- Jimenez, "Next Generation Post Processing in Call of Duty: Advanced
  Warfare", SIGGRAPH 2014, for interleaved gradient noise.
- NVIDIA, "Ray Tracing Gems II", chapter 25 on temporally reliable motion
  vectors, for following things in mirrors.
- NVIDIA's path tracing sample, RTXPT, follows mirrors and glass with "stable
  planes", a relative of this method: https://github.com/NVIDIA-RTX/RTXPT
