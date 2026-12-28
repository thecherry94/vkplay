# A lane with others in it

{{figure: figures/10-lane.png}}

## Why

The [fast drive](10-faster-than-light-by-hand.md) takes one everywhere, by hand and alone. Philipp chose "the mix": that, and lanes between the busy places, as *Freelancer* had them. A lane is quicker, and one meets people. So each trip is a choice between quiet and company.

## The idea

**The same time for every distance.** From ring to ring it takes 25 seconds, half of what a good pilot needs with the drive. The speed at both ends is given, 320 m/s, for there one has to steer again. In between the way grows by the same share in every second until its middle, and from there on what is left shrinks alike. So one number is unknown, that share, and we look for it by halving: too small, and after half of the time one is not half way.

{{code: src/game/sim/lane.cpp#lane-way}}

From Kestrel to the mine that makes 26,000 km/s at most.

**One ring is all one needs.** Whoever flies through the first one, forwards, is taken along. No key, no waiting. Inside one may lean and sway a little; the key of the drive lets one out.

## The details

**Two tracks**, 420 metres apart, and everybody keeps to the right. Blue lights run into the lane, amber ones out of it. No rock lies within 260 metres of a track: those are taken out when the rocks of a place are scattered.

**Others.** Before the rings traders queue up, creep to the first one and are gone in a streak; from the other track they come out of nowhere. Inside two or three fly ahead, and those who come the other way are lines of light. As with [other effects](05-effects-without-memory.md), nobody remembers any of them. Where each one is follows from the clock and its number.

**Rings that fly past** are only four. At 26,000 km/s no picture could show the true ones, so four rings of the real shape run past the ship again and again, about four a second. Near both ends they fade out, for there one sees the rings that are really there.

{{code: src/scenes/space/lane_shown.cpp#lanes-shown}}

**Raiders know the lanes too.** The chance is two in five, but never twice in a row: a ring fails, and one is [torn out](12-torn-out-of-it.md) into a fight against five or six. But one is not alone. A patrol of two falls out beside one.

{{code: src/game/journey.cpp#ride}}

## In our code

`src/game/sim/lane.*` is the lane, a line `lane Kestrel Pellworm` in `assets/game/system.txt` builds one. `tools/space/gate.py` makes the ring, with the parts of the [stations](11-a-mine-out-of-formulas.md). `--set approach=4` rides it to and fro.

## Checking it

`game_lane` rides it both ways: it takes 25 seconds, ends within 100 metres of the last ring, and a hand that pulls to one side all the time stays inside. It leaves by the key, and it is broken by raiders. It sends a ball of 90 metres along both tracks at both places, and it meets nothing. Of 40 fights with the patrol a middling pilot wins 34. On the card a ride at 2560x1440 takes 4.3 ms a frame in the median and 5.5 for all but one in a hundred; the same trip with the drive 4.1 and 5.1.

## What went wrong

**The wingman was left behind**, by 442 metres. He was moved by the speed of the ship times the length of a step. In the drive that is exact. In the lane the speed grows so fast that a step covers hundreds of metres more than the speed at its beginning says. Now he is moved by what the ship has really moved.

**A pilot who could not find the hole.** The program that flies for our films wanted to be on the axis before it went through the ring. Close to the ring it never was, turned away, and circled for half a minute. A person simply flies through, and the rules never asked for more.

## Further reading

- *Freelancer* (2003) and its trade lanes.
