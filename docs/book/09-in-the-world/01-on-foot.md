# On foot

## Why

Until now one flew through our scenes like a ghost. That is how one looks at a model. One does not know how high a kerb is, how narrow the lane, or how far it is to the corner,
because nothing ever stands in the way.

This part of the book is about what is no picture. Its first chapter gives the camera feet: it stands on the ground, goes up kerbs and stairs, slides along walls, goes round
people, and falls where there is nothing below.

{{figure: figures/09-on-foot.png}}

    vkplay --model assets/models/town/town.gltf --walk assets/models/town/on_foot.txt --frames 439
        --size 1920x1080 --screenshot out/on-foot.png        (and the settings of scripts/show.sh town)

## The idea

**Ask the card.** To walk one has to know where the walls are. Games keep a second, simpler world for that: boxes and posts, made by hand or by a tool, in the memory of the
processor. We have none. But we have [trees of boxes](../03-first-rays/01-acceleration-structures.md) around every triangle of the scene, on the graphics card, and hardware that finds what a ray meets there.
They follow [whatever moves](../06-moving-worlds/01-things-that-move.md). So the program hands over a few hundred rays with each frame, and the card tells what they have hit.

That costs no memory and nothing before the first picture. A cat that gets up is a cat that gets up for the feet as well. And it is right in a way that a second world never is: what one sees is what one feels.

**The price is time.** While the card works on one frame, the program prepares the next. So an answer is two frames old when it can be read. In that time somebody who walks gets 5 centimetres further, somebody who runs 14.

This would be hard if the answers were distances. *The wall is 40 centimetres away* is wrong two frames later. But *there is wall at this place* stays right, however far one has gone on. So every answer is turned into a place in the world.
Only things that move really are somewhere else by then, by a few centimetres, and nobody notices that of a passer-by.

Mouse and keys do not wait for any of this. The camera moves in the frame in which a key is read. Only what is known is two frames old, never what is wanted.

**Rays like the fingers of a blind man.** Out to all sides, at five heights: these find walls. And down, from the height of the head, close to the body and further away: these find the ground, and everything one would bump into
with a hip, such as a table.

{{diagram: diagrams/walker-rays.svg}}

**The feet stand on an average.** A kerb is eleven centimetres high and has no slope at all. Whoever puts a camera on the ground below it gets a jump of eleven centimetres. The usual cure is to let the camera follow slowly. Then it is late
on every slope, and how late depends on the frame rate. We ask another question: not how high the ground is here, but how high it is around here, on average, within 30 centimetres. That turns a kerb into a ramp, and stairs into one long ramp. No time is involved, so
it is the same ramp at 30 and at 240 frames a second.

{{diagram: diagrams/kerb-ramp.svg}}

## The details

**What counts as ground?** The rays that fall are read from the feet to the outside, in each of 32 directions. A place that is at most 35 centimetres higher than the feet or the place before is ground. If it is higher, it is a wall. If it is lower by more
than 40, it is a hole, and what lies beyond the hole may be ground again. So one steps over a gap of a hand's breadth without noticing it, and a flight of stairs is ground all the way up, although its upper end is far above one's head. On the edge of a pile the average may lie far below the edge; his feet are never deeper in it than one step.

Slope and height of the average come from the same sum: a plane of least squares through all these places, the close ones counting more. The slope says how much slower he gets uphill. On a kerb he goes 1.3 metres a second instead of 1.6, for a moment. One hardly sees it, and it helps to believe in the kerb.

**Walls.** The body is a post, 30 centimetres around its middle. The camera's [near plane](../01-interactive-core/02-projection-reversed-z.md) lies 10 centimetres before the eye, but its corners are 15.5 away on a wide screen. So a wall never gets
into the picture's corner, and half of the distance is left for what is not known exactly.

Each hit is a point. If the next ray to the side has met the same flat surface, there is wall between the two points as well. After each small step the walker looks for the piece of wall that he is deepest in, and is moved out of it, square to the wall. Then he looks
again, up to six times. Of his speed he keeps what does not go against the wall. That is all there is to sliding: whoever walks towards a wall, but 40 degrees to one side, goes along it with 64 % of his speed.

The deepest one first: it is the piece right beside him. The first version took them in the order of the rays, and it began with pieces far to the side. They pushed him along the wall instead of away from it.

