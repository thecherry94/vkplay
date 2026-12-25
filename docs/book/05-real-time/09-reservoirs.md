# Reservoirs

## Why

A pixel looks at four [lamps](08-choosing-lamps.md), keeps one, sends its ray, and forgets everything. The pixel beside it does the same, and in the next frame both begin anew. A million pixels ask nearly the same question sixty times a second, and none hears the answer of another.

In 2020 Benedikt Bitterli and others found how to pass on not the answer but the *choice*. The method is called **ReSTIR**, for spatiotemporal reservoir resampling. It was made for scenes with millions of lamps, later versions pass on bounced light and whole paths, and Cyberpunk 2077 and Resident Evil Requiem use it.

This renderer does not. We planned it, measured what it could bring at best, and left it. Both halves are worth knowing: how it works, and why somebody might still say no.

## The idea

Three steps, each on top of the one before.

**Choose by weight.** Look at several lamps, keep one of them by chance, the more likely the more light it promises, and let it speak for all. For that one need not remember those that were looked at. Two numbers besides the lamp are enough: how much all of them promised together, and how many they were. These three things are
a **reservoir**.

**Ask the past.** Two reservoirs can be poured together, and the result is the same as if one pixel had looked at all their lamps itself. So keep the reservoir, and add it to that of the next frame. After ten frames a pixel has looked at forty lamps, and still sends one ray.

**Ask the neighbours.** They have reservoirs too, and see nearly the same lamps. If each asks four others, and these have asked four others a frame ago, the numbers explode: after three frames five hundred looks stand behind one ray.

That is almost too good. The catch is in the word "same". If I have my lamp from my neighbour, we both have the same lamp, and when it is a bad one we are wrong together. A [filter](05-denoising.md) lives on neighbours who are wrong independently.

## The details

### One ray that speaks for many

An example that can be done by hand. A place on the floor sees four lamps. They are drawn by their power, which says nothing about how far away they are:

| lamp | chance to be drawn, p | light it brings, f | f / p |
|---|---|---|---|
| strong, far away | 1/2 | 1 | 2 |
| middling | 1/4 | 3 | 12 |
| weak, close by | 1/8 | 4 | 32 |
| behind the back | 1/8 | 0 | 0 |

The right answer is 1 + 3 + 4 + 0 = 8. If one lamp is drawn and its light divided by its chance, the mean is right, ½ · 2 + ¼ · 12 + ⅛ · 32 = 8. But a single try gives 2, 12, 32 or 0, and is off by 10.1 on average (the root of the mean square).

Now look at four, and let them be the strong one, the middling one, the strong one again and the weak one. Their weights f / p are 2, 12, 2 and 32, 48 together. Keep one, with a chance in proportion to its weight. What it brings is multiplied by

    W = (sum of all weights) / (number of looks · f of the one kept)

If the weak lamp is kept, that is 48 / (4 · 4) = 3, and its light becomes 4 · 3 = 12. If the middling one is kept, W is 48 / (4 · 3) = 4, and 3 · 4 is 12 again. Whichever is kept, the result is the mean of the four weights, as if four rays had been sent. The error is half as large, 5.05, for *one* ray.

What is not in the example is shadow. Whether a lamp is hidden nobody knows before the ray, so the weights are made of what a lamp promises, its light if nothing is in the way. The mean stays right as long as every lamp that can bring light promises something. But the noise of the shadows stays, however many lamps one looks at.

### Pouring together

A neighbour has looked at four lamps as well and found weights of 18 together. Both of us together have looked at eight, with 66. So the mean is 8.25, and to know it I do not need its lamps, only the one it has kept, its sum and its number. I keep mine with a chance of 48 in 66 and take its lamp otherwise.

One thing must be put right. What its lamp promises *me* is not what it promises my neighbour, since I stand elsewhere. So a reservoir that is handed on is weighed anew, by its own number of looks M, its W, and what its lamp promises here:

    weight here = M / (all M together) · (promise here) · W

For lamps that is all. For bounced light and whole paths one has to work out in addition how much wider or narrower the same thing looks from another place, and much of the work of later papers is about that.

### How long may the past count?

A reservoir that has looked at ten thousand lamps hardly notices four new ones. If a lamp goes out or somebody steps in the way, it goes on with what it had. So the number M is cut off, usually at twenty times that of a single frame.

### What a neighbour cannot know

The method sends a ray to the lamp that a pixel has just kept, *before* it is handed on. A hidden one is dropped, so that nobody inherits it, and with it goes much of the noise of the shadows. But if my neighbour stands in the shadow of a post and I do not, its reservoir will never hold the lamp that the post hides. Taken into mine as if it had looked fairly, it makes me too dark. This is **bias**: an
error that no number of frames takes away. The remedy is to ask, for the lamp that is kept, which of all those pixels could have chosen it, and to count only their looks. For that one has to know whether
the lamp is visible from their places, and that is a ray for each. So there are two versions of the method: one is right and costs rays, the other is quick and too dark around shadows.

