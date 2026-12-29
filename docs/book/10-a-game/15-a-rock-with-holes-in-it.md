# A rock with holes in it

{{figure: figures/10-nest.png}}

## Why

Three places in our star system are glad of a guest. The fourth is not. Out in the belt drifts an asteroid of two kilometres, eaten through by caves, and in its middle raiders have hung their den: a stolen freighter, huts out of containers, decks for their ships, and whatever they have taken. They call it Shrike, after a bird that keeps its prey on thorns.

For the player it is a place to attack instead of one to visit. For the engine it is a shape that our [first rock](11-a-mine-out-of-formulas.md) could not have.

## The idea

**That rock was one number for each direction**: how far is it to the surface? With a cave there are three answers in one direction: into the rock, out of it into the cave, and into it once more. So we ask the other way round. A formula gets a place, and says how far that is from the surface: below zero in the stone, above zero where nothing is. Then a cave is easy. What is solid is where the rock is *and* no cave: the larger one of two numbers.

{{code: tools/space/nest.py#nest-rock}}

The caves themselves are lines of balls, each with a place and a width. The shape of the hall is one large flattened ball. Where two of them meet, the sharp edge is rounded by mixing both numbers a little; and noise of the kind that has a crease makes the walls look scooped.

**From a formula to triangles.** Lay a grid of ten metres over all of it and ask at every corner. Wherever one end of an edge is in the stone and the other is not, the surface goes through that edge, and the two numbers say where. Now put one point into each cell through which it goes, in the middle of those crossings. And each edge that is crossed has four cells around it: their four points are two triangles. That is all.

{{code: tools/space/stone.py#skin}}

Each edge within the grid is asked once and joined once, so no gap can open, and nobody needs a table of cases.

## The details

**Only where it matters.** The grid has nearly six million corners, and noise is dear. So the coarse shape is asked first, everywhere. The large bumps are added only within 230 metres of its surface, the small ones only within 75 metres of what then comes out, and each cave is asked only by corners close to it. That brought it from two minutes on all cores to twenty seconds on one. (The rock was three quarters of its present size then.)

**The sun comes in.** One of the caves points exactly to where the sun stands, seen from there, since nothing in our system moves. A patch of daylight lies in the hall. The shaft of light in the air is 38 soft round lights in a row, 19 metres apart and each 62 wide. Whoever flies through them has clear air, and whoever looks along them sees none.

**No picture may repeat before one's eyes.** Stone gets its photograph [from three sides](11-a-mine-out-of-formulas.md), in metres: repeated every 7 metres for what is close, every 41 for what is not. On a rock of this size forty copies stood side by side, and one saw the grid at once. There is a third size now, 307 metres, and the smaller ones fade as soon as a pixel is as large as a hand and more: what fades becomes the mean colour of the photograph, so the rock does not change its colour when one comes closer.

{{code: src/scenes/model/traced.slang#stone}}

**They fly out of their own doors.** Whoever comes within 5200 metres is seen, and they come out of their caves, wave after wave. Those who have not flown yet stand on the decks, and one can count them. In the end the hall is empty, and there are missiles, flares and plates for the hull. What they do when somebody flies *in* is [the next chapter](16-nobody-is-safe-in-there.md).

{{code: src/game/nest.cpp#nest}}

Nobody is mended there, and whoever is lost begins again at the last station that was friendly.

## In our code

`tools/space/stone.py` has the rock's materials, the noise and the surface; the mine uses it as well. `tools/space/nest.py` is the place, `src/game/nest.*` its rules, `src/scenes/space/nest_shown.*` what goes on in it. The numbers that all three need stand in `assets/game/places/nest.den`, which `nest.py` writes: another nest is another pair of files. `raiders=1` in `system.txt` says whose a place is. `--set begin_at=3` begins there; `--set ambush=0` lets them sleep, `--set approach=5` then flies in by the throat and out to the sun; `--set visit=12` to `21` looks at it, `--set reactor=0` puts out its lights.

## Checking it

`game_nest` waits before the throat, twelve times: everybody who is in there comes out, wave after wave. Nobody mends the ship there, the stores do, once, and whoever comes back finds others. `space_steering_and_marks` asks whether lamps hang before walls, decks lie under ships, and nobody floats through a wall. `game_ways` flies from each of ten places to each other one. `space_nest_is_what_is_felt` compares what is seen and felt: one ball of ship's size in 500 gets through something thin, such as washing.

The flight through all of it takes 5.5 ms a frame in the median at 2560x1440 on an RTX 3080, and 7.9 in all but one frame of a hundred.

## What went wrong

**All cores for one rock.** The first version of the program multiplied three numbers by three others, millions of times, with the library's fast routine. That one starts twelve threads for each call. It took 19 minutes of the processor's time to save nothing, on a computer that somebody else was using.

**Crystals in empty space.** They grow where a ray from the middle of a cave meets its wall. Near a mouth it meets none. The function then said "900 metres away", as it was told to, and there they hung, seen through the ship's engine in the first picture.

**Sunlight like wires.** The shaft was first made of 14 of the beams that lasers are made of. A beam has a bright core, whatever its width, so the light of the sun came in as a bundle of rods.

**A grey rock.** When the fine pictures began to fade with the distance, they faded to grey. The photograph is brown. From far away the asteroid was another stone than from close by.

**Letters from behind.** The raiders' name stood on both sides of their freighter, mirrored on both, for a whole day and one finished film. Only when a second sign was put up beside it, NO SMOKING, did it read NIKOMS ON. Right is where *up* crossed with *towards the reader* points.

## Further reading

- S. Gibson: *Constrained elastic surface nets* (1998), the idea of one point in each cell.
- I. Quilez: *Smooth minimum*, on his website: how two shapes melt into each other.
