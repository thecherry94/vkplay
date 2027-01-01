# The hall below the pad

{{figure: figures/10-workshop.png}}

## Why

The new weapons stood on a page of a shop first: a name, a price, a sentence. One paid, and then the ship was different in a way that nobody had seen. What one buys for a ship belongs on the ship. So the station got a hall below its pad. The ship goes down into it, the eye flies to the hatch that one chooses, the weapon in it unfolds, and for another one it goes in, the hatch
is closed, and the other comes out.

## The idea

**The same movement as in flight.** A weapon of our fighter comes out by one number, 0 in the hull and 1 out (*Weapons out*). In a fight all hatches follow the same number. In the hall each has its own, and nothing else had to be made: lids, arms, sled and barrel move as they always do, and a test that knows every part in every position knows them here as well.

**An exchange that nobody can catch.** A hatch may hold something else only while it is closed. That is one rule, and all the rest follows from it: whoever goes through the list quickly sees the first one go in, a short pause, and the one on which he has stopped come out. There is no moment at which one thing turns into another, however fast he chooses.

**Three rooms.** The hall is a workshop, a place for ships, and the way to training fights. They lay in one list of ten rows, and the player got lost in it. Now three cards ask which room, and each has only its own list.

**A name with a line to its place.** A list that says *Missiles* does not say where they hang. As long as he chooses a part, the eye stands far enough away to see the whole ship. Every part that one can see from there has a small mark, and from the chosen one in the list a line leads to its place. A click on the mark is the same as a click in the list. When he goes into a part, the eye goes close, and the line follows.

**More, but how much more?** Each number stands beside what it means against his own: 53 % more, or 24 % less. For energy and for flares less is the good news. So what is better and what is worse is said apart from more and less: *Ice* has a heading for each, in *Ember* and *Signal* a full bar goes to the side that is called better, and a hollow one to the other.

**Close enough to fit.** A torpedo has six numbers and two sentences, a Shrike has eight sentences, and the button stays where it is. How long everything gets goes evenly with how close its lines are, so it is worked out once as loose and once as close as it may be, and what lies between is a rule of three. Letters never get smaller for it.

**First seen, then paid.** What hangs there while he chooses is only shown. The ship keeps its own weapons until he pays, and whoever leaves without paying takes off with what he came with.

## The details

{{code: src/game/life/workshop.cpp#exchange}}

**The ship moves, the hall stands.** The pad goes down with the ship on it, 52 metres. The camera belongs to the hall, so the ship comes down in front of it on its three supports. Before that it is dark for a moment: a lift through a floor is nothing to look at.

{{code: src/scenes/space/workshop_shown.cpp#workshop-looks}}

{{code: src/scenes/space/hud_workshop.cpp#shop-marks}}

**Marks that do not lie.** The place of the far engine is somewhere on the picture too, and a mark there would sit on the near flank. So whoever fills in the facts goes from each place towards the eye through the measured shape of the hull, and the more metres of ship lie in between, the less of the mark is left. At the edges of the free middle it fades as well: the eye breathes, and nothing may
blink.

**A line that never jumps.** It goes across and then slants at 45 degrees. Where the place lies farther below than beside, it first goes down instead. At the moment when one becomes the other both are the same line.

**An eye on an arm.** For each place on the ship there is a point from which one sees it well. The eye does not go there in a straight line, or it would fly through the ship; it goes round it, in angle, distance and height, half of the rest in a third of a second.

**A lamp over the shoulder.** Whatever he looks at has to be lit, and the hall alone cannot do that below a hull. So a work lamp follows the eye, and below the ship there is a second one from the other side.

**A pod.** Missiles had come from nowhere. Now each wing carries a pod with two doors, out of which a rack comes down: three seekers beside each other, eight tubes, or one torpedo as thick as all of them. The missiles leave from there, once left and once right.

## In our code

{{file: src/game/life/workshop.h}} is the hall without a picture: where the lift is, what he looks at, what is in each hatch, and all words and bars on the screen. `src/scenes/space/hud_workshop.cpp` draws them, in three looks with one order of things: `Places` says where everything lies, and both the drawing and the question what lies under the pointer ask it. The hall is written by `tools/space/workshop.py`, the weapons by `tools/space/arms.py`. A weapon keeps within the box of the part whose place it takes, and so it fits through
the same hatch.

## Checking it

`game_workshop` buys a rail gun, coils and a rack, leaves without paying, and goes through the lists as fast as a hand can, while it looks for a hatch whose content changes while it is open. `hud_workshop` lets the game fill in every screen of the hall, draws it without a card in all looks, on four shapes of picture, with long words and with empty lists, and asks of 30,000 lines of words whether one lies over another, leaves the picture or is too small, and whether a click on the middle of a row, a button or the way back finds exactly that; at the end it writes one line over
another on purpose and has to notice. `space_steering_and_marks` moves all three sets of weapons through 41 positions and seven aims, and asks for each point of a part whether it is in a lid, in a door or in the hull. `space_gpu_workshop` goes down, exchanges
three of them and comes up again. `space_workshop_selftest` does it as somebody who plays: a pilot with money in a berth, in a real window, with keys and a click; at the end the new gun has to be in the file that is kept of him.

## What went wrong

**A ship that floated.** Its supports ended 30 centimetres below it, and one of them stood where the barrel of the gun comes down. From the first point of view one saw neither. The heights are now those that were measured at the ship.

**The best view had a panel before it.** The first points were chosen with an empty screen. Then the list came at the left and the numbers at the right, and the lance hung behind the numbers. A point of view is chosen with everything on the screen that will be there.

**A limit that chance could trip.** `fight_by_chance` failed at 60.7 of 100 fights won, with 60 as the most, right after the missiles had moved from the nose to the pods. Over 900 fights each it was 59.1 before and 58.2 after: nothing. 300 fights stray by 3 on their own, so the test has more room now, and says so.

**A mark that was hidden by a list.** From the first point of view the nearer pod lay behind the panel at the left, so the line for the missiles began at the far one, in the middle of the hull. The eye went back to 18 metres.

**Less was worse.** A swarm follows 12 % of all flares, seekers 35 %, and the screen called that *66 % less* and red. Everything that could not be seen from a number alone had been taken for the more the better. One sees such a thing when better and worse get headings of their own.

**A list that was one short.** How hard each training fight is stood in a second list beside that of the fights. With the Buzzard a fight came into the middle, and its number was forgotten: the two fights of the corvette moved by one, the last one read what lay behind the list, and the heading *In your Petrel* stood over the Buzzard. A picture showed five blocks in one look and none in another. The number now
belongs to the fight.

## Further reading

- *Weapons out* in this part, for the hatches themselves.
