# Acceleration structures

## Why

The rasterizer goes from triangles to pixels. A shadow needs the opposite
question: is there anything between this point and the sun? Asking every
triangle is hopeless. Our small test scene has 13 844 of them, and a
picture of 1920 × 1080 has two million pixels.

## The idea

Put boxes around the triangles, and larger boxes around those boxes. A
ray that misses a box misses everything in it, so a few dozen box tests
replace thousands of triangle tests.

{{diagram: diagrams/bounding-boxes.svg}}

Boxes within boxes form a tree, a **bounding volume hierarchy**. In the
drawing the ray meets five of seven boxes and so four of the eight
triangles never come into question. That saves little here, but a tree
grows slowly: twice as many triangles need only one more level.

The GPU has hardware that walks such a tree. Vulkan calls the tree an
*acceleration structure*; the driver builds it and does not tell us what it
looks like.

There are two levels. A **bottom-level** structure holds the triangles of
one mesh, in the mesh's own coordinates. The **top-level** structure holds
*instances*: "this mesh, placed here". A chair used forty times is stored
once.

A shader then sends a ray with a *ray query*: it starts a search, answers
questions while the search runs, and reads the result.

## The details

**Where rays are sent from.** So far shaders ran because something was
drawn, once per corner or once per covered pixel. A **compute shader** runs
without drawing: the program asks for a number of runs, each run learns its
own number and uses it to decide what to work on, say one pixel or one ray.
There is no fixed output either; it reads and writes buffers and images as
it likes. Asking for such runs is called a *dispatch*. The runs come in groups of a size written in the shader. Groups
of 8 × 8, one run per pixel, cover a picture of 1920 × 1080 with 240 × 135
groups. The test of this chapter sends its rays from a compute shader, and
from the [next chapter](02-g-buffer.md) on all light is calculated in one.

**From a hit to a material.** A hit reports three numbers: a number we
gave the instance, which part of the mesh, and which triangle of the
part. Our instance number is the position of the node's first entry in the
instance buffer. Adding the part gives the entry that was hit, which
says where the triangle's indices and vertices start and which material
it has. The instance number has 24 bits, a limit that is checked.

The hit also says where in the triangle it lies: how much the second and the
third corner weigh there, the first having the rest. These are its *barycentric
coordinates*. With them the shader blends normals and texture coordinates of the
three corners, which the rasterizer used to do for us.

**Holes.** A leaf is a square with a picture of a leaf. Solid parts are
marked *opaque* and the hardware settles them alone. For the others the
search stops and the shader looks at the picture. A pixel knows how
coarse a texture to read by comparing with its neighbours; a ray has none,
so the finest [level](../01-interactive-core/06-textures-and-mipmaps.md) is read.
([Faster paths](../05-real-time/03-faster-paths.md) finds a way to a coarser one.)

**Transforms.** Vulkan wants three rows of four numbers, GLM stores four
columns. The hardware moves the ray into the object's space, so it needs
the inverse of the transform. An object squashed to a plane has none, and
Vulkan forbids it. Such objects get a structure of their own, with the
vertices already in world coordinates and a transform that does nothing.
The same is done for nearly flat ones, thinner than about 1 : 7000.

**Front and back** are decided in the object's own space. A mirroring
transform therefore changes nothing: "front" is always the side that the
mesh's counter-clockwise winding faces. The rasterizer sees the winding
after the transform and must be told about mirroring. An object that was
baked *and* mirrored had its winding turned before the hardware saw it,
so it alone needs the flag that swaps front and back.

**Compaction.** The size of a structure is only known after it is built,
so the driver first asks for the worst case. Afterwards it reports the real
size, and we copy each structure into a buffer that just fits:

| Test scene, 16 structures | Built | Compacted |
|---|---|---|
| NVIDIA RTX 2000 Ada | 0.97 MiB | 0.43 MiB |
| Intel Arc | 1.86 MiB | 0.54 MiB |

The copies have new addresses. The top level must use those.

**Building side by side.** All bottom-level builds are recorded together
and may overlap in time. Each needs its own piece of working memory.
Pieces are handed out until 64 MiB are used, then a barrier lets the next
batch use the same memory again.

**Built once.** Nothing moves in this part, so all of this happens while the
scene is loaded. What changes when something does move is told in [Things that
move](../06-moving-worlds/01-things-that-move.md).

## In our code

Describing the triangles:

