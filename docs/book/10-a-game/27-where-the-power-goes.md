# Where the power goes

{{figure: figures/10-power.png}}

## Why

A pilot has his hands full with flying and shooting. What he had not was a decision that costs something. In Elite Dangerous, and in the old games it learned from, a reactor makes so much and no more, and
the pilot says who gets it. Whoever flees wants engines, whoever waits for his shield wants that, and nobody has all of it.

## The idea

**Six units, three places.** Engines, weapons, shield. Two each is even, and with that everything is as it always was: no number of the game had to be chosen anew. Four is the most in one place. Whoever asks
for one more somewhere takes a half from each of the others.

**More than strength.** If power only made a laser stronger one would shift it once and forget it. So each place has something that is felt at once and something that is felt after a while.

| | none | four |
|---|---|---|
| engines: speed | 148 m/s | 212 m/s |
| a burst: how fast, and stored again after | 1400 m/s, 60 s | 2600 m/s, 7.5 s |
| weapons: a laser breaks a light shield in | 1.8 s | 1.1 s |
| shield: it holds a laser for | 1.0 s | 1.9 s |
| shield: from a fifth to whole in | 32 s | 5.5 s |

Even it is 180 m/s, 2000 m/s and 15 s, 1.4 s, and 10.7 s.

**Never nothing.** With no unit at all engines still push and weapons still shoot. A ship that cannot do something is no decision but an accident.

## The details

One line for each thing that depends on power says where it is asked for, what is left with none and what one has with four; in between it is a straight line, bent at even.

{{code: src/game/sim/power.cpp#power}}

What a ship can do is asked for in one place, where broken parts already count, so engines, bursts and the drive had it with a line each. A shield is the exception: how much it takes matters to whoever shoots
at it, and the laser does not know its target's numbers but its kind's.

## In our code

The digits 1 to 3 shift, 4 is even. The same digits answer whoever talks to him. A digit that ended a talk belongs to that talk until it is let go, or the last answer would also shift the power.

`power_cells` in {{file: src/scenes/space/hud_parts.cpp}} draws three rows of four cells with their names. Whatever has just been changed is white for a moment.

## Checking it

`game_power` shifts a hundred thousand times at random and finds six units each time. It races, bursts, heats a laser and shoots shields down with none, two and four. And it asks that even power changes
nothing, down to the last bit.

## What went wrong

Nothing so far, which mostly says that nobody has fought with it yet.

## Further reading

The manual of Elite Dangerous on its power distributor.
