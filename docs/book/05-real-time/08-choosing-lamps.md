# Choosing lamps

## Why

A path goes where the surface sends it. If there is a lamp at the end, the
path brings light, otherwise it brings nothing. For a window that works. For
a neon tube two and a half centimetres thick on the far side of a courtyard it
does not: nearly all paths miss it, and the few that hit bring so much that
the picture sparkles.

The sun and the sky are chosen on purpose already, with a ray of their own
([Light from everywhere](../04-path-tracing/01-light-from-everywhere.md)).
This chapter does the same for everything else that glows.

## The idea

Make a list of all triangles that glow. At each surface pick a point on one
of them and send a ray there. If nothing is in the way, its light counts,
divided by the chance with which this point was picked.

{{figure: figures/05-aimed.png}}

Both pictures have 16 paths per pixel. The lamp is the white panel, and nothing
else gives light. On the left a path has to stumble upon it, and most pixels stay
black. The few that did find it are far too bright, so that the mean is right in
both. On the right every surface asks the panel itself.

    build/release/vkplay.exe --model assets/models/path_scene.gltf --camera 0,1.5,3.5,0,0 --size 960x540 --set renderer=1 --set bounces=16 --set samples=16 --set sun_strength=0 --set sky=0 --set exposure=4 --set lights=0 --screenshot shot.png

Three questions follow.

**Which lamp?** A strong one more often than a weak one, a large one more
often than a small one. So the chance is in proportion to **power**: area
times brightness.

