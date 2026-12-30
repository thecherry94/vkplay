# Space around a ship

## Why

Until now something was always all around: a sky, clouds, houses. In space there is nothing. That sounds simple, but black surroundings give no light, and a ship in them would be a white edge on the side of the sun and a hole on the other.

What one does see is far away and exact: stars that are points, a sun that is a small disc, a planet with a sharp edge.

## The idea

**Two pictures of the same thing.** Light and eyes want different things from the surroundings. For light a coarse picture is enough, since a hull adds up what comes from half of all directions. For eyes nothing is fine enough.

So the planet is painted into a picture of all directions, 2048 x 1024, like [the night sky](../05b-air-fire-water-glass/01-a-street-at-night.md), and lights things as any sky does. A texel of it is 0.18 degrees wide, four times as wide as a pixel of the finished picture. Stars and the sun's disc would be blots in it. They are [drawn over the finished picture](05-effects-without-memory.md), in its full size.

**A planet lights as a large lamp.** The light on a plate that faces it depends only on how wide it looks and how bright it is. One that looks 60 degrees wide, half sea and half clouds, gives about 4 % of what the sun does. That is little, but it comes from a large area, and in the shade it is all there is.

## The details

**A ball seen from outside.** For each direction one asks how close the ray passes the middle of the ball. Closer than its radius: it hits, and the point tells how high the sun stands there. A little farther: it goes through the air at the edge, which glows blue on the day side and thins out within a few hundredths of the radius.

{{code: src/base/space_sky.cpp#space-light}}

**Ground, sea, clouds** are layers of noise on the ball itself, so there is no seam and no pole. Clouds are stretched along the circles of latitude and stirred a little.

{{code: src/base/space_sky.cpp#planet}}

**Stars** are points. The card makes up 6000 of them from their numbers, places each by its direction and draws it with a radius of 1.3 to 2 pixels, whatever the size of the picture. For each step of brightness there are a few times as many fainter ones.

{{code: src/base/shaders/effects.slang#stars-seen}}

**One cheat.** A weak lamp goes along with the camera and lights one's own ship from behind. Films do the same. Without it the ship is black whenever one flies towards the sun.

## Weather

Clouds that are only noise look like smears of paint. Weather has three things that noise has not. **It turns**: in some cubes of a grid lies an eye, and the places around it are wound up before the noise is asked, the more
the closer they are. **It is torn**: ridges are taken away from soft heaps, and small heaps are asked for where they are, not where the storm has wound them to, or they are drawn out into threads. **It stands high**: each place is
compared with one a little nearer to the sun; where that one is higher, there is shade.

{{code: src/base/shaders/space_eyes.slang#weather}}

A storm may be no wider than the eight cubes know that a pixel asks; one that was wider ended at a straight edge. With half the picture full of planet all this costs 0.3 ms at 2560x1440.

**What everything around throws back.** Beside a sun and a planet the sum was right, and a station's side in the shade was a hole in the picture: a third of it was darker than 2 percent, where a station of Elite has 6 percent of that. Around such a place there are hulls, dust and thousands of lamps, and nobody can put each
of them into a scene. So the picture of light from all directions gets a little more from everywhere, twice as much from away from the sun as from where it stands (`SpaceBodies::scattered`): the lit side keeps its contrast, and the other gets a shape. Nobody sees it in the sky, which eyes read elsewhere. Beyond 90 kilometres from a station an
eighth of it is left, for out there a shadow is black.

## In our code

`space=1` in the scene `model` switches it on: `SpaceSky` in `src/base/space_sky.h`, a third kind of surroundings beside day and night in `src/scenes/model/surroundings.cpp`. If the planet stands before the sun, no direct light arrives.

## Checking it

`space_sky` compares two ways to the same number. On a plate that faces the planet the picture gives 0.1224, 0.1468 and 0.1937 in red, green and blue. The disc itself, added up in fine steps without any picture, gives the same to four digits. A plate that looks away gets less than a ten thousandth of it.

## What went wrong

**A test that forgot the air.** At first the two numbers differed by 1.4 % in red and by 4.4 in blue. Blue was the hint: the test had added up the disc as far as the edge of the ground. The glow of the air beyond it is blue, narrow, and does give light.

## Further reading

- Eric Bruneton, *Precomputed Atmospheric Scattering* (code and paper, 2017 edition): how the air of a planet is calculated for every height, also from outside. The next step for ours.
