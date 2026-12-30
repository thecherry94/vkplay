# Corvettes, a workshop, a harbour one can get lost in, and the look

Philipp, late on 2026-12-29:

> Start with the corvette. Also allied or at least neutral system faction corvettes, too. Weapons to buy with an immersive detailed ship workshop UI. Make the bases where you can modify your ships (like
> Kestrel main station) a little more complex like in Elite Dangerous where it is actually a really big inside. At the moment it is just a box with a hole inside. But keep the spinning motion and the ring
> creating artificial gravity inside and so on. Remember the detail level of the Dodecs in Elite Dangerous? (https://elite-dangerous.fandom.com/wiki/Dodec). Do not copy them 1:1 but we are aiming for that
> level of detail. Same with the new corvettes.
>
> Detailed complex ship workshop. You can also buy a corvette and fly it and exchange ships.
>
> Also the graphics are kinda not in the spot where I want them at the moment. I said I want something on the level of Elite Dangerous quality graphics on the same level. While our game looks pretty good
> already we're still far away from Elite Dangerous tier graphics.

## Parts, in this order

1. **The look**: what is missing against Elite, named from pictures side by side; what comes out of that is the standard for everything below.
2. **Corvettes**: one of the raiders' (turrets, parts, escorts), one of the Watch's and one of Kestrel's on patrol.
3. **The harbour of Kestrel**: large inside, it goes on turning, gravity in the ring.
4. **The workshop**: weapons to buy, mounted where one sees them, on a ship that stands there.
5. **A corvette of one's own**: bought, flown, exchanged for another ship.

## The look: ours beside theirs (pictures of Elite's on its own pages and on Steam, looked at, not kept)

What ours lacks, the worst first:

1. **One picture on everything.** Floors, walls, roofs and pipes of all stations wear the same grey mosaic with orange squares, at one scale. Nothing has a size, nothing is made of anything.
   -> a kit of materials with a true scale (armour, thin sheet, bare metal, ribs, grating, machinery, dark composite), as the cockpit has them; colour by factor, so each people has its own.
2. **Walls without depth.** Theirs: thick plates with bevels over machinery that is really there, in recesses; detail in clumps, and calm surfaces between.
   -> plates as bodies over a core, some left out; pipes, boxes and fins only in the gaps.
3. **Nothing that tells the size.** Theirs: rows of windows with rooms, railings, doors, ladders, numbers, lamps in lines.
   -> windows as small lit rooms, lamps, signs with letters (plates like those of the cockpit).
4. **Halls that are lit evenly.** Theirs: pools of light, haze, cones, coloured strips, bright mouths and dark corners.
   -> lamps with a place and a cone, cones that can be seen, haze inside of halls.
5. **Planets like watercolours** from close by: clouds without edges, no small scale. Rings as a white band.
   -> finer scales near the camera, shadows of clouds, grains in the ring.

## What about 60 pictures of players showed (29 December, up to 3440x1440, at one pixel to one)

- **Plates are few, large and drawn.** 10 to 25 m, corners cut at an angle, a lighter rim of half a metre that stands out, a sunken field inside with fine parallel lines a good metre apart. On some lies a second, smaller plate.
  Never a patchwork by chance. A colour goes over several plates as one shape (stripes, wedges).
- **The gap is where the machines are**: one dark band a metre wide between the plates, along the whole ship, with pipes, frames and small blue lamps.
- **A few things come back at the same size everywhere**: round nozzles in a square dark pocket, rows of glowing vents, teeth along a rim, small hatches with a number.
- **Space is almost black**, stars are points, a nebula is a breath of colour. The sun is hard and everything in shade is black, but for the ship's own lamps, which light its own emblem and name.
- **Dodec, outside**: rings in rings around the way in, each a step deeper, ribs across them, white strips between, long arms with lit boxes. **Inside**: one looks along the axis of a drum; pads all around, numbered in light, each with a glowing cage while it is taken;
  three or four white bands of light run the whole length; round tanks, containers, cranes; and **haze**, so that the far end is only lights.
- **Workshop**: the ship stands in a real hall, seen from close by, turned slowly; a list at the left, numbers at the bottom, the hall between. Lamps in lines, painted floor, signs, steam.
- **Rocks**: large ones with folds and light edges, small ones far away melt into the ring's haze. **Clouds of planets**: whirls and streets with sharp small edges.

- **Explosions**: a core so hot that it is white, then single fireballs that roll and cool to orange and dark red, black smoke before them, hundreds of thin sparks that fly far, and half a ship that turns in the middle of it. A large ship goes bit by bit.
- **Engines**: not one glowing disc but a grid of small hot points, with a blue haze and a long streak before dark walls.
- **Station for people**: the drum's ground is a town: parks with trees, round pools, streets, roofs, between the pads. That is what our harbour can have too, and what is in its ring.

## Design of the corvettes

- 150 m long, 18 times a fighter. Raiders: `caracara` (split prow, rust and black, patched). Watch: `osprey` (white and blue, clean). Kestrel: `goshawk` (grey and orange), the one that can be bought.
- **A turret is a ship that rides on another** (`Ship::rides`, `mount`): it aims for itself, is chosen, shot off and mended like anything else. The carrier's shield covers it. So a ship may have as many as somebody
  mounts, up to super-destroyers, and nothing has to be invented for each.
- Parts: engines, generator, two shield generators, bridge, life support, sensors, by the same list as all ships (`parts.txt`).
- It flies slowly, turns its broadside to whoever it fights, and keeps a kilometre away. Fighters go with it.
- Met as a bounty (a job in the cantina), later on raids; the Watch's and Kestrel's on patrol, and they fight raiders.

## What is done

- 30 December: the raiders' corvette with six turrets, captain, bounty and break-up; the corvette of the Watch and of Kestrel on patrol, the Watch's comes to help; darker space, hotter explosions. The kit for large things: `tools/space/capital.py`.
- 30 December, later: the harbour is a drum with 25 pads and a town that turns; new plates on all stations; planets with weather, rings with grooves; a payment one cannot overlook.
- Next: the workshop (weapons to buy, seen on the ship, in a hall of its own), then a corvette of one's own. Still behind Elite in the look: the wheel of Kestrel itself and the smaller stations (their shapes, not their
  surfaces any more), engines as grids of points, rocks, the inside of the mine and the shipyard, planets seen from very close by.

(nothing yet)
