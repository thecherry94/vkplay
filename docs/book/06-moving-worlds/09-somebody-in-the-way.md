# Somebody in the way

## Why

Everybody in our [street](06-a-street-full-of-people.md) follows the clock. Where they are at nine minutes past is known before the first of them has taken a step, and that is worth a lot: every film is the same
twice, nobody ever slides, and a program can prove that no two of them will ever meet.

Then the camera comes down to the ground and [walks among them](../09-in-the-world/01-on-foot.md), and there is somebody whom the clock knows nothing about. He stands in the stream of the long street and looks at a shop. And they come, one after the other, with their eyes straight
ahead, and walk into him. He cannot be walked through, so he is pushed aside, five times in forty seconds, once by 80 centimetres. Nothing says "machine" more plainly than that.

## The idea

**What people do.** They see somebody in the way some steps before, and from there on their way swings out a little, passes him, and comes back. They hardly slow down. If there is no room they stop, wait, and look about. If he jumps before their feet they
stop at once. Two who talk go round him together.

**The clock stays.** The obvious thing would be to give everybody a will of their own: a speed, a direction, forces that push them away from each other. Then nothing would be known in advance any more, and all that the footprints gave us would be
gone. So we keep the clock and write down only what is *different* from it. That is little:

- a list of **detours**: at this place of the way, so many metres to the side;
- how many seconds somebody is **late**, because they had to wait.

Whoever has neither is where the clock says, to the last bit. That is nearly everybody nearly always.

**A detour belongs to the way, not to the moment.** It says "between metre 31 and metre 34 the way runs 60 centimetres further to the right". The hips ask it where they are, and each footprint asks it as well, with the metre at which *it* lies. So a print is moved
once, as a whole, and body and feet agree without knowing of each other.

## The details

**A foot that stands never moves.** A foot has a print on which it stands and one to which it is on its way. Both are settled. So a detour may only begin behind the furthest of them, and since a print depends on nothing but its own metre, nothing that has been decided changes
any more. This is the one rule that makes everything else harmless. Mistake 906 breaks it, and a paw slides by half a metre.

**How far, how wide.** Somebody is noticed 4.8 metres ahead. Two people pass each other with 68 centimetres from the middle of one to the middle of the other. Of that, whatever is missing is the detour's width, and it takes 2.3 metres of way for each metre to the side, but at least 0.9 and at most 2.2. If less way than
that is left the detour gets steeper, and if it would become steeper than about 45 degrees there is none: that would be a jump, and they stop instead.

**On which side?** Where less is missing. If both are about the same, on the side on which they passed somebody last. Whoever has once decided keeps to it.

**Is there room?** The scene knows, but asking it means rays, and this runs on the processor in every frame. So a program asks it once, for every square of 20 centimetres within two metres of a way: how high is the ground, and could a body stand there without touching anything?
The answer is a small grey picture beside the text that says who is in the street, 16 KB for the whole town. Black is a wall, a stand, a lamp post, or simply too far from any way; all other values are the height of the ground in centimetres. So a detour may also
lead up a kerb, and the feet know.

{{figure: figures/06-room-beside-the-ways.png}}

    check_people assets/models/town/town.gltf ground=free_ground.png

And there are the others. A detour takes up to eight seconds, and meanwhile somebody may come the other way. Everybody else's place at that moment is known, since they follow the clock too. So each piece of the detour is compared with where each of them will be *then*, up to 16 metres away.

**Steps have a length.** In a bend the inner side is shorter. A detour to the inside squeezes the steps, one to the outside stretches them. Up to 30 per cent less and 35 per cent more is allowed. Beyond that it counts as no room.

**Two who talk** know where the other one is. If a detour would push one of them into the other, the other gets one as well, just as wide. Its price counts for both, so he is often passed on the other side. Or, if he stands just between them, one passes him on the left and one on the right. And if one has to stop both do, in the same moment and for the same
time. They must not differ by half a second: where their way turns, one walks behind the other, and then a second is a metre.

**Waiting.** Somebody who stops lets the foot in the air come down first, if there is time for that. The clock of their legs runs out within 0.4 seconds. Their arms and head then leave the walk and follow somebody who stands and looks about. When he is gone they go on, and are late. They do not
run. They walk a tenth faster than the clock until they have caught up. Until then they are where nobody expects them, so everybody else treats them like him and goes round them too.

**The clock is still in charge.** If it stands, nothing here moves. If it jumps, everybody is where it says, with no detours. And the same way of the same visitor through the same seconds makes the same film.

## In our code

The numbers, and what is remembered of each:

{{code: src/base/going_round.h#going-round-numbers}}

{{code: src/base/people.h#detour}}

To the side of whom, and who has to come along:

{{code: src/base/going_round.cpp#go-round}}

Is there room, for all of them, at that moment?

{{code: src/base/going_round.cpp#room-for}}

## Checking it

`going_round` sends a cat round and round a yard of 15 by 5 metres, since everybody has a cat, and puts somebody in her way: beside it, on it, at a wall, in a gap that is too narrow, and running across. She must keep her distance, her paws may slide no more than without him, no joint may jump, and
in the end she must be exactly where the clock says.

`check_people <scene> standing=400` does the same with all people of the town, at places found by chance. Each time somebody stands there for 22 seconds and then walks off. All around are followed: no one comes closer to him than 45 centimetres, no one walks into a wall or into anybody else.

{{code: tools/check_people.cpp#standing-in-the-way}}

| N | Mistake | Noticed by |
|---|---|---|
| 905 | whoever cannot go round walks on | `going_round` |
| 906 | a detour may begin under a foot that stands | `going_round` |
| 907 | nobody asks whether there is room | `going_round`, `people_town_standing_break_907` |
| 908 | whoever has waited never catches up | `going_round` |

## What went wrong

**The end of what one can see.** The first version looked for the point of the way that is closest to him, up to 5 metres ahead. As long as he was further away, the closest point was always the last one, at 5 metres, and he was "beside" it, 1.5 metres off. So a small detour was made for a man who was not there yet, then
a larger one, then one back. A cat went round a man in her way by 1.28 metres instead of 30 centimetres. Now a closest point at the very end counts as none.

**The speed of a moment.** To know whether two will meet in four seconds one needs their speed. We took it from the next fifth of a second. But within each stride hips are faster and slower, two people are never in step, and after four seconds the guess was wrong by almost a metre. A mother went round him and
into her daughter. The mean of a whole second is right.

**The checker was wrong, too.** After that, pairs still came as close as 24 centimetres, in the check. All their detours were right. The check compared where one of them *was* with where the other one *would have been without a detour*. We had looked for the fault in the engine for three rounds. A
check is a program like any other, and here it was the younger one.

**A film that showed nothing.** For the first film he stood between two streams of people, and "today" and "new" could not be told apart: everybody passed him by 60 centimetres anyway. It takes somebody who really stands in the way. In the second film a woman walks into his face, and two men who talk carry him along between them for
a second. That is what the new version has to be compared with.

**Too short a look at the others.** One case out of 400 places remained: a girl swung out by more than a metre into those who came towards her, because only people within 8 metres had been asked. She needed 8 seconds for it, and so did they.

## Further reading

- Dirk Helbing and Péter Molnár, *Social Force Model for Pedestrian Dynamics*, 1995: people as particles that push each other away, the way we did not take
- Jur van den Berg and others, *Reciprocal n-Body Collision Avoidance*, 2011: how large crowds find a way round each other
