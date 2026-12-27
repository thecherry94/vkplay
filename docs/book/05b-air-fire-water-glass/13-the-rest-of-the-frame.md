# The rest of the frame

## Why

The night lane in the rain, 1920×1080 made by [Ray Reconstruction](../05-real-time/07-ray-reconstruction.md) from 1280×720, takes 9.2 ms on an
RTX 3080. The network takes 4.2 of them, and the paths 2.8 since they [remember less](../05-real-time/10-one-ray-for-all-lights.md#the-details). What is left are eighteen passes: the
G-buffer, guides, fog, steam, rain, rings, the glow of the lens. The longest takes 0.35 ms. None is worth a week
of anybody's time, and together they are 2.2 ms, a quarter of the frame.

Passes like these are written one after the other, each measured alone and found cheap enough. Nobody looks at what
stands between them. This chapter does, and gets back 0.56 ms at this quality (`quality=1`) and 0.52 at `quality=3`, with a quarter of the pixels. All but one of its
steps leave every bit of the picture as it was.

## The idea

Ask each pass three questions.

1. **What does it wait for, and does it need that?** A pass that starts when the last thread of the one before has
   finished finds an empty card, and leaves one behind.
2. **What does every thread carry that is the same for all?** The camera, the sun, the addresses of the tables.
3. **Who uses the result?** Work can be right, fast, and for nobody.

## The details

**Too few to fill the card.** An RTX 3080 has 68 cores, and each has room for 16 bundles of 32 threads. That makes nearly 35 000 threads
at once. The [light in the steam](03-steam.md) is found by 5120 of them, a seventh of that. However many cores stand idle, the pass takes as long as
its slowest thread: four places, one after the other, at each a ray to the sky, eight looks at lamps and a ray to one. That is 0.10 ms. The light in the
[rain](04-rain.md) is the same with fewer threads, 0.06 ms. So is the walk that finds which drops are where, 0.11 to 0.14 ms. Larger passes have such a
time at their end, when the last threads are still on their way.

A **barrier** makes everything after it wait for everything before it. In Vulkan it stands between two passes when the second reads what the first has
written. Ours stood between each pass and the next, whatever they were. Each pass ended with one, because then it could not be wrong, whoever came next.

**One wait for all.** Paths, steam, rain and fog all read the G-buffer and the structures, and each writes images or buffers of its own. None needs anything of
another. So they are sent off one after the other without a wait, and one barrier stands behind them all, before the picture is put together:

{{diagram: diagrams/frame-side-by-side.svg}}

The three in the air then take 0.28 ms together, and not 0.53. The longest of them alone takes 0.23.

For that each had to be cut in two: `fog_trace` sends the rays, and `fog_draw`, later, puts what they found into the picture. The pass no longer looks after
itself. Its header says what must be done before and what after, and a test watches over it (below).

**The order matters, and we do not know why.** At first the same three ran side by side *before* the paths. They saved just as much there. But the paths
became 0.15 to 0.23 ms slower, even with a barrier directly before them, and all in all nothing was gained. After the paths they harm
nobody. Whatever it is that they leave behind, the passes that follow now do not mind. (Later the G-buffer did the same to the paths, and there we found [a wait that helps](../07-large-worlds/01-a-town-out-of-one-street.md#what-went-wrong), if not the reason.)

**What a queue cannot do side by side.** The structures for what moves are built by compute work, and the G-buffer is drawn by the rasterizer. Neither needs the other. We let
them run without a barrier between them, in both orders, and gained nothing at all. NVIDIA explains it: on one queue, changing between
graphics and compute makes the card run empty, barrier or not. A second queue could do it. What that would bring is measured [below](#what-went-wrong).

**What all threads share** comes from a [uniform buffer](../01-interactive-core/07-binding-data.md) now, as it does [for the paths](../05-real-time/10-one-ray-for-all-lights.md#the-details). The shaders
of fog, steam, rain and rings had read it behind an address, and each thread had to load its own copy into registers. The rays of the fog need 292 bytes at
their worst place instead of 332, and in groups of 32 threads instead of 64 nothing has to be put aside.

**A build that need not be one.** The top level of the [structures](../06-moving-worlds/01-things-that-move.md) holds the 945 objects of the lane, of which 123 can move, and was built anew in every
frame. *Refitting* it, so that the tree stays and only its boxes change, saves 0.04 of 0.11 ms. The tree gets worse the further
things move, so after two seconds, 120 refits, it is built anew. And Vulkan forbids a refit in which an object appears or vanishes. Which of the two
it is to be is decided on the CPU, where a test can ask for every case.

**Two lines in the wrong order.** In the same pass the tables with the new places of all things were copied *after* the build, and a copy waits. The build never looks at them.
Copied first, they cost next to nothing. That brought more than the refit.

**Rays for nobody.** Ray Reconstruction may be told where the image of a mirrored thing was one frame ago
([Looking through mirrors](../05-real-time/11-mirrors.md)). To know it, a ray goes to that thing, and we sent one from every pixel: asphalt, plaster,
cloth. But in a rough surface there is no image. It is blurred until only a sheen is left, which moves with the surface. Our
[own denoiser](../05-real-time/05-denoising.md) had known that from the start. So now only pixels of a mirror ask (roughness up to 0.1), and
everything else says that its mirrored light moves as it does itself. This is the one step that changes the picture; whether for
the worse is measured below.

**Light for nobody.** The [town](../07-large-worlds/03-a-town-of-parts.md) brought eight plumes of steam: in the lane, on the square, in the long street. From most places one sees one of them or none, and yet the light in all eight was looked for in every frame. Now those that are in the picture have
their turn in every frame, and of the others one, whichever is due. So nobody comes into the picture with light from long ago, and with it from where the camera was long ago. A plume that stays in the picture is lit as before, to the last bit.

### The whole frame, on one page

[Part 3](../03-first-rays/03-shadows-by-ray.md#the-details) had a plan of the frame with five passes. This is the plan of today: the lane as in the first picture of [Rain](04-rain.md), for thirty seconds in which somebody walks through, with everything switched on that `scripts/show.sh` switches on. 1920×1080 come from 960×540
(`quality=3`), and the times are medians on the RTX 3080.

{{diagram: diagrams/frame-map.svg}}

    python3 tools/measure/passes.py now=build/linux-release --view shown --quality 3 --write tools/book/frame_lane.json

Time runs downwards. Each row is a pass and has the name that `--benchmark` prints. Each line on the right is an image or a buffer, or a few that belong together. It begins where somebody writes it first and ends where somebody reads it last.

| Pass | What it does | Explained in |
|---|---|---|
| `skins`, `bent structures` | brings the vertices of whoever walks to where they are now, and refits the boxes around them | [Skins](../06-moving-worlds/04-skins.md) |
| `moving` | the places of everything that moves, lamps that sway, and the top level | [Things that move](../06-moving-worlds/01-things-that-move.md) |
| `gbuffer` | what each pixel sees, and what glows there by itself | [The G-buffer](../03-first-rays/02-g-buffer.md) |
| `guides` | tells the network what the surfaces are like, and where mirror images stand | [A network that removes noise](../05-real-time/07-ray-reconstruction.md), [Looking through mirrors](../05-real-time/11-mirrors.md) |
| `paths` | light on every surface, from one path for each pixel, and what a pane shows | [One path per pixel](../05-real-time/04-real-time-paths.md), [One ray for all lights](../05-real-time/10-one-ray-for-all-lights.md), [Glass](08-glass.md) |
| `steam light`, `rain light`, `fog rays` | light at places in the air | [Steam](03-steam.md), [Rain](04-rain.md), [Light in the air](02-light-in-the-air.md) |
| `sparks move` | where every spark is by now | [Fire and sparks](07-fire-and-sparks.md) |
| `compose` | light and material become a picture | [One path per pixel](../05-real-time/04-real-time-paths.md) |
| `fog filter`, `fog mix`, `steam` | the air in front of it | [Light in the air](02-light-in-the-air.md), [Steam](03-steam.md) |
| `upscale` | the network: no noise, and four pixels for each | [A network that removes noise](../05-real-time/07-ray-reconstruction.md) |
| `fire and sparks`, `rings`, `rain` | what is somewhere else in every frame, over the finished picture | [Fire and sparks](07-fire-and-sparks.md), [Rain](04-rain.md) |
| `pane drops` | the same on window panes, if one is closer than 3.2 metres | [Water that runs](09-water-that-runs.md) |
| `bloom down`, `bloom up` | the glow of a lens | [Through the lens](../05-real-time/12-through-the-lens.md) |
| `tonemap` | light becomes three numbers of 8 bits | [HDR and tone mapping](../02-real-scenes/04-hdr-and-tone-mapping.md) |

Three things are to be seen in it.

**Two long bars.** The network and the paths take 4.4 of 5.5 ms. Whoever wants a faster frame has to begin there; the other twenty passes together are 1.1 ms.

**A border.** What stands above `upscale` works on a quarter of the pixels, what stands below it on all of them, where the same work costs four times as much. Rain and rings stand there all the same, because the network would smear them.

**A busy line and a short one.** The G-buffer is drawn once, in 0.2 ms, and ten passes read it. The noisy light lives for a moment only: the paths write it, `compose` makes the picture of it, and nobody needs it any more.

What a frame leaves for the next one is not on the map. Fog, steam and rain keep the mean of their light, and the network keeps pictures of which only it knows. There are also a few small steps without a timer, such as the one that tells the guides about panes, and the copy to the window.
Whoever walks [on foot](../09-in-the-world/01-on-foot.md) adds 490 rays, 0.014 ms. With a [time of day](../08-sky/01-the-colour-of-the-hour.md) the sky and its clouds are made as well, the clouds beside the paths.

## In our code

A whole frame, as the scene tells it. `ThisFrame` holds all that is known about it, and is made in one place
({{file: src/scenes/model/this_frame.h}}):

{{code: src/scenes/model/model_scene.cpp#draw}}

What runs side by side, and the one wait:

{{code: src/scenes/model/model_scene.cpp#side-by-side}}

{{code: src/scenes/model/air_effects.cpp#fog}}

A pass cut in two. Here the first half:

{{code: src/base/fog.cpp#trace}}

What all its threads share:

{{code: src/base/shaders/fog.slang#fog-frame}}

Whether a refit will do, and either of them:

{{code: src/base/accel_plan.cpp#may-refit}}

{{code: src/base/accel.cpp#accel-move}}

Whose light is looked for:

{{code: src/base/steam.cpp#steam-turns}}

Only mirrors send a ray:

{{code: src/base/shaders/guides.slang#through-mirrors}}

## Checking it

**The time.** RTX 3080, 1920×1080 with Ray Reconstruction, the median over the whole walk through the lane (`flight.txt`, 30 seconds), and a turn around the
[court](../05-real-time/01-motion-and-history.md#checking-it), in ms:

| | walk, quality 1 | now | walk, quality 3 | now | court, quality 1 | now | court, quality 3 | now |
|---|---|---|---|---|---|---|---|---|
| moving things, their structures | 0.32 | 0.21 | 0.31 | 0.21 | | | | |
| G-buffer | 0.21 | 0.21 | 0.15 | 0.15 | 0.19 | 0.19 | 0.14 | 0.14 |
| guides | 0.35 | 0.11 | 0.20 | 0.07 | 0.35 | 0.10 | 0.21 | 0.06 |
| paths | 2.92 | 2.97 | 1.68 | 1.63 | 3.66 | 3.63 | 2.01 | 2.00 |
| steam light | 0.10 | 0.21 | 0.10 | 0.17 | | | | |
| rain light, which drops are where | 0.20 | 0.00 | 0.20 | 0.00 | | | | |
| rays of the fog | 0.23 | 0.07 | 0.20 | 0.00 | | | | |
| picture put together | 0.09 | 0.09 | 0.05 | 0.06 | 0.08 | 0.08 | 0.05 | 0.05 |
| fog and steam mixed in | 0.18 | 0.16 | 0.10 | 0.10 | | | | |
| the network | 4.43 | 4.47 | 2.76 | 2.78 | 4.47 | 4.45 | 2.84 | 2.84 |
| rings, rain, drops on panes | 0.28 | 0.28 | 0.26 | 0.25 | | | | |
| glow, tone mapping | 0.10 | 0.10 | 0.10 | 0.10 | 0.03 | 0.03 | 0.03 | 0.03 |
| **whole frame** | 9.54 | 8.98 | 6.16 | 5.59 | 8.78 | 8.48 | 5.29 | 5.12 |
| **difference**, four rounds | | 0.51 to 0.58 less | | 0.41 to 0.66 less | | 0.25 to 0.32 less | | 0.12 to 0.18 less |

    python tools/measure/passes.py before=<old build> now=build/release --view walk court --quality 1 3

The timestamps are written when everything before them is done. Without a barrier between two passes such a time says no longer how long a pass
takes, but how much *longer* it all takes because of it. So the light in the steam seems to have become slower, and what runs beside it seems to cost next to nothing. Only their sum means something.

The other ways to show the lane gain as well, although only Ray Reconstruction has guides: with our own denoiser and upscaler 6.58 ms become 6.11, with our denoiser and
DLSS 7.33 become 6.83, and without any paths (`renderer=0`) 2.35 become 1.99.

**Step by step**, each with all before it, from versions that took turns every eight frames within one run. The camera stands in the lane:

| Step | quality 1 | quality 3 |
|---|---|---|
| tables copied before the build | -0.07 | -0.07 |
| top level refitted | -0.04 | -0.04 |
| frame data from a uniform buffer | -0.16 | -0.11 |
| fog in groups of 32 | -0.06 | -0.02 |
| steam, rain and fog beside the paths | -0.15 | -0.17 |
| rays for the guides only from mirrors | -0.22 | -0.13 |

**Later, in the town**, with light only for the plumes whose turn it is: what the light in steam, rain and fog adds to the paths, RTX 3080, quality 3, in ms:

| | flight through the town | square | long street | a street without steam |
|---|---|---|---|---|
| all eight plumes in every frame | 0.45 | 0.51 | 0.48 | 0.46 |
| those in the picture, and one more | 0.38 | 0.46 | 0.36 | 0.34 |

**The same picture.** After 60 frames the finished pictures are the same files as before for all steps but the last: the lane, a turn before the bar, a walk past
the puddle with our own denoiser, and the court with fog.

**Is a missing wait noticed?** Not by looking: the card is usually done in time. `waiting_gpu_*` runs the lane with everything on, lit in four ways, while
[validation](../00-foundation/06-validation-as-a-test.md) looks at what every shader reads and writes. Mistake 341 leaves the one barrier out, and the frame is refused. What
lies in buffers behind addresses, the light in steam and rain, validation cannot see. There the only protection is that everybody can count to one.

**Does anybody see that rough surfaces no longer ask?** Films against the reference, 60 frames each, the mean of three with different noise. The numbers are explained
[here](../05-real-time/05-denoising.md#checking-it); smaller is better:

| | error | coarse | flicker | swim | seen |
|---|---|---|---|---|---|
| court, a ray from every pixel | 7.26 | 4.67 | 8.22 | 3.28 | 11.24 |
| up to roughness 0.5 | 7.27 | 4.68 | 8.22 | 3.28 | 11.24 |
| up to 0.3 | 7.30 | 4.72 | 8.25 | 3.32 | 11.38 |
| **only mirrors** | 7.31 | 4.73 | 8.25 | 3.33 | 11.43 |
| wet lane, a ray from every pixel | 9.52 | 5.42 | 8.38 | 1.20 | 56.2 |
| up to 0.5 | 9.52 | 5.42 | 8.38 | 1.20 | 56.6 |
| up to 0.3 | 9.53 | 5.42 | 8.38 | 1.20 | 56.2 |
| **only mirrors** | 9.53 | 5.42 | 8.39 | 1.20 | 55.8 |

In the court it is a little worse, and in every film: half a per cent more error, nearly two per cent of `seen`. So the network does make something of the motion in rough things. But it is spread
thinly. In no block of 16×16 pixels does the error grow by more than 0.8 steps of 255, and side by side we could not tell the pictures apart, not even where they
differ most. A limit at 0.5 costs nothing at all, but saves only 0.16 ms in the court and 0.06 in the lane, where 0.25 and 0.24 can be had.

And how much of an old mirror image is left 15 frames after something has moved: 7.2 % in the puddle, 3.2 and 3.3 % on wet ground, 4.7 and 4.6 % below the swaying umbrellas, before and now.
All within the noise of the measurement.

`mirror_guides_on_cpu` runs the pass on the processor. A floor lies below a ceiling, one half of it is water and the other rough.
Where the ceiling's image stands in the water and how it moves is calculated in another way. And it counts: 1280 pixels of water, 1280 rays.
The shader before this chapter sent 2560.

**So that it stays**, `remembered_*` also counts what the rays of fog, steam and rain have to remember, and `fog_gpu_groups_*` compares groups of 32 threads with
groups of 64, bit for bit. Mistake 340 forgets that there must be twice as many.

## What went wrong

**The same program, a third slower.** The rays of the fog took 0.35 ms in one run and 0.23 in the next, with the same files, the same camera and nothing else on
the card. Within a run the time never changed. We do not know what the driver decides at the start. In groups of 32
threads it was between 0.22 and 0.23 every time. But a comparison of two runs could show a gain or a loss as large as anything in this
chapter. So for the trials both versions were put into one program, which switched between them every eight frames. Two versions that were
the same differed by 0.005 ms that way, and by up to 0.3 before.

**The second is always slower.** The tool that compares whole programs started them in the same order in every round, the oldest first. The oldest had a card that had just
rested, and was up to 4 % faster than it deserved. The network, which no version had touched, gave it away: it got slower from version to version. Now every second round goes backwards.

**An answer from somebody else's scene.** The chapter on [things that move](../06-moving-worlds/01-things-that-move.md) said that a top level of a few hundred boxes is better built anew, and that NVIDIA
advises it. That was true to the source, and nobody had measured it here.

**Six per cent of the work, and all of the time.** The rain looked like the next case. Which drops are where is worked out for 4096 directions of the compass, of which a picture needs 1152. And light was looked for in 2048 cells per frame all over the town, although nobody
sees a drop that is further away than 14 metres: 78 would do. Both changes were written, tested and right. Together they brought 0.01 to 0.02 ms in the town and nothing in the lane. All this runs beside the paths and the rays of the fog, and those take longer anyway. What a pass costs *beside others* is
not its share of the threads. We had looked at the shaders and not measured first what there was to win. It was all taken out again.

**What was tried and lost.** On the RTX 3080, in the lane at quality 1:

| Idea | Measured |
|---|---|
| Structures and G-buffer at the same time on one queue, in either order | 0.00 ms |
| Steam, rain and fog side by side *before* the paths | from 0.03 ms faster to 0.13 slower in all |
| The picture put together beside them | 0.01 slower, at quality 3 0.02 faster |
| Finding the tiles with rings beside them | 0.04 faster, at quality 3 0.08 slower |
| Light in steam and rain in groups of 32 threads | 0.00 |
| Remembering the number of the chosen lamp, not the lamp (64 bytes) | 0.01 |
| G-buffer shaders with a uniform buffer | 0.007 |
| Putting the picture together with a uniform buffer, and without the code for mirrors that Ray Reconstruction does not need | 0.006 and 0.017 |
| Looking at fewer drops for each direction | 0.01 |
| Drawing without depth first | 0.05 slower, in the court 0.08 |
| A top level built fast instead of well | 0.00 |
| Drops only for the directions in the picture (quality 3, town) | 0.00 |
| Light in the rain only around the camera (quality 3, town) | 0.02 |
| Rows of drops only as far as the wall behind them (quality 3) | from 0.02 faster to 0.00 |

Whatever brought less than 0.03 ms was taken out again.

**Not built: two queues.** Half of each frame is the network. While it works on one picture, the card could already trace the paths of the next one, on a second queue that knows only compute. NVIDIA says that the network
leaves the rest of the card largely free, and NVIDIA's own path tracer has done just this since 2026. It would cost a lot here: every frame cut into pieces that wait for each other through semaphores, all pictures the network reads kept twice, and wrong
waiting between two queues can bring down the driver. So we asked first what there is to be won *at best*.

A throwaway program did the two halves of a frame again and again, without any waiting between them: the *front* is skins, structures, paths, and the light in the air; then the network. Neither writes what the other reads. First both on one queue, then each on its own.
RTX 3080, 1920×1080 from 960×540, medians of four rounds of 400, in ms:

| | lane | town |
|---|---|---|
| front alone / network alone | 1.97 / 3.02 | 2.69 / 3.02 |
| one after the other, on one queue | 4.98 | 5.67 |
| **front on the compute queue, network on the other** | 4.57 | 5.20 |
| how long the two take now | 3.81 and 4.55 | 4.88 and 5.17 |
| the other way round | 4.72 | 5.32 |
| only the structures beside the network, one queue / two | 3.18 / 3.12 | 3.27 / 3.14 |

Not even the best case is two for the price of one. The network gets half as slow again, and the front nearly twice as slow. So the two do want the same parts of this card; which ones we have not looked at. 0.39 ms are left in the lane and 0.48 in the town, 7 per cent of a frame. That is before
the first semaphore. And it has a price for whoever plays: each picture must go through both halves, and both take longer. So it would reach the screen 3.4 to 4.4 ms later. We had said beforehand that we wanted 8 per cent for no more than 1 ms. So it was not built.
On a newer card the answer may be another one.

[Validation](../00-foundation/06-validation-as-a-test.md) refused the first attempt at the structures before anything was sent: our barriers for skins name the vertex shader, and a queue that cannot draw has none. Whoever builds this one day has to
go through all barriers.

## Try it yourself

**1. Three alone, three together.** Measure the lane with `--set fog=0.04`, then with `--set steam=1` instead, then with `--set rain=1`, and write down one line each time: `fog rays`, `steam light` and `rain light`. What will the three lines say if all three settings are on at once?

    vkplay --model assets/models/night_alley/night_alley.gltf \
        --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0 \
        --camera 0.1,1.15,4.9,0,-4 --size 1920x1080 --frames 150 \
        --set renderer=2 --set upscaler=3 --set quality=1 --set fog=0.04 --benchmark x.json

### Answers

**1.** Alone 0.22, 0.22 and between 0.12 and 0.16 ms on an RTX 3080, almost 0.6 in all. Together the steam takes 0.25, the rain 0.00 and the fog 0.06, a little more than half as much. The light in the rain has not become free. It is found beside that of the steam and is done before it. Where no barrier stands between two passes, a line says what a pass *adds* to those before it, and that is no property of the pass.

## Further reading

- Matt Pettineo, [Breaking Down Barriers](https://therealmjp.github.io/posts/breaking-down-barriers-part-1-whats-a-barrier/), 2018: what a barrier does to the hardware
- NVIDIA, [Advanced API Performance: Async Compute and Overlap](https://developer.nvidia.com/blog/advanced-api-performance-async-compute-and-overlap/): what makes a
  card run empty, and what to put into the gaps. It warns against ray tracing passes beside each other; ours gained by it, but only in one order
- NVIDIA, [RTX Path Tracing 1.9](https://github.com/NVIDIA-RTX/RTXPT), 2026, and its design document: paths on the compute queue beside the network of the frame before, for Direct3D 12. What it brings by itself they do not say
- François Guthmann, [Occupancy explained](https://gpuopen.com/learn/occupancy-explained/), 2024: how many threads are on their way, and why not more. About AMD's cards
- Vulkan specification: `VkBuildAccelerationStructureModeKHR` and "Inactive Primitives and Instances"
- Khronos, [Synchronization validation](https://github.com/KhronosGroup/Vulkan-ValidationLayers/blob/main/docs/syncval_usage.md)
