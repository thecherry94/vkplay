# HDR and tone mapping

## Why

Sunlit ground is thousands of times brighter than a dark corner of the same
scene. A typical LCD shows a range of about a thousand to one. If a renderer
computes directly in display values, everything brighter than white is cut
off: a lamp, the sun's reflection and a sheet of paper all become the same
flat 1.0, and every light has to be tuned so that nothing exceeds it.

And what is not cut off still has to be shown well. This is the last thing that
happens to every pixel of every frame. A mistake in a shadow spoils a shadow; a
mistake here spoils all pictures, and one looks for it everywhere else first.

## The idea

Separate the two concerns. Compute light in numbers without an upper
limit (**HDR**), as physics does. As the last step, decide how to show
it: scale it to a sensible brightness, as a camera's **exposure** does,
then squeeze what is still too bright into the display's range with a
curve. That squeeze is **tone mapping**.

## The details

**The image.** 16-bit floating point per channel: up to 65504, with
steps of about 0.1 % at any brightness above 0.00006. Eight bytes per pixel, 16.6 MB
at 1920×1080.

**Exposure in stops**, as photographers count it: each stop doubles the
light. It is applied before the curve. Here it is set by hand (`--set
exposure=1`); a program that finds it by itself, and the glow of a lens,
came with [Through the lens](../05-real-time/12-through-the-lens.md). Eyes judge
brightness by ratios, so stops are also the right measure for how much brighter one thing is
than another. The middle they are counted from is **middle grey**, a surface that throws back
18 % of the light and looks half as bright as white. White lies only 2.5 stops above it.
That is all the room there is for clouds, lamps and the sun.

**Which curve.** There is no correct one; it is a choice of look. `--set
tonemapper=N` takes one of five, counted from 0:

- *Khronos PBR Neutral* (our default) keeps colours up to about 0.8
  apart from a small shift, and compresses above. A material then looks on screen like
  the colour its author chose. It subtracts up to 0.04 first, which is
  the reflection that white surroundings add to every non-metal.
- *ACES* (a common fit by Narkowicz) imitates film: more
  contrast, and it shifts colours. Middle greys come out brighter than
  with Neutral (0.18 becomes 0.27).
- *None* cuts off at 1, for looking at raw values.
- *Warm* is half Neutral, half a curve that bends red, green and blue each by itself.
- *Gran Turismo 7*, published by its makers in 2025, does something similar with more care, and leaves the shadows alone.

What four of them make of the same light, as the numbers that are stored in the picture (0 to 255):

| Light | none | Neutral | ACES | Warm | Gran Turismo 7 |
|---|---|---|---|---|---|
| middle grey, 0.18 | 118 | 105 | 141 | 105 | 117 |
| white, 1 | 255 | 240 | 232 | 240 | 236 |
| four times as bright as white | 255 | 253 | 252 | 253 | 255 |
| an orange lantern, (3, 0.9, 0.15) | 255, 243, 108 | 252, 178, 137 | 250, 229, 128 | 252, 209, 118 | 255, 228, 129 |
| a dim brown wall, (0.06, 0.045, 0.035) | 69, 60, 53 | 51, 36, 21 | 69, 54, 44 | 51, 36, 21 | 59, 49, 42 |

**Very bright colours fade to white.** Scaling all three channels down by
the same factor would keep a strong red light pure red at any brightness, which
looks like a flat sticker. Neutral blends towards white as it
compresses.

**On the way there, orange becomes pink.** To bleach a colour evenly means to
add as much blue as green. The lantern of the table arrives on the screen as 252, 178, 137, and that is salmon. Film does
something else: each of its layers reaches its limit by itself. Red gets there
first, green catches up, and red with green is yellow. So a fire in a film is
yellow where it is brightest, although nothing in it is. A curve for each colour
alone would make 252, 235, 93 of our orange, which goes too far: every bright
colour then drifts to yellow, cyan or magenta. *Warm* takes the mean of both, and
*Gran Turismo 7* mixes 40 % of a colour that was bent channel by channel with 60 % of one that keeps its hue. It
finds the second one in a space made for that (ICtCp): one number for how bright a colour looks
and two for its hue, so that brightness can be exchanged without touching the rest.

**And a dim brown becomes orange.** The last row of the table is the one that decides a picture at night. Neutral takes
the same amount away from all three colours, at most 0.04, and never more than leaves something of the smallest. In a well lit material that is a
small correction. In a dim one it is most of the light, and most of all it is the part that red, green and blue
have in common, which is grey. Before, the wall has 1.3 times as much red as blue on the screen. After Neutral it has
2.4 times as much. So everything in the shade gets the colour of its paint and of the lamps with double strength. In our night lane the saturation of a typical
pixel (0 is grey, 1 a pure colour) is 0.43 if nothing but the screen's limit is applied, 0.79 after Neutral and Warm, 0.59 after ACES and 0.50 after Gran Turismo 7.

{{figure: figures/02-curves.png}}

