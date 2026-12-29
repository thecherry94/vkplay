# Faster than light, by hand

## Why

From the station to the nearest moon it is 61,000 km. With the boost of our fighter that is 42 hours. Games solve that in two ways: they put the moon next door, or they cut from one place to the other. We want neither. One shall see how far it is, and steer all the way.

## The idea

**As fast as there is room.** Beside a station 400 m/s are much. Between two planets the speed of light is a crawl. So there is no one speed for a fast drive. It takes a share of the way: each second a third of the distance to whatever is nearest. Close to something one is slow, by itself, and far from everything one is fast without end.

**What follows from that.** Whoever covers a third of the distance every second takes the same time from 4 km to 40 as from 40 million to 400 million. So each ten times farther costs seven seconds on the way out and seven on the way in, and a trip to a planet takes hardly twice as long as one to a moon:

| Distance | Time | Top speed |
|---|---|---|
| 60,000 km | 49 s | 9,990 km/s |
| 384,000 km | 61 s | 64,000 km/s |
| 150 million km | 96 s | 83 times light |
| 780 million km | 106 s | 433 times light |

And nobody has to brake. In a well-known game one had to begin that seven seconds before the goal, or fly past it.

## The details

**A reason to steer.** If the straight line were always the best, one would point at a dot and wait. So whoever passes close to a moon, lower than a third of its radius, is thrown on: for twenty seconds nothing that lies behind holds the ship back, and the share is larger. In the test a trip past a moon takes 85 seconds straight on and 67 around it.

{{code: src/game/sim/drive.cpp#drive-step}}

**Two hundred kilometres above a ground** the drive lets go. It could never have reached the ground: the closer, the slower.

**Places come and go.** What stands at a place, five thousand rocks and a station, is there from 1500 km on. From so far away the station is a pixel wide, so nobody sees it come. Which rock lies where is worked out by another thread before that.

{{code: src/game/journey.cpp#journey-step}}

**The middle goes along.** Near a place the [middle of the picture](04-a-middle-that-travels.md) jumps after the ship every 2 km. In fast flight that would be in every frame, by thousands of kilometres. But then there is nothing near that could stay behind. So the middle simply goes along with the ship, and to the picture the ship rests while the worlds around it grow.

**Lines.** Nothing passes close by out there, so nothing would tell that one flies. Threads of light come out of the point one flies to and run past. Each one follows from the clock and its number, and nothing is remembered.

{{code: src/scenes/space/fight_shown.cpp#lines-of-speed}}

**A tap, or a hold.** Between a station and somebody who calls for help lie some kilometres: too far for engines, and too near for a flight to the planets. So the drive has two uses on one key. A tap gives a cruise that never gets faster than 12 km/s. It brakes for whatever the nose points at, also for a small station or a ship under attack, and lets go there. Whoever holds the key gets the whole drive, at the start or later on, without a break. That was the player's idea.

{{code: src/game/journey.cpp#tap-or-hold}}

**Everything goes on.** During a cruise the world around the station keeps its steps, and so it does during the first 300 km of the whole drive: raiders fight on, a patrol comes, freighters fly. Only then is it left behind. To those who fight, the player is out of reach meanwhile.

{{code: src/game/journey.cpp#passes-by}}

**A right to exist.** With the cruise the [highway](19-everybody-is-on-his-way.md) was no longer worth the way to it: 1.4 km/s against 12. Whoever builds something new has to look at what it makes useless. Three things put that right.

*A limit.* Around everything where people live a drive may do no more than 450 m/s, and the limit grows with the square of the distance until it is gone 3.8 km out. So the speed is to be had between stations and not beside them. Raiders put up no signs.

{{code: src/game/journey.cpp#speed-limit}}

*The highway itself.* It now carries the player at up to 6 km/s, above all who earn their money there, and slows down near a station, so that he can get off. In the test a way between two neighbours takes 9 seconds with one's own drive, three of them until it is loaded, and less than 5 along the highway, once one is in it.

*Fuel.* The highway and the lanes are free, and one's own drive is not. A tank is good for five long trips. A station sells what it has in its stores, for the price that follows from them, so a tanker that did not arrive is noticed. Without fuel nobody is stranded: the drive then runs weakly, and a trip takes twice as long.

{{code: src/game/life/purse.cpp#fuel}}

**A burst.** Between 400 metres a second and the cruise there was nothing. Two kilometres are a boring way for the one and not worth the three seconds in which the other loads, and in a fight nobody
could change his mind quickly. So a ship stores three bursts. One of them swells to 2000 metres a second within a third of a second and lets go again over more than one: two kilometres in less than two seconds. The
yard sells nozzles for 3600 and 6000. With a hand on the keys for the sides or back it is a kick that way, slower and 700 metres long, whatever the nozzles are: enough to leave a line of fire, and not
the fight. The nose turns freely meanwhile.

At first it was there at once and gone at once. Philipp called it clunky, and the sound cut off. The curve is soft at both ends now, the camera follows the speed and not the key, and what had been cut
off was not the sound of the burst: the loop of the ordinary boost ran below it, and stopped.
The next sound had a deep tone that climbed and fell with the speed, and was "a car engine now lol". Thrust has no pitch. It is noise, even and wide, that gets louder and darker.

Its speed is a curve over time and not a force, so the end is as certain as the beginning, also for somebody who drifts. And since no hand is quick enough at 50 metres a step, the ship looks ahead for
him: the fewer metres are free, the slower it may be. Before a rock it ends as an ordinary flight, with room to turn away.

{{code: src/game/sim/burst.cpp#burst}}

Raiders have it as well, and answer a burst with a burst. At first they used it on whoever was far away. Pilots of our own won 58 of 100 fights before and after, so all seemed well. But the made-up hand of
`check_hand`, which is as late as a person's, had 75 seconds of a fight instead of 90 and hit less: they were upon it before it could aim.

## In our code

`src/game/sim/system.*` reads the star system from `assets/game/system.txt`, `src/game/sim/drive.*` is the drive, `src/game/journey.*` puts both around a fight that may or may not happen. None of it knows a graphics card.

## Checking it

`game_fast_drive` flies the four trips of the table. It flies a thousand more by chance, half of them aimed at the ground of some world: none came lower than 186 km. `game_journey` flies from the station to the mine and back with the wingman beside it, and counts that each place came and went once. On the card a whole trip at 2560x1440 took 3.9 ms a frame in the median, 5.1 for all but one frame in a hundred.

## What went wrong

**There already.** The first trip in the test ended after a moment, with a cheerful "arrived". One begins three kilometres from the station and looks at it, so one was flying towards a place, and close to it. Now whoever has a goal arrives only there.

**A curve that lost.** At first the swing around a moon only made the share larger, from a third to nearly a half. It took 1.6 seconds longer than the straight line, since close to the moon the ship is slow, and on the way out it is held back once more. What had to go was the holding back.

**All gone.** Somebody called for help near Kestrel, a few kilometres away, and the player used the fast drive to get there. "When I exited cruise mode they were all gone." Setting off had always meant a new trip, and a new trip clears away what belongs to the old one. That was right for a flight to another planet, and nobody had thought of a flight around the corner.

**A limit without an end.** At first the zone of a station was seven kilometres wide. Neighbours stand some ten kilometres apart, so two zones met in the middle, and the fastest cruise between them reached 3.8 km/s of its 12. The number had been chosen for one station, and there are nine.

## Further reading

- *Elite Dangerous* and its supercruise, for a speed that follows from what is near; *Freelancer* for flying with a mouse.
