# Tone by area

## Why

Stand in a meadow in the evening. You see the clouds, peach and grey with all their folds, and you see the grass. Take a picture,
and you get one of them. Exposed for the grass, the sky is a sheet of coloured paper. Exposed for the sky, the grass is black.

Our renderer had exactly this fault. Its light was right: rendered two stops darker, every cloud was there. But
[one curve for the whole picture](../02-real-scenes/04-hdr-and-tone-mapping.md) has to choose, and
[the exposure](12-through-the-lens.md) chose the grass. A critic who had looked at 67 of our pictures called this the repair with the largest gain.

Eyes do not have this problem, since they get used to each part of what they see by itself. Photographers
have fought it for as long as there are photographs: they hold a hand over a part of the paper in the darkroom, or a grey filter before the upper half of the lens.

{{figure: figures/05-local-tone.png}}

The figure is one view of the land (`scripts/dev.sh show land --set time_of_day=19.6 --frames 90 --screenshot out/eve.png`), below with `--set local_tone=0.5`.

## The idea

Make the sky darker and the meadow lighter, each as a whole, and leave alone what is inside them.

The simple way is a blur. Blurred widely, a picture no longer knows clouds or blades, only areas. So: find out from the blurred
picture how bright the area around a pixel is, and darken or lighten the pixel as that area needs it. It works, until one looks at the place where a
dark hill meets the sky. The blur mixes them there. The hill's edge is taken for something brighter than it is and gets too
dark, the sky beside it too bright: a **halo**. Pictures with halos look processed at once, and in a
game they crawl along with every edge while one walks.

So a method is needed that knows an edge from a texture. We take the **local Laplacian filter**, which photo programs use. Its idea is a question about differences.
Two neighbouring pixels differ by half a stop: that is a fold in a cloud, and has to stay. They differ by four stops: that is a hill
before the sky, and may shrink to two. So small differences are kept and large ones follow a curve.

{{diagram: diagrams/area-curve.svg}}

## The details

**Everything in stops above middle grey**, after exposure and bloom, before the curve of the tone mapping. Colours are not touched: red, green and
blue of a pixel are multiplied by the same number.

**The curve for areas.** Above middle grey it takes away half of the distance: a sky three stops above it is shown one and a half stops
above it, where the last curve still has room for clouds. Dark areas come closer as well, but only by 0.6 of that, and not towards
grey but towards the brightness which the eye has got used to. Lifted further, shadows turn grey and
the picture looks like an advertisement for a camera. And at both ends the curve gives up: what lies more than about four stops away from
grey is moved no further. The sun and a neon tube are not areas that ought to come closer. They are bright, and have to look it. How much of the distance is taken away
is a number, half in this example. With 0 everything stays as it is, from 0.7 on leaves before the sky look pale.

**From a curve to a filter.** Take one brightness, say that of the meadow. Bend the whole picture by a curve that leaves everything close to
that brightness as it is and pushes what is far from it to where the curve for areas wants it. In the meadow, this picture is right: all blades have their
contrast. The sky in it is wrong. Now do the same for the brightness of the sky, and so on. In the end every pixel should be
taken from the picture that was bent for its own brightness.

Taken over just like that, one would see seams. So it is not pixels that are taken over but differences. Each of the bent pictures is made half as large,
again and again. What gets lost at each step, the picture minus its blurred version, are its differences of that size: a **Laplacian pyramid**. For every size
and every place we take the difference from the picture that was bent for the brightness which that place has *at that
size*, and add them all up again from coarse to fine. At the edge of a hill the coarse sizes know that there is something large and
dark beside something large and bright, and the fine sizes know exactly where it ends.

{{diagram: diagrams/halo.svg}}

**Seven brightnesses are enough.** The method as it was published (2011) needs a pyramid of its own for each pixel. Three years later the same group
found that a few brightnesses do, with a mean between the two that come closest. Ours lie 1.5 stops apart, from 4.5 below middle grey to 4.5 above it.
Seven, because with the picture itself they make eight numbers: two images of four channels each, that shrink and
are read together.

