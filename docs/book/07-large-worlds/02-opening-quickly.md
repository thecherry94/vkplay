# Opening quickly

## Why

Somebody clicks and waits. All that the other chapters do begins only after that. And the program is opened far more often than any single trick in it is
looked at: after each change, by each test, by whoever wants to see for a moment how the lane looks today.

What did they wait for? For the [lane](../05b-air-fire-water-glass/01-a-street-at-night.md) with somebody walking through it, on a PC with six cores and an RTX 3080, in seconds until the first picture:

| | one lane | 64 lanes |
|---|---|---|
| the first start ever | 27.3 | |
| the first after a change of the shaders | 15.3 | |
| every other | 1.4 | 7.0 |

During all of that the window showed nothing. Nobody had decided it. Each chapter had added a tenth of a second, and nobody had added them up.

## The idea

There are four ways to wait less, and it pays to ask for them in this order:

1. **Do not do it.** Is the result needed at all, or needed now?
2. **Do it once.** Is it the same as something that is there already?
3. **Do it beside something else.** Does it need what the others are making?
4. **Do it faster.**

One usually begins with the fourth, because it is the most fun.

And there is a rule for all of them: what comes out must be the same, to the bit. Then nobody has to judge pictures. A small program works out a checksum of the result of every step, for the old way and the new one:

    opening_times assets/models/night_alley/night_alley_walker.gltf --copies 64

## The details

**First the list.** One lane, and [64 of them](01-a-town-out-of-one-street.md), when all is in its cache:

| ms | one lane | 64 lanes |
|---|---|---|
| the file: triangles, tangents, textures from the cache | 221 | 222 |
| [where rain can fall](../05b-air-fire-water-glass/04-rain.md) | 132 | 1766 |
| to the card | 99 | 105 |
| [where water drips](../05b-air-fire-water-glass/09-water-that-runs.md) | 74 | 3320 |
| shaders | 40 | 48 |
| [lamps](../05-real-time/08-choosing-lamps.md) and their regions | 31 | 446 |
| [triangles in one piece](../05-real-time/03-faster-paths.md) | 131 | 139 |
| all others | 7 | 32 |
| **ready** | **740** | **6078** |
| starting Vulkan, NVIDIA's network, the first frame | 690 | 930 |

**What is not needed: a gigabyte of triangles.** The rain asks for every triangle where it stands in the world. For that all of them were written into one long list, 36 bytes each. With 64 lanes these are 29 million triangles, a
gigabyte. The list was made twice, once for the rain and once for the drips, and each time read once and thrown away. Now nobody keeps them. Who wants triangles gets them one by one, object by object, and forgets them. That also opened the door for the cores:
each takes an object, and then the next.

**Several writers, one map.** But now twelve threads put triangles on the same map. Two of them may find the same square at the same moment. A lock for each square would cost more than the work. It takes none, because of what is stored:
the highest height. It does not matter who comes first; the highest stays the highest. The processor can do that in one step that nobody can get into, an **atomic** operation. The walls are marked with single bits, which are only ever switched on, and there it is the same.

**What is not needed: looking so far.** The map tells where an edge is, to within a square. The exact place is found with the triangles around it, of the 5 × 5 squares there. A square has 5 cm in one lane, so that is 25 cm.
Among 64 lanes a square has 30 cm, since the map always has at most 1024 × 1024. So each of 20 000 places got every triangle within one and a half metres, and looked at all of them up to 26 times. But nobody ever looks further than 10 cm outwards and 5 cm back.
Asked in centimetres instead of squares, each place gets the few it needs.

**What is the same.** The lamps of 64 lanes are the lamps of one. How bright each triangle of a lamp is on average comes from its texture, and that does not depend on where the lamp hangs. It is worked out for the first and looked up for the others.
For the rain that does not work, and it had looked so tempting: its squares fall differently on each lane.

