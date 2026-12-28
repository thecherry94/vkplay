# Rules that tell what happened

## Why

A laser hits a shield. The rules take some of the shield away. Somebody has to draw the beam, light up the shield where it was hit, play a sound, shake the camera if it was one's own ship, and perhaps remember that these two were friends until now.

If the rule does all of that itself, it knows the renderer, the sound and the politics. Then it cannot run without them, and two thousand fights for a test would need two thousand times a picture. If the others look at the world and guess, they miss things: a shield that has lost a tenth may have been hit once or five times, and from any side.

## The idea

**The rules tell, and nobody answers.** A step gives back a list of what happened in it: *a beam from here to there; ship 7 was hit on its shield by ship 3, at this place, on this side, and lost so much; ship 7 is gone.* Whoever draws reads the list and does what it likes with it. The rules never ask whether anybody has read it. So the
fight is the same with a picture, without one, and in a recording.

**A way, not a place.** At 120 steps a second a shot of the gun gets 9 metres further in each. A rock may be 2 metres thick. If one only looked where the shot is after every step, it would pass through most of them. So whatever moves is asked about its whole way: when does a ball that goes from here to there touch that other ball for the first time? If both move, one of them is taken as standing,
and the other gets the difference of both ways.

**Rock, ship, shot: all balls.** A rock is one ball, a ship three in a row, and while its shield is up it is one large one. For the first fights that was enough (what became of it stands below, *What one hits is what one sees*), and a ball is the only body whose question has an answer in one line.

## The details

**When do they touch?** One is at **f**, seen from the middle of the other, and goes by **w** in this step. After a share t of the step they are |**f** + t **w**| apart, and they touch when that is the sum of both radii r. That is a square equation for t:

    a = w · w
    b = f · w
    c = f · f − r · r
    t = c / (√(b · b − a · c) − b)

School teaches it with a at the bottom of the fraction. This form is the same, but it stays exact when the way is short, and most ways are. And two questions come before it. Does it go away from the ball? Then it touches nothing, even if it is inside, or nobody would ever get out. Is it inside already? Then the answer is *now*.

