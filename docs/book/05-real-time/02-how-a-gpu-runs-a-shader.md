# How a GPU runs a shader

## Why

So far a shader was a program that runs once for every pixel. How the card manages that was its own affair, and the pictures came out right.
But from here on every chapter counts milliseconds, and some of the things we met make no sense if one looks at the program alone:

- The same shader, with the same rays and the same picture to the last bit, took a fifth less time when it worked on 32 pixels at a time instead of 64.
- A shader that could look for window panes was a quarter slower than one that could not, in a view in which hardly a ray did.
- Three small passes took 0.53 ms one after the other, and 0.28 ms side by side, on one and the same card.

All of it follows from how a card is built. This chapter tells that once. The numbers are those of the RTX 3080; other cards have others, and the
same rules.

## The idea

A processor is built to finish one thread soon. A graphics card is built never to stand idle. It lets every single thread wait, often and for long, and has another one ready each time.

A card consists of many **cores** (NVIDIA: *streaming multiprocessors*), 68 in this one. A core does not run threads one by one. It runs **bundles** of 32 (NVIDIA says *warp*, AMD *wavefront*), whose threads
all do the same instruction at the same time, each with numbers of its own. When a bundle has to wait, for memory or for a ray, the core goes on with another one that lies ready beside it.
How many it has at hand is called its **occupancy**.

For that they must all be there at once, with everything they remember. They divide the core's memory among them. The more each thread has to remember, the fewer bundles have room, and the more often the core has nobody left who could go on:

{{diagram: diagrams/core-bundles.svg}}

(A shader of ours on one core, before and after it learned to remember less. How the numbers come about is told below.)

So there are two ways to waste a card. *Nobody is there who could work*, because threads remember too much, or because the pass is too small, or because everybody waits for a barrier.
And *somebody works for nothing*, because the 32 threads of a bundle do not want the same.

## The details

### Thirty-two in step

**A branch is taken by all.** If some threads of a bundle go one way at an `if` and some the other, the core runs both ways one after the other, and each time the threads that are not concerned stand by. So it does not matter how many
threads need the longer way. It matters whether *one* of 32 does:

{{diagram: diagrams/one-of-32.svg}}

The curve is 1 − (1 − p)³², for threads that have nothing to do with each other. Neighbouring pixels are often alike, so in practice it is a little better.
The two dots are from the [night lane](../05b-air-fire-water-glass/01-a-street-at-night.md): 2 % of all rays go through a [window pane](../05b-air-fire-water-glass/07-glass.md), and that already concerns every second bundle. 45 % cross the plane in which some pane lies, and there is no bundle without one. To ask that first,
and to spare the others the rest of the work, spared nobody anything. The version without a branch, which works out everything for everybody, was faster.

**A loop lasts as long as its longest.** A path that ends early leaves its place in the bundle empty until the last of the 32 has ended. The same for a second ray that few pixels need.

**A bundle that is not full** costs as much as a full one. A group of 4×4 pixels fills half of it.

### Waiting

**How long is long?** An addition takes a few steps of the clock. A number that has to come from the card's main memory takes hundreds. A ray goes to a unit of its own, one in each core, which follows the
[boxes](../03-first-rays/01-acceleration-structures.md) while the bundle waits. If a bundle works for a while and then waits for a while, a core needs

    bundles = 1 + waiting / working

to be always busy. A shader that only calculates needs few. One that reads, sends a ray, reads again and sends the next, as a path tracer does, can use as many as it can get.
There is an end to that: more bundles also share the same cache, and throw each other's numbers out of it.

**Everybody waits at a barrier.** A [barrier](../00-foundation/05-synchronisation.md) does not stop a bundle but the whole card: what comes after it begins when the last thread before it is done. With 16 bundles on every core this card has room for 68 · 16 · 32 = 34 816 threads. Towards the end of a pass fewer
and fewer of these places are taken, and after the barrier they fill up again. So twenty small dispatches with a barrier after each take longer than the same twenty [without](03-faster-paths.md). And a pass that has fewer threads than the card has places
takes as long as its slowest thread, however few there are. The only remedy is to let something else [run beside it](../05b-air-fire-water-glass/12-the-rest-of-the-frame.md).

### Remembering

**Registers are handed out beforehand.** What a thread remembers lies in **registers**. A core has 256 KB of them, in four quarters of 64 KB, and a bundle has all of its own in one quarter. A thread with 128 registers of 4 bytes takes 512 bytes, its bundle 16 KB, and so there is room for

    by registers = 4 · ⌊64 KB / (32 · 4 bytes · registers)⌋ = 16

bundles. How many registers a thread gets is fixed when the pipeline is made, for all threads and to their end. The driver goes by the *worst place in the whole program*, where the most numbers are still needed later. Whether anybody ever gets to that place makes no
difference. Code that never runs costs time.