**What if a bounce hits the lamp as well?** Then the same light is found in
two ways and would count twice. As with the sky, each way gets a weight, and the two
add up to 1: [multiple importance
sampling](../04-path-tracing/02-following-light.md#the-details).

**What if the lamp we picked is useless here,** far away or behind our back?
Look at several points before spending a ray on one. Looking costs a little
arithmetic, a ray costs a search through the scene. This is **resampled
importance sampling**, RIS for short.

## The details

**A table that chooses.** The dyer's court has 12 260 glowing triangles.
Choosing one in proportion to its power must not mean walking through a
list. An [alias table](../04-path-tracing/01-light-from-everywhere.md#the-details), as for the
bright parts of the sky, does it in one step, however long the list is.

{{diagram: diagrams/alias-table.svg}}

What a strong lamp has too much fills up the slots of the weak ones. Each slot is as likely as any other and
belongs to two lamps at most. One random number chooses the slot, and what is left of it chooses between the two.

**The area cancels.** A lamp is picked with chance `area × brightness / sum`,
and then a point on it with density `1 / area`. The product is
`brightness / sum`: the chance per square metre does not depend on how the
lamp is cut into triangles. It is the one number we store with each
triangle.

**From square metres to directions.** A bounce chooses *directions*, the
list chooses *points*. To weigh one against the other, both must be counted
in the same unit, chance per solid angle:

    p_direction = p_point · distance² / cos θ

where θ is the angle between the ray and the lamp's normal.

{{diagram: diagrams/lamp-angles.svg}}

**The weights.** With p for the list and q for the bounce, the power
heuristic gives the light found by the list p² / (p² + q²), and the light
found by a bounce q² / (p² + q²). For the second a ray that hits a triangle
must know that triangle's place in the list. A table with one number per
object is enough, because an object's triangles follow each other.

A smooth metal has a large q in the direction of the reflection, so there
the bounce counts. A rough wall has a small q everywhere, so there the list
counts. Nobody has to decide which kind of surface it is.

**Several candidates.** For each of N points x from the table, estimate what
it would bring if nothing were in the way:

    target(x) = brightness of (BRDF · cos · light)
    w(x) = target(x) / p(x)

Keep one of them, each in proportion to its w. What it brings is then
weighted by

    W = (sum of all w) / (N · target(kept))

and one ray finds out whether it is visible. The mean is right for any
target that is above zero wherever light can come from. So the target may be
sloppy, and ours is in two places: it uses a lamp's average colour instead of
reading its texture, and it takes the backs of closed lamps for a twentieth of
their light, because they are nearly always hidden.

With a single candidate there is nothing to choose, and the target cancels: W = 1 / p. The real-time paths leave it out there,
which made them [faster than one would think](10-one-ray-for-all-lights.md#the-details).

N candidates act somewhat like N tries, so in the weights p counts N times.
That too is allowed: any weights will do as long as the two add up to 1. It
took 6 % off the variance beside the neon sign and 2 % beside the vat (128
samples with each).

**Lamps with a picture.** The embers under the vat are one texture, bright
in some places and black in most. For the *choice* each triangle counts with
the average of the part of the texture it shows. For the *light* the texture
is read at the point. If the average misses a bright spot, that triangle is
never chosen, its weight for bounces becomes 1, and a bounce finds it as
before. More noise, the same mean.

**Awkward lamps.** The list is made from corners in world space, so stretched
and mirrored objects have their real area. Holes are asked for at the chosen
point. Every lamp shines from both sides, because that is how a bounce sees
it. Triangles without area stay in the list, so that places can be counted
off, with a chance of zero. Lamps on things that move stand at the end of the list, and their corners
[follow them](../06-moving-worlds/02-the-past-of-moving-things.md).
Lamps that leave their place, appear and vanish have a [list of their own](../06-moving-worlds/11-lamps-that-come-and-go.md).

**The last surface** chooses a lamp like all others. The weights assume that
the bounce is followed too, so the ray that leaves the last surface must still
count the lamp it hits, although nothing is reflected there any more.

**With one path per pixel** the same list serves the real-time paths
([One path per pixel](04-real-time-paths.md)). The surface in the pixel looked
at eight candidates when the numbers below were measured (four are enough today, [One ray for
all lights](10-one-ray-for-all-lights.md) says why), each later surface at one, and each sends one
ray. Two things are new. The lamp's light must be split into the diffuse and the
specular picture, each with its own part of the material formula, because the
filter treats them apart. And a path must know how many candidates the
surface it *left* has looked at. That number is part of the weight of a lamp
it finds, and it differs between the first surface and the others.

**Lamps under the sun.** From a hill one looks at a [town a kilometre away](../07-large-worlds/07-a-world-out-of-several-files.md). It has 600,000 glowing triangles, and each blade of grass on the hill asked for one of them, looked at four and sent a ray. All of them together could bring 0.009 to the hill, if nothing were in the way. The sun and the sky lay 5,600 on it.

One could leave the lamps out by day. But where is the border, and what does somebody see who crosses it at dusk? There is a way without a border: ask **seldom**, and let what is found count for all the times when nobody asked. Whoever asks once in sixteen times counts sixteenfold. On average that is the same light, and only its noise is larger. Here that is noise in something
nobody can see anyway.

How seldom, each place decides for itself. When the regions are made, the program adds up for each of them how much light all lamps together bring there. If that is less than a thousandth of the daylight, one asks with the chance that is the ratio of the two, but at least once in sixteen times:

    chance = max(light of all lamps / (daylight / 1000), 1/16),  at most 1

By night there is no daylight, so everybody asks. Then no random number is drawn for it either, or all that come after it would be others, and the picture would have other noise for no reason.

**Two shaders for one picture.** In a street by day this rule brings next to nothing, although hardly any lamp is to be noticed there. What costs time is not that somebody asks. It is that the shader *could* ask: it has to keep in mind what it needs for that, at every ray, whether it uses it or not ([How a GPU runs a shader](02-how-a-gpu-runs-a-shader.md)). Only a shader without that code is quicker.

There is one, and it is not wrong. Without the list a lamp is found when a path meets it by chance, as at the beginning of this chapter. That is right on average as well. It was noisy because a lamp in a dark room is hundreds of times as bright as all else. By day the brightest lamp of the town glows with 14, and a sunlit wall sends back some hundreds. A path that meets the lamp
brings *less* than one that meets the wall.

So by day both shaders go over the whole picture, one after the other, and each leaves the other's pixels alone. What lies under the open sky belongs to the one without the list. What lies deeper than a metre under a roof, in a room or an arcade, belongs to the one with it, because there lamps are what one sees by. Where the roofs are the map knows that was made for the [rain](../05b-air-fire-water-glass/04-rain.md).

Both are right on average, so between them there is no edge in the light, at most one in the noise. When does it start? As soon as daylight on the ground is 30 times what the brightest lamp glows with. Flames are the exception. No ray can hit them, so chance never finds them, and as long as something burns the old shader does all.

| by day, 1920x1080, `quality=3`, RTX 3080 | one shader | two |
|---|---|---|
| town, the walk along the long street | 6.51 ms | 6.07 |
| town, before the arcade | 6.15 ms | 5.75 |
| lane | 6.03 ms | 5.67 |
| meadow | 8.69 ms | 8.38 |
| edge of the town in the open land | 7.51 ms | 6.79 |

These are medians of three rounds, and a round alone may be 0.2 ms off. About 0.1 ms of the gain does not stand in the pass "paths" at all, but in "clouds". The clouds are sent off just before the paths and nobody waits for them, so both share the card, and how long the one takes depends on what the other leaves it. Why this shader leaves more was not looked into.

**To and fro.** Clouds pass, and at the hour of the threshold each of them may switch the second shader off and on again. That would be a fault to be seen, if one of the two were brighter or calmer than the other. It is harmless only because neither is. Both are right on average, and at 19:06, just above the threshold, a film along the street has a [noise](06-judging-moving-pictures.md) of 7.34 with one shader and 7.42 with
two, with 0.08 between one film and the next. Films in which the shader changes halfway are as calm as those in which it does not (2.41 in the street at noon, 2.69 before the arcade).

This is where the list matters most. A filter can calm noise, but not light
that one pixel in many meets by chance. That is what
[swims](06-judging-moving-pictures.md#the-details).

## In our code

What the GPU gets, 64 bytes for a triangle and 8 for a slot of the table:

{{code: src/base/light_list.h#entry}}

It is made when the model is loaded. If nothing glows, or more than a million
triangles do, there is no list and everything is as before:

{{code: src/base/light_list.cpp#build}}

Changing the unit, and choosing:

{{code: src/base/shaders/lights.slang#solid-angle}}

{{code: src/base/shaders/lights.slang#choose}}

The two halves that must fit together, the ray to the lamp and the weight of
a lamp that a bounce found. Both path tracers use them:

{{code: src/base/shaders/pathtrace.slang#lamps}}

The same for the real-time paths, where the surface in the pixel wants its
two kinds of light apart:

{{code: src/base/shaders/realtime_paths.slang#lamps}}

Who asks at all, by day:

{{code: src/base/shaders/lights.slang#seldom}}

{{code: src/base/light_list.h#noticed}}

Whose pixel is it?

{{code: src/base/shaders/realtime_paths.slang#two-shaders}}

If the second shader is wanted in the middle of a run, nobody waits for it:

{{code: src/base/realtime_paths.cpp#made-beside}}

`--set lights=0` goes back to finding lamps by chance, bit for bit the picture
of before. `--set light_candidates=8` is N. In real time the two numbers are
`rt_light_candidates` (4) and `rt_later_candidates` (1).

## Checking it

### Is it right?

**The list.** The GPU follows its numbers without asking, so they are checked
before it gets them: every number in its range, none of them infinite, and
the chance that the table *really* gives each lamp against the chance the
lamp *claims*. A wrong claim makes a wrong picture that looks right. The test
`light_list` also damages a list in 13 ways, and each must be noticed.

{{code: src/base/light_list.cpp#problem}}

**The mean.** The reference tracer on the CPU knows nothing of this list. A
new scene, `lamps`, has one lamp of each awkward kind: strong, stretched,
mirrored, with a picture, with holes, and a large dim one. Our shader, run on
the CPU, must agree with it, with the panel in a closed room, and with the
glowing squares and the sphere, whose light is known exactly.

{{code: src/scenes/model/light_tests.cmake#lamp-tests}}

That two pictures agree means little if they are noisy. So each comparison
must also be sharp enough to find 1 % too much or too little light in the
whole picture nine times in ten, or the test fails. With 1024 samples the
worst of them finds 0.59 %.

The same with light that is scattered only once or twice, where the last
surface matters most.

Four mistakes made on purpose must be caught, in both path tracers: lamps
counted fully in both ways, the cosine at the lamp forgotten, all lamps taken
for equally likely, and the division by N left out.

### What does it bring?

**The gain.** More rays for less noise is a gain only if the noise falls
faster than the rays grow. So what counts is variance times cost, as for the
[faster paths](03-faster-paths.md). Relative variance of one sample and rays per path,
in the dyer's court at 96x54, 8 bounces, 1024 samples, on the CPU, with the
brightest hundredth of the errors left out:

| Place | Lamps | Variance | Rays | Variance × rays |
|-------|-------|----------|------|-----------------|
| the vat over the fire | by chance | 58.8 | 8.0 | 1 |
| | 1 candidate | 7.1 | 11.1 | 1/6.0 |
| | 8 candidates | 5.3 | 11.5 | 1/7.6 |
| | 32 candidates | 5.1 | 11.6 | 1/8.1 |
| the neon sign | by chance | 57.4 | 8.0 | 1 |
| | 1 candidate | 6.2 | 11.4 | 1/6.6 |
| | 8 candidates | 4.1 | 11.7 | 1/9.7 |
| | 32 candidates | 3.7 | 11.7 | 1/10.7 |
| the court as a whole | by chance | 14.7 | 7.2 | 1 |
| | 1 candidate | 4.8 | 9.6 | 1/2.3 |
| | 8 candidates | 4.4 | 9.9 | 1/2.4 |

Rays are not all of the cost: looking at candidates takes time too. Counted in processor time
instead of rays, 8 candidates were about as good as 32, and we took 8.

Sponza has no lamps, so there is no list. The slow shader asks twice per
surface whether there is one, the fast one is compiled without the question.
The picture is the same bit for bit, with the same 6.23 rays.

On the GPU a look at a lamp is dearer: in real
time each candidate costs about 0.2 ms, and the whole pass "paths" went from 6.2 to 11.1 ms in
the passage. What to do about that fills a chapter of its own, [One ray for all lights](10-one-ray-for-all-lights.md).

The reference path tracer pays even more, because its paths touch up to eight surfaces and each looks for a lamp.
One sample per pixel at 1280×720 in the passage, time of its pass in ms:

| Candidates | none, by chance | 1 | 8 | 32 |
|---|---|---|---|---|
| the slow shader | 12.0 | 16.3 | 23.1 | 48.0 |
| the fast one | 6.2 | 10.6 | 19.1 | 40.1 |

In Sponza, without lamps, the slow shader takes 9.0 ms with `lights=0` and 9.5 with the question that is
answered "no" each time.

On the RTX 2000 Ada the tests with the labels `lamps_1_reference` and
`lamps_2_fast` pass.

**In real time.** The mean of 512 frames of single paths, unfiltered, is again
compared with the reference: 0.02 % off in `lamps`, 0.07 % with the panel, 0.02 %
with the squares. In `lamps` the noise of that mean falls from 0.149 to 0.063 %.
The four mistakes are 28 to 166 % off.

{{figure: figures/05-lamps.png}}

What a person sees is the picture after the filter, and in motion. Swim on four flights through the
court (`tools/films/films.py`, on the RTX 2000 Ada; the figure shows frame 80 of the first with our
filter, made again in the court of today):

| flight | our filter, by chance | chosen | Ray Reconstruction, by chance | chosen |
|---|---|---|---|---|
| the covered passage | 4.66 | 2.90 | 3.07 | 1.74 |
| past the vat | 1.80 | 1.23 | 1.21 | 0.83 |
| past the pool and the ewer | 3.75 | 3.58 | 2.56 | 2.34 |
| through the court | 2.06 | 1.96 | 1.50 | 1.43 |

The error of single pixels falls from 9.94 to 8.85 on average, and with Ray
Reconstruction from 7.92 to 6.66. The passage gains most: its only lights are a
neon sign, lanterns and coals.

### What would perfect light bring?

After this, the next step seemed clear:
[reservoirs](09-reservoirs.md) (the method is called ReSTIR, and RIS is its first building block), which pass good
samples on from frame to frame and from pixel to pixel. They are a lot of work and would cost about a millisecond. Before
building something that makes light calmer, one can find out what calmer light is
worth: take it from a computer that has time. The CPU version of the renderer
follows as many paths per pixel as we like, and hands their mean to the same
filter.

The answer in short: our own filter would gain from calmer light, though from calmer *bounces* and hardly from calmer lamps. With Ray
Reconstruction nobody sees the noise any more, so reservoirs were not built. The rest of this section is how we know.

We asked twice, and the [first answer was wrong](06-judging-moving-pictures.md#what-went-wrong). The first time each film was compared with the
truth, by [swim](06-judging-moving-pictures.md#the-details):

    realtime_on_cpu showcase.gltf <pose> --fov 11 --frames 24 --path move:0.02,0,0
        --paths 32 --truth 512

The second time two films with different random numbers were compared with each other, so that only noise is left,
and judged by what an eye sees that follows the wall (`seen`, 1 is just visible):

    realtime_on_cpu showcase.gltf -4.3,1.6,-3.7,-125,-4 --fov 11 --size 192x96 --frames 100
        --path move:-0.0029,0,0.0041 --set sun_azimuth=62 --set sun_elevation=40 --set sun_size=0.53
        --set exposure=1.5 --noise 60 --film out/now
    noise.py out/now

The passage of the court, camera moving. "8 lamps" means that the surface in the pixel chooses 8 times
instead of once, "8 bounces" that it sends 8 paths. In the last column the sun is calm as well: 32 rays to it, and no filter for it. (Lamps, bounces and
the sun apart needed switches in the shader that we did not keep; `--paths N` does all but the sun.)

| | first answer: swim | second: seen | seen, with a calm sun |
|---|---|---|---|
| as it is | 2.56 | 15.3 ± 0.3 | 11.4 |
| 8 lamps | 2.54 | 15.1 ± 0.3 | 10.7 |
| all light after the first bounce 8 times | | 14.5 ± 0.4 | 10.0 |
| 8 bounces | 2.18 | 12.3 ± 0.4 | 6.5 |
| 8 lamps and 8 bounces | 2.14 | 11.6 ± 0.5 | 5.2 |
| everything 32 times | 1.95 | | 3.6 |

Numbers with ± are the mean of 3 or 5 independent ones and its error, and the 11.4 is one of 3. The others of the second question are from two films only;
such single numbers scatter by 4 to 7 %.

- **Lamps are calm enough.** That part of the first answer stands. With 1, 8 and 32 candidates swim was 2.68, 2.56 and 2.54.
- **Bounces are not.** The first answer said that 32 times the work leaves three quarters of the swimming. In truth, and with the sun calm as well, it
  takes away three quarters of the noise that an eye sees.
- **The sun was forgotten.** Its soft edge on one shelf, one hundredth of the pixels, makes about half of the number (of the squares). `--paths N`
  never made it calmer, so the first table could not show it. Four rays instead of one, and six frames in the mean instead of up to 24, take the
  whole number from 15.3 to 12.9. With one ray and six frames it is 15.9.

*Where does the noise come from?* Films can also share all random numbers but those of one kind. Then they differ by the noise of that
kind alone. Share of the squares: the sun 48 %, where the first ray goes 47 %, all that happens after its first hit 18 %, the choice of
lamp and sky at the visible surface 8 %. (Together more than 100, because a path that goes elsewhere also meets something else.) So what calms the
light *behind* the first hit, like a store of light in the world, may save time, but takes away little of the noise.

*Can the first ray be aimed?* Epic's engine sends rays where last frame's light came from. We imitated it, with a better memory than a
game could have: for each 8×8 pixels the light from 64 directions, from 512 fresh paths. Half of the rays went there, the others where
the material sends them. It gained nothing: 12.1 instead of 11.4, with a calm sun. In the passage light comes from nearly everywhere, and the few strong
lamps are chosen on purpose already. We do not know whether finer directions would do better.

*And how much of what is seen is noise at all?* The films behind the table in [Judging moving pictures](06-judging-moving-pictures.md#checking-it), from the graphics card
and with a truth, can tell. What two films with different random numbers have in common is no noise. The noise of the truth itself is taken
out of `seen`, as squares:

| | seen | of it noise | the rest | swim | of it noise |
|---|---|---|---|---|---|
| passage | 13.6 | 11.2 | 7.7 | 2.95 | 1.48 |
| the shop in the night lane | 15.3 | 12.6 | 8.8 | 3.26 | 1.13 |

Two thirds of what an eye sees is noise (of the squares, as before). For swim it is a quarter and an eighth, because most of the rest sticks to the walls.

*Does a person see it?* In a [blind test](06-judging-moving-pictures.md#checking-it) one person called two clips of the passage fine, the truth and
Ray Reconstruction, and found blinking lights in all four with our own filter. On the scale of that chapter's table, in which the truth's noise is still contained, the limit lies between 11.5 and
15.8. Without all noise our filter would get to 7.7 there; Ray Reconstruction is at 8.3, both without the noise of the truth. But averages say nothing about specks. The sun shows how far apart the two can be: half of the
number, but in single pictures of a film of the whole passage (640×360) we found no difference with a calm sun. The specks on the tiles were there in both.

So we still have no reservoirs, but for another reason than before: whoever plays with Ray Reconstruction sees no crawling any more. For our own filter calmer bounces
would be worth the work, and reservoirs for bounced light are a way to them that we have not tried.

What this does not say: the second table is one small part of one view. The lane and the shop were not repeated with more paths.

### A cure for bright lamps behind walls

**Asked seldom by day.** Forced to ask once in sixteen times nearly everywhere (`rt_seldom_lamps=1000000`), a scene with sun, sky and lamps must still come out right. It does: against the reference no region of the picture is off by more than 1.9 standard errors, where 4.35 would be too much. If what is found does not count for the others (mistake 851), it is off by 135.
By night the lane and the town have the same bits, whether seldom asking is allowed or not.

On the RTX 3080, 960×540 paths, medians of three rounds:

| ms | always | seldom |
|---|---|---|
| the hill, paths | 3.73 | 3.10 |
| the hill, whole frame | 9.49 | 8.84 |

Without lamps in the shader (`lights=0`) the paths would take 2.61. So half of what lamps cost there is gone, and the rest is the price of a shader that knows how to ask. In the town that is nearly everything: in the long street by day the frame takes 6.29 ms, 6.08 if nearly everybody asks only once in sixteen times (`rt_seldom_lamps=100`), and 5.38 without lamps in the
shader. There this rule brings next to nothing, 6.23 ms.

Three films that differ in their random numbers alone tell how much noise [an eye sees](06-judging-moving-pictures.md): on the hill 5.12 with always asking and 5.13 with seldom.

A strong lamp that cannot be seen is chosen again and again, for nothing. Capcom reported in 2026 that in *Resident Evil Requiem* this made
a corridor beside a sunlit yard very noisy, and what helped: choose by a number that flattens, x / (1 + a·x), with x what the lamp would bring, measured against the exposure, and a = 16. The mean stays right,
since the weight pays for it. In our scenes it helps nobody. Noise of single pixels / swim in a still picture behind our own filter, on the processor, one pair of
films each:

| a | the passage | the lane |
|---|---|---|
| 0, as it is | 4.49 / 0.407 | 6.88 / 0.626 |
| 4 | 4.50 / 0.407 | 6.93 / 0.629 |
| 16 | 4.50 / 0.407 | 7.01 / 0.633 |
| 64 | 4.51 / 0.408 | 7.09 / 0.637 |

Flattening the target alone, before it is divided by p, is a little worse still. We guess that our tables per region do the same job before: they offer lamps that are close.
We stopped there, without the third place and without more films: Ray Reconstruction had just become the standard here, behind which nobody sees this noise.

## What went wrong

**The wrong culprit.** Somebody saw the [court swim](06-judging-moving-pictures.md#the-details), and we did
not ask where. We found the water of the pool full of crawling specks,
[repaired it](11-mirrors.md) and thought that was it. It was not:
the walls of the covered passage swam as well, and more visibly. Films
compared with the reference put a number on it: 4.52 before the repair of the
water, 4.66 after it. The filter was not at fault there either. The light itself was
found by chance. So: ask where exactly somebody saw it, and film that place before
and after.

**A lamp larger than the universe.** The chance per square metre is a 32-bit
number, and the first version refused lists in which it was not finite. The
test then offered a lamp 10³⁰ metres wide. Its chance per square metre rounds
to zero, which is finite: the table chose the lamp, and the lamp claimed that
this never happens. The check of the table noticed it, not the check of the
numbers, each of which was fine by itself. Now such a list is left out, with a
warning.

**A slot for a lamp without power.** In an alias table, rounding can leave a
few slots over at the end, and the usual advice is to let them choose
themselves. That is right for lamps with about one slot's worth of power. A
triangle without area must not get it: it would be chosen, and has no
normal. Such slots name the strongest lamp instead.

**Two wrongs that agreed.** The path tracer had a mistake from before: the ray
that left the last surface asked only for the sky, and a lamp it hit was
lost. While building the list we read that code, took it for a rule instead of
a mistake, and fitted our half to it: the last surface chose no lamp. Our test
compared the picture with the list to the one without, for 1, 2 and 3 bounces.
It passed, because both were too dark by the same amount. Against the reference, which shares no code with either, the
picture with one bounce fails at once, with a [z](../04-path-tracing/03-proving-it-right.md#the-details) of 66
where 4.35 is the limit.
After the repair z is 2.15 without the list and 2.76 with it. Now these tests
compare with the reference and no longer with each other.

**Looking at the back of the sign.** The neon tubes are closed, and about half
of their triangles face away from any point that looks at them. A bounce would
count such a back, so the first version offered it like a front: a candidate
that brings as much light as any other, and is always hidden. Leaving backs out
would be wrong for a lamp that is open at the back. Taking them for a twentieth
of their light is right for both, and took 11 % off the variance beside the
sign and 7 % beside the vat (128 samples with each).

**A test that met a lamp.** Five tests compare the path tracer with the
rasterizer, for direct sunlight only. When lamps were chosen on purpose, the one
in the room with a glowing square failed: 14 % of its pixels were a little too
bright. Nothing was wrong with the light. With one sample per pixel the square
had been met so rarely that nobody had noticed that it did not belong in this
comparison. The test now switches lamps off.

**A gain that grew with the samples.** The first table compared 1024 samples
without the list to 128 with it, because the noisier one seemed to need more.
It said that the noise beside the sign falls to 1/21. But in a short run most pixels never see a lamp,
and what never happened does not count as noise. Beside the vat, lamps found by
chance measure 15.3 with 48 samples and 58.8 with 1024. With 1024 on both sides the noise beside the
sign falls to 1/14.

**A switch that was always off.** The second shader of the day was built, its light compared with the reference on the processor, and all was right. It was about to be measured. One small test asked first whether the picture with it differs from the one without. It did not, not in a single bit. A later pass writes the number of the debug view into the same buffer, and it had always written four
numbers where two belong to it. The third was our switch. The program writes both before the card reads any of it, so there both shaders were sent off and the second one had nothing to do. Measured like that, the new way would have cost 0.08 ms and brought nothing, and we would have thrown it away.

Then it was measured, and all seven views took as long as before, to within 0.05 ms. This time the program itself had never chosen the second shader. It kept away from it wherever a file of flames and sparks was loaded, and the town has one, with a loose contact in it but no flame. And the limit was too high: 60 times the brightest lamp is more than remains when a cloud covers the sun, 659 in the lane at two in the afternoon. Now it asks for flames, the limit is 30 times, and
the log says which way is taken. The measurement reads that line and prints it beside each number.

## Try it yourself

**1. Which of the two ways counts?** A lamp of 1 m² hangs 2 m away and faces us. The list picks its points with a density of 1 per m², so in directions that is p = 1 · 2² / 1 = 4. How much does the list count, p² / (p² + q²), if the surface is a matt wall, whose bounces go there with q = 1/π?
How much for a metal that is so smooth that q = 50? And what changes with eight candidates?

**2. A mistake without a trace.** With `break=82` all lamps count as equally likely, though the table chooses them by their power. That is a wrong weight for every ray to a lamp. How will this room look, too bright, too dark or noisier? Run it, and then without `break`.

    vkplay --model assets/models/path_scene.gltf --camera 0,1.5,3.5,0,0 --size 640x360 --set renderer=1 \
        --set samples=64 --set sun_strength=0 --set sky=0 --set exposure=2 --set break=82 --screenshot x.png

**3. Seldom, but how seldom?** Lamps bring 2 to a place in the open where daylight brings 8,000. With which chance does one ask there? By how much is a single answer weighed? And at which strength of daylight does everybody ask again?

**4. Who gets this pixel?** It is noon in the town, and the brightest lamp glows with 14.1. Which of the two shaders lights the pavement, a shop's floor two metres behind the window, and the step half a metre under a balcony? And which one at a daylight of 400?

### Answers

**1.** For the wall 16 / (16 + 0.1) = 99.4 %: the ray to the lamp decides nearly alone. For the metal 16 / (16 + 2500) = 0.6 %: there the bounce does. With eight candidates p counts eight times, 32. The wall does not care, and for the metal the share of the list rises to 29 %.

**2.** Exactly as it should. The only lamp is a panel of two equal triangles, so they *are* equally likely. A test needs a scene in which the mistake matters. That is why `lamps` has a strong one, a weak one, a stretched one and one with a picture.

**3.** A thousandth of 8,000 is 8, and 2 / 8 = 0.25: every fourth time, and what is found counts four times. At a daylight of 2,000 the thousandth is 2, and from there down everybody asks. In June that is at about six in the evening.

**4.** Pavement: the one without the list, nothing is above it. The floor in the shop: the one with the list, since it lies in a room. The step: the one without. Half a metre under an edge most of the sky is still seen from there, and the border lies at one metre. At a daylight of 400 there is only one shader, for everything: 30 · 14.1 = 423, and that is more.


## Further reading

- J. Talbot, D. Cline, P. Egbert, *Importance Resampling for Global
  Illumination*, Eurographics Symposium on Rendering, 2005
- E. Veach, *Robust Monte Carlo Methods for Light Transport Simulation*,
  1997, chapter 9: the weights
- M. Pharr, W. Jakob, G. Humphreys, *Physically Based Rendering*, 4th
  edition: [light sampling](https://pbr-book.org/4ed/Light_Sources/Light_Sampling)
  and the [alias method](https://pbr-book.org/4ed/Sampling_Algorithms/The_Alias_Method)
- C. Wyman and others, [A Gentle Introduction to ReSTIR](https://intro-to-restir.cwyman.org/),
  2023: where RIS leads
- K. Nakamoto (Capcom), [Real-time path tracing in Resident Evil Requiem and PRAGMATA](https://www.docswell.com/s/CAPCOM_RandD/5VJ3LQ-RE2026-WEST-6),
  2026, in Japanese: bright lamps behind walls
