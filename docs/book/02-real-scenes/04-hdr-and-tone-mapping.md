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
light. It is applied before the curve.

**Which curve.** There is no correct one; it is a choice of look.

- *Khronos PBR Neutral* (our default) keeps colours up to about 0.8
  apart from a small shift, and compresses above. A material then looks on screen like
  the colour its author chose. It subtracts up to 0.04 first, which is
  the reflection that white surroundings add to every non-metal.
- *ACES* (a common fit by Narkowicz) imitates film: more
  contrast, and it shifts colours. Middle greys come out brighter than
  with Neutral (0.18 becomes 0.27).
- *None* cuts off at 1, for looking at raw values.

**Very bright colours fade to white.** Scaling all three channels down by
the same factor would keep a strong red light pure red at any brightness, which
looks like a flat sticker. Neutral blends towards white as it
compresses.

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

{{code: src/base/tonemap.cpp#draw}}

## Checking it

`gpu_tonemap` sends 13 colours through the pass with five settings and
compares the 8-bit results with formulas written separately in C++, to
within one step of 255. The colours include black, mid grey, strongly
coloured light, 60000, infinity, NaN and a negative value.

## What went wrong

**A wrong expectation in the plan.** It said "Neutral leaves 18 % grey
nearly unchanged". It does not: 0.18 becomes 0.14, because of the 0.04
it subtracts, a visibly darker grey (105 instead of 118 out of 255). That
is by design, and reading the specification settled it before the test
was written around the wrong belief.

## Further reading

- Khronos PBR Neutral tone mapper: <https://github.com/KhronosGroup/ToneMapping>
- Krzysztof Narkowicz, "ACES Filmic Tone Mapping Curve", 2016
- Reinhard et al., "Photographic Tone Reproduction for Digital Images", 2002