**There is no stack to speak of.** A processor calls a function, puts aside what the caller needs, and fetches it again. A shader compiler copies the function to every place from which it is called. That is why programs for a card grow so quickly, and why a question asked in three places is three times
in the program. When we did let the path shader call a function, it took twice as long, 5.9 ms instead of 2.9: around a real call everything has to be put aside.

**Putting aside.** If the registers are not enough, some numbers go to memory before each ray and come back after it. (How many registers a thread gets the driver decides. It may hand out fewer than it could, and put more aside.) There are two places for them:

- **Shared memory**, small and fast, on the core itself: 48 KB while the card also draws. It is meant for threads of a group that want to exchange something. The driver uses it for its own purposes too.
- The card's main memory, large and far away.

Either way the numbers have to be written and read. And what lies in shared memory takes up room there until the thread ends, so that fewer groups fit:

    by shared memory = ⌊48 KB / (threads of a group · bytes put aside)⌋ · bundles of a group

A core holds as many bundles as the smaller of the two numbers allows. The shader for [paths in real time](04-real-time-paths.md) once had 128 registers and put 196 bytes aside, in groups of 64. Its registers would have allowed 16 bundles. But a group took 12.25 KB of shared
memory, three of them had room, and that is 6 bundles. The picture above is that shader. How it learned to remember less is told in [One ray for all lights](10-one-ray-for-all-lights.md#the-details).

**The size of a group.** A compute shader says in its source how many threads form a group. The threads of a group may wait for each other and share memory. So all of its bundles must be on the same core at the same time, and a group of 64 can only begin where there is room for two. If
no thread ever asks its neighbour, as in a path tracer, nothing is lost with groups of 32, and the driver has a freer hand.

**What is the same for all** need not be remembered by each. The camera, the sun, the addresses of the tables: read from a buffer behind an address, each of the 32 threads loads its own copy into its own registers, and keeps it as long as it may still need it. A
[uniform buffer](../01-interactive-core/07-binding-data.md) is a promise that the number is the same for everybody. The card keeps such numbers in a small memory close to the arithmetic, and an instruction takes them from there. They need no register of any thread.

### What to ask

When a pass takes longer than it should, these are the questions, the cheap ones first:

1. Has it enough threads to fill the card, and what does it wait for?
2. How many bundles have room, by registers and by shared memory?
3. What does the program carry that it needs in one place only, or that is the same for all?
4. Which way does one thread in thirty go?

## In our code

The driver tells what it made of a shader, if one asks when the pipeline is made: registers, bytes put aside, the size of the program. `--shader-stats` writes that into the log for each compute shader:

{{code: src/base/shader_stats.cpp#stats}}

How much a shader has to remember can also be counted without a card. `tools/measure/live.py` goes through the compiled program backwards and notes at every step which numbers are still asked for. The most it finds is what the driver
has to find room for, or a little more, since a driver also moves work about. This is the shader on which the counting is tested, so small that one can do it by hand:

{{file: tools/measure/live_test.slang}}

The remedies stand where they were needed: groups of 32 threads in [Faster paths](03-faster-paths.md#in-our-code), a uniform buffer and a shorter memory in [One ray for all lights](10-one-ray-for-all-lights.md#in-our-code), a loop without a branch in
[Glass](../05b-air-fire-water-glass/07-glass.md#the-details).

## Checking it

**Is it really the memory?** That groups of 32 threads were faster in the [reference path tracer](../04-path-tracing/02-following-light.md) did not prove why. So we gave its shader a second reason to run out of shared memory: an array that nobody uses. If
that gets large, the driver no longer puts anything aside, also in a group of 64. The dyer's court on the RTX 3080, `fast=1`, quickest of 180 frames. The last but one column is worked out with the two formulas above:

| Group | Array nobody uses | Registers | Put aside by a group | Room for | Time |
|----|----|----|----|----|----|
| 8×8 | none | 96 | 6912 bytes | 14 bundles | 9.5 ms |
| 8×8 | 256 bytes to 4 KB, five sizes | 96 | 5888 to 6400 bytes | | 9.3 to 9.5 ms |
| 8×8 | 8 KB | 128 | nothing | 12 | 8.0 ms |
| 8×4 | none | 125 | nothing | 16 | 7.5 ms |
| 8×4 | 256 bytes to 2 KB, four sizes | 128 | nothing | 16 | 7.6 ms |
| 8×4 | 4 KB | 128 | nothing | 12 | 8.2 ms |
| 8×4 | 8 KB | 139 | nothing | 6 | 10.2 ms |

The third row is the proof: the same groups, the same work, a larger demand on memory, and yet it is faster by a sixth, because nothing is put aside. So the writing and reading costs time in itself. The last two rows show the other price: the fewer bundles, the longer it takes.

*The bundles are a calculation that fits, not a measurement.* We have not counted them.

**Is it the group's shape?** 4×8 is as fast as 8×4, 16×4 and 16×8 as slow as 8×8, and 4×4, half a bundle, is slow again.

**How far does the rule go?** In real time the same calculation orders all versions of the path shader that we measured in two scenes: up to 11 bundles little is gained, from 12 on [nearly everything](10-one-ray-for-all-lights.md#checking-it). Why there is a step and not a slope we do not know.

**To look at it yourself:**

    vkplay --model assets/models/showcase/showcase.gltf --set renderer=2 --shader-stats --screenshot x.png
    python tools/measure/live.py build/release/shaders/realtime_paths.spv cs_paths_small 97774

The second needs no card. It says that the path shader of the night lane keeps 156, 256, 300 and 176 bytes per thread during the four places where it sends rays, and 500 at its worst place, which is none of them. The tests `remembered_*` fail when that number grows, and `live_values`
asks for the numbers of the small shader above.

## What went wrong

**Nobody was there, and it took time.** The first trial of [view rays](../07-large-worlds/01-a-town-out-of-one-street.md) took 0.25 ms. The finished pass took 0.35. Wet ground had been added, and the scene was dry, so not a line of it ran. But the registers are handed out for the worst that *could* happen. Dry
and wet are two shaders now, and dry takes 0.28.

**The line we did not read.** When [panes](../05b-air-fire-water-glass/07-glass.md#what-went-wrong) made the lane slower, we asked the driver what each shader puts aside in main memory, and found 32 bytes, and 16 after the remedy. The same list said that every one of these shaders also used 196 bytes of shared
memory for each thread, though none of them declares any. We overlooked it. When that was gone as well, the paths took [a fifth less time](10-one-ray-for-all-lights.md#checking-it).

**We counted rays.** It is what one can count without a card, and what one thinks a path tracer consists of. Before the panes came we knew that each pixel would send 2.5 rays more, and took that for cheap. It was not. Then nearly all of these rays were spared again, and the time stayed as it was. What had to become less was the program.

## Try it yourself

**1. Large groups or small ones.** For the paths of the [night lane](../05b-air-fire-water-glass/01-a-street-at-night.md) the driver of an RTX 3080 gives each thread 80 registers in groups of 64, and puts 132 bytes of each into shared memory.
In groups of 32 it gives 128 registers and puts nothing aside. Work out how many bundles have room in each case. Which is faster? Then measure it, as it is (groups of 32) and with `fast_groups=0`. The time is in the line `paths`. What your driver does
stands further up in the log, in the last line that begins with `shader cs_paths`, as "Register Count" and "Shared Memory Size", that one for a whole group:

    vkplay --model assets/models/night_alley/night_alley.gltf \
        --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0 \
        --camera 0.1,1.15,4.9,0,-4 --size 1920x1080 --frames 120 \
        --set renderer=2 --set upscaler=3 --set quality=1 --shader-stats --benchmark x.json

**2. One in a hundred.** One pixel in a hundred needs a second ray. For how many bundles does the card have to send it, if these pixels lie scattered over the picture by chance? And if they lie side by side in one patch?

### Answers

**1.** By registers 24 bundles have room with 80 and 16 with 128. But a group of 64 takes 64 · 132 = 8448 bytes of shared memory, five of those fit into 48 KB, and that makes 10 bundles. So it is 10 against 16, and the small groups win although each thread takes more registers:
2.2 ms against 3.0.

**2.** 1 − 0.99³² = 28 % of them, though only 1 % of the pixels want it. In one patch it is hardly more than 1 %. So it is not enough to ask how many need the longer way. It also matters where they are.

## Further reading

- NVIDIA, [Ampere GA102 GPU Architecture](https://www.nvidia.com/content/PDF/nvidia-ampere-ga-102-gpu-architecture-whitepaper-v2.1.pdf), 2021, pages 10 to 14: what is in a core of this card
- François Guthmann, [Occupancy explained](https://gpuopen.com/learn/occupancy-explained/), 2024: the same with AMD's names and numbers, why a full core is not always the fastest, and how to look at it with a tool
- Rodrigo Huerta and others, [Analyzing Modern NVIDIA GPU Cores](https://arxiv.org/abs/2503.20481), 2025: which bundle goes next, found out by experiment
- NVIDIA, [How to Improve CUDA Kernel Performance with Shared Memory Register Spilling](https://developer.nvidia.com/blog/how-to-improve-cuda-kernel-performance-with-shared-memory-register-spilling/): numbers put aside in shared memory first, in CUDA, for
  a gain of 5 to 10 %, and the warning that it takes room from others
- NVIDIA, [Path Tracing Optimization in Indiana Jones](https://developer.nvidia.com/blog/path-tracing-optimization-in-indiana-jones-shader-execution-reordering-and-live-state-reductions/): a game's path shader that went from 222 bytes put aside to 84, and what else it took
