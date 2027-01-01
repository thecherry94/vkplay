# A place to sit

{{figure: figures/10-cockpit.png}}

## Why

In first person the camera hung in the open, a little ahead of the nose. One flew a camera, and not a ship. A pilot sits somewhere: there is a frame around what he sees, the sun wanders over the board
when he turns, his own shots light up the struts, and to read how fast he is he looks down. All of that is also a gift for a renderer that follows light, since nobody has to fake any of it.

## The idea

**A room in the ship's own frame.** The cockpit is a model like any other. It stands where the fighter has its cockpit, moves with the ship, and the camera sits at the pilot's eyes. Whoever looks to the
side sees his own wing, because around it stands the ship's own hull, without the canopy and the pilot that others see.

**Nothing is baked.** What is dark in a corner, what the sun lights, what a red lamp does to a black strut: the paths find it out in every picture. So the model needs no pictures of its own light, and
it is built in four seconds instead of five minutes.

**Displays are drawn last.** The screens of the model are only dark glass. What stands on them is drawn over the finished picture, like all else a pilot reads, but bent to lie on that glass. Letters stay
sharp that way: no denoiser has ever seen them.

**The head is not the ship.** With the middle mouse button held the mouse turns the head and the ship flies on straight. Seen from outside the same button swings the camera around the ship.

## The details

**Built around the eyes.** Everything has its place by the angle under which one sees it. The picture is 64 degrees high and at 16:9 about 96 wide. The frame of the canopy stands 39 degrees to either
side, so it is always in the picture and never in the way, the soft hood over the board begins 17 degrees below the middle, and the screens lie under it, each turned towards the eyes.

**Materials that repeat.** The eyes are 80 centimetres from the board, where a pixel is half a millimetre wide. One picture for the whole cockpit would have to be huge. Instead there are four small
ones, for paint, soft grain, cloth and brushed metal, each a square of 10 to 50 centimetres that repeats, laid on from the side a surface looks to most. A fifth has the words for all switches.

**A picture on a pane.** ImGui makes small triangles, with corners in pixels. The code that draws a screen draws it as if it were a picture of its own. Afterwards each corner is moved: from its pixel to
its place on the glass, and from there through the camera to where that is seen. A letter is so small that nobody notices that it is not bent inside.

{{code: src/scenes/space/hud_cockpit.cpp#onto}}

The panels for radio and talk go the same way, onto a pane that floats beside the canopy's frame.

**A radar.** A disc floats before the middle screen. Ahead is away from the pilot, and what is above or below stands on a stalk. The distance is squeezed by a logarithm, so that two kilometres and a half
have more than half of the room: that is where a fight happens.

{{code: src/scenes/space/hud_parts.cpp#radar}}

**A heavy head.** A push into the seat moves the eyes back by a few centimetres, a turn moves them to the side. The cockpit stays, so near things move against far ones, and one feels the ship without a
number changing.

**Light.** Three weak lamps stand for the screens, one lies behind the head, and a red one swells and fades when the hull is nearly gone. All others are there already: muzzles, lasers, engines, bursts.

## In our code

The model comes from `tools/space/cockpit.py`, its pictures from `tools/space/paint_cockpit.py`. Where the screens are stands in both languages:

{{code: src/scenes/space/cockpit.cpp#screens}}

{{file: src/scenes/space/hud_cockpit.cpp}} says what is on them and what floats over them, in each of the three looks; the instruments themselves (`hud_parts.h`) are the same that stand at the lower edge when one looks from behind. `LookAround` in `steering.h` turns the head. The weapons are still aimed with the camera that has not looked around, or a glance to the
side would move the aim.

On an RTX 3080 at 2560x1440 a picture takes 5.5 milliseconds in first person and 4.9 from behind the ship. Most of the difference is light: 0.74 instead of 0.28 milliseconds for the paths, since a
cockpit fills half of the picture where there was black sky.

## Checking it

`space_steering_and_marks` reads the model and sends rays from the eyes: to five places of each screen, where they have to meet dark glass at the distance at which the program draws, and through the
middle of the picture, where they must meet nothing. It also turns the head, lets it go, and pushes it into the seat. `space_gpu_cockpit` sits in it, shoots, has things break, looks around and gets out.

## What went wrong

**A board without screens.** In the first picture there was a black hole under the hood. The screens were there, but the deck that lies before the windscreen began 20 centimetres too far back, and its end
stood in front of them. Black on black does not tell what it is. A small program that sends a ray for each letter and prints what it meets showed it at once.

**Letters that were left out.** ImGui does not draw a letter that lies outside of the picture, which saves work. On a pane a letter is not yet where it seems to be: it is moved afterwards. What was written above the upper edge of a screen, to float over it, had a height below zero and was not there. A test that only noted what had been written found nothing wrong, so now it counts the letters as well.

**Panes for one pilot only.** Radio and talk hung before the eyes of the Sparrow's pilot, whose place was written into the code. Then ships got seats of their own, with the eyes elsewhere, and in the Harrier the panes hung almost three metres behind the pilot. Whatever is behind him is not drawn, so nothing looked wrong. Now they are counted from the eyes of whoever sits there.

**Letters that were too narrow.** The panes beside the frame were turned by 24 degrees, away from the pilot instead of towards him. It looked fine from afar, only the words were hard to read.

**One's own shield.** It glows where it is hit. From behind the ship that is a spot, but from inside it filled half of the sky. In first person it shines with a quarter of that light.

**A laser out of thin air.** Philipp saw it in his first minute: "the laser spawns out of thin air". Lines were cut off two and a half metres before the eye, so that nobody looks through a beam. Behind
the ship that never showed. In the cockpit the beam of the right wing began in the middle of the sky, a hand's breadth beside the frame. Only a line that would pass through the head is cut now, and all
others come in from the edge of the picture. Then they fell into dashes: a line is thin close to the eye, and drawn in one piece from there to its end it stayed thinner than a pixel nearly all the way. So
it is drawn in two pieces, with the knee where it has reached its full width.

{{code: src/base/effects.cpp#line-before-eye}}

A day later it was there again. The barrels are three metres behind the pilot, so whoever aims 20 degrees to the left has the right wing's beam go through his head, and there the rule still cut it. It had been
tried straight ahead only, and pilots of our own seldom aim farther aside. One's own beams pass at the side of the canopy now, with a bend that lies beside the picture. And the test does not look at one
aim but at all of them: 3750, each with the head turned five ways. A straight beam would have begun in the open in 1312 of those looks.

{{code: src/scenes/space/cockpit.cpp#beam-turns}}

## Further reading

Elite Dangerous showed that a display can hang in a cockpit and still be read in a fight. For what a real one looks like, photographs of an F-16: one frame, no struts ahead, everything else below the sill.
