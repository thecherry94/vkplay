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

**One set of rings.** They stand where a ship passes one each second: 500 metres after the first, then 1800, then 5000, and in the middle of the way thousands of kilometres apart. Nobody would see one there. It is a dot, and in the next picture it is behind. So whoever is under way sees each ring at most as far away as it would be at 2400 m/s. Close to both ends the true distance is the smaller one, and he sees the ring where it stands, like everybody who watches from outside. The one distance turns into the other without a corner, so nobody can say where the true rings end.

{{code: src/game/sim/lane.cpp#ring-seen}}

**In and out.** Whoever comes in is a little beside the middle, a little slower than the lane, and not quite straight. All of that is kept and fades within some seconds, as if a soft spring drew him to the middle. The picture opens with the speed and closes with it. Those who flew ahead are still there after the last ring, and turn off to where they have something to do.

{{code: src/scenes/space/lane_shown.cpp#lanes-shown}}

**Raiders know the lanes too.** The chance is two in five, but never twice in a row: a ring fails, and one is [torn out](12-torn-out-of-it.md) into a fight against five or six. But one is not alone. A patrol of two falls out beside one.

{{code: src/game/journey.cpp#ride}}

## In our code

`src/game/sim/lane.*` is the lane, a line `lane Kestrel Pellworm` in `assets/game/system.txt` builds one. `tools/space/gate.py` makes the ring, with the parts of the [stations](11-a-mine-out-of-formulas.md). `--set approach=4` rides it to and fro.

## Checking it

`game_lane` rides it both ways: it takes 25 seconds, ends within 100 metres of the last ring, and a hand that pulls to one side all the time stays inside. It leaves by the key, and it is broken by raiders. It sends a ball of 90 metres along both tracks at both places, and it meets nothing. Of 40 fights with the patrol a middling pilot wins 34. On the card a ride at 2560x1440 takes 4.3 ms a frame in the median and 5.5 for all but one in a hundred; the same trip with the drive 4.1 and 5.1.

## What went wrong

**"Cut off and abrupt."** So Philipp called the first version, and "too closely spaced". Whoever flew into the lane was put into its middle at once and was 140 m/s faster. In the same picture the rings that stood there were gone, and four others ran past. Claude had looked at 21 pictures of that ride and found it beautiful. A jump lies between two pictures, and in neither of them. So now there are two tests for it. `game_lane` flies in askew and asks, 120 times a second, whether anything has moved, turned or sped up more than it could. And `tools/films/jumps.py` compares each picture of a film with its neighbours.

**The second version** had a ring that flashed up in front of the ship once a second, for a single picture. The ship came in slower than the lane, so it was 140 metres late, and rings were behind it by the clock before they were behind it in space. The film tool found it. The test had seen the number and let it pass, since rings are fast; now it asks whether they are *evenly* fast.

**The wingman was left behind**, by 442 metres. He was moved by the speed of the ship times the length of a step. In the drive that is exact. In the lane the speed grows so fast that a step covers hundreds of metres more than the speed at its beginning says. Now he is moved by what the ship has really moved.

**A pilot who could not find the hole.** The program that flies for our films wanted to be on the axis before it went through the ring. Close to the ring it never was, turned away, and circled for half a minute. A person simply flies through, and the rules never asked for more.

**Out in the middle of nowhere.** Raiders break the lane, one wins the fight, and then there is nothing: in the middle of a lane one flies past a ring every second at 22,800 kilometres a second, so the next one is a world away. The player said that it was "basically impossible to find back". Now a lane has a ring every six kilometres, or so we say: the one nearest to him is made when it is needed, stands a few kilometres ahead, and has a mark with an arrow. What lies behind it is an ordinary lane, only shorter, so nothing else had to be written. While raiders are near it stays dark, or it would be the easiest way to flee.

## Further reading

- *Freelancer* (2003) and its trade lanes.