**Beside each other.** The rain does not need the lamps. Neither needs the card. And the shaders need nothing of the model at all, but for one question: does something move? So the long line became several short ones:

{{diagram: diagrams/opening-order.svg}}

Only one thread may hand work to the card. It does that all the time, and gathers at the end what the others have made.

**The shaders.** A shader comes to the driver in a language for all cards, and the driver translates it for the one that is there. For our largest that takes 2.6 seconds, for all of them together 15. It keeps the result on the disk, and the
second time all of them take 50 ms. (Vulkan lets a program keep such a collection of its own. There is nothing left for one to save here.) So this is about the first start only, and about every start after a change of ours or of the driver.

They were made one after the other. Nothing in Vulkan asks for that: every thread may make pipelines at the same time (all but the very first, see below). So for a while the function that makes one only notes down what is wanted and says yes. Others do it.

Then only the longest matters. No number of threads makes 2.6 seconds shorter, so it has to begin first. That was the trouble: the shaders for the paths exist in
[many variants](../05-real-time/03-faster-paths.md), with rain and without, with things that move and without, and the right one was made when the first frame asked for it, after all the others. But what the first frame will ask can be
told as soon as the file is read. So it is guessed, and goes to the front of the line. If the guess is wrong, the frame asks as before, and the log says that a picture had to wait.

**The textures.** Nine new textures took 8.8 seconds, all 73 of them 13. They are compressed to a quarter of their size, 4 × 4 texels at a time into a block of 16 bytes, which the card unpacks by itself wherever it reads.
To unpack is easy. To find a good block one has to try many: 138 seconds of work, shared by twelve threads.
To unpack the pictures and make the smaller levels takes only 7 of these 138.

So who needs them compressed? Not who is waiting. In a window the textures are now shown as they are. That looks no worse. It takes 634 MiB on the card instead of 159. Then, while somebody is already walking through the lane, half of the
threads compress them, and only with what the others leave of the processor. The next start finds them in the cache. Pictures for tests, and measurements, wait as before, because they must not depend on whether somebody has been here already.

**A small part of it, faster.** Of these 138 seconds 60 went into normal maps. Each of their two numbers is compressed by itself: two end points and, for each texel, which of eight values between them comes closest. 98 pairs of end points are tried. The library asks
texel by texel. We ask value by value: how far are all sixteen texels from this one? That is the same question the other way round, but a processor can do sixteen small numbers in one step. The blocks are the same to the byte, in a third of the time.

**NVIDIA's library.** After all that, the longest item of a usual start was the one we had not looked at, because it did not stand on our list. [Ray Reconstruction](../05-real-time/07-ray-reconstruction.md) reads its network from the disk, which took nearly half a
second at the very end. Now it runs beside all the others from the beginning. And more than a third of it had answered two questions that we asked out of caution: can this computer do it at all, and does the library want something that we do not know of? Whether it can, one also learns by trying.
So the first question is asked only when it could not, to say why, and the second in tests, where errors are looked for. That took it from 570 to 355 ms, both measured beside the rest.

**And who still waits?** Five seconds are long. So the first thing the window shows is a plain page: the name of the scene, and what it is waiting for at the moment, such as the number of shaders that are left.

## In our code

Triangles that nobody keeps:

