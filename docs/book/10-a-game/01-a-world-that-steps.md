# A world that steps

## Why

An engine shows a world. A game has one that goes on: ships turn, shots fly, somebody wins. This part of the book is about a small game, a fight in space between a dozen ships. It is there to find out what the engine
is good for, and it begins with the half that has no picture at all.

The obvious way is to move everything by *speed times the time since the last picture*. It works at once, and it has three faults that show later. A fast computer and a slow one compute different fights, since many small steps do not end where a few long ones do. A fight that went wrong cannot be
looked at again, because nobody knows how long each picture took. And a pause of half a second becomes one step of half a second, in which a ship flies through a rock and out at its other side.

There is a second trap, and it is the size of space. A number of 32 bits, as the graphics card has them, knows about seven digits. A ship beside a planet that is as far from its sun as ours could stand at a place, or 16 kilometres further, and nowhere between.

## The idea

**A fixed step.** The world goes on in steps of 1/120 of a second, always. When a picture took 1/60, there are two of them; when it took 1/170, sometimes one and sometimes none, and the picture shows something between the last two. The step does not know how fast pictures come.

**Inputs, not wishes.** What goes into a step is only what a hand on the controls says: *turn left, thrust ahead, the trigger is pressed*. Never *I am here now* or *I have hit that one*. Those who fly by themselves say it in the same words as somebody with a mouse, and so they can do nothing that a player could not. It
has more advantages than fairness. The inputs of a fight are the whole fight: write them down, and it can be played again.

**The same in, the same out.** A step reads the old world and the inputs, and nothing else. No clock, no file, no picture. Whatever is left to chance comes from one number inside the world, which is stirred at each use. So the same world with the same inputs gives the same next world, to the last bit. When a fault is
found in the 412th of two thousand fights, that fight is repeated until the fault is understood.

**The game counts in 64 bits.** At the Earth's distance from the sun, 150 thousand million metres, neighbouring numbers of 64 bits are 0.03 millimetres apart. The graphics card still gets 32 bits, but only distances from a point near the ship.

## The details

**An assist that flies for you.** Real ships in space do not fly where they look. They keep their way until an engine says otherwise, and whoever has tried to land one in a simulation knows how much work that is. So there is an assist, and it is on unless a key is held. It knows the speed that the lever asks for, along the nose, and pushes the ship towards
that speed with whatever acceleration it has. Turn the nose, and the way bends after it.

How hard it may push decides how the ship feels. With endless force a fighter would fly like on rails. Ours has 240 metres per second squared. At 180 metres per second and 90 degrees a second a perfect curve needs 180 · π/2, which is 283. So in the hardest turn the ship slides outwards a little, and it feels as if it had weight.

With the key held, only thrust acts. The ship keeps its way, and the nose is free to look back at whoever follows. Released, the engines take back a whole half turn at full speed, a difference of 360 metres per second, in one and a half seconds.

**A highest speed.** Physics has none below that of light. The game has one, on purpose: a fight should happen where one sees the other. It is a limit for engines and not for ships. Thrust never brings anybody above it. But whoever drifts, and is faster for some other reason, is left alone.

**A nose with a little weight.** The turning does not begin at once. It approaches what the hand wants, with a time constant of 0.12 seconds: after that time 63 % are there, after 0.3 seconds 92 %. Without it the ship would jerk like a cursor.

**Two turns at once.** Up and left together would be faster than each of them, by a factor of √2, if each had its own limit. Everybody would fly along diagonals. So the two are limited together, on a circle.

**What the last digit loses.** 64 bits are enough to *say* where a ship is. They are not enough to *move* it there. Ten to the twelfth metres from the middle, neighbouring numbers are 0.12 millimetres apart, and every step rounds to one of them. The error is small and there are 7200 steps in a minute. In our test two ships did the same things for a minute, one near the middle and
one out there, and then they were 4.9 millimetres apart. That is nothing one could see, but it grows with time.

The cure is a hundred years old in spirit and was written down by William Kahan in 1965. Whatever is rounded away in one step can be computed exactly, and is added to the way of the next one. It costs three more numbers for each ship. Then the two are never more than 0.06 millimetres apart, half a step of the last digit, however long they fly.

{{code: src/game/sim/flight.cpp#rest}}

**Nonsense stays outside.** Whatever comes in is cleaned before it is used: numbers beyond their limits become the limit, and what is no number at all becomes nothing. One NaN that gets into a speed is in every place one step later.

## In our code

What a hand can say, and nothing else gets in: {{code: src/game/sim/world.h#input}}

One step of one ship, as if there were nothing in its way: {{code: src/game/sim/flight.cpp#flight}}

`src/game` is a library of its own. It knows neither Vulkan nor a window, so its tests run anywhere, and nobody can by mistake ask the picture what is true.

## Checking it

`game_flight` flies single ships through empty space: is the speed of the table reached after the time of the table, does the nose turn as fast as it says, does the way follow the nose? Without the assist, is the speed the same afterwards? Is somebody who touches nothing for ten minutes still where he was?
Do the same inputs give the same world?

## What went wrong

**Boost was too good.** A heavy ship should need three seconds to its highest speed with boost, and had it in less than two and a half. The assist pushed towards the new speed with all the force that is meant for bending the way. Now boost raises the speed that the assist asks for bit by bit, as the lever does without it.

**The table contradicted itself.** From rest to 180 metres per second in one and a half seconds is an acceleration of 120. With no more than that, taking back a half turn needs three seconds, and the design says two at most. So there are two numbers: how quickly the lever moves, and how hard the way may be bent.

## Further reading

- Glenn Fiedler, *Fix Your Timestep!*, 2004: <https://gafferongames.com/post/fix_your_timestep/>
- William Kahan, *Pracniques: Further remarks on reducing truncation errors*, Communications of the ACM 8, 1965, page 40.
- Sebastiano Vigna, *splitmix64*: <https://prng.di.unimi.it/splitmix64.c>, the generator behind all chance in here.
