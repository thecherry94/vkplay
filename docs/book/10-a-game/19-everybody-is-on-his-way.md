# Everybody is on his way

{{figure: figures/10-life.png}}

## Why

Around our station flew six boats that went in and out and never carried anything. The player noticed at once that the place was a stage. What he asked for was a living system: many more ships, more stations close by, and underneath a real economy, so that a freighter that is shot is missed by somebody.

Hundreds of ships that decide, steer and avoid each other, 120 times a second, would eat the time of a whole picture. And most of them are ten kilometres away, where they are dots.

## The idea

**It is a list, not a simulation of flight.** A craft decides once, when something has ended: a load is delivered, a hold is full. From then on its whole way is known, and so is the moment at which it arrives. Where it is in between is not simulated at all. It is worked out when somebody asks.

So the clock jumps from one event to the next. Four hours with 200 craft and about 17,000 trips take a second to calculate, and it is the same whether one asks once or a thousand times on the way. When the player is somewhere else, life goes on without him and costs nothing until he looks.

**Everything is needed by somebody.** Each station turns some wares into others. The smelter takes ore and fuel and makes plates, the farm takes ice and makes food, the port takes plates and builds parts. A trader looks for the place that has been waiting longest for something that lies near by, and puts it aside at once, or ten of them would come for the same forty tonnes. Nobody has written down who flies where. Shoot the ore on its way, and a while later plates get scarce.

