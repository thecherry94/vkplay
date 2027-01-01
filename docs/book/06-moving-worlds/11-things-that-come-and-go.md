# Things that come and go

## Why

Until now everything in a scene was known when it was loaded. Things could move, sway and walk about, but nobody new ever came through the door, and nothing was ever gone.

A game does little else. A bottle is thrown and lies there in splinters, a car arrives, a chest is empty. Grass grows around whoever walks through the meadow, because nobody can afford to have it everywhere. And a world too large for memory comes and goes in pieces. All of that is one and the same task: something new gets a row in every table, and something old gives its row back, while the picture goes on.

{{figure: figures/06-things.png}}

    vkplay --model assets/models/night_alley/night_alley_moving.gltf --camera 0.15,1.62,4,0,-12 --frames 120 --set renderer=2 --set upscaler=3 --set quality=1 \
        --set time_of_day=14 --set wind=1 --set auto_exposure=1 --set local_tone=0.5 --things tests/things/come_and_go.txt --screenshot things.png

## The idea

Rays find a thing by its number, and with that number they look into half a dozen tables: where it stands, which triangles it has, how old it looks, how far it has come since the last frame. If numbers moved up whenever something leaves, all of these tables would have to be made anew, and every pass that has noted down a number would be wrong.

So nobody moves up. **Places are reserved when the scene is loaded**, so many for things that rest, so many for what sways, so many for what moves. An empty place has a row in every table like everybody else.

And an empty place is **parked**. In the [top level](../03-first-rays/01-acceleration-structures.md) it has a structure and a place in the world like all others, but its mask is 0: every ray asks for certain kinds of things, and this one is of no kind, so no ray ever finds it. That matters, because a top level can be built or refitted. A refit moves the boxes of the tree and costs a third of a build. It may change everything about an entry, its place, its mask, even its structure. Only one thing it may not do: bring in somebody who was not in the tree. Whoever is parked is in it.

**Changes are collected** as well. Each of them has to reach the card, and two lists. So whoever wants something says so at any time, and ten times a second at most it happens for all of them together, with one copy and one barrier.

## The details

**The price of a few.** The town in the open land, with 310,000 objects. RTX 3080, 1920x1080, `quality=3`; ten times a second a drum, or a hundred of them, comes to the same spot or goes again. The 99th percentile, which is the time that only one frame in a hundred exceeds:

| | nothing | one thing | a hundred |
|---|---|---|---|
| a new top level at each change | 7.00 ms | 7.73 | 7.98 |
| parked, and refitted | | 7.04 ms | 7.17 |

A parked place is not quite free, since a refit visits it: 10,000 of them cost about 0.05 ms in every frame.

**Only what has changed.** The rows of everything that can move were sent to the card in every frame, 128 bytes for each place. That is nothing in a street. The game in space reserves about 14,000 such places, for ships, shots, freighters and wreckage, and most of them are empty most of the time. The copy alone took longer than all the light. Now the program remembers what the card has, compares in blocks of 64 rows, and sends the blocks that differ (`changed_runs`). On an RTX 3080 at 2560x1440 the pass went from 0.58 to 0.13 ms, and the frame from 4.89 to 4.46. Once in 256 frames all of it is sent, should a frame have been lost on the way.

