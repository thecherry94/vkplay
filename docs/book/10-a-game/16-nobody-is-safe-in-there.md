# Nobody is safe in there

{{figure: figures/10-nest-dark.png}}

## Why

The first raiders of the nest could fly, aim and hide behind rocks. But whoever flew into one of their caves was safe. They circled outside, before the wall behind which he was, since [a pilot](03-pilots.md) of ours looks ahead, sees a rock, and goes round it. A cave has no round. The first player who tried it said what was wrong with that: it is *their* hideout, and one can sit in it in peace.

So they have to know the way. And once somebody dares to go in, there should be something in there that is worth it, and that is not the same each time.

## The idea

**Find the caves by asking for room.** The rules know a place as [a grid of distances](14-a-ship-that-is-half-done.md): how far is it from here to the nearest wall? Begin somewhere in the empty space and walk away from the nearest wall until another one is as close. Then you stand in the middle of a cave. Do that from a grid of places 36 metres apart, keep one place wherever none has been kept nearby, and you have a few hundred **nodes**, which lie along all caves like beads, though nobody has said where a cave is.

Two nodes that see each other, with twelve metres of room all along, are joined. Then the shortest way from each node to each other one is worked out once, by trying every node as a stopover:

{{code: src/game/sim/ways.cpp#ways}}

What is kept is only the *next* node for each pair. A pilot who cannot see whom he wants looks for a node near himself and one near the other, and reads off where to fly.

**Things that cannot fly are ships, too.** A turret, a reactor and a dish are three new kinds of ship that never leave their place. So everything that finds, aims at, hits and bursts ships does so with them, without a line of its own.

## The details

**Not from bead to bead.** Whoever flies from node to node wobbles along a cave. He looks along his way for the farthest of the next six nodes that he can see, and flies at that. Which node is his first is decided by the whole way, not by the distance to it. The nearest one may lead back; there another one is nearest, and that leads forth again.

**As fast as there is room.** Among walls a pilot flies at 42 m/s and 1.9 more for each metre to the nearest wall, and slower while he turns. When it is not his turn to attack, he waits round the corner. When he breaks off, he goes to some other place inside, 110 to 420 metres of flight away. Heavy ships are too wide. They stay outside and wait.

{{code: src/game/pilots/pilot.cpp#among-walls}}

**A turret is a nuisance, not a wall.** It needs 1.1 seconds to understand what it sees, turns by 42 degrees a second, fires for 0.9 seconds and rests for about 1.9. It aims at where somebody would be who flew on as he did half a second ago. Whoever stands still loses 1.8 % of his shield in a second to it, whoever flies past 1 %, and whoever turns hard next to nothing.

{{code: src/game/pilots/gunner.cpp#gunner}}

**Two things to break.** All turrets hang on one reactor, deep inside. When it bursts they are dead, and so are the lamps, in jerks, within a second and a half; what burns red has a battery. For this the nest has its lights twice: one thing with everything that shines, and the same once more in dark glass, and one takes the place of the other. The dish stands outside, thin and easy to hit. Leave it alone, and after one or two minutes they call for help, and a quarter of a minute later somebody falls out of fast flight.

**Found by everybody.** The way that pilots fly is good for a player, too. While they are awake a trail of lights hangs in the caves, from his ship to the reactor, pulled tight round every corner; each light hangs at so many metres before the end, so it stays where it is while one flies past. Dish and reactor have marks that show through rock. Without all that the first player who looked for them found neither: a dish of 50 metres is nothing on a rock of two kilometres.

{{code: src/scenes/space/hud.cpp#tasks}}

**Thrown anew.** After some hours a player knows a place by heart. So the rock has more than a visit needs: fifteen mounts for turrets, three cradles for the reactor, five slabs for the dish, four caves to come out of. At each visit it is thrown which of them are used, how many raiders there are and how well they fly (many bad ones, or few good ones), when they call, and who answers.

{{code: src/game/nest.cpp#nest-thrown}}

## In our code

`src/game/sim/ways.*` finds the ways of any place that has been measured; `place_things` asks for them on its own thread, a quarter of a second for the nest. `src/game/sim/den.*` reads where everything may stand. `src/game/pilots/gunner.*` is whoever sits at a turret. The numbers of the three new kinds are in `tuning.txt`. `--set visit=19` looks at the reactor of that visit, `20` at the dish, `21` at a turret.

## Checking it

`game_ways` sends a ball from each of ten places to each other one, inside and outside: all 90 ways lead there, never closer than ten metres to a wall. To ask for one takes 11 millionths of a second.

`game_nest` puts somebody into five caves, four times each, who cannot be hurt, and waits for a minute. Without the ways somebody finds him in 13 of 20 tries, by luck, when he comes in by the right cave. With them the first shot falls after ten seconds on average and after twenty at the latest, in all of the 20 tries. A raider hits a wall hard about once in three minutes.

Then middling pilots attack the nest. Of 80 fights they won 34; each took four and a half minutes on average. A person is better than that, or at least more cunning: only one of these pilots has ever thought of the reactor.

## What went wrong

**Back and forth.** One of the 90 ways ended 173 metres before its goal: from one place the nearest node led to the left, from two metres farther left another one led to the right. It had not happened with the first rock. Only a test that flies *all* ways finds such a pair.

**The reactor that everybody saw in the middle.** The test that compares what is seen and felt suddenly found a thing of 60 metres at the origin that nobody could feel. The file has the reactor in it, as a part to be put somewhere else. The test looked at everything in the file.

**A turret that was too fair.** The first gunner aimed so late that he never once hit somebody who flew a curve. That was measured, as "0.0 %", and it is no better than a turret that always hits: nobody would have looked at it twice.

**Too hard, three times.** Turrets, helpers and raiders that find their way are each a small thing. Together they left the test pilots 4 fights of 40, where it had been 22 before. The raiders became fewer, the helpers worse shots.

## Further reading

- R. Floyd: *Algorithm 97: Shortest Path* (1962): all pairs, in one line of three loops.
- A. Botea, B. Bonet and others on *compressed path databases*: what one does when the table of next steps gets too large.
