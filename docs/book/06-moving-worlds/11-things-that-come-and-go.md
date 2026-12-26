# Things that come and go

## Why

Until now everything in a scene was known when it was loaded. Things could move, sway and walk about, but nobody new ever came through the door, and nothing was ever gone.

A game does little else. A bottle is thrown and lies there in splinters, a car arrives, a chest is empty. Grass grows around whoever walks through the meadow, because nobody can afford to have it everywhere. And a world too large for memory comes and goes in pieces. All of that is one and the same task: something new gets a row in every table, and something old gives its row back, while the picture goes on.

{{figure: figures/06-things.png}}

    vkplay --model assets/models/night_alley/night_alley_moving.gltf --camera 0.15,1.62,4,0,-12 --frames 120 --set renderer=2 --set upscaler=3 --set quality=1 \
        --set time_of_day=14 --set wind=1 --set exposure=1 --things tests/things/come_and_go.txt --screenshot things.png

## The idea

Rays find a thing by its number, and with that number they look into half a dozen tables: where it stands, which triangles it has, how old it looks, how far it has come since the last frame. If numbers moved up whenever something leaves, all of these tables would have to be made anew, and every pass that has noted down a number would be wrong.

So nobody moves up. **Places are reserved when the scene is loaded**, so many for things that rest, so many for what sways, so many for what moves. An empty place has a row in every table like everybody else. Only its entry in the [top level](../03-first-rays/01-acceleration-structures.md) names no structure, and then no ray ever finds it. Vulkan allows that.

And **changes are collected**. A top level is built from all objects of the scene. Whether one of them is new or a hundred makes no difference, but whether it is built or only refitted does. So whoever wants something says so at any time, and ten times a second at most it happens for all of them together.

## The details

**The price.** RTX 3080, 1920x1080, `quality=3`, a frame in which something changes compared with one in which nothing does:

| | one thing | a hundred | 10,000 |
|---|---|---|---|
| lane, 900 objects | +0.1 ms | +0.1 | +0.7 |
| town, 26,000 | +0.3 ms | +0.3 | +0.7 |
| the town in the open land, 310,000 | +0.9 ms | +0.9 | +1.4 |

It is paid in two frames that follow each other, for each frame in flight has a top level of its own. A game that cannot wait says `now`. Then it is this frame, whatever it costs.

**When is a place free again?** Not at once. The frame before may still be sending rays through the old rows, and the other top level only learns of the change in the next frame. So a place that was emptied rests for three frames. After that nobody can know its old tenant.

**An old handle finds nobody.** Who puts something there gets a handle: the number of the place and how often it has been given out. Somebody who removes a thing twice, or asks for one that has long been replaced by another, holds a handle with an old count. Without it he would remove a stranger.

**Motion vectors.** Something that appears has come from nowhere. If a place kept its old position, the new thing would seem to have flown there from where the last one stood, and the [upscaler](../05-real-time/01-motion-and-history.md) would look for its past in the wrong corner of the picture. So the way of whatever comes is 0 in its first frame.

**What sways** leans [by its matrix](10-wind-over-land.md), and a shader writes that matrix in every frame. It gets the new place in its own table, and the same frame lets it lean.

**Patterns.** All rows of a thing but its place follow from its mesh. When the scene is loaded, each mesh that may come stands on one of the reserved places. There its rows are made and checked like those of all others, and are kept as a pattern. Whoever comes later is a copy with another matrix. So nothing ever reaches the card that has not been checked.

**What does not work yet.** Panes and glass bodies are refused. What glows may come, but no list of lamps knows it, so its light is found by chance: right on average, and noisy. And the rain does not notice a new roof.

## In our code

Who gets which place:

{{code: src/base/comings_plan.h#places}}

Collecting:

{{code: src/base/comings_plan.h#collecting}}

One place becomes something else, in every table that has a row for it:

{{code: src/base/comings.cpp#put}}

Once in a frame:

{{code: src/base/comings.cpp#comings-record}}

And the entries of the top level:

{{code: src/base/accel.cpp#accel-put}}

{{file: src/scenes/model/things_script.h}} is the stand-in for a game: a text file that says what comes and goes when.

## Checking it

**Without a card** (test `comings`): places are taken and left by chance over 20,000 frames and held against a plain list. None may be given out twice, none before its rest is over, and if one is refused, there must really be none. Changes are handed in by chance as well: never more often than allowed, unless somebody insists, and nobody waits longer than that. The test `things` feeds the script with nonsense.

**With one** (tests `things_gpu_*`): two scripts end with the same things in the same places. In one of them they have stood there since the first frame. In the other five drums stand in the way first, a cloth hangs there and is taken away, a rope wanders. The last pictures must agree **to the last bit**, drawn triangle by triangle, by rays, with path-traced light and by the reference, although nearly every number is another one.

## What went wrong

**The rest that began too early.** At first a place began to rest when somebody removed the thing. But a change may wait for a tenth of a second until it is made for all, and until then the old rows are in use. A place given out again in the meantime would have had two tenants. It was found before it ever ran, by asking for each number who could still know it. Since then leaving and being emptied are two steps, and the test knows both.

**A refusal that left traces.** If the second of several runs is refused, nothing may have been changed. The first run had already added its moving nodes to the animation. They would have done no harm, but a function that says no and does half of it is a trap for whoever calls it next.

**Partitions.** NVIDIA offers a [top level in partitions](https://docs.vulkan.org/features/latest/features/proposals/VK_NV_partitioned_acceleration_structure.html), of which only those parts are built anew in which something has changed. That sounds made for this. We measured it: in the open land it takes 7.2 ms instead of 6.3 in every frame, since the wind moves something in nearly every part all the time, and rays are 2 to 8 % slower. It stays out.

## Try it yourself

**1. How often?** In the town in the open land the pass that builds costs 0.9 ms more than a refit. What does the mean frame pay if something changes ten times a second at 60 frames a second? And in every frame?

**2. Who is there?** A run has three places. A, B and C come, B goes in frame 100, and the change is made in frame 104. D wants to come in frame 105. Which place does it get, and what if it asks again in frame 107?

**3. Write a script.** Let a drum fall from the balcony: it needs a run that `moves`, and lines that say where it is at which time. How do you make it look as if it were falling and not sinking?

### Answers

**1.** Ten changes make twenty dear frames of sixty, a third: 0.3 ms on average. In every frame it is the full 0.9 ms.

**2.** None in frame 105: two places are taken, and that of B rests until 104 + 3. In frame 107 it gets the place of B, with a new count, so that the handle of B still finds nobody.

**3.** Between two lines a thing moves evenly. So put many lines close together, with heights that fall as 4.9 · t²: 0.05 m after a tenth of a second, 0.2 after two, 0.44 after three.

## Further reading

- The chapter [A town out of one street](../07-large-worlds/01-a-town-out-of-one-street.md): what the number of objects costs
- Khronos, [Vulkan specification, top-level acceleration structures](https://docs.vulkan.org/spec/latest/chapters/accelstructures.html): inactive instances, and what an update may not change
