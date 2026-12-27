# Round things from few triangles

## Why

A ball in a renderer is not round. It is made of triangles, and it looks round because each corner has a [normal](../01-interactive-core/03-meshes.md) of the true ball, which the shader blends across the triangle. Brightness follows these normals smoothly from the lit side to the dark one.

A shadow ray knows nothing of that. It leaves from the flat triangle, and the triangle either sees the sun or does not. Where the sun only grazes the surface, whole triangles lie in their own shadow, next to others that are lit:

{{figure: figures/03-round.png}}

    vkplay --model assets/models/reference/round.gltf --size 640x480 \
        --camera -1.3,0.85,1.0,-46,-10 --set renderer=1 --set samples=256 \
        --set break=780 --screenshot before.png

(Without `--set break=780` it is the lower picture.) Every round thing has such a zone on its way from day to night. On a finely divided pot nobody sees it. On the jacket of somebody who walks through the town at noon, with triangles 4 centimetres wide, there are dark patches with straight edges, as large as a hand. On a face there is one below the eye.

{{figure: figures/03-round-jacket.png}}

(She is from Microsoft's Rocketbox library, MIT licence. To see her there, put a text file `people.txt` beside a copy of the town, with these lines: `cast downloaded/people/people.gltf`, `person one woman_skirt`, `from 31 0 -21.5 75`, `stands idle_waiting_02`. Then this, and once more with `--set round=0`:)

    vkplay --model <copy>/town_person.gltf --size 1920x1080 --frames 40 \
        --camera 28.75,1.05,-21.5,-90,-3 --set renderer=2 --set upscaler=3 --set quality=3 \
        --set time_of_day=11 --set day_speed=0 --set clouds=0 --set exposure=0.8 --set auto_exposure=1 \
        --set exposure_strength=0.5 --set people=1 --set time=3 --screenshot jacket.png

The fault is as old as shadow rays: it is called the *shadow terminator problem*, the terminator being the line between day and night on a moon.

## The idea

The normals describe a surface that is not there: a smooth one, which touches the triangle at its corners and bulges above it in between. So the ray to the sun starts from *that* surface.

{{diagram: diagrams/round-start.svg}}

It leaves in the same direction as before. Only its beginning moves outwards, by a few millimetres on a sleeve, by nothing at a corner, and by nothing on a wall, whose normals all agree with it. The triangles around are lower than the smooth surface as well, so they are no longer in the way. A tree, a hat or a nose still is.

## The details

**How far?** Nobody has the true surface, only its normals at three corners. But each corner tells something: the surface touches a plane there. If it curves away from the viewer everywhere, as a ball does, it lies below all three planes, so the lowest of the three at a place is a limit from above. That is the blue roof in the drawing. It is up to twice as high as the
ball itself, and that does no harm: a little too high is right, and a little too low is a dark triangle.

If the surface curves the other way at a corner, as in a fold, that plane dips below the other corners. It is first moved up until they are below it. And if the parabola through the three normals is higher than all that, it counts. This is how Cycles does it, Blender's path tracer, and Johannes Hanika has described the idea it rests on. We have added one limit: the
start never rises by more than the normals *differ* from corner to corner. A flat sheet whose three normals all lean the same way, so that it catches more light, is still flat.

**Which side of the horizon.** A triangle that the sun stands behind sends no ray at all ([Shadows by ray](03-shadows-by-ray.md#the-details)). In the drawing the sun stands 3 degrees behind the middle triangle, and still that part of the ball should be lit: the blended normal there has the sun 4 degrees above its horizon. So on a round triangle the blended normal decides, down to where
the sun stands 45 degrees behind.

**Three limits.** Lifting is a repair for one fault, and everywhere else it does harm. We first lifted every ray of every surface, and this is what came of it (each time as it was, lifted, and with the limits; the pictures are from that first version, and the program can no longer draw the middle ones):

{{figure: figures/03-round-wrong.png}}

(These pictures come from our first version. The program as it is today cannot lift every ray any more, so nobody can make them again; mistakes 781 and 782 show the two faults one at a time.)

- *Only rays to the sun.* Above, a box has got the normals of a ball. Its sides are flat, so the roof above them is a hand high, and near the floor it is below the floor. Rays that start down there see nothing but dark. Below is a coat at night with a narrow fold: the lifted start lies inside the other side of the fold. Light from the sky, from lamps and from walls comes from so many sides that no
  edges can be seen in it anyway.
- *No edges.* If a corner's normal leans away from the triangle by 45 degrees and more, somebody has shaded an edge round, and there is no round thing. From 35 degrees on the lift gets smaller.
- *Only where the sun grazes.* If it stands more than 30 degrees above the triangle, none of the neighbours can be in the way. From 14 degrees on the lift gets smaller, so that the shadow of a twig on a sleeve does not jump sideways where the limit is.

**Which things.** The question costs a little for every pixel, and most things need no answer. So it is decided when a scene is loaded: a mesh is *coarse* if over a quarter of its surface the smooth one lies more than 0.75 millimetres above the triangles. How we got there: balls of five sizes and five finenesses in a low sun, 1.5 metres away.

| sides of the ball | its radius | the smooth surface lies higher by up to | seen |
|---|---|---|---|
| 16 | 30 mm | 2.3 mm | no |
| 16 | 60 mm | 4.6 mm | yes |
| 24 | 60 mm | 2.0 mm | hardly |
| 24 | 120 mm | 4.1 mm | yes |
| 36 | 120 mm | 1.8 mm | no |
| 36 | 200 mm | 3.0 mm | hardly |
| 56 | 200 mm | 1.3 mm | no |

What counts is the height, not the size nor the number of sides: from 2 millimetres on it can be seen. A greatest height of 2 millimetres means 1.3 over a quarter of a ball. Faces get closer to us than balls, and the heads of our people have 0.8 to 1.1, hence the limit. The quarter keeps walls and floors out: they have rounded edges here and there, they fill most of a
picture, and we have not found the fault on any of them. And it is decided for the mesh and not by its distance, because otherwise shadows would change while one walks up to somebody.

**What bends.** The corners and their normals are read as the [joints](../06-moving-worlds/04-skins.md) have left them in this frame, so the lift follows the elbow. While somebody walks, their sleeves and legs cross all of these limits several times a second. We filmed four seconds of it from two metres away, before and after, and looked at the three moments at which the repaired
film changes most suddenly: nothing jumps there, because each limit fades.

## In our code

The arithmetic for the shaders, with the limits:

{{code: src/base/shaders/roundness.slang#rise}}

{{code: src/base/shaders/roundness.slang#towards-sun}}

Paths know which triangle they have hit, so the path tracer asks on the spot. With the [G-buffer](02-g-buffer.md) it is not so easy: there a pixel has a place and two normals, but not the number of its triangle. We tried to work the height out while the G-buffer is filled, and to do it in the shader that follows the paths. Both cost more than expected, 0.04 to 0.14 ms, and part of it even at
night, when the code is never used. It is there, and a shader's size and memory are paid for by [all its threads](../05-real-time/02-how-a-gpu-runs-a-shader.md). So it became a small pass of its own between the two. It looks only at pixels of coarse things that the sun grazes, finds their triangle again with a ray a millimetre long, and leaves a note. That takes 0.02 ms in the court, on the open land and in the town by day (RTX 3080, 960x540 enlarged to 1920x1080), and nothing at night:

{{code: src/base/shaders/find_rise.slang#find-rise}}

The note goes where there was room, into the fourth number of the image that holds the light of glowing things. Leaves and glass have been leaving notes there for a while. So now there is one place that knows what they all mean:

{{code: src/base/shaders/surface_mark.slang#surface-mark}}

Which meshes are coarse, on the processor:

{{code: src/base/roundness.h#coarse}}

And the reference path tracer has the same thing once more, in double precision and written in another way:

{{code: src/base/reference/scene.cpp#sun-start}}

## Checking it

A pillar with eight sides stands in the sun, far away from everything else. Nothing of it can throw a shadow on the rest of it, so its light is that of a round pillar, and that can be worked out with a pencil. Two of its sides matter, one 10 degrees turned away from the sun, the other 10 degrees towards it. The reference is right there to within 0.04 %, and with
its mistake 21 (nothing is round) it finds black.

{{code: src/base/reference/exact.cpp#round-probes}}

(`ctest -R reference_exact_round`.) The scene of the first figure is then a picture that all renderers have to agree on. It holds what the limits are for: the box with the normals of a ball, and beside pillar and box a lath each, whose shadow must not get lost. There are six mistakes:

- 780: nothing is round.
- 781: rays are lifted however high the sun stands. The shadow of the lath on the pillar becomes a broad wedge.
- 782: edges are taken for round things. The other lath has no shadow on the box any more.
- 783: only the parabola counts. The cloth, which bends one way along and the other across, gets its dark triangles back.
- 784: normals are not turned with their object.
- 785: normals that all lean the same way make a sheet round.

(The last but two and the last change so little of the picture that they hide in its noise. The next test finds them.)

`roundness_on_cpu` asks the arithmetic itself: on balls the start is never below the ball by more than a twentieth of the height, on flat triangles it stays where it was, shader and processor agree on 20,000 triangles, and nothing jumps where a limit begins. It also writes and reads every kind of note, as an image of 16-bit numbers keeps it.

## What went wrong

- **The picture of the finely divided jacket was black.** To see what is right we cut the triangles of a jacket into 36 each. The program that did it took normals from the file that are stored in bytes, and forgot to make them numbers between −1 and 1.
- **And then it was no truth either.** The people of our streets have normals that do not belong to their shape: at every tenth corner of the jacket they are off by more than 17 degrees. Our [folds](../06-moving-worlds/08-clothes-with-folds.md) moved the corners and left the normals alone on purpose. So a small dark piece stays at the lapel, and no start of a ray will cure that. It is a
  fault of the files.
- **Light got lost on the skirt.** At first the blended normal alone decided whether the sun is above the horizon. On triangles that lean the other way that switched lit places off. Now either of the two normals will do to send a ray.
- **The same pass, 0.25 ms apart.** Before the pass that prepares the pictures for [Ray Reconstruction](../05-real-time/07-ray-reconstruction.md) ours made the *paths* of the open land 0.25 ms slower; after it, it costs next to nothing there. The two do not touch the same things. We have measured it with five variants and do not know the reason.
- **The sun came from nowhere.** The program handed the shader the direction of the sun 40 bytes after the beginning, and the shader looked for it after 48, because three numbers that belong together must start at a multiple of 16. The picture looked nearly right, as it does when a repair for a few pixels does nothing. The validation layer said it in one sentence.
- **Notes in the wrong hands.** The first limits marked every mesh with one round corner. In the dyer's court those were all walls, and the pass took 0.05 ms for a scene in which we have not found the fault in eleven views. Since a quarter of the surface has to be round, it takes 0.02.

## Try it yourself

**1. The shadow of a lath.** Look for the narrow shadow on the pillar in the first figure. Then lift all rays to the sun:

    vkplay --model assets/models/reference/round.gltf --size 640x480 \
        --camera -1.3,0.85,1.0,-46,-10 --set renderer=1 --set samples=64 \
        --set break=781 --screenshot lath.png

What has become of it, and why is it narrow again with `--set break=0`?

**2. How coarse is it?** This prints for each part of a scene how high the smooth surface lies above the triangles, over a twentieth of it, a tenth, and so on:

    test_roundness look assets/models/showcase/showcase.gltf

Which of the court's walls are coarse? And what would be if a tenth of the surface were enough instead of a quarter?

**3. With a pencil.** A pillar of radius r has n sides. How far does the arc between two corners rise above the flat side? And how high is the point where the planes at the two corners meet? Try it for r = 0.3 m and n = 8, and compare with what the test `roundness_on_cpu` says about its pillar.

### Answers

**1.** It is a wedge now that reaches up to the lath. The rays start as if the pillar bulged out there by up to 5 cm, and that is where the lath stands. The sun is 27 degrees above this side of the pillar, so its neighbours can hardly shade it, and without the mistake a ray is lifted by a seventh of that.

**2.** None: all of them have 0.00 at 25 %. At 10 % seven of the ten large ones have more than 2 millimetres, because their edges are rounded, and would be coarse; those walls fill half of a picture. The walls of the pool are flat tiles and have 0 everywhere.

**3.** r (1 − cos(180°/n)) = 22.8 mm, and r / cos(180°/n) − r cos(180°/n) = 47.6 mm at the highest place. The test looks at the middle of each triangle, a third of the way from an edge, and finds 29.3 mm.

## Further reading

- Johannes Hanika, *Hacking the Shadow Terminator*, in *Ray Tracing Gems II*, chapter 4, 2021: moves the start to a surface that the planes at the corners describe. (We know it from those who build on it, not from the chapter itself.)
- Blender's source, `intern/cycles/kernel/light/sample.h`, the function `shadow_ray_smooth_surface_offset`: the limits from the three planes, by Mikhail Matrosov.
- Matt Jen-Yuan Chiang, Yining Karl Li and Brent Burley, *Taming the Shadow Terminator*, SIGGRAPH 2019 Talks: the same trouble with normal maps, for which there is another cure.
