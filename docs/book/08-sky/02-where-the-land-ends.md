# Where the land ends

## Why

Fly up out of the lane, put there [64 times](../07-large-worlds/01-a-town-out-of-one-street.md), and look over the roofs. The town ends after 280 metres. Behind it the older sky had one even grey, up to a line as if drawn with a ruler. Everybody saw it at once, and nobody
looked at the houses any more. By night, without and with what this chapter is about:

{{figure: figures/08-horizon.png}}

    vkplay --model assets/models/night_alley/night_alley.gltf --set copies=64 --camera -14,30,46,-20,2 --set night=1 --set sun_strength=0 --set exposure=2
        --set renderer=2 --set upscaler=3 --set quality=1 --size 1280x720 --frames 90 --set land=0 (below: 1; both cut out)

And at sunset:

{{figure: figures/08-town.png}}

    vkplay --model assets/models/night_alley/night_alley.gltf --set copies=64 --camera -14,30,46,-20,2 --set time_of_day=18 --set clouds=0.45 ...

## The idea

**The horizon is where haze has won.** Land does not stop there. It pales, a little more with each kilometre, until it has the colour of the sky. The air that makes the sky already knows how much light it takes on the way and how much it adds. One only
has to let the ray end on the ground instead of leaving the air.

**A town stands upright.** Painted as a flat pattern, land seen from 50 metres above it is drawn out into stripes, since one texel covers a few metres across and hundreds of metres into the depth. It looks out of focus. What
makes a far town look like one is that things in front hide things behind.

## The details

**Rows of houses.** For each direction we go outwards from row to row, 48 of them, each seven hundredths further away than the one before. In each row stands a house, a tree or a gap, with a height of its own. The first
that reaches above the ray is what one sees: roof, if it is near the upper edge, or wall. {{code: src/base/night_sky.cpp#land}}

**Not confetti.** Give each house a colour of its own and the land glitters like cut paper. So houses of a quarter are alike and quarters differ. Only four in a hundred have a light wall. Trees stand together in woods. Every ninth place
is a street. And the contrast fades over 2.5 km, faster than the haze alone would do it.

**When single things get too small** for a texel, their mean takes over. The mean has to be the true one, or the town gets darker with distance; the test compares it near by and far off.

**Lamps by night.** 150 to the square kilometre, of 300 candela each. How many fall into a texel is a matter of chance with a known mean. Three kilometres away one texel in six has one; far off each has several, and they become
a band of light. Seen at a flat angle most lamps stand behind houses, and that keeps the band from growing without end towards the horizon.

**It is infinitely far away.** All this is part of the sky's picture. It does not shift when the camera moves. For what is a kilometre away and a camera that climbs 30 metres nobody notices. For a real flight one would.

## In our code

| What | Where |
|---|---|
| Houses, trees, streets, lamps | {{code: src/base/night_sky.cpp#land}} |
| The air in front of them, and the light on them | {{code: src/base/shaders/day_sky.slang#paint}} |

It is always there with `time_of_day`. The older night gets it with `--set land=1`, and stays as it was without.

## Checking it

`night_sky` asks that the sky itself stays the same bits; that light goes on evenly across the horizon; that the town is as bright far off as near by; that there are single lamps to be seen, but none below our feet and none without a city.

## What went wrong

**First a meadow.** The first version was the flat pattern. In the picture it was a blurred meadow with fog on it.

**Lamps and the light they give.** A lamp is one texel, and a cell for [choosing directions](01-the-colour-of-the-hour.md#the-details) has 64. A direction chosen there hits it or misses it. By night one sample of the land is now 76 % off, before it was 7 %. The mean is right, and of the
sky above, where nearly all light comes from, nothing has changed. Only what faces down past the horizon sees more noise. The test has a limit for each half, so that the one cannot hide behind the other.

## Try it yourself

**1. Painted land.** The town in the distance is a part of the sky's picture and does not shift when one walks. We go ten metres to the side. By how many pixels should a house one kilometre away have moved, in a picture of 1080 rows that shows 60 degrees from top to bottom? And one at five kilometres? From where on does it not matter?

### Answers

**1.** Ten metres are 0.57 degrees at one kilometre, so ten pixels: whoever looks for it will see that the house comes along. At five kilometres it is two, and at ten one. On foot in a street nobody looks past the houses for so long. In a flight over the roofs one would notice, and there this shortcut ends.

## Further reading

- Marcel Minnaert, *Light and Color in the Outdoors*: why far hills are blue, and much else that one can see on a walk.
