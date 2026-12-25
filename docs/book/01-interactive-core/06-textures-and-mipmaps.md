# Textures and mipmaps

## Why

A mesh gives a surface its shape; a texture gives it detail without more
triangles. But a texture is a fixed grid of colours shown at every
possible size: a wall may fill the screen or cover three pixels. Shown
too small, a naively sampled texture shimmers and crawls as the camera
moves, because each pixel picks one of many texels that fall into it,
and a different one next frame. This is the most visible defect a
renderer can have, and it is cured before the first textured picture.

## The idea

**Sampling.** The fragment shader asks for the texture's colour at a
texture coordinate. A *sampler* object says how to answer when the
coordinate falls between texels, or when one pixel covers many.

**Mipmaps.** Alongside the image we store the same image at half size,
quarter size, and so on down to a single pixel: the *mip chain*, one
third more memory in total. Each level is the average of the one above.
When a pixel covers, say, eight texels across, the GPU reads from the
level where that area is about one texel, which already holds the
average. No shimmer, and faster, because the reads are close together in
memory.

**Trilinear filtering** blends the two nearest mip levels so there is no
visible line where one level takes over from the next.

**Anisotropic filtering.** On a surface seen at a flat angle a pixel
covers a long thin strip of the texture, not a square. A mip level
coarse enough for the strip's length is far too blurry across its width.
Anisotropic filtering takes several samples (up to 16 here) along the
strip from a sharper level.

{{diagram: diagrams/mipmaps.svg}}

The lower half is calculated for our checkered floor, which has 64 texels
per metre. A pixel in the middle of a 1280 × 720 picture, looking at a
point 10 m away from a height of 1.5 m, covers a strip 16 mm wide and 109
mm long: 1 texel by 7. A single mip level has to suit the length, so it
reads texels that average 8 × 8 of the original, eight times too coarse
across. Seven samples along the strip read what the pixel covers and
nothing else.

## The details

**Colour space.** Image files store colour sRGB-encoded (roughly: the
square root of the light intensity, which matches how eyes see). The
texture format `R8G8B8A8_SRGB` tells the GPU so; it decodes on every
read and the shader computes with real light intensities. Averaging
encoded values instead is wrong and visibly darkens fine patterns.

**Building the chain.** The GPU scales each level into the next with a
filtered copy (*blit*). Because the format is sRGB, the blit decodes,
averages and re-encodes, so the averaging is in linear light. Each level
is first written, then read as the source for the next, then left ready
for sampling, which is three layouts per level and the reason the loop
is mostly [barriers](../00-foundation/05-synchronisation.md).

**Number of levels.** Halve the larger side, rounding down, until it is
1: 128×128 has 8 levels, 512×256 has 10.

**Repeat.** Coordinates outside 0..1 wrap around, which is how a 2×2
checker image covers a 20 m floor in one-metre squares.

**Not every format can be blitted with filtering** on every GPU. 8-bit sRGB
can on all desktop GPUs, so the code does not ask. Compressed formats cannot.
The textures of loaded models are compressed, so their levels are calculated on
the CPU, see [Lean scene data](../02-real-scenes/11-lean-scene-data.md#small-levels-must-mean-the-right-thing).

## In our code

Upload and mip chain:

{{code: src/base/image.cpp#mip-chain}}

The sampler:

{{code: src/base/image.cpp#sampler}}

## Checking it

**The mip chain, by numbers.** The test `shapes_mips` renders the scene
from 200 m straight above into a 64×64 image, where every pixel covers
about 3.6 × 3.6 one-metre squares, and requires the centre pixels to be
the same colour within ±10. Before mip generation existed the test was
run and failed: neighbouring pixels read (179, 179, 179) and
(71, 71, 71), whichever square each pixel's centre happened to hit. With
the chain every centre pixel reads (139, 139, 139).

That value can be predicted. The two squares are 200 and 80 as stored, 0.578
and 0.080 as light; their mean is 0.329. The ground is lit at 78 % (see [First
light](08-simple-lighting.md)): 0.257, which encodes to 139. Averaging the
stored values instead (140, then lit) would give 125. So the number also
proves the averaging happens in linear light.

**A flat viewing angle**, where anisotropic filtering matters:

{{figure: figures/01-shapes-grazing.png}}

    build/debug/vkplay.exe --scene shapes --size 960x540 --camera -6,0.4,6,-45,0 --screenshot docs/book/figures/01-shapes-grazing.png

The squares stay distinct almost to the horizon instead of dissolving
into grey halfway. The soft square edges close to the camera are the
opposite case, magnification: the checker image has only 64 texels per
metre.

**A missing file.** `shapes_missing_texture` points `--assets` at an
empty folder and expects exit code 1 and the file's name in the message.

## What went wrong

**A test that sampled along a grid line.** The check "the cube's front
face shows lines and cells" measured brightness along a horizontal row
across the face and failed with a spread of 209 to 213: no variation at
all. The picture was right. The row was at the cube's half height, which
in an 8×8 grid is exactly a cell border, so every sample landed on the
same white line. The mistake was in the test; the row now runs through
the middle of a row of cells. Worth remembering: when a check fails,
look at the picture before touching the code.

## Try it yourself

**1. One square, one pixel.** The camera looks straight down at squares of one metre, in a picture of 64×64 pixels, and the lens opens 60 degrees. From which height is a pixel
as wide as a square? What will the ground look like from a little below that, and from a little above? Calculate the height, then try 40 and 80 metres (the ground is only 20 m wide, so look at the middle):

    vkplay --scene shapes --size 64x64 --camera 0,40,0,0,-90 --screenshot x.png

### Answers

**1.** At the height h the picture shows 2 · h · tan 30° = 1.155 h of the ground, 64 m of it from h = 55 m. From 40 m one still sees light and dark squares, between 96 and 169. From 80 m all of the ground is
139, the number from above: the level in which each texel is the mean of light and dark squares has taken over.

## Further reading

- Lance Williams, "Pyramidal Parametrics", SIGGRAPH 1983 (the origin of mipmaps)
- Vulkan specification, "Texel Filtering" and "Image Operations Overview"
- "The Importance of Being Linear", GPU Gems 3, chapter 24:
  <https://developer.nvidia.com/gpugems/gpugems3/part-iv-image-effects/chapter-24-importance-being-linear>
