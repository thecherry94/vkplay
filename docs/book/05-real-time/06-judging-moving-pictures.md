# Judging moving pictures

## Why

A person flew through the dyer's court with our [denoiser](05-denoising.md) and said it looked "like when you are mildly hallucinating". We had judged single pictures, and there all was well.

{{figure: figures/05-swim.png}}

(Frames 80 and 81 of the film `chance`, which is made [below](#in-our-code), in the court as it is today.)

What they had seen is not in any single picture. Noise that a filter has spread out is a faint patch, several pixels wide, a few steps of 255 too bright or too dark. Nobody would find it. In the next frame the patch is elsewhere, and the wall crawls. We call it **swim**.

So films have to be judged. But nobody can watch ten films after each change. A number is needed that says what a person would say. This chapter tells how we got one, where it was wrong, and what it still cannot do.

## The idea

Four questions, and each takes something away from the pile:

1. **What is wrong?** Film the same flight a second time as it ought to be, and subtract.
2. **Which of it changes, for an eye?** An eye follows what it looks at. What is wrong and sticks to a wall is a wrong wall, not a crawling one.
3. **How much of that does an eye see?** Not all changes are equal. Fine ones, fast ones and those in the dark hardly count.
4. **Does anybody notice?** That can only be asked of somebody who does not know what they are looking at.

The first three make a number, and a computer can work it out while nobody watches. The fourth decides. The number is there to spare people the question, not to replace them.

## The details

### Two ways to know what is wrong

**A film and the truth.** `tools/films/films.py` films a flight of one second, 60 frames, and has the reference path tracer calculate the same 60 frames with 1000 paths per pixel. That finds faults of every kind. It needs the graphics card, 13 minutes of an RTX 3080, and the truth
has to be made anew when a scene changes. It has some noise of its own as well.

**Two films and no truth.** Make the same film twice, with different random numbers. What differs is noise. From K such films one gets K − 1 independent numbers, and so also how far to trust them. That needs neither a truth nor a card (`realtime_on_cpu --noise`). But a fault that all films
share stays unseen. That includes noise, if its random numbers do not follow the seed: ours once did not in the [mirrors](11-mirrors.md#what-went-wrong), and by this measure the puddles were calm.

### Swim, the first number

The picture is averaged over blocks of 8×8 pixels, which removes fine grain and keeps patches. **Swim** is how much a block changes from one frame to the next beyond what is right, in steps of 255. It is simple, it needs no model of anything, and it sent us in the right
direction: it was swim that showed what lamps [chosen on purpose](08-choosing-lamps.md) are worth, 2.90 instead of 4.66 in the passage. The two ways to know what is wrong give different numbers, though,
and must not be compared with each other.

It has two faults. It looks at neighbouring frames only, and a patch that takes half a second to come and go hardly changes from one frame to the next. And it looks at a place on the screen. When the camera turns, the wall glides past that place, and a joint between two bricks
that is a little too bright changes the number in every frame, though it sticks to the wall and nobody would say that it crawls.

### Seen, the second

**Where is the eye?** It follows what it looks at. So every frame is first shifted to where things stand in the frame in the middle, for which one picture of distances is enough. What is wrong and sticks to a wall then stands still.

**How large, and how fast?** An eye does not see everything equally well. How well it does is measured with patterns of stripes that somebody just about sees: the **contrast sensitivity** is 1 divided by the weakest contrast at which half of all trials find them. It depends on how wide the stripes are, how
often a second they come and go, and how bright it is. The formula castleCSF puts eighteen such studies into one. The eye has a slow channel for what rests and a fast one for what flickers:

{{diagram: diagrams/eye-speeds.svg}}

So the difference between film and truth is taken apart into waves, over the picture and over the second, and each is multiplied by the sensitivity for its size, its speed and the light around it.

**How bright is it there?** The eye sees shares of the light, not steps of 255. The same three steps are twice as visible on a dark wall as on a bright one. But in the dark the eye is worse altogether.

**How large is a pixel?** That depends on the screen and on where one sits. We assume 24 inches at arm's length, 38 pixels to a degree.

**One number.** The squares of all waves are added up, and the root is taken. We call it **seen**. Its unit is what can just be seen: a flickering pattern that a person finds in half of all trials reads 1. It is the root of a mean of squares, so the worst places decide: one hundredth of the pixels holds 44 % of it.

### Why the two disagree

Here is the noise of one of our films, the passage of the court with our own denoiser, sorted by size and speed. The larger a dot, the more of the noise is of that kind. The darker the ground, the better the number hears it:

{{diagram: diagrams/film-noise.svg}}

Two thirds of the noise (of the squares, as always here) comes and goes less than once a second. That is what a filter leaves: it is a [mean of 32 frames](05-denoising.md#the-details), and such a mean is slow. Swim is nearly deaf there. Half of its number is made of changes faster than five a second, and of those an eye sees next to nothing:
they are one per cent of `seen`. The two numbers judge different films.

### How many films?

Noise is chance, and so is the number that measures it. Single films of the same thing scatter by 4 to 7 %. Two with lamps found by chance read 37.6 and 33.8. The mean of n films is off by a √n-th of that. If s is how far one film scatters, two settings that are each filmed n times differ by chance by

    error = s · √(2 / n)

To be sure of a difference d it should be at least twice the error, so n = 8 · (s / d)². With s = 5 %, a difference of 10 % takes two films of each, one of 5 % takes eight, and one of 2 % takes fifty. That is a good reason to leave small differences alone.

There is a way to save films: use the same random numbers before and after a change. Then most of the noise is the same in both, and what is left is the change. It works as long as the change does not disturb the order in which the numbers are drawn.

### Asking a person

A number that nobody has compared with people is a guess. And who knows which film is the new one, sees what they hope to see. So:

- **The order is drawn by chance** and written into a file. Whoever shows the film does not know it either.
- **The truth is among the clips**, and one that is certainly bad. If the truth is found faulty, the question was a bad one.
- **Ask what they see**, not whether they see it swim.
- **Show it as it will be looked at**: normal size, normal speed, a flight that somebody might take.

### The ceiling

The person for whom this renderer is made said what follows from all this: "Why do better than what I and all the other humans can perceive? Wasted effort and resources." A part of the picture is finished when nobody can tell it from the truth in a film at normal size and speed. What time is left goes
into speed, or into things that people do notice.

That turns the order of work round. Before building something against a fault, *film how the picture would look without it*. A perfect version may take minutes for each frame, that does not matter. Show it beside today's. If nobody can tell them apart, do not build it.

## In our code

The eye that follows:

{{code: tools/films/follow.py#follow}}

Its sensitivity, and the screen it looks at:

{{code: tools/films/eye.py#sensitivity}}

{{code: tools/films/eye.py#viewer}}

How visible the wrong changes are, pixel by pixel:

{{code: tools/films/eye.py#wrong-changes}}

Several films with different random numbers, turned into independent looks at the noise of one:

{{code: tools/films/noise.py#apart}}

The usual steps, for the passage of the court:

    films.py truth --clip gallery
    films.py film chance --clip gallery -- renderer=2 upscaler=2 quality=1 lights=0
    films.py film now --clip gallery -- renderer=2 upscaler=2 quality=1
    films.py judge chance now --clip gallery
    films.py map chance now --clip gallery

The last one draws where it is wrong:

{{figure: figures/05-seen.png}}

`spectrum.py` makes the table behind the diagram of sizes and speeds. For questions other than calm, such as light that comes late or trails behind things that move, there is `tools/measure/measure.py`.

## Checking it

**Films whose answer is known.** {{file: tools/films/test_eye.py}} calculates some, and no renderer is involved:

| What | Answer |
|---|---|
| a flickering pattern that somebody just about sees, five kinds | reads 1.000 |
| patches that creep over a wall, against the same ones flickering 30 times a second | 5.8 times as visible; by swim, one fiftieth |
| a wrong shadow that sticks to a wall while the camera walks past, and one that creeps over it | 0.4 and 24 |
| the same noise in steps of 255 on a dark wall and on a bright one | 2.0 times as visible |
| noise that reads 11.27 against the truth, told from four films without a truth | 11.1, 11.3 and 11.2 |

**Real films whose order is known.** A picture enlarged from more pixels has had more paths. A mean of 8 frames is noisier than one of 32. Lamps found by chance are noisier than lamps chosen on purpose. Both numbers for the
passage and for the shop in the [night lane](../05b-air-fire-water-glass/01-a-street-at-night.md), on an RTX 3080. All rows but the last are our denoiser with DLSS behind it. They are means of two films
with different random numbers, except for the lane's first and last two rows:

| | passage: swim | seen | lane: swim | seen |
|---|---|---|---|---|
| all pixels drawn, 1280×720 | 2.45 | 12.7 | 2.82 | 15.9 |
| 44 % of them, two thirds each way: *the usual* | 2.96 | 15.8 | 3.26 | 18.8 |
| 25 % of them | 3.31 | 28.6 | **3.11** | 29.7 |
| the usual, but a memory of 8 frames, not 32 | **2.87** | 18.2 | **3.17** | 20.8 |
| the usual, but lamps by chance | 4.64 | 35.7 | 4.11 | 33.9 |
| [Ray Reconstruction](07-ray-reconstruction.md), from 44 % | 1.82 | 11.5 | 1.97 | 15.0 |

Three times swim calls calmer what must be noisier (bold). Seen has all of them in the right order. That the difference is noise can be shown without a truth, too: two films with the long memory differ by 1.48 in swim and two with the short one by 1.57, almost the same; an eye sees 11.2 and 15.0.

The truth of this table had only 200 paths per pixel. Its own noise reads 8.0 in the passage and 10.9 in the lane, and
is in every row, as the root of the sum of squares. With 1000, the usual number, it would be 3.6 in the passage.

**A person.** The first blind test had six clips of the passage: five of the films in this table, and the truth.

| clip | seen | what the person said |
|---|---|---|
| the truth | | fine |
| Ray Reconstruction | 11.5 | fine |
| our denoiser, the usual | 15.8 | "random colored blinking lights" on the glazed tiles |
| a memory of 8 frames | 18.2 | the same |
| from 25 % of the pixels | 28.6 | the same |
| lamps by chance | 35.7 | the same |

So the limit of this person, in this place, lies between 11.5 and 15.8, and not at 1. The unit is that of a laboratory, where somebody stares at an even ground and knows what to look for.

The other tests agree:

| What was shown | What the person said |
|---|---|
| a walk through the lane, Ray Reconstruction at `quality` 1, 2, 3 and 4 | "All look fine" |
| close up, a face and a hammered vat, each at 1, 3 and 4 | of six clips one "is a little more blurry": the face at 4. The vat at 4 was not noticed |
| shadows [on time and late](../06-moving-worlds/03-shadows-on-time.md#what-went-wrong), side by side at half speed; the difference reads 6.9 | could not tell which was which |

What followed: Ray Reconstruction became the [standard](07-ray-reconstruction.md#checking-it), `quality=3` the usual setting, and the repaired shadows stayed switched off.

**What the number does not know.** It is one person and a few places. It does not know noise in the hue alone, although coloured specks were what the person named first. It does not know that a pattern hides noise, nor where people look. Things that move by themselves are not followed, nor is what glides past in a mirror.
And averages hide specks: a [calmer sun](08-choosing-lamps.md#checking-it) took a quarter off the number, and in the film we found no difference.

## What went wrong

**A yardstick for the screen, not for the wall.** We blamed swim for looking at neighbouring frames only, and
built a number with all speeds in it. In the passage it read 35.6, and it still found a memory of 8 frames calmer than one of 32
(34.8). The mistake was another one. The camera turns by 24 degrees in that second, so all that is wrong and sticks to
a wall passes by, and that was most of the number, of the old one as well: following the wall leaves 0.98 of a swim of 2.95,
and 15.8 of 35.6. Only then did the order come out right. Until then our films had measured first how wrong a wall was, and only then how much
it crawled.

**An answer from the wrong yardstick.** We asked what [perfect light](08-choosing-lamps.md#checking-it) would bring, and found that even 32 times the work leaves three quarters of the swimming. So noise was not to blame! We believed that for
a day, and looked for the fault elsewhere. Three things were wrong with it. Swim against the truth counts everything that glides over the screen, also a joint that is
always a little too bright, and with a moving camera that is most of it. It was called noise without ever having been compared
with a second film. Noise alone, counted by the same swim, does fall with 8 paths instead of one: from 0.79 to 0.47, and to 0.17 with 32 times
everything and a calm sun. And "everything" did not include the sun, which nobody noticed, because a comment in the tool said so and the table
did not. So: before asking how much a cure would help, ask whether the number falls to zero when the illness is gone.

**The film that should have come first.** Shadows of moving things were half missing after a quarter of a second. That is true, and it sounds terrible. It was repaired, at 0.37 ms a frame, before anybody had seen the two films side by side. [Nobody can tell them apart](../06-moving-worlds/03-shadows-on-time.md#what-went-wrong).

## Try it yourself

**1. Your own screen.** The number `seen` is made for 38 pixels to a degree. How many are they on the screen before you, from where you sit? A pixel is as wide as the picture divided by its columns, and one degree at the distance d is 0.0175 · d wide.
Will the same noise, as fine as the pixels, be more visible on your screen, or less?

**2. A shorter memory.** The program on the processor makes the same film twice with different random numbers, and prints three things about what differs: the noise of single pixels, how much a pixel changes from one picture to the next, and how much blocks of 8×8 pixels do (swim).
Which of them will grow if the denoiser remembers 8 frames instead of 32? Run it, and then with `--set denoise_frames=8` at the end. The camera rests. Each run takes well under a minute on two cores.

    realtime_on_cpu assets/models/showcase/showcase.gltf -4.3,1.6,-3.7,-125,-4 --fov 11 --size 96x48 \
        --frames 60 --noise 24 --set sun_azimuth=62 --set sun_elevation=40 --set sun_size=0.53 --set exposure=1.5

### Answers

**1.** A screen of 27 inches with 2560 columns is 60 cm wide, so a pixel is 0.23 mm. From 60 cm away a degree covers 10.5 mm, 45 pixels. With 3840 columns it is 67. The more there are, the finer is noise of the size of a pixel for the eye, and the worse it sees it: such noise is less visible. Patches of 8×8 pixels get smaller as well,
but they are large enough to be seen on all of these screens.

**2.** All three, but not alike: the noise of single pixels goes from 5.9 to 7.3 and that from picture to picture from 3.7 to 4.7, a quarter more. Swim goes from 0.52 to 0.94, nearly twice as much. The filter over neighbours takes away what single pixels do for themselves, whatever the memory is.
What whole blocks have in common only the memory can calm. (In the films above the camera turns and DLSS comes after the filter. There swim hardly noticed the short memory.)

## Further reading

- Maliha Ashraf, Rafał Mantiuk, Alexandre Chapiro and Sophie Wuerger, [castleCSF](https://www.cl.cam.ac.uk/~rkm38/pdfs/ashraf2024_castleCSF.pdf), Journal of Vision, 2024: how well the eye sees what, eighteen studies in one formula
- Rafał Mantiuk and others, [ColorVideoVDP](https://www.cl.cam.ac.uk/~rkm38/pdfs/mantiuk2024_ColorVideoVDP.pdf), SIGGRAPH 2024: the same formula in a complete model of the eye, with colour and with patterns that hide noise
- Andrew Watson, Albert Ahumada and Joyce Farrell, [The Window of Visibility](https://ntrs.nasa.gov/api/citations/19830025267/downloads/19830025267.pdf), NASA, 1983: which sizes and speeds can be seen at all, in one drawing
- Gyorgy Denes and Rafał Mantiuk, [Predicting visible flicker in temporally changing images](https://www.cl.cam.ac.uk/~rkm38/pdfs/denes2020flicker_model.pdf), 2020: a small measure for the difference between two frames
