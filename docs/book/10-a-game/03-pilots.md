# Pilots

## Why

A fight needs somebody to fight against. It is easy to make an enemy that always wins: a program aims without a mistake and never blinks. It is easy to make one that is a target. What is wanted is one that comes close, shoots, sometimes hits, gets into trouble, flees behind a rock, and comes back. And there should always be one of them about, but never five.

And somebody has to find out whether all of that works. A fight takes four minutes. Whoever tries a new number and plays ten rounds has lost the evening, and knows little: ten fights say nothing about whether half or two thirds of them are won.

## The idea

**A pilot is a pair of hands.** He sees the world and moves the same stick, lever and triggers that a player has. His ship can do nothing that a player's could not.

**Skill is what he does badly.** A pilot does not get weaker weapons when he is a beginner. He sees later that the other has turned, and his hand wobbles more. So he misses whoever flies well, and hits whoever flies straight on.

**Somebody gives out turns.** At most two may attack the player at the same time. The others attack his friends or wait nearby. Whoever has waited longest is next. In films villains do that too, and for the same reason.

**Let them fight by the thousand.** If the player's seat can hold a pilot as well, a fight needs nobody. Without a picture, four minutes of it take about a fifth of a second. So a program lets thousands of them run, looks at each step for things that must never happen, and counts the rest.

## The details

**What he is up to.** He attacks until he is too close, his time is over, or his shield is gone. Then he breaks off, behind a large rock if there is one, and waits until it is his turn. A missile interrupts everything: he throws a flare or turns hard, at a moment that depends on his skill. The [right moment](02-rules-that-tell-what-happened.md) is short, and not all of them find it.

**Aim.** He believes that the other flies as he did a moment ago. His belief follows the truth with a delay, 0.05 seconds for the best and 0.75 for somebody without any skill. He aims at where the other would be if he had gone on like that, and adds the wobble of his hand, up to 4 degrees. At 500 metres that is 35 metres, more than a ship is long.

{{code: src/game/pilots/pilot.cpp#aim}}

**The way through rocks.** Fifteen times a second he asks whether there is room in the direction in which he wants to fly, for the next two seconds or so. If not, he tries eight directions around it, 6 degrees aside, then 12, then 25 and so on, and takes the first ring in which something is free. That is no search for the best way. But he looks again very soon, and rocks are round.

{{code: src/game/pilots/pilot.cpp#way}}

**Waves come where one looks.** Within 25 degrees of the nose, about three kilometres away, at full boost, straight at the player. Of sixty such places the one with the most large rocks around it, and halfway to it, is taken. So nobody has to search for his enemies, and both meet where there is something to hide behind.

{{code: src/game/fight.cpp#wave}}

**Every pilot has his own luck.** Each draws his chances from a number of his own. A pilot in the player's seat therefore does not disturb the luck of the others, and a fight that he has flown can be written down and played back as if a hand had flown it. Ninety seconds are 401 kilobytes.

## In our code

Who is next: {{code: src/game/fight.cpp#turns}}

All that a pilot does is in `src/game/pilots/pilot.cpp`, waves and turns in `src/game/fight.cpp`, the numbers under *Pilots and waves* in `assets/game/tuning.txt`.

## Checking it

    check_fight fights=2000 seed=1        thousands of fights, and what is wrong in them
    check_fight trace=100001974           one of them, second by second

In every step it looks for ships inside rocks, numbers that are none, more than two attackers, an enemy that has not shot for a minute, and a fight longer than ten minutes. A run of 4000 fights with the first numbers found none of these (the numbers have changed since, see the end of *What went wrong*):

| 4000 fights, a player of skill 0.5 | |
|---|---|
| won | 55.3 % |
| length, median | 237 s; one in ten is shorter than 166, one in ten longer than 325 |
| first shot of a wave | after 2.5 s in the median, 4.6 at the latest |
| longest time without action within 3 km | 8.6 s in the median, 20.5 at worst |
| the player is attacked | for 66 % of the time |
| a large rock within 300 m of the player | for 74 % of the time |

In 200 fights each, a player without skill wins 23 %, one of skill 0.75 wins 76.5 %, a perfect one 89 %. With 40 ships a step takes 0.095 milliseconds of one core on the PC with 12 threads, everything included. The test `fight_by_chance` repeats 300 fights, `fight_is_cheap` measures the step, and `game_fight` holds the faults below, each in a small scene of its own.

## What went wrong

**Half of all boosts were cut short.** Ships that wanted to catch up flew at half speed, although nothing was in their way. A pilot asks how far it is to the next rock, and gets back the length that he has asked for if there is none. He had asked in 64 bits, and the answer came in 32. Rounded, it was a little smaller than the question about every other time. So there was a rock, and he braked
and slid aside from it. No check had found that: nobody crashed, and fights were won and lost. It showed in a test that let one ship chase another from three kilometres behind. It needed 16.8 seconds, and 9.4 when the comparison was made in 32 bits on both sides.

**The fight was not among the rocks.** All checks passed, and one mistake put in on purpose did, too: pilots that took no notice of rocks at all. Then we measured where they fought. For 91 % of the time there was no large rock within 300 metres of the player, and whoever broke off had one between himself and the other for 0 %. The field was mostly gravel. Now there are more large rocks, waves come through
clumps, and whoever flees looks for cover: 74 and 18 %. A check only finds what somebody has thought of asking.

**Those who never shot.** In 7 of 4000 fights an enemy did not fire for a minute. One was shot at by others, turned back at once, came again and turned back again. One was heavy, needed four seconds to turn round, and by then its time was over. One had the player right before its guns and turned aside for rocks that were still far away. Now nobody turns back before he has shot, time does not run out before that
either, and whoever has a clear line keeps his nose on it as long as he can.

**The fight without an end.** Two enemies were nearly gone, and broke off in time, again and again, until ten minutes were over. Now whoever has little hull left stays. That makes the last enemy of a wave dangerous, and it is over sooner. With a player of skill 0.25 one of 200 fights still took longer than ten minutes.

**Balanced, and yet frustrating.** Half of all fights were won, no fault was left, and the first person who flew said: "It was fun but the enemies are kind of hard to hit in a frustrating way." All players so far had been pilots of ours, who turn the ship with the precision of a program. So there is a second kind of made-up player now, `check_hand`: a hand on a mouse that sees everything 0.22 seconds late, glides
after it and trembles. It hit in 23 % of the time that its laser was on, and with 9 % of its shots.

It also said why. The weapons reached 12 degrees to each side, the pointer much farther, so one could point at an enemy and shoot past him. A hull at 500 metres is half a degree wide. And enemies hid behind a rock each time they broke off. The obvious cure, that they turn away earlier and do not rush past so closely, was tried and made it worse: then they are far away, and small.

What helped: near an enemy the pointer is drawn onto him, the gun leads by itself, and the weapons reach 24 degrees.

{{code: src/scenes/space/steering.cpp#help}}

With that the same hand hits in 53 % of the time and with 33 % of its shots. The test `fight_can_be_aimed` holds it there. Between bots nothing has changed: they win 50 %.

**A reversed event.** The list of what happened says for each hit who was hit and who did it. The picture read it the other way round. Whoever hit an enemy saw his own shield light up and the edges of his picture turn red. No test had asked, and in a film it looks as if everybody were being hit all the time.

## Further reading

- Craig Reynolds, *Steering Behaviors For Autonomous Characters*, 1999: <https://www.red3d.com/cwr/steer/>
- Robert L. Shaw, *Fighter Combat: Tactics and Maneuvering*, Naval Institute Press 1985: what pilots do, and why.
