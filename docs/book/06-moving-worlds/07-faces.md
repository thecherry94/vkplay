# Faces that live

## Why

Since one can [walk](../09-in-the-world/01-on-foot.md) through our town, one meets the [people in its streets](06-a-street-full-of-people.md) at eye height, at a metre and a half. From there a face is 94 pixels wide and 137 high. That is
small on a screen, and still it is the first thing everybody looks at.

Whoever stood in our town was alive. Whoever walked there stared ahead like a mask and never blinked: the people of the library were recorded that way, and those are the ones that come close.

{{figure: figures/06-faces.png}}

    python3 tools/films/faces.py film today D --moments 4.5,5.3,6.2,6.8 -- break=620           (above)
    python3 tools/films/faces.py film looks D --moments 4.5,5.3,6.2,6.8 -- glances=1@330       (below)

(The people are from Microsoft's Rocketbox library, MIT licence.)

## The idea

**Borrow a face.** The library has recordings of people who only stand there for half a minute. They blink, glance aside, press their lips together. All bodies of a sex share one skeleton, and 28 of its 81 joints are in the face. So
whoever walks takes the legs from one recording and the face from another, as they already did with an arm that holds an umbrella.

**Everybody at another moment.** Eight people who borrow the same half minute must not blink at once. Each begins somewhere else in it.

**Somebody notices you.** That no recording can do. When the camera comes close, and in front of somebody, the eyes jump to it. The head follows a little later, and only a part of the way. After a second or two they have seen enough, and look where they
looked before. That is how strangers do it. Sociologists call it **civil inattention**: a short look says "I have seen you", and looking away says "I do not want anything from you".

{{diagram: diagrams/look-at-somebody.svg}}

## The details

**Which movements have a living face?** We do not keep a list. When the cast is loaded, each movement is [looked at thirty times a second](06-a-street-full-of-people.md#the-details) anyway, to find out where feet stand. The same look tells whether the lids ever
come together. If they do not, the face is as good as still, and a borrowed one is laid over it. All ways to walk are like that, and most turns.

**From one face to the other.** Somebody walks to the arcade and stands there for a while. While she stands she has a face of her own, and it belongs to what the head does: whoever looks around moves the eyes first. So between the borrowed face and her own there are 0.3 seconds
in which one becomes the other.

**How far apart?** Person number *n* begins at the place 0.618 · *n* of the recording, of which only what is behind the point counts. Of all numbers the [golden ratio](https://en.wikipedia.org/wiki/Low-discrepancy_sequence#Additive_recurrence) fills a
circle most evenly, however many people there are.

**When is somebody noticed?** If the camera is less than 4 metres away and not more than 50 degrees beside the direction of the face. It takes 0.1 to 0.7 seconds, or everybody would look up at the same line on the ground. The look lasts 1 to 1.8 seconds, and then you
are left alone for 6 to 14. How long exactly depends on who it is and how often they have looked, not on chance: the same film twice must be the same film.

Is that how strangers do it? Two sociologists filmed passers-by in Finland. Half of the looks lasted less than 60 milliseconds. Two steps, half a second, were still polite, and from a second on it was a stare. On a screen, where a face is as wide as a thumb, nobody would notice
60 milliseconds. So ours look longer than people do, at the border to what is polite.

**Eyes first.** An eye is the quickest thing on a body. A jump by 30 degrees takes a tenth of a second. The head weighs five kilograms, starts 0.2 seconds later and takes 0.8. Meanwhile the eyes turn back against it, so that the look stays where it is.
On the way back the same: first the eyes look ahead again, in a head that is still turned, and then the head comes after them.

**Limits.** Eyes turn by at most 30 degrees in the head. Of the way to you the head takes 65 per cent, less and less towards its limit of 35 degrees. Whoever walks past is looked after until they are 60 degrees to the side. Nobody looks over the shoulder.

**Lids.** When we look down, the upper lid comes along, or one would see white above the iris. In our heads a lid hangs on a joint at its edge. We turn that joint around the middle of the eyeball, by as much as the eye goes up or down. So it slides over the ball and never
cuts into it. The lower lid goes half as far. While the eyes are closed, both do.

**What it depends on.** Everything our people do follows from the clock. This follows from the clock and from the way of the camera, and so it needs a memory: when did the look begin, when will it end? The memory holds moments of the clock and nothing that counts pictures.
So the same clock and the same way make the same film. Where the clock stands, somebody who is just looking at you goes on looking at the place where you were. You walk around a statue.

**What it costs.** Nothing on the card: these joints were bent before. On the processor the poses of everybody in the town take 0.18 ms instead of 0.17. Noticing somebody takes a thousandth of a millisecond, and five while three people look.

**What would a better face bring?** Three things are said to give away a rendered face: eyes without a point of light, skin that shines like plastic, and no light below the skin. Each of them is days of work. So before we write any of it, we asked what one would see. Blender's Cycles is a
path tracer that takes as long as it likes. It got our town, our lamps, one of our people and our camera, and drew the same picture five times:

{{figure: figures/06-face-cycles.png}}

    blender --background --factory-startup -t 4 --python tools/people/cycles_face.py -- out/cycles clip=C       (or clip=B)

| changed | before the arcade at night (B) | with the low sun behind (C) |
|---|---|---|
| the front of the eye curved like a real one, 7.8 mm instead of 15.6 | 0.1 | 0.1 |
| two kinds of shine, 2.8 % instead of 4 | 2.9 | 2.3 |
| light that walks about below the skin | 4.0 | 4.0 |

The numbers are mean differences of the face in steps of 255. Side by side, and as large as in a film, nobody could tell the five pictures before the arcade apart. With the sun behind her one thing can be seen at once: light under the skin makes the ear glow red. The other two cannot be seen there either.
Nor could we see the curved eye at a stall among many small lamps (clip=S), where it had the best chance: two or three pixels changed. All this is true of pictures that stand still. Whether a point of light catches the eye when it moves, we have not looked.
What does catch the eye is the hair. It is painted on the head, and in the sun it shines like a bald one.

By the way, the first of these pictures had a mistake in it: the curved eye pointed into the head, and mirrored nothing. *That* one saw at any size, because both eyes were black. So it matters how bright an eye is. How sharp the point of light in it is matters less.

**Painted hair.** On the heads of the library hair is a photograph, glued to a skull. That is good enough at a metre and a half, if light treats it as hair. Ours treated it as everything else: a surface has its colour, and above it a clear skin that mirrors 4 per cent. On
a red apple nobody minds. But dark hair sends back 1 per cent of the light. With the eye on one side of a man's head and the sun on the other, each 45 degrees from the vertical, the mirror was 15 times as bright as the hair below it.

{{figure: figures/06-painted-hair.png}}

    python3 tools/films/faces.py film final C --moments 7.5,8,8.5,9

Real hair mirrors, too. But each hair is a thin round rod, and lies in the shade of a thousand others. What gets out is a faint shimmer, not the light of a polished ball.

So hair gets no skin that mirrors, as [a meadow far away](../05b-air-fire-water-glass/12-light-through-leaves.md) has none. That is one word in the material. The question is only *where there is hair*, because head, face and neck are one mesh with one picture. The tool that makes the cast looks at the photograph.
Two things give hair away. It is darker than the cheeks of the same face, or it is streaky in a place where no skin is: above the brows, behind the ears, on the chin of a man. Neither is enough alone. A neck in the shade is dark but smooth. Fair hair is as bright as skin.
And dark skin looks grainy in a photograph, so what counts as streaky is measured on the cheeks first.

A woollen cap is painted on a head as well. It is as streaky as hair, and with nothing that mirrors it became a black hole in the night. The tool is told who wears one: there everything above the eyes stays as it was.

**What it costs.** Our shader knew of things without such a skin already, together with leaves that light goes through. The first people with dull hair were drawn with that shader, and the paths in the long street took 0.12 ms longer at `quality=3`: each pixel looked up its material a second time and asked
whether light comes out on its far side. In a street nobody needs that. So where there is hair but no leaf, the shader reads one number from the picture of the visible surfaces and nothing else. That leaves 0.05 ms of 6.3, and 0.09 ms of 10.1 at `quality=1` (RTX 3080, 1920x1080, 21 people).

**A shader for hair?** There are beautiful formulas for the light on a strand, with one shimmer in the colour of the lamp and a second one in the colour of the hair, a little further along. Before we wrote one we let Cycles draw the heads with something close to it. On a painted skull it makes a bright ring around the crown, and
that looks like a polished ball again. A ring is right if there are strands with shade between them. We have a photograph, and the shimmer is in it already. A fringe of a thousand small cards with tufts of hair, around the outline of the head, was a little fuzzier than none if one held the two pictures side by side. We built neither.

## In our code

Joints that follow another recording:

{{code: src/base/people.cpp#loans}}

The numbers of a look:

{{code: src/base/glances.h#glance-numbers}}

When it begins and ends:

{{code: src/base/glances.cpp#notice}}

And what turns, by how much:

{{code: src/base/glances.cpp#look}}

Where a photograph shows hair:

{{code: tools/people/hair.cpp#hair-in}}

Whether it is right, on the processor, for everybody in a scene:

{{code: tools/check_people.cpp#living-faces}}

## Checking it

`check_people <scene>` follows all faces for as long as one likes. In the town, for 500 seconds:

- It takes the corners of the skin at the edges of both lids, before the pupil, and measures the gap. Open it is 5.7 to 9.3 mm wide. A blink counts if less than half a millimetre is left, and at the deepest point the edges overlap by 0.9 to 3.7 mm. Everybody blinks 12 to
  31 times a minute. People do so 17 times at rest and 26 in a conversation, and the one with 31 talks.
- No eye turns by more than 26 degrees as recorded, or 30 when somebody comes close.
- No two people blink in step: of ten blinks of somebody, less than one falls by chance within a tenth of a second of one of somebody else, and more than three are a mistake.
- Then somebody walks around each of them, once in seven seconds. They look at him 20 to 38 times, let go of him when he is 59 to 64 degrees to the side, and it never makes the head's speed change by more than 0.4 degrees from one picture to the next beyond what is in the recording.

`glances` tests the same with a face of nine joints, all of them askew: somebody passes, walks around, stares for three minutes, comes as a cat, flies past, stands behind; the clock stops, jumps back, or is no number. `people` tests what is borrowed, with a person of 18 joints. On the card,
`people_gpu_glance_late` wants the same picture when two frames are in flight. (Whoever has not fetched the people has only the two tests with made faces.)

To see it: `python3 tools/films/faces.py film <name>`, four films of ten seconds.

| N | Mistake | Noticed by |
|---|---|---|
| 620 | nobody borrows a face | `people`, `people_faces_break_620`: 0 blinks |
| 621 | all borrow the same moment | `people`, `people_faces_break_621`: 32 blinks of 32 in step |
| 622 | whoever is looked at is followed all around the head | `glances`, `people_faces_break_622`: over 100 degrees |
| 623 | the head goes with the eyes, as quickly | `glances`, `people_faces_break_623`: 12 degrees |
| 624 | eyes follow the camera although the clock stands | `glances` |
| 625 | lids stay when the eyes look down | `glances` |
| 627 | whatever is darker than the cheeks is hair | `people_hair`: a neck in the shade |
| 628 | all skin is as smooth in a picture as light skin | `people_hair`: a dark neck |
| 629 | hair mirrors like skin | `people_hair_break_629` |
| 630 | the number that says so is not read | `realtime_cpu_break_630`, `realtime_gpu_converges_break_630` |

## What went wrong

**The jump behind the back.** A man at a stall looked at the camera, let go of it, and turned round himself, because his script said so. While his head was still on its way back to the front, the camera went from his left side behind his back to his right. The place where the head was to come back
*from* went with it, and the head jumped by 10 degrees. The test with somebody who walks around never found that; following 21 people for 500 seconds did. Now a visitor who is more than 120 degrees to the side is gone, and the place where they were last stays.

**A limit is a jerk.** The head takes a part of the way, up to 35 degrees. We had simply cut it off there. But whoever looks around turns the head by up to 5 degrees from picture to picture, and when that ran against the limit it stopped from one picture to the next. Now it comes closer and closer
to the limit and never gets there. The worst change of speed went from 2.6 degrees a picture to 0.3.

**Looking aside for a second.** After a look the eyes went back to their place in the head at once, as they were recorded. But the head was still turned. So for nearly a second somebody stared at nothing beside you. No test had asked for that. We saw it when we drew the diagram above.

**Lids that were not there.** The first check found no lids, and said that they were 999999995904.0 mm apart. It had looked for corners that hang mostly on the joint of a lid. The lower lid in these heads hangs on it with a quarter of its weight.

**Dull is not dark.** The obvious cure for hair that shines is to make it rough. We gave it the greatest roughness there is, and it was still a grey ball. A rough surface mirrors as much light as a smooth one, only in all directions. With eye and sun 45 degrees from the vertical, its mirror was still
half as bright again as the hair, and three times as bright at 60 degrees. The mirror had to go, not the gloss.

**Everybody's eyelids are hair.** In the first version lids, nostrils and lips were hair as well: they are dark, and there is an edge next to them. Around the eyes there is none now, and none in the middle of a woman's face.

## Try it yourself

**1. Eight people and one recording.** A recording lasts 30 seconds, and person number n begins at the place 0.618 · n of it, of which only what is behind the point counts. Where do numbers 1 to 8 begin? How many seconds are between the two that are closest to each other? And what would you expect if all eight drew their beginning by chance?

### Answers

**1.** At 0.62, 0.24, 0.85, 0.47, 0.09, 0.71, 0.33 and 0.94. Put in order, the gaps are 0.09 and 0.15 and nothing else, so the closest two are 2.7 seconds apart. With chance the smallest of eight gaps is a 64th of the circle on average, half a second. A blink takes 0.3 seconds, so somewhere in the street two people would seem to do it together.

## Further reading

- Christine Looser and Thalia Wheatley, *The Tipping Point of Animacy: How, When, and Where We Perceive Life in a Face*, 2010: it is the eyes
- Sean Andrist, Tomislav Pejsa and others, *A Head-Eye Coordination Model for Animating Gaze Shifts of Virtual Characters*, 2012: how eyes and head share a turn
- Andrew Duchowski and others, *An Inverse-Linear Logistic Model of the Main Sequence*, 2017, with the numbers of Collewijn, 1988: how long an eye takes for a jump
- Ilkka Arminen and Anna Heino, *Civil Inattention: On the Sources of Relational Segregation*, 2023: how long strangers look at each other
- Laura Trutoiu and others, *Modeling and Animating Eye Blinks*, 2011
- Brian Karis, *Physically Based Hair Shading in Unreal*, 2016: the shimmers of a strand, for those who have strands
- Anna Rita Bentivoglio and others, *Analysis of Blink Rate Patterns in Normal Subjects*, 1997
