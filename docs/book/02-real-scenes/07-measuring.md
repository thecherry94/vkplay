# Measuring the GPU

## Why

"Fast" needs a number. The frame rate on screen is a poor one: it is
capped by the display, it mixes the CPU's work with the GPU's, and it
says nothing about which part of a frame is expensive. Without a time
per part, optimising is guessing.

## The idea

The GPU has a clock. A command can ask it to write the current time into
a small buffer. One such *timestamp* before a piece of work and one
after it, and the difference is what that work cost.

The GPU runs behind the CPU, so the answer is not available when the question
is asked. It is read when the frame has finished, two [frames
later](../00-foundation/04-frames-and-swapchain.md) in our case, just before
its slot is reused. By then its fence has been waited for anyway, so reading
costs no extra wait.

A *benchmark* is then a fixed situation (scene, camera, size) rendered
many times [without a window](01-without-a-window.md), and a summary of the times.

## The details

**Ticks.** Timestamps count ticks whose length differs per GPU: 1 ns on
the RTX 2000 Ada, 52.08 ns on the Intel Arc. Some GPUs use fewer than 64
bits and wrap around; subtracting and masking gives the right answer
even across the wrap.

**What a timestamp waits for.** Ours are written when all earlier
commands have finished. The passes then do not overlap in the numbers,
and their times add up. That works because our passes really do follow
one another: barriers between them make each wait for the one before. A
timestamp alone does not hold back the commands after it, so two passes
without a barrier between them could overlap and each would be charged
for part of the other. (Since then a few passes do [run side by side](../05b-air-fire-water-glass/12-the-rest-of-the-frame.md). Their
times still add up, but each says only how much longer the frame takes because of it.)

**Median, not mean.** Now and then a frame takes much longer because the
system did something else. One such frame shifts a mean and leaves the
median alone. The 95th percentile, the time that 95 of 100 frames stay
below, stands next to it because the slow frames are what a player feels as
stutter. What neither number can show
is the subject of the [next chapter](08-even-motion.md).

**Warm-up.** The first 30 frames are rendered and not counted: clocks
are still rising and caches are cold. The 300 after them are measured, or as
many as `--frames` says.

**A laptop's numbers drift** with temperature, power source and whatever
else is running. Differences of a few percent between runs mean
nothing. That is why the normal tests check that the benchmark works,
not that it is fast.

## In our code

Writing the timestamps:

{{code: src/base/gpu_timers.cpp#timestamps}}

Reading them:

{{code: src/base/gpu_timers.cpp#collect}}

The benchmark run and the statistics:

{{code: src/base/app.cpp#benchmark}}

{{code: src/base/benchmark.cpp#summarize}}

## Checking it

    build/release/vkplay.exe --scene shapes --size 1920x1080 --benchmark result.json

The statistics are unit-tested (`benchmark_statistics`).
`benchmark_20_json` checks that a run writes valid JSON with times that
are above zero and below a second. `benchmark_1_json` measures a single
frame, fewer than are in flight at once, which would come out empty if
the last frames were not collected after the loop.

In an interactive window the panel lists the same times live.

## What went wrong

**The pass that was not there.** The first version had room for 24 passes per frame, and what did not fit was
left out without a word. That was plenty until fog, steam, a filter in many steps, bloom and automatic exposure
had been added. With all of them on there are 26, and the last one, tone mapping, is missing from
the table. A table does not show what is not in it. Now there is room for 48, and
if that is not enough either, the log names the first pass that was left out. In the same
review it came out that a result did not say along which flight or below which photograph it was measured, and so
two of them could be compared that had nothing to do with each other.

One trap was avoided knowingly: the panel does not show
times in screenshots, because they differ on every run and the image
tests compare pixels.

## Try it yourself

**1. Four times the pixels.** Measure `frame` at this size, and then at `1920x1080`, four times the pixels. Will it take four times as long? With the two times, predict the third, `3840x2160`:

    vkplay --scene shapes --size 960x540 --benchmark x.json

### Answers

**1.** On an RTX 3080 0.011 ms, then 0.020, then 0.055. From one to the next it is less than four times, because a part of each frame does not depend on the pixels: clearing, barriers, three objects. Solve for
it: 1.56 million more pixels cost 0.009 ms, so there are 0.008 ms that every size pays, and 8.3 million pixels should take 0.056.

## Further reading

- Vulkan specification, "Timestamp Queries"
- Vulkan Guide, "Queries"
