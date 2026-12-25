# Things that move

## Why

In most of the book so far only the camera moved. A door that opens changes three
things at once: what the rasterizer draws, what rays meet, and what the
picture remembers of the last frame. If one of them lags behind, the door
drags its shadow after it.

This chapter brings objects to their new places, for the rasterizer and for
rays. [The next one](02-the-past-of-moving-things.md) is about memory.

{{figure: figures/06-four-moments.png}}

## The idea

A glTF file describes movement as **keys**: at this moment, this place. In
between the program calculates. Keys belong to *nodes*, and nodes hang on
one another. The lamp in the picture has no keys at all; it hangs on the
door, and the door turns.

So a frame begins with a small calculation: time, then the pose of every
node with keys, then the place in the world of everything that hangs on
one. Only matrices change. The triangles stay in the graphics memory as they
were loaded, and so do the bottom-level
[structures](../03-first-rays/01-acceleration-structures.md) over them,
because both are kept in the object's own coordinates. What has to be built
again is the top level, which says where each object is.

## The details

**Between two keys** a file can ask for three things: keep the old value,
go in a straight line, or follow a **cubic spline**, the curve of third
degree that has the right value *and* the right speed at both keys.

{{diagram: diagrams/keys-between.svg}}

**Rotations** are stored as quaternions, four numbers of length 1. A
straight line between two of them cuts through the inside of the sphere they
lie on, so the turn would speed up in the middle. Following the arc instead
keeps the speed even. Each rotation also has two quaternions, q and -q. If
the file gives two that lie on opposite sides, one is swapped for its twin;
otherwise a door that should turn by 10 degrees goes the other way, by 350.

**Moving things come last.** The loader numbers all instances so that those
that can move are at the end. "Does it move?" is then one comparison, and
everything kept for moving things is one contiguous piece. "Can move" means:
it has keys, or hangs on something that has.

**Two frames at once.** While the GPU draws one frame, the CPU
[prepares the next](../00-foundation/04-frames-and-swapchain.md). It must
not write into a list the GPU is still reading. So the list of objects from
which the top level is built, the structure itself and the memory the build
works in exist once per frame slot.

{{diagram: diagrams/moving-slots.svg}}

The table with the matrices is read by every hit of every ray, and has to
lie in the GPU's own memory. It exists once. A copy at the start of the
frame overwrites its last part, and a barrier makes that copy wait until the
frame before has traced its last ray. For 400 things the copy is 51 KB.

**Rebuild or refit?** A structure can also be *refitted*: the tree stays, its
boxes grow and shrink. That is faster to do and gets worse to use the
further things move from where the tree was built. NVIDIA advises to build the top level anew in
every frame, and so we did. For 400 things, copy and build take 0.10 ms on the RTX
2000 Ada; the aim was 0.3 ms for a few hundred. All times are in
[the next chapter](02-the-past-of-moving-things.md). Much later somebody measured it: in the
lane with its 945 things, copy and refit take 0.07 ms on an RTX 3080, copy and build 0.11, and the paths are as fast
through either. So now it is refitted, and built anew after 120 times, two seconds. It is also built
anew whenever an object has come or gone since, for Vulkan forbids a refit to change that. (How that was found: [The rest of the
frame](../05b-air-fire-water-glass/12-the-rest-of-the-frame.md).)

**Shrunk to nothing.** An object may be scaled to zero for a moment. Its
matrix then has no inverse, and a ray that should be turned into the
object's own coordinates becomes nonsense. Such an object is left out of
this frame, by rasterizer and rays alike. For rays that is an address of 0
in the list, which Vulkan defines as "not there".

**Mirrored.** A scale of -1 along one axis turns a left glove into a right one,
and the order of each triangle's corners around. An object can get there in
the middle of an animation, so front and back are decided in every frame.

