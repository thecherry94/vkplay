# A street full of people

## Why

The [town](../07-large-worlds/03-a-town-of-parts.md) had 219 houses, hundreds of lamps, fruit on the stands, and nobody who would have bought any. In
one lane [somebody walked](05-somebody-walks.md). His walk had been worked out for this lane alone, and it takes two minutes to make thirty seconds
of it. A street needs twenty people. They come from somewhere, stop at a window, let others pass, and none of them may do it as the next one does.

And a film shows them for twenty seconds, at a few metres. Nobody will look for pores. What everybody notices, without knowing why, is a foot that slides.

{{figure: figures/06-street-people.png}}

    scripts/dev.sh people                                (or: cmake -P scripts/fetch-people.cmake)
    vkplay --model assets/models/town/town.gltf --set people=1 --flight assets/models/town/walk.txt
        --frames 480 --screenshot out/people.png         (and the settings of scripts/show.sh town)

(The people are from Microsoft's Rocketbox library, MIT licence. The cat is ours.)

## The idea

**A cast and a script.** A theatre has actors, and a sheet of paper that says who comes in when. We do the same. The *cast* is a glTF file: thirty people, and
65 recorded movements for men and as many for women. The *script* is a small text file beside the scene:

    person hood man_hood                      # no umbrella, and in a hurry
      drenched
      gait walk_fast_02
      round 38.5 0 -37  38.5 0 -93.6  36.9 0 -95.1 ...

    person texts man_jacket
      from 34.75 0.112 -76.0 150
      stands cell_phone_textmessage idle_look_around_03

Whoever has not fetched the library gets the same town with two cats in it.

**Everything follows from the clock.** Games usually ask in each frame: where was I, what am I doing, what comes next? We ask only: what time is it? Everybody's round is worked out
once, when the scene is loaded, and begins again after a while. So a film is the same every time, and we can look at any second of it without playing the ones
before.

**Footprints first.** A recording walks straight ahead over level ground. Our streets have corners and kerbs, and the last step should end exactly before the window. The usual way is to
move the recorded body along the way, and then to notice that the feet slide, and to repair that. We turn it round. Before anybody walks, we go through the whole round and write down every
place where a foot will stand: the *prints*. Then the body follows the way, each foot keeps to its prints, and the knee is wherever hip and foot leave it.

**Four legs are only two more.** Nothing of this counts legs. A cat walks by the same code, with movements that we calculate instead of recording them.

{{diagram: diagrams/footfalls.svg}}

## The details

**Movements that fit.** The library was made for this. All men stand on one skeleton and all women on another, so a movement is stored once for everybody it fits. And every way of standing begins
and ends in the same pose. So do the first step, the last step and the turns, which end where the walk begins. For most of them that is exact. The women's turns ended up to 6 centimetres beside the walk, so
the tool that makes the cast bends the first and the last six poses of each movement until they meet. After that nothing has to be
[blended](https://en.wikipedia.org/wiki/Slerp) while the program runs. If two movements still do not fit, the person stays away, and the log says which joint would jump, and by how much.

**When does a foot stand?** As long as any part of its sole rests: first the heel, then all of it, in the end the toes. We look at three points of each sole, thirty times a second. If one of them is near the
ground and slower than 20 centimetres a second, the foot stands on it. In the middle of the time that all three rest, we ask where the body is along the way, and there the foot's print is.

**Between two prints.** A foot leaves the one bit by bit and comes closer to the other. The recording still decides how high it is lifted and how the ankle turns. Only the frame around it is exchanged: at the beginning of the
swing the recording is laid out from the old print, at its end from the new one, and in between it is a mean of the two.

**Whole steps.** A way of 12.3 metres is not a whole number of strides. So the street is stretched a little: each step is a few per cent longer than the recorded one. While a foot stands,
nothing of that can be seen, because a print is a print. The same trick closes a round. If the last step ends eight centimetres beside the place where the first one began, the way is laid out again to a point eight
centimetres to the other side, until less than a millimetre is left.

**Turning towards something.** The library has turns by 60, 120 and 180 degrees. Somebody who needs 97 takes the one by 120, and turns 23 degrees less during the first 70 per cent of it, while the feet step about anyway.

**A leg has an end.** Close to straight, a knee is nervous: one millimetre more at the foot moves it by centimetres. So the last three hundredths of a leg are never used up. It gets a
centimetre longer instead. In [experiments](https://www.cs.ubc.ca/labs/imager/tr/2004/harrison-ea-2004-obscuring) people noticed 3 per cent when they looked for it, and could miss more than 20 when they had something else to look at.

**A kerb** is a step half way between two points of the way that have different heights. Prints keep clear of it: if the sole would hang over the edge, the step gets up to twelve centimetres longer or shorter, as ours
do. The body is carried by the lower foot. For a cat the same kerb is half as high as its legs are long. Its front goes up first, and the back leans.

**Soles.** Whatever recorded these people did not look at their soles. While they walk, a sole slides by up to 6 centimetres in a step and sinks into the ground by up to 3. How much of that would somebody
see? In [an experiment](https://people.rennes.inria.fr/Ludovic.Hoyet/Documents/Articles/SCA2011.pdf), on a floor with a grid, people noticed 11 millimetres if the body was too slow for its feet, and 21 if it was too fast. So the tool that makes the cast repairs it. Of all that
touches the ground one point always moves least: the heel, the ball, then the toes. Whatever this one has moved, the foot is moved back.

**How few are enough?** Twenty people out of three walks look as varied as twenty with a walk each. That is what
[measurements](https://mig2021.inria.fr/files/2021/11/mig21_adili.pdf) say, if nobody walks in step. Copies of the same face and jacket are found much sooner than copies of a gait. So nobody in the long street wears what another one wears, everybody begins at another
moment of the stride, is a little taller or smaller, and some hold an umbrella. That is an arm borrowed from another recording: everything from the collar bone on comes from somebody who stands there with an umbrella, the rest walks.
Whoever walks borrows a [face](07-faces.md), too.

**A stick beside the head.** Whoever stood there with an umbrella looked ahead all the time. Ours look around, and the stick of all four women went through the head as soon as they turned to it. How should they hold it? We tried all directions: for 500 seconds we wrote down where each head was,
seen from the hand, and then turned the umbrella in the hand in steps of five degrees and swung the forearm out in steps of ten. Many ways are free. Of those we took one in which the cloth stays above the head and the arm hardly moves. The forearm goes out by 12 degrees, the wrist bends by 14. Now the stick stands more upright than
it was recorded, 13 degrees from the vertical instead of 23, and passes every head at least 4.7 centimetres away. The men had held theirs well.

{{figure: figures/06-stick-beside-the-head.png}}

    python3 tools/films/faces.py film now B --moments 0.4,0.8,1.2,1.6

**Who meets whom?** Two rounds of 50 and 75 seconds have met in every possible way after 150. A round may say how long it `takes`, and is played a little faster or slower for it. All rounds of the
town fit into 150 seconds. So a program can follow everybody for 150 seconds and then knows that nobody will ever walk through anybody.

**From twenty to seventy.** At first there were 21. That was enough for a film of the long street and not for somebody who stands in it: he saw five people, and then nobody for a while. Now 70 are out by day and 60 when it rains. They walk down the street and up again, cross the square, sit on benches and at the stalls,
talk in twos and threes, wait for the laundry. Nobody can keep the plan of 70 people in their head, so a program writes it (`tools/people/street.py`). A person decides *what* people do and where. The program decides what is only arithmetic: when each of them begins, so that nobody meets, and who has which body.

{{figure: figures/06-street-by-day.png}}

    vkplay --model assets/models/town/town.gltf --camera 38,1.7,-64,0,3 --frames 240 --set people=1 --set time_of_day=14
        --screenshot out/day.png                         (and the settings of scripts/show.sh town-day)

**Nobody twice.** Thirty bodies for seventy people means that most are there two or three times. One of them may wear another jacket, other trousers and other hair (a dye is a colour times the picture), but a face is known again. How far away? We say up to 12 metres, where a head is 27 pixels high, and somebody
with the same clothes up to 25. And two of the thirty have the face of another one, below another cap or other hair, so there are 28 faces.

Then there are fourteen places: those where one stands most, and more of them all along the way through the street and across the square. For each two people the checker finds out whether they can be seen together from one of those, within that distance, in the same view, with nothing in between, for two seconds or more.
What is left is an old puzzle: colour the points of a graph so that no line joins two of the same colour. Points are people, lines are "seen together", colours are faces. Two people out of five are joined by a line. Trying the best face for one after the other leaves a dozen conflicts. *Tabu search* does better: again and again
somebody in conflict gets the face that causes the fewest others, and may not go back for a while, so the search cannot run in circles. With women for the parts of women and men for those of men there was always one conflict left. Then we noticed that hardly any part needs the one or the other: every recording exists for
both. Since then nobody is twice in sight.

**Children.** The library has two, and hardly a movement for them. So they walk like grown-ups: the same angles at every joint, on shorter bones, and everything the hips do is shorter by as much as the hips are lower. A step gets about a fifth shorter by that, and takes as long. So a child beside its mother has to take more steps than she does,
and that is what children do: the mother strolls, and the girl walks as if she was in a hurry. None of them is alone. One walks beside her mother and one stands beside his.

**Talking while walking.** The recordings of talking stand still. But arms, neck and head are borrowed from those already. Two who talk are the same round twice, 66 centimetres apart, and each knows where the other one is. Every ten seconds they look there for five, half with the neck and half with the head.

**On a high stool.** Everybody in the library sits on a chair of 45 centimetres. The stools at our stalls are 65 high, with a ring for the feet. So the script says where the feet are, seen from the seat, and the legs find them as they find a print.

**The weather** is a word at the end of a line. `carries umbrella_red hand_left umbrella_idle_01 rain`: by day the same woman walks with free hands, or with a bag. `comes dry`: nobody sits on a wet bench.

**Wet through.** [Rain](../05b-air-fire-water-glass/05-wet.md) wets what faces up. A jacket that has been outside for half an hour is wet elsewhere, too: down the chest, the thighs that walk into the rain, the shins. The tool knows for each
pixel of a jacket's picture which place on the body it covers, and paints a second picture of the same jacket, soaked. The script says who gets it: `drenched`.

**The cat.** Its shape is one formula like the [umbrella mender's cat](../05b-air-fire-water-glass/01-a-street-at-night.md#the-details), its skeleton has 30 joints, and its walk comes from a study that filmed walking cats 425 times. The hind paw comes down, a fifth of a stride later the forepaw of the same side,
then the other side. Each paw stands for two thirds of the time. The hind paw lands almost in the print of the forepaw. Sitting down is the same walk with a clock that slows: paws come down as long as it runs, the last ones where a sitting cat has them.

**Statues.** At any moment most of them are behind the camera, or round the next corner. Their joints cost the processor little, and those go on moving. But the card moved
all their vertices and mended all their trees in every frame, wherever they were. So whoever *could not be noticed* stays as they are: a statue, at the place where they were last bent.

What can be noticed? Whatever is in the picture. But also what is above it, if there may be a puddle below: so the box around a body is made twice as tall, downwards. And a shadow: with a low sun it is long, so the box is drawn out to where the shadow
ends. And whoever is within 20 metres, wherever they are, because there lamps throw their shadow into the picture and shop windows mirror them.

Each of them has two places now, and both must be asked: where the body should be, and where the statue stands. Otherwise one walks backwards far enough and meets a man who left a minute ago.

In the frame in which somebody can be seen again they are where they should be, at once, because everything follows from the clock. But a denoiser also wants to know *how they have come* ([The past of moving
things](02-the-past-of-moving-things.md)), and that was the difference between the vertices now and the vertices as they still lie in memory. There stands the statue. So for those who wake up the shader works out the last frame's place as
well, from the joints of the last frame.

**What it costs.** On the RTX 3080 at 1920×1080 with Ray Reconstruction from a quarter of the pixels, the walk down the long street, medians in ms:

| | nobody | 21 people and two cats, always bent | only who can be noticed, and [trees built quickly](04-skins.md#the-details) |
|---|---|---|---|
| skins | 0.00 | 0.033 | 0.023 |
| refitting and building their trees | 0.00 | 0.188 | 0.056 |
| G-buffer | 0.26 | 0.27 | 0.28 |
| paths | 1.87 | 2.05 | 2.06 |
| whole frame | 6.01 | 6.41 | 6.27 |

(The middle frame is calculated without the light in the [steam](../05b-air-fire-water-glass/03-steam.md), which got cheaper at the same time.) So most of what they still cost is rays that hit them. In a street where nobody is, they cost 0.22 ms as long as everybody was bent, and now 0.02. They take 183 MiB on the card, 134 of them pictures. The processor
needs a third of a millisecond for all poses.

That was with 21 people. With 70 by day and 60 in the rain, down the same street, medians of four pairs of runs that took turns:

| ms more than with 21 | day, a quarter of the pixels | night and rain, a quarter | night and rain, four ninths |
|---|---|---|---|
| skins | 0.039 | 0.038 | 0.039 |
| their trees | 0.045 | 0.044 | 0.043 |
| paths | 0.09 | 0.07 | 0.21 |
| whole frame | 0.22 of 6.6 | 0.20 of 7.2 | 0.32 of 11.4 |

Three times as many people cost not even as much again as the first 21, because of the statues: most of the new ones are on the square, or round a corner. They need 150 MiB more by day: 78 for the pictures of the sixteen new bodies, and one and a half for each of the 49 people, for their vertices and their tree. All poses take the processor 0.5 to 0.6 ms.

**Before the first picture** there is more to do as well: 98 movements to read and to look at, 21 rounds to work out. At first the town opened 0.4 seconds later for it. Now the people are read while another
thread reads the town, everybody's round is worked out on a core of its own, and 0.17 seconds are left (`python tools/measure/opening.py`, see [Opening quickly](../07-large-worlds/02-opening-quickly.md)).
Seventy people from thirty bodies need half a second, 1.68 seconds instead of 1.18 without anybody, on a computer that was busy with other things.

## In our code

What the script can say:

{{code: src/base/people.h#people-file}}

When a foot stands:

{{code: src/base/people.cpp#stands}}

A walk, from the first step to the last:

{{code: src/base/people.cpp#walk}}

The prints:

{{code: src/base/people.cpp#prints}}

And, sixty times a second, where a foot is to go, and the leg that takes it there:

{{code: src/base/people.cpp#feet}}

{{code: src/base/people.cpp#reach}}

People who join a scene as if its file had brought them along:

{{code: src/base/people_join.cpp#people-join}}

Soles that hold, in the tool that makes the cast:

{{code: tools/people/soles.cpp#hold-soles}}

A grown-up's movement, done by a child:

{{code: tools/people/bodies.cpp#on-child}}

Who can be noticed, and who may stay as they are:

{{code: src/base/unwatched.cpp#could-notice}}

{{code: src/base/unwatched.cpp#leave-unwatched}}

Whether a body can be seen twice:

{{code: tools/check_people.cpp#twins}}

How close somebody's own umbrella comes to them:

{{code: tools/check_people.cpp#held}}

And how a cat gets up, walks, and sits down:

{{code: tools/cat/main.cpp#cat-walks}}

## Checking it

`check_people <scene>` follows everybody on the processor, for as long as one likes:

- the part of each sole that rests may not slide by more than 2 cm in a step, or 5 for somebody who turns on that foot. In the town it is 1.6 at most, and 4.5 in turns;
- it stands on the ground that the *scene* has there, not where the script believes it;
- no joint may be further than 5.5 cm (a cat's: 8) from where its last two places point to. That finds every jump from one pose into another, wherever it comes from;
- nobody walks into a wall, a lamp post or somebody else;
- what somebody holds stays two centimetres away from their own head, hat and hair, also when they look at whoever walks around them. It is 3.7 at least for the men and 4.7 for the women.

{{code: tools/check_people.cpp#collisions}}

`people` tests the parts, on four cats in a yard with a kerb, and on a person of eleven joints that the test makes up itself. It also damages the script in 3000 ways. On the card, `trails_gpu_cats_reconstruction` films a cat that
walks past. One per cent of the old picture shines through where it was.

`skin` lets somebody run 120 metres to and fro while a camera jumps about and a low sun shines now and then. In 6000 frames they stay a statue in more than half and wake up more than 200 times. Whenever they stay, no vertex may be in
the picture, in a puddle or in a shadow, neither where it lies nor where it should be, and that is worked out in another way than by boxes. Whenever they do not, every vertex must be exactly where it would be, and have come exactly as far, as if they
had always been bent. On the card, `people_gpu_turn_unseen` looks away from the cats for ten frames, turns round, and wants the picture to the last bit. There mistake 561 cannot be seen, and that is worth knowing: whoever wakes up comes into the picture from its edge, where no denoiser remembers
anything.

| N | Mistake | Noticed by |
|---|---|---|
| 480 | no prints: feet go with the body | `people`, `people_yard_break_480` |
| 481 | nobody notices a kerb | `people`, `people_yard_break_481` |
| 482 | a round ends where its last step happens to end | `people`, `people_yard_break_482` |
| 483 | whoever carries something lets the arm hang | `people` |
| 484 | everybody is bent by the joints of the first | `people` |
| 900 | everybody comes, whatever the weather | `people` |
| 901 | feet on a high stool stay where a chair had them | `people`, `people_town_break_901` |
| 902 | whoever talks while they walk looks straight ahead | `people` |
| 903 | a child has the bones of a grown-up | `people_bodies_break_903` |
| 904 | thick soles stay as they are | `people_bodies_break_904` |
| 626 | the wrist is not bent: the stick goes through heads | `people_held_break_626` |
| 162 | nobody is told how the vertices have come | `trails_gpu_cats_reconstruction`: 1.9 % |
| 560 | nobody looks whether the statue is in view | `skin` |
| 561 | whoever wakes up has come from where the statue stood | `skin` |
| 562 | puddles are not thought of | `skin` |
| 563 | nor how far a low sun throws a shadow | `skin` |
| 567 | nobody wakes up again | `skin`, `people_gpu_turn_break_567` |

## What went wrong

**Legs of a metre and a half.** The first walk back after a turn stretched its legs by 63 per cent. A print knew where the foot stands, but not which way it looks. For whoever walks on straight that makes no difference. After
a turn by 180 degrees each foot was sent to the other side of the body.

**Two answers to one question, again.** A foot that stands while one movement ends and the next begins was measured in both. The answers differed by up to 2 cm, because an ankle still moves a little while the sole is flat. So a foot
jumped by 2 cm at every stride. Now a print is measured once, and handed on.

**The knee that turned round.** The turning of a thigh was calculated from the bone and the direction in which the knee points. When a cat sits, its shin lies exactly in that direction, and there the
calculation has no answer: from one pose to the next the shin turned by 180 degrees around itself. Half way between the two, the paw was 19 cm above the ground. It lasted a sixtieth of a second. We only found it because the checker said "stands 187 mm above the ground". Now the bones turn with the plane in which the leg bends, which never lies along a bone.

**A scar.** In the first film an umbrella's rib ran across the face of the man who held it. The library's hands hold an umbrella before the chest, and ours was too short for that. Its stick is now 21 cm longer.

**Away from the head, and away from the rain.** The first cure for the stick was the smallest turn that kept it clear: 22 degrees, and the check was content. In the film the umbrella leaned far to one side, and half of the woman stood in the rain. The check had not been asked where the cloth was.

**An even load is not a lighter one.** Every [tree](04-skins.md) was built anew after 30 refits. All of them had been built in the same frame, so they were due in the same frames too, and for seven of thirty the pass took 0.47 ms instead of 0.16. That looked like something to repair:
one person per frame, always the same small load. Then it took 0.39 ms in *every* frame. The card builds three trees side by side in nearly the time of one. We took it back, and now build
every tree after 120 refits. That saves a tenth of a millisecond, and the rays are as quick as before (2.12 ms against 2.11).

**The same program, twice.** Did anybody see that people far away stood still? We filmed two flights through the town with everybody bent and with only those who can be noticed, with the same random numbers. The pictures were not the same: 0.9 to 1.0
steps of 255 apart, with an eye's measure of 6.2 and 7.8 (`seen`, [The denoiser](../05-real-time/05-denoising.md#checking-it)). That looked bad, until we filmed the *old* program twice. It differs from itself by as much, 0.9 steps, 6.0 and 7.5. For a
hundred frames two runs are the same to the last bit. Then one pixel differs, we do not know why, and the network remembers it. With other random numbers it is 4.1 steps and 38. Without that second film we would have hunted a fault that is none.

**Shoes as thick as a thumb.** Movements were laid on the ground for one pair of shoes. Two of the new women wear thicker ones, and theirs went 18 millimetres into the asphalt whenever a foot rolled over its toes. A shoemaker knows that: stiff soles are bent up at the tip, he calls it toe spring. The tool now does
the same, by at most 14 millimetres, and only where a sole would get deeper than 8.

**The man who was there twice.** Our check said that nobody is seen twice, from the five places where one stands most. Then we filmed something else, from the middle of the street, and there were two men in the same jeans jacket with the same face, five metres away, one coming and one going. Somebody in a beige cap stood on the left and also sat
on the right. The check had been right: from those five places nobody could see it. But one does not only stand there, one walks. With fourteen places it found 20 pairs. In the same hour we saw at 1.5 metres that the man in the blue anorak and the man in the pale shirt are one man with two caps. The check compared names of bodies. A photograph of
each face, compared with all others, found that pair at once, and a second one that we had not seen.

**A man through a cart.** The first plan of the new ways was drawn on paper. In the check, people walked into lamp posts and through a cart, and somebody sat at a stall with his feet 20 centimetres above the ground. All of that is easy to repair and nearly impossible to see in a list of numbers. A picture of the town from above, with a line every two
metres, was worth more than an hour of thinking.

**Too short a time to look.** Everybody in the town came round after 500 seconds. But there is one more, the [one in the raincoat](05-somebody-walks.md), who walks through the lane every 30. 500 is not a multiple of 30. So "nobody will ever meet" was not proved for him. Since then all rounds fit into 150 seconds, his too, and the check takes
a third of the time.

**Dry in the rain.** The man in the checked shirt walked through a downpour and looked as if he had just come out of a door. Our rain wets what faces up, and of somebody who stands upright that is a cap and two shoulders.

**Whose bone is it?** A body is bent by a list of joints, and only the first was asked to whom it belongs. The others were given new numbers all the same. One bone of somebody else, or one that hangs on nothing, and the program read what lies behind the last joint.

**Numbers no person has.** A movement of ten million seconds, hips that are 500 000 km away, a round of three nanometres: all of them are valid numbers, and the loader let them pass. The first asked for 38 GB, the second crashed, the third took half a minute for a cat that does not move. We had asked every number of a file
[how much work it causes](../02-real-scenes/05-loading-gltf.md#what-went-wrong), but only where files are read, and not where their numbers are used for the first time.

## Try it yourself

**1. Cats without prints.** `check_people` follows everybody through their round, on the processor, and says what cannot be. Four cats live in this small yard: one sits, one walks and sits down, one goes in circles, and one climbs a kerb. Which of them will it complain about if feet no longer keep to their prints (480)?
Which if nobody notices the kerb (481)? Run both, and at last without `break=`:

    check_people assets/models/yard/yard.gltf seconds=60 break=480

### Answers

**1.** With 480 about all that walk. Their soles slide by 27 to 176 mm in a step, where 4 to 20 are normal. It is worst for the one on the kerb, whose tail also jumps by 16 cm once. The one that sits has nothing to slide with. With 481 it complains about the climber only, and with one line: the ground
is 112 mm lower than a foot believes. Its soles do not slide at all. A check for one fault does not find the other, so there have to be several.

## Further reading

- Jason Harrison, Ronald Rensink and Michiel van de Panne, *Obscuring Length Changes During Animated Motion*, 2004: how much longer a leg may get
- Rune Skovbo Johansen, *Automated Semi-Procedural Animation for Character Locomotion*, 2009: prints that are known before the foot is there
- Martin Pražák, Ludovic Hoyet and Carol O'Sullivan, *Perceptual Evaluation of Footskate Cleanup*, 2011: how much sliding people see
- Robin Adili and others, *Perception of Motion Variations in Large-Scale Virtual Human Crowds*, 2021
- Rachel McDonnell and others, *Clone Attack! Perception of Crowd Variety*, 2008, and *Eye-catching Crowds: Saliency Based Selective Variation*, 2009
- Eloy Gálvez-López, Ludovic D. Maes and Anick Abourachid, *The Search for Stability on Narrow Supports: an Experimental Study in Cats and Dogs*, 2011
- Mar Gonzalez-Franco and others, *The Rocketbox Library and the Utility of Freely Available Rigged Avatars*, 2020
