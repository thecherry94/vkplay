# Skins

## Why

A door is moved by one matrix. A walking figure is not: at the knee, skin that
follows the thigh turns into skin that follows the shin. If thigh and shin were two
rigid parts, there would be a gap behind the knee and an edge in front of it at every step.

So the figure is one mesh, and inside it stands a skeleton. Its bones are called
**joints**, and they are ordinary nodes that keys move, as in
[Things that move](01-things-that-move.md). Each vertex hangs on up to four of them, on each
with a **weight**. Now the vertices themselves move, thousands of them, each in its own way,
in every frame. And everybody who has relied on a mesh staying as it is has to learn that:
the rasterizer, the search trees for rays, motion vectors, and all the shortcuts.

{{figure: figures/06-skins.png}}

## The idea

**Where does a joint put a vertex?** The mesh was made around the skeleton in one certain
pose. The *inverse bind matrix* of a joint takes a vertex from there into the joint's own
space: 10 cm below the knee, 3 cm to the left. The joint's place in the world today takes it
out again. The product of the two is one matrix per joint, and

    p = w₁ · M₁ p₀ + w₂ · M₂ p₀ + w₃ · M₃ p₀ + w₄ · M₄ p₀

is the vertex: the mean of the places where its joints would each put it.

{{diagram: diagrams/skin-blend.svg}}

**In place.** Every bent object has a range of its own in the vertex buffer we already have.
Once per frame a compute shader writes that range anew, before anybody reads it. Rasterizer and rays
find a vertex where they always did and need not know that it was somewhere else a moment ago.

**The way it has come** falls out of this for nothing. Before the shader overwrites a position, that
is still the one from the last frame. New minus old is what the [motion
vector](02-the-past-of-moving-things.md) wants to know, exact for each vertex.

## The details

**Straight lines where a curve would be right.** The mean of two places lies on the
straight line between them. Half way between two joints that are 60 degrees apart, a column keeps
only 87 % of its radius, at 90 degrees 71 %, and if one twists against the other by half a turn,
nothing is left at all. Everybody who models figures knows this and puts more joints where much is
bent. (Dual quaternions, see below, avoid it at a price.)

**Normals too.** They take the cofactors of the blended matrix, as they do for rigid objects. So a joint may stretch
what hangs on it, and unevenly too. This is right as long as weights change
slowly from vertex to vertex, and what every program does.

**Weights must add up to 1.** Otherwise a vertex is pulled towards the origin of the
world, by 1 % of the way there if 1 % is missing. We keep them as whole numbers out of 65535 and give what
rounding leaves over to the heaviest. In our tests that moves no vertex by more than 0.01 mm.

**Everything in the world.** The new positions are in world space, and the object's own matrix is
the identity. (glTF demands it: the place of the node that carries the mesh does not count, only the
joints do.) What if the joints mirror the figure? Then its triangles are turned inside out. We
swap two corners of each when loading, and after that nobody has to think of it again.

**A box around something that bends.** To skip what is out of view, a box is needed that holds all
vertices, without looking at them. Each joint gets a box around the vertices that hang on it, once, when
the model is loaded. A blended vertex lies between the places its joints would put it at. So the box around
all the joints' boxes, each moved by its joint, holds it for certain.

**Search trees that stretch.** Rays find triangles through a [tree of
boxes](../03-first-rays/01-acceleration-structures.md). If the vertices move, the boxes
no longer fit. The tree can be **refitted**: it stays as it is, and only its boxes are stretched around the
triangles again. That is much quicker than building it. But the tree was made for another pose. The arm that
hung beside the body is now stretched out, and a box that once held both is mostly empty. Rays have to look
into it all the same. So each tree is built anew after 120 refits, two seconds: the oldest first,
and never more than 25 000 triangles in one frame, or one mesh if it alone is larger.

Figures of 4900 triangles each, on the RTX 2000 Ada, in ms (`cmake -DSKINS=1 -P
scripts/measure-moving.cmake`, 1920×1080 from 960×540). "Structures" are refits and builds, "paths" is
where a badly fitting structure would show:

| Figures | skins | structures: never anew | every 30 refits | every frame | paths: standing still | bent, every 30 |
|---|---|---|---|---|---|---|
| 1 | 0.006 | 0.096 | 0.093 | 0.180 | 0.47 | 0.46 |
| 10 | 0.014 | 0.112 | 0.108 | 0.328 | 0.68 | 0.70 |
| 50 | 0.048 | 0.308 | 0.319 | 0.506 | 0.97 | 1.20 |

So a figure costs about a tenth of a millisecond, and fifty less than half of one. Building anew every
30 refits costs nothing that shows in the median. Structures that were never built anew were not slower
to trace either. But that says little: these figures are simple columns that bend by 60° at most, and
200 frames are not even one full swing. A figure that ends far from its first pose would lose more, and
for it the builds are there. For a long time it was every 30 refits. Then [people](06-a-street-full-of-people.md) came, who
have nearly twice as many triangles each, and they were traced as quickly with 120. With 50 figures "every frame" is
only five of them per frame, because of the 25 000 triangles.