### Wrong together

Each pixel asks its own past and two pixels beside it. Five frames ago is where the samples come from that two neighbours have today:

{{diagram: diagrams/reservoir-family.svg}}

Each of them can be followed back in 3 · 3 · 3 · 3 · 3 = 243 ways. But they lead to 19 pixels for the one and to 18 for the other, and 15 of those are the same. So two things are not what they seem.

*The number of looks is an illusion.* M adds up 243 reservoirs, though only 19 are different, and the older a sample is, the more ways lead to it. It crowds out the new ones.

*Two neighbours hardly differ.* If a poor sample wins, it wins in a whole patch. The error of the single pixel is smaller than before, and the error of the patch is not.

A denoiser takes the mean of many pixels and many frames. Independent errors cancel out there. Common ones do not, and they are of just the size and speed that an [eye sees best](06-judging-moving-pictures.md#the-details): patches that stay for some frames and move on.

### Why this renderer has none

**The lamps are calm already.** Before building anything we asked what perfect light would bring. The renderer on the CPU can follow as many paths as one likes and hand their mean to the same filter. Eight choices of a lamp instead of one, with a ray for each, changed the picture by next to nothing. And the tables of our [regions](10-one-ray-for-all-lights.md#the-details)
offer each place the lamps that are close, so a pixel need not find them out by itself.

**The bounces are not, but nobody sees it any more.** Eight bounce paths instead of one take a fifth off the noise that an eye sees behind our own filter, and more once the sun's soft edges are calm as well. Reservoirs for bounced light would go in that direction. But since then the picture is made by [Ray Reconstruction](07-ray-reconstruction.md), and
behind it a person saw nothing that crawls.

**They cost more than they could bring.** Estimated for the RTX 2000 Ada at 1280×720, from what others have published: 2 to 3.5 ms for a simple version with one neighbour, and 33 ms for the full method for whole paths. Three buffers of 48 bytes a pixel would take 127 MiB.

**And the network wants independent noise.** It can take samples that are shared for detail of the picture. Those who know best do not agree on what follows. NVIDIA's own path tracing sample switches its reservoirs off when Ray Reconstruction is on. Capcom ships both together for bounced light, because very noisy light made the network leave trails, and leaves them out for lamps because of their price.

We would look at it again if lamps moved, switched or came in thousands, so that a table made beforehand no longer finds the right one; if scenes were lit mostly by bounced light; or if our own filter became the standard again.

## In our code

There are no reservoirs in it. What stands in their place is the first of the three steps, a reservoir that is filled, used and forgotten within one pixel and one frame. `sum` and `best` are what one would have to keep:

{{code: src/base/shaders/lights.slang#choose}}

Instead of asking neighbours, a surface asks the table of the region it stands in, which has been made for all of them when the scene was loaded:

{{code: src/base/shaders/lights.slang#regions}}

The small world of this chapter is a program of its own, a floor of 128 pixels under 40 lamps:

{{file: tools/book/reservoirs.py}}

## Checking it

**On a floor under 40 lamps.** It is 12.8 metres long, and boards above it throw shadows. Every pixel sends one ray per frame to a lamp, and in the last row a second one. The camera and the lamps stand still. Errors in per cent of the mean light, root of the mean square, from three such floors with 640 frames each:

    python3 tools/book/reservoirs.py

| Each pixel looks at | one pixel, one frame | 16 pixels, one frame | one pixel, 32 frames | 16 pixels, 32 frames | mean light |
|---|---|---|---|---|---|
| one lamp | 145 | 36 | 26 | 6.4 | |
| **4 lamps** | 83 | 21 | 15 | **3.4** | |
| 32 lamps | 52 | 13 | 9.1 | 2.4 | |
| 4, and its own past | 47 | 12 | 38 | 9.7 | |
| 4, and 4 neighbours | 59 | 19 | 10 | 3.5 | |
| **4, its past and 4 neighbours** | 64 | 38 | 37 | **31** | |
| the same, the past counts for 4 frames at most | 52 | 18 | 14 | 7.5 | |
| 4 and its past, hidden lamps dropped at once | 13 | 3.3 | 10 | 2.7 | |
| 4, its past, 4 neighbours, hidden lamps dropped | 48 | 34 | 35 | 31 | −24 % |

The first column is what a single picture shows, and there every kind of reuse helps. The fourth is what a filter would leave. With the past and the neighbours together the patches are nine times as wrong as with four fresh looks. This is the same floor twice:

{{diagram: diagrams/reservoir-floor.svg}}

In the third strip the light looks calmer than in the first. In the fourth it is still wrong, and in the same places: for 32 frames the pixels have been telling each other the same thing.

The last two rows add what the original method does as well: a ray finds out at once whether the lamp is hidden that was just kept, and if it is, it is not handed on. With the pixel's own past alone that is the best row of all, as long as nothing moves. With neighbours whose shadows are others it loses a quarter of the light.

A real implementation does much against this: more neighbours chosen with care, new pairs in each frame, a limit on copies, corrected weights. The example has none of it. It shows what these remedies are for.

**In the renderer** the question was asked the other way round: not "what do reservoirs bring?" but "what would be the most they could?" The passage of the court, our own denoiser, camera moving:

| | swim against the truth | noise that an eye sees | the same, with a calm sun |
|---|---|---|---|
| as it is | 2.56 | 15.3 | 11.4 |
| 8 choices of a lamp instead of one | 2.54 | 15.1 | 10.7 |
| 8 bounce paths instead of one | 2.18 | 12.3 | 6.5 |

[Choosing lamps](08-choosing-lamps.md#checking-it) has the whole table, how it was measured, and what it does not say. In the night lane eight choices of a lamp changed swim from 2.74 to 2.73.

## What went wrong

**A plan before the question.** We read what there was and wrote down how to build it: ten steps, the bytes of a reservoir, the limits, the mistakes a test must catch (`docs/superpowers/research/restir-plan.md`). Only in the evening of that day, before the first step, did we measure what perfect lamp light would bring. That took the program for the CPU and some
time, and the answer was: next to nothing. That question belongs on the first page of a plan. In ours it stands above it, as a correction.

**The answer was right for lamps and wrong for bounces.** It was judged by a number that counts what sticks to the walls. [Judging moving pictures](06-judging-moving-pictures.md#what-went-wrong) tells how that came out a day later. The decision stood, for another reason.

**An example that was unfair.** The first version of the floor had no row in which hidden lamps are dropped. It said that asking the past always makes things worse behind a filter, 9.7 instead of 3.4. But that was the shadows: a pixel that has kept a hidden lamp stays black until chance brings it another. The method asks for the shadow first, and then the
past alone wins, with 2.7. An example that agrees with what one has decided anyway deserves a second look.

## Try it yourself

**1. Without a list.** Weights of 2, 12, 2 and 32 come one after the other, and nobody says how many there will be. You may remember one lamp and one number. With what chance must each new one take the place of the one you hold, so that at the end every lamp has been kept in proportion to its weight? Try it out for the second one.

**2. Too dark beside a shadow.** Two lamps are drawn equally often, p = 1/2 each. For me the first brings 10 and the second 2, so the right answer is 12. My neighbour stands behind a post: for them the first lamp is hidden, and dropped at once. Now each of us looks at one lamp, and I pour both reservoirs together
as if my neighbour had looked fairly. What do I get on average? And if a lamp is only divided by the number of looks that *could* have found it?

### Answers

**1.** With its weight divided by the sum of all so far, itself included. The second comes in with 12/14, survives the third with 14/16 and the fourth with 16/48. In the product everything cancels but 12/48, its share of the whole. That is why a reservoir needs the sum and not the list.

**2.** My own look brings 12 on average, my neighbour's only 2, since they never offer the first lamp. The mean of the two is 7 instead of 12. The first lamp could be found by one look only, so its share is divided by one and not by two: 10 again, and with the 2 of the other lamp, 12.

## Further reading

- Benedikt Bitterli and others, [Spatiotemporal Reservoir Resampling for Real-time Ray Tracing with Dynamic Direct Lighting](https://research.nvidia.com/labs/rtr/publication/bitterli2020spatiotemporal/), SIGGRAPH 2020: where it began
- Chris Wyman and others, [A Gentle Introduction to ReSTIR](https://intro-to-restir.cwyman.org/), SIGGRAPH course, 2023: the text to begin with, with the weights done properly and advice on how to build it without hidden faults
- Pawel Kozlowski and Giovanni De Francesco, [Cyberpunk 2077 RT: Overdrive, ReSTIR integration](https://intro-to-restir.cwyman.org/presentations/2023ReSTIR_Course_Cyberpunk_2077_Integration.pdf), in the same course: what it meant for a real game, and how reuse and denoiser do the same work twice
- Yaobin Ouyang and others, [ReSTIR GI](https://research.nvidia.com/publication/2021-06_restir-gi-path-resampling-real-time-path-tracing), 2021: the same for bounced light
- Daqi Lin, Markus Kettunen and Chris Wyman, [ReSTIR PT Enhanced](https://research.nvidia.com/labs/rtr/publication/lin2026restirptenhanced/), 2026: whole paths, and what is done against samples that are too much alike
- Benedikt Bitterli, [Correlations and Reuse for Fast and Accurate Physically Based Light Transport](https://digitalcommons.dartmouth.edu/dissertations/77), PhD thesis, 2022: how bias arises, step by step, and what stays wrong
