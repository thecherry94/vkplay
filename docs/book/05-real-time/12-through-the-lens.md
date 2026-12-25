# Through the lens

## Why

A neon sign in a photograph taken at night has a soft light around it. In our
picture it does not: the sign is a flat white shape with a sharp edge, no
brighter than a sheet of paper beside it. The display cannot show that one of
them is a hundred times as bright as the other. The glow is how a photograph
tells us.

The second thing a camera does for us is choosing how much light to let in. In
our scenes a number has to be typed. The dyer's court needs 1.5 stops by day
and about 5 at night, and somebody who walks from the yard into a room would
have to type while walking. (A [stop](../02-real-scenes/04-hdr-and-tone-mapping.md#the-details) more is twice the light.)

## The idea

**Bloom** is light that is scattered inside a lens and lands beside the place
it belongs to. It happens to all light, not only to lamps. A few percent of
every pixel are spread over the pixels around it. Around a grey wall nobody
notices, because the wall gets back from its neighbours what it gives. Beside
a lamp the few percent are brighter than everything else there.

So there is no rule that says from which brightness on things glow, and nothing
is added: what shines around the lamp is missing in the lamp.

**Automatic exposure** measures how bright the picture is and multiplies it so
that it can be shown well, a little late, as eyes do.

## The details

**A wide blur, cheaply.** The glow reaches over half the picture. Blurring
directly over 500 pixels would be hopeless. Instead the picture is made half
as large again and again, seven times at 1920×1080, down to 15×9 pixels. Then
the way back: each image is mixed with the next smaller one, blown up. A
small image blown up is a wide blur, and the mixture of all of them is a
bright centre with a long, faint tail. Our mixture sends four fifths of the
light on to the next blurrier image each time, and the glow then falls with
distance to the power of −2.2.

{{diagram: diagrams/bloom-chain.svg}}

**Why four reads and not one.** The simplest way to halve a picture is one
read between four pixels, their average. A small bright lamp then moves in
jumps: as long as it stays within the same four pixels, the small image does
not change at all, and then a whole pixel of it changes at once. In motion
the glow pulses. Four reads, each at three quarters of a pixel from the
centre, weigh the pixels of a row 1, 3, 3, 1. A lamp then moves smoothly from
one pixel of the small image to the next. While a point of light crosses 16
pixels in steps of a quarter, the glow 8 pixels away varies by 20 % with four
reads and by 144 % with one.

**No light lost, none made.** With weights 1, 3, 3, 1 every pixel gives away
as much in total as every other. This holds as long as the small image is
exactly half as large. 1080 is halved three times without a rest, 135 is not.
Many programs stretch a little there and accept that some pixels count more
than others; for a lamp at the wrong place our calculation gave up to 74 %
more light. We keep the grid of pixels exact instead and let the last pixel
hang over the edge. Beyond the picture's end the reads are mirrored, so the
light that would leave the picture stays in it. A single pixel at such an edge
now gives between 0.96 and 1.24 of its light, all others 1.00000.

**Small numbers.** The images hold 11, 11 and 10 bits for red, green and blue,
half the memory of 16-bit numbers. Vulkan allows the GPU to cut off digits
that do not fit, which has already [cost the denoiser some light](05-denoising.md#what-went-wrong).
Over 13 passes it would add up to 3 % of the glow lost, and
6 % of its blue. We round in the shader to numbers the format holds exactly,
so nothing is left to cut off. In the final 8 bits the result differs from
that of 16-bit numbers by 0.11 of 255 typically and by 1.7 at worst.

**The price.** Three reads and two thirds of a pixel written for each pixel
of the picture, and one more read where the glow is mixed in, in the tone
mapping. On the RTX 2000 Ada at 1920×1080 that is 0.051 ms down and 0.026 ms
up.

**How bright is a picture?** The plain average is no use: one lamp decides it.
Eyes judge brightness in ratios, so we average the logarithm. Even that is
drawn down by black corners and up by lamps. So we count the pixels in a
**histogram**, a table that says how many pixels have which brightness, in
steps of a quarter of a stop. The darkest 30 % and the brightest 5 % are left
out, and the mean of the rest decides.

{{diagram: diagrams/exposure-histogram.svg}}

**Night stays night.** Fully corrected, a street at midnight would look like
one at noon. We go four fifths of the way, counted in stops. The dyer's court
under the moon has a mean of 2^−8.6; it is lightened by 4.9 stops, not by the
6.1 that would make it grey as day. (Where the scene has a [time of day](../08-sky/01-the-colour-of-the-hour.md), part of the exposure
follows from the hour itself.)

**Following slowly.** After a change the exposure goes towards its new value,
a fixed share of the remaining way per second: quickly into the light, more
slowly into the dark. The share for one frame is 1 − exp(−time · speed), and not
time · speed, so that 30 and 144 frames per second arrive at the same moment.
A jump of the camera is not a walk: there, and in the first frame, the new
value holds at once.

**One number for a whole picture** is not always enough: the sky above an evening meadow needs another than the grass.
That is a step of its own, which starts from what is measured here: [Tone by area](13-tone-by-area.md).

**Nobody waits.** The number is found on the GPU and used there, in the same
frame, through the address of a buffer. The CPU gets a copy, a frame or two
late, for the panel and for upscalers that only need a rough idea.

**Eight tables instead of one.** Thousands of threads count at once, and
pixels side by side are often equally bright: they would all queue for the
same number. Neighbouring columns therefore count in different copies of the
table, which are added up at the end. One read sees the average of four
pixels in a block of 4×4; the exposure does not need more.

## In our code

How often the picture is halved, and the passes that follow from it:

{{code: src/base/bloom.cpp#plan}}

One step down, one step up, and the rounding:

{{code: src/base/shaders/bloom.slang#down}}

{{code: src/base/shaders/bloom.slang#up}}

{{code: src/base/shaders/bloom.slang#rounding}}

Where the picture meets its glow and its exposure, before the curve of the
[tone mapping](../02-real-scenes/04-hdr-and-tone-mapping.md):

{{code: src/base/shaders/tonemap.slang#lens}}

The exposure:

{{code: src/base/shaders/auto_exposure.slang#measure}}

{{code: src/base/shaders/auto_exposure.slang#adapt}}

{{code: src/base/auto_exposure.cpp#speed}}

## Checking it

Look at it with

    vkplay --model assets/models/showcase/showcase.gltf --set renderer=2
        --set night=1 --set bloom=0.05 --set auto_exposure=1

{{figure: figures/05-bloom.png}}

The figure is one picture's light, developed three times by a program for the CPU that is
described below:

    vkplay --model assets/models/showcase/showcase.gltf --camera 0.3,1.35,-1.4,28,-10
        --set renderer=2 --set night=1 --set clouds=0.5 --set stars=1 --set moon=1
        --set sun_azimuth=62 --set sun_elevation=40 --set sun_size=0.53
        --size 720x405 --frames 64 --screenshot vat.pfm
    camera_on_cpu vat.pfm --auto 0.8 --bloom 0.2 --strips 0.42 --out 05-bloom.png

Both are off unless asked for, so that every other picture and test stays what
it was.

**The shaders run on the CPU first.** `bloom_on_cpu` and
`auto_exposure_on_cpu` translate them to C++ and check what must hold:

| What | Result |
|------|--------|
| light of single pixels, 128×128 | 1.000000 of what went in |
| whole pictures down to 1×1 and 200×1 | within 0.0063 % |
| an even picture | unchanged, bit for bit |
| mirrored and turned pictures | the same glow, bit for bit |
| all light of a moving lamp | varies by 0.00001 % |
| pixels that are infinite or not a number | the glow stays finite, and right elsewhere |
| exposure of evenly lit pictures | at most 0.08 stops off |
| the way after one second, at 30 and 144 frames per second | 63.2 % both |

`gpu_bloom` and `gpu_auto_exposure` compare the GPU with the CPU. The tests
`lens_gpu_*` go through the whole renderer: they write the light of a picture
as numbers, let the CPU make bloom, exposure and tone mapping of it, and compare
with the picture the renderer made. The program that does so, `camera_on_cpu`,
is also a way to try settings on a picture that took long to make:

    camera_on_cpu light.pfm --bloom 0.05 --auto 0.8 --out picture.png

**Mistakes made on purpose**, each caught:

| `break=` | Mistake | How it shows |
|---|---|---|
| 110 | the glow is added, not moved | 5 % too much light |
| 111 | reads half a pixel beside the right place | the glow is lopsided |
| 112 | one read per pixel on the way down | the glow of a moving lamp pulses |
| 113 | no mirror at the edge | a pixel at an odd edge gives 1.68 times its light |
| 114 | broken pixels are passed on | the glow is not a number |
| 115 | no jump at a cut | the new place is far too dark or too bright at first |
| 116 | black corners and lamps count too | the measured mean is 1.6 stops off |
| 117 | the two speeds swapped | slow into the light |

## What went wrong

**Off, where it was needed most.** This chapter begins with somebody who walks from a yard into a room. Our open land by day had automatic exposure, and so had the lane at dusk. The lane by night and the town did not: they had been tuned by hand, with 1.5 stops, for the view from the first step. Whoever turned round
there and looked at a closed shop saw next to nothing. Six tenths of that picture were darker than a tenth of white, and people in the street were black shapes. A stranger listed it among the first five things. With `auto_exposure=1` and a strength of 0.3, not 0.8, it is a quarter of the picture, and the neon at the end of the lane is as bright as before.
The strength is a matter of what a scene is about. The full correction would be right for a camera that has to show a face. A night that is worth walking through needs most of its darkness.

{{figure: figures/05-eye-adapts.png}}

    vkplay --model assets/models/town/town.gltf --environment assets/models/town/town_sky.hdr --camera 35.6,1.6,-62.5,70,0 --size 1920x1080
        --set renderer=2 --set upscaler=3 --set quality=3 --set sun_strength=0 --set bloom=0.05 --set fog=0.04 --set fog_height=6 --set rain=1 --set time=100 --frames 90
    above:   --set exposure=1.5
    below:   --set exposure=1 --set auto_exposure=1 --set exposure_strength=0.3     (both cut out)

**A slider that made everybody begin again.** The images of the bloom exist only while it is on. Their
making was written where all images are made: whenever anything about them changes, throw all away and make all anew. So
moving the bloom slider across zero emptied the memory of the denoiser and of the upscaler and the sum of the reference path
tracer, none of which has anything to do with bloom. Fog did the same. Now these two
make their own images, and `change_sum_goes_on` asks that the reference does not notice.

**A test of the wrong thing.** The first test for pulsing measured the
brightest pixel of the glow, right under the lamp, and found 57 %. That is not
the glow but the finest image, which follows the lamp from pixel to pixel as
it should, and it is hidden behind the lamp itself. Measured beside the lamp,
4, 8 and 16 pixels away, the test says what an eye would see.

**An expectation about a glow without end.** From the shares of the images one
can calculate how the glow must fall with distance: with the power −2.32. The
test found −2.19 and failed. The calculation assumed infinitely many images;
with seven, the last one keeps what the missing ones would have carried away.

**A shader exchanged under a running program.** While the GPU tests ran, a
build in the same folder replaced a shader by its next version, whose settings
took more bytes than the running program passed to it. Such a shader reads
whatever lies behind. Eighteen tests failed in that half minute, and the driver
survived. A folder in which something runs is not one to build in.

## Try it yourself

**1. Added or moved?** Here 30 % of all light goes into the glow, six times as much as usual, with mistake 110. Make the same picture without `break`. Both glow. How can one tell which of them is wrong without knowing it?

    vkplay --model assets/models/night_alley/night_alley.gltf \
        --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0 \
        --camera 0.1,1.15,4.9,0,-4 --size 640x360 --frames 60 --set exposure=1.5 \
        --set renderer=2 --set upscaler=3 --set quality=1 --set bloom=0.3 --set break=110 --screenshot x.png

**2. How much of an eye?** The exposure goes `exposure_strength` of the way to a picture that is as bright as day, usually 0.8. For this lane `scripts/show` takes 0.3. Try 1, then 0, and then 0.3. Which one is a street at night?

    vkplay --model assets/models/night_alley/night_alley.gltf \
        --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0 \
        --camera 0.1,1.15,4.9,0,-4 --size 640x360 --frames 60 \
        --set renderer=2 --set upscaler=3 --set quality=1 \
        --set auto_exposure=1 --set exposure_strength=1 --screenshot x.png

### Answers

**1.** By the sum. A lens cannot make light: what shines around a lamp must be missing somewhere. With mistake 110 everything is as bright as before and the glow comes on top, so the whole picture has 30 % too much light. In a single picture one hardly sees that. One counts it, and that is what the test does.

**2.** With 1 the bricks are as bright as by day, and only the sky says that it is night. With 0 the lamps burn in the dark, and where none is close one sees next to nothing: of the cat on its crates there are only the eyes and the collar. The value between them is no law of nature. It was chosen by looking.

## Further reading

- Jorge Jimenez, *Next Generation Post Processing in Call of Duty: Advanced
  Warfare*, SIGGRAPH 2014: the chain of images and why it flickers
- Marius Bjørge, *Bandwidth-Efficient Rendering*, SIGGRAPH 2015: few reads
  between pixels for wide blurs
- Erik Reinhard and others, *Photographic Tone Reproduction for Digital
  Images*, 2002: the mean of the logarithm
