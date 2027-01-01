# What a ship is made of

{{figure: figures/10-parts.png}}

## Why

A ship with one number for its hull is whole until it is gone. Every hit is the same hit, and there is nothing to decide but whether to shoot. If an engine can be taken from somebody, a fight gets questions: do I want him gone, or do I want him to stay? And where am I hurt myself, and what can I still do? On a small ship that is a detail. On a ship of a kilometre it would be the whole fight, and it is meant for those.

## The idea

**A part is a ball at a place.** Its kind, where it lies in the hull, how large it is, what it takes. A ship has a list of them in a text file, nine lines for our fighter. Nothing in the program knows how large a ship is, or that a fighter has two engines. A capital ship will be a longer list.

**A shot flies on.** What gets through the hull goes on in its own direction for seven metres, and the first ball on its way is hit. So nobody has to choose a part from a menu: he aims at it, from a side from which it can be reached. Choosing one only moves the mark to which he aims.

**Half is still whole.** Down to one half nobody notices that a part is hurt. Below that it works worse and worse, and at zero it is out. Otherwise every scratch would make a ship a little slower, and nobody would know why.

## The details

**Into the hull.** Each weapon has a number for what it does to parts: the gun all of its points, the laser an eighth, since it burns the skin and does not come through. A missile bursts, and hurts whatever is within four metres. The less of a hull is left, the more comes through.

{{code: src/game/sim/parts.cpp#into-the-hull}}

**What is missing then.** Speed, turning, boost, the shield that comes back: all of them stand in one table for each kind of ship. A hurt ship gets a weaker copy of that table, and everything that flies or shoots goes on reading its table as before.

{{code: src/game/sim/parts.cpp#weakened}}

Two engines, one of them out: half as fast. None left: still a fifth, since a ship that cannot move at all is no longer a game. Without a generator there is no boost, and the laser heats twice as fast. Without sensors no missile finds anybody, and the mark for the gun wanders.

**Two minutes.** Without life support there is air for 120 seconds. That clock also runs in fast flight. A station is a minute away.

**Somebody on board.** Forty seconds after a part is out it works again, badly, and only once. A station mends everything. So nothing is lost for good in a fight, and not much is won by waiting.

**A picture that every ship has.** The display needs each ship from above. Nobody has drawn them. The [measured shape](08-a-ship-out-of-a-script.md) of a ship knows for each place how far it is from the hull; of each column of cells the smallest of these numbers says whether there is hull above or below it, and where it passes zero between two neighbours runs the outline.

{{code: src/scenes/space/ship_outline.cpp#outline}}

## In our code

`assets/game/hulls/parts.txt` is the list. `src/game/sim/parts.*` reads it and says what hits, what fails and what is mended; `Ship::parts` holds how whole each part is. `hud_body` in `hud_parts.cpp` draws a ship with its parts: one's own at the left as soon as something is hurt, and in the seat on the screen at the left elbow. What is broken is said in words as well, the worst first. Key N goes from part to part. `--set hurts=1` hurts some of them, to look at.

{{code: src/scenes/space/hud_parts.cpp#body}}

## Checking it

`game_parts` shoots at each part of each ship from six sides and wants it to be hit from one of them at least. Two seconds at an engine: nothing is left of it after the gun, 48 percent after the laser, all of it behind a shield. It takes the parts away one by one and compares what the ship can still do, waits for repairs, and counts the seconds of air, also in fast flight. `space_steering_and_marks` asks whether the outlines are closed lines, as large as the ship, with every part inside.

Three hundred fights between pilots: 57.0 percent won before, 58.3 since. Everybody has parts, and everybody loses them.

## What went wrong

**Hit beside the point.** Two weapons of the raiders' ship could not be hit from any side. A hit within two and a half metres of a hull counts, so that a hand has a chance, and its place is moved to the nearest piece of hull. For the marks and sparks that is right. But the shot went on from there, a metre or two beside its own way. Now it goes on along the line on which it came, and whoever only grazes a ship hurts its hull and nothing in it.

**No wings.** The first outline of our fighter had a body and two loose tips. Wings are so thin that no cell lies inside of them. The line now runs half a cell farther out.

## Further reading

- Bret Victor, *Magic Ink* (2006): a display that shows what one wants to know, without being asked for it.