{{code: src/base/rain_map.h#triangles}}

Each place on an edge gets its triangles:

{{code: src/base/drips.cpp#find-triangles}}

Pipelines side by side, and what else runs beside the uploads:

{{code: src/base/pipeline_batch.cpp#batch}}

{{code: src/scenes/model/opening.cpp#beside}}

The shaders that the first picture will need, guessed before it is known:

{{code: src/scenes/model/model_scene.cpp#guess}}

Tangents, the longest part of reading a file:

{{code: src/base/gltf_geometry.cpp#complete-all}}

Textures that are finished later:

{{code: src/base/texture_finisher.cpp#finisher}}

{{code: src/base/blocks/bc4.cpp#error}}

The page that says what is going on:

{{code: src/base/app.cpp#page}}

## Checking it

The same table again, on the same quiet computer, the two programs taking turns:

| ms | one lane before | now | 64 lanes before | now | the court before | now |
|---|---|---|---|---|---|---|
| ready | 740 | **320** | 6078 | **876** | 694 | **236** |
| first picture | 1430 | **590** | 7011 | **1106** | 1381 | **526** |

With others at work on all cores both take a fifth to a third longer: 7125 and 1172 ms for the 64 lanes. And the rare starts, one lane, seconds until the first picture:

| | before | now |
|---|---|---|
| the first after a change of the shaders | 15.3 | 4.4 |
| the first ever | 27.3 | 5.5 |

(One or two starts each. While others kept the processor three times overbooked, the medians of two were 47 and 8.2, 59 and 10.7.)

    python tools/measure/opening.py before=<folder> now=<folder> --scene lane lanes court --start second shaders first

**The same as before.** Every step of the processor's part has the same checksum, for one lane, 64 lanes and the court. All 73 textures are the same files. Nine pictures are the same files, too: the lane and the court with
Ray Reconstruction, with our own denoiser, with the reference, 16 and 64 lanes, and Sponza.

**The same every time.** Threads that get in each other's way do it once in a hundred times, and then somewhere else. `opening_is_steady` makes everything for nine lanes four times and compares.

**No loop for each object.** `opening_grows_slowly` asks how many times longer the rain takes among 64 lanes than in one. It was 19 times, and is 5. Ten are allowed. A number of milliseconds would say more about the computer than about the program.

**Squares.** `drips` cuts three roofs into 64 pieces each. They must drip in the same places, to a tenth of a millimetre. With mistake 440 a triangle is only known in the first of its squares, and 1 of 33 places is left.

**The guess.** `opening_guess_*` open six scenes and look into the log whether a picture had to wait. With mistake 442 the rain is forgotten, and one does.

## What went wrong

**Three quarters of the speed, with sixteen at once.** The first version of the encoder that does sixteen texels in one step was slower than the one it was to replace. The compiler had not seen that it could. It was written with `std::min`, which hands numbers over by their
address. In plain words, `a < b ? a : b`, it saw it at once. And six divisions by a number that the compiler does not know take longer than all the rest.

**Switches that did nothing.** Before that, the library's own encoder was compiled with stronger optimisation, and for newer processors. Three trials, all within 5 %, which is as much as two runs differ. One of them changed the textures: it multiplied and added in one step, which rounds once instead of twice.

**Faster to open, slower to draw?** With the new program a frame of the court took 8.20 ms, with the old one 8.11, and every pass was slower by one per cent, NVIDIA's network included, which nobody had
touched. The shaders were the same files. Had it to do with where things lie in memory now? It was the card. The old program had let it rest for 0.9 s longer before the first frame, and a card that
has rested runs faster. The new program with a nap of 0.9 s took 8.12 ms. Who compares two programs has to let the card rest equally long.

**Pulled while it waited.** The page that says what is being waited for follows a window that changes its size. If that happened while the scene was making its images, they had the old size and the page already the new one. Then the main loop compared the window with the
page, found no difference, and nobody told the scene: a picture 672 pixels wide in one of 1120, until the window changed once more. Now the loop compares with what the scene was told last.

**Fog without walls.** Two or three times in some hundred runs the picture of a room was wrong: the air in it was as bright as if no wall threw a shadow. Everything else was right, the shadows on the floor included. Started again, it was right. Twice the wrong picture came out, and twice it was the same file, bit for bit.
That is no noise. It is a second way for the program to be. And the file was the one that our deliberate mistake 134 makes, "nothing throws a shadow in the fog".

All that we had written was the same in both runs. So we asked the driver what it had made of our shader. A `VkPipelineCache` gives that away: 319 052 bytes, and three starts of nineteen had different ones. A number of the driver's own was new each time. The rest was the same but for seven bytes. Six of them stand in numbers such as `0x01030287`, which had become `0x00030287`.
In the upper byte stands which kinds of things a ray asks for. We ask for kind 1, everything solid. In the bad shader the ray asks for kind 0. That is nothing, and nothing never stands in the way.

It happened only to shaders that were the first in the line. With one thread we never saw it (in 71 starts, too few to be sure). NVIDIA's driver (620.70.06) seems to make itself ready while it translates its first shader, and those who come at that same moment meet it half ready. And it keeps what it has made on the disk, so a bad start could stay bad. We cannot repair the driver. But one tiny shader,
made alone before all others, wakes it up:

{{code: src/base/pipeline_batch.cpp#first-alone}}

| sixteen shaders at once in each start | shaders whose rays find nothing |
|---|---|
| all of them together | in 11 of 180 starts |
| one alone first | in none of 120 |
| one alone first, which the driver has on disk already | in 17 of 240 |
| one alone first, and another one at each start | in none of 375 |

The third line nearly escaped us. All trials had been made without the driver's store, to have every shader translated each time. With it the tiny shader is there from the second start on. The driver has nothing to translate, and does not wake up. On the day on which our own shaders change, all is as before. So the tiny shader gets a number from the clock,
as a constant, and is never the same twice. This leaves 6 KB on the disk at each start.

Among the shaders of fog and steam, 16 came out differently in 507 starts, ten of them with rays, and none in 557 with one alone first. `gpu_first_pipeline` starts a small program thirty times, each time with only the tiny shader's traces in the store, and asks each of its shaders whether rays that fall onto a room find it. By the numbers above it notices in five cases of six when the repair is gone. Vulkan's validation layers cannot see such a thing, for our side of it is right.

**A store that was full.** On one day every start took 3 to 8 seconds longer than it should, in one line of the log: "shaders". We noticed it when we were looking for something else. NVIDIA's driver keeps what it has translated in a single file, and that file may be 1 GB large. Each build with new shaders adds some of them; nothing ever
leaves. When it is full the driver keeps no more, says nothing, and translates everything anew at each start. The old programs stayed fast, for theirs were still in it: 79 ms for all shaders, against 2500 to 8300. Now `scripts/dev.sh` throws the file away when it is nearly full. A cache needs somebody who asks how full it is.

**Not done.** The first start would be shorter still if it only waited for shaders that the first picture needs; a third of the work is for renderers that nobody has chosen. But then somebody who chooses one meets a shader that is not there yet, and drawing with it
can take the driver down. And Vulkan itself takes 180 to 320 ms to begin, in which the file could already be read.

## Try it yourself

**1. What grows?** This prints how long the processor's steps take for one lane. Which of them will take longer if the lane stands there 16 times: `file`, `rain map`, `drips`, `lamps`, `lamp regions`, `triangles`? Say it first, then run it with `--copies 16`, and look at the medians of nine times. The checksums belong to the results; the same command must always print the same ones.

    opening_times assets/models/night_alley/night_alley_walker.gltf --repeat 9 --copies 1

### Answers

**1.** Not `file` and `triangles`: they are known from the first lane, and done once. `lamps` takes two or three hundredths of a second more. With two cores of a home PC the rain map takes 1.6 times as long, since it has as many squares as before but sixteen times the triangles fall into them. `drips` takes 8 times as long, about one second instead of 0.13, and `lamp regions` nearly as many times,
but only 0.13 seconds: these belong to places, and every place is another one.

## Further reading

- Khronos, [Vulkan Specification](https://registry.khronos.org/vulkan/specs/latest/html/vkspec.html), "Threading Behavior": what may be done at the same time, and what not
- Rich Geldreich, [bc7enc_rdo](https://github.com/richgel999/bc7enc_rdo): the encoders we use, and measure ours against
- Richard Barnes, Clarence Lehman and David Mulla, *Priority-Flood*, 2014: how water finds the edges