**Narrow places.** Between two walls that are closer together than he is wide, both push, and he goes nowhere. So he makes himself thin there, as one does: by up to 6 centimetres on each side, and only bit by bit. Through 50 centimetres he gets with some patience, through 45 he does not. Afterwards he is as wide as before. Whoever has fallen into a gap that he could not walk into, behind a counter for example, may be 3 centimetres thinner still, or he would never get out again.

**Edges.** A ray that falls onto a table knows how high the table is, but not where it begins. The edge is somewhere between this ray and the one before. So in the next frame one more ray goes out in that direction, a centimetre and a half below the height of the table top. It meets the edge itself.

**He remembers what he has touched.** A lamp post is found by every ray that goes its way. A spoke of a bicycle, a sleeve or the handle of a jug is found by one ray now and by none a step later, because the rays move along with him. Whoever pushes against such a thing is held up, gets on, is held up again. It looks as if he trembled. So he keeps up to 128 points of what was thin and close.
What stays where it is he remembers as long as it is within reach, and what can move for 0.15 seconds. If the same place is found again, a few millimetres to one side, the old one counts. What one touches must not move.

And somebody who has not moved for a quarter of a second is a wall like others, until he does.

**Trees move, too.** In [open land](../07-large-worlds/04-open-land.md) every trunk [rocks a little in the wind](../06-moving-worlds/10-wind-over-land.md). For the card such a thing moves. But nobody steps aside for a tree. So the card is told from which number on things can move by themselves, and what only sways stands before that number: it is wall, like a house. Its bark gives way by a few centimetres, slowly, and he goes along
with it.

**People are not walls.** Each ray gives two answers: the nearest thing that stays where it is, and, if it comes earlier, the nearest thing that can move. First those that move push, then the walls, so that the walls have the last word. Nobody can push the walker into one. If
somebody comes along who is stronger than the space that is left, he walks through the camera. That is bad, but he is a recording and cannot see us.

And people are soft at the edge. A wall stops whoever walks into it at once, as it should. But when somebody's elbow brushed past, the camera jumped aside by a centimetre and a half, in a single frame. So the last five centimetres before a person do not stop anybody. In them the walker makes room, as one does, within a tenth of a second: back, and to the side on which there is less of the other. If somebody comes straight on, to the right.

That is for somebody who is brushed. Whoever wants to get *past* somebody does more: they step aside. So as long as a key says where he wants to go, and a person is in that direction, he moves across his own way as well, at 0.4 of his speed. That is 1.7 metres per second for somebody who runs.

