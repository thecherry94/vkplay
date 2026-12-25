# Fire and sparks

## Why

Below the dyer's vat lie embers, and nothing burns. Over the noodle bar hangs a neon sign that has never
failed. What is missing are the things that are never the same for a second: flames, sparks, a light that
flickers. Nobody has to look at them to notice that they are not there.

{{figure: figures/06-fire.png}}

    vkplay --model assets/models/showcase/showcase.gltf --camera 0.5,1.2,-0.45,19,-11
        --set sun_azimuth=62 --set sun_elevation=40 --set sun_size=0.53 --set exposure=1.4
        --set bloom=0.05 --set renderer=2 --set upscaler=3 --set quality=3
        --set particles=1 --set time=2 --set time=-1@1 --frames 118 --size 1920x1080 (here the middle of it)

## The idea

Before anything was built, all candidates were faked: calculated by a script and laid over pictures of our own
renderer. Six kinds, five seconds each, beside the scene as it was. Three were seen at once. The others are in
[What went wrong](#what-went-wrong).

**A spark is a number.** In the usual **particle system** the GPU keeps a list, throws new particles in and
takes dead ones out. Ours is fixed: number 17 of this fire is born again every 2.2 seconds, and where it flies off and how
long it lives follows from its number and from which life it is. So nobody counts, and the same second always has the same sparks.

**A flame is a formula.** Like [steam](03-steam.md), it is asked how hot it is at a place, and a pixel
adds up what its line of sight meets. Nothing is remembered.

**Both are drawn last**, after denoiser and upscaler, as [rain](04-rain.md) is. Those
recognise things by where they were a frame ago. A spark is somewhere else each time, and a flame has no surface at all.

**Their light goes the other way round.** What a flame shows is laid over the finished picture. But what it lights must be in
the picture from the start, or the denoiser never sees it. So a flame is also a lamp, one of the thousands
in the [list of all lamps](../05-real-time/08-choosing-lamps.md).

## The details

### Sparks

**Following one.** Air drags a spark along, and a spark bounces off what it hits. For that there is no formula, so its way is followed in steps
of 1/120 second. The steps are the same however many pictures are made. The last place and speed are kept, but only to save work.
If the clock jumps, or the picture is the first, the shader begins at the birth and arrives at the same place, to the last bit.

**Drag.** How fast a spark would fall in still air says how strongly air holds it. One of 1.5 mm from a wood fire falls at about
0.9 metres per second, and takes on the speed of the air in a tenth of a second. A drop of molten metal falls at
seven and hardly notices the wind.

**Air that turns.** It is a sum of eight waves, from 1.1 metres down to 11 centimetres. Each has a speed at a right angle to the direction in which
it runs. That makes no air and loses none, whatever the sum looks like. Above a fire a column of hot air rises, gets wider and
slows down.

**Bouncing.** Each step sends a ray as long as the step, two centimetres. If something is there, the spark leaves
it again with a third of its speed. Other engines ask the picture instead: is the spark behind what the camera sees
there? That costs no ray, but knows nothing of what is hidden or outside the picture. For us a hundred rays are nothing.

**A line, not a dot.** While the picture is taken, 1/48 of a second, a spark flies several centimetres. So a pixel asks how
far it is from that line. A spark that is thinner than a pixel makes it so much weaker, and one that is spread along
a line too.

**The colour is a temperature.** What glows sends out light by its temperature alone. **Planck's law** says how much of each colour. We ask it at three
wavelengths. A little cooler means much darker, and blue goes first, then green:

{{diagram: diagrams/glow-colors.svg}}

So a spark from a fire is born yellow, turns red halfway through its life, and is then simply no longer there. Nobody has to fade it out.

### Flames

**Where it burns.** The flames stand on a ring, or on a heap if the ring has no radius. Noise says for each place on it
how well it burns: high here, low there, in some places not at all, and that changes within a second or two.

**What it looks like** is decided by the air. The hot gas rises at 1.5 metres per second and is pushed aside on its way. So the place is
first shifted by a coarse noise that rises with the gas, and then asked for a finer one: noise that is bent by noise. Low down, near the wood, nothing is
torn. Further up there is less heat, and the noise bites pieces out of it, until single tongues come loose.

**Light on the way.** What a line of sight meets is added up, in steps of three centimetres, and the order does not matter. What is thin is
dim: the edges fade by themselves. It is brightest and yellow low down, where it is hottest, and red at the tips. All steps are of one length, wherever the sight ends, for a reason told [below](#what-went-wrong).

**What film makes of it.** Real flames are orange all through. In photographs they are red at the tips and yellow, nearly white, at the foot, because each layer of a film has a
brightness beyond which it shows no more: red gets there first, then green. We do the same with the sum of each line of sight, after the exposure, for that is what film sees. And what glows with soot is not clear.
The more light a flame sends out, the less one sees through it.

**Four pixels together.** From close by a fire fills the picture, and two million lines of sight take 0.7 ms. A GPU always draws pixels in squares of two by two, and lets the four
look at each other's results. They look through the same tongue of flame at nearly the same place. So each takes every fourth step only, no two of them the same ones, and all four show the mean. That is true from close by. From seven metres a tongue is a few
pixels wide, and one would see the squares. So they share only as long as a pixel is narrower than 3.2 millimetres at the fire, which in a picture of 1080 rows is up to 3 metres away. Farther off each looks for itself, and there are fewer of them.

**Where it meets something solid** it fades over its last three centimetres. How far one sees comes from the G-buffer, and that is small: at `quality=3` one of its pixels is as large as four
of the picture. Its rays are also shifted a little in every frame. So the four nearest are asked, and each counts by how close it is.

**At an edge.** There that is not enough. If one of the four sees the brick and the next one what lies behind, the flames end in steps, each two pixels wide. But the picture there is sharp, since the upscaler has made it so. So the light is
summed up twice on the way: as far as the nearest of the four, and from there to the farthest. If there is any light in the second sum, four rays go through the pixel itself and ask how much of it is open. That is a narrow seam, and the rays take 0.02 ms.
On a steep slope the four differ too, though nothing ends there. The direction of the surface tells how much they may.

### Light

**A lamp that nobody can hit.** A band of twelve pieces stands where the flames are, in the list of lamps, but in no structure for rays: a ray passes
through a flame. A [path](../05-real-time/04-real-time-paths.md) can find a lamp in two ways, by choosing it or by running
into it, and each way counts only in part. Here one of the two never happens. So such a lamp is marked, and choosing it counts in full. Nothing else in the path
shader had to be changed.

**How bright?** As bright as the flames it stands for, but a little yellower, for a reason told [below](#what-went-wrong). A test adds up what a fire sends out, cube by cube, and compares it with the band. Each piece follows the flames at its place.

**Things that flicker.** The embers and the neon tubes are lamps of the model already. The file names their material, and in every frame its light is written
anew. How often a lamp is chosen stays as it was: that decides only how noisy the picture is, not how bright.

**How a fire flickers.** Hot gas over a fire comes in puffs, and the wider the fire, the slower: about 1.5 / √(width in metres) times a second. For half
a metre that is twice, and single tongues are faster. We add three smooth, uneven waves, of about 1, 4 and 9 changes a second.

**A loose contact** fails every 10 to 18 seconds: dark, weak, dark once more, and whole again, all in about a second. Never three flashes within a second, for that is
where flicker can hurt people.

**Haze forgets.** Light in [fog](02-light-in-the-air.md) is a mean of 32 frames. Around a sign that has just failed it would glow on for half a
second. So the fog is told which lamp was switched, and forgets the past near it.

### In water

Level water shows what one would see if the world went on below it, upside down. So every fire and every spark is drawn a second time, below the
water, and only pixels of water take it. Two distances decide whether it is seen: how far the water is, and how far the thing behind the mirror image is, which the
[rings](04-rain.md) need as well.

### Leaves

A leaf that falls from the vine is solid. It needs a shadow, light, a mirror image and motion vectors, and things that move have all of
that; how, is told in [the next part](../06-moving-worlds/01-things-that-move.md). So these are fifteen objects with an animation, in a file of its own, `showcase_leaves.gltf`. A falling leaf swings like a pendulum and glides: it is lowest in the
middle of each swing and stands steep at its ends. At most three are in the air at a time.

### One wind

The umbrellas of the [lane](01-a-street-at-night.md) swing in a wind that exists only in their file. Rain slanted always alike beside them, and steam leaned as
if somebody had propped it up. We filmed the lane with a gust that takes all of them, beside the film without, and saw the difference at once.

So there is one function of time, and whatever moves in the wind asks it. The umbrellas had it first. Their animation comes round every 24 seconds, and so does the gust: five seconds of storm, and
then it is calm. It walks down the lane at 1.5 metres a second. The file says how hard it blows.

- Rain falls at 8 metres a second. A wind of 1.8 metres a second makes it slant by 13 degrees. Streaks are drawn by leaning the whole world the [other way](04-rain.md#the-details), so
  a slant that changes is one other number in each frame.
- Steam is carried off, but only where it rises into the open. The map of the rain knows what has a roof: over the pots in the bar nothing stirs.
- Sparks get the wind as part of the air that drags them.

**What it leaves out.** Rain has one slant in the whole picture, that of the place of the camera. Single sparks light nothing. Fire and sparks are not seen in mirrors that are not level water, and the reference path tracer has only their lamps. Flames throw no heat haze, and
nothing burns down. A leaf that lies still has a dark shadow below it. As long as it falls, Ray Reconstruction makes a faint smear of its shadow, as it does with [every shadow that moves](../06-moving-worlds/03-shadows-on-time.md).

{{figure: figures/06-loose-contact.png}}

    vkplay --model assets/models/night_alley/night_alley_walker.gltf --camera 0.1,1.15,4.9,0,-4
        --environment assets/models/night_alley/night_sky.hdr --set renderer=2 --set upscaler=3
        --set quality=1 --set sun_strength=0 --set exposure=1.5 --set bloom=0.05 --set fog=0.04
        --set fog_height=6 --set steam=1 --set rain=1 --set particles=1 --set wind=1
        --set time=15 --set time=-1@1 --frames 152 --size 1920x1080

## In our code

What a scene can ask for:

{{code: src/base/particles.h#particles-file}}

A spark's life, the air, and one step:

{{code: src/base/shaders/sparks.slang#spark-birth}}

{{code: src/base/shaders/sparks.slang#swirl}}

{{code: src/base/shaders/sparks.slang#spark-step}}

{{code: src/base/shaders/sparks.slang#glow}}

What is drawn of it:

{{code: src/base/shaders/particles.slang#spark-line}}

The flames, and a line of sight through them:

{{code: src/base/shaders/flames.slang#flame-heat}}

{{code: src/base/shaders/flames.slang#flame-light}}

{{code: src/base/shaders/flames.slang#flames-along}}

In water:

{{code: src/base/shaders/particles.slang#in-water}}

{{code: src/base/shaders/particles.slang#flames-at}}

What film makes of the light, and rays at an edge:

{{code: src/base/shaders/flames.slang#flames-shown}}

{{code: src/base/shaders/particles.slang#at-an-edge}}

Four pixels that share their work:

{{code: src/base/shaders/particles.slang#flames-shared}}

Their light, and what flickers:

{{code: src/base/particles.h#flame-lamps}}

{{code: src/base/particles.h#flicker}}

{{code: src/base/particles.cpp#fire-level}}

{{code: src/base/particles.cpp#contact}}

The wind:

{{code: src/base/wind.h#wind}}

{{code: src/base/wind.cpp#wind-at}}

The two halves of a frame, and the leaves:

{{code: src/base/particles.cpp#particles-trace}}

{{code: src/base/particles.cpp#particles-draw}}

{{code: tools/make_showcase.cpp#falling-leaf}}

A model brings its fire along in a file `particles.txt` in its folder; `--set particles=1` switches it on, and it must be on from the start for flames to light
anything. `flames=0` and `sparks=0` leave out one of the two, `glow=0.3` holds everything that flickers at that brightness, and `time=5` holds the clock.
`--set wind=1` lets it blow.

## Checking it

`particles_on_cpu` runs the shaders on the processor.

| What | Result |
|------|--------|
| sparks in flight, followed at 7, 24, 60 and 144 pictures a second, against asked once | at the same place, to the last bit |
| in air that stands still, against the formula for a falling body with drag | 0.04 mm off at most |
| the same with the air that turns | pushed 88 mm aside |
| the lowest spark over a floor | 3 mm above it |
| 20 sparks a second wanted | 19.7 come |
| after one second | half of the sparks of a fire are higher than 1 m |
| flames from all sides and from above, against 1500 small steps in double precision | 6 to 7 % off on average for a ring, 2 to 3 % for a heap, for single thin tongues more |
| flames on a level brick: how much their light goes up and down from one row of pixels to the next | 1.6 % of it, where 1.2 % are real; with steps that fit each way 3.7 % |
| four pixels that share their steps, past the edge of the empty middle, against the same four alone | 2 % of the brightest light off at worst |
| bright flames behind our tone mapper, at three exposures | hues from 33 degrees up, where 0 is red and 60 yellow; without the film 15 |
| light of the lamps, against the light of the flames they stand for | 1.01 times as much |
| which piece shines how much | alike by 0.92, where 1 is the same |
| the light of a fire in ten minutes | on average as in the file, from 0.54 to 1.44, up and down 3.3 times a second |
| a gust: how long it is calm between two; sparks that it has carried for 0.6 s | 72 % of the time; 38 cm |
| every drop of slanting rain | 0.0006 off, as straight rain |
| a loose contact in an hour | 257 times, every 10.4 to 18.1 s, for 1.1 s; at most four changes in any second |

Seven per cent, the error against small steps in the table, is much. Steps of three centimetres miss fine tongues. Those have moved on in the next picture, and in our films we could not see that anything is missing. Steps of four centimetres would save another 0.015 to 0.035 ms. In a single picture they look the same. But a film
of them flickers: three metres from the vat `eye.py` reads 25 with them, 12 with three centimetres.

**In the renderer**, `fire_cpu_*` and `fire_gpu_*` draw a room and a pond with a fire: once on the processor, where every pixel asks every spark, and once on the GPU, which draws rectangles. The two are 0.3 to 0.6 steps
of 255 apart, and their mean light less than 0.1 %. In a third pair the fire is so close that four pixels share their work, and once they are forbidden to (551): 0.7 steps. A clock that has run for 1.2 seconds shows the same picture as one that is held there, bit for bit. Without a `particles.txt`
beside the model all pictures stay what they were, bit for bit.

`showcase_leaves` follows the fifteen leaves for two rounds: none falls through anything solid, each lies on something, and three are in the air at most.

**What it costs** on the RTX 3080 at 1920×1080, with Ray Reconstruction: the pass that draws flames and sparks, in ms. Median of four rounds, builds taking turns:

| how far away the fire is | `quality=1` | `quality=3` | before the squares and stripes [below](#what-went-wrong) were gone |
|---|---|---|---|
| 2.2 metres | 0.17 | 0.16 | 0.18 |
| 2.9 metres, as in the picture above | 0.12 | 0.12 | 0.12 |
| 3.4 metres: here each pixel looks for itself | 0.18 | 0.17 | 0.11 |
| 6.3 metres, from the edge of the pool | | 0.10 | 0.05 |
| 8.4 metres, where `show.sh court` begins | 0.09 | 0.09 | 0.05 |
| none, only the sign in the lane | 0.004 | 0.004 | 0.004 |

    python tools/measure/passes.py off=build/linux-release on=build/linux-release:particles=1
        --view fire lane --quality 1 3 --rounds 4 --frames 300

The whole frame takes 0.1 to 0.15 ms longer with a fire at 2.9 metres. But whole frames of the same picture differ by up to 0.7 ms from round to round, so the pass is the better number. A gust costs nothing that can be measured. Nearly all of
the pass are flames. The sparks' way, with all its rays, takes less than 0.01 ms.

**Does the picture follow the light?** (Measured at `quality=1`, before the embers became yellower.) Ray Reconstruction learns from the past, and a light that flickers has none. So a lamp was switched at a known moment, and what was
left of its old light in the pictures after that was measured, in per cent:

| Pictures after the switch | 1 | 2 | 3 | 5 | 10 | 20 |
|---|---|---|---|---|---|---|
| the sign goes out: its tubes | 0 | 0 | 0 | 0 | 0 | 0 |
| what gets most of its light from it, without fog | 2 | 2 | 1 | 1 | 1 | 0 |
| what gets 15 to 40 % from it, without fog | 67 | 59 | 54 | 47 | 36 | 25 |
| the same places in fog that forgets nothing: most of the light | 16 | 14 | 12 | 11 | 9 | 6 |
| and in fog that is told of the switch | 7 | 5 | 4 | 3 | 2 | 1 |
| the embers lose 30 % of their light: what gets most from them | 81 | 66 | 52 | 39 | 24 | 13 |

A large change is followed at once: wall and sign go dark in the same picture. A small one is taken for noise, and is half there after three pictures and three quarters after ten. That
does no harm to a fire. It takes the edge off the fastest flicker, and nothing pumps or trails that we could see.

**Mistakes made on purpose**, each caught:

| `break=` | Mistake | How it shows |
|---|---|---|
| 420 | nothing stops a spark | 5 m below the floor |
| 421 | there is no air | they fall back into the fire, 0.00 instead of 0.99 m high after a second |
| 422 | a new spark goes on where the last one ended | 13 are elsewhere |
| 423 | the fire stands still | flames 0.086 instead of 0.004 off |
| 424 | flames are seen through walls | 0.018 off |
| 425 | sparks are seen through walls | up to 40 steps of 255 in a block of pixels |
| 426 | a mirror image is seen where there is no water | up to 13 steps |
| 427 | a spark is as bright however thin it is | 10 % too much light in the whole picture |
| 428 | the wind blows indoors as well | the plume below a roof leans |
| 429 | rain leans against the wind | drops 0.018 instead of 0.0006 off |
| 430 | a flame shares its light with paths that run into lamps, though none can run into it | 0.4 % too little light in the room |
| 432 | nobody asks rays at an edge | flames behind a sphere, seen with a quarter of the depths: 1.9 steps of 255 off instead of 1.1 |
| 433 | flames are shown without the film | hues down to 15 degrees: salmon |
| 434 | flames do not know what the hour does to the exposure | at dusk another picture |
| 431 | the fog is not told that a lamp was switched | 94 % of its haze left in the next picture, where one looks past the lamp within a metre, instead of 24 % |
| 550 | four pixels share their work, however far away the fire is | the room 2.0 steps of 255 off instead of 0.3 |
| 552 | steps are stretched to fit each line of sight | stripes on a brick, see above |
| `glow=1` | the lamp does not follow the fire | the room is too dark |

## What went wrong

**Three kinds that were not built.** *Dust in a sunbeam* was the first wish. Real motes are a few hundredths of a millimetre large. Drawn thirty times as bright as that they could not be found in the picture, and three
hundred times as bright they looked like broken pixels. Our court is too light for it: motes need a dark room and one beam. *Smoke over the fire* was made with the
[steam](03-steam.md) we have. Dense enough to be noticed, it hid the hammered copper, one of the best things in that scene. *Leaves in the lane* drowned in the rain.

**Teardrops, paper, gas.** The first trial of a flame was what most games do: some forty glowing drops that rise, shrink and are torn by noise. One saw drops. The second was a row of upright sheets that face the camera. That looked like a fire at once,
and on a second look like one cut out of paper: one orange all over, hard feet, all of one height. The third is in this chapter. Here a line of sight
collects light on its way *through* the flame, and all that was wrong is gone without being repaired: thin edges are dim because they are thin.

**A fire that lit nothing.** In the first version only the embers flickered. The flames were beautiful, and the vat above them stayed as it was. Of the light on the front of the copper 1 % came from the fire. A flame has to be a lamp. Now the floor
before the hearth gets a tenth of its light from the fire, the bricks of the rim a fifth, and the tiles beside it two thirds.

**Eleven times too bright.** Then the flames became lamps, with a brightness that looked right on paper. The bricks turned pink and white. The test that adds up both, written because of it,
said: the ring gives 3.2 times the light of its flames, the heap 11.2 times. With the right numbers nothing had to be tuned any more.

**Nearly the same place.** A spark followed picture by picture and one asked once should be at the same place. They were, to a tenth of a millimetre, and the test asks for all bits. The time of each step had been reckoned back from now: now minus
age. That depends, in its last digit, on when now is. Reckoned from the birth it does not. A tenth of a millimetre is nothing, but it is the difference between "the same picture" and "nearly", and only the first can be tested.

**A mistake that repaired itself.** Deliberate mistake 422 lets a new spark go on where its predecessor ended. No test noticed. A second condition beside it, meant for a clock that goes backwards, caught each case. The
mistake now switches off both.

**Questions in the wrong order.** The flames first took 0.35 ms. Most steps of a line of sight are beside the fire, and each of them had asked six noises before it found out. Now it asks first how far away the ring is, then whether anything burns
there, and for the fine noise only where that can still change the answer. It is the same fire, and 0.20 ms. Then somebody walked up to the vat, as people
do, and it was 0.69. When four pixels shared their work it was 0.28 there, and 0.09 from where it had been measured first.

**Rays that were not to blame.** The first version with rays at the edges was right and took 0.63 ms close by, instead of 0.28. We thought of the rays, and made them fewer. That brought 0.15. Then we measured, with one part switched off at a time: without any rays it still took 0.44. A pixel at an edge
did its 24 steps alone, and since a GPU works on [32 pixels at once](../05-real-time/02-how-a-gpu-runs-a-shader.md#the-details), the other 31 waited for it. When no pixel took more steps than its neighbours, it was 0.31.

**A grid on a distant fire.** From three metres the flames were smooth, from six they had a grid of dots, two pixels wide. There the round flank of the vat was taken for one long edge. Between its nearest and farthest depth lay a few centimetres, less than from one step to the next, so it was luck
how much light fell between them. We had looked at one distance only. Now a slope is no edge.

**And another one.** Later a film of the court, seen from the edge of the pool, had a grid again. We had repaired one cause and not asked whether it was the only one.

{{figure: figures/06-flames-grid.png}}

    vkplay --model assets/models/showcase/showcase.gltf --camera 0.7,1.65,3,20,-3
        --set sun_azimuth=62 --set sun_elevation=40 --set sun_size=0.53 --set exposure=1.5
        --set bloom=0.05 --set renderer=2 --set upscaler=3 --set quality=3
        --set particles=1 --frames 90 --size 1920x1080 (left with --set break=550)

Two more were left. The first was in the open: four pixels that share their work show the same light, and so a fire seen from seven metres was made of squares of 2 × 2. A test had even seen it. It compares the GPU with the processor, and when sharing was introduced its limit was
widened, with a comment that explained why the two differ. The explanation was right, and it was the fault.

The second were stripes on the level rim of the hearth, and they stayed when nobody shared. We suspected the depths, since the stripes lay where flames meet the brick. Then we rebuilt that rim in the test on the processor, where the depths are exact, and the stripes were there. The 24 steps were stretched so that the last one ended where the sight ends. On a level
brick it ends a little farther away in each row of pixels. So all steps shifted a little from row to row, the last ones most, and flames five centimetres thick are met by two or three steps only, sometimes by one more, sometimes by one less. The first repair fitted the steps to the way through the whole fire, as if no brick were there. It changed next to nothing: the fire stands on that
brick, so its lower end is the brick once more. Now all steps are three centimetres long, whatever they meet, and those behind the brick are left out.

And that brought a fault of its own. Nothing burns in the middle of a ring, so a line of sight leaps over it, now by whole steps. At the edge of the middle one pixel leaps over nine steps and its neighbour over ten. If the two share their work, both then ask at the same place, and nobody at the next one. From close by one saw fine upright lines. Mesa's driver had let it pass, a little below the limit of the test; on the card the test failed.
Four pixels that share now leap by multiples of four.

**Pink fire.** Somebody looked at the first film and said at once: the embers are pink. We looked for a wrong colour and found none. They sent out what a body at 1500 Kelvin does, 1 : 0.30 : 0.03 of red, green and blue.

{{figure: figures/06-pink-fire.png}}

It was the [tone mapper](../02-real-scenes/04-hdr-and-tone-mapping.md). Ours bleaches what is too bright by adding as much green as blue. That keeps the hue of most things, but an orange three times as bright as white becomes 252, 178, 133, and that is salmon.
Red bricks in the light of a fire do the same. We left it as it is, since everything else in our scenes is tuned to it, and chose the fire to suit it: flames are filmed as told above, their lamps are yellower at the same brightness, and the
embers too, at a third of it. The price is that the fire lights the floor before it with a tenth instead of a fifth, and that the logs above the embers look slightly olive. And if a picture is exposed much
more, as in the court at dusk, the bricks deep in the hearth turn a little pink all the same. Whether bright colours should keep their hue is a question about all our pictures, not only those with a fire. The
[chapter on tone mapping](../02-real-scenes/04-hdr-and-tone-mapping.md#the-details) has a second curve that answers it differently: with `--set tonemapper=3` the bricks are orange and the embers yellow. It is a choice for now, until somebody has walked around with it.

**Old program, new shaders.** A struct that program and shaders share had grown by 16 bytes, and the `static_assert` that guards it stopped the build, but nobody read the message: the old program ran with the new shaders, read addresses from the wrong place, and the driver reported a fault.
Since then `scripts/dev.sh` draws nothing from a folder whose last build has failed.

**A file no card may refuse.** Not every GPU lets four pixels share. We asked at the start whether this one does, and chose the shader by the answer. That was not enough. Sparks and flames
were compiled into one file, and Vulkan wants a card to be able to do *everything* a file asks for, also what is never called. Such a card would not even have had sparks. Ours can do it, so no picture was wrong and no test
that draws complained. One that only reads the compiled files did. The shared flames now have a file of their own.

That was not enough either. In that file lay the vertex shaders, too, unused. There are cards that let pixels share, but not corners, and they judge a file as a whole. Ours can do both. Mesa's driver for the processor cannot, and its validation said so. Now the file holds the one shader that shares.

**A leaf nobody saw.** The first leaves had the green of the vine. In the shade of the court they were dark spots on dark stones. A leaf that falls has turned yellow. So have ours.

**One name for two winds.** The clouds had got a setting `wind`, in metres per second, while this chapter was written on another branch and called its gusts `wind` as well. Git merged both without a conflict, everything compiled, and all tests passed, for the scene asked for its settings one after the other: the gusts came first, and the wind of the clouds could not be set any more. Now it is `cloud_wind`, and the test `model_settings` looks for names that are taken twice.

**A flame that was taken for a lamp that moves.** Lamps that move are the last ones of the list, and where they begin was found by walking back from its end for as long as a lamp belongs to a thing that moves. A flame belongs to nothing. The number for nothing is the largest there is, and so it also counted as
"later than the first thing that moves". In all our scenes the walk had ended before, at a lamp that stands still. One without such a lamp crashed while it was opened.

## Try it yourself

**1. Something is in the wrong order.** What do the flames not know here? The answer is one word.

    vkplay --model assets/models/showcase/showcase.gltf --camera 0.5,1.2,-0.45,19,-11 --size 640x360 \
        --set sun_azimuth=62 --set sun_elevation=60 --set sun_size=0.53 --set exposure=1.4 \
        --set renderer=2 --set upscaler=3 --set quality=1 --set particles=1 --set time=2 \
        --frames 60 --set break=424 --screenshot x.png

**2. How a spark goes out.** Planck's law says that what glows at the temperature T (in kelvin) sends out light of the wavelength λ (in micrometres) nearly in proportion to $e^{-14388 / (\lambda T)}$. A spark cools from 1300 to 1000 K. What share of its red light (0.62), of its green (0.53) and of its blue (0.45) is left?

### Answers

**1.** Distance. They are drawn over the finished picture without asking what is in front of them, so one sees the back of the ring through the bricks and the vat. That is the price of drawing something last: it has to look up by itself how far one sees in each pixel.

**2.** 0.47 %, 0.19 % and 0.06 %. The spark has lost a quarter of its temperature and 99.5 % of its red light, and even more of the others. So it turns red and is gone, and nobody has to write a rule for that.

## Further reading

- Robert Kraichnan, *Diffusion by a Random Velocity Field*, Physics of Fluids, 1970: turbulence as a sum of waves
- Robert Bridson, Jim Hourihan and Marcus Nordenstam, *Curl-Noise for Procedural Fluid Flow*, SIGGRAPH 2007: the other usual way to air that is neither made nor lost
- Baki Cetegen and Tarek Ahmed, *Experiments on the Periodic Instability of Buoyant Plumes and Pool Fires*, Combustion and Flame, 1993: how often a fire puffs
- Duc Quang Nguyen, Ronald Fedkiw and Henrik Wann Jensen, *Physically Based Modeling and Animation of Fire*, SIGGRAPH 2002: fire as it is calculated for films
- Billy Khan and Matt Stack, *A Beautiful Hell: Path Tracing in DOOM: The Dark Ages*, 2025: particles in a second structure for rays, fog and smoke left out
- Alexander Mueller, *Smolder: Volumetric Effects in 007 First Light*, SIGGRAPH 2026: smoke with a body, and why its light costs more than its shape
- [RTX Remix](https://github.com/NVIDIAGameWorks/dxvk-remix), NVIDIA, open source: a particle system for path-traced games, with sparks that ask the last picture what they hit
- W3C, [Three flashes or below threshold](https://www.w3.org/WAI/WCAG22/Understanding/three-flashes-or-below-threshold.html): how fast light may flicker