**Built quickly or built well?** Whoever builds a tree tells Vulkan which of the two matters more, rays that are fast or a build that is. For everything that rests the answer is rays: it is built once. We had given the same answer for what bends, without a thought.
Then somebody counted. In the lane, with one person, the refit took 0.10 ms, and in a street with 23 it took 0.17. So it is not the work that costs, but the steps that wait for each other, from the leaves of the tree to its root. A tree that was built quickly is also refitted quickly. On the RTX 3080:

| | built well | built quickly |
|---|---|---|
| refit of 1 person | 0.096 | 0.028 |
| refit of 23 people | 0.172 | 0.085 |
| paths in that street, where they are in view | 1.91 | 1.88 |

Vulkan says nothing about refits there, so another card may answer differently. (The table further up is older than this.) For the top level it changed nothing, neither the refit nor the rays.

**Is the picture the same?** Not to the last bit, and it is worth knowing why. A shadow ray stops at the first thing it finds, not at the nearest, and which one that is depends on the tree. Whether light arrives is the same. But the denoiser also asks how far away the obstacle was, and
[shadows on time](03-shadows-on-time.md) ask who it was. So in two of our 18 comparisons (`scripts/same-frames.cmake`) up to one pixel in a hundred was a little different, and none was brighter or darker on average.

**What must never happen.** Vulkan has rules for a refit: same number of triangles, same highest
vertex number, same flags, and only of something that was built. Because our vertices never change their
addresses, the first ones hold by themselves, and one check when loading is enough. The last one is
checked in every frame. So are the joints' matrices: a vertex that is "not a number" makes a triangle vanish,
which a refit does not allow. A skin with a useless matrix keeps its last pose.

**Shortcuts that have to stand back.** The [fast paths](../05-real-time/03-faster-paths.md) keep each
triangle in one piece, position included. For bent meshes that would be out of date after one frame. So nothing is
kept of them ([Lighter triangles](../07-large-worlds/05-lighter-triangles.md)), and whoever hits one looks at the vertices. A lamp that bends is not in the list of lamps and is
found by chance. In scenes without skins none of this is even part of the shaders.

## In our code

The shader, with everything it does for a vertex:

