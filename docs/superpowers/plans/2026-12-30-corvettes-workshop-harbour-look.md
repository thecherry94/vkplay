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

## Design of the corvettes

- 150 m long, 18 times a fighter. Raiders: `caracara` (split prow, rust and black, patched). Watch: `osprey` (white and blue, clean). Kestrel: `goshawk` (grey and orange), the one that can be bought.
- **A turret is a ship that rides on another** (`Ship::rides`, `mount`): it aims for itself, is chosen, shot off and mended like anything else. The carrier's shield covers it. So a ship may have as many as somebody
  mounts, up to super-destroyers, and nothing has to be invented for each.
- Parts: engines, generator, two shield generators, bridge, life support, sensors, by the same list as all ships (`parts.txt`).
- It flies slowly, turns its broadside to whoever it fights, and keeps a kilometre away. Fighters go with it.
- Met as a bounty (a job in the cantina), later on raids; the Watch's and Kestrel's on patrol, and they fight raiders.

## What is done

(nothing yet)