The figure is cut out of two pictures whose light was saved once and developed three times (the fire: `court-dusk`, at `--camera 0.3,1.35,-1.4,28,-10`, with `--exposure 2.36`):

    scripts/dev.sh show lane --set time=8.2 --set time=-1@1 --camera 0.75,1.45,0.2,48,-4 --frames 90 --screenshot out/bar.pfm
    scripts/dev.sh shell build/linux-release/camera_on_cpu out/bar.pfm --bloom 0.05 --exposure 1.5 --tonemapper 4 --out out/bar_4.png

Which one is best is not something that a test can say. Neutral is still our default, since nobody has
walked around with the others for long enough. In the panel they stand under "tone mapper". On an RTX 3080 at 1920×1080 the pass takes 0.031 ms with
Neutral and 0.077 ms with Gran Turismo 7, which has some twenty powers to raise for each pixel.

**Screens that can do more.** An HDR screen shows five to ten times the brightness of paper. The curve of Gran Turismo 7 is made for
both: with another number for the brightest white, its straight part goes on for longer, and what is darker than that looks the same on both screens. Neutral ends at 1.
We do not write to HDR screens yet.

**What no curve can do.** An evening sky is eight times as bright as the meadow below it, and a curve does not know what a sky is. If the
meadow gets light enough to be seen, the sky lies where the curve is nearly flat, and clouds become paper. If the
sky gets room, the meadow is black. That takes a different exposure for each area of the picture:
[Tone by area](../05-real-time/13-tone-by-area.md).

**Broken values stop here.** Dividing zero by zero in some
[material](02-physically-based-materials.md) yields NaN ("not a number"), and
one NaN pixel spreads to its neighbours in every later filter. The pass treats
each channel by itself: NaN and negative values become 0, infinity the largest
finite number.

**Encoding.** The pass writes linear values into an sRGB image; the GPU
encodes them, as it did for the [first
triangle](../00-foundation/03-first-triangle.md#the-details).

## In our code

{{code: src/base/shaders/tonemap.slang#neutral}}

{{code: src/base/shaders/tonemap.slang#warm}}

{{code: src/base/shaders/gt7_tone.slang#gt7}}

{{code: src/base/tonemap.cpp#draw}}

## Checking it

`gpu_tonemap` sends 14 colours through the pass with ten settings and
compares the 8-bit results with formulas written separately in C++, to
within one step of 255. The colours include black, mid grey, strongly
coloured light, 60000, infinity, NaN and a negative value.

To compare the curves by eye, open a scene and choose in the panel
under "tone mapper", or start it with `--set tonemapper=4`. Look at lanterns, at
the fire, at cloth in the sun, and then at the darkest wall.

## What went wrong

**A wrong expectation in the plan.** It said "Neutral leaves 18 % grey
nearly unchanged". It does not: 0.18 becomes 0.14, because of the 0.04
it subtracts, a visibly darker grey (105 instead of 118 out of 255). That
is by design, and reading the specification settled it before the test
was written around the wrong belief.

**The curve was blamed last.** A critic who saw the night lane for the first time wrote "all in one brown", and held the lamps
responsible. Nearly half of it is the toe of Neutral, described above. We had written
its formula down, tested it to one step of 255, and called it "a small
shift" in this chapter. Nobody had put a dim colour into it and looked at what came out.

## Try it yourself

**1. One stop more.** With `tonemapper=2` there is no curve, only a limit. A pixel of the ground, (480, 480), is stored as (148, 157, 176). Which numbers will it have with `exposure=1`? Then run it:

    vkplay --scene model --camera 0,1.5,7,0,0 --size 960x540 --set tonemapper=2 --set exposure=1 --screenshot x.png

**2. The lanterns.** Paper lanterns shine with an orange like (3, 0.9, 0.15). Which colour will they get if everything above 1 is simply cut off? Look at them with `tonemapper=2`, and then with 0:

    vkplay --model assets/models/night_alley/night_alley.gltf \
        --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0 --set exposure=1.5 \
        --camera 0.1,1.15,4.9,0,-4 --size 1280x720 --frames 30 --set renderer=2 --set tonemapper=2 --screenshot x.png

### Answers

**1.** (202, 215, 239). Twice the light, not twice the number: decode, double, encode. Most of the sky has reached the limit and is white.

**2.** Yellow. Red is cut off at 1 and green stays at 0.9. *Neutral* scales all three down together and adds white: salmon. No curve can show such a light as it is, since a screen
has no orange brighter than its red allows.

## Further reading

- Kenichiro Yasutomi, Kentaro Suzuki, Hajime Uchimura, "Driving Toward Reality:
  Physically Based Tone Mapping and Perceptual Fidelity in Gran Turismo 7", 2025, with their code, in this course:
  <https://blog.selfshadow.com/publications/s2025-shading-course/>
- Khronos PBR Neutral tone mapper: <https://github.com/KhronosGroup/ToneMapping>
- Krzysztof Narkowicz, "ACES Filmic Tone Mapping Curve", 2016:
  <https://knarkowicz.wordpress.com/2016/01/06/aces-filmic-tone-mapping-curve/>
- Jeremy Selan, "Cinematic Color: From Your Monitor to the Big Screen", 2012: why a picture of light needs a curve at all
- Reinhard et al., "Photographic Tone Reproduction for Digital Images", 2002