{{code: src/base/shaders/skin.slang#skin}}

Around it: who must be done before it writes, and who waits until it has.

{{code: src/base/skinning.cpp#record}}

Which trees are built anew in this frame:

{{code: src/base/accel_plan.cpp#choose-builds}}

And how a refit differs from a build: by one word and the old tree.

{{code: src/base/accel.cpp#accel-bend}}

The box:

{{code: src/base/moving.cpp#deformed-box}}

## Checking it

**An exact answer.** `tools/make_motion_scene` writes a test scene twice. `skin_scene.gltf` has columns with
joints: one bends, one is its mirror image, one is stretched unevenly and twists, and a flag with holes
waves on three joints. `skin_scene_posed.gltf` is the same scene after 1.3 seconds, an ordinary still
file whose vertices the tool has worked out itself in double precision. With the same random numbers both
must give the same picture. On the CPU they differ by 0.01 of 255 steps
(`path_cpu_skins_slow_as_posed`).

{{code: src/scenes/model/skin_tests.cmake#posed}}

**The shader against plain C++:** translated to C++ it puts all vertices exactly where the other one does,
over 300 frames in any order (`skin`). The same test looks after what is easily forgotten: that no word is written
that belongs to somebody else, that nothing has come from anywhere when time stands still, and that every
vertex is inside its box.

**The filters** must remember a bent surface as they do a rigid one. The number of frames in each pixel's
mean differs by 0.65 steps between two runs with other random numbers, and by 8.5 if the ways
are forgotten (`skins_cpu_frames_162`).

| N | Mistake | Noticed by |
|---|---|---|
| 160 | no inverse bind matrices | `skin`, `path_cpu_skins_break_160` |
| 161 | normals are not turned | `skin`, `path_cpu_skins_break_161` |
| 162 | the ways are forgotten | `skin`, `skins_cpu_frames_162` |
| 163 | trees are not refitted: rays see the first pose | `skins_gpu_rays_break_163` |
| 164 | boxes stay as they were loaded | `skin` |
| 165 | triangles in one piece are used as they were loaded | `path_cpu_skins_break_165` |
| 166 | one list of joints for all frames | `frames_in_flight`, `skins_gpu_flight_late_break_166` |

**Two frames at once.** While the GPU draws one frame, the CPU already writes the joints of the next. Each
frame therefore has a list of its own. If they shared one, it would go wrong only now and then: the skins are the
first thing the GPU does in a frame, so it has mostly read the list before it is overwritten. Two tests make "now and
then" into "always". `frames_in_flight` needs no GPU: it replaces the Vulkan functions with some that only write down what
they are asked to do, and looks at which list each frame is told to read and who waits for whom. And with `--late`
the program sends a frame to the GPU only when the next one is recorded. The picture must be the same to the
last bit.

{{code: src/scenes/model/skin_tests.cmake#in-flight}}

On the RTX 2000 Ada the compute pass, builds, refits, rays and path traced pictures passed all their
tests in the first run, with validation and in this order; DLSS and Ray Reconstruction passed later that
night.

## What went wrong

**Equal and wrong.** The first comparison of the bent scene with its exact answer was perfect: one pixel of
57 600 differed. In both pictures the columns were black. The tool had made them inside out, and since both
files came from the same tool, both had the same fault. A comparison only finds what is different. Somebody
has to look at the picture as well.

**Holes with two rims.** The first run on the GPU failed one test: frames in the mean, 31 steps off in one
tile. Enlarged, everything that bends was right. What differed were the rims of the round holes in the flag. The
rasterizer reads the picture with the holes filtered, the stand-in on the CPU does not, and each sees
the hole end at another pixel. That test now looks from above, where the flag is not in view; rays and
path traced pictures judge the flag.

**A small file with much to do.** Every placed object with a skin has vertices of its own. A file of a few hundred
bytes may claim a mesh of a million vertices, all zero, and place it forty times. Without skins that
is one mesh. With skins it would have been forty, several gigabytes. Nobody had thought of it until somebody
else found the same kind of hole in the [loading of animations](01-things-that-move.md). Now two million
vertices and 4096 parts are the limit, and whatever many skins share is read once.

**A joint that carries a lamp.** Joints are ordinary nodes, so one may carry an ordinary mesh: a sword in a
hand. The loader counted all joints among the things that move, because it needs their places. If
the figure itself was not in the scene, nothing moved, and the animation was thrown away again. But the
sword still said "I move". So nobody built a top level of the tree for good, because moving things get theirs in every
frame, and nobody built it in a frame, because the scene knew of nothing that moved. The GPU would have been
given no tree at all. A reader found it, no test had. Now an object moves only if a key moves it or
something it hangs on. The plan for the trees refuses a model that contradicts itself, and without a tree nothing is
drawn.

**Asking the same skin thirty thousand times.** The joints were marked once for every node with a skin. 30 000 nodes that
share a skin with 60 000 joints took 4.4 seconds to load, and now 0.04, because each skin is asked once.

**Nobody had looked at two frames at once.** The same reader put `joints[0]` where `joints[slot]` belongs, and
in a second try left out the wait before the vertices are written. All tests passed both times. The first idea,
to draw a scene once as usual and once with a pause after every frame, would have found the wrong list only
if the GPU happened to be slow. Now `frames_in_flight` fails for both.

**The second figure would have been bent twice.** If only one object uses a mesh, its vertices can be
used up; if there are two, each needs a copy. The first version made the copy for the second
object from the first one's vertices, which were bent already. It was found by reading, before the first test ran.

## Try it yourself

**1. What was forgotten?** Three columns and a flag bend in this scene. Run it with mistake 160 and without. One of the two matrices of each joint is missing. Which one, and why do things get *longer* and not simply end up in the wrong place?

    vkplay --model assets/models/skin_scene.gltf --camera 0,1.2,3.2,0,-5 --size 640x360 \
        --set renderer=0 --set time=1.3 --set break=160 --screenshot x.png

**2. How many joints for a wrist?** If one end of a limb twists against the other by the angle t, the middle keeps only cos(t/2) of its radius, since the blend goes along a straight line. A forearm twists by up to 180 degrees. Over how many equal steps must the twist be spread so that it gets nowhere thinner than 98 %?

### Answers

**1.** The inverse bind matrix, the one that asks how far a vertex is from its joint. The upper joint sits 80 cm above the foot. A vertex 1.2 m up is 40 cm away from it, but without that matrix it counts as 1.2 m away and is put 80 cm too high. The lower half hangs on the joint at the foot, where nothing is to be taken away, and stays. So the column is stretched between the two.

**2.** cos(t/2) = 0.98 allows 23 degrees for each step, so eight steps. With a single one nothing would be left in the middle. Animators call it the candy wrapper.

## Further reading

- Nadia Magnenat-Thalmann, Richard Laperrière and Daniel Thalmann, *Joint-Dependent Local Deformations for Hand Animation
  and Object Grasping*, 1988: where the weighted mean comes from
- Ladislav Kavan, Steven Collins, Jiří Žára and Carol O'Sullivan, *Skinning with Dual Quaternions*, 2007: bending without
  getting thinner
- The [glTF 2.0 specification](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html), sections on skins
