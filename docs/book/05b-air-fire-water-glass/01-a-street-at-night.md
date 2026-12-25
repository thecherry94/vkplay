# A street at night

## Why

This part is about what stands in the air and what light passes through: fog, steam, rain, fire, glass and
water. Most of it was built in one place, and that place comes first.

A renderer needs a scene that shows what it can do, and shows what it cannot.
Most scenes one can download answer neither question: they were made for sunlight,
or their licence forbids to publish a picture. For path tracing in real time the
interesting case is a street at night, just after rain. There is no sun to do the
work. Light comes from 87 lamps, counting a neon sign as one. Much of it arrives by
detours, and 34 % of the ground is a mirror.

So we built one: the umbrella mender's lane, 22 metres long, with a cross street and a
lit shop window behind it, written by a program of ours.

{{figure: figures/05-lane.png}}

    vkplay --model assets/models/night_alley/night_alley.gltf --camera 0.1,1.15,4.9,0,-4
        --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0 --set exposure=1.5
        --set bloom=0.05 --set renderer=2 --set upscaler=3 --set quality=1 --size 1280x720 --frames 120

(`assets/models/night_alley/poses.txt` has more places to stand.)

## The idea

**First decide what the eye finds.** The red sign, its mirror image in the puddle,
the moon over the water at the far end: these three lie on one line into the depth.
Everything else is there to lead to them, or to be discovered later. Between the
lights it stays dark. A street that is lit everywhere is a street by day.

**Two colours of light.** Lamps on the left and in the shops are warm, the far end
is cold. Where both meet on wet stone, each makes the other stronger.

**Water is geometry's cheapest gift.** A puddle costs no triangle. It is a place in
the ground's pictures where the roughness is low and the normal points straight up.

## The details

**Where a mirror image lies.** A sign hangs at height *s* and distance *D*; the
camera is at height *c*. Its mirror image lies on the ground at

    D · c / (c + s)

in front of the camera. Our red sign: *D* = 9.25 m, *s* = 4.12 m, *c* = 1.15 m, so
2.0 m ahead. A puddle has to be exactly there. This is why the largest hollow of
the lane is where it is, and not where chance would have put it.

**How strong it is.** Seen from above, a wet street mirrors 4 % in our material
formula, and nobody notices. The view onto that point is 60 degrees from the
vertical, which gives 7 %. From 34 cm above the ground, with the moon sign 25 m
away, it is 78 degrees and 33 %. Low cameras like wet streets.

The mirror image also has the better colour. A lantern that is 4.2 times as bright
as white fades to a pale orange on the screen, because the [tone
mapper](../02-real-scenes/04-hdr-and-tone-mapping.md) has no
brighter orange left. 7 % of it is well inside the range and stays deep orange.

**Two kinds of ground, nothing between.** The renderer [looks through
mirrors](../05-real-time/11-mirrors.md) up to a roughness of 0.1 as at a second view of the scene: sharp and
without noise. What is
rougher has to be found by chance and filtered. So the ground is either water
(roughness 0.05) or damp stone (0.32 and more), with a narrow border: 1.9 % of the
ground is neither. In between would be the worst of both: too blurred for a mirror,
too sharp for a filter.

**One picture for the whole ground.** Asphalt repeats well, puddles do not. The
lane's ground is one picture of 2048 x 4096 pixels: 2.7 mm per pixel across the lane,
5.4 mm along it. Along the lane fewer are enough, because the street is seen at a flat
angle: from 1.15 m above it, at 1920x1080, one pixel of the screen covers 5 mm of the
ground in that direction 2.3 m ahead, and 24 mm at 5 m.