{{code: src/base/moving.cpp#moving-upload}}

**Strangers.** A top level is a tree of boxes. When it is built, things that stand close to each other become neighbours in it. A refit only moves the boxes: neighbours stay neighbours, wherever they go. If eight places in a row are given to things at eight far corners, one box has to span all of them, and every ray that passes through it has to look inside.

A few such strangers do no harm. Many do. 14,000 plants stand within 40 m around somebody who walks; in front new ones come, behind him old ones go. Same scene and card, 2560x1440, median of the frame:

| | walking | driving, 14 m/s |
|---|---|---|
| without plants | 10.15 ms | 11.00 |
| a new top level at each change | 10.95 | 11.63 |
| only refitted, built after 120 refits | 14.29 | 36.86 |

Right after a build the paths took 3.4 ms, 100 frames later 5.2, and 100 later 6.5. Where the places had been parked made no difference worth mentioning. So we count them: whatever appears more than two metres from where its place was is a stranger, and with more than 32 of them the tree is built anew. Whoever flickers, or comes back to the same spot, is none. With this rule the walk costs what it cost with a build at each change, and single things come for nothing.

A game that cannot wait says `now`. Then it is this frame.

**When is a place free again?** Not at once. The frame before may still be sending rays through the old rows, and the other top level only learns of the change in the next frame. So a place that was emptied rests for three frames. After that nobody can know its old tenant.

**An old handle finds nobody.** Who puts something there gets a handle: the number of the place and how often it has been given out. Somebody who removes a thing twice, or asks for one that has long been replaced by another, holds a handle with an old count. Without it he would remove a stranger.

**Whose structure?** A parked place must not keep the structure of the thing that has left. Its mesh may be thrown away, and then a refit would read memory that belongs to somebody else. So it gets one of the scene's own.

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

**Against the file** (tests `things_gpu_file_*`): both of these scripts take the same way into the tables. A mistake that everybody makes who comes would be in both pictures, and they would agree. So a small program writes a glTF file that has the same things as ordinary objects, and that picture has to have the same bits as well.

**Does a ghost stay?** [Ray Reconstruction](../05-real-time/07-ray-reconstruction.md) builds each picture from those before it, and nobody tells it that a thing has gone. We filmed the lane three times: with a drum, without it, and with one that vanishes. Each picture of the third film is then a mixture of the first two, and its share of the drum can be worked out:

| pictures after it is gone | 1 | 2 | 6 | 12 |
|---|---|---|---|---|
| by day | 8 % | 4 % | 3 % | 3 % |
| by night | 26 % | 20 % | 9 % | 6 % |
| by night, carried away instead | 23 % | 17 % | 10 % | 6 % |

One does not see a drum in it. By day a breath of its rim is left in the first picture. By night it is the lamps in the puddle behind it, which take some pictures to come back, and they take as long if the drum is carried away before one's eyes. So nothing is done about it. Something that appears is there at once, with 97 % or more in its first picture. (1280x720, `quality=3`, camera at rest.)

## What went wrong

**Two witnesses who had talked to each other.** The first tests compared a scene in which things came late with one in which they came in the first frame. All of them passed, and yet there was a mistake in it. [Round things from few triangles](../03-first-rays/05-round-things-from-few-triangles.md) get a mark, and whether they need it depends on their size. The pattern was made at size 1, so a drum of 40 % carried the mark of a large one. Both scripts did it equally wrong. It was found by reading the code once more. Even against the file the lane looked the same, since no sun falls on that drum. Only a pillar 15 mm thick in the sun of our test scene showed it: with the mistake its picture differs from that of the file, without it every bit agrees.

**Runs with the wrong names.** Whoever reserves runs gets them back by number, in the order of the wishes. That is what the comment said. The code numbered them in the order of the table, where what rests stands before what sways. Our own scripts named them in just that order and noticed nothing; the first one who used it from outside did, at once. Now the scripts begin with what moves.

**The rest that began too early.** At first a place began to rest when somebody removed the thing. But a change may wait for a tenth of a second until it is made for all, and until then the old rows are in use. A place given out again in the meantime would have had two tenants. It was found before it ever ran, by asking for each number who could still know it. Since then leaving and being emptied are two steps, and the test knows both.

**A refusal that left traces.** If the second of several runs is refused, nothing may have been changed. The first run had already added its moving nodes to the animation. They would have done no harm, but a function that says no and does half of it is a trap for whoever calls it next.

**The drum that proved too much.** Parking was measured with drums that came and went at one spot, and it looked like a gift. Then somebody asked where the empty places are parked, and whether a box that reaches from there to the new spot would not harm the rays. The disc of plants was made to answer that. It made the frame a third longer, and while driving three times as long. A measurement shows only what is in it.

**Not built: a tree beside the picture.** The card has a second queue, which can work while the first one draws. Could it build the tree, so that no frame has to? It can. Whatever the wind bends in every frame got a box of fixed shape to stand in for it, since the second queue may read nothing that the first one is writing. Every picture had the right bits, and the frames that used to build were quick. But a tree made elsewhere is some frames old when it is finished, and strangers come in every one of them. The rays paid for that what the builds had cost: of the 1.8 ms that the slowest frames took longer with the plants, 1.4 were left. We had said beforehand that half of it would have to go, and so it was not built.

**A new tree for one drum.** At first an empty place had no structure at all. That is what the specification calls inactive, and it costs nothing. But an inactive entry cannot be brought back by a refit, so each change made the whole top level anew: 0.9 ms more in the open land, for a single drum. We looked for ways to build faster, or beside the picture. For single things the answer was to read once more what a refit may change, and to let nobody ever leave the tree.

**Partitions.** NVIDIA offers a [top level in partitions](https://docs.vulkan.org/features/latest/features/proposals/VK_NV_partitioned_acceleration_structure.html), of which only those parts are built anew in which something has changed. That sounds made for this. We measured it: in the open land it takes 7.2 ms instead of 6.3 in every frame, since the wind moves something in nearly every part all the time, and rays are 2 to 8 % slower. It stays out.

## Try it yourself

**1. The wrong number.** Before places were parked, a change cost 0.9 ms more in each of two frames. What did the mean frame pay if something changed once a second, at 60 frames a second? What does somebody see of it on a screen that shows a picture every 5.9 ms, if the others take 5.5 ms?

**2. Who is there?** A run has three places. A, B and C come, B goes in frame 100, and the change is made in frame 104. D wants to come in frame 105. Which place does it get, and what if it asks again in frame 107?

**3. Write a script.** Let a drum fall from the balcony: it needs a run that `moves`, and lines that say where it is at which time. How do you make it look as if it were falling and not sinking?

### Answers

**1.** Two dear frames of sixty: 0.03 ms on average, and nobody would have built anything against that. But both take 6.4 ms, longer than the screen waits. So the picture stumbles once a second. That is why such things are told as the 99th percentile and not as a mean.

**2.** None in frame 105: two places are taken, and that of B rests until 104 + 3. In frame 107 it gets the place of B, with a new count, so that the handle of B still finds nobody.

**3.** Between two lines a thing moves evenly. So put many lines close together, with heights that fall as 4.9 · t²: 0.05 m after a tenth of a second, 0.2 after two, 0.44 after three.

## Further reading

- The chapter [A town out of one street](../07-large-worlds/01-a-town-out-of-one-street.md): what the number of objects costs
- Khronos, [Vulkan specification, top-level acceleration structures](https://docs.vulkan.org/spec/latest/chapters/accelstructures.html): inactive instances, and what an update may change; Microsoft, [DirectX Raytracing specification](https://microsoft.github.io/DirectX-Specs/d3d/Raytracing.html), which says the same in more words
