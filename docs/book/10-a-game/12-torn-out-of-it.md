# Torn out of it

{{figure: figures/10-pull.png}}

## Why

Our star system was beautiful, and nothing happened in it. Fights should happen on the way: raiders who catch somebody in fast flight and drag him out. Philipp set the measure: one should "actually feel like you have to fight against the enemy", and whoever fails should feel "ripped out of it, tumbling about".

A dice roll with a picture would not do. It has to be a contest that hands decide.

## The idea

**A tug of war.** One number says who is winning, from 0 to 1, and it begins in the middle. Ahead of the ship a way out drifts about. As long as the nose is in it the number climbs, else it falls. At 1 one is free, at 0 one is torn out.

**The ship has to pull back.** If one only had to follow a drifting mark, that would be a test of patience. So the raiders drag the nose away from the way out all the time, by 9 degrees a second, and every second or two they jerk it aside by several degrees at once. Whoever just points at the mark stays behind it. One has to pull past it. That is what makes it feel like strength.

{{code: src/game/sim/pull.cpp#pull}}

## The details

**It ends.** After 14 seconds the raiders pull harder with each one that passes. Nobody hangs between them for longer than half a minute.

**It can be seen who does it.** The raiders come up from behind and take the ship between them, on burning lines that glow the more they win and lash when they jerk. The way out is a tunnel of rings that run towards the ship. The threads of light that show fast flight turn red.

{{code: src/scenes/space/ambush_shown.cpp#ambush-shown}}

**Torn out.** The ship is thrown into ordinary space at 400 m/s and spins, more than once around in the first second. For 1.3 seconds nothing answers, and all of it only after 3.4. The camera usually follows the ship within a tenth of a second. Now it is let go and needs a second and a half, so one sees one's own ship turn over instead of a whirling sky. The marks on the screen are dead too, and flicker back. The raiders arrive only after that first helpless moment: being shot without a chance to steer is not thrilling, it is unfair.

**Three ways through it.** Whoever wins is let go like a stone from a sling and is there sooner. Whoever loses pays with half a shield, a piece of hull and the tumbling. Whoever sees it coming can let go on purpose: no tumbling, but the raiders come all the same.

{{code: src/game/ambush.cpp#ambush}}

## In our code

`src/game/sim/pull.*` is the contest and the tumbling, `src/game/ambush.*` decides when raiders come and what follows, `src/scenes/space/ambush_shown.cpp` shows it. `--set ambush=1` sends raiders on every trip; usually it is one trip in three, and never two in a row. With `approach=1` a program flies and struggles, with `approach=2` it does nothing.

## Checking it

How hard is it? `game_ambush` lets made-up hands try 300 times each. They see everything 0.3 seconds late, as people do.

| Hand | Gets away |
|---|---|
| does nothing | never |
| points at the way out | 200 of 300 |
| pulls past it | 300 of 300 |
| half a second late | 5 of 300 |

A struggle takes 9 to 17 seconds. The same test flies whole trips for each of the three endings, and 60 fights after an ambush with a middling pilot in the player's place: 44 were won.

## What went wrong

**Nobody could win.** With the first numbers a hand that pointed at the way out lost every single time. The drag alone was 13 degrees a second, and the drift came on top. A person would have blamed himself.

**Nobody came.** In the first film the raiders waited until the ship was 20,000 km from any ground, and in the second as well. From Kestrel to the mine there is hardly such a place. The pull would have begun five seconds before the goal.

## Further reading

- *Elite Dangerous* and its interdictions, which are the model for this one.
