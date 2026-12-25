# Water that runs

## Why

It [rains](04-rain.md) in the lane, things are [wet](05-wet.md), and by now there is real
[glass](07-glass.md). But whoever stands before the mender's window in a downpour looks through a clean, dry
pane. And the bar's awning, on which 4 litres of water fall every minute, does not lose a drop.

{{figure: figures/05-water-pane.png}}

    vkplay --model assets/models/night_alley/night_alley_walker.gltf --camera 1.8,1.5,-6.5,-82,-3
        --environment assets/models/night_alley/night_sky.hdr --set renderer=2 --set upscaler=3
        --set quality=1 --set sun_strength=0 --set exposure=1.5 --set bloom=0.05 --set fog=0.04
        --set fog_height=6 --set steam=1 --set rain=1 --set time=14 --set time=-1@1 --frames 90

## The idea

There were three candidates: drops on panes, water that drips from edges, and a stream along the kerbs. Before
anything was built, each was faked as crudely as possible and filmed beside the lane as it was. The stream was dropped at
once: it is dark along the kerbs, and water that has nothing to mirror is not seen. The other two are this chapter.

*A drop on a pane is a lens.* It is small and strong, and it turns the room behind it upside down. What it shows is nearly always
in the finished picture already, a little further up or down. So no ray is needed: a pixel works out where the
drop sends its line of sight, and fetches the light from there. The [rings](04-rain.md) do the same.

{{diagram: diagrams/drop-lens.svg}}

*Drops are not remembered.* Nobody keeps a list of them. Where they are follows from the place on the pane and from
the clock, as with the falling rain. So a film can be stopped and run again, and nothing trails behind.

*Water finds its own way to the edge.* Which places drip is not written down in the scene. The program lets rain run down
everything it falls on, once, and looks where it gets to.

## The details

**Lanes.** The pane is divided into lanes 4 cm wide, from top to bottom. In each, about every 6.4 seconds, a large drop
hangs for a while, grows, and then runs down. Its way is crooked, but it stays in its lane, so nobody has to look into the
lanes beside. It moves in jerks: 7 cm in 0.42 s, of which it sticks for more than half. That needs
two sums. One says how far a drop gets in a time, the other how long it takes for a way. The second is the first
turned round, and neither has a loop.

**The track** is what one recognises first. Behind the drop stays a thin rib of water, which breaks into beads within a second
or two. And the small drops on its way are gone. Each pixel can work out when: it is as long ago as the drop needed
from here to where it is now. A small drop that was washed away lands again a while later, each
at a time of its own. So the track fills up again without anybody filling it.

**Small drops.** They sit in squares of three sizes, one at most in each. Every kind of square lies askew in another way, or
one would see rows. Most are 1 to 2.5 mm wide, a few up to 9 mm. All water together covers 19 % of a pane in heavy rain.

**Where a pane is wet** is a question for the [map of the rain](05-wet.md): it knows ledges, lintels and rooms. Only the gusts count three times as strong
as on stone. A wall soaks up what the usual wind brings. On glass a drop stays for minutes, so the
strongest gust of the last minutes is still there. This is worked out once for 32 × 32 parts of each pane, on
the side from which more rain comes. The other side is a room.

**Seen from inside.** From there the same drops hang on the far side of the glass. The line of sight then meets the flat side first and
the round one last. The two bends change places, and that is all.

**What is behind a drop.** To find the place in the picture, one must know how far away the thing is that the bent line hits. That is
unknown, so we take the distance of what the pixel would show without the drop. If the line leaves the window's
frame, the way is folded back at the edge, since out there the picture shows a wall, and not what is behind it. Where somebody stands
between the eye and the pane, nothing is fetched.

**From three metres on there are none.** At 1920×1080 most drops are then finer than a pixel. Between 2 and
3.2 metres they fade, and beyond that no shader even starts.

**How rain runs off a roof.** The map of the rain has a height for each square of 5 cm. A square hands its
water to that neighbour towards which the roof is steepest. That fails in hollows and on level roofs, where no neighbour is lower.
So first everything is filled up with water, from the edges inwards, always going on from the lowest square reached so far. Then
every square has a neighbour that is closer to an edge. At the end each edge knows how many square metres feed it. What arrives within
13 cm runs together into one string of drops.

**Edge or wall?** A house has an edge, too, but water clings to its wall. So the program looks at the triangles just
behind the edge, a little lower. If something stands there within 5 cm, water runs down it. If that ends after a few
centimetres, like the board at the front of the awning, drops let go at its lower end. If it goes on for more than 35 cm, it is a wall and does
not drip. In the lane 887 places are left.