{{code: src/game/life/life.cpp#decides}}

**Only who is near is real.** Within 3.2 kilometres a craft becomes a ship like any other, with a hull that can be hit and touched. It just does not steer: the list tells it in each step where it is. If it is gone in the next step, somebody has shot it, and the list hears of that.

{{code: src/game/life/traffic.cpp#traffic}}

## The details

**A way with corners, and nobody who flies them.** A course is a chain of straight pieces: out of the dock, past whatever stands in the way, in at the other dock. A ship on it is where the *mean* of some hundred metres of that chain is, before and behind. So a corner becomes a bend by itself. The width of that mean shrinks to nothing at both ends, where the ship has to be exactly at the dock. It looks in the direction in which that mean moves.

This breaks where a chain turns back on itself. In the middle of such a corner the mean stands still for a moment and then goes the other way, and the ship spins round within a frame. So the finished way is measured: how far does the mean move, compared with the metres it stands for? One is straight on, zero is a turn on the spot. If it is below 0.42, another way is drawn by chance, and the best of twenty is taken.

{{code: src/game/life/life.cpp#course}}

**The highway** is a closed curve past all stations, and a second one beside it for the other way. It is drawn through one point on the inner side of each station, bent away from whatever it comes too close to, and then smoothed until it turns by less than 40 degrees a second at 1400 metres a second. To the list it is just a part of a course on which one is faster. Only ships up to 50 metres fit in, so the large ones are seen where they belong: slow, between the stations.

{{code: src/game/life/highway.cpp#highway}}

The player is taken in when he flies into it in roughly the right direction. Then he can no longer steer his way, but he can push himself aside, as on a spring. Hold it for a second and he is out through the side.

**Groups fly rounds, and decide nothing.** A patrol in formation is one closed curve and a number of metres along it. Each ship has a place beside and behind the first one, counted in *its* frame, so all of them lean into a bend together. That is cheaper than one trader, and it looks as if somebody had practised it.

**A gate is a door, not a wall.** Whoever flies into the first ring of a lane is gone from the list, but not from the picture: for six more seconds he is drawn ahead of the ring, `v t + 45 t^4` metres, so that he goes away with 100 metres a second and ends with 40 kilometres. Whoever comes back is the same film run backwards, on the other track.

**What is said on the radio is true.** When nobody fights, somebody near by reads out what he is doing: his name, his load, where to. The answer names the berth to which he will really fly. No sentence about a load is invented, since there is always one to be told.

{{code: src/game/life/talk.cpp#talk}}

**Raiders** choose somebody large with something in his hold, up to seven kilometres away, so that one has to get there. Two of them stay with their prey whatever happens, and the third one turns to the player if he comes close. After 22 seconds two fighters of the patrol arrive.

{{code: src/game/life/raid.cpp#raid}}

## In our code

`src/game/life` has all of it, and none of it knows how anything looks: `life.*` the list, `posts.*` what each station needs, `highway.*`, `traffic.*` the real ships, `raid.*`, `talk.*`. `src/scenes/space/traffic_shown.cpp` draws it. The stations and ships are built by `tools/space/outposts.py`. Where a station's docks are stands in `assets/game/places/<name>.docks`, written by the same program.

## Checking it

{{code: src/scenes/space/traffic_shown.cpp#traffic-shown}}

`game_life` lets four hours pass and asks whether every ware is carried and every station can work. It follows all craft for 25 minutes, 30 looks a second: nobody may jump, spin, fly through a station (measured against its real shape) or into another one. It shoots a freighter and looks whether exactly its load is missing. It flies into the highway and out again, and lets twelve raids happen before a player who only watches. Two of the twelve freighters got away, nine were lost, and one was still being shot at after two and a half minutes. So it matters whether somebody comes. Without any ore, 1,600 tonnes of plates are carried in four hours instead of 13,500.

Every program that builds craft asks `tools/space/whole.py` two questions, whenever it runs. First: does anything hang in space? Triangles that share corners are a piece, pieces that come within 10 cm of each other hold on to each other, and in the end everything must be one group. Second: does one see into it from behind? A surface has one side, and from the other one looks right through it. So points are thrown on all surfaces, each ship is looked at from 42 sides, and wherever the closest point shows its back, over at least three pixels, something is open. Both answers take one to six seconds for a ship. On the ships as they were before, they found whatever somebody had seen hanging or open, and four things more: the cabin of the tanker, the engine at the liner's stern, the green lamps over the ferry's doors and 118 containers, each 30 cm above the next. What they do not find is a thing in the wrong place that touches something all the same, such as a wing that came out on the other side of its end plate.

One step of the rules beside the port, with up to 47 real ships near, takes 0.05 ms. The picture, 2560x1440 on an RTX 3080 with 540 lines rendered, frames 60 to 500, by the clock:

| where one looks | median | 99 of 100 |
|---|---|---|
| all of Kestrel | 4.46 ms | 5.27 |
| the patrol's station | 4.32 ms | 5.23 |
| the smelter | 4.49 ms | 5.33 |
| the farm | 4.40 ms | 5.27 |
| in the highway | 4.14 ms | 5.09 |

## What went wrong

**Ships that spun like tops.** The first version turned some of them by 2240 degrees a second. Sharp corners were only half of it. The other half climbed almost straight up: whoever does that has no heading, so a tiny sway to the side turned the ship half round. Now only the level part of the movement counts when a way is measured.

**A spring in front of the station.** The highway first had the heavy rings of the long lanes, 400 metres apart. From outside it looked like a coil lying across the picture, and one no longer saw the station. Now a ring is a slim hoop, they stand 800 metres apart, and some thin lines of light between them say "tube" better than any amount of steel.

**A berth that did not exist.** Gates got a second row of docks, for whoever comes out. A ship that began its life at a gate could be put into the second row at once, and then its number was moved by a row once more. The course to a berth behind the end of the list was as long as whatever lay in memory there, and the program measured it in steps of 40 metres, for ever.

**Raiders who did not care for their prey.** In the first test they flew past the freighter and shot the player, who was only watching. The rules for giving out attackers knew two kinds of people, us and them. Whoever only has his own business was nobody's enemy, and sometimes the closest one of them was attacked by mistake.

**Close, but not there.** A test said that at any moment about three pairs of craft were almost inside each other. All of them had flown into a lane and were in truth at another planet. A thing that is not there still has a place in a list, and every question has to ask first whether it is there.

**Shapes of yesterday.** The ships were built anew after their shapes had been measured, and four of them had come out a little different. One would have hit a freighter where it was not. The test that compares both found it, but only at the second try: at the first one a wrong pattern had chosen no test at all, and "no failures" looked like good news.

**Boxes without corners.** `box` in `tools/space/girders.py` takes the edges off a box: six sides, twelve narrow strips. Where three strips meet, a triangle is left, and nobody had drawn it. So every box with cut edges had eight holes, up to 3.5 metres wide on the freighter, for as long as there have been stations. In the dark and from afar they looked like paint. Once they were closed, they looked like holes again: the triangles showed whatever piece of the picture came along, and a black hatch on a corner is a hole to the eye. Now all of them show the same three metres on which nothing is drawn.

**Pipes of 28 metres on a roof of nine.** The machines on a roof were given a field to stand on, and only their middles kept to it. A pipe was 6 to 28 metres long, whatever the field. On the stations nobody noticed, on a small ship it looked like a cross of masts. Now a thing is as large as its field allows, and its place shrinks towards the middle by as much as it is wide. Simply pushing it back to the edge would have lined up several sides in one plane, where they flicker.

**Light behind a lid.** Each engine had three collars around its bell, and each collar was a tube with closed ends. So three plates closed the bell, and the light behind them could only be seen from the front, through the open throat. Tubes close their ends unless they are told not to: that is right for a pipe and wrong for a ring.

## Further reading

- Egosoft, *X4: Foundations* wiki, "Highways": how local highways and super-highways are meant to be used.
- Craig Reynolds, "Steering Behaviors For Autonomous Characters" (1999): the usual way, which simulates everybody.
