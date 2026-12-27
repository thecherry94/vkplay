# A town out of one street

## Why

Everything so far was made for a street or a courtyard. A game wants a town. What breaks first when a world grows? One can guess. We had: a plan, written
with care, that named two things. One was right. The other hardly mattered, and what cost most was not on the list.

So this chapter begins without any repair. It puts the [night lane](../05b-air-fire-water-glass/01-a-street-at-night.md) there 1, 4, 16 and 64 times, side by side, and
looks at a table.

    vkplay --model assets/models/night_alley/night_alley.gltf --set copies=64 ...

{{figure: figures/07-town.png}}

That is no town anybody would want to walk through. It is a yardstick. Nothing in it is new, so whatever changes has to do with size alone.

## The idea

A world has three prices, and copies tell them apart.

1. **How much is stored.** Vertices, triangles, textures, the trees that rays search. A copy of a house needs none of it again. It needs a place, 80 bytes.
2. **How much is placed.** Whoever goes through all objects, one by one, pays for each copy.
3. **How far one has to look.** A ray that leaves the lane now meets another one, where before there was sky.

The first should not grow at all here, and the third a little. The second is the dangerous one, because nobody decides to pay it. It comes with every loop that says "for each object".

## The details

**First the table.** The camera stands in the middle lane and sees what it has always seen; the other lanes are behind walls. RTX 3080, 1920×1080 made by
[Ray Reconstruction](../05-real-time/07-ray-reconstruction.md) from 1280×720, before anything was done:

| copies | 1 | 4 | 16 | 64 |
|---|---|---|---|---|
| objects | 934 | 3736 | 14 944 | 59 776 |
| frame, ms | 6.85 | 7.44 | 8.05 | 10.16 |
| of it G-buffer | 0.18 | 0.38 | 0.92 | 2.61 |
| of it paths | 2.14 | 2.49 | 2.63 | 3.09 |
| processor, ms per frame | 0.3 | 0.7 | 1.6 to 3.0 | 4.5 to 8.9 |
| triangles in one piece, MiB | 41.9 | 167.6 | 670.4 | gone |
| vertices, indices, structures, MiB | 20.1 | 20.1 | 20.1 | 20.1 |
| textures, MiB | 110.6 | 110.6 | 110.6 | 110.6 |
| list of lamps, with regions, MiB | 6.3 | 8.4 | 16.3 | 52.4 |
| loading, s | 0.7 | 1.5 | 4.8 | 6.1 |

The picture is nearly the same, and it takes half as long again. (The processor had other work beside this, more at one time than at another.) Three things in the table deserve a look: a number that grows and then is gone, a small one that has become
fourteen times as large, and one that is not about the card at all.

