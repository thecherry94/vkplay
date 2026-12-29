# A rock with holes in it

{{figure: figures/10-nest.png}}

## Why

Three places in our star system are glad of a guest. The fourth is not. Out in the belt drifts an asteroid of more than a kilometre and a half, eaten through by caves, and in its middle raiders have hung their den: a stolen freighter, huts out of containers, decks for their ships, and whatever they have taken. They call it Shrike, after a bird that keeps its prey on thorns.

For the player it is a place to attack instead of one to visit. For the engine it is a shape that our [first rock](11-a-mine-out-of-formulas.md) could not have.

## The idea

**That rock was one number for each direction**: how far is it to the surface? With a cave there are three answers in one direction: into the rock, out of it into the cave, and into it once more. So we ask the other way round. A formula gets a place, and says how far that is from the surface: below zero in the stone, above zero where nothing is. Then a cave is easy. What is solid is where the rock is *and* no cave: the larger one of two numbers.

{{code: tools/space/nest.py#nest-rock}}

The caves themselves are lines of balls, each with a place and a width. The shape of the hall is one large flattened ball. Where two of them meet, the sharp edge is rounded by mixing both numbers a little; and noise of the kind that has a crease makes the walls look scooped.

**From a formula to triangles.** Lay a grid of ten metres over all of it and ask at every corner. Wherever one end of an edge is in the stone and the other is not, the surface goes through that edge, and the two numbers say where. Now put one point into each cell through which it goes, in the middle of those crossings. And each edge that is crossed has four cells around it: their four points are two triangles. That is all.

{{code: tools/space/stone.py#skin}}

Each edge within the grid is asked once and joined once, so no gap can open, and nobody needs a table of cases.

## The details

**Only where it matters.** The grid has four and a half million corners, and noise is dear. So the coarse shape is asked first, everywhere. The large bumps are added only within 230 metres of its surface, the small ones only within 75 metres of what then comes out, and each cave is asked only by corners close to it. That brought it from two minutes on all cores to twenty seconds on one.

**The sun comes in.** One of the caves points exactly to where the sun stands, seen from there, since nothing in our system moves. A patch of daylight lies in the hall. The shaft of light in the air is 34 soft round lights in a row, 17 metres apart and each 52 wide. Whoever flies through them has clear air, and whoever looks along them sees none.

**No picture may repeat before one's eyes.** Stone gets its photograph [from three sides](11-a-mine-out-of-formulas.md), in metres: repeated every 7 metres for what is close, every 41 for what is not. On a rock of this size forty copies stood side by side, and one saw the grid at once. There is a third size now, 307 metres, and the smaller ones fade as soon as a pixel is as large as a hand and more: what fades becomes the mean colour of the photograph, so the rock does not change its colour when one comes closer.

{{code: src/scenes/model/traced.slang#stone}}

**They fly out of their own doors.** Whoever comes within 4600 metres is seen. Then two raiders come, then three, then two with a heavy one, always out of the mouth that is nearest to the player but not closer than 330 metres. If he is inside already, they come in behind him. Those who have not flown yet stand on the decks, and one can count them. In the end the hall is empty, and there are missiles, flares and plates for the hull.

{{code: src/game/nest.cpp#nest}}

Nobody is mended there, and whoever is lost begins again at the last station that was friendly.

## In our code

`tools/space/stone.py` has the rock's materials, the noise and the surface; the mine uses it as well. `tools/space/nest.py` is the place, `src/game/nest.*` its rules, `src/scenes/space/nest_shown.*` what goes on in it. `raiders=1` in `system.txt` says whose a place is. `--set begin_at=3` begins there; `--set ambush=0` lets them sleep, `--set approach=5` then flies in by the throat and out to the sun; `--set visit=12` to `16` looks at it.

## Checking it

`game_nest` waits before the throat: eight raiders come out in three waves, none touches a wall, the closest is 11 metres from one. Nobody mends the ship there, the stores do, once, and whoever comes back finds others. Then it lets middling pilots attack it 40 times: they win 22, in four minutes on average. `space_steering_and_marks` flies into the hall from all three mouths, always to where there is room. The narrowest place leaves 13 metres to each side. A ball of 24 metres gets out of each mouth in a straight line. `space_nest_is_what_is_felt` compares what is seen and felt: one ball in 800 gets through something thin.

The flight through all of it takes 5.1 ms a frame in the median at 2560x1440 on an RTX 3080, and 7.3 at most.

## What went wrong

**All cores for one rock.** The first version of the program multiplied three numbers by three others, millions of times, with the library's fast routine. That one starts twelve threads for each call. It took 19 minutes of the processor's time to save nothing, on a computer that somebody else was using.

**Crystals in empty space.** They grow where a ray from the middle of a cave meets its wall. Near a mouth it meets none. The function then said "900 metres away", as it was told to, and there they hung, seen through the ship's engine in the first picture.

**Sunlight like wires.** The shaft was first made of 14 of the beams that lasers are made of. A beam has a bright core, whatever its width, so the light of the sun came in as a bundle of rods.

**A grey rock.** When the fine pictures began to fade with the distance, they faded to grey. The photograph is brown. From far away the asteroid was another stone than from close by.

## Further reading

- S. Gibson: *Constrained elastic surface nets* (1998), the idea of one point in each cell.
- I. Quilez: *Smooth minimum*, on his website: how two shapes melt into each other.
