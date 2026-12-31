# A room for each ship

{{figure: figures/10-seat-shrike.png}}

## Why

The two new ships had hulls of their own, but from inside both were the red Sparrow: its board, its canopy, its wings. Philipp flew the Shrike and turned his head: "the retracted weapon hardpoints are visible through the meshes from the cockpit and the rest of the ship isn't really visible". The weapons were where the Shrike has them. The hull around him was that of a smaller ship, so they hung beside it in the open.

He also said how it should be, for all ships: each cockpit unique and as detailed as the hulls, and "Make sure the updated cockpit visuals capture the ship chassis around you. It shouldn't obstruct the view annoyingly but still be present especially when you look around".

## The idea

**The same ship from both sides.** In the Sparrow one sits in a second copy of the hull with a hole in it. The new ships have real glass and a real tub below it, so nothing has to be left out: from inside one sees the very mesh that others see. Only what is in the tub changes places. From outside that is somebody in a seat with a few lit screens, a small mesh of its own. From his place it is the room.

**A room says what the ship is.** A Shrike is a gun with a seat on it. So one sits astride its breech, the hood is parted in the middle as the ship is, and at both sides the prongs reach ahead. A Gyrfalcon is all speed and sight: one bubble of glass without a bar in it, a board as thin as a wing, and as little as possible of everything else.

{{figure: figures/10-seat-gyrfalcon.png}}

**What is there has to be seen.** A window sill hides whatever lies lower than the line from the eye over its edge. Both pilots sat too low for their own ships. In the Shrike his eyes were level with the sill. Now they are 40 centimetres above it, and he looks along the prongs and at the lasers that unfold on them.

## The details

**Counted from the eyes.** Every place in a room is counted from the pilot's eyes, and so is every place in the program. To move a pilot one changes one line in each. The glass of a room is that of the hull, from the same few points, so that the frames inside lie on those outside. Where a hull stands higher than the glass's lower edge, the room's sill is where the glass comes out of the hull; otherwise one looks at the bare wall of the hole.

{{code: src/scenes/space/cockpit.h#seat}}

**One set of screens for all.** What stands on a screen does not know whose it is. It asks the seat where its glass is and how large. So a new ship needs a row in a table and no line of code for its displays.

**Lamps that do not shine at the glass.** A lamp behind the head that lights the board also stands in every screen, since screens look at the eyes. The lamps point straight down now, into the lap and on the desks, with cones that end before the screens do.

## In our code

{{file: tools/space/rooms.py}} has what rooms share: the frame of the glass, desks, a floor, a seat, a wall at the back. {{file: tools/space/cockpit_shrike.py}} and {{file: tools/space/cockpit_gyrfalcon.py}} are the two rooms, five seconds each in Blender, painted with the four pictures of the first one. {{file: src/scenes/space/cockpit.cpp}} has a `Seat` for each.

A ship without a room of its own still borrows the Sparrow's. Then its weapons are left out while he sits in there.

## Checking it

`test_space` sits in every seat. It sends rays to five places of each screen, and through the middle of the picture, where neither room nor hull may stand. Then it turns its head, 460 looks to each side: at least a tenth of them have to meet the ship itself, and no more than two thirds. And it looks for each stowed weapon: something has to be in the way.

{{code: src/scenes/space/test_space.cpp#cockpit-test}}

The first Gyrfalcon failed it, with 20 of 315 looks. In the pictures that had not been obvious, since the cockpit was so new. The bubble was raised by 24 centimetres, the pilot by 28, and the ridge beside the glass, which had floated a hand's breadth above the hull, was set down on it. Now it is 87 of 460, in the Shrike 91.

`space_gpu_seat_*` shoots, looks around, gets out and in again.

## What went wrong

**An alarm that never ended.** In the pictures from the new seats all was a little red, and there were red spots in the screens. The red lamp swells when the hull is nearly gone or the air runs out. For the air the program asked whether there were seconds left to breathe, and there always are. So the alarm had been on since the day life support could be shot, in every cockpit, and everybody took it for the colour of a red ship. It became visible in a grey one.

**Shaders for lamps that were not there.** While looking at Philipp's log of that flight: the first picture had waited 4.6 seconds for shaders. The program guesses beforehand which it will need ([opening quickly](../07-large-worlds/02-opening-quickly.md)), and asks for that whether anything in the scene glows. In space nearly everything does, but none of it is there yet: ships and stations come later, into places that are kept for them. The guess had counted those, and made the wrong shaders. Without them the first picture takes 0.3 seconds instead of 2.2 once the scene is loaded.

## Further reading

- Photographs of cockpits from above: how little stands between a pilot and the horizon in a fighter (F-16), and how much in an armoured helicopter.