**A quarter of the width and height is enough**, too, but not for leaves before the sky. There a block of 4×4 pixels holds both. If each pixel simply got the stops of its
block, leaves would get a bright rim. So for each block a straight line is stored instead: stops to add, depending on how bright a
pixel is, fitted to the 3×3 blocks around it (a *guided filter*). The tone mapping asks the line with the brightness of its own pixel. Leaf and sky then
get different answers out of the same block.

| Compared with all pixels and 64 brightnesses | evening in the land: mean, of 255 | 99 of 100 pixels less than | looking up into a tree: mean | 99 of 100 less than |
|---|---|---|---|---|
| without tone by area | 28.8 | 69 | 16.8 | 66 |
| a quarter, seven brightnesses, stops of the block | 1.2 | 4 | 5.3 | 46 |
| the same with a line for each block | 1.1 | 4 | 2.1 | 13 |

**Who decides how bright the picture is?** The [automatic exposure](12-through-the-lens.md), and nobody else. Two programs that both lighten dark
pictures would soon fight. So this one has no opinion about the whole: it takes the mean brightness that the
exposure has measured. An evenly lit picture is exactly there, so nothing happens to it, whether it is a snow field or a cellar. Night
stays night.

And it follows as slowly. When the camera turns from a dark wall to a window, the exposure needs a second to get used to it. If the areas knew the new
brightness at once, the wall would first jump up and then sink with the exposure: it would pump. Both use the same number, which goes its way once.
As it turns out the pair is calmer than the exposure alone. A wall beside which a window comes into view gets 2.6 stops darker instead of 3.7.

**How strongly, and when.** The strength follows the height of the sun: all of it while the sun is low and by night, two fifths of it by day. For with a low sun the sky is much brighter than the land, and by night
lamps are much brighter than their street; but a high sun lights everything, and what lies between light and shade is the sunshine itself.

{{diagram: diagrams/tone-by-sun.svg}}

The setting `local_tone` is therefore a limit, *at most* so much, and our scenes take 0.4, by night 0.5. Behind a photograph of the surroundings there is a sun as well, of which nobody knows the height. There the mean brightness of the photograph
decides: a dark one is a night. And whoever knows better says `tone_by_sun=0`. Then the number holds, whatever shines.

**Why it is not measured.** A picture knows by itself how far its areas are apart, so our first plan was to look: the brighter the bright part of a picture, the stronger the filter. It has two faults. The
strength then changes with every turn of the head. And a dusk is not a bright picture. The sky is only two stops above grey, the rule finds next to nothing to do, and the sky stays white where it is needed most. For the first fault we
turned a window over large saved pictures and followed one bright place in it:

| How far one bright place moves on the screen, in stops | exposure alone | strength measured | strength by the sun |
|---|---|---|---|
| street by day, looking up and down | 1.56 | 2.11 | 1.32 |
| lane at dusk, up and down | 0.86 | 1.23 | 0.52 |
| lane at dusk, left and right | 0.97 | 1.42 | 0.58 |
| evening in the land, up and down | 2.39 | 2.39 | 1.69 |

Measured, the filter swings along with the exposure, and both together move more than the exposure alone. The sun does not care where one looks, so with it the pair is calmer than the exposure alone.

**What it costs.** Twelve passes, each a few thousand to a hundred thousand pixels large: 0.077 ms at 1920×1080 on an RTX 3080, 0.115 ms at 2560×1440, and 0.004 to 0.006 ms
in the tone mapping, which asks the lines. Where the automatic exposure is switched off, its measuring is needed all the same, and that is
another 0.066 ms.

**Others do it in other ways.** *Ghost of Tsushima* and Unreal Engine find the areas in a coarse grid that also has brightness as a direction, and mix that
with a wide blur, since the grid alone draws rings into soft clouds. *Exposure fusion*, the way of telephones, develops the picture three times and mixes the
best parts. We tried them on the same views, in Python, before any shader was written. All of them save the sky. The difference is what happens beside an
edge of four stops:

