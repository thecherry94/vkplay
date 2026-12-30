# A hall with air in it

{{figure: figures/10-hall.png}}

## Why

Kestrel was a wheel one flew past. There was a bay in its hub, 130 metres deep, and nobody had a reason to go there. The player wanted a station that impresses, with a large hall and a shield that keeps the air in, and he wanted to land.

## The idea

**The hall stands still.** Kestrel turns once in 48 seconds, so that people at its rim have weight. Whoever lands in something that turns has to turn with it, which is a fine exercise and no way to come home every evening. So the harbour hangs before the hub, on the same axis, and does not turn. It is a building of its own, with its own mesh and its own [measured shape](14-a-ship-that-is-half-done.md), 190 metres wide, 100 high and 420 deep.

**Everybody has a way out of his own.** Twenty-four berths lie on three decks along both walls. The deeper one lies in the hall, the nearer it is to the middle. So a ship that leaves flies straight on, past those who lie farther out and closer to the wall, and never through anybody. No traffic light is needed, and nothing has to be calculated while they fly.

**The curtain is light, not a thing.** Nothing in the rules knows of it: whoever flies through flies through. It is the net with which we already draw [a shield that is hit](05-effects-without-memory.md), with other numbers: cells of seven metres, slow waves that run along their edges, brighter towards the frame that carries it. From close by it fades, or one would fly through a wall of blue. And where somebody has passed, a ring runs away from him.