**A string of drops.** A pixel looks past the string at one height. A drop needs a certain time to fall there, √(2h/g). So
the pixel does not ask where the drops are. It asks whether one has let go just that long ago.

{{diagram: diagrams/drip-times.svg}}

So drops stand close together at the top and far apart below, by themselves. Where they land they splash with the droplets of the
[rain](04-rain.md). A thousand square centimetres of roof lose 17 drops a second in heavy rain, if a drop is 5 mm large. We show a third of them, and at most
12 a second in one place, since no eye counts them.

{{figure: figures/05-water-drips.png}}

    vkplay --model assets/models/night_alley/night_alley_walker.gltf --camera 0.9,1.45,0.6,40,2 --size 960x540
        and the other settings as above
    above: --set drips=0

**What it leaves out.** Water does not run from one roof on to the next, down walls, or through pipes. The umbrella of somebody who
walks by does not drip. Drops on panes do not merge, and take no light from the lamps behind the viewer. Neither is in the reference path
tracer, in mirrors, or in what rays see. When the rain stops, both stop at once.

## In our code

Where rain gets to on a pane:

{{code: src/base/pane_drops.cpp#rained-panes}}

The drop that runs, and what a pixel wants to know of it, once for each frame:

{{code: src/base/shaders/pane_water.slang#runner}}

{{code: src/base/shaders/pane_water.slang#tracks}}

All water around a place:

{{code: src/base/shaders/pane_water.slang#around}}

What one sees in it:

{{code: src/base/shaders/pane_drops.slang#bend}}

{{code: src/base/shaders/pane_drops.slang#fetch}}

{{code: src/base/shaders/pane_drops.slang#pane-look}}

How rain runs off, and where it lets go:

{{code: src/base/drips.cpp#flow}}

{{code: src/base/drips.cpp#underside}}

{{code: src/base/drips.cpp#drips-find}}

A string of drops:

{{code: src/base/shaders/drips.slang#drip}}

{{code: src/base/shaders/rain.slang#string}}

`pane_drops=0` and `drips=0` leave them out. Without rain both cost nothing.

## Checking it

`pane_drops_on_cpu` runs the shaders on the processor.

| What | Result |
|------|--------|
| a window below a ledge: rain that gets there, right below it, half a metre lower, at its foot | 0.06, 0.64, 1.00 |
| drops that run, against a second calculation that adds up jerk after jerk | 56 of 56 where they should be |
| water beside the way of a drop: just behind it, after 3.5 s, in general | 0.8 %, 16.8 %, 19.7 % |
| what vanishes from one frame to the next though no drop has come by | below 0.1 mm² of 1600 cm² |
| what a drop shows, before a wall whose colours are a formula | 0.09 off, where drops change the light by 0.21 |
| the same from inside | 0.17 off, of 0.37 |
| from 3.25 m away, without rain, with the pane behind the eye | the same picture, bit for bit |

What drops show is not exact, since one look stands for a whole pixel. The first version looked through each of four points by itself. It
was 0.004 off, in a coarser picture in which drops change the light by 0.103, and nobody can tell the two apart.

`drips` counts. An awning of 3 m² must lose 180 drops a second, 60 for each square metre, and does, from its lower edge only, 3 mm beside it
at most. An umbrella drips from its eight ribs. Houses, wires and level ground do not drip. `rain_on_cpu` compares every drop
of 16 strings with drops that are asked one after the other: 0.0003 off on average. And the GPU draws the same
pictures as the processor (`water_gpu_*_as_on_cpu`).

**What it costs**, on the RTX 3080 at 1920×1080, with Ray Reconstruction. Median of five runs, on and off in turns, in ms:

| | with | without |
|---|---|---|
| panes, 65 cm and 1 m before the mender's window: glass fills the picture | 0.18 | 0 |
| panes, from 2 m | 0.10 | 0 |
| panes, down the lane: no pane within 3.2 m | 0 | 0 |
| the pass "rain" with strings of drops, down the lane | 0.28 | 0.22 |
| the same, before the bar's awning | 0.31 | 0.22 |

    python tools/measure/water.py time

We had set aside 0.1 ms for each. The strings keep to it. The panes do not, when one stands so close that glass is all
one sees; from everywhere else they cost nothing. To load the lane takes 0.08 s longer.

**Mistakes made on purpose**, each caught:

| `break=` | Mistake | How it shows |
|---|---|---|
| 300 | drops show the room the right way up | 0.30 instead of 0.09 off |
| 301 | running drops leave no track | 0 ribs of 56 |
| 302 | they run upwards | 0 of 56 found |
| 303 | nothing is washed away | 20.4 % water just behind them instead of 0.8 % |
| 304 | drops show what stands before the pane | brightness 50 where 1.3 is right |
| 305 | rain gets everywhere on a pane | wet right below the ledge |
| 310 | drops fall along walls, too | 56 strings from an awning before a wall, instead of 20 |
| 311 | water does not gather, all edges drip alike | 120 drops a second instead of 180 |
| 312 | drops do not get faster | 0.032 instead of 0.0003 off |
| 313 | they fall through what is below | 0.011 |
| 314 | all strings let go at the same time | 0.034 |

## What went wrong

**Everybody asked for everything.** The first version took 0.98 ms, ten times what we wanted to spend. Every pixel asked at four points, and
each point worked out two running drops from the beginning. Step by step, with a pane that fills the picture:

| | ms |
|---|---|
| four points in each pixel, each asks for everything | 0.98 |
| what runs is written down once for each frame, for 256 heights of each lane | 0.51 |
| a pixel looks for water once, and then asks it at four points | 0.28 |
| the frame's data in a uniform buffer; one look through the drop instead of two; light in 4 bytes instead of 8 | 0.21 |
| four pixels look for water together | 0.17 |

The largest step was the same as with the rain: what is equal for many is worked out once.

**A good idea that was slower.** Drops cover a fifth of the pane, but in nearly every group of 32 threads there is one, and all wait
for it. So a tile of 256 pixels first wrote down which of them had drops, and then shared those out among its threads. No thread idled any
more, and it took 0.24 ms instead of 0.21. To know who has a drop, one must already have looked for it, and
then everyone looked again. It was taken out.

**Half of a struct.** A pixel begins with "no water around", which was written `Around a = {}`. In HLSL that sets everything to zero. The test found
water in every single place. In Slang, for a struct of which only some members are public, `{}` fills in only those, and the others keep whatever was in the
register. Nothing warns. Now they are set one by one. On a GPU this might have worked for months, until somebody changed another line.

**Drops that were not there any more.** The last drop of a lane was forgotten when its turn was over, but the time it needs for a way
went on counting. So something invisible ran on down the pane and washed small drops away. The test that asks what vanishes by itself found it.

**Houses that dripped.** The first way to tell a roof from a wall was to look at how thick it is, from its top down to the next surface that faces down. A house stands *in* the
ground, so below its top the next thing was the ground, which faces up: a thin sheet, high in the air. The house in the test dripped all around. Now
it does not matter how thick something is, only whether something stands behind the edge.

**Rain that ran sideways.** Water at the side edge of a sloping awning fell over that edge, because it was the closest. Real water
runs on downhill and falls from the front. So the level of the water decides now, and the distance only where all is level.

**The dark ring that is none.** We had written that the rim of a drop is dark because light does not get out of it again. The calculation for the
drawing above said otherwise: seen from straight ahead, all light gets out, up to the rim, where it turns by 32 degrees. The dark parts are
simply dark parts of the room, upside down. Only seen at a slant does light stay inside: at 45 degrees in 2 % of the drop, at 60 degrees
in 37 %.

**A dry window beside a wet one.** One bay of the mender's window stayed dry. The map knows squares of 5 cm, and the square that touches the glass was half inside the
room, so it counted as indoors. If the first square is indoors, the next one is asked now.

## Try it yourself

**1. A string of drops.** From an edge 2.5 m above the ground twelve drops let go in a second, one after the other. How many are in the air at a time? How far is the first from the second just when the third lets go, and how far apart are the last two before the ground?

### Answers

**1.** A drop falls for √(2 · 2.5 / 9.81) = 0.71 s, so eight or nine are in the air. One twelfth of a second after letting go a drop has fallen 3.4 cm, after two twelfths 13.6 cm: 10 cm lie between the first two. At the ground a drop has a speed of 7 m/s, and the next one is more than half a metre above it.
Nobody has to tell the shader that the distance grows. It asks at each height whether a drop has let go just long enough ago.

## Further reading

- Richard Barnes, Clarence Lehman and David Mulla, *Priority-flood: An optimal depression-filling and watershed-labeling
  algorithm for digital elevation models*, Computers & Geosciences, 2014: how water finds its way out of hollows
- Stefan Stuppacher and Peter Supan, *Rendering of Water Drops in Real-Time*, 2007: drops on a window as a height field that is
  remembered from frame to frame
- Julie Dorsey, Hans Køhling Pedersen and Pat Hanrahan, *Flow and Changes in Appearance*, SIGGRAPH 1996: water that runs down houses, and
  what it does to them
- Kshitiz Garg and Shree Nayar, *Vision and Rain*, International Journal of Computer Vision, 2007: what a drop shows