{{code: src/game/sim/touch.cpp#sweep}}

**Five thousand rocks.** Nobody can ask all of them for every shot. The space is cut into cubes of 250 metres, and each knows its rocks. A way asks the cubes that it goes through. A test compares the answers with those of a search through all rocks, for ten thousand ways.

**Pushed out, or put back.** A ship that has met a rock is stopped there, thrown back, and loses hull by how much its speed has changed. Then it may still be inside, because it has turned as well. So it is pushed out of the deepest one, again and again, up to sixteen times. Between several rocks this can go in circles. For that there is a last way out that always works: it came from
somewhere, and where it was one step ago there was room. So it is put back there, and stands still.

{{code: src/game/sim/touch.cpp#out-again}}

**A shape that is no ball.** Rocks may be balls, a space station may not: one flies through its ring and into its hall. So it has one function that answers a single question: from this place, how far is it to the surface? For a box or a rod that is a line of arithmetic, for many of them it is the smallest answer. Inside, the answer is negative. The direction in which it grows fastest is the direction in which the wall pushes. A ship is three balls, and a ball touches the wall when the distance of its middle equals its radius.

A ray uses the same question. If nothing is closer than 40 metres, one may go 40 metres without looking, ask again, and so on: large steps through empty space, small ones along a wall. Shots, missiles, lasers, pieces of wrecks and the eyes of pilots all ask the function that knew only rocks before, and none of them had to be changed for it.
{{code: src/game/sim/station.cpp#march}}

The answer may be too small, never too large, or a ray jumps through a wall. That allows shortcuts: far from the ring its box is good enough, and close to it only the two nearest of its 48 sectors count.
{{code: src/game/sim/station.cpp#sector}}

The station turns, once in 48 seconds. Its speed at the place of the hit is taken off the ship's before anybody asks how hard it was, so a spoke that comes round takes along a ship that rests in its way. Cosine and sine come from a series of our own: those of two libraries differ in the last digit, and a recorded fight would end otherwise on the other computer.

**Where to aim.** Seen from the shooter, the target is at **p** and moves with **v**, the difference of both speeds. A shot with the speed s is there after a time t if |**p** + **v** t| = s t. The same kind of equation, and its answer is the mark on the screen: aim there, and if the other flies on as before, it is hit. Shots carry the speed of their ship, otherwise that mark would be wrong for everybody who moves.

{{code: src/game/sim/weapons.cpp#lead}}

**A missile that is beaten by timing.** It flies to where both will meet, but it can turn only by so many degrees a second. That one number decides whether missiles are fun. We let 6 missiles at a time hunt somebody who turns away hard, with boost, so many seconds before the hit, and counted those that missed:

| turning, degrees a second | 0.4 s | 0.5 s | 0.6 s | 0.8 s | 1.0 s | 1.7 s | 2.5 s |
|---|---|---|---|---|---|---|---|
| 8 | 0 | 6 | 6 | 6 | 6 | 6 | 6 |
| 12 | 0 | 6 | 6 | 6 | 6 | 6 | 6 |
| 16 | 0 | 0 | 6 | 6 | 6 | 6 | 0 |
| 22 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |

At 22 nobody escapes, and at 8 anybody does who does something at any time. In between lies what one wants: at 16 there is a *moment*. Whoever turns too early gives it time to follow, and who turns too late has not got far enough. Between six tenths and a second and a half before the hit one is rid of it. A flare works at any of these times, but there are only a few.

{{code: src/game/sim/weapons.cpp#missile}}

**Shield, then hull.** The shield takes points first, and what is too much for it goes on to the hull in the same moment. A laser counts one and a half against shields and little against hulls, and the gun the other way round. So one does two things in turn. After four seconds without a hit the shield comes back. The hull never does. Whoever breaks off in time is as good as new, but for the scratches.

**Nobody is mentioned who is gone.** Ships know each other by numbers that are never given out twice: *the one my missile follows, the one who has hit me*. A ship can vanish in the same step in which it is hit, shoots, and is followed. So ships are taken away at one single place, at the end of the step, and there every number that names one of them becomes 0, nobody.

{{code: src/game/sim/weapons.cpp#forget}}

**What one hits is what one sees.** As a ball a light ship's shield was 17 times as large as the ship looks from behind, and without a shield the three balls had no wings, and no outer half of the heavy ship's engines. So every ship is measured now. `tools/space/hulls.py` reads the file that is drawn, and writes down for the middles of small cubes, 40 centimetres wide, how far each is from the hull. The station's question again, but the answer comes out of a table, mixed from the eight cubes around a place:

{{code: src/game/sim/hull.cpp#way-to-hull}}

Inside or outside is the hard part, since a ship out of Blender is a skin with slits and hollows, and what nobody can see was cut away. So the space around it is filled as if with water that keeps a hand's breadth away from every surface. It cannot get through a slit. What it has not reached, less that breadth, is inside:

{{code: tools/space/hulls.py#measured}}

A shield is then nothing but all places 1.2 metres from the hull. A shot meets it, or the hull:

{{code: src/game/sim/weapons.cpp#who-is-hit}}

A rock is still a ball, and it has to meet a ship on the whole way of a step. For that the same program fills each hull with 32 balls. They hold nine tenths of it, wings included.

The smaller target had its price: a made-up hand with a mouse hit a third less often. Laser and gun now forgive 2.5 metres instead of 1.5, and the hand hits about as often as before.

## In our code

The whole order of a step, in one screen: {{code: src/game/sim/world.cpp#step}}

What a hit costs, and the events that it tells: {{code: src/game/sim/weapons.cpp#hurt}}

All numbers are in `assets/game/tuning.txt`, each with limits in the program: {{code: src/game/sim/tuning.cpp#table}}

The file is looked at once a second, and read again if it has changed. So one can try another number in the middle of a fight. An editor may be caught while it is writing. Then the file ends somewhere, perhaps in the middle of `180`, and `18` is a good number, too. So a file only counts if every number is there, once, and if the last line has an end. Otherwise the last good numbers stay, and the log says which line is wrong.

## Checking it

`check_station` compares the station of the rules with the one that is seen, by 200,000 rays: 99 of 100 meet the visible surface less than 2.8 metres before the felt one, and half of them are stopped at most 1.2 metres before they see it. Its lattices are blocks for the rules, since no ship fits between the beams.

`game_touch`: ships that ram rocks of 1 to 200 metres with up to 400 metres a second, and one that is caught between six of them and turns wildly for a minute. Is anybody ever inside? `game_weapons`: does what is aimed at the mark hit at 200, 800 and 1500 metres? How long does somebody last under a steady laser? A light enemy 6.7 seconds, the player under two enemies 23. And three ships and
a missile vanish in the same step, in every combination and every order of the list; no number may name anybody who is gone, then and for twelve seconds after. `game_tuning` cuts the file off after every single byte.

## What went wrong

- **A test in which nothing happened.** Twelve whole fights around the station: no hit in 1757 seconds. That was too good. The fights had wandered off, nobody had been closer to a wall than 126 metres, and pilots who could not see the station did just as well. Now the station is put between both sides whenever a wave comes. Pilots who see it hit it 24 times in 1800 seconds and lose no ship; blind ones 838 times in 655 seconds, and 18 ships.
- **The floor that was somewhere else.** The program that builds what one sees and the rules have the same numbers in two files. The hall was 18 metres too deep in the rules, because a deck that was meant as a collar closes it. No test of the rules could know; `check_station`, which sends rays at both, said it at once.
**Nobody could shake off a missile.** With the first numbers, 28 degrees a second and a fuse that goes off at 8 metres, 36 of 36 hit. The mistake was to think of the missile as slow to turn. At 520 metres a second even 28 degrees are 254 metres per second squared, as much as the best a fighter has. What is a bad turner has to be calculated from its speed.

**A test that tested nothing.** To see whether the last way out of rocks works, a ship pushed into a gap between four of them. All was well. All was still well when that way out was removed: it had never been needed. Now the ship sits in a cage in which it fits only aslant, and without the last way out the test fails after eleven steps.

**Follows nobody, one step late.** When a flare burns out, whatever follows it has to forget it. That line could be removed as well, and no test minded, because a missile finds out by itself one step later. One step is enough for whoever draws the picture and looks up a number that names nobody. Now a test looks after every single step.

**Empty space that stopped shots.** The box of cubes around a ship ended 2.8 metres from it. Beyond the box the rule answers with a distance that is certainly not too large, which is right for a shot that has far to go. But a shield 1.2 metres above the hull and weapons that forgive 2.5 metres ask for 3.7, and out there the careful answer was already less than that. Test shots 8 metres above a fighter hit it. The box is 4.8 metres larger than the ship now, on every side.

## Further reading

- Christer Ericson, *Real-Time Collision Detection*, Morgan Kaufmann 2005, chapter 5: moving balls, and much more.
- George M. Siouris, *Missile Guidance and Control Systems*, Springer 2004: what real ones do.
- Robert Nystrom, *Game Programming Patterns*, chapter "Event Queue": <https://gameprogrammingpatterns.com/event-queue.html>
