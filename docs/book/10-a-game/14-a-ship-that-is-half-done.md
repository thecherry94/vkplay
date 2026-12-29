# A ship that is half done

{{figure: figures/10-yard.png}}

## Why

A lane needs two ends, and a neighbourhood needs more than two places. The third one had to look like neither of the others from far away: [Kestrel](02-rules-that-tell-what-happened.md) is a wheel, the [mine](11-a-mine-out-of-formulas.md) is a rock. So here is a cage of girders, open to one side, and in it a cruiser of more than a kilometre that somebody is still building.

## The idea

**One number says how far they are.** A hull is a tube whose outline changes from bow to stern. It is cut into frames of 24 metres and twenty strips around, so into some nine hundred plates. Up to a certain place all of them are on, behind another one there are only ribs. In between chance decides, and the farther back, the fewer. A plate whose neighbour towards the bow is there is a little more likely to be there as well, for that is how people work: from one plate to the next.

The paint tells the same story. In front it is old: white, dark, windows, a blue band. Towards the edge more and more plates are in primer, yellow-green and red. So one sees at a glance which way the work goes, though nothing says so.

{{code: tools/space/shipyard.py#half-done}}

The same function builds three ships. The two corvettes behind the dock are as good as done and hardly begun: other numbers, a fifth of the size.

## The details

**One flies into it.** Its middle is a way 80 metres wide between the decks, from the open stern to a wall with a door. What is solid was [measured](11-a-mine-out-of-formulas.md) like the mine, only finer, in cells of five metres, and everything is a metre thicker than what one sees. At the stern one can also slip out between two ribs, but only just: at the best places there are nearly 10 metres of room to either side, and a fighter needs a little over 7.

**Tugs** fetch a piece of the hull from the stores, carry it round the end of the dock and in through the stern, turn behind the door, and come back with empty hands. Their way is one closed curve through 25 corners. The curve counts in the square roots of the distances between corners. With equal steps instead, a curve swings out wherever a long piece meets a short one. Each corner has a speed, and a table says where one is after which share of the round; so all six follow from the clock.

{{code: src/scenes/space/yard_shown.cpp#yard}}

**Light.** 77 small floodlights hang in the arches. They are only bright boxes: six [large lamps](../06-moving-worlds/12-lamps-that-come-and-go.md) stand for all of them. Robots weld for some seconds, stop, and go on elsewhere, and each arc is a lamp of its own.

## In our code

`tools/space/shipyard.py` writes the file, with the parts of the stations in `girders.py`; `tools/space/hulls.py assets only=shipyard` measures it. `src/scenes/space/yard_shown.*` is what moves there. In `assets/game/system.txt` it is one line for the place and two for its lanes; what stands at a place is said by `file=`. `--set visit=8..11` looks at it: before the dock, among the ribs, from behind, over the bow. `--set approach=4` rides all three lanes, round and round.

## Checking it

`space_steering_and_marks` flies all tugs through a whole round in 9000 steps: none comes closer than 9 metres to the yard, or 3 with a piece in its hands, none turns faster than 33 degrees a second, and two never meet within 41 metres. It also asks whether robots' hands are at the hull and whether what is done is closed. Hands moved by 20 metres, or a corner of the way moved into the decks, are noticed. `space_yard_is_what_is_felt` sends rays at the yard, and balls of 2.5 metres, for a thin ray slips past a girder and a ship may not: of 10,000 balls that should hit something, one gets through. `game_system` knows that the three places are 51,000 to 58,000 km apart and that no world is in the way of a lane.

## What went wrong

**Ships flew through girders.** The mine is a rock, and cells of eight metres are fine enough for a rock. A girder two metres thick lies between the middles of such cells. Each of them says "three or four metres from here", and so does everything between them: nowhere is the distance zero. Of a hundred balls as large as a part of a ship, twelve went through what one sees. In cells of five metres, and a metre thicker, one in ten thousand does.

**The computer froze.** To measure a surface the tool strews points over each triangle. It took as many across as along, which is right for triangles that are about as wide as long. A strut is a hundred times longer than wide. So the yard had 86 million points, in gigabytes of memory; Claude ran three such measurements at once, beside a film, and Philipp had to restart the computer. Now a triangle gets as many points across as it is wide, the largest measurement needs 2 GB, and each may take 6 at most: then the tool fails, and not the desktop.

**The bow was hollow.** The finished part had a hall with a door, and between that hall and the hull there was a gap of some metres all around. To the eye it was closed. The measuring pours water in from outside, and it ran through the gap into the whole bow: a kilometre of ship with nothing in it. Now a wall behind the hall reaches the hull.

**Tugs that turned on the spot.** At both ends of the way there was a single corner, and the curve passed it as a needle's eye: 1056 degrees a second, and one step in which a tug flew sideways. Five corners on a half circle make a turn of 33. No picture had shown it; the test that counts degrees did, at its first run.

**A door like a sun.** The far wall of the hall was one glowing sheet of 120 by 60 metres. From inside the ribs there was a white hole at the end, and nothing else could be seen. Now that wall is dark, with four lamps on it. Light falls on things; it is seldom a thing itself.

## Further reading

- E. Catmull, R. Rom: *A class of local interpolating splines* (1974): curves through given points.
- C. Yuksel, S. Schaefer, J. Keyser: *Parameterization and applications of Catmull-Rom curves* (2011): why to count in square roots of distances.