{{code: src/scenes/space/traffic_shown.cpp#harbour-shown}}

## The details

**Straight on for twice as long.** Craft on their courses are drawn at the *mean* of their way over some hundred metres, so a bend begins half a width before its corner. For a berth 60 metres before the mouth that is no matter. For one 270 metres inside, a corner just outside the mouth would lead through the wall. So each berth says how far one has to go straight on: twice the way to the mouth, and a little more.

**Landing by hand** follows a line of rings. A square shows the line as seen from the ship, and the speed that is asked for falls with what is left of the way. For the last 700 metres it is noted how close he keeps to both, and the controller says what he thinks of it. Within 16 metres of the pad and below 26 metres a second the station takes over: three seconds, and he stands. Then the pad turns him round.

**Landing without a hand** is the same line, flown by the same arithmetic that flies all the others.

{{code: src/game/life/docking.cpp#docking}}

**A berth that is never given away.** Two hundred and seventy craft use about a hundred berths, and at any moment each of them is promised to somebody. The first version told the player that everything was taken, at every station, always. That was true and useless. Now one berth of each station is for guests.

**What the sun and the soil are for.** Everything around Kestrel ate and burned, and nothing was grown or harvested where one could see it. Now there are drums with fields beside the hall, a farm of three large ones with tubes of algae, wings of solar cells on whoever needs them, and a power station: four hundred mirrors that look at one point on a tower. They are posts like all others, and their food and fuel are carried away.

## A road without corners

{{code: src/game/life/highway.cpp#highway}}

Two more stations broke the highway. It had been drawn through a point beside each station and then smoothed, and with nine of them it turned by up to 80 degrees a second at some places. Moving stations around did not help, since stations do not lie on a ring. What helped was to stop passing through points at all. Now its distance from the middle and its height are each a sum of three waves, fitted as well as such waves can to where the stations are, and only where it comes too close to one is a stretch of ten kilometres bent away. It turns by at most 17 degrees a second, less than half of what it was before.

## In our code

`tools/space/outposts.py` builds the stations, with the harbour in a file of its own, {{file: tools/space/harbour.py}}. `src/game/life/docking.*` are the rules of landing. The curtain is `curtain` in `effects.slang`, switched on by `EffectPatch::curtain`.

## The second hall

"At the moment it is just a box with a hole inside", said Philipp, and he was right: 190 metres wide, with a floor, two walls, and the same grey mosaic on all of them. The measure was the inside of a station in Elite Dangerous.
What makes one is not the number of parts. **One looks along the axis of a drum**, so that ground is on all sides, and one's own size becomes doubtful. So the harbour is a drum now, 280 metres across and 560 deep.

**Pads on the wall.** Twenty-five of them, numbered in light. A ship rises from its pad first, into a lane of its own, and then goes straight out; its back stays away from the wall until it is far enough up
(`Dock::lift`, `Dock::up`). The rule of the deeper berth and the inner lane is still the old one.

{{code: src/game/life/life.cpp#past-the-vertical}}

**A town that turns.** What the first hall had given up, weight, one sees again: at the far end a ring of houses, parks and ponds goes round once in 37 seconds. Nobody lands there, so nobody has to turn with it. Houses that
turn cannot be measured as a field of distances; whoever flies into them meets a smooth ring that is never drawn.

**Dark first.** A drum throws light back from all sides. With lamps an eighth as strong as at first and darker paint it looked good to its maker, and Philipp said: "The game is still far too bright. Especially inside the station."
So it was measured, as the mean brightness of the picture on the screen, from 0 to 1. Four drums in Elite have 0.20, 0.20, 0.28 and, with parks and daylight, 0.43, and between 1 and 37 percent of them is darker than 0.1. Ours had 0.52, and no dark spot
at all. A look says whether a picture is good; it does not say that one has got used to it. Now the lamps are for being seen, not for seeing by: 0.15 to 0.24, with up to 46 percent dark, and the numbers glow. The whole game
got half a stop less light as well.

**Then light where the lamps are.** The mean was right now, and Philipp said: "Something about the lighting and ambient lighting is still off." and "When inside the station it doesn't feel right." A mean says nothing about where the light lies. The strips that one saw were more than a hundred times as bright as the
floor beside them, since they only shone and lit nothing: the hall was a drawing of itself in neon. So the strips became two to five times weaker, those that only lead the eye ten times, and lamps stand where the strips are. One hangs 19 metres over each pad, strong and small: a ship stands in a pool of light and throws a shadow, and between
the pads it is dark.

{{code: src/scenes/space/traffic_shown.cpp#hall-light}}

Then there is dust in the air. At first it was sixteen large soft clouds along the axis, each hardly there, and a glow around every lamp: painted air. Philipp, before he had seen anything else: "The interior looked weird to me like something was missing." It was the light between the things. The renderer's own fog
now fills the drum (chapter "Light in the air"), 0.08 percent a metre: every lamp hangs in a room, ships throw shadows into the light, and the far end is hidden by 37 percent. It takes the place of the clouds and is cheaper, 6.0 instead of 6.5 ms for the whole picture. What had been put there without a thing that shines, a few
lamps on the axis against black corners, now showed as lights that hang in nothing, and went.

{{code: src/scenes/space/traffic_shown.cpp#hall-haze}}

**One picture for all walls.** Every station wears the same two pictures of plates, painted by `tools/space/panels.py`. They showed a mosaic of rectangles of all sizes with orange squares in it. Now they show large drawn plates
with a rim, dark bands with pipes between them, small things in clumps, and rooms behind the windows. Not one triangle changed, and all stations looked different.

**Paint that has been used.** Then he said that it should be stunning, like a photograph. Looked at in its full size our metal was a drawing: each plate had a light rim, painted. A real plate shows its edge by a shadow and by what has been rubbed off. So the rims lost their outline, and wear got the shapes of photographs: paint comes off as it
does on a scanned sheet of rust, and stains run as they do on a scanned wall of concrete, both CC0 and in this project already. Noise looks like noise, however one mixes it. The sheets bend by 3 millimetres between their bolts, which nobody sees but in what they mirror. The pictures have 4096 texels for 40 metres now. Crates got a folded sheet of their own, trees leaves instead of balls.

**Signs and houses.** Whoever paints a number with a grid of 5 x 7 blocks gets a display of 1980, ten metres high. Letters are now strokes of one width with their corners taken off, as somebody would cut them from sheet metal (`STROKES` in `girders.py`): shining on the boards, with sides of steel, and as worn paint on the decks. The houses had been
boxes with a picture of windows on them. What makes a house at this distance is what throws a shadow on it and who is at home: pillars, a ledge at each storey, fins, pipes, a balcony, a wall round the roof with things behind it, and panes in groups, since a room has one lamp for all its windows. All of that is rolled with dice of its own
(`own_dice`): the first try took its luck from the common ones, and every crane and park of the harbour stood somewhere else.

**The wheel is lived in too.** Its side towards the hub was a wall with windows painted on it. Now it is open, nine metres deep: a path, two rows of houses, trees, ribs over it, for four fifths of the way round (`street` in `station.py`). The rules still know it as closed, since there has to be
something that keeps the air in; one is stopped where the ribs are. A lamp for each of its sectors is lit only within 900 metres.

## Checking it

`game_contact` asks for a berth at all nine stations, is taken in, and never comes closer than 12 metres to a wall. At two of them a careful pilot of a few lines flies in by hand. `game_life` follows all craft for 25 minutes and asks how far each is from every wall, the hall's included.

The picture at 2560x1440 on an RTX 3080 with 540 lines rendered, frames 60 to 500, by the clock:

| where one looks | median | 99 of 100 |
|---|---|---|
| all of Kestrel | 4.52 ms | 5.23 |
| the harbour from outside | 4.68 ms | 5.26 |
| into the hall, from its mouth | 5.38 ms | 6.20 |
| out of the hall | 5.21 ms | 6.70 |

All of it with the new stations takes 1,406 MiB on the card.

## What went wrong

**Ships that left upwards.** Some of the outer piers pointed straight up. A craft that climbs straight up has no heading, and again some of them spun like tops, by 1,500 degrees a second. Now all piers point sideways.

**A smuggler and a wall.** Whoever is caught with something runs for the nearest lane in a straight line. In the hall that line led through the wall. Near the port nobody runs any more.

**Nothing arrived.** After some boards had been added behind the numbers the harbour was gone, and with it all other stations: together they had 1,205,569 vertices, and there was room for 1,200,000. The log said so in one line. The next day it was five materials too many. Now `outposts.py` counts, and refuses to write what would not fit.

**A white flash at the door.** The curtain of force was as bright from one metre as from a kilometre, and there it fills the picture. Flying in, the mean rose to 0.79 and fell to 0.22 within one frame, and whoever has just been dazzled finds any hall wrong. No picture had shown it, since nobody takes one in that second; a film of the whole way in did, as a
curve of its mean brightness. Now the curtain clears for whoever comes close, and the largest step from frame to frame is 0.017.

**It worked everywhere but in the game.** "It's completely broken now", with a picture: haze, lamps and a curtain in open space, and no harbour. All tests had passed. Sharper plates had made the pictures 360 MiB instead of 240, and above 300 a window goes over to textures by distance, which no run without a window does. Then a mesh that arrives cannot share
the pictures of the scene, each of the twelve brought its own 13, and there was room for 48. The log said so nine times, in words that no test looked for. Now a scene to which meshes come keeps its textures whole, every test of the game fails when something does not arrive, and one of them (`tests/window_arrives_in_space.py`) opens a real window on a screen that nobody sees.

## Further reading

- Gerard K. O'Neill, *The High Frontier* (1977): farms in drums beside a habitat, mirrors, and why the docks must not turn.
