# Displays that shine

{{figure: figures/05-displays.png}}

## Why

The displays of our game were drawn like paper: a letter ended where its edge was, and a screen of a station was a dark card before the picture. Beside a space game that people admire ours looked flat, and the reason was not the drawing. There, lines and letters are *light*. They spill a little over what is around them. And behind a screen one still sees where one is, only out of focus.

Both are effects of a lens, and [the lens](12-through-the-lens.md) we have. But it works on the light of the scene, before the curve that makes colours of it. The user interface comes after that curve, and its white is no brighter than paper. What is to shine has to be said in another way.

## The idea

**Two images at once.** A graphics card can write several images with the same triangle. So the interface is drawn once, into the finished picture as ever, and at the same moment into a second image that starts black: there each triangle leaves only the light that it gives off. A white letter leaves white. A dark panel leaves black, and covers what was there, as it does in the picture. This second image is blurred, and laid over the picture.

**The picture out of focus** is made before the interface is drawn: a small, soft copy of the picture. To the interface it is a texture like any other, and can be drawn into any rectangle.

Both need a wide blur, and both get it in the same way: to a quarter of the size and again to a quarter, softened there, and back.

## The details

**Asked before blending.** Which pixels shine? One could look at the finished second image and take what is brighter than some limit. But the edge of a letter covers half a pixel, so that pixel is half as bright and falls below the limit. A thin line that moves slowly lies now on one row of pixels, now between two, and its glow would blink. So the question is put to the *colour of the triangle*, in the shader that draws it. There a letter is white all over, and only its alpha says how much of the pixel it covers. Blending then does what it always does.

