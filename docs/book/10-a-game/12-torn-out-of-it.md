# Torn out of it

{{figure: figures/10-pull.png}}

## Why

Our star system was beautiful, and nothing happened in it. Fights should happen on the way: raiders who catch somebody in fast flight and drag him out. Philipp set the measure: one should "actually feel like you have to fight against the enemy", and whoever fails should feel "ripped out of it, tumbling about".

A dice roll with a picture would not do. It has to be a contest that hands decide.

## The idea

**A tug of war.** One number says who is winning, from 0 to 1, and it begins in the middle. Ahead of the ship a way out drifts about. As long as the nose is in it the number climbs, else it falls. At 1 one is free, at 0 one is torn out.

**The ship has to pull back.** If one only had to follow a drifting mark, that would be a test of patience. So the raiders drag the nose away from the way out all the time, by some ten degrees a second, and every second or two they jerk it aside by several degrees at once. Whoever just points at the mark stays behind it. One has to pull past it. That is what makes it feel like strength.

{{code: src/game/sim/pull.cpp#pull}}

## The details

**It ends.** After 14 seconds the raiders pull harder with each one that passes. Nobody hangs between them for longer than half a minute.

**It can be seen who does it.** The raiders come up from behind and take the ship between them, on burning lines that glow the more they win and lash when they jerk. The way out is a tunnel of rings that run towards the ship. The threads of light that show fast flight turn red.

{{code: src/scenes/space/ambush_shown.cpp#ambush-shown}}

**Torn out.** The ship is thrown into ordinary space at 400 m/s and spins, more than once around in the first second. For 1.3 seconds nothing answers, and all of it only after 3.4. The camera usually follows the ship within a tenth of a second. Now it is let go and needs a second and a half, so one sees one's own ship turn over instead of a whirling sky. The marks on the screen are dead too, and flicker back. The raiders arrive only after that first helpless moment: being shot without a chance to steer is not thrilling, it is unfair.

**Ranks.** After his first flight Philipp said that getting away was a little too easy, "but maybe that is just easy difficulty novice raiders". So it is now. Novices pull with 1.15 times the strength he had met, veterans with 1.45, aces with 1.65. That does not sound like much. But there is a threshold: whoever steers just as fast as he is dragged stays where he is, and a little more makes the difference between always and never. So each pull is up to a twelfth stronger or weaker than its rank says. One reads who is coming before they are there.

**Three ways through it.** Whoever wins is let go like a stone from a sling and is there sooner. Whoever loses pays with half a shield, a piece of hull and the tumbling. Whoever sees it coming can let go on purpose: no tumbling, but the raiders come all the same.

{{code: src/game/ambush.cpp#ambush}}

**Flung away.** At first the raiders came out of fast flight a kilometre behind, two seconds later, and were upon somebody whose controls had not come back. Philipp wanted a rest of that speed: now the
ship leaves the place at some 3000 metres a second, to one side, spinning, and is three or four kilometres away before it answers again. Its friends go with it. Those who have done it feel the jolt as well:
they turn by a fraction of what it does, and what they had stored for a burst is gone for three seconds. In 60 tries the first of them could shoot after 6 to 10 seconds. That is time to turn round, to
choose one, or to run; but not to leave, since the drive is out for nine seconds.

{{code: src/game/ambush.cpp#flung}}

## Signals

An ambush comes to the player. A signal is the other way round: he may go and see. On each longer trip there are two beside the way, a twentieth to a ninth of its length off it. From far away all are alike. From 1000 km on one hears what each says it is.

- **A wreck**: a freighter among its pieces. Whoever flies into its middle finds missiles, flares and plates for the hull.
- **A distress call**: a damaged fighter and three raiders. If it lives it stays, and whoever has lost his wingman has a new one.
- **The same distress call**, but it comes from a buoy, and seconds later raiders are there. Nothing tells the two apart.

**Getting there.** The drive minds what is near, but signals would slow down everybody who passes one. So it minds a signal only for whoever flies at it, within 4 degrees of the nose, or has made it his goal by looking at it and pressing a key. Then it brakes as it does for a station. And whoever brings the mouse to the middle is turned to his goal, if it was less than 8 degrees off: at such speeds a hand trembles past anything.

{{code: src/game/signs.cpp#signs}}

{{figure: figures/10-wreck.png}}

## In our code

`src/game/sim/pull.*` is the contest and the tumbling, `src/game/ambush.*` decides when raiders come and what follows, `src/scenes/space/ambush_shown.cpp` shows it, `src/game/signs.*` and `signs_shown.cpp` are the signals (`--set signs=1` to `3`: only wrecks, calls or traps). `--set ambush=1` sends raiders on every trip; usually it is one trip in three, and never two in a row. With `approach=1` a program flies and struggles, with `approach=2` it does nothing.

## Checking it

How hard is it? `game_ambush` lets made-up hands try 300 times each. They see everything late, as people do, and steer more or less hard at what they saw. How often they get away:

| Hand | Novices | Veterans | Aces |
|---|---|---|---|
| does nothing | 0 % | | |
| only points at the way out, 0.30 s late | 11 % | | |
| pulls past it, 0.30 s late | 72 % | 1 % | |
| pulls hard, 0.22 s late | 100 % | 83 % | 23 % |
| pulls very hard, 0.18 s late | | | 91 % |

The same test flies whole trips for each of the three endings, and 40 fights against each rank with a middling pilot in the player's place. He won 30 against novices, 25 against veterans and 23 against aces. It also visits 24 signals: 7 wrecks were emptied, 6 of 7 callers saved, 10 traps sprung.

## What went wrong

**Nobody could win.** With the first numbers a hand that pointed at the way out lost every single time. The drag alone was 13 degrees a second, and the drift came on top. A person would have blamed himself.

**Aces were the easiest.** At first only two of them came, for they were so good. An average pilot and his wingman won 39 of 40 fights against them. Numbers count for more than skill, so now three come.

**Forgotten signals.** Philipp chose one, was torn out by aces on the way, fled into fast flight at once, "but I kept shooting past the signals". Each time the drive went, all signals were thrown away and new ones made; and as his goal was one of the old ones, none were made at all. Nothing was left to brake for. A test that flies it as he did reached 0 of 12. Now it is 12.

**Always the same dice.** He also met nobody but aces. Each start of the program began with the same number for chance. Now a window takes the clock.

**Nobody came.** In the first film the raiders waited until the ship was 20,000 km from any ground, and in the second as well. From Kestrel to the mine there is hardly such a place. The pull would have begun five seconds before the goal.

## Further reading

- *Elite Dangerous* and its interdictions, which are the model for this one.
