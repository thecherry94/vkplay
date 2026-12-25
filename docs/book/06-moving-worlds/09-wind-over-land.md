# Wind over land

## Why

A picture of a meadow may be taken for a photograph. A film of it may not, if it stands still. And it is not enough that each blade trembles. What one remembers of a summer's day is the gust that is seen before it is felt: far away the grass turns lighter, the light patch runs towards one, it is here, and then the tree
beside the track begins to rustle.

{{figure: figures/06-gust.png}}

(This is not a view of the meadow but a slice through sixteen seconds of it. How it was made is told [at the end](#what-went-wrong).)

## The idea

**The wind is a field, and nobody asks who stands in it.** Taylor noticed in 1938 that what the wind brings changes slowly; mostly it is carried past. So a gust is a pattern on the land that travels as a whole. We need one function:

    how hard does it blow at this place, at this time?

Everything that moves asks this same function, the grass, the birch, the bush. So the wave in the meadow *is* the one that arrives in the tree. Nobody has to arrange that.

**Two layers.** The [open land](../07-large-worlds/04-open-land.md) of the next part has 25,000 squares of meadow, each one metre wide. They cannot be bent blade by blade: that is 430 million triangles. But there are only 42 different ones, placed many times. So:

1. **Each square leans as a whole,** and each tree does, by its matrix. That is where the gust is. A matrix costs next to nothing.
2. **The 42 squares themselves are bent,** vertex by vertex, once for all of their places, and so are the few trees that stand close by. That is where the small things are: blades tremble, boughs swing, leaves flutter. It is the same trembling everywhere, and nobody notices, because the lean is not.

**No memory.** How a plant stands follows from the clock alone. So one can also ask how it stood a frame ago, and gets the [motion vectors](../05-real-time/01-motion-and-history.md) for nothing. No springs, nothing that could blow up, and a moment looks the same however one gets there.

## The details

**Leaning is a shear.** The second column of a matrix says where "up" goes. Tilt this column alone, and the feet stay where they are while the tips go to the side. Then it is made as long as before: a stalk that goes to the side comes down.

{{code: src/base/shaders/sway.slang#lean}}

**The gust.** Smooth noise makes hills of wind: it swells up and dies down evenly. Real gusts have a front: they come within a second and take four to go. So the pattern is a row of fronts, about 42 metres from one to the next, which noise shifts back and forth and bends. Another noise decides how strong each is. All of it is carried along at 6.5 metres a second, so one
arrives every five to seven seconds. On top come waves of three metres within the gust. They run at only six tenths of its speed, as in a field of corn, where the wave lags behind the wind that makes it. A square that is larger than such a wave takes the mean, which is none.

{{code: src/base/shaders/gust.slang#gust}}

**No skeleton.** Usually a tree in the wind has bones, and somebody says for each leaf on which bough it hangs. We bend space instead. Noise tells for each point how far it is taken: nothing at the foot, more with each metre of height, most far away from the trunk. Whatever touches goes the same way, so no leaf comes off its twig, although nobody knows that there are twigs. For leaves alone comes a
finer noise, 8 centimetres large, as large as they are, which turns them in their place.

{{code: src/base/shaders/bend.slang#bend-field}}

**Which way does it face now?** A surface that is bent turns its normal. If space is bent by a function, that is easy to find out: take two small steps along the surface, look where they are taken, and see what plane they span.

**How far has a point come?** Its object has leant, and its mesh has been bent as well. The way of the point is the sum of the two. But the bending is measured inside the mesh, and the object may stand turned and leaning. So that part has to be turned as the object stood *in the last frame*: that is where the old point was. {{file: src/base/shaders/way_within.slang}}

**Taking turns.** To bend three million triangles and to refit the boxes around them took 2.4 ms. The refitting is most of it. So the meshes are dealt into two hands with about as many triangles each, and in each frame only one hand is bent. Blades tremble thirty times a second then instead of sixty, while everything goes on leaning sixty times. A mesh that rests in this frame has not moved, and its motion vectors must say so. But the ways it came in the frame before
still stand in their buffer. So whoever reads them asks first whose turn it was.

{{code: src/base/sway.h#wind-turns}}

**Everything on the card.** The processor would have to work out and send 33,000 matrices in each frame. It sends one block of 72 bytes instead: strength, direction, clock. A compute pass writes the matrices straight into the list of which the [top level](../03-first-rays/01-acceleration-structures.md) is built.

{{code: src/base/sway.cpp#sway-record}}

**Before the card may do that** the processor follows every number once, when the scene is loaded: that a job writes only into vertices that are its own, and a place only into the matrix of an object that sways. A wrong number there would write somewhere into the memory of the card.

{{code: src/base/sway.cpp#sway-problem}}

## In our code

A file says what sways and how far, `"extras": {"sways": 0.85}` at an object, and what is bent, `"extras": {"windy": 1}` at a mesh, 1 for grass, 2 for a tree. The wind blows with `--set wind=1`, like the gusts of [Fire and sparks](../05b-air-fire-water-glass/06-fire-and-sparks.md) in the lane; `breeze` is how hard it blows over land.

| What | Where |
|---|---|
| The wind | {{code: src/base/shaders/gust.slang#gust}} |
| Leaning | {{code: src/base/shaders/sway.slang#lean}} |
| Bending | {{code: src/base/shaders/bend.slang#bend}} |

## Checking it

`sway` runs both shaders on the processor and asks for what must be true of anything that stands in the wind: feet stay, neighbours lean alike, nothing is torn, a stalk keeps its length, a gust that is here now was 6.5 metres upwind a second ago, and each point has come exactly from where it was in the last frame. `wind_gpu_*` asks the whole renderer: rays find
what is drawn; the same moment is the same picture; after the wind everything stands as before it.

| N | Mistake | Noticed by |
|---|---|---|
| 530 | nothing ever leant differently, say the motion vectors | `sway` |
| 531 | each plant has a clock of its own | `sway` |
| 532 | feet slide | `sway` |
| 533 | rays see how things leant a frame ago | `sway`, `wind_gpu_rays_533` |
| 534 | normals stay as they were | `sway` |
| 535 | how far bent vertices have come is forgotten | `sway` |

**What it costs**, RTX 3080, for 33,000 things that lean and three million triangles that are bent:

| | ms |
|---|---|
| leaning and bending | 0.35 |
| refitting the boxes around what was bent | 0.3 |
| the whole frame, more than without wind | 0.7 to 0.9 |

Two things brought that down. Without turns it was 0.65, 1.8 and 2.6. And the trees of boxes are [built quickly and not carefully](04-skins.md), which had been found for people. For a meadow it holds as well, although nearly every ray goes through these trees. Refitting takes 0.31 instead of 0.98 milliseconds, and the paths
take at most 0.15 longer. In three places, at two qualities and in three rounds of each, the whole frame was 0.5 to 0.7 shorter.

**Never built again.** Somebody who walks gets a new tree every two seconds, because their pose gets further and further from the one the tree was made for. A plant always comes back to where it was. So the trees of what the wind bends are built once and then only refitted; after 1500 frames the paths are as quick as at the beginning. {{code: src/base/accel_plan.cpp#bend-work}}

## What went wrong

**Nothing was bent, and all tests passed.** The files say `windy` at a mesh. The library that reads glTF hands over the "extras" of everything, only not those of meshes: of these it says where they *stand*. So the loader never saw the word. The unit test had set it by hand. In the picture everything still moved, since leaning worked. It came out because a line was missing in the
log: *6 structures bend*. Now the test reads it from a file.

**Then the first bent leaf crashed.** Not on the card, thanks to the rule to try new layouts of data on the processor first. Pipelines for bent things were only made in scenes with skins.

**A film without a gust.** The first film showed twelve seconds of a meadow in which nearly nothing happened. Everything was right; a gust had just passed, and the next one came after 22 seconds. Noise does that: its hills are nowhere near each other when one waits for them. Smaller noise brought one weak gust in fifteen seconds. Then came the fronts. How did we see that nothing happened? By a slice through time: take
one row of pixels of each frame and put them below each other. What stands still makes upright lines. A gust is a bright band that crosses them on a slant; that is the figure at the beginning of this chapter.

**Leaves that left their tree.** That fine noise first took a leaf up to 54 mm away from its twig, in the strongest gust. Nobody saw it. It came out when somebody asked for a test: what touches at rest has to touch in a gust. For grass and wood it does, because one function bends all of it. Leaves had one of their own. Now they go no further than their stalk is long, at most 21 mm.

**A lime for four milliseconds.** In a film every frame counts, not the median. After the trees of boxes had become quicker to refit, the longest frame of the walk took 11 milliseconds instead of 8, twice at the very same frame. The pass that refits had needed 3.7 instead of 0.3: a lime of 1.3 million triangles was built anew, as a whole, in one frame. So why had that never happened before? Because of a fault. The oldest
tree was to be built first. But the oldest was always one whose turn it was not, so it was chosen, left out, and chosen again in the next frame. Nothing in the meadow had ever been built a second time, and nobody had missed it. That was the better idea, only not on purpose. Now it is a rule, in a function that can be asked without a graphics card.

**The wind that would not die down.** While the clock is held nothing changes, so after a few frames the pass stops working. Then somebody switched off the wind, and the meadow stood there, bent, for ever.

## Try it yourself

**1. Why the tips come down.** A stalk of 60 cm leans so that "up" becomes (0.5, 1): half a metre to the side for each metre of height. How long would it be if that were all? The shader then gives the column its old length back. Where is the tip now, to the side and in height?

**2. The price of a breeze.** Measure this view with `wind=0` and with `wind=1`. More passes will be in the list. How much of the difference are those, and do the paths get slower because the grass moves? The [land](../07-large-worlds/04-open-land.md) has to be made first, which takes half a minute:

    make_land fresh assets/made/land
    vkplay --model assets/made/land/land.gltf --camera -1.6,6.79,40,-9,1 --size 1920x1080 --frames 120 \
        --set time_of_day=15.5 --set day_of_year=170 --set day_speed=0 \
        --set renderer=2 --set upscaler=3 --set quality=3 --set wind=0 --benchmark x.json

### Answers

**1.** 67 cm, 12 % too long. Made as long as before, the column is (0.45, 0.89), so the tip is 27 cm to the side and 54 cm high: 6 cm lower than in calm air. Leave that out, and a meadow in the wind grows with every gust.

**2.** On an RTX 3080 the frame goes from 5.6 to 6.3 ms. Two lines account for 0.64 of that: `wind`, which bends the meshes and writes the matrices, 0.34, and `bent structures`, which refits the boxes, 0.30. The paths stay at 1.9 ms. A ray does not care whether a blade has moved, as long as its box fits.

## Further reading

- G. I. Taylor, "The Spectrum of Turbulence", 1938: why a pattern that is carried past is enough
- Ralf Habel, *Real-Time Rendering and Animation of Vegetation*, 2009, chapter 4: how branches move, and why slow noise is strong and quick noise weak
- NVIDIA, [vk_forest_ray_tracing](https://github.com/nvpro-samples/vk_forest_ray_tracing): a forest in which boughs are moved by matrices
