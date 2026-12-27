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

**Two layers.** In the [open land](../07-large-worlds/04-open-land.md) of the next part 17,000 squares of grass and corn [stand around whoever walks](../07-large-worlds/12-what-grows-follows-whoever-walks.md), those close by one metre wide and of some 17,000 triangles each. Nobody can bend all that blade by blade. So:

1. **Each square leans as a whole,** and each tree does, by its matrix. That is where the gust is, and in the grass also what is smaller than a gust: each square trembles for itself. A matrix costs next to nothing.
2. **A few trees are bent as well,** vertex by vertex, once for all the places where they stand: boughs swing, leaves turn. It is the same swinging in each of them, and nobody notices, because the lean is not.

**No memory.** How a plant stands follows from the clock alone. So one can also ask how it stood a frame ago, and gets the [motion vectors](../05-real-time/01-motion-and-history.md) for nothing. No springs, nothing that could blow up, and a moment looks the same however one gets there.

## The details

**Leaning is a shear.** The second column of a matrix says where "up" goes. Tilt this column alone, and the feet stay where they are while the tips go to the side. Then it is made as long as before: a stalk that goes to the side comes down.

{{code: src/base/shaders/sway.slang#lean}}

**The gust.** Smooth noise makes hills of wind: it swells up and dies down evenly. Real gusts have a front: they come within a second and take four to go. So the pattern is a row of fronts, about 42 metres from one to the next, which noise shifts back and forth and bends. Another noise decides how strong each is. All of it is carried along at 6.5 metres a second, so one
arrives every five to seven seconds. On top come waves of three metres within the gust. They run at only six tenths of its speed, as in a field of corn, where the wave lags behind the wind that makes it. A square that is larger than such a wave takes the mean, which is none.

{{code: src/base/shaders/gust.slang#gust}}

**Trembling.** Between two gusts a meadow does not stand still. Each square of a metre has a slow noise and a quick one of its own, which lean it a few centimetres more, to any side. All blades within a square go together. One would think that this is seen. It is not: neighbours have different noise, blades of one square stand among those of the next, and what one looks at is the lean, which is new
everywhere and in every frame.

{{code: src/base/shaders/gust.slang#tremble}}

**No skeleton.** Usually a tree in the wind has bones, and somebody says for each leaf on which bough it hangs. We bend space instead. Noise tells for each point how far it is taken: nothing at the foot, more with each metre of height, most far away from the trunk. Whatever touches goes the same way, so no twig comes off its bough, although nobody knows that there are boughs.

{{code: src/base/shaders/bend.slang#bend-field}}

**Leaves turn.** What one sees of a tree in the wind is not that its leaves move but that they turn: now the upper side catches the sun, now it does not, and the whole crown glitters. A noise that shifts each corner a little does not do that. A leaf is stiff and hangs on a thin stalk, so it turns as a whole about the end of that stalk: to and fro about its own length, two to five times a second, and up and down
half as fast, in a gust by 60 degrees and more from one side to the other. For that a corner has to know its leaf. The generator writes each leaf in the same order, first the end of the stalk, then the tip, then the rest, and leaves stand one behind the other. So a corner needs one small number, *I am the fifth*, and finds both by counting back. This number stands where a tangent would be: only pictures of relief
need tangents, and leaves have none.

{{code: src/base/shaders/bend.slang#leaf-turns}}

The end of the stalk itself goes exactly where the twig goes that ends there, because it is the same point and the same function. So the leaf may turn as far as it likes and never comes off.

**Heavy things come later.** Grass goes with the gust. A bough weighs as much as a man, a trunk several tons, and each is a spring: pushed now, it is out farthest half a swing later, comes back, and goes a little too far. An animator would keep the speed of every tree and add to it in each frame. We wanted no memory. But what a spring does under *any* push is the sum of what it does under many short ones, each fading as it gets
older. So we ask the gust for the last ten seconds, sixteen times, and add them up with the right weights. A trunk swings once in four seconds, a bough almost once in one. When a gust arrives the grass lies down, the leaves begin to turn, half a second later the boughs go, and after one and a half the whole tree leans, further than it will stay.

{{code: src/base/shaders/gust.slang#swing}}

**Washing stands on its head.** What hangs on a line has its feet above. Turn the matrix over, so that "up" points down, and the same shear holds the upper edge and takes the lower one along. One sign has to go for that: the wind pushes by how long a thing is along that axis, whichever way it points. A sheet is a pendulum of 1.3 metres which the air soon stops. It comes after the grass and before the trees.

**Which way does it face now?** A surface that is bent turns its normal. If space is bent by a function, that is easy to find out: take two small steps along the surface, look where they are taken, and see what plane they span.

**How far has a point come?** Its object has leant, and its mesh has been bent as well. The way of the point is the sum of the two. But the bending is measured inside the mesh, and the object may stand turned and leaning. So that part has to be turned as the object stood *in the last frame*: that is where the old point was. {{file: src/base/shaders/way_within.slang}}

**How often?** To lean 23,000 things takes 0.03 milliseconds. To bend a lime of 1.3 million triangles and to refit the boxes around them takes 0.4. So a mesh is bent as often as somebody can notice, and what counts is the nearest of the places where it stands. Within 30 metres that is every second frame. Further off a bough goes a quarter of a pixel meanwhile, so
every fourth frame is enough, and from 60 metres on every eighth. Between 100 and 140 metres the wind in a crown dies down until the tree only leans, and then it costs nothing at all. No step in that is seen: whenever a mesh is bent it goes to where it should be at this moment, and the wind dies down over forty metres of walking.

{{code: src/base/sway.h#wind-pace}}

If all trees took the same frame, that one would be long. So each gets a frame of its own among eight, the largest first, always where there is least to do. {{code: src/base/sway.cpp#how-often}}

A mesh that rests in this frame has not moved, and its motion vectors must say so. But the ways it came when it was last bent still stand in their buffer. So whoever reads them asks first whether it was bent in this frame.

**Everything on the card.** The processor would have to work out and send 23,000 matrices in each frame. It sends one block of 72 bytes instead: strength, direction, clock. A compute pass writes the matrices straight into the list of which the [top level](../03-first-rays/01-acceleration-structures.md) is built.

{{code: src/base/sway.cpp#sway-record}}

**There is another wind.** In streets rain, steam and sparks go with a [gust](../05b-air-fire-water-glass/07-fire-and-sparks.md) of their own: three sines that come again every 24 seconds, since the umbrellas of the lane swing to them in a recorded movement, and such a movement has to repeat. Flags in a street [ask for that
one](../07-large-worlds/09-small-things.md), so that they agree with the steam. But where a town stands in open land they follow the land's wind and the steam does not: before a steaming drain one could see the two disagree. One wind for both would need three things. Steam and rain ask the processor, which knows this field
already; sparks ask on the card, which knows it as well. The umbrellas would have to give up their recorded movement and lean like everything else. And the field would have to know houses, for behind them it is calm.

**Before the card may do that** the processor follows every number once, when the scene is loaded: that a job writes only into vertices that are its own, and a place only into the matrix of an object that sways. A wrong number there would write somewhere into the memory of the card.

{{code: src/base/sway.cpp#sway-problem}}

**What would make near trees cheaper.** Refitting goes through all boxes of a tree, from the triangles up to its root. NVIDIA's cards can also build a structure of small pieces, clusters of some 64 triangles, and there is a sample in which such pieces are made from templates: which triangle lies beside which is worked out once, and in each frame only the corners are filled in.
On an RTX 6000 Ada its authors measure 0.80 ms for 8.4 million animated triangles, 2.78 ms with refits, and rays that are 5 % slower. Nobody has measured it here. It would help where a lime stands close by, and only there. The interface is NVIDIA's own so far, and with the rule above a lime costs its full price only within thirty metres. So it has to wait.

## In our code

A file says what sways and how far, `"extras": {"sways": 0.85}` at an object, and what is bent, `"extras": {"windy": 2}` at a mesh, 2 for a tree, 3 for a conifer, whose needles do not turn; 1 is grass, which is bent only with `--set blades_bend=1`. The wind blows with `--set wind=1`, like the gusts of [Fire and sparks](../05b-air-fire-water-glass/07-fire-and-sparks.md) in the lane; `breeze` is how hard it blows over land. `--set bend_unseen=1` bends all trees as if they stood close by, for comparing.

| What | Where |
|---|---|
| The wind | {{code: src/base/shaders/gust.slang#gust}} |
| Leaning | {{code: src/base/shaders/sway.slang#lean}} |
| Bending | {{code: src/base/shaders/bend.slang#bend}} |
| Which corner of its leaf a vertex is | {{code: src/base/sway.cpp#leaf-corners}} |

## Checking it

`sway` runs both shaders on the processor and asks for what must be true of anything that stands in the wind: feet stay, neighbours lean alike, nothing is torn, a stalk keeps its length, a gust that is here now was 6.5 metres upwind a second ago, and each point has come exactly from where it was in the last frame. Of leaves it asks that none leaves its stalk, not even by a rounding error, that none changes its shape, that most turn by more than 30 degrees in a gust and by less than 15 in a calm, and that neighbours do not turn alike; of trees, that they follow the gust. `wind_gpu_*` asks the whole renderer: rays find
what is drawn; the same moment is the same picture; after the wind everything stands as before it.

| N | Mistake | Noticed by |
|---|---|---|
| 530 | nothing ever leant differently, say the motion vectors | `sway` |
| 531 | each plant has a clock of its own | `sway` |
| 532 | feet slide | `sway` |
| 533 | rays see how things leant a frame ago | `sway`, `wind_gpu_rays_533` |
| 534 | normals stay as they were | `sway` |
| 535 | how far bent vertices have come is forgotten | `sway` |
| 700 | leaves turn about their tips | `sway` |
| 701 | all leaves turn alike | `sway` |
| 702 | trees do not wait: they lean with the gust | `sway` |
| 703 | leaves turn, but the light does not know | `sway` |
| 861 | washing swings about its lower edge, against the wind | `sway` |
| 940 | all squares tremble alike | `sway` |
| 941 | how far a square has come by trembling is not told | `sway` |

**What it costs**, RTX 3080, 960×540 pixels enlarged to 2560×1440, on the track, the mean of 400 frames:

| | all bent, in two turns | grass leans, trees by distance |
|---|---|---|
| leaning and bending | 0.25 ms | 0.09 |
| refitting the boxes around what was bent | 0.31 | 0.10 |
| paths | 1.88 | 1.72 |

The last line was a surprise. Boxes that are refitted for ever are never as good as those that were built once and [with care](04-skins.md), and nearly every ray goes through the grass. Now that grass rests it gets those, and a place in the [table of triangles](../07-large-worlds/05-lighter-triangles.md) as well.

Leaves that turn cost no more than the noise that shifted them before, since the normal of a leaf turns with it and need not be found by two more steps. And the trees of boxes around what still bends are [built quickly and not carefully](04-skins.md), which had been found for people: refitting takes a third of the time then.

**Never built again.** Somebody who walks gets a new tree every two seconds, because their pose gets further and further from the one the tree was made for. A plant always comes back to where it was. So the trees of what the wind bends are built once and then only refitted; after 1500 frames the paths are as quick as at the beginning. {{code: src/base/accel_plan.cpp#bend-work}}

## What went wrong

**Nothing was bent, and all tests passed.** The files say `windy` at a mesh. The library that reads glTF hands over the "extras" of everything, only not those of meshes: of these it says where they *stand*. So the loader never saw the word. The unit test had set it by hand. In the picture everything still moved, since leaning worked. It came out because a line was missing in the
log: *6 structures bend*. Now the test reads it from a file.

**Then the first bent leaf crashed.** Not on the card, thanks to the rule to try new layouts of data on the processor first. Pipelines for bent things were only made in scenes with skins.

**A film without a gust.** The first film showed twelve seconds of a meadow in which nearly nothing happened. Everything was right; a gust had just passed, and the next one came after 22 seconds. Noise does that: its hills are nowhere near each other when one waits for them. Smaller noise brought one weak gust in fifteen seconds. Then came the fronts. How did we see that nothing happened? By a slice through time: take
one row of pixels of each frame and put them below each other. What stands still makes upright lines. A gust is a bright band that crosses them on a slant; that is the figure at the beginning of this chapter.

**Leaves that left their tree, and leaves that hardly moved.** At first leaves had no stalks. A fine noise shifted them, and in the strongest gust it took a leaf up to 54 mm away from its twig. Nobody saw it. It came out when somebody asked for a test: what touches at rest has to touch in a gust. So the noise was made smaller, 21 mm at most, and the test was content. Then somebody looked who had not built it, and wrote: *in half a
second no leaf turns, while the meadow below is blown about*. Both were right. A leaf that is only shifted can either tear off or stand still. The way out was not a better number but a stalk.

**Four thousand million words too far.** A corner finds the first corner of its leaf by going back: `from - 5 * corner`. In the shader `corner` has no sign, so minus five became 4,294,967,291, and the corner was looked for seventeen gigabytes behind the table. On the card that would have been a read from anywhere. It crashed on the processor, where the same shader runs as a unit test, a minute after it was written. Now it counts from the
beginning of the table.

**A lime for four milliseconds.** In a film every frame counts, not the median. After the trees of boxes had become quicker to refit, the longest frame of the walk took 11 milliseconds instead of 8, twice at the very same frame. The pass that refits had needed 3.7 instead of 0.3: a lime of 1.3 million triangles was built anew, as a whole, in one frame. So why had that never happened before? Because of a fault. The oldest
tree was to be built first. But the oldest was always one whose turn it was not, so it was chosen, left out, and chosen again in the next frame. Nothing in the meadow had ever been built a second time, and nobody had missed it. That was the better idea, only not on purpose. Now it is a rule, in a function that can be asked without a graphics card.

The [top level](../03-first-rays/01-acceleration-structures.md), the tree above all objects, did the same a day later. It was refitted in 0.2 ms and built anew after 120 frames, which took one millisecond for 210,000 objects, and that was where the longest frame of the walk came from. Where nothing walks about it is no longer built anew either. {{code: src/base/accel_plan.cpp#may-refit}}

**Blades that trembled thirty times a second.** For a day every blade of grass was bent. It took 2.4 ms for three million triangles, too much, so half of the meshes were bent in one frame and half in the next. Nobody would see that, we wrote. But in a slice through time each blade was a zigzag, thirty teeth a second. The other way was filmed only in order to know what
the bending was worth: squares that tremble as a whole, sixty times a second, by the matrix that they had anyway. We looked for the squares, kneeling in the meadow in a gust, and in the corn with its rows, and did not find them. The simple way was cheaper *and* moved more evenly. It had been left out because everybody bends grass.

**The wind that would not die down.** While the clock is held nothing changes, so after a few frames the pass stops working. Then somebody switched off the wind, and the meadow stood there, bent, for ever.

## Try it yourself

**1. Why the tips come down.** A stalk of 60 cm leans so that "up" becomes (0.5, 1): half a metre to the side for each metre of height. How long would it be if that were all? The shader then gives the column its old length back. Where is the tip now, to the side and in height?

**2. The price of a breeze.** Measure this view with `wind=0` and with `wind=1`. More passes will be in the list. How much of the difference are those, and do the paths get slower because things move? The [land](../07-large-worlds/04-open-land.md) has to be made first, which takes half a minute:

    make_land fresh assets/made/land
    vkplay --model assets/made/land/land.gltf --camera -1.6,6.79,40,-9,1 --size 1920x1080 --frames 120 \
        --set time_of_day=15.5 --set day_of_year=170 --set day_speed=0 \
        --set renderer=2 --set upscaler=3 --set quality=3 --set wind=0 --benchmark x.json

### Answers

**1.** 67 cm, 12 % too long. Made as long as before, the column is (0.45, 0.89), so the tip is 27 cm to the side and 54 cm high: 6 cm lower than in calm air. Leave that out, and a meadow in the wind grows with every gust.

**2.** On an RTX 3080 the frame goes from 5.6 to 5.9 ms, in the mean. `wind`, which writes the matrices and bends the trees, takes 0.09 of that, `bent structures`, which refits the boxes, another 0.09. The paths take 0.08 longer: boxes that are refitted are a little too large. But look at `each_ms` in the file, and not at the medians: from here the lime is bent in every fourth frame, which then takes 0.45 ms for both, and
the three frames between them take 0.03 to 0.10.

## Further reading

- G. I. Taylor, "The Spectrum of Turbulence", 1938: why a pattern that is carried past is enough
- Ralf Habel, *Real-Time Rendering and Animation of Vegetation*, 2009, chapter 4: how branches move, and why slow noise is strong and quick noise weak
- NVIDIA, [vk_animated_clusters](https://github.com/nvpro-samples/vk_animated_clusters): a structure of small pieces, filled in anew in every frame
- NVIDIA, [vk_forest_ray_tracing](https://github.com/nvpro-samples/vk_forest_ray_tracing): a forest in which boughs are moved by matrices