{{code: src/base/accel_plan.cpp#geometry}}

Placing the objects:

{{code: src/base/accel_plan.cpp#instances}}

When an object has to be baked:

{{code: src/base/accel_plan.cpp#needs-baking}}

Sharing out the working memory:

{{code: src/base/accel_plan.cpp#batches}}

Looking before leaping:

{{code: src/base/accel_plan.cpp#problems}}

Tracing, and the test for holes. (`kinds` and the masks above tell solid things
from [glass](../05b-air-fire-water-glass/07-glass.md), which came later. Why the search
counts its stops is told [below](#what-went-wrong).)

{{code: src/base/shaders/raytrace.slang#trace}}

{{code: src/base/shaders/raytrace.slang#alpha-test}}

What a GPU must be able to do:

{{code: src/base/gpu.cpp#ray-support}}

## Checking it

There are two tests, and the second only runs if the first passes.

`accel_plan` uses no GPU. It follows the description of the builds to
every single vertex, as Vulkan's rules say, and compares with where the
model has it. The largest difference is 0.5 micrometres. It also damages
the descriptions in many ways and expects each to be refused.

`gpu_accel` shoots rays, random ones and ones aimed at random points of every
object, and compares each answer with a search through all triangles on the
CPU in double precision. In a second round the rays end just before or just
behind what they hit in the first, or start just behind it. Besides the test
scene there is an awkward one: a mesh of five parts, two of them with
different holes, placed turned, mirrored, squashed, sheared, flattened, nearly
flattened and mirrored, and shrunk to nothing.

On both GPUs none of 112 586 rays was wrong. A ray that passes within 0.03 mm
of an edge, or meets a hole's border, may rightly be seen either way; these
are left out, 0.88 % of the rays in the first scene and 1.39 % in the second.
The test fails above 3 %. The rays were later split into portions (see [What
went wrong](#what-went-wrong)). Repeated after that on the NVIDIA GPU, the
test gave the same counts; the Intel numbers are from before.

    build/debug/test_accel_plan.exe
    build/debug/test_accel.exe NVIDIA

Code was broken on purpose to see whether the tests notice. Without a
GPU, eleven ways: transposed matrix, first vertex forgotten, index offset
counted in indices instead of bytes, wrong instance number, holes marked
solid, no baking, front and back not swapped where needed, swapped where
not needed, back faces skipped, baked objects reading the model's
vertices, and shared working memory. `accel_plan` failed each time. The
first four were also run on both GPUs, and `gpu_accel` failed each time.

## What went wrong

**The graphics driver timed out.** At 09:42 on 22 December Windows logged
graphics timeouts (LiveKernelEvent 141). A test with a deliberate mistake
was probably running at that moment: the index offset counted in indices
instead of bytes. That is the likely cause, not a proven one. The mistake
makes the GPU read indices from the wrong place, and with them possibly
vertices from outside the buffer. Validation reported 10 errors for it on
each GPU, and on the Intel GPU the run ended without a result for the
second scene. The program submitted the work all the same, and the
script went on to the next breakage. An earlier graphics error, at 09:00
the same day, coincided with damaged model files being sent to the GPU.

A CPU program that reads the wrong memory ends alone. A GPU that does so
can take every other program's picture with it. What changed:

- Everything a build points to is checked on the CPU first: ranges,
  offsets, alignment, overlapping working memory, and addresses of
  structures that are about to go.
- Commands that validation objects to while they are recorded are no
  longer submitted. This helps only in runs with validation switched on.

{{code: src/base/gpu.cpp#refuse-to-submit}}

- The test sends 1024 rays at a time, waits at most 3 seconds, prints
  the GPU time of each portion, and stops at the first sign of trouble.
- A ray may stop at masked parts at most 4096 times, and whoever sent it is
  told: such a ray has found nothing, but that is not the sky. That does not limit
  the search among solid triangles, which happens inside the hardware.
- Breakages that lead to wrong addresses are tried on the CPU only.

**A test that skipped too much.** The first version of the awkward scene
left out 10.93 % of its rays. A tenth of them were aimed at the object
shrunk to nothing, where every ray is close to an edge, and parts that
overlapped when flattened could not be told apart. The limit of 3 % found
it. The parts were moved, and nothing is aimed at the vanishing object.

**The first build takes seconds on Intel.** 45.9 s the very first time,
2.7 to 6.6 s in later runs, but 8 to 17 ms for the second scene of the
same run. In the one run that was timed in detail, 6.6 s went into
*recording* the commands, on the CPU. The driver's shader cache folder got
new files during those runs, so it is probably compiling its own building
programs at first use. That is a guess. On the NVIDIA GPU a build took 11
to 38 ms.

## Try it yourself

**1. Sixteen times the triangles.** `copies=16` puts the lane there sixteen times, with 5 million triangles instead of 318 000. How much longer will the rays take? (The pass `paths` belongs to part 5. It sends several rays from
each pixel, and hardly does anything else.) Guess, then run it with 1 and with 16:

    vkplay --model assets/models/night_alley/night_alley.gltf \
        --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0 \
        --camera 0.1,1.15,4.9,0,-4 --size 1920x1080 --frames 200 --set renderer=2 \
        --set upscaler=3 --set quality=3 --set copies=1 --benchmark x.json

### Answers

**1.** On an RTX 3080 1.51 ms instead of 1.28, 18 % more. A tree over sixteen times as many things is only four steps deeper, if each step halves them.

## Further reading

- Vulkan specification, chapters "Acceleration Structures" and "Ray Traversal"
- Khronos, "Ray Tracing In Vulkan": <https://www.khronos.org/blog/ray-tracing-in-vulkan>
- Tomas Möller and Ben Trumbore, "Fast, Minimum Storage Ray/Triangle Intersection", 1997: the
  test of one triangle, which the hardware does for us