{{code: src/base/walker.cpp#make-room}}

**Falling.** It is a real fall, with 9.81 metres per second squared. A jump is 37 centimetres high. When the feet arrive, the eyes go on as fast as before, and a spring catches them, like knees:

    x(t) = (x₀ + (v₀ + 10 x₀) t) · e^(−10 t)

Here x is how far the eyes are from where they belong, x₀ how far they were when the feet arrived, and v₀ how fast they came. A spring with just enough friction not to swing has this solution. So it can be calculated for any length of a frame, and needs no small steps. After a jump the eyes dip by 10 centimetres.

**Two kind lies** that nearly every game tells. A jump still counts within 0.12 seconds *after* one has walked over the edge (coyote time, after a coyote in cartoons who only falls when he looks down), and if one has pressed the key within 0.12 seconds *before* landing. People press when they see the edge, and
that is a tenth of a second after it was there. Without the lies the key seems to fail now and then.

**Starting and stopping.** Speed follows the keys with a time constant of 0.09 seconds: 90 % of it after a fifth of a second. Less feels like a machine, more like ice. Here, too, the solution is known, for the speed and for the way, so nothing depends on the frame rate.

**What does a body feel?** Not everything that is there. One walks through falling leaves, through the cloth in the door of a bar, through washing. The material says so in the glTF file, with `"extras": {"soft": 1}`, as it says how much [water gets into it](../05b-air-fire-water-glass/05-wet.md). Without a word, whatever has holes is soft. Those are leaves, mostly. Panes of
[glass](../05b-air-fire-water-glass/08-glass.md) are walls. Water is not: one wades.

**Kneeling.** The first picture of the lane is taken from 1.15 metres, because puddles are beautiful from there. So whoever starts there kneels. The camera stays where it was put until the first key is pressed, and then he gets up. And if one can kneel, there may as well be a key for it. It also leads out from under a low shelf.
Whoever has got in under something low ducks by himself. But that does not count for climbing: a step is ground only if he could stand on it, or if the key is held.

**A last resort.** Whoever falls for more than four seconds has fallen out of the world, and is put back to where he stood before. And one key always switches to flying.

**Nothing bobs.** The head of somebody who walks goes up and down by four centimetres, and games have copied that for thirty years. But we do not notice it of ourselves, since our eyes and our sense of balance take it out. On a screen it is just a picture that shakes, and some people feel sick. So ours does not.

## In our code

What he is, and what he asks:

{{code: src/base/walker.h#body}}

{{code: src/base/walker.h#questions}}

What he makes of the answers:

{{code: src/base/walker.cpp#learn-ground}}

{{code: src/base/walker.cpp#learn-walls}}

The ramp:

{{code: src/base/walker.cpp#ramp}}

What he remembers:

{{code: src/base/walker.cpp#remember}}

Walls push:

{{code: src/base/walker.cpp#walls}}

A frame is one step, or several small ones:

{{code: src/base/walker.cpp#step}}

{{code: src/base/walker.cpp#sideways}}

{{code: src/base/walker.cpp#up-and-down}}

The card answers:

{{code: src/base/shaders/world_rays.slang#world-ray}}

{{code: src/base/world_rays.cpp#ask-the-card}}

And one frame, in this order:

{{code: src/base/app.cpp#on-foot}}

## Checking it

**Shapes with known answers.** To the walker it is all the same who answers. In `walker` a few formulas do, for blocks: a floor, kerbs, stairs, a wall at nine angles, corners, passages, a table, a rail, a post, low ceilings, a gap, hills, ledges, somebody who comes along.
Each is walked at 30, 60, 144 and 240 frames a second, with answers that are two frames old. How far apart do the four end?

| | centimetres |
|---|---|
| 6.4 m over a floor | 0.0 |
| over a kerb of 11 cm | 0.2 |
| up 12 stairs | 0.7 |
| along a wall, running, 32 m | 0.1 |
| round the edge of a wall | 1.8 |
| with a jump onto a table of 80 cm | 4.8 |

**Walks that nobody planned.** `check_walk` sends five walkers through a scene, on the processor, always to somewhere else, by chance but with the same chance each time. They run, jump and kneel when they do not get on. After every fourth frame it asks with rays of its own: is anything closer to the eyes than the near plane, three times in a row? Was there anything
between here and the last place? Is there ground above the feet? Is he still where he was three minutes ago? Does he tremble? What is closer than the *corners* of the near plane, 15.5 centimetres, is counted, but it is no mistake.

{{code: tools/check_walk.cpp#never}}

18 hours of this, six in each scene, are 64 kilometres and 6700 jumps. Nobody went through anything, stood in the ground, fell out of the world or was stuck for good. Fifteen times a second it looks whether something is closer to the eyes than the corners of the near plane. That happened in 62 of 972 000 looks, for a few frames each, and the closest was 4 centimetres away: thin rods, such as the one
that carries the cloth in the door of the bar, and the edges of awnings. They slip between the rays when somebody jumps past them. A walk of an hour per scene is a test (`walk_lane`, `walk_court`, `walk_town`), and so is the script of the film (`walk_by_script`).

Among people it is the same program with `people=1`, and with everybody's shape made anew for each frame. In half an hour somebody came closer than 40 centimetres to his eyes 66 times, and never closer than 22. Nobody walked through him.

And `check_walk <scene> people=1 into=60` holds "forwards" and runs straight at somebody, at places found by chance. It counts the seconds in which he is close, not yet past them, and slower than 2.5 metres per second.

And the script of the film, once on the card and once on the processor, both with all 21 people in the street: in 27 seconds, with three kerbs up, two down, a wall and four people who are in the way, the two cameras are at no moment further apart than 0.15 *millimetres*.

**The card against the processor.** `world_rays_gpu_lane` asks the card 29 400 rays from places in the lane, some of them in the middle of things, and the processor the same. 42 of them pass so close to an edge that a millimetre decides what they hit, and there each of the two may be right. One other did not agree. In the court all 29 400 did.

**Real keys.** `keys_selftest` opens the program on a virtual screen that nobody sees, and presses keys like a keyboard: walks, jumps, kneels, flies up, falls, looks around with the mouse. It is the first test of ours that goes all the way from the keyboard to the camera.

**The whole program** walks by a script: `--walk` takes the same file as `--flight`, but somebody presses the keys that take him there. The same script gives the same picture, bit for bit, also with people about.

| N | Mistake | Noticed by |
|---|---|---|
| 580 | an answer is a distance from where he is *now* | `walker`, `walk_lane_break_580` |
| 581 | his feet are on the highest point below them | `walker` |
| 582 | whoever touches a wall stops | `walker` |
| 583 | speed grows by the same share in every frame | `walker` |
| 584 | people have the last word, not walls | `walker` |
| 585 | no rays from above | `walker`, `walk_lane_break_585` |
| 586 | the eyes stop with the feet | `walker` |
| 587 | whoever falls out of the world goes on falling | `walker` |
| 588 | panes are air | `world_rays_gpu_lane_break_588` |
| 589 | leaves and cloth are walls | `world_rays_gpu_*_break_589`, `on_foot_gpu_bar_break_589` |
| 913 | he only slides along whoever is in his way | `walk_into_people_break_913` |
| 549 | a tree that rocks in the wind is somebody who comes along | `world_rays_gpu_meadow_break_549` |

**What it costs.** On the RTX 3080, in the long street with 21 people about, the 490 rays take 0.014 milliseconds of a frame of 6.6, whatever the size of the picture. They run beside the paths, so the frame gets longer by about as much; three runs with and
three without differ by more than that among themselves. The processor needs 0.03 milliseconds for all of the arithmetic. The buffers have 64 kilobytes. Whoever flies, or takes a picture, pays nothing: no ray is sent. In [open land](../07-large-worlds/04-open-land.md), among 150,000 objects, the pass takes 0.05 milliseconds, and still a frame on foot is as long as one that flies the same way.

## What went wrong

**The wall that somebody hid.** At first a ray gave one answer, the nearest thing. A test lets somebody walk into the walker, who has his back to a wall, and he was pushed right into it, for one centimetre after the other. When the two bodies overlap, every ray ends at the inside of the *other* body. The wall behind it is
not seen any more, and what is not seen does not push. Hence the two answers.

**Up through the awning.** In the first hour of walks through the town somebody stood on sacks before a shop, went up a last hand's breadth, and in a tenth of a second was on top of the awning above him. The ray that falls in the middle started at the height of his head, which was now *above* the cloth. It fell onto the awning, and that was the
ground: 1.70 metres higher. All other rays were checked for such steps. This one was not, because it had seemed too simple to go wrong.

**One jump and never again.** A walker had jumped onto a counter in a shop and from there into the gap behind it, which was narrower than he. Both walls pushed, the rule said *not where it gets worse*, and everywhere it got a little worse. Now a move is allowed if it does not get worse than it is *already*. Another sat under a shelf, where he
had arrived in the middle of a jump, and could not leave because standing he was too tall. That one gave us the key for kneeling.

**Pushed down the street.** The test with somebody who walks into the walker had passed from the first day. Then half an hour among the people of the town, and twice somebody walked right through his eyes. They had come from behind, exactly in his line, and a little faster than a wall may push. The test had known one speed, and had let that person pass ten centimetres beside
him. What is more, whoever came slowly enough did not pass at all, but pushed him along before him like a trolley. So now he steps aside, and the test has three speeds, three lines, and somebody who stands or walks.

**Face to face for seven seconds.** People in the town had learned to [step aside](../06-moving-worlds/09-somebody-in-the-way.md), and a check said so: at 587 places nobody stood face to face for longer than 1.6 seconds. Then we made a film of somebody who runs down the street, and for its first seven seconds it shows a man in a suit. He stops, as one does. He steps
to his left. But the walker gives way to his own right, which is the same side. Then both try the other one.

The check could not see that. It pushed a *point* against people, and a point does not give way. Only with the real walker there were two to dance. And they danced so long because the walker hardly gave way at all: only as far as his five soft centimetres were pressed in, which is a few centimetres a second. With people who take no notice of him it was no better, only
nobody had asked. Running straight at somebody at 114 places in the town, he was held up for so long:

| seconds | in the mean | 9 of 10 | at most |
|---|---|---|---|
| people take no notice | 0.75 | 1.97 | 9.2 |
| the same, and he steps aside | 0.16 | 0.30 | 2.2 |
| people step aside | 0.34 | 0.90 | 9.3 |
| the same, and he does, too | 0.09 | 0.20 | 2.3 |

Three other repairs came first, and none of them stayed. He kept to the side that he had chosen: at 38 places that took a third off the mean, at 114 nothing. Whoever stands was no longer a wall to him: on its own it helped a little, beside the step nothing. People never stepped to the side that he was on: not one number changed. If we had stopped at 38 places, the first of them
would be in the engine today.

**A rubber band.** Half way up the iron stairs of the lane somebody stood still, although nothing touched him. Every other frame he went two centimetres forward and was thrown back. A ray from above had found something at a distance of 30 centimetres, just as much as he needs. But it only knows that the thing begins somewhere *before* that place. Taken at its word it pushed him back to where he had
been when he asked. Now such an answer may stop him, but it cannot move him.

**Trembling.** That was one spot, and we took it for the only one. All checks passed: nobody went through anything. Then one of them failed at a crate, and the list of places beside it read like a seismograph: three centimetres to the left, two to the right, thirty times a second. None of our checks had asked for that. When one did, it found 1200 frames in three hours of walking
in which somebody went back and forth for the sixth time within a second. A person at the keys would have found it in a minute. There were five causes: thin things that rays miss, jars whose round side is found a centimetre further on each time, a crate that was *ground* or *wall* depending on how high he stood on the ramp in front of it, knees that are slimmer than shoulders from one millimetre to the
next, and somebody's sleeve. In 18 hours of the walker of today there are 330 such frames, where somebody is wedged in between crooked things and goes on pushing.

**Up through the ceiling, by six centimetres at a time.** In a niche between two houses somebody stood for three minutes and could not get out, so he learned to make himself thin. The next long walks were the worst of all: somebody was 1.80 metres above the street, with his head in the concrete.
Our first explanation was that he ducks: whoever ducks is less tall, whoever is less tall has room on the next step, and there he ducks again. That was a mistake, and we repaired it, and he still went through ceilings. The second explanation was a tolerance of two centimetres that might climb along with him. This time the test came first, a slope under a ceiling, and it passed: it was not that.
What was left was the new thing itself. A place without room for his head is a wall of which nobody knows where it begins, so it is taken to be exactly as far away as he is. That was the cure for the rubber band. But whoever is thin may get six centimetres further into a wall, and with the next answer this one was again as far away as he. The same slope *between two walls* showed it at once: feet at 1.60 metres, under
a ceiling where 0.57 are possible. Now only walls whose place is known give way.

**A ceiling inside the wall.** The last one who was stuck had jumped over a crate into a pocket behind a shelf, 48 centimetres wide. He was as thin as he may be, it was not enough by a few millimetres, and so every way out was forbidden as *worse*. For a test we built such a gap from blocks, and there was a second mistake in it that we had not been looking for: he knelt, with nothing but the sky above him. The rays that look for room above his head begin
up to 24 centimetres beside him. In a narrow place that is inside the wall, and there they had found something. A ray that begins behind a wall does not count any more.

**The stairs that nobody can climb.** They were to be the best part of the film. At their foot stands a bin. It has stood there since the lane was built, and in a hundred films nobody had noticed. A camera that flies does not care.

## Try it yourself

**1. How wide is a jump?** A jump is 37 centimetres high. How long is somebody in the air, and how wide a ditch can they jump over at a run, 4.2 metres per second? How many frames is that at 60 a second?

**2. The wrong kind of answer.** `check_walk` sends five walkers through the lane by chance, on the processor. With `break=580` an answer is a distance from where he is now, and not a place in the world. What will happen to somebody who walks towards a wall? Then try 585, in which only the rays to the sides know of walls and those from above do not, and at last no `break`:

    check_walk assets/models/night_alley/night_alley.gltf minutes=2 seed=1 from=0.1,1.65,4.9 break=580

### Answers

**1.** The feet leave the ground with √(2 · 9.81 · 0.37) = 2.7 m/s and are back after 0.55 s, 2.3 metres further. That is 33 frames, so there is time to ask about the other side again and again. Two frames of delay count only at the very end, and there they are 14 centimetres.

**2.** With 580 they are thrown back by walls about 80 times in two minutes instead of 5, and tremble: the wall they were told of moves along with them for two frames, then the next answer pushes them back. With 585 somebody ends up *in* the ground, again and again. The rays to the sides go out at five heights only, and what lies between two of them is not there for them.
Neither of them would be found by looking at one picture.

## Further reading

- Maddy Thorson, [Celeste & Forgiveness](https://maddymakesgames.com/articles/celeste_and_forgiveness/index.html), 2020: coyote time and its relatives, by somebody who makes games in which they matter
- Kasper Fauerby, *Improved Collision Detection and Response*, 2003: the classic description of colliding and sliding, with a body among triangles
- [Vulkan specification](https://docs.vulkan.org/spec/latest/chapters/synchronization.html), "Host Access": when the program may read what a shader has written