**The table that was lost.** [Triangles in one piece](../05-real-time/03-faster-paths.md#the-details) had been stored where they stand in the world: one read at a hit, and
everything is known. That is the first price paid as if it were the second. 457 604 triangles stand in one lane, 96 bytes each. At 19 lanes they are more than the 2²³ we allow, and then the whole scene
went without:

{{diagram: diagrams/town-triangles.svg}}

The cure was there already. Things that [move](../06-moving-worlds/01-things-that-move.md#the-details) have no lasting place in the world, so their triangles are kept as they are in the file, and the hit is brought
to its place by the object's matrix. What stands in 64 places can be treated the same. The table then has 29 MiB, however many lanes there are.

It is not free. To read the matrix and turn six directions takes the paths 9 % longer in the lane and 4 % in the dyer's court. So a scene that is small enough stays as it was: up to a million
triangles, 96 MiB, everything lies in the world. The limit is one number, and it says what it buys. (Whether large scenes need the table at all we asked two days later: [Lighter triangles](05-lighter-triangles.md).)

**What stands behind walls.** The rasterizer takes every triangle in the camera's view, moves its corners, and finds out only then that a wall was in front.
[Skipping what is out of view](../02-real-scenes/09-view-culling.md) does not help: with 64 lanes, 23 181 objects with 11.6 million triangles are in view, and we draw them twice, first for the depth
and then for the surface. At 160×90 pixels it takes just as long. So the pixels do not matter, only the triangles. And the processor has to name each
object. That takes it 4.5 to 8.9 ms, at worst nearly as long as the card needs for the whole frame.

There is a usual cure, *occlusion culling*. Draw what was visible in the last frame, shrink its depth to a pyramid, hold the box of every other object against it, draw
what appears. It works, and it is much code: the card has to write its own list of what to draw.

But we have a structure that finds the nearest thing without looking at what is behind: the one for rays. So the **view ray**, the ray through a pixel from the eye, can do what
triangles did. It is the first ray that every path tracer sends. Ours had never needed it, because one lane is drawn faster than searched.

{{diagram: diagrams/town-gbuffer.svg}}

The rays need the same time for one lane and for 64. The processor says once that there is a picture to fill, and is done.

One lane is still drawn faster, 0.18 ms against 0.28. So both ways stay, and the number of triangles that stand in the scene decides: above a million, rays. It is the same number as
for the table, by chance. The two cross somewhere between two lanes and four.

**The same picture.** Whatever reads the G-buffer must not notice who has filled it. Three things had to be right.

*Where?* A rasterizer asks for the middle of each pixel, and so does the ray. A thin wire that the one misses the other misses too.

*How fine?* A texture far away must be read from a [coarser level](../01-interactive-core/06-textures-and-mipmaps.md), or it glitters. The rasterizer always works on 2×2 pixels at a time, and
takes from the neighbours how fast the texture runs. A ray has no neighbour that is sure to hit the same triangle. But the triangle is flat. So we ask where the rays of the next
pixels, right and down, *would* meet its plane. The answer is exact, and even a little better than the rasterizer's, which is the same for all four pixels.

*From which side?* Walls of one-sided material are seen from the front only. A path must meet both sides, or light would pour through, but the camera looks through backs. The hardware can skip them for one ray and not for another, if
the object allows it.

**No triangle at all.** At first the rays still went through the rasterizer: one large triangle over the whole picture, and its pixel shader sent the ray. That was the shortest way to the images of the G-buffer, which are made to be drawn into. But a rasterizer hands out pixels in blocks of two by two, for the sake of neighbours that we do not ask, and behind each pixel shader stand steps that we do not need: a
depth to compare, colours to blend. A *compute shader* leaves all that out, and writes into the same images as numbers. Two of them had to give way. No shader can store into a depth buffer, so there is a second image for the depth, of plain numbers with 32 bits. And none can store a colour with the steps of sRGB, so the shader does that sum itself and writes through a second view of the same bytes. The sky is
written in the same go. In the [open land](04-open-land.md) the G-buffer then takes 0.65 ms instead of 0.91, in the town 0.26 instead of 0.32.

{{code: src/base/gbuffer.cpp#stored}}

**Sixteen panes of a street.** Light [asks a short list](../05b-air-fire-water-glass/08-glass.md) which panes it passes, and the list holds 16 pieces. A lane has five. The list used to be made at the start, of the largest panes in
the scene, so among four lanes a window next to the camera could be missing while one behind three walls was there. Now the processor chooses in every frame. What counts is how much of all directions a
pane covers, seen from the camera:

    covers = area / (distance² + area)

But then a pane comes into the list and another one leaves it while one is walking, and light would jump. So the last ones on the list let go slowly. If c is what a pane covers and c₁₇ what the first one
covers that is left out, it does only

    share = c / c₁₇ − 1, from 0 to 1

of what it does to light. When the two trade places, both are at zero, and nobody can see it. With 16 or fewer panes nothing changes.

**What the paths pay for.** After all this the paths still took 2.89 ms among 64 lanes instead of 2.14. One is tempted to say that this is the price for looking further.
It was mostly something else. Each line is a run in which one thing was left out or changed:

| of the 0.75 ms | |
|---|---|
| every ray asks 16 panes, not five | 0.10 |
| the paths run beside a search for panes that are behind walls | 0.13 |
| repeated triangles are brought to their place | 0.17 |
| lamps are chosen among groups half a lane long | 0.06 |
| the rest: rays do meet more | 0.3 |

The first: a pane that covers less than half a per cent of all directions does hardly anything to the light where we are. Such panes fade out in the same way as above, and six are left. The second:
panes are looked for wherever their boxes are on the screen, and boxes do not know of walls. That search and the paths need nothing of each other, so there was
[no wait between them](../05b-air-fire-water-glass/13-the-rest-of-the-frame.md). With one it goes faster. The third is the price of the small table, and we pay it.

**Lamps.** The plan had said: the [regions](../05-real-time/10-one-ray-for-all-lights.md) that know which lamps are close grow from 1.5 to 6 metres, so the choice gets blurred, and
the picture grainy, without any warning. All of that happens. But who sees it? The noise that an eye sees behind Ray Reconstruction, in the unit in which a difference of 6.9 between two films
was [not noticed](../06-moving-worlds/03-shadows-on-time.md#what-went-wrong):

| clip | one lane | among 64 | with more groups |
|---|---|---|---|
| past the puddle | 21.1 ± 0.3 | 21.9 ± 0.3 | |
| before the shop | 9.15 ± 0.04 | 10.2 ± 0.5 | 9.7 ± 0.1 |
| the lane the other way | 12.3 ± 0.2 | 13.5 ± 0.3 | 13.0 ± 0.2 |
| behind the houses, where no lamp reaches | 0.87 ± 0.01 | 0.91 ± 0.01 | 0.94 ± 0.03 |

A tenth more, and nobody will notice. A box of fine regions that travels with the camera was designed already, with tables made anew on another thread. It was not built. What was built are more groups of lamps,
one for each 1024 triangles that glow. That is one line, and it is there for the 0.06 ms. (By now it is one for each 256, for a reason that only [a real town](03-a-town-of-parts.md#the-details) showed.)

## In our code

The model many times, and what moves still last:

{{code: src/base/model_copies.cpp#copies}}

Which triangles are kept once:

{{code: src/base/compact_triangles.cpp#compact}}

{{code: src/base/shaders/compact.slang#place}}

The view ray, and the slopes that a rasterizer has from its neighbours:

{{code: src/scenes/model/traced.slang#find-visible}}

{{code: src/scenes/model/traced.slang#slopes}}

{{code: src/scenes/model/traced.slang#traced}}

{{code: src/scenes/model/traced.slang#store}}

What a triangle drawn and a ray have in common from there on:

{{code: src/scenes/model/visible_surface.slang#seen}}

A pane that leaves the list lets go slowly:

{{code: src/base/panes.cpp#choose-panes}}

## Checking it

**The table again.** The same lanes, the same card:

| copies | 1 | 4 | 16 | 64 |
|---|---|---|---|---|
| frame, ms | 6.68 | 7.00 | 7.20 | 7.18 |
| of it G-buffer | 0.18 | 0.26 | 0.26 | 0.28 |
| of it paths | 2.17 | 2.38 | 2.59 | 2.57 |
| processor, ms per frame | 0.24 | 0.14 | 0.17 | 0.22 |
| triangles in one piece, MiB | 41.9 | 29.1 | 29.1 | 29.3 |
| top level of the structures, MiB | 0.1 | 0.5 | 1.9 | 7.7 |
| places of all objects, MiB | 0.1 | 0.3 | 1.1 | 4.6 |
| list of lamps, with regions, MiB | 6.3 | 8.4 | 16.8 | 71.3 |
| loading, s | 0.7 | 1.1 | 2.7 | 6.4 |

    python tools/measure/copies.py --runs 2

(The figure: `--camera -14,22,38,-20,-28 --set copies=64 --set exposure=3.4`.)

64 lanes cost 7 % more than one, before it was 48. (0.2 ms of the 6.85 in the first table went away in [another chapter](../05b-air-fire-water-glass/13-the-rest-of-the-frame.md).) With
rain, fog, steam and somebody who walks through, 8.14 ms become 8.75, 7 % again.

What is stored of the geometry does not grow. What still grows are places, and lamps: each lamp stands in the list where it is in the world. And loading: 3.6 of the 6.4 s look for
[edges that drip](../05b-air-fire-water-glass/09-water-that-runs.md) in all 64 lanes, one by one. That is the next loop that says *for each object*, and [the next chapter](02-opening-quickly.md) is about it.

**One copy is the scene itself.** Four pictures, with Ray Reconstruction, our own denoiser and the reference, are the same files as before this chapter. `copies_one_is_the_model` asks that too.

**Copies are where they should be.** `copies_rays_0` looks down on 16 of them with view 8: a ray must find what was drawn. Mistake 360 draws each copy where its neighbour stands. What cannot be numbered is refused with
the reason, before anything reaches the card: 115 lanes fit, and then the list of lamps is full.

**Shared triangles.** `moving_hits` looks up 100 000 hits in both ways, on objects turned, stretched and mirrored. `copies_light_*` traces nine copies of a yard in the rain with the same random numbers, with the
table and without: the same light to a thousandth. With mistake 104 all copies are taken for the first.

**Rays against triangles.** `view_rays_*` fills the G-buffer both ways and compares colours and normals: through leaves, on floors seen at a slant, from below through a ground that has no back, with things that move
and things that bend, wet and dry. On the processor's Vulkan driver 0 to 7 pixels in 100 differ by more than three steps, all of them on edges or where a texture runs away at a slant. Mistakes: 364 (textures always at
their finest), 365 (backs are seen) and 942 (colours are stored without the steps of sRGB).

In motion, one second each, the same random numbers, and beside it two films that differ in nothing but those:

| clip | drawn against rays | drawn, other random numbers |
|---|---|---|
| past the puddle | 7.1 | 30.2 |
| before the shop | 3.5 | 13.2 |
| the court with its leaves | 1.8 | 9.3 |
| the vat | 2.5 | 9.9 |

And the films made by rays are no noisier: 20.7 and 21.4, 9.2 and 9.3, 6.6 and 6.6, 7.1 and 7.0.

    python tools/films/films.py film rays --clip court --seeds 2 -- renderer=2 upscaler=3 quality=1 view_rays=1

**Panes.** `panes` walks along a street with 200 of them. From one picture to the next none changes what it does by more than 1.7 %. If one came and went at once (mistake 362) it would be 100. And `glass_cpu_mean_363`
sees to it that the shader listens to the shares at all.

## What went wrong

**The plan was wrong about the largest item.** It had left the rasterizer alone, for a good reason: 2 to 4 % of the frame. That was measured, with one lane. With 64 it was 26 %. A share of the frame is
true for the scene in which it was measured and for no other.

**So was the first explanation.** A fifth of all lamps are chosen without asking where they are, since [nobody knows what is in the way](../05-real-time/10-one-ray-for-all-lights.md#the-details). With 64 lanes, nearly all of these
stand in other lanes. Long rays, all for nothing: there the time must go! Kept to 30 metres around, the paths became 0.02 ms faster, and at 15 metres 0.04. It had sounded so good.

**Code that never runs.** The first trial of the view rays took 0.25 ms, the finished ones took 0.35, because of wet ground in a dry scene. The story is told in [How a GPU runs a shader](../05-real-time/02-how-a-gpu-runs-a-shader.md#what-went-wrong). With two shaders, dry and wet, it is 0.28.

**A gain that another pass paid.** When the rays had moved from a pixel shader into a compute shader, the G-buffer was 0.25 ms shorter, and the whole frame 0.06. The paths, two passes later, had become 0.19 ms longer, although every image they read was the same. Was it the images, which could not be compressed any more? The old shader wrote into the very same ones, and the paths were quick again. Was it what
stood in them? Then drawing first and calculating over it would have helped, and it did not. What did help was a wait for everything, put between the two by chance. So we took it apart. Of all the things one can wait for, one matters: *that the card may read its next orders from a buffer*. Nothing of ours does that. But this wait is kept at the front of the card, where orders come in, and not where shaders
run. NVIDIA does not say what else happens there. With it the paths take 1.75 instead of 1.93 ms, and the frame has its quarter of a millisecond. (Would it help between all passes? No: nothing in the land and in the court, and 0.07 ms more in the town and in the lane.)

{{code: src/base/gbuffer.cpp#front-wait}}

We had met it before, without knowing. When fog, steam and rain sent their rays *before* the paths, the paths became slower by the same amount, and we [wrote](../05b-air-fire-water-glass/13-the-rest-of-the-frame.md#the-details) that we did not know why. We still do not. But whoever looks at the time of one pass alone, and not at the frame, never notices.

**Twelve bytes too many.** A day later the gain was gone. The G-buffer took 0.90 ms again, and nobody had touched the waits. Somebody had taught both ways to a surface how rough a [small round thing](../05-real-time/11-mirrors.md) looks, for which they need to know how the normal turns to the next pixel, to the right and down: six numbers. They were worked out with the corners and used
after the textures, so each thread had to remember them in between, and there was no register left. For the pixel shader it had been the same price all along, so nobody could see it there. Now the six become one *before* the textures are read. The same picture, 0.65 ms. A test counts what this shader remembers, [as for the paths](../05-real-time/02-how-a-gpu-runs-a-shader.md), and it fails before anybody has to measure.

**The table that was to be small everywhere.** At first, whatever stands in two places was kept once, always. It cost one lane 9 % of its paths to save 13 MiB that nobody missed. The limit came after that.

**A driver that crashes at the second look.** Our tests also run on computers without a graphics card, where Mesa's Vulkan driver *lavapipe* lets the processor draw. There the pixel shader died as soon as it read *two* textures whose
numbers differ from pixel to pixel. One such read was fine, and so were five of them in a loop. It reads them in a loop now. The card does not mind.

**What was tried and left out**, all at 64 lanes:

| Idea | Paths |
|---|---|
| the broad fifth of the lamp choice kept to 30 m, to 15 m | -0.02, -0.04 ms |
| 1024 groups of lamps instead of 568 | +0.02 |
| regions of 1.5 m around the camera, fine groups there, both | +0.06, -0.09, -0.12 |
| the matrix of a shared triangle read before it is known to be needed | 0.00 |
| its directions blended first and turned once, for things that are not stretched | -0.06 alone, 0.00 where both ways are in the shader |
| panes not looked for a second time | -0.01 |
| panes after the paths instead of before | as with the wait at 64 lanes, nothing at one |

Not built: occlusion culling. It would draw what is visible, about one lane, and that alone takes 0.18 ms. The pyramid, the test of 59 776 boxes and the second pass would
have to fit into the 0.1 ms that are left up to the rays.

## Try it yourself

**1. Sixteen lanes.** With `copies=16` the lane stands there sixteen times, behind walls where nobody sees it. Which pass takes longer for it if the G-buffer is drawn triangle by triangle? Measure it with `view_rays=0`, then with `view_rays=1`, and both again with `copies=1`:

    vkplay --model assets/models/night_alley/night_alley.gltf \
        --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0 \
        --camera 0.1,1.15,4.9,0,-4 --size 1920x1080 --frames 150 \
        --set renderer=2 --set upscaler=3 --set quality=3 --set copies=16 --set view_rays=0 --benchmark x.json

### Answers

**1.** `gbuffer`, on an RTX 3080 from 0.16 to 0.88 ms, although the picture is the same. With rays it takes 0.20 in both cases. Triangles are worth it in one lane and a disaster in sixteen, and the program changes over by itself, at a million of them.

## Further reading

- Aleksander Netzel and Tiago Costa, [Ray Tracing Open Worlds in Unreal Engine 5](https://advances.realtimerendering.com/s2022/index.html), 2022: what enters the structures of a city, and what it costs
- Tomas Akenine-Möller and others, *Texture Level of Detail Strategies for Real-Time Ray Tracing*, in [Ray Tracing Gems](https://link.springer.com/book/10.1007/978-1-4842-4427-2), chapter 20, 2019: slopes for rays, exact and cheaper ones
- Arseny Kapoulkine, [niagara](https://github.com/zeux/niagara): occlusion culling in two passes, in Vulkan and small enough to read
