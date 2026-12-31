# A network that removes noise

## Why

Our [denoiser](05-denoising.md) is a set of rules written by hand: which neighbours show
the same light, which old pixel is still right. After it comes an
[upscaler](01-motion-and-history.md), with rules of its own. The first
smooths away exactly the fine detail from which the second would have built its
larger picture.

NVIDIA's DLSS does this work with neural networks that were trained on finished
pictures. **Super Resolution** is the part that enlarges a clean picture. **Ray
Reconstruction** takes the noisy one and does both steps at once.

It is a closed library for one maker's GPUs. So it stays an option: nothing
in the renderer depends on it, and without it our own denoiser and upscaler
do the work. Where it runs, it has become the standard. Why is told
[below](#checking-it), under *What we look at today*.

## The idea

As for our own filter, light and surface are [kept
apart](04-real-time-paths.md#the-idea). A wall
with a poster looks noisy as a whole, but the poster is not noisy at all; the
G-buffer has it.

So the network gets, besides the noisy picture, clean pictures of everything
the renderer knows for certain. These are the **guides**: images that say what
the surface in a pixel is like, without any light and without any noise. With
them it can divide the surface's colour out, smooth the light over a wide
area, and put the poster back in full sharpness.

What it wants to know:

| Guide | The question it answers |
|---|---|
| depth, motion | Where was this point in the last picture? |
| diffuse albedo | What colour does the surface scatter back? |
| specular albedo | How much, and in which colour, does it mirror? |
| normal | Which neighbours face the same way and get the same light? |
| roughness | How sharp are its reflections? |
| motion of the reflection, or its distance | How does the thing in the mirror move? |

## The details

**The last row** is the least obvious. What is seen in a mirror moves as if it stood
behind it, which our [denoiser](05-denoising.md#the-details) has to know as well. Walk past
a mirror 5 m away that shows something
15 m from it: the image in it moves like a thing 20 m away, a quarter as far
on the screen as the frame. With the wall's motion vector, the history of the
reflection would be fetched from the wrong place and smeared. From the
distance and the camera's matrices the network works out the right one, as long
as the thing itself stands still. We began with that. By now it gets the motion
itself, and in smooth mirrors even more: [Looking through mirrors](11-mirrors.md#the-details).

We find that distance with one extra ray in the exact mirror
direction, by now only [where there is a mirror](../05b-air-fire-water-glass/13-the-rest-of-the-frame.md). The path tracer has such a distance for free, but in a random
direction, and a guide must not be noisy.

**How much a surface mirrors** depends on the angle. The specular albedo is the
share of light, arriving evenly from everywhere, that leaves towards the
viewer. Calculating it means an integral over all directions; NVIDIA's guide
gives a fitted formula, and our material adds the light that meets several
facets. Against sampling the real material:

| Roughness | 0.1 | 0.25 | 0.5 | 0.75 | 1.0 |
|---|---|---|---|---|---|
| Gold, largest error at any angle | 0.03 | 0.03 | 0.04 | 0.11 | 0.21 |
| the same up to 72 degrees from the normal | 0.03 | 0.03 | 0.02 | 0.04 | 0.09 |

**Roughness as painted.** The formula works with roughness squared. The image
handed over must hold the plain value; it is squared on the other side.

**Linear, not sRGB.** The albedos are factors in a calculation with light. We
keep them as 16-bit floats.

**The sky** has no surface. The guide names values for it: diffuse 0.5,
everything else 0, and 65504, the largest 16-bit float, for a reflection that
meets nothing.

**What glows** is not mentioned there. A lamp or a screen usually has a black
base colour, so the guides would say "nothing here" where the picture is
brightest. We put the glow, squeezed into 0 to 1, where the diffuse albedo
would be, if it is the larger of the two.

**Signs.** Motion is previous minus current, in render pixels, y down. The
jitter is how far the *picture* moves. NVIDIA's own example hands over the
opposite of its jitter, which looks like a contradiction until one sees that
it moves the *sampling point*: a sample taken further to the right moves the
picture to the left.

**Matrices.** The guide asks for "row major order" and "left multiplication".
We have neither: columns, and the matrix on the left of the point. The two
differences cancel. A point written as a row, times the transposed matrix, is
the same sum of products, and a transposed matrix stored by rows is, number for
number, the original stored by columns. So nothing is to be done, which is worth
a test, because the usual reflex is to transpose once. Only the projection's y
has to be turned over: Vulkan's points down, the network expects it to point up.

**Random numbers** must be independent from pixel to pixel and from frame to
frame. The usual well-spread patterns, chosen to look pleasant in a single
frame, would be taken for texture. Our shadow rays used the same numbers in
every frame, so that a still picture stands still; for Ray Reconstruction
they change.

**Jitter.** At half size our upscaler goes through 32 places per pixel, at full
size through 8. Here it is always at least 32.

**A picture per frame.** The noisy picture can come from the [real-time
paths](04-real-time-paths.md) (`renderer=2`) or from the reference path tracer
(`renderer=1`), with which everything in this chapter was measured. That one adds up samples as
long as nothing changes. For Ray Reconstruction it starts anew every frame, with one
sample through the middle of each pixel, since the whole picture is shifted by
the jitter already. The limit on work per frame still holds. One sample with 8 bounces
fits up to 3840x2160; from there on lamps are found by chance, and only then the
number of bounces is lowered, rather than a part of the picture left out.

**What it costs.** From 960x540 to 1920x1080 it takes 4.05 ms on the RTX 2000 Ada, against 2.32 ms for
Super Resolution, and 6.26 ms from 1280x720. NVIDIA's tables name 1.33 ms for an RTX 4070, and 154 MB
of memory. The guide images take 40 bytes per render
pixel, 20.7 MB at 960x540.

**Which pixels cost?** The larger part of a frame is this network, so we asked what its price depends on. Seventeen pairs of sizes on an RTX 3080 fit one line, at most 0.25 ms off:

    ms = 0.2 + 0.26 · (million pixels shown) + 3.9 · (million pixels rendered)

What comes out is nearly free, what goes in is not. So a large screen is not the trouble, but that people render more for it. A screen of 2560×1440, in ms:

| Rendered | Share of the height | Ray Reconstruction | Whole frame, dry lane at night |
|---|---|---|---|
| 1280×720 | 0.5 | 4.82 | 9.33 |
| 960×540 | 0.375 | 3.08 | 5.67 |
| 853×480 | 0.333 | 2.69 | 4.88 |

The middle one is no mode of NVIDIA's. Asked which sizes it allows, the library names 1280×720 as the smallest for "performance" and nothing but 853×480 for "ultra performance". It takes the one between them all the same, and the picture is where one expects it: in a
view of the lane it is 7.6 steps of 255 away from the reference, those of its neighbours 7.0 and 7.9. With `render_lines=540` so many lines are rendered whatever the screen. Since nobody promises that this will go on, a refusal is no disaster: the smallest mode takes over that has at least as many lines. Everything that
depends on the size has to follow the *true* one: the jitter goes through 57 places instead of 32, and textures are read 1.4 levels finer than their size on the small picture would ask for, and another one finer as in all modes.

{{code: src/base/upscaler.h#set-up}}

What else we tried, all on the same card: older versions of the network (`D` and `E` in NVIDIA's list) save 0.35 ms at most of 4.9, and leave twice as much of an old mirror image. Its sibling without a denoiser, Super Resolution, takes half the time and leaves blotches on every wall when it gets noisy light. And the network
can be told to work on a part of the picture only: without a sky that fills the upper 40 % it takes 2.97 ms instead of 4.61, with no seam in a still picture. But the size of that part has to stay the same from frame to frame. Rows of nothing but sky are a quarter of the picture on a walk through open land, and none in a town.

### As sharp as there is time for

540 lines were chosen with films of a street, seen on a phone. In space, on a monitor of 2560x1440, the verdict was another: "like if I was someone who needed glasses but forgot them and I can't see so well especially at a distance". Small far things are what such a picture has least of. At 540 lines the name above a harbour 2.5 km away is a white smear, at 960 one reads it.

{{figure: figures/10-sharper.png}}

All lines of the screen would be best, and an RTX 3080 needs 24 ms for them outside that station, 12 for 960, 8 for 720 and 5 for 540. In a fight between rocks each of these is a third cheaper. So a window in space decides by itself. `sharpness_step` takes the time of the last 31 frames, guesses what another size would cost, and goes to the largest that stays below 15 ms:

{{code: src/base/sharpness.cpp#sharpness}}

The guess is simple: 2 ms do not depend on the size, the rest grows with the number of pixels. For both places that were measured it is right within half a millisecond, so nothing has to be tried out. Ray Reconstruction cannot change its size on the way; it begins anew, which is one frame of 30 ms and then four that are softer. Therefore it happens in steps and seldom: down when it has been too slow for 1.8 s (0.7 s if it is slower than the budget by a third), up after 5 s with room to spare, after 20 if the last step was one down, and at once when the picture changes altogether, as at a door to another room. The key L chooses by hand, and whoever names `render_lines` gets just these. Everything without a window draws 540 as before, so tests and measurements stay what they were.

It was 0.7 s for everything until the end of 2026. Then the logs of two flights had four steps down in eight minutes, and each means twenty seconds or more of a softer picture. Weapons that unfold, a station that arrives, a tree of the scene that has grown old: each was suspected, and none was it. The paths of the same frames took 1.0 ms in one run and 3.1 in another, though the picture at that frame is the same every time. What told it was half the load: at 540 lines the time went up at frame 560 to 600, at 1080 at frame 220, and both times three seconds after the start by the clock. So it is the card and not the scene, probably its heat: it reports that it slows itself down, from 1950 to about 1600 MHz, from about two seconds after the start on. Rays that jump about in memory suffer most, up to four times, the network of the upscaler hardly at all. It is over after a second or so, in which there are still 54 pictures a second or more. Waiting for that costs less than softening the picture.

## In our code

What goes in:

{{code: src/base/dlss_rr.h#inputs}}

The signs and matrices, derived:

{{code: src/base/dlss_rr.cpp#signs}}

Asking for the network, and handing it a frame:

{{code: src/base/dlss_rr.cpp#create-feature}}

{{code: src/base/dlss_rr.cpp#evaluate}}

Both kinds of DLSS run through NVIDIA's NGX library. What they share, above
all the question whether they can run here and if not why, is in one place:

{{code: src/base/ngx.cpp#availability}}

The guides, and the arithmetic behind them:

{{code: src/base/shaders/guides_core.slang#guides}}

{{code: src/base/shaders/guides_core.slang#environment-brdf}}

{{code: src/base/shaders/guides.slang#reflection-distance}}

One picture per frame, whatever was asked for:

{{code: src/base/pathtracer.cpp#one-frame}}

And the scene, which puts it together:

{{code: src/scenes/model/enlarging.cpp#reconstruct}}

## Checking it

    vkplay --model assets/models/path_scene.gltf --camera 0,1.5,3.5,0,0 --set renderer=1 --set upscaler=3 --set quality=3 --screenshot x.png

`quality` goes from 0 (full size) to 4 (a third); 3 is half size.
`reflections=0` says nothing about reflections, `1` how far away they are, `2` lets it look through mirrors. With `renderer=0` the
rasterizer's light goes in instead of the path tracer's.

Without a GPU:

- `guides_on_cpu` runs the guides' shader code as C++ and compares the specular
  albedo with 4000 samples of the material per angle.
- `upscaler_conventions` checks the matrices as the guide describes their use,
  and the moving mirror's arithmetic against the camera's projection. It also
  tries the noisy test pattern on a simple accumulator: error 0.393 for plain
  enlarging, 0.158 with the right signs, 0.187 to 0.221 with a wrong jitter,
  0.279 and 0.280 with a wrong motion. So the pattern can tell the signs apart.
- `path_cpu_centred_*` renders only glowing surfaces with two seeds. If every
  path goes through its pixel's centre, the two files are identical.

With one:

- `gpu_dlss_rr` shows that pattern to Ray Reconstruction. It must come out with
  less than half the error of plain enlarging, and every wrong sign must be
  worse. For a moving mirror the distance must bring the error down by at least
  a third against no distance and against a y axis turned over.
- `dlss_rr_renderer_0` and `_1` run it in the scene, with the validation layers.
  The log must not say that it gave up, and the last picture is compared with the
  same view without it: the light of the whole may be off by 3 %, that of 95 of 100
  blocks of 16x16 pixels by 10 %, that of any block by 35 %. (That is two to four times
  what the first picture was off by: 0.8, 5.1 and 16 %.)
  With bounces that lose their colour, mistake 25, it must be refused.

{{code: src/scenes/model/check_path.cpp#near}}

The first test on the RTX 2000 Ada, 640x360 to 1280x720:

| | Error |
|--|--|
| plain enlarging | 0.377 |
| Ray Reconstruction | 0.065 |
| with a wrong sign in the motion | 0.084 to 0.088 |
| with a wrong sign in the jitter | 0.129 to 0.293 |
| moving mirror, plain enlarging | 0.381 |
| moving mirror, without the distance | 0.221 |
| moving mirror, with the distance | 0.108 |

In the dyer's court, 1920x1080 output, paths of up to 8 bounces, median ms with the camera
turning, the better of two runs, other programs busy on the CPU:

| Paths traced at | Early roulette | paths | Ray Reconstruction | whole frame |
|--|--|--|--|--|
| 960x540 (performance) | off, as `fast` has it | 4.34 | 4.16 | 9.23 |
| 960x540 | on | 3.17 | 4.09 | 7.98 |
| 1280x720 (quality) | off, as `fast` has it | 7.62 | 6.45 | 15.16 |
| 1280x720 | on | 5.49 | 6.33 | 12.92 |

A frame at 60 per second may take 16.7 ms, so the quality mode fits with 1.5 ms
to spare. In a window on a 60 Hz screen, none of 300 frames was late in that mode.

**Beside our own filter.** At first ours was much faster: from 960x540 the network took 4.16 ms, our
denoiser 1.67 and our upscaler 0.49. Since then ours has learned more. With the real-time paths of
[One ray for all lights](10-one-ray-for-all-lights.md), before they remembered less, a
frame from 1280x720 took 15.85 ms with the network in the covered passage, and 15.16 with our
denoiser and Super Resolution behind it. The network's picture is better: with ours, dark floors lose the
joints between their bricks. It is calmer, too, as the films in the [next
chapter](08-choosing-lamps.md#checking-it) show.

**What we look at today.** [Blind tests](06-judging-moving-pictures.md#checking-it) with a person decided that. They found no fault in clips made with Ray Reconstruction, and the same fault in all that were made with our own filter. Since then the picture is tuned
for the network and judged with it, and our own filter rests: it stays for all other cards. A walk through our [night
lane](../05b-air-fire-water-glass/01-a-street-at-night.md) at `quality` 1, 2, 3 and 4 looked fine to them every time. So `scripts/show`, which opens our scenes in a window, now
renders 960x540 and lets the network make 1920x1080 of that (`quality=3`). At 4, a ninth of the pixels, a face seen close up was a little more blurry. On
an RTX 3080 a frame of that walk takes 5.59 ms at quality 3 and 8.98 at quality 1, and about half of it is the network. Many measurements in the
next chapters are at quality 1, which was the usual one until then.

{{figure: figures/05-ray-reconstruction.png}}

    vkplay --model assets/models/showcase/showcase.gltf --camera 0.3,1.35,-1.4,28,-10
           --set sun_azimuth=62 --set sun_elevation=40 --set sun_size=0.53 --set exposure=1.5
           --size 1920x1080 --set renderer=1 --set upscaler=3 --set quality=3 --frames 60 ...

The left third is all the network gets from one frame. The middle is its picture
after 60 of them, the right one the reference with 1500 paths per pixel. Colour
and brightness are right (for the whole court within 2 % on average), and the
grain is gone. The dents of the vat show only in reflections, and they are there. That was not
always so: see [below](#what-went-wrong).

## What went wrong

**Upside down.** The guide does not say which way the projection's y axis
points. NVIDIA's Vulkan sample leaves Vulkan's flip in, so we did too, and noted
the doubt. The first run on a GPU answered it: with y down the mirror's error was
0.222, the same as without telling the distance at all, and 0.108 with y up.
Nothing had failed; in a scene, reflections would have been a little blurred in
motion, and that would have been taken for the best the network can do.

**An error that is not ours.** The very first frame was stopped by the validation
layers: a write to an image that nobody had waited for. The image is one the
library makes for itself, and so are both steps. We now let such messages pass,
under narrow conditions: they are about waiting, they come while the library
records, and every object they name is its own. A single image of ours in the
message, and it counts again. `upscaler_conventions` checks that.

**A test that was content with a promise.** `dlss_rr_renderer_*` asked only for
the line in the log that Ray Reconstruction had been set up. Had it then refused to
work, the program would have shown one black frame, gone on without it and ended
with "no error". The tests of DLSS had the same hole: on a picture that stands still our
own upscaler, which takes over, is as good. No run is known in which that
happened, but the tests would not have told us either.

**The code that was never compiled.** The switch for Ray Reconstruction was
used in the build script and never declared, and CMake takes an unknown name
for "off". So every build used the stand-in for builds without the
SDK. All tests passed, and the script said so in one
line among hundreds. It was noticed
only when the library was missing beside the program. A feature that may be
absent without an error needs somebody to look whether it is there.

**A formula trusted too far.** The specular albedo was expected to be within
0.06 everywhere. For very rough metal at grazing angles it is off by 0.21, and
an independent calculation showed that the test was right and the fit is that
coarse. It stayed, because it is the formula NVIDIA names; the test now
states what it can do. The first version also lacked the light that meets
several facets, which is a mistake of our own: with it left out the error for
rough gold is 0.68.

**No reflection for blue.** NVIDIA's version of the formula drops part of the
mirrored light when the *green* part of the surface's reflectance is below
0.02, as a way to mark materials without any reflection. A pure blue metal has
no green. Ours leaves that factor out.

**Two owners of one number.** The option "through the middle of the pixel" went
into an unused number of the path tracer's settings. At the same time, faster
variants of the path tracer were written elsewhere and took the same one.
Merged carelessly, one option would have switched on the other. It showed
because the work was merged before it was finished.

**What if it refuses?** The library may say no in any frame. The renderer then
shows one black frame and goes on without it, or so the code said. Nobody had
tried. When the refusal was made up (`break=49`), validation stopped the frame:
the picture was cleared to black without waiting for the change of its layout.
Nor had any test ever changed the upscaler in the middle of a run, which
anybody does who uses the panel. `--set upscaler=3@9` now does it in frame 9, and at once found
another case: without memory for the new images, the next frames would have been drawn into
images that do not exist.

**Five thousand guests.** One night a test lost the graphics card: a shader got no memory for its
own variables. The shader was right. The computer had run out of memory, 180 of 182 GB,
because 5000 copies of a small program were waiting for something: NVIDIA's updater. It is started by
the driver whenever a program asks NVIDIA's library anything at all, and ours asked at every start
which extensions DLSS needs, wanted or not. Usually the updaters end at once. That night they hung, and
we had started 500 times. Now the short list of extensions stands in our code, the library is only asked
when DLSS is really wanted, and in tests it is also asked whether the list is still right. That question paid off
at once: our first list was one name short, and the program said which. (At first it was asked at every start with DLSS, together with
whether this computer can do it at all. The answers took [longer than all the rest](../07-large-worlds/02-opening-quickly.md).)

{{code: src/base/ngx.cpp#ngx-extensions}}

**A polished vat.** The vat in the court is hammered, but nobody could see it. In the reference its dents were there, faint; the network wiped them
away. We took that for a limit of the network and wrote so in this chapter. Then somebody walked through the court to see what a
visitor would notice, and the vat was the first thing after the walls: it looked like plastic. The dents leaned by 0.9
degrees, and that little the network seems to take for noise. Real hammer marks are deeper. A hammer with a
round face of 22 cm radius that leaves marks of 4 cm makes them 1 mm deep, and their rims lean by 5 degrees. Dents like these,
with a typical lean of 3 degrees, come through. The first trial only made the old dents three times deeper, and then everybody saw something else: they lay in level rows, like bricks. There had been
one blow in every square of a grid. Now blows fall anywhere, but not twice in the same place, and where two hollows overlap the deeper one is left.

{{code: tools/showcase_textures.cpp#hammer}}

If a detail matters, the material has to say it loudly enough to be heard above one path per pixel.

## Try it yourself

**1. A straight line.** The network makes 1920×1080 pixels out of fewer: with `quality=0` out of as many, with 1 out of two thirds each way, with 3 out of half and with 4 out of a third. Measure the time of the pass `upscale` for these four. The picture at the end is always as large, so is the time the same, or does it follow
the number of pixels that go in? Draw it over the millions of pixels that were rendered.

    vkplay --model assets/models/night_alley/night_alley.gltf \
        --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0 \
        --camera 0.1,1.15,4.9,0,-4 --size 1920x1080 --frames 120 \
        --set renderer=2 --set upscaler=3 --set quality=0 --benchmark x.json

**2. What goes in.** This is one frame of the paths, without any filter, as many paths as pixels. What share of the picture do you think is black, the lamps left out? Look at the wall at the left with its posters, and compare with what the network makes of such frames: `--set upscaler=3 --set quality=1` in place of `--set denoise=0`.
(With a network the program always makes at least 32 frames.)

    vkplay --model assets/models/night_alley/night_alley.gltf \
        --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0 \
        --camera 0.1,1.15,4.9,0,-4 --size 640x360 --frames 1 --set exposure=1.5 \
        --set renderer=2 --set denoise=0 --screenshot x.png

### Answers

**1.** On an RTX 3080 8.2, 4.2, 2.6 and 1.65 ms for 2.07, 0.92, 0.52 and 0.23 million pixels. That is a straight line: 0.8 ms whatever goes in, and 3.6 ms for each million. So nearly all of the network's work is on the small picture, and fewer pixels make not only the paths cheaper.

**2.** 44 % of all pixels are black: their one ray to a lamp was blocked, or their path found nothing. Nobody could read the posters. The network gets such pictures, with not even half as many pixels, and what the surfaces are like. That second part is why the letters come out sharp: they are in the guides, not in the light.

## Further reading

- NVIDIA, "DLSS-RR Integration Guide" and "DLSS Programming Guide", in the
  repository [DLSS](https://github.com/NVIDIA/DLSS)
- NVIDIA, [vk_denoise_dlssrr](https://github.com/nvpro-samples/vk_denoise_dlssrr), a small Vulkan example
- "Ray Tracing Gems", chapter 32, 2019: the formula for the specular albedo
- Christoph Schied and others, "Spatiotemporal Variance-Guided Filtering", High
  Performance Graphics 2017: a denoiser with rules written by hand