| Method | An area is off by, at most | Fine waves beside the edge keep |
|---|---|---|
| exposure fusion | 1.5 stops | 76 to 81 % of their contrast |
| grid with a wide blur | 0.6 | 88 to 91 % |
| guided filter | 0.16 | 70 to 75 % |
| local Laplacian | 0.19 | 85 to 88 % |

(Fusion pushed the two areas closer together than the others, so it looks a little worse here than it is.) In the evening, fusion made the top of a tree black and drew a dark
cloud of its own into the blue. The guided filter has no halo either, but a strip beside every edge is a little flat: tiles below a roof line, grass on top of a hill. The local Laplacian is the only one that does well in both columns.

## In our code

What the passes are, for any size of a picture:

{{code: src/base/local_tone.cpp#plan}}

The curve for areas, and how the picture is bent for one brightness:

{{code: src/base/shaders/local_tone.slang#areas}}

{{code: src/base/shaders/local_tone.slang#remap}}

Down and up again:

{{code: src/base/shaders/local_tone.slang#shrink}}

{{code: src/base/shaders/local_tone.slang#grow}}

A line for each block, and where the tone mapping asks it:

{{code: src/base/shaders/local_tone.slang#fit}}

{{code: src/base/shaders/tonemap.slang#by-area}}

How strongly, by the height of the sun, and which sun that is:

{{code: src/base/local_tone.cpp#by-the-sun}}

{{code: src/scenes/model/surroundings.cpp#by-the-light}}

## Checking it

Open the land in the evening and move the slider "areas alike". Then move the hour. Beside the switch "as the sun asks" the panel says how much is left of it:

    scripts/dev.sh show land --set time_of_day=19.6 --set local_tone=0.5

`local_tone_on_cpu` runs the shader as C++, first against a slow version in double precision that was written from the description of the method (they
agree to 0.0005 stops), then against what must hold:

| What | Result |
|------|--------|
| even pictures, from 9 stops below grey to 6 above it | at most 0.003 stops off |
| an evenly lit room with things on its walls | 0.008 stops off in the mean, 0.10 at most |
| two areas 4 stops apart | 2.3 stops apart |
| beside their edge | at most 0.24 stops off |
| waves of one stop inside them | keep 83 to 88 % of their contrast |
| slopes from dark to bright | brighter stays brighter, everywhere |
| the picture turned round | 0.001 stops |
| the same view at two and four times the size | at most 0.012 stops |
| a lantern that swings before a wall | the wall changes by at most 0.006 stops from frame to frame |

`gpu_local_tone` compares the card with that, and `lens_gpu_local` goes through the whole renderer. How much of it holds in which light is asked by `surroundings`: at noon, with a low sun, at midnight, before
photographs, and where somebody has set it.

**Mistakes made on purpose**, each caught:

| `break=` | Mistake | How it shows |
|---|---|---|
| 660 | small differences follow the curve as well | half of the contrast in grass and clouds is gone |
| 661 | large ones do not follow it | a halo of 0.85 stops |
| 662, 669 | areas are drawn towards middle grey, whatever the eye has seen | a cellar gets lighter, a snow field darker |
| 663, 665 | glow or exposure are forgotten | the wrong areas are taken for bright |
| 664 | half a pixel off on the way up | the picture in a mirror comes out differently |
| 666 | each pixel gets the stops of its block | bright rims at leaves |
| 667 | broken pixels are passed on | one of them blackens the picture |
| 668 | areas do not wait for the exposure | the wall beside a window pumps |
| 670 | the nearest brightness instead of two | steps in soft slopes |
| 671 | the curve has no end | the sun is a dull disc, holes turn grey |
| 672 | the strength does not ask for the sun | noon is as flat as dusk |
| 673 | a photograph of a night counts as a day | lanterns turn pink, signs cannot be read |

## What went wrong

**Half, always.** For one day all our scenes had this filter with a strength of 0.5. It had been judged on evenings, where it was right. Then somebody saw all scenes for the first time, and wrote that the street at two in the afternoon
looks like a holiday picture from a telephone that means too well: no sun in it. Of course not. What lies between a wall in the sun and a wall in the shade *is* the sun, and we had taken half of it away. Nothing was wrong with the filter. It did what it was built for, in places where nobody needed it.

To find out what is needed we asked photographs, 114 of them, and wrote down only numbers. How bright are the darkest tenth of a picture, its middle, its brightest tenth and its brightest hundredth, from 0 to 255?

| | darkest tenth | middle | brightest tenth | brightest hundredth |
|---|---|---|---|---|
| 28 photographs of streets by day | 24 | 107 | 220 | 253 |
| our street at 14:00, always half | 32 | 98 | 166 | 228 |
| by the sun, and 0.3 stops more light | 32 | 112 | 204 | 246 |
| 28 photographs of streets by night | 5 | 42 | 163 | 248 |
| our lane, always half | 27 | 51 | 105 | 208 |

(The middle one of the photographs in each column, and the mean of four views of ours.) By day we are where photographs are. By night we are not, neither in the bright places nor in the dark ones. The bright ones have a story of their own, the next one.

The dark ones are another matter. We took things out of the saved light one by one. A third of what one sees in the darkest corners of the lane is not on the walls but in the air before them, the light in the [fog](../05b-air-fire-water-glass/02-light-in-the-air.md). Nearly all of the rest is the light of lamps that has come there over other walls. Rain, sky and bloom have next to no share.

**The numbers were met, and the picture was worse.** By night photographs have brighter lamps than we do, so the first rule for the night was: no tone by area at all, and a quarter of a stop more light. The brightest hundredth of the lane rose from 208 to 236, close to the 248 of photographs.
Then somebody looked at the film. The paper lanterns of the bar, orange until then, were salmon pink. With the other curve, that of *Gran Turismo 7*, the sign over the fruit shop was a white board without a word on it. It took one second to see and was in none of our numbers. So two numbers joined them. How colourful is a lantern? How far
are the letters of a lit sign from its board, in steps that an eye can just tell apart?

| | how bright a lantern is, of 1 | how colourful | letters and board, in steps |
|---|---|---|---|
| neutral, always half | 0.80 | 0.121 | 8.7 |
| neutral, nothing, and more light | 0.89 | 0.059 | 4.3 |
| neutral, 0.4 | 0.82 | 0.110 | 8.0 |
| Gran Turismo 7, nothing, and more light | 1.00 | 0.005 | 0.0 |
| Gran Turismo 7, 0.4 | 0.90 | 0.122 | 7.7 |

(Brightness and colourfulness in the colour space Oklab, where equal steps look equal; 0.02 is a step that one just sees side by side.) We had expected a wrong hue. It was not that: the neutral curve turns the orange by 9 degrees towards red, less than one can see in so pale a colour. It takes the colour away, since
it adds white to whatever is bright, and a pale orange is what we call pink. No setting helps against that, for with this curve the brightness of a lantern decides how much colour is left. At the same brightness, 0.9, the other curve leaves twice as much of it, but turns the lantern by 31 degrees towards yellow. That one would see side by side, and nobody minded: hotter things are yellower.

So by night the filter is needed as much as at dusk, for lamps instead of a sky, and with the neutral curve, our usual one, the night is as it was: half. What the numbers of photographs are good for is to notice that something is wrong. Whether it is right now, they do not say.

**A middle for everybody.** The first trials drew all areas towards the mean of the picture. In the evening that mean lies high, since half of
the picture is sky: the meadow became bright green and the sky hardly darker. Drawn towards middle grey, the sky was right, but
by night the whole street would have been lifted. It took two middles: grey for what is too bright, the eye's own for what is too dark.

**The last image.** The pyramid ends with an image of 15×9 pixels, and that one has no differences any more. The first version sent it through the
curve for areas and was done. The test for halos found 0.2 stops where 0.14 were expected, even with a filter that did nothing but the curve. A
blurred picture that is bent is not the same as a bent picture that is blurred. What
the seven bent pictures lost by blurring is now added there.

**A sun like a coin.** The first film turned towards the evening sun, and all was well with clouds and meadow. The sun was a dull pink disc, no brighter
than the orange around it. The curve had pulled it in like everything else: from 5 stops above grey to 2.5, which is paper white. In the
pictures judged before that, the sun was not in view. That is when the curve got its two ends.

**A test that could not fail.** Mistake 668, areas that do not wait, passed the test for pumping: 0.018 stops of detour, less than without it. The camera in the test
turned within a second, and the exposure kept up. Turned within a fifth of a second, as somebody does who has heard a noise, the mistake shows with 0.10 stops
and the right version with 0.02.

## Try it yourself

**1. Something is wrong with the umbrellas.** Look at the edges against the sky, and say what it is. Then leave `break` out:

    vkplay --model assets/models/night_alley/night_alley.gltf --camera 0.3,1.5,-3.6,8,24 --size 640x360 --frames 30 \
        --set renderer=2 --set time_of_day=17.5 --set north=100 --set clouds=0.35 --set exposure=0.8 --set auto_exposure=1 \
        --set local_tone=0.65 --set break=661 --screenshot x.png

**2. How far apart?** It is evening. A sky lies 3 stops above middle grey and a meadow 2 below it. How far apart are they with `local_tone=0.5`? The curve turns over softly, but
both lie far enough from there: a bright area x stops above grey is shown at x/2, and a dark one loses 0.6 times as large a share of its distance. Calculate, then read the two numbers off
the blue curve above.

**3. Noon or evening?** Make this picture four times: with `time_of_day=12` and with 17.5, each with `local_tone=0.4` and with 0. At which hour does it change more?

    vkplay --model assets/models/night_alley/night_alley.gltf --camera 0.3,1.5,-3.6,8,24 --size 640x360 --frames 30 \
        --set renderer=2 --set time_of_day=12 --set north=100 --set clouds=0.35 --set exposure=0.8 --set auto_exposure=1 \
        --set local_tone=0.4 --screenshot x.png

### Answers

**1.** A halo, and a wide one. The umbrellas are nearly black and the sky between them is pale. They are smaller than the halo is wide, so not only their edges but all of them sink before the bright sky. Without the mistake they are as light as the walls beside them.

**2.** 2.9 stops instead of 5. The sky is shown at 1.5, the meadow at −2 + 0.3 · 2 = −1.4.

**3.** The evening. The sun is 5 degrees high then, and all of the 0.4 holds. At noon it is 42 degrees high, and two fifths are left, 0.16. What stands in the sun stays as much brighter than what stands in the shade as it was.

## Further reading

- Sylvain Paris, Samuel Hasinoff, Jan Kautz, "Local Laplacian Filters: Edge-aware Image Processing with a Laplacian Pyramid", SIGGRAPH 2011
- Mathieu Aubry and others, "Fast Local Laplacian Filters: Theory and Applications", ACM Transactions on Graphics, 2014
- Bart Wronski, "Exposure Fusion: local tonemapping for real-time rendering", 2022:
  <https://bartwronski.com/2022/02/28/exposure-fusion-local-tonemapping-for-real-time-rendering/>
- Jasmin Patry, "Real-Time Samurai Cinema: Lighting, Atmosphere, and Tonemapping in Ghost of Tsushima", SIGGRAPH 2021, pages 125 to 150:
  <https://advances.realtimerendering.com/s2021/index.html>
- Kaiming He, Jian Sun, Xiaoou Tang, "Guided Image Filtering", ECCV 2010