**Triangles in one piece.** Our [fast paths](../05-real-time/03-faster-paths.md)
keep each triangle with everything a hit needs, already placed in the world.
For an object that moves that would be out of date after one frame. So triangles of moving objects are
kept in the object's own coordinates and marked, and the shader places the
one that was hit. A normal is not turned by the same matrix as a point: a
sphere pressed flat would keep its round normals. It takes the matrix of
the cross products. In scenes without movement, and without [great numbers of copies](../07-large-worlds/01-a-town-out-of-one-street.md), this code is not even part of
the shader.

**Too big a mistake to test.** A wrong address in this list can stop the
graphics driver, for all programs. Nothing about addresses may therefore
depend on the frame. The complete list is checked once, when the scene is
loaded. In every frame, a check compares the new entries with those: only
the matrix may differ, and only be one with an inverse, or the object may
be missing. If anything else differs, the frame is not drawn.

## In our code

From keys to a value, and from values to places:

{{code: src/base/animation.cpp#slerp}}

{{code: src/base/animation.cpp#animation-value}}

{{code: src/base/animation.cpp#animation-worlds}}

Who moves is settled while loading:

{{code: src/base/model_data.cpp#moving-last}}

Each frame, the matrices, and how far everything has come:

{{code: src/base/moving.cpp#moving-step}}

{{code: src/base/moving.cpp#moving-upload}}

For rays, the memory for each slot, the build or the refit, and the checks:

{{code: src/base/accel.cpp#make-turns}}

{{code: src/base/accel.cpp#accel-move}}

{{code: src/base/accel_plan.cpp#moving-problems}}

A hit on a moving triangle. Its point is placed as a whole; the directions for
normal maps are turned at each corner, before they are blended, as everywhere
else:

{{code: src/base/shaders/compact.slang#place}}

And the frame that calls all of it:

{{code: src/scenes/model/model_scene.cpp#move-things}}

## Checking it

    vkplay --model assets/models/moving_scene.gltf --camera 0.3,1.3,0.6,0,-6 --set time=1.3 --screenshot x.png

`--set time=` holds the clock at a moment, `--set animate=` says how fast it
runs (0 stops it). Screenshots advance by 1/60 s per frame, so a picture can
be repeated. The test scene has a door that turns, a lamp on it, a box that
slides, one that grows and a panel whose width goes from 1 to -1.

Without a GPU:

- `animation`: values with known answers, also before the first key, after
  the last, with one key, with two keys at one moment, and with quaternions
  on opposite sides; and files with missing keys, times out of order and
  numbers that are none.
- `moving_things`: 500 steps of a small hierarchy. The matrices, read as the
  GPU will read them, put every corner where the animation puts it. It then
  breaks the list in every way that would hurt a GPU, and each check must
  notice.
- `moving_hits`: 100,000 hits on objects placed at random (turned,
  stretched, slanted, mirrored) looked up in both ways. The points differ by
  at most 0.003 mm.
- `path_cpu_moving_*`: the path tracer's own shader at 1.3 seconds. Fast and
  slow way give the same picture apart from noise.

On the GPU: `gpu_accel_moving` shoots rays at seven moments and compares each
with a search through all triangles in double precision. `moving_gpu_rays_*`
asks in every pixel whether a ray finds what the rasterizer drew.

| N | Mistake | Noticed by |
|---|---|---|
| 100 | rays meet things where they were a frame ago | `moving_gpu_rays_break_100` |
| 103 | the boxes for [culling](../02-real-scenes/09-view-culling.md) stay behind | `moving_things`, `moving_gpu_culling_*` |
| 104 | triangles in one piece not placed | `moving_hits`, `path_cpu_moving_break_104` |

Scenes in which nothing moves must not change at all. Six pictures of them
(reference, fast paths, real-time paths; a test room, the material test and
the dyer's court) were traced on the CPU before and after this chapter: the same,
bit for bit.

On the CPU, everything before the GPU's part takes 0.03 ms for 100 things,
0.11 ms for 400 and 0.48 ms for 1600 (`model_stats`, laptop, release build).

## What went wrong

**A feature nobody had asked for.** Still objects do not write the image that
moving ones write, so their pipelines switch it off. Vulkan allows different
settings per image only if the device feature `independentBlend` was asked for
at the start. It was not. Every GPU we know can do it, and without
validation the picture might well have been right. It was found by reading
the code again before the first run on a GPU.

**A half turn has no shorter way.** The first test of rotations turned by
exactly 180 degrees and asked for the middle. It failed: both ways round are
equally long, and rounding decides which one is taken. The code was right and
the question was wrong. It matters to whoever writes a file, too. The door in
the test scene has a key at every quarter turn, so that its direction is
never in doubt.

**Two right changes, one wrong picture.** While this chapter was written, the
rule for normal maps on unevenly stretched objects was corrected elsewhere:
the third direction is no longer turned with the object but built anew from the
other two, at each corner. Here, triangles were still placed by the old rule. The two
changes touched different files, so putting them together raised no conflict.
`moving_hits` compares both ways to a surface, and found normals that were up
to 47 degrees apart.

**A quarter of a megabyte that takes half a minute.** Before anything is played, all keys are checked: in the
order of time, no impossible numbers. The check went through the channels and looked at the keys of each. But
channels may share their keys, and a glTF file may claim a million of them without holding a single
one. An outside reader built such a file: 400 channels took 2.2 seconds, 5000 of them (328 KB) took 28. Now each
stored number is looked at once. What is wrong is counted up along the list, and for a channel the difference
of two counts says whether anything in its stretch is wrong. 2000 channels take as long as one.

{{code: src/base/animation.cpp#animation-problem}}

**Too strict.** The same reader found that one damaged key of an object which is never even drawn
kept the whole model from loading. Before there were animations the same file had loaded. A model
without its movement is still worth seeing, so a damaged channel is left out now, with a warning.

## Try it yourself

**1. One is missing.** Something is not in this picture though it should be. Find it by comparing with the picture without `break`. All things here move the same way and are treated alike. Why is it this one that is gone?

    vkplay --model assets/models/moving_scene.gltf --camera 0.3,1.3,-1.6,0,-6 --size 640x360 \
        --set time=0.6 --set break=103 --screenshot x.png

**2. A door that turns half round.** A file has two keys for a door: now, and one second later turned by 180 degrees. The door follows the arc, so after a quarter of a second it has turned by 45 degrees. Where would it be if the four numbers of the two quaternions were blended along a straight line, and the result made one unit long again?
A turn by the angle a is the quaternion (cos a/2, sin a/2), with the other two numbers zero.

### Answers

**1.** The yellow lamp at the left edge. Mistake 103 leaves the boxes for [culling](../02-real-scenes/09-view-culling.md) where they were when the file was loaded. The lamp has swung into the picture, but its old box is outside, so nobody draws it. The other boxes are in view, though in the wrong place, and there the mistake does no harm.
That is why such things are noticed late: they happen at the edge, and only sometimes.

**2.** At a quarter of the time the numbers are (0.75, 0.25), and that is a turn by 2 · atan(0.25 / 0.75) = 36.9 degrees instead of 45. In the middle both agree. So such a door starts slowly, hurries through the middle and slows down again. For a turn of 10 degrees nobody could tell the two apart: keys that lie close together forgive a lot.

## Further reading

- Khronos, *glTF 2.0 Specification*, section 3.11 (animations) and appendix C
  (interpolation)
- Vulkan specification, *Acceleration Structures*:
  `VkAccelerationStructureInstanceKHR` and inactive instances
- NVIDIA, *Best Practices for Using NVIDIA RTX Ray Tracing (Updated)*: rebuild
  the top level instead of updating it
- K. Shoemake, *Animating Rotation with Quaternion Curves*, SIGGRAPH 1985
