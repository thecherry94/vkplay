# HDR and tone mapping

## Why

Sunlit ground is thousands of times brighter than a dark corner of the same
scene. A typical LCD shows a range of about a thousand to one. If a renderer
computes directly in display values, everything brighter than white is cut
off: a lamp, the sun's reflection and a sheet of paper all become the same
flat 1.0, and every light has to be tuned so that nothing exceeds it.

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
came with [Through the lens](../05-real-time/12-through-the-lens.md).

**Which curve.** There is no correct one; it is a choice of look. `--set
tonemapper=N` takes one of four, counted from 0:

- *Khronos PBR Neutral* (our default) keeps colours up to about 0.8
  apart from a small shift, and compresses above. A material then looks on screen like
  the colour its author chose. It subtracts up to 0.04 first, which is
  the reflection that white surroundings add to every non-metal.
- *ACES* (a common fit by Narkowicz) imitates film: more
  contrast, and it shifts colours. Middle greys come out brighter than
  with Neutral (0.18 becomes 0.27).
- *None* cuts off at 1, for looking at raw values.
- *Warm* is a proposal, off until somebody has walked around with it: half
  Neutral, half a curve that bends red, green and blue each by itself.

**Very bright colours fade to white.** Scaling all three channels down by
the same factor would keep a strong red light pure red at any brightness, which
looks like a flat sticker. Neutral blends towards white as it
compresses.

**On the way there, orange becomes pink.** To bleach a colour evenly means to
add as much blue as green. An orange three times as bright as white, (3, 0.9,
0.15), arrives on the screen as 252, 178, 137, and that is salmon. Film does
something else: each of its layers reaches its limit by itself. Red gets there
first, green catches up, and red with green is yellow. So a fire in a film is
yellow where it is brightest, although nothing in it is. A curve for each colour
alone would make 252, 235, 93 of our orange, which goes too far: every bright
colour then drifts to yellow, cyan or magenta. *Warm* takes the mean of both, as
*Gran Turismo 7* mixes a colour that keeps its hue with one that does not: 252,
209, 118. Greys come out the same in all three, and so does everything that is
nowhere brighter than 0.76.

{{figure: figures/02-warm.png}}

In our lane, court and town between one and three pixels in a hundred change
visibly, and the pass takes 0.027 ms instead of 0.026 on an RTX 3080. The
figure is cut out of these, taken with `tonemapper=0` and `3` (on Windows
`scripts/show.ps1` takes the same words):

    scripts/dev.sh show lane --set tonemapper=3 --frames 90 --screenshot out/lane.png
    scripts/dev.sh show court-dusk --set tonemapper=3 --frames 90 --screenshot out/dusk.png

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

{{code: src/base/tonemap.cpp#draw}}

## Checking it

`gpu_tonemap` sends 14 colours through the pass with seven settings and
compares the 8-bit results with formulas written separately in C++, to
within one step of 255. The colours include black, mid grey, strongly
coloured light, 60000, infinity, NaN and a negative value.

To compare *Neutral* and *Warm* by eye, open a scene and choose in the panel
under "tone mapper", or start it with `--set tonemapper=3`. Look at lanterns, at
the fire and at cloth in the sun; the rest hardly changes.

## What went wrong

**A wrong expectation in the plan.** It said "Neutral leaves 18 % grey
nearly unchanged". It does not: 0.18 becomes 0.14, because of the 0.04
it subtracts, a visibly darker grey (105 instead of 118 out of 255). That
is by design, and reading the specification settled it before the test
was written around the wrong belief.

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
  Physically Based Tone Mapping and Perceptual Fidelity in Gran Turismo 7", 2025, in this course:
  <https://blog.selfshadow.com/publications/s2025-shading-course/>
- Khronos PBR Neutral tone mapper: <https://github.com/KhronosGroup/ToneMapping>
- Krzysztof Narkowicz, "ACES Filmic Tone Mapping Curve", 2016:
  <https://knarkowicz.wordpress.com/2016/01/06/aces-filmic-tone-mapping-curve/>
- Reinhard et al., "Photographic Tone Reproduction for Digital Images", 2002