**Lamps are triangles.** Everything that glows is made of triangles the renderer has
to choose among. A neon sign needs 1400 to 2500, a lit window two, and all of them
together 11 158. What counts besides their number is their size. A bare tube
close to a wall lights a narrow strip of it extremely brightly; one path per
pixel hits or misses it, and the wall [swims](../05-real-time/06-judging-moving-pictures.md#the-details). A frosted cover gives 70 % of the
light from more than twice the area, which is easier to find ([measured below](#checking-it)):

| lamp, 0.9 m long | glowing area | radiance |
|---|---|---|
| bare tube, 28 mm thick | 0.08 m² | 12 |
| frosted cover, 11 cm wide | 0.18 m² | 3.6 |

**Wires.** The picture is traced at 1280x720 and enlarged. At the bicycle, three
metres away, one pixel is 5 mm wide. The spokes of a real wheel, 2 mm thin, would be
there in one frame and gone in the next. Ours have 4.2 mm, and to make up for it there
are only 20 of them.

**Shapes that are not made of boxes.** The cat on the crates is a formula: rounded
bodies whose distances are blended where they touch. A grid is laid over it, every
cell the surface passes through gets one point, and neighbouring points are joined.
This method is called **surface nets**.

**A breath of wind.** The scene exists three times. In `night_alley.gltf` everything stands
still, so that pictures can be compared. In `night_alley_walker.gltf` [somebody
walks](../06-moving-worlds/05-somebody-walks.md) through it. `night_alley_moving.gltf` is the same lane with
keys, that is, places for given moments ([Things that
move](../06-moving-worlds/01-things-that-move.md)), for 41 things: umbrellas, the cloths of the bar and
the cart, lanterns with their tassels, strings of bulbs, and the cat's head and tail. They are quiet,
0.12 m/s at most; one should notice them only after a while.

Movement that repeats must not jump. The wind is a sum of sine curves, and each swings a whole
number of times in 24 seconds. So pose *and* speed at the end are those of the beginning. The
cat has its own clock, 31 seconds for the head and 23 for the tail; all three meet again only after
24 · 31 · 23 seconds, almost five hours.

**Lamps in the wind.** Each lantern swings about its own hook, by 4.8 degrees at most. Its tassel
does what the lantern does, a quarter of a second later and 1.7 times as far: as a second pendulum
below the first. A string of bulbs swings about the line between its ends, which stay where they are.

No part of a lamp gets further than 4.2 cm from its place. The renderer
[follows lamps that move](../06-moving-worlds/02-the-past-of-moving-things.md), but it worked out
which lamps are near a wall once, for the places in the file. So lamps may sway, not
travel. A few centimetres do little to the light on the walls. What one sees is the lantern
itself, and its mirror image in the puddle.

## In our code

The generator is a set of small files, one per kind of thing:

{{file: tools/night_alley/alley.h}}

Where water stands:

{{code: tools/night_alley/textures.cpp#wet-ground}}

And what that does to the roughness:

{{code: tools/night_alley/textures.cpp#two-kinds}}

From a distance formula to triangles:

{{code: tools/night_alley/common.cpp#surface-nets}}

How a thing sways in the wind:

{{code: tools/night_alley/wind.cpp#sways}}

And how something follows that hangs below it:

{{code: tools/night_alley/wind.cpp#follows}}

## Checking it

`check_night_alley` loads the finished file and shoots 426 800 rays from places
where a camera could be. None may escape but to the sky, none may see the back of a
surface. (A ray that slips through exactly at an edge proves nothing, so a back counts
only when a ray right beside it sees one too.) It looks for two surfaces in the same place, for cameras inside of things,
for umbrellas that touch anything but their rope,
walks along the flight in `flight.txt`, and looks at the ground:

{{code: tools/check_night_alley.cpp#check-water}}

Seven kinds of damage must be noticed (`night_alley_check_catches_*`): a missing house, a wall
inside out, a wall that is there twice, a picture of odd size, lamps three times as
bright, ground that is neither water nor stone, and an umbrella 30 cm too close to the next.

The file that moves has a check of its own. Lamps must keep their size and stay within 30 cm of
their place, nothing may be faster than 0.5 m/s, and at 48 moments no part of a thing may touch what it
does not touch at rest, neither things that stand still nor others that move. The most
important one is the seam, where a movement starts again:

{{code: tools/scene_checks.cpp#check-seam}}

Six kinds of damage prove it (`night_alley_moves_catches_*`): a lamp that wanders off by half a
metre, a lamp that grows, a last key that is missing, a wind eight times as fast, everything half
a metre too low, and two lanterns 20 cm apart.

None of this says whether the scene is beautiful. For that, `preview_model` draws it
on the CPU, and one has to look, name the weakest thing, change it, and look again.

In real time a frame of the lane at 1920x1080 took 13.8 ms on the RTX 2000 Ada with Ray Reconstruction from
1280x720, of which 6.1 ms were paths, and 13.2 ms with our own denoiser and DLSS. That was before it could rain there. Since then the paths have
[become lighter](../05-real-time/10-one-ray-for-all-lights.md#checking-it), and rain, glass and a walker have come in; what a frame takes today
is told in [A network that removes noise](../05-real-time/07-ray-reconstruction.md#checking-it).

**Is the cover worth it?** A test scene has nothing in it but a wall, a floor and one of the two lamps of the table above.
Two films of each with different random numbers, the camera at rest, RTX 3080, in steps of 255 on the wall:

| | noise of a pixel: tube | cover | swim: tube | cover |
|---|---|---|---|---|
| lamps found by chance, our denoiser and DLSS | 2.31 | 1.78 | 0.23 | 0.15 |
| [chosen on purpose](../05-real-time/08-choosing-lamps.md), the same | 0.80 | 0.70 | 0.05 | 0.04 |
| chosen on purpose, Ray Reconstruction | 0.39 | 0.34 | 0.04 | 0.04 |

Whoever finds lamps by chance gets a wall that swims a third less. Whoever aims at them, as we do today, hardly gains anything. The covers have stayed.

## What went wrong

**1648 places where two surfaces coincide.** That was the first run of the check. On a
picture one sees nothing of it; on the GPU such places flicker. Many were things that
stood exactly *on* something: a bottle on a counter, a box on the pavement. Now things
stand a little inside their support, or above it. Closer than 0.1 mm counts as the same
place.

{{code: tools/scene_checks.cpp#overlaps}}

**Pipes below the ground.** Two of those places made no sense: drainpipes met
themselves 6 and 12 cm below the ground. The curve ran through four points, one eight metres
up and three close together at the bend. A smooth curve through points so unevenly
spaced shoots past them. Long pieces now get extra points, closer together towards
the bend.

**Neon that turned white.** The first tubes had the colour of coral and looked white
on the screen: more than 20 times as bright as white, there is no coral left. Real cameras show
the colour in the glare around the tube, and ours had none when the sign was made (now it [has
one](../05-real-time/12-through-the-lens.md)). So the board behind
the letters glows as well, faintly and in deep red. The tubes may be white then; the sign
still is red.

**14 302 glowing triangles.** The first version had that many. The tiny buttons of the
vending machine alone had 2916 of them, because each was a box with rounded edges.

**Lanterns with fourteen corners.** Then we were too thrifty. A paper lantern is 33 cm wide, and it had fourteen sides, because each of its triangles is a lamp. Whoever stood before the food cart, three metres away, could count them. How many sides are enough is a matter of arithmetic: a circle of
radius *r* drawn with *n* sides is nowhere further off than r · (1 − cos(180° / n)). For a lantern with fourteen that is 4 mm, more than a pixel at three metres; with 24 it is 1.4 mm, less than half of one. The programs that make the lane and the town now give everything they turn, pots, poles, dials and drums, as many sides as that asks for: 1.5 mm in the
lane, 2.5 in the town, whose files must stay below 30 MB. What lies on roofs keeps what it had, and so does everything thinner than 12 cm. The lane got 1 % more triangles, and 23 % more of them glow.

**A dark corner.** The first pictures had the red sign, the puddle, and around them
nothing. The eye forgives darkness in the middle of a picture sooner than at its
edges, where it reads as "unfinished". Lamps just outside the picture
gave the bicycle, the posters and the crates an edge.

**Two umbrellas that hung from nothing.** Of the 17 umbrellas over the lane, two ended just below
their wire. Nobody had seen it. The check for collisions did: as soon as they swayed, their tips
touched a wire that they did not touch at rest. The tips are 6 mm longer now.

**Umbrellas inside of umbrellas.** That check compares with the state at rest, and so it had
to ask what touches at rest. The answer: four pairs of umbrellas passed into each other. They
are 1.05 m wide and hung 0.88 m apart. No picture had shown it, because one thin rim inside
another looks like one rim before another. Now they hang 1.04 m apart, and neighbours swing in
one rhythm. The check of the still scene looks at every umbrella since then: one rope, nothing
else. On its first run it found one more, which hung in the pole that carries the wires.

**A lantern was allowed to hit its beam.** The check for collisions excused whatever a thing
touches at rest. A lantern touches the roof it hangs from; so it could have swung into any rafter of
that roof. It did not, but nobody would have been told. Now each part is asked by itself: the cord
may touch the roof, the paper may not. The check also asked one way only, whether an edge
of the lantern cuts something. A thin rod can pass through the paper without touching one edge of it. Now
the edges of both are asked.

## Try it yourself

**1. Down on one knee.** The red sign hangs 9.25 m away at a height of 4.12 m. From 1.15 m above the ground its mirror image lies 2.0 m ahead. Where does it go if the camera is only 34 cm above the ground? Work it out, and how large the share of light is that the water returns there:
with x the cosine of the angle to the vertical, Schlick's formula says 0.04 + 0.96 (1 − x)⁵. Then look for the sign in this picture:

    vkplay --model assets/models/night_alley/night_alley.gltf \
        --environment assets/models/night_alley/night_sky.hdr --set sun_strength=0 \
        --camera 0.1,0.34,4.9,0,-20 --size 640x360 --frames 40 --set exposure=1.5 \
        --set renderer=2 --set upscaler=3 --set quality=1 --screenshot x.png

### Answers

**1.** 9.25 · 0.34 / (0.34 + 4.12) = 0.71 m, right before the knee, and there it is, a little below the middle of the picture, on the edge of a smaller puddle. The view goes down at 64 degrees from the vertical, x = 0.43, and the water returns 10 % instead of 7. A mirror image comes along with whoever looks. So a puddle is composed for one height of the eye.

## Further reading

- Sarah F. Frisken Gibson, *Constrained Elastic Surface Nets*, 1998: the method that
  turned the formula of a cat into triangles.
- Sébastien Lagarde, *Water drop*, a series of articles from 2012 and 2013 on how rain
  changes the look of materials.
- Poly Haven, https://polyhaven.com: the photographs behind the walls, all CC0. The list
  is in `assets/models/night_alley/SOURCES.md`.