{{code: src/base/shaders/ui_draw.slang#shines}}

**Black words in a white row.** The chosen row of a list is white with black words in it. Around every one of them it is bright, so the blur brings light to all of them, and they turn grey. Nothing but the surroundings tells such a word from the night beside the row. Beside a straight edge the blurred image never has more than half of the row's brightness, however close to the edge one looks. Within the row it has more. So the glow fades out where the wide blur shows between 0.40 and 0.55, and where the narrow one already shows a lot, which is so within the strokes of thin letters. Black words 28, 42 and 60 lines high then get at most 1 of 255 steps brighter with a glow of 0.5.

{{code: src/base/shaders/ui_light.slang#glow}}

**Light on top, but never more than white.** The glow g is laid over a colour c as c + g (1 − c). Dark things get nearly all of it, white gets none, and no colour runs into the limit and changes its hue. The blending unit does it by itself: the source is multiplied by one minus what is there. So the shader need not read the picture.

**Only where there is some.** A pass over the whole picture takes its time even if it does nothing, 0.026 ms at 2560×1440 on an RTX 3080. So the glow is laid over the picture in tiles of 64 × 64 pixels. Before it draws one, the vertex shader looks at the smallest image, which has 16 pixels for a tile. Is it black there and around, the tile becomes a point, and nothing is drawn. On a display that fills two thirds of the picture 0.016 ms were left, and 0.004 where nothing shines.

{{code: src/base/shaders/ui_light.slang#tiles}}

**Which numbers?** Two kinds of numbers are in question, light and the numbers that the display stores for it. The interface is [blended in stored numbers](../01-interactive-core/09-debug-ui.md#the-details), since its designers chose its colours on a screen that does the same. The picture out of focus is a texture of that interface. So it has to hold stored numbers as well, or it comes out too dark. We also blur in them. A camera would blur light: a small lamp out of focus would become a bright disc. That is more beautiful, and brighter, behind words that somebody wants to read.

**To a quarter, evenly.** Each pixel of the small image is a weighted mean of 8 × 8 pixels, most from the middle and less towards the edge. Each pixel of the picture so belongs to two small ones in a row, by how close it is to each, and always with the same sum. Whatever moves in the picture then moves evenly in the small one. A single read for each small pixel sees only the middle 2 × 2 of its 4 × 4 pixels. A thin line that moves is then seen in one half of its places and missed in the other, and its glow blinks.

{{code: src/base/shaders/ui_light.slang#shrink}}

**And back by a curve.** The smallest image has 90 lines. Drawn sixteen times as large by straight lines between its pixels, one sees them: squares, and creases along their borders. A cubic curve through 4 × 4 pixels has neither, and with a trick it takes four reads, not sixteen: a place between two pixels gives both of them, with the weights that one wants.

{{code: src/base/shaders/ui_light.slang#grow}}

**The same on every screen.** A blur of 20 pixels on a screen of 1440 lines has to be one of 10 on a screen of 720. All widths are therefore shares of the height. The small images have about 360 and 90 lines on every screen, but not exactly, since a picture is only made smaller by whole numbers. Each step on the way blurs a little by itself, and we know how much. Squares of standard deviations add up, so what is missing can be calculated:

    at 1440 lines:  400 = 20² = 2.7 + 42.7 + 85.3 + 2.7 + what the softening has to add

The softening then works with a bell curve of √266.6 = 16.3 pixels, which is one pixel of the smallest image.

{{code: src/base/ui_light.cpp#softness}}

**From the first light on.** Writing two images takes longer than writing one, for every pixel. And what lies lowest on a screen covers all of it and is dark: the picture out of focus, and a ground that makes it darker still. Until something shines, the second image would be black whatever is drawn. So the list of commands is looked through on the processor, up to the first triangle with a bright colour. There a command of ours is put in, at which the drawing into one image ends and that into two begins. If nothing shines, nothing else happens at all.

**No lamp.** The picture out of focus is drawn by the interface, and may have a sun in it. That must not shine a second time. So wherever it is drawn after the first light, it gets another pipeline, which covers but gives no light.

{{code: src/base/ui_light.cpp#first-light}}

## In our code

Whoever builds the interface asks for light in every frame, by `ui_light_want`. If nobody does, no image is made, no pass runs, and the interface is drawn by the same commands as before.

Around the drawing of the interface:

{{code: src/base/ui_light.cpp#layer}}

{{code: src/base/ui_light.cpp#backdrop}}

The pipelines draw with the vertices and textures of Dear ImGui's own backend, which stays as it is. That works because Vulkan calls two layouts compatible if they are described in the same way, whoever made them:

{{code: src/base/ui_light.cpp#pipelines}}

In a window they are made on another thread when the first display asks for them, and the glow appears a moment later than the letters. No frame waits.

**What it costs.** Everything that the interface takes, in milliseconds on an RTX 3080 at 2560×1440: for the display in the figure, which covers two thirds of the picture, and for one that covers all of it (`display=2`). Medians of 600 frames, four runs of each kind taking turns:

| | two thirds | all of it |
|---|---|---|
| as ever | 0.020 | 0.030 |
| with a glow of 0.5 | 0.108 | 0.115 |
| with the picture behind | 0.092 | 0.105 |
| with both | 0.160 | 0.174 |

So both together cost 0.14 ms. The pass "ui light" takes 0.057 of them and "ui backdrop" 0.033. The rest hides in the drawing, in two places. Each pixel that is written into two images takes longer, 0.03 ms in all. And reading the picture has an aftermath: what is drawn into it afterwards takes 0.022 ms longer. They stay if the reading is left out and only the barrier is kept, so it is the barrier. Our explanation is that a card keeps an image that is being drawn into packed, and has to unpack all of it before anybody may read it.

The images take 17 MB, 15 of them for the layer of what shines.

## Checking it

    vkplay --scene shapes --ui --set display=1 --set glow=0.5 \
        --set backdrop=1 --size 2560x1440 --screenshot display.png

shows a display that means nothing. `test_ui_light` draws bars, words and panels over pictures whose every pixel is known:

| Question | Found on the RTX 3080 |
|------|--------|
| the letters with the faintest glow, and without any | the same, bit for bit |
| blue 3, 10, 25 and 90 lines above a bright bar 10 lines high | 17, 10, 2 and 0 steps of 255 |
| what dark panels change around them | nothing |
| dark words in a bright row | at most 1 step brighter |
| the glow beside one calculated the slow way | at most 6 steps away, 0.08 in the mean |
| a thin line that moves by parts of a pixel | its glow varies by 9 %, and its middle is never more than 0.21 pixels off |
| the picture out of focus beside a calculated one | at most 2.6 steps away, its mean 0.03 |
| no memory for the images | the letters as ever |

Each question is asked once more with a deliberate mistake (1030 to 1038), and the answer then has to be no. `shapes_display_leaves_no_trace` lets the whole program switch the light on and off again, and compares the last picture with one of a run that never had it, byte for byte.

## What went wrong

**Grey words.** A preview of the displays on the processor showed it first: the words in the chosen row were grey. The rule found there asked the narrow blur only: no glow where it shows more than 0.62. That is right for strokes as thin as the blur is wide. In bold letters it left up to 45, 54 and 71 steps of 255 at full strength, for letters 28, 42 and 60 lines high. The test said so. Now both are asked.

**A mistake that broke a rule of Vulkan.** One of the deliberate mistakes makes the picture out of focus too late, after the interface has been drawn. In the first frame nothing had ever been written into that image, and the interface read it all the same. The test found what it should find, and validation reported an error beside it. A deliberate mistake may make a wrong picture, never a wrong program, so this one now prepares the image first.

**A limit that made lines blink.** The first plan asked the finished second image what is bright enough to shine. Calculated on paper, a line one pixel wide would have lost four fifths of its light whenever it lay between two rows of pixels. So it was never built.

## Try it yourself

**1. Where does the time go?** What costs more, the glow itself or drawing the interface into two images at once? Guess, then run this, and once more without `--set glow=0.5`:

    vkplay --scene shapes --ui --set display=1 --set glow=0.5 \
        --size 2560x1440 --frames 600 --benchmark lit.json

The pass "ui" has everything in it, "ui light" the glow without the drawing.

**2. How far does it reach?** Calculate how bright the glow of a long bright bar, 10 lines high, is 10 lines beside it: a bell curve over a bar is the difference of two values of its integral Φ. Compare with the line "10 lines" that `test_ui_light` prints.

### Answers

**1.** On an RTX 3080 "ui" grew from 0.020 to 0.108 ms. Of these 0.088 ms the glow is 0.057 and the second image 0.031.

**2.** The narrow blur: Φ(20 / 4.5) − Φ(10 / 4.5) = 0.013. The wide one: Φ(20 / 14.5) − Φ(10 / 14.5) = 0.161. With a strength of 0.5 that is 0.5 (0.55 · 0.013 + 0.45 · 0.161) = 0.040, times 0.98 for the rule about surroundings, so 10 steps of 255. The test prints 10 at 1440 lines.

## Further reading

- Jorge Jimenez, *Next Generation Post Processing in Call of Duty: Advanced Warfare*, SIGGRAPH 2014: why a blur made of small images blinks, and what to do about it.
- Christian Sigg, Markus Hadwiger, *Fast Third-Order Texture Filtering*, GPU Gems 2, chapter 20: the cubic curve with four reads.
- The Vulkan specification, "Pipeline Layout Compatibility".
